// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_engine: the part common to both sinks: validation, conversion, the pull, the clock and the life of the engine.
#include "dh_audio_engine_int.h"
#include <mach/mach_time.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_CHANNELS = 8 };

// Test seams, compiled only into the test builds: a hook at the points where an ordering bug would need a delay to show, and a fake
// device probe. The product has neither.
#ifdef DH_AENG_TEST_HOOKS
void (*dh_aeng_hook)(dh_aeng *e, int point);
int32_t (*dh_aeng_probe_fake)(uint32_t *rate, uint32_t *period, uint32_t *latency);
// error returns of semaphore_signal in the callback; a forced abort of the worker's wait; what the worker did with the forced one (1 called, 2 not)
atomic_int dh_aeng_signal_errors, dh_aeng_force_abort, dh_aeng_forced_call;
atomic_long dh_aeng_live[DH_AENG_LIVE_N];
atomic_int dh_aeng_plant_kind, dh_aeng_plant_every, dh_aeng_planted; // plant: skip one release (kind 1..4 = block, sem, thread, unit) in every Nth destroy
static atomic_int plant_count;
static void plant_tick(void) { int n = atomic_load(&dh_aeng_plant_every); atomic_store(&dh_aeng_planted, n > 0 && atomic_fetch_add(&plant_count, 1) % n == n - 1 ? atomic_load(&dh_aeng_plant_kind) : 0); }
#define HOOK(e, p) do { void (*h_)(dh_aeng *, int) = __atomic_load_n(&dh_aeng_hook, __ATOMIC_SEQ_CST); if (h_) h_(e, p); } while (0)
static int32_t probe(uint32_t *rate, uint32_t *period, uint32_t *latency) { int32_t (*f)(uint32_t *, uint32_t *, uint32_t *) = __atomic_load_n(&dh_aeng_probe_fake, __ATOMIC_SEQ_CST); return f ? f(rate, period, latency) : dh_aeng_dev_probe(rate, period, latency); }
#else
#define HOOK(e, p) ((void)0)
#define plant_tick() ((void)0)
#define probe dh_aeng_dev_probe
#endif

uint32_t dh_aeng_ring_frames(uint32_t n) {
	uint32_t g = DH_AENG_MIN_RING;
	if (n < DH_AENG_MIN_RING || n > DH_AENG_MAX_RING) return 0;
	while (g < n) g <<= 1;
	return g;
}

uint32_t dh_aeng_ring_for(uint32_t block, uint32_t period) {
	uint64_t a = 2ull * block, b = 2ull * period + block, r = a > b ? a : b;
	return r > 0xffffffffull ? 0xffffffffu : (uint32_t)r;
}

int32_t dh_aeng_device_info(uint32_t *rate_hz, uint32_t *period_frames) {
	uint32_t rate, period, latency;
	int32_t r;
	if (!rate_hz || !period_frames) return DH_E_INVAL;
	*rate_hz = *period_frames = 0;
	if ((r = probe(&rate, &period, &latency))) return r;
	*rate_hz = rate; *period_frames = period;
	return DH_OK;
}

int32_t dh_aeng_check(const dh_audio_desc *d) {
	if (!d || d->flags || d->latency_us > DH_AENG_MAX_TARGET_US || !dh_aeng_ring_frames(d->ring_frames)) return DH_E_INVAL;
	if (!d->channels || d->channels > MAX_CHANNELS) return DH_E_INVAL;
	if (d->channels > 2) return DH_E_UNSUPPORTED;
	if (d->format < DH_AFMT_S16LE || d->format > DH_AFMT_F32BE) return DH_E_UNSUPPORTED;
	return DH_OK;
}

static uint32_t sample_bytes(uint32_t format) { return format == DH_AFMT_S16LE || format == DH_AFMT_S16BE ? 2 : 4; }

// The content is the guest's: a sample that is not a number plays as 0, a loud one is clamped.
static inline float sane(float x) {
	x = x > 1.0f ? 1.0f : x < -1.0f ? -1.0f : x;
	return x != x ? 0.0f : x;
}
static inline float sample(const uint8_t *p, uint32_t format) {
	if (sample_bytes(format) == 2) {
		uint16_t v; memcpy(&v, p, 2);
		if (format == DH_AFMT_S16BE) v = __builtin_bswap16(v);
		return (float)(int16_t)v * (1.0f / 32768.0f);
	}
	uint32_t v; float f; memcpy(&v, p, 4);
	if (format == DH_AFMT_F32BE) v = __builtin_bswap32(v);
	memcpy(&f, &v, 4);
	return sane(f);
}
// Mono is played on every output channel.
static void convert(const dh_aeng *e, const uint8_t *in, uint32_t n, float *out, uint32_t out_ch) {
	uint32_t sb = sample_bytes(e->format);
	for (uint32_t i = 0; i < n; i++)
		for (uint32_t c = 0; c < out_ch; c++)
			out[(size_t)i * out_ch + c] = sample(in + (size_t)i * e->frame_bytes + (c < e->channels ? c : 0) * sb, e->format);
}

// Seqlock, one writer (the puller), any number of readers, no lock and no allocation in the writer. The fields are relaxed atomics, so
// a torn read is not a data race; what makes a snapshot consistent is the sequence word. The writer makes it odd, then a release fence
// keeps the field stores after that store (on arm64 a dmb ish, which orders earlier loads and stores before later stores); the last
// store is a release store, so a reader that sees the even value sees the fields. The reader's acquire load of the first word keeps
// its field loads after it, and its acquire fence keeps them before the second load. If both words are equal and even, no write
// overlapped the reads. arm64 needs both fences: its loads and stores reorder freely.
static void publish(dh_aeng *e, uint64_t ticks, uint64_t frames, uint64_t consumed) {
	uint32_t s = atomic_load_explicit(&e->seq, memory_order_relaxed);
	atomic_store_explicit(&e->seq, s + 1, memory_order_relaxed);
	atomic_thread_fence(memory_order_release);
	atomic_store_explicit(&e->c_ticks, ticks, memory_order_relaxed);
	atomic_store_explicit(&e->c_frames, frames, memory_order_relaxed);
	atomic_store_explicit(&e->c_consumed, consumed, memory_order_relaxed);
	atomic_store_explicit(&e->c_underruns, e->underruns, memory_order_relaxed);
	atomic_store_explicit(&e->seq, s + 2, memory_order_release);
}

int32_t dh_aeng_clock_get(const dh_aeng *e, dh_aeng_clock *c) {
	dh_aeng *w = (dh_aeng *)e; // the atomics are the only thing touched
	uint32_t s1, s2;
	if (!e || !c) return DH_E_INVAL;
	for (;;) {
		s1 = atomic_load_explicit(&w->seq, memory_order_acquire);
		if (s1 & 1) { sched_yield(); continue; }
		c->ticks = atomic_load_explicit(&w->c_ticks, memory_order_relaxed);
		c->frames = atomic_load_explicit(&w->c_frames, memory_order_relaxed);
		c->consumed = atomic_load_explicit(&w->c_consumed, memory_order_relaxed);
		c->underruns = atomic_load_explicit(&w->c_underruns, memory_order_relaxed);
		atomic_thread_fence(memory_order_acquire);
		s2 = atomic_load_explicit(&w->seq, memory_order_relaxed);
		if (s1 == s2) break;
	}
	c->rate_hz = e->rate; c->period_frames = e->period; c->latency_frames = e->latency_frames;
	c->timebase_numer = e->tb_numer; c->timebase_denom = e->tb_denom;
	return DH_OK;
}

void dh_aeng_clock_pack(const dh_aeng_clock *c, dh_audio_clock_t *o) {
	*o = (dh_audio_clock_t){ (uint32_t)c->ticks, (uint32_t)(c->ticks >> 32), (uint32_t)c->frames, (uint32_t)(c->frames >> 32),
		(uint32_t)c->consumed, (uint32_t)(c->consumed >> 32), c->rate_hz, c->period_frames, c->latency_frames, c->timebase_numer,
		c->timebase_denom, c->underruns };
}

int32_t dh_aeng_status(const dh_aeng *e) { return e && !atomic_load_explicit(&((dh_aeng *)e)->dead, memory_order_acquire) ? DH_OK : DH_E_DISCONNECTED; }

// Everything a callback does: no lock, no allocation, no logging. The ring's peer is hostile, so an index that breaks the rules ends
// the stream (dead) and the rest is silence. A short pull is one underrun.
uint32_t dh_aeng_run(dh_aeng *e, float *out, uint32_t frames, uint32_t out_ch, uint64_t ticks, uint64_t devframes, int at_start) {
	uint8_t scratch[DH_AENG_CHUNK * 8];
	uint64_t before = e->consumed;
	uint32_t done = 0, was_dead = atomic_load_explicit(&e->dead, memory_order_acquire);
	while (!was_dead && done < frames) {
		uint32_t want = frames - done < DH_AENG_CHUNK ? frames - done : DH_AENG_CHUNK, got = 0;
		if (dh_ring_pop(&e->ring, scratch, want, &got)) { atomic_store_explicit(&e->dead, 1, memory_order_release); break; }
		convert(e, scratch, got, out + (size_t)done * out_ch, out_ch);
		done += got;
		if (got < want) break;
	}
	if (done < frames) memset(out + (size_t)done * out_ch, 0, (size_t)(frames - done) * out_ch * sizeof(float));
	if (!atomic_load_explicit(&e->dead, memory_order_relaxed) && done < frames) e->underruns++;
	e->consumed += done;
	publish(e, ticks, devframes, at_start ? before : e->consumed);
	// The worker is woken by a callback that consumed frames, by the end of the stream, and by an underrun (once per callback, so about once
	// per period): a channel that copies the clock to the guest then sees frames, ticks and underruns move while nothing is consumed.
	if (e->have_worker && (done || (done < frames && !was_dead && !atomic_load_explicit(&e->dead, memory_order_relaxed)) || (!was_dead && atomic_load_explicit(&e->dead, memory_order_relaxed)))) {
		kern_return_t k = semaphore_signal(e->sem);
#ifdef DH_AENG_TEST_HOOKS
		if (k != KERN_SUCCESS) atomic_fetch_add(&dh_aeng_signal_errors, 1); // the semaphore is gone while the unit still runs
#else
		(void)k;
#endif
	}
	return done;
}

// The device sink's block. `st` is the output unit's sample time of the block's first frame. Device frames are counted here, from 0: a
// gap in st (up to one second of frames) is added, a restart (st backwards, or a jump over a second, as when the default device
// changes) adds nothing, so `frames` never goes back. The pair published is that of the block's START: the frame, and the ring count
// before this pull, so that consumed <= frames always holds and the silence played so far is frames - consumed.
uint32_t dh_aeng_dev_block(dh_aeng *e, float *out, uint32_t frames, uint32_t out_ch, uint64_t ticks, double st, int st_valid) {
	uint64_t f = e->dev_next;
	uint32_t got;
	if (st_valid && st >= 0) {
		if (e->have_prev && st - e->prev_end >= 1.0 && st - e->prev_end <= (double)e->rate) f += (uint64_t)(st - e->prev_end);
		e->prev_end = st + frames; e->have_prev = 1;
	} else e->have_prev = 0;
	e->dev_next = f + frames;
	got = dh_aeng_run(e, out, frames, out_ch, ticks, f, 1);
	if (e->flags & DH_AENG_MUTE) memset(out, 0, (size_t)frames * out_ch * sizeof(float)); // after the pull: the ring is consumed and the clock goes on
	return got;
}

static uint64_t frames_to_ns(uint64_t f, uint32_t rate) { return f / rate * 1000000000ull + f % rate * 1000000000ull / rate; }

int32_t dh_aeng_pull(dh_aeng *e, float *out, uint32_t frames, uint32_t *took) {
	if (took) *took = 0;
	if (!e || !out || !took || e->sink != DH_AENG_OFFSCREEN) return DH_E_INVAL;
	e->frames += frames; // device frames: the silence of an underrun included
	*took = dh_aeng_run(e, out, frames, e->channels, frames_to_ns(e->frames, e->rate), e->frames, 0);
	return dh_aeng_status(e);
}

static void *worker_main(void *p) {
	dh_aeng *e = p;
	for (;;) {
		kern_return_t kr;
		int signalled, call;
		if (atomic_load_explicit(&e->stop, memory_order_acquire)) break;
		kr = semaphore_wait(e->sem);
#ifdef DH_AENG_TEST_HOOKS
		int forced = atomic_exchange(&dh_aeng_force_abort, 0);
		if (forced) kr = KERN_ABORTED;
#endif
		if (atomic_load_explicit(&e->stop, memory_order_acquire)) break;
		HOOK(e, DH_AENG_HOOK_BEFORE_DRAIN);
		// One call covers every signal so far. A signal that comes during the call is not drained: the next wait returns at once.
		// The drain may eat the signal of close(), which sets stop first: so stop is read again before anything waits.
		// A wait that was aborted (a signal of the process) took nothing, but what the drain finds is a real wake-up.
		signalled = kr == KERN_SUCCESS;
		while (semaphore_timedwait(e->sem, (mach_timespec_t){ 0, 0 }) == KERN_SUCCESS) signalled = 1;
		if (atomic_load_explicit(&e->stop, memory_order_acquire)) break;
		call = signalled && e->space;
#ifdef DH_AENG_TEST_HOOKS
		if (forced) atomic_store(&dh_aeng_forced_call, call ? 1 : 2);
#endif
		if (call) e->space(e->ctx);
	}
	return NULL;
}

static void destroy(dh_aeng *e) {
	plant_tick();
	dh_aeng_dev_stop(e); // after this the callback cannot fire
	if (e->have_worker) {
		atomic_store_explicit(&e->stop, 1, memory_order_release);
		semaphore_signal(e->sem);
		if (!AENG_SKIP(DH_AENG_LIVE_THREAD)) { pthread_join(e->worker, NULL); AENG_COUNT(DH_AENG_LIVE_THREAD, -1); }
		e->have_worker = 0;
	}
	HOOK(e, DH_AENG_HOOK_JOINED);
	if (e->sem && !AENG_SKIP(DH_AENG_LIVE_SEM)) { semaphore_destroy(mach_task_self(), e->sem); AENG_COUNT(DH_AENG_LIVE_SEM, -1); }
	HOOK(e, DH_AENG_HOOK_SEM_DESTROYED);
	aeng_free(e);
	HOOK(NULL, DH_AENG_HOOK_FREED);
}

int32_t dh_aeng_create(dh_audio_desc *d, const dh_aeng_cfg *cfg, dh_aeng **out) {
	uint32_t rate = DH_AENG_OFFSCREEN_RATE, period = DH_AENG_OFFSCREEN_PERIOD, latency = 0, granted, fb;
	uint64_t target, dev_us;
	dh_audio_desc in;
	dh_aeng *e;
	int32_t r;
	if (out) *out = NULL;
	if (!d || !cfg || !out) return DH_E_INVAL;
	in = *d; // read once; the caller's struct is not used again until the end
	if ((r = dh_aeng_check(&in))) return r;
	granted = dh_aeng_ring_frames(in.ring_frames);
	fb = in.channels * sample_bytes(in.format);
	if ((cfg->sink != DH_AENG_OFFSCREEN && cfg->sink != DH_AENG_DEVICE) || (cfg->flags & ~DH_AENG_MUTE) || !cfg->head || !cfg->tail || !cfg->data ||
	    cfg->data_bytes < (uint64_t)granted * fb || (cfg->sink == DH_AENG_DEVICE && !cfg->space) ||
	    (cfg->sink == DH_AENG_OFFSCREEN && cfg->flags))
		return DH_E_INVAL;
	if (cfg->sink == DH_AENG_DEVICE && (r = probe(&rate, &period, &latency))) return r;
	target = (uint64_t)in.latency_us * rate / 1000000u;
	if (target > granted) return DH_E_INVAL;
	// the device reads the ring a period at a time, and the writer adds a block at a time: less than both is an underrun in every cycle
	if (cfg->sink == DH_AENG_DEVICE && (!cfg->block_frames || (uint64_t)period + cfg->block_frames > granted)) return DH_E_INVAL;
	if (!(e = aeng_calloc(sizeof *e))) return DH_E_LIMIT;
	e->channels = in.channels; e->format = in.format; e->sink = cfg->sink; e->flags = cfg->flags; e->frame_bytes = fb;
	e->rate = rate; e->period = period; e->latency_frames = latency;
	e->space = cfg->space; e->ctx = cfg->ctx;
	e->tb_numer = e->tb_denom = 1;
	if (cfg->sink == DH_AENG_DEVICE) {
		mach_timebase_info_data_t tb;
		mach_timebase_info(&tb);
		e->tb_numer = tb.numer; e->tb_denom = tb.denom;
	}
	// cfg->head is only ever read through dh_ring_load; the consumer writes the tail alone
	if ((r = dh_ring_init(&e->ring, DH_RING_CONSUMER, (uint32_t *)cfg->head, cfg->tail, cfg->data, granted, fb))) { aeng_free(e); return r; }
	if (cfg->sink == DH_AENG_DEVICE) {
		if (semaphore_create(mach_task_self(), &e->sem, SYNC_POLICY_FIFO, 0) != KERN_SUCCESS) { e->sem = 0; destroy(e); return DH_E_LIMIT; }
		AENG_COUNT(DH_AENG_LIVE_SEM, 1);
		if (pthread_create(&e->worker, NULL, worker_main, e)) { destroy(e); return DH_E_LIMIT; }
		AENG_COUNT(DH_AENG_LIVE_THREAD, 1);
		e->have_worker = 1;
		if ((r = dh_aeng_dev_open(e))) { destroy(e); return r; }
	}
	d->ring_frames = granted; d->rate_hz = rate; d->period_frames = period;
	dev_us = (uint64_t)latency * 1000000u / rate + in.latency_us; // target plus the device's own latency
	d->latency_us = dev_us > 0xffffffffu ? 0xffffffffu : (uint32_t)dev_us;
	*out = e;
	return DH_OK;
}

typedef struct { dh_aeng *e; dh_aeng_done_fn done; void *ctx; } closing;
static void *closer_main(void *p) {
	closing c = *(closing *)p;
	aeng_free(p);
	destroy(c.e);
	AENG_COUNT(DH_AENG_LIVE_THREAD, -1); // this thread has nothing left to give back; only the callback below runs after it
	if (c.done) c.done(c.ctx);
	return NULL;
}

int32_t dh_aeng_close(dh_aeng *e, dh_aeng_done_fn done, void *ctx) {
	pthread_attr_t a;
	pthread_t t;
	closing *c;
	int rc;
	if (!e) return DH_E_INVAL;
	if (!(c = aeng_malloc(sizeof *c))) return DH_E_LIMIT;
	*c = (closing){ e, done, ctx };
	pthread_attr_init(&a);
	pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
	AENG_COUNT(DH_AENG_LIVE_THREAD, 1);
	rc = pthread_create(&t, &a, closer_main, c);
	pthread_attr_destroy(&a);
	if (rc) { AENG_COUNT(DH_AENG_LIVE_THREAD, -1); aeng_free(c); return DH_E_LIMIT; }
	return DH_OK;
}
