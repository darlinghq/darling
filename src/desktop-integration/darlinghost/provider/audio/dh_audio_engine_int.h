// SPDX-License-Identifier: GPL-3.0-only
// Private to the engine: its state and the two seams between the common part and the CoreAudio sink.
#ifndef DH_AUDIO_ENGINE_INT_H
#define DH_AUDIO_ENGINE_INT_H
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include "dh_audio_engine.h"
#include "dh_ring.h"

#define DH_AENG_CHUNK 256u /* frames converted at a time; the scratch lives on the callback's stack */

struct dh_aeng {
	dh_ring ring;    // consumer side: used only by the puller (callback, or the offscreen caller)
	uint32_t channels, format, sink, flags, frame_bytes, rate, period, latency_frames;
	dh_aeng_space_fn space; void *ctx;
	// Puller-private running counters; the snapshot below is what others read.
	uint64_t frames, consumed;
	uint32_t underruns;
	uint32_t tb_numer, tb_denom;
	uint64_t dev_next; double prev_end; int have_prev; // device block accounting, see dh_aeng_dev_block
	// The clock: a seqlock with one writer (the puller), see dh_audio_engine.c.
	atomic_uint seq;
	atomic_ullong c_ticks, c_frames, c_consumed;
	atomic_uint c_underruns;
	atomic_int dead, stop;
	semaphore_t sem; // the callback signals it, the worker waits
	pthread_t worker; int have_worker;
	void *dev; // the CoreAudio sink, or NULL
};

// The puller's one entry: fills `frames` frames of out_ch float channels, counts, publishes the clock at (ticks, devframes). The ring
// count published is the one before the pull if at_start (a device block), else the one after it (an offscreen block).
uint32_t dh_aeng_run(dh_aeng *e, float *out, uint32_t frames, uint32_t out_ch, uint64_t ticks, uint64_t devframes, int at_start);
uint32_t dh_aeng_dev_block(dh_aeng *e, float *out, uint32_t frames, uint32_t out_ch, uint64_t ticks, double st, int st_valid);

// What the engine takes and must give back: heap blocks, semaphores, threads and audio units. The test builds count each one (nothing in the
// product: the counting calls compile away), so that a test can demand an exact balance of 0 after every close. dh_aeng_planted says which
// release the test build skips in the destroy under way (the planted leak of a red proof); it is set by destroy, so it serves one close at a time.
enum { DH_AENG_LIVE_BLOCK, DH_AENG_LIVE_SEM, DH_AENG_LIVE_THREAD, DH_AENG_LIVE_UNIT, DH_AENG_LIVE_N };
#ifdef DH_AENG_TEST_HOOKS
extern atomic_long dh_aeng_live[DH_AENG_LIVE_N];
extern atomic_int dh_aeng_plant_kind, dh_aeng_plant_every, dh_aeng_planted;
#define AENG_COUNT(k, n) ((void)atomic_fetch_add(&dh_aeng_live[k], (n)))
#define AENG_SKIP(k) (atomic_load(&dh_aeng_planted) == (k) + 1)
#else
#define AENG_COUNT(k, n) ((void)0)
#define AENG_SKIP(k) 0
#endif
static inline void *aeng_calloc(size_t n) { void *p = calloc(1, n); if (p) AENG_COUNT(DH_AENG_LIVE_BLOCK, 1); return p; }
static inline void *aeng_malloc(size_t n) { void *p = malloc(n); if (p) AENG_COUNT(DH_AENG_LIVE_BLOCK, 1); return p; }
static inline void aeng_free(void *p) { if (!p) return; if (AENG_SKIP(DH_AENG_LIVE_BLOCK)) return; AENG_COUNT(DH_AENG_LIVE_BLOCK, -1); free(p); }

// Test hook points (DH_AENG_TEST_HOOKS builds only): the worker before it drains the semaphore; destroy after the join, after the
// semaphore is gone, after the free (e is NULL there). dh_aeng_probe_fake replaces the device probe.
enum { DH_AENG_HOOK_BEFORE_DRAIN = 1, DH_AENG_HOOK_JOINED, DH_AENG_HOOK_SEM_DESTROYED, DH_AENG_HOOK_FREED };
#ifdef DH_AENG_TEST_HOOKS
extern void (*dh_aeng_hook)(dh_aeng *e, int point);
extern int32_t (*dh_aeng_probe_fake)(uint32_t *rate, uint32_t *period, uint32_t *latency);
extern atomic_int dh_aeng_signal_errors, dh_aeng_force_abort, dh_aeng_forced_call;
#endif

// dh_audio_device.c. probe: the device's rate, period and latency in frames. open starts the unit; stop ends the callbacks for good.
int32_t dh_aeng_dev_probe(uint32_t *rate, uint32_t *period, uint32_t *latency);
int32_t dh_aeng_dev_open(dh_aeng *e);
void dh_aeng_dev_stop(dh_aeng *e);
#endif
