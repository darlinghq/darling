// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_channel: the audio kind of dh-provider (ids 1400 to 1599). Layout and wire: dh_audio_proto.h. One region per channel holds the ring (guest
// is the producer), the provider's tail word, a seqlock copy of the engine's clock and, offscreen, the scratch area read_offscreen fills.
// The engine is pulled by the device, so the guest never rings the provider and there is no provider doorbell: the reply carries two memory entries.
#include "dh_audio_engine.h"
#include "dh_audio_proto.h"
#include "dh_bell.h"
#include "dh_channel.h"
#include "dh_region.h"
#include <dispatch/dispatch.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FL_OFF = 1 };
static atomic_int n_open, n_close, n_done;
struct au {
	dh_chan *ch;
	dh_region reg;
	mach_port_t bell;                  // the guest's space doorbell, one send right
	_Atomic(dh_aeng *) e;              // set once the engine exists; a space callback that comes earlier only rings
	pthread_mutex_t pub;               // one writer of the clock page: the engine's worker, the control queue
	dha_clock_page *page;
	float *scratch;
	uint32_t seq, scratch_frames;      // seq: ours, the page is never read back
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

// The ring to ask the engine for: the guest's request is two blocks, and a device ring must hold max(2 * block, 2 * period + block).
// period 0: no device sink, or none found.
static uint32_t ring_size(uint32_t requested, uint32_t period)
{
	uint32_t need = period ? dh_aeng_ring_for(requested / 2 ? requested / 2 : 1, period) : 0;
	return need > requested ? need : requested;
}
// The device's period in frames at the rate the stream runs at, which is the device's; 0 without a device.
static uint32_t device_period(void) { uint32_t rate, period; return dh_aeng_device_info(&rate, &period) ? 0 : period; }

static int32_t au_open(dh_chan *ch, const dh_req *q, dh_rsp *r, void **state)
{
	const __typeof__(((dha_open *)0)->body) *b = q->body;
	dh_audio_desc d0, d; uint32_t x = b->xflags, fb, ring, rw, ro, off, silent = x & DHA_X_SILENT_DEVICE, reserved = 0;
	memcpy(&d0, &b->d, sizeof d0); // read once
	int32_t st;
	if ((x & ~(uint32_t)DHA_X_SILENT_DEVICE) || (silent && (!(q->conn_flags & DH_TEST) || !(q->provider_mode & DH_MODE_TEST)))) return DH_E_INVAL;
	if ((st = dh_aeng_check(&d0))) return st;
	off = !silent && ((q->conn_flags & DH_OFFSCREEN) || (q->provider_mode & DH_MODE_OFFSCREEN));
	uint32_t period = off ? 0 : device_period();
	for (int tries = 0;; tries++) {
		d = d0; d.ring_frames = ring_size(d0.ring_frames, period);
		if (!(ring = dh_aeng_ring_frames(d.ring_frames))) return DH_E_INVAL;
		fb = dha_frame_bytes(d.channels, d.format); rw = dha_rw_bytes(ring, fb); ro = dha_ro_bytes(off);
		if ((uint64_t)rw + ro > reserved && (st = dh_chan_reserve(ch, (uint64_t)rw + ro - reserved))) return st; // only the growth of a second try is charged
		reserved = rw + ro;
		struct au *s = calloc(1, sizeof *s);
		mach_port_t ent = MACH_PORT_NULL;
		dh_aeng *e = NULL;
		if (!s) return DH_E_LIMIT;
		pthread_mutex_init(&s->pub, 0);
		if ((st = dh_region_create(&s->reg, (uint64_t)rw + ro)) || (st = dh_region_sub_readonly(&s->reg, rw, ro, &ent))) goto fail;
		uint8_t *base = s->reg.addr;
		s->bell = q->ports[0]; s->page = (dha_clock_page *)(base + rw + DHA_CLOCK_OFF);
		if (off) { s->scratch = (float *)(base + rw + DHA_SCRATCH_OFF); s->scratch_frames = DHA_SCRATCH_BYTES / (d.channels * 4); }
		dh_aeng_cfg cfg = { .sink = off ? DH_AENG_OFFSCREEN : DH_AENG_DEVICE, .flags = silent ? DH_AENG_MUTE : 0, .head = (const uint32_t *)(base + DHA_HEAD_OFF),
			.tail = (uint32_t *)(base + rw + DHA_TAIL_OFF), .data = base + DHA_DATA_OFF, .data_bytes = (uint64_t)ring * fb, .space = off ? NULL : space, .ctx = s,
			.block_frames = d0.ring_frames / 2 ? d0.ring_frames / 2 : 1 };
		if ((st = dh_aeng_create(&d, &cfg, &e))) goto fail;
		atomic_store_explicit(&s->e, e, memory_order_release);
		publish(s);
		r->ports[0].name = s->reg.entry; r->ports[0].disposition = MACH_MSG_TYPE_COPY_SEND;
		r->ports[1].name = ent; r->ports[1].disposition = MACH_MSG_TYPE_MOVE_SEND;
		r->body[2] = d.ring_frames; r->body[3] = d.rate_hz; r->body[4] = d.period_frames; r->body[5] = d.latency_us; r->body[6] = rw; r->body[7] = ro;
		s->ch = ch; *state = s;
		atomic_fetch_add(&n_open, 1);
		return DH_OK;
fail:
		if (ent != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), ent);
		dh_region_destroy(&s->reg); pthread_mutex_destroy(&s->pub); free(s);
		if (st != DH_E_INVAL || off || tries) return st;
		period = device_period(); // the default device may have changed since the first look: once more
	}
}

// Offscreen only. One pull per request, at most the scratch area, so no request holds the control queue long.
static int32_t au_control(dh_chan *ch, void *state, const dh_req *q, dh_rsp *r)
{
	struct au *s = state;
	uint32_t frames, took = 0;
	int32_t st;
	(void)ch;
	memcpy(&frames, (const uint32_t *)q->body + 1, sizeof frames); // after the handle
	if (q->id != DHA_READ) return DH_E_INVAL;
	if (!s->scratch) return DH_E_UNSUPPORTED;
	if (!frames || frames > s->scratch_frames) return DH_E_INVAL;
	st = dh_aeng_pull(atomic_load_explicit(&s->e, memory_order_relaxed), s->scratch, frames, &took);
	publish(s);
	if (took) dh_bell_ring(s->bell); // room for the writer
	r->body[1] = took;
	return st;
}

static void au_done(void *ctx)
{
	struct au *s = ctx;
	dh_chan *ch = s->ch;
	mach_port_deallocate(mach_task_self(), s->bell);
	dh_region_destroy(&s->reg);
	pthread_mutex_destroy(&s->pub);
	free(s);
	atomic_fetch_add(&n_done, 1);
	dh_chan_closed(ch);
}
// Starts the engine's shutdown. If no thread can be made it is tried again, so that a flood cannot pin the channel for ever.
static void start_close(void *ctx)
{
	struct au *s = ctx;
	if (dh_aeng_close(atomic_load_explicit(&s->e, memory_order_relaxed), au_done, s))
		dispatch_after_f(dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC), dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), s, start_close);
}
static void au_close(dh_chan *ch, void *state) { (void)ch; atomic_fetch_add(&n_close, 1); start_close(state); }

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
	return snprintf(buf, n, "aopens=%d acloses=%d adone=%d arefs=%d arecv=%d aentries=%d athreads=%d avirt=%d", atomic_load(&n_open), atomic_load(&n_close), atomic_load(&n_done), refs, recv, entries, threads,
		task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vi, &c) ? 0 : (int)(vi.virtual_size >> 20));
}

static const dh_msg_schema rows[] = DHA_ROWS;
const dh_channel_ops dh_audio_kind = { .name = "audio", .first_id = DH_ID_AUDIO_FIRST, .last_id = DH_ID_AUDIO_LAST, .open_id = DHA_OPEN, .destroy_id = DHA_DESTROY,
	.schema = rows, .n_schema = sizeof rows / sizeof *rows, .open = au_open, .control = au_control, .close = au_close, .stats = au_stats };
