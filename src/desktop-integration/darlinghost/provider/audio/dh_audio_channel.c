// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_channel: the audio kind of dh-provider (ids 1400 to 1599). Layout and wire: dh_audio_proto.h. Two memory objects per channel: the ring (the guest is
// the producer, the only memory it may write), and a second one the guest sees read-only, with the provider's tail word, a seqlock copy of the engine's clock and,
// offscreen, the scratch area read_offscreen fills.
// The engine is pulled by the device, so the guest never rings the provider and there is no provider doorbell: the reply carries two memory entries.
#include "dh_audio_devinfo.h"
#include "dh_audio_engine.h"
#include "dh_audio_proto.h"
#include "dh_bell.h"
#include "dh_channel.h"
#include "dh_pbell.h"
#include "dh_region.h"
#include <dispatch/dispatch.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include "dh_log.h"

enum { FL_OFF = 1 };
static atomic_int n_open, n_close, n_done, n_starts, n_creates; static atomic_uint n_overruns; // overruns: ticks of an offscreen clock that the provider skipped because it woke too late
enum { ST_NONE, ST_WAIT, ST_QUEUED, ST_DONE, START_CAP = 64 }; // a device channel waits for its start; at most START_CAP starts held at once
static _Atomic uint32_t cached_period; // the last device period seen, so that an open sizes its ring without asking CoreAudio (which takes 1 to 140 ms)
struct au {
	dh_chan *ch;
	dh_region reg, reg2;               // reg: the ring, the only object the guest may write; reg2: tail, clock and scratch, which the guest gets as a read-only entry only
	int made2;
	mach_port_t bell;                  // the guest's space doorbell, one send right
	_Atomic(dh_aeng *) e;              // set once the engine exists; a space callback that comes earlier only rings
	pthread_mutex_t pub;               // one writer of the clock page: the engine's worker, the control queue
	dha_clock_page *page;
	float *scratch;
	uint32_t seq, scratch_frames;      // seq: ours, the page is never read back
	// The start of a device channel: the engine is created on the start queue, not on the control queue.
	pthread_mutex_t lk;                // st, closing and reply
	int st, closing;
	mach_port_t reply;                 // the held reply of dha_start
	dh_audio_desc d; dh_aeng_cfg cfg;  // what the start gives to dh_aeng_create
	uint32_t ring, block, xflags;
	uint32_t fill_delay_ms; // test only
	int query, off;                    // a device query channel (no region, doorbell or engine); an offscreen connection
	int capfd; uint64_t cap_frames, cap_max, cap_bytes_max, cap_bytes; // the capture of a clocked channel (DH_AUDIO_CAPTURE), its limit in frames and in bytes
	int clocked;                       // an offscreen channel that takes its frames by a clock (not DHA_X_FAST)
	pthread_mutex_t pm; // the ticks of one channel run one after the other, on whatever thread libdispatch picks: this lock gives them an order that ThreadSanitizer can see
	dispatch_source_t tmr, tmr_dead; uint64_t t0, period_ns, done_ticks; uint32_t tick_frames; float *tbuf; // the offscreen clock: tick k is due at t0 + k * period_ns
};

// Copies the engine's clock into the page. Like the engine's own seqlock: odd, release fence, fields, even.
static void publish(struct au *s)
{
	dh_aeng *e = atomic_load_explicit(&s->e, memory_order_acquire);
	dh_aeng_clock c; dh_audio_clock_t p; uint32_t w[12];
	if (!e || dh_aeng_clock_get(e, &c)) return;
	dh_aeng_clock_pack(&c, &p);
	memcpy(w, &p, sizeof w);
	int32_t st = dh_aeng_status(e);
	pthread_mutex_lock(&s->pub);
	__atomic_store_n(&s->page->seq, s->seq + 1, __ATOMIC_RELAXED);
	__atomic_thread_fence(__ATOMIC_RELEASE);
	__atomic_store_n(&s->page->status, st, __ATOMIC_RELAXED);
	for (int i = 0; i < 12; i++) __atomic_store_n(&s->page->w[i], w[i], __ATOMIC_RELAXED);
	s->seq += 2;
	__atomic_store_n(&s->page->seq, s->seq, __ATOMIC_RELEASE);
	pthread_mutex_unlock(&s->pub);
}

static void space(void *ctx) { struct au *s = ctx; publish(s); dh_bell_ring(s->bell); }

// The offscreen clock: what a device does, without one. 480 frames every 10 ms at 48000 Hz, tick k due at t0 + k * period against one fixed start, so a late tick does
// not move the next one. A wake that finds ticks overdue takes at most PACE_CATCHUP of them at once (a device callback that is late does not play more than it has), and counts
// the others as overruns. Frames the client has not written are silence and an underrun in the engine's clock, as on a device.
enum { PACE_CATCHUP = 2, CAPTURE_SECONDS = 10, CAPTURE_BYTES_MAX = 64 << 20, CAPTURE_FILES_MAX = 64 };
static atomic_uint n_captures, n_capstops; static atomic_int n_capfull;
// The capture: DH_AUDIO_CAPTURE=PATH in the provider's environment writes what the clocked channel plays to PATH.N (N counts the channels), raw little-endian float32, interleaved,
// as the guest's channels are, for at most 10 s of frames (DH_AUDIO_CAPTURE_FRAMES lowers or raises it, for tests) and at most 64 MiB. At the limit the file is closed, one line is
// logged, and the stream plays on.
static void capture_open(struct au *s)
{
	const char *base = getenv("DH_AUDIO_CAPTURE"); char path[1100];
	s->capfd = -1;
	if (!base || !*base) return;
	uint32_t idx;
	for (;;) {
		idx = atomic_load(&n_captures);
		if (idx >= CAPTURE_FILES_MAX) { if (atomic_exchange(&n_capfull, 1) == 0) dh_log("dh-provider: audio capture: %d files made, no more (DH_AUDIO_CAPTURE)\n", CAPTURE_FILES_MAX); return; }
		if (atomic_compare_exchange_weak(&n_captures, &idx, idx + 1)) break;
	}
	if (snprintf(path, sizeof path, "%s.%u", base, idx) >= (int)sizeof path) return;
	const char *fr = getenv("DH_AUDIO_CAPTURE_FRAMES");
	s->cap_max = fr && *fr ? strtoull(fr, NULL, 10) : (uint64_t)CAPTURE_SECONDS * DH_AENG_OFFSCREEN_RATE;
	s->cap_bytes_max = CAPTURE_BYTES_MAX;
	s->capfd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
	if (s->capfd < 0) dh_log("dh-provider: audio capture: cannot create %s\n", path);
}
static void capture_write(struct au *s, const float *f, uint32_t frames)
{
	uint32_t fb = s->d.channels * 4; uint64_t room = s->cap_max > s->cap_frames ? s->cap_max - s->cap_frames : 0, bytes_room = s->cap_bytes_max > s->cap_bytes ? (s->cap_bytes_max - s->cap_bytes) / fb : 0;
	uint64_t n = frames; if (n > room) n = room; if (n > bytes_room) n = bytes_room;
	if (n && write(s->capfd, f, (size_t)(n * fb)) != (ssize_t)(n * fb)) n = 0, room = 0; // a failed write ends the capture like its limit
	s->cap_frames += n; s->cap_bytes += n * fb;
	if (n < frames || s->cap_frames >= s->cap_max || s->cap_bytes + fb > s->cap_bytes_max) { close(s->capfd); s->capfd = -1; atomic_fetch_add(&n_capstops, 1); dh_log("dh-provider: audio capture stopped at its limit (%llu frames, %llu bytes); the stream plays on\n", (unsigned long long)s->cap_frames, (unsigned long long)s->cap_bytes); }
}
static uint64_t now_ns(void)
{
	static mach_timebase_info_data_t tb; static dispatch_once_t once;
	dispatch_once(&once, ^{ mach_timebase_info(&tb); });
	return mach_absolute_time() * tb.numer / tb.denom;
}
static void pace_tick(void *ctx)
{
	struct au *s = ctx; dh_aeng *e = atomic_load_explicit(&s->e, memory_order_acquire);
	if (!e) return;
	pthread_mutex_lock(&s->pm);
	uint64_t due = (now_ns() - s->t0) / s->period_ns + 1, n = due > s->done_ticks ? due - s->done_ticks : 0; uint32_t took_all = 0; int32_t was = dh_aeng_status(e);
	if (n > PACE_CATCHUP) { atomic_fetch_add(&n_overruns, (unsigned)(n - PACE_CATCHUP)); s->done_ticks += n - PACE_CATCHUP; n = PACE_CATCHUP; }
	for (uint64_t i = 0; i < n; i++) { uint32_t took = 0; dh_aeng_pull(e, s->tbuf, s->tick_frames, &took); took_all += took; if (s->capfd >= 0) capture_write(s, s->tbuf, s->tick_frames); s->done_ticks++; }
	if (n) publish(s);
	if (!was && dh_aeng_status(e)) took_all = 1; // the stream ended (a hostile index): ring, so that a writer that waits reads the status now and not when its limit ends
	pthread_mutex_unlock(&s->pm);
	if (took_all) dh_bell_ring(s->bell);
}
// Before the engine is made, so that a failure refuses the open: the buffer of one tick, the timer (suspended until pace_start), the lock, the capture file.
// An offscreen engine is always 48000 Hz with a period of 480 frames.
static int32_t pace_prepare(struct au *s)
{
	if (!s->clocked) return DH_OK;
	s->tick_frames = DH_AENG_OFFSCREEN_PERIOD;
	s->period_ns = (uint64_t)s->tick_frames * 1000000000ull / DH_AENG_OFFSCREEN_RATE;
	s->tbuf = calloc((size_t)s->tick_frames * s->d.channels, sizeof(float));
	if (!s->tbuf) return DH_E_LIMIT;
	s->tmr = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0));
	if (!s->tmr) { free(s->tbuf); s->tbuf = NULL; return DH_E_LIMIT; }
	pthread_mutex_init(&s->pm, 0); capture_open(s);
	return DH_OK;
}
// After the engine exists: arm and resume the timer prepared by pace_prepare.
static void pace_cancelled(void *ctx);
static void pace_start(struct au *s)
{
	if (!s->clocked || !s->tmr || s->t0) return;
	s->t0 = now_ns(); s->done_ticks = 0;
	dispatch_source_set_event_handler(s->tmr, ^{ pace_tick(s); }); // a block, not the _f form: ThreadSanitizer knows the ordering of the block handlers
	dispatch_source_set_cancel_handler(s->tmr, ^{ pace_cancelled(s); });
	dispatch_source_set_timer(s->tmr, dispatch_time(DISPATCH_TIME_NOW, (int64_t)s->period_ns), s->period_ns, s->period_ns / 10);
	dispatch_resume(s->tmr);
}

// The ring to ask the engine for: the guest's request is two blocks, and a device ring must hold max(2 * block, 2 * period + block).
// period 0: no device sink, or none found.
static uint32_t ring_size(uint32_t requested, uint32_t period)
{
	uint32_t need = period ? dh_aeng_ring_for(requested / 2 ? requested / 2 : 1, period) : 0;
	return need > requested ? need : requested;
}

// A device query channel: it holds no memory and no doorbell (the one in the request is released), and both reply entries are MACH_PORT_NULL.
static int32_t au_open_query(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state, uint32_t x)
{
	(void)ch;
	if (x != DHA_X_QUERY) return DH_E_INVAL;
	struct au *s = calloc(1, sizeof *s);
	if (!s) return DH_E_LIMIT;
	s->capfd = -1;
	pthread_mutex_init(&s->pub, 0); pthread_mutex_init(&s->lk, 0);
	// offscreen: the connection or the provider is; a test driver on a --test provider sees the real device (and may set the cache with hook 1)
	s->query = 1; s->off = !((q->provider_mode & DH_MODE_TEST) && (q->conn_flags & DH_TEST)) && ((q->conn_flags & DH_OFFSCREEN) || (q->provider_mode & DH_MODE_OFFSCREEN)); s->ch = ch;
	mach_port_deallocate(mach_task_self(), q->ports[0]);
	r->ports[0].name = MACH_PORT_NULL; r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND; r->ports[1].name = MACH_PORT_NULL; r->ports[1].disposition = MACH_MSG_TYPE_COPY_SEND;
	for (int i = 2; i < 9; i++) r->body[i] = 0;
	*state = s;
	atomic_fetch_add(&n_open, 1);
	return DH_OK;
}

static int32_t au_open(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state)
{
	const __typeof__(((dha_open *)0)->body) *b = q->body;
	dh_audio_desc d0, d; uint32_t x = b->xflags, fb, ring, rw, ro, off, silent = x & DHA_X_SILENT_DEVICE, testonly = x & (DHA_X_SLOW_START | DHA_X_FAIL_START | DHA_X_SLOW_PUBLISH | DHA_X_BIG_PERIOD);
	memcpy(&d0, &b->d, sizeof d0); // read once
	int32_t st;
	if (x & DHA_X_QUERY) return au_open_query(ch, q, r, state, x);
	if ((x & ~(uint32_t)(DHA_X_SILENT_DEVICE | DHA_X_SLOW_START | DHA_X_FAIL_START | DHA_X_SLOW_PUBLISH | DHA_X_BIG_PERIOD | DHA_X_FAST)) || ((x & DHA_X_FAST) && !(q->provider_mode & DH_MODE_TEST)) || ((silent || testonly) && (!(q->conn_flags & DH_TEST) || !(q->provider_mode & DH_MODE_TEST)))) return DH_E_INVAL;
	if ((st = dh_aeng_check(&d0))) return st;
	if (!dh_bell_target_ok(q->ports[0])) return DH_E_INVAL; // the core destroys the ports of a refused request: not released here
	off = !silent && ((q->conn_flags & DH_OFFSCREEN) || (q->provider_mode & DH_MODE_OFFSCREEN) || (x & DHA_X_BIG_PERIOD)); // BIG_PERIOD (test only): an offscreen channel
	uint32_t pending = !off || (testonly & ~(uint32_t)DHA_X_BIG_PERIOD); // a device channel, or a test one: the engine comes with dha_start
	d = d0; d.ring_frames = ring_size(d0.ring_frames, off ? (x & DHA_X_BIG_PERIOD ? 2048 : 0) : atomic_load(&cached_period)); // BIG_PERIOD: its ring is sized as if the device period were 2048, so it is larger than asked
	if (!(ring = dh_aeng_ring_frames(d.ring_frames))) return DH_E_INVAL;
	fb = dha_frame_bytes(d.channels, d.format); rw = dha_rw_bytes(ring, fb); ro = dha_ro_bytes(off);
	if ((st = dh_chan_reserve(ch, (uint64_t)rw + ro))) return st;
	struct au *s = calloc(1, sizeof *s);
	mach_port_t ent = MACH_PORT_NULL;
	dh_aeng *e = NULL;
	if (!s) return DH_E_LIMIT;
	s->capfd = -1;
	pthread_mutex_init(&s->pub, 0); pthread_mutex_init(&s->lk, 0);
	// Two memory objects: the cache mode belongs to the whole object, so a guest that may write one page of the ring can change it for all of it. What the provider
	// copies, zeroes or hands to CoreAudio (the clock page and the scratch area) and the tail word lie in an object the guest has no writable entry of.
	if ((st = dh_region_create(&s->reg, rw)) || (st = dh_region_create(&s->reg2, ro))) goto fail;
	s->made2 = 1;
	if ((st = dh_region_sub_readonly(&s->reg2, 0, ro, &ent))) goto fail;
	uint8_t *base = s->reg.addr, *base2 = s->reg2.addr;
	s->bell = q->ports[0]; s->page = (dha_clock_page *)(base2 + DHA_CLOCK_OFF);
	s->clocked = off && !(x & DHA_X_FAST);
	if (off && !s->clocked) { s->scratch = (float *)(base2 + DHA_SCRATCH_OFF); s->scratch_frames = DHA_SCRATCH_BYTES / (d.channels * 4); }
	s->cfg = (dh_aeng_cfg){ .sink = off ? DH_AENG_OFFSCREEN : DH_AENG_DEVICE, .flags = silent ? DH_AENG_MUTE : 0, .head = (const uint32_t *)(base + DHA_HEAD_OFF),
		.tail = (uint32_t *)(base2 + DHA_TAIL_OFF), .data = base + DHA_DATA_OFF, .data_bytes = (uint64_t)ring * fb, .space = off ? NULL : space, .ctx = s,
		.block_frames = d0.ring_frames / 2 ? d0.ring_frames / 2 : 1 };
	s->d = d; s->ring = ring; s->block = s->cfg.block_frames; s->xflags = x;
	if ((st = pace_prepare(s))) goto fail;
	if (!pending) { atomic_fetch_add(&n_creates, 1); if ((st = dh_aeng_create(&s->d, &s->cfg, &e))) goto fail; atomic_store_explicit(&s->e, e, memory_order_release); publish(s); pace_start(s); }
	s->st = pending ? ST_WAIT : ST_NONE;
	d = s->d;
	r->ports[0].name = s->reg.entry; r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND;
	r->ports[1].name = ent; r->ports[1].disposition = MACH_MSG_TYPE_MOVE_SEND;
	r->body[2] = ring; r->body[3] = pending ? 0 : d.rate_hz; r->body[4] = pending ? 0 : d.period_frames; r->body[5] = pending ? 0 : d.latency_us; r->body[6] = rw; r->body[7] = ro; r->body[8] = pending;
	s->ch = ch; *state = s;
	atomic_fetch_add(&n_open, 1);
	return DH_OK;
fail:
	if (ent != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), ent);
	if (s->tmr) { dispatch_source_cancel(s->tmr); dispatch_resume(s->tmr); dispatch_release(s->tmr); s->tmr = NULL; }
	if (s->tbuf) pthread_mutex_destroy(&s->pm);
	if (s->capfd >= 0) close(s->capfd);
	free(s->tbuf);
	dh_region_destroy(&s->reg); if (s->made2) dh_region_destroy(&s->reg2); pthread_mutex_destroy(&s->pub); pthread_mutex_destroy(&s->lk); free(s);
	return st;
}

static int32_t au_start(dh_chan *ch, struct au *s);
static int32_t au_device(dh_chan *ch, struct au *s, const dh_req *q, dh_rsp *r);
// The start queue: one serial queue for every audio start, so that guests make no threads and CoreAudio is entered by one at a time. A start that waits in it
// can be cancelled by close(). If CoreAudio hangs in one, the starts behind it stay queued: their clients get DH_E_TIMEOUT from their own call (10 s) and
// destroy their channel, which cancels the start; the control queue is not involved, so other kinds notice nothing. The hung one keeps its channel.
static dispatch_queue_t start_queue(void)
{
	static dispatch_queue_t q; static dispatch_once_t once;
	dispatch_once(&once, ^{ q = dispatch_queue_create("dh.audio.start", DISPATCH_QUEUE_SERIAL); });
	return q;
}
static void start_close(void *ctx);
static void start_run(void *ctx)
{
	struct au *s = ctx;
	dh_aeng *e = NULL;
	int32_t st = 0; uint32_t extra[3] = { 0 };
	pthread_mutex_lock(&s->lk); int cancel = s->closing; pthread_mutex_unlock(&s->lk);
	if (!cancel) {
		if (s->xflags & DHA_X_SLOW_START) usleep(500 * 1000);
		if (s->xflags & DHA_X_FAIL_START) st = DH_E_PROVIDER;
		else {
			uint32_t rate, period;
			if (s->cfg.sink == DH_AENG_DEVICE && !dh_aeng_device_info(&rate, &period)) {
				atomic_store(&cached_period, period);
				uint32_t need = dh_aeng_ring_for(s->block, period);
				if (need > s->ring) { extra[1] = need; goto answer; } // too small for this device: the client opens again, the open knows the period now
			}
			atomic_fetch_add(&n_creates, 1);
			st = dh_aeng_create(&s->d, &s->cfg, &e);
		}
	}
answer:
	// One owner rule: from the moment au_start queued it until the last lock below, s belongs to this queue (close() sees ST_QUEUED and leaves the end to us).
	// ST_DONE, set under lk as the LAST access to s, hands it back: after it a close may free s at once, so nothing below it touches s.
	pthread_mutex_lock(&s->lk);
	if (e) atomic_store_explicit(&s->e, e, memory_order_release);
	mach_port_t reply = s->reply; s->reply = MACH_PORT_NULL;
	int closing = s->closing;
	pthread_mutex_unlock(&s->lk);
	if (s->xflags & DHA_X_SLOW_PUBLISH) usleep(400 * 1000); // test only: the window in which a close used to free s under this function
	if (!st && e && !closing) { pace_start(s); publish(s); extra[0] = s->d.rate_hz; extra[1] = s->d.period_frames; extra[2] = s->d.latency_us; }
	dh_late_reply(reply, DHA_START + 100, closing ? DH_E_DISCONNECTED : st, extra, 3);
	atomic_fetch_sub(&n_starts, 1);
	pthread_mutex_lock(&s->lk); s->st = ST_DONE; closing = s->closing; pthread_mutex_unlock(&s->lk); // the last access to s
	if (closing) start_close(s); // close() left the end of the channel to us (it saw ST_QUEUED)
}
// Control queue. The held reply: dh_take_reply, then the start queue answers it.
static int32_t au_start(dh_chan *ch, struct au *s)
{
	mach_port_t rp;
	pthread_mutex_lock(&s->lk);
	if (s->st != ST_WAIT) { pthread_mutex_unlock(&s->lk); return DH_E_INVAL; } // a second start, or one that is not pending
	rp = dh_take_reply(ch); // not inside MACH_PORT_VALID: the macro uses its argument twice
	if (!MACH_PORT_VALID(rp)) { pthread_mutex_unlock(&s->lk); return DH_E_INVAL; }
	if (atomic_load(&n_starts) >= START_CAP) { pthread_mutex_unlock(&s->lk); dh_late_reply(rp, DHA_START + 100, DH_E_LIMIT, (uint32_t[3]){ 0 }, 3); return DH_E_LIMIT; }
	s->reply = rp; s->st = ST_QUEUED;
	atomic_fetch_add(&n_starts, 1);
	pthread_mutex_unlock(&s->lk);
	dispatch_async_f(start_queue(), s, start_run);
	return DH_OK; // ignored: the reply is held
}

// The device query. Offscreen and a filled cache answer at once; the first question holds its reply while the start queue asks CoreAudio.
static void device_answer(const dh_devinfo *di, uint32_t out[5]) { out[0] = di->flags; out[1] = di->rate_hz; out[2] = di->period_frames; out[3] = di->latency_frames; out[4] = di->generation; }
static void dev_run(void *ctx)
{
	struct au *s = ctx; // the same owner rule as start_run: ours until the last lock
	pthread_mutex_lock(&s->lk); int cancel = s->closing; uint32_t delay = s->fill_delay_ms; pthread_mutex_unlock(&s->lk);
	if (delay) usleep(delay * 1000); // test only: a CoreAudio that answers late
	if (!cancel) dh_devinfo_fill();
	pthread_mutex_lock(&s->lk);
	mach_port_t reply = s->reply; s->reply = MACH_PORT_NULL; int closing = s->closing;
	pthread_mutex_unlock(&s->lk);
	dh_devinfo di = { 0 }; uint32_t out[5] = { 0 };
	dh_devinfo_get(&di); device_answer(&di, out);
	dh_late_reply(reply, DHA_DEVICE + 100, closing ? DH_E_DISCONNECTED : DH_OK, out, 5);
	atomic_fetch_sub(&n_starts, 1);
	pthread_mutex_lock(&s->lk); s->st = ST_DONE; closing = s->closing; pthread_mutex_unlock(&s->lk); // the last access to s
	if (closing) start_close(s);
}
static int32_t au_device(dh_chan *ch, struct au *s, const dh_req *q, dh_rsp *r)
{
	uint32_t w[7]; dh_devinfo di; mach_port_t rp;
	if (!s->query) return DH_E_INVAL;
	memcpy(w, q->body, sizeof w); // handle, hook, flags, rate, period, latency, device id: read once
	if (w[1]) { // test only. 1: as if a CoreAudio listener had been called. 2: the next fill of this channel waits `flags` ms first, as if CoreAudio were slow. 3: set the device's buffer size to `flags` frames in this process, as another program of the process would
		if ((w[1] < 1 || w[1] > 3) || !(q->conn_flags & DH_TEST) || !(q->provider_mode & DH_MODE_TEST)) return DH_E_INVAL;
		if (w[1] == 1) dh_devinfo_set(w[6], w[2], w[3], w[4], w[5]);
		else if (w[1] == 3) { if (dh_devinfo_test_buffer(w[2])) return DH_E_UNSUPPORTED; }
		else { pthread_mutex_lock(&s->lk); s->fill_delay_ms = w[2] > 60000 ? 60000 : w[2]; pthread_mutex_unlock(&s->lk); }
	}
	if (s->off) { di = (dh_devinfo){ DH_AUDIO_DEVICE_PRESENT, 48000, 480, 0, 0 }; }
	else if (!dh_devinfo_get(&di)) {
		pthread_mutex_lock(&s->lk);
		if (s->st == ST_QUEUED) { pthread_mutex_unlock(&s->lk); return DH_E_TIMEOUT; } // one held reply per channel: an earlier question of this channel still waits for CoreAudio
		rp = dh_take_reply(ch); // not inside MACH_PORT_VALID: the macro uses its argument twice
		if (!MACH_PORT_VALID(rp)) { pthread_mutex_unlock(&s->lk); return DH_E_INVAL; }
		if (atomic_load(&n_starts) >= START_CAP) { pthread_mutex_unlock(&s->lk); dh_late_reply(rp, DHA_DEVICE + 100, DH_E_LIMIT, (uint32_t[5]){ 0 }, 5); return DH_E_LIMIT; }
		s->reply = rp; s->st = ST_QUEUED; atomic_fetch_add(&n_starts, 1);
		pthread_mutex_unlock(&s->lk);
		dispatch_async_f(start_queue(), s, dev_run);
		return DH_OK; // ignored: the reply is held
	}
	uint32_t out[5]; device_answer(&di, out);
	for (int i = 0; i < 5; i++) r->body[1 + i] = out[i];
	return DH_OK;
}

// Offscreen only. One pull per request, at most the scratch area, so no request holds the control queue long.
static int32_t au_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r)
{
	struct au *s = state;
	uint32_t frames, took = 0;
	int32_t st;
	if (q->id == DHA_START) return au_start(ch, s);
	if (q->id == DHA_DEVICE) return au_device(ch, s, q, r);
	memcpy(&frames, (const uint32_t *)q->body + 1, sizeof frames); // after the handle
	if (q->id != DHA_READ) return DH_E_INVAL;
	if (!s->scratch) return DH_E_UNSUPPORTED;
	if (!atomic_load_explicit(&s->e, memory_order_acquire)) return DH_E_INVAL; // its start has not finished
	if (!frames || frames > s->scratch_frames) return DH_E_INVAL;
	st = dh_aeng_pull(atomic_load_explicit(&s->e, memory_order_acquire), s->scratch, frames, &took);
	publish(s);
	if (took) dh_bell_ring(s->bell); // room for the writer
	r->body[1] = took;
	return st;
}

static void au_done(void *ctx)
{
	struct au *s = ctx;
	dh_chan *ch = s->ch;
	if (s->bell) mach_port_deallocate(mach_task_self(), s->bell);
	dh_region_destroy(&s->reg);
	dh_region_destroy(&s->reg2);
	pthread_mutex_destroy(&s->pub); pthread_mutex_destroy(&s->lk);
	if (s->tbuf) pthread_mutex_destroy(&s->pm);
	if (s->capfd >= 0) close(s->capfd);
	free(s->tbuf); free(s);
	atomic_fetch_add(&n_done, 1);
	dh_chan_closed(ch);
}
// Starts the engine's shutdown. If no thread can be made it is tried again, so that a flood cannot pin the channel for ever.
static void start_close(void *ctx);
static void pace_cancelled(void *ctx) { struct au *s = ctx; dispatch_release(s->tmr_dead); s->tmr_dead = NULL; start_close(s); }
static void start_close(void *ctx)
{
	struct au *s = ctx;
	dh_aeng *e = atomic_load_explicit(&s->e, memory_order_acquire);
	if (s->tmr) { // the offscreen clock ends first: after its cancel handler no tick runs or will run, and the engine can close
		dispatch_source_t t = s->tmr; int started = s->t0 != 0;
		s->tmr = NULL; s->tmr_dead = t;
		if (!started) {
			dispatch_source_set_cancel_handler(t, ^{ pace_cancelled(s); });
			dispatch_source_cancel(t);
			dispatch_resume(t); // prepared in pace_prepare, never resumed by pace_start
		} else {
			dispatch_source_cancel(t);
		}
		return;
	}
	if (!e) { au_done(s); return; } // the start never made an engine, or failed
	if (dh_aeng_close(e, au_done, s))
		dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), s, start_close);
}
static void au_close(dh_chan *ch, void *state)
{
	struct au *s = state;
	(void)ch; atomic_fetch_add(&n_close, 1);
	pthread_mutex_lock(&s->lk); s->closing = 1; int held = s->st == ST_QUEUED; pthread_mutex_unlock(&s->lk);
	if (!held) start_close(s); // else the start queue ends the channel when it gets to it, and answers the held reply
}

// The provider's counters, for the tests: what every audio channel must give back.
static int au_stats(char *buf, size_t n)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0, tc = 0;
	int refs = 0, entries = 0, recv = 0, threads = 0; thread_act_array_t th; task_vm_info_data_t vi; mach_msg_type_number_t c = TASK_VM_INFO_COUNT;
	if (mach_port_names(mach_task_self(), &nm, &nn, &ty, &nt)) return 0;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(mach_task_self(), nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN) { entries += k == IPC_OTYPE_NAMED_ENTRY; continue; }
		recv += !!(ty[i] & MACH_PORT_TYPE_RECEIVE);
		for (mach_port_right_t t = MACH_PORT_RIGHT_SEND; t <= MACH_PORT_RIGHT_DEAD_NAME; t++) if (!mach_port_get_refs(mach_task_self(), nm[i], t, &u)) refs += (int)u;
	}
	vm_deallocate(mach_task_self(), (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(mach_task_self(), (vm_address_t)ty, nt * sizeof *ty);
	if (!task_threads(mach_task_self(), &th, &tc)) {
		threads = (int)tc;
		for (unsigned i = 0; i < tc; i++) mach_port_deallocate(mach_task_self(), th[i]);
		vm_deallocate(mach_task_self(), (vm_address_t)th, tc * sizeof *th);
	}
	return snprintf(buf, n, "aopens=%d acloses=%d adone=%d astarts=%d acreates=%d arefs=%d arecv=%d aentries=%d athreads=%d avirt=%d aoverruns=%u acapstops=%u", atomic_load(&n_open), atomic_load(&n_close), atomic_load(&n_done), atomic_load(&n_starts), atomic_load(&n_creates), refs, recv, entries, threads,
		task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vi, &c) ? 0 : (int)(vi.virtual_size >> 20), atomic_load(&n_overruns), atomic_load(&n_capstops));
}

static const dh_msg_schema rows[] = DHA_ROWS;
const dh_channel_ops dh_audio_kind = { .name = "audio", .first_id = DH_ID_AUDIO_FIRST, .last_id = DH_ID_AUDIO_LAST, .open_id = DHA_OPEN, .destroy_id = DHA_DESTROY,
	.schema = rows, .n_schema = sizeof rows / sizeof *rows, .open = au_open, .control = au_control, .close = au_close, .stats = au_stats,
	.max_per_process = 16 }; // 16 of the 64 channels of a process: a program with many windows keeps room for sound, and the query channel of dh_audio_get_device counts too (DH_E_LIMIT can pass by itself: dh_channel.h)
