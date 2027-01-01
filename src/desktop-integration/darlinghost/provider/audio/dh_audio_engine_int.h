// SPDX-License-Identifier: GPL-3.0-only
// Private to the engine: its state and the two seams between the common part and the CoreAudio sink.
#ifndef DH_AUDIO_ENGINE_INT_H
#define DH_AUDIO_ENGINE_INT_H
#include <mach/mach.h>
#include <pthread.h>
#include <stdatomic.h>
#include "dh_audio_engine.h"
#include "dh_ring.h"

#define DH_AENG_CHUNK 256u /* frames converted at a time; the scratch lives on the callback's stack */

struct dh_aeng {
	dh_ring ring;    // consumer side: used only by the puller (callback, or the offscreen caller)
	uint32_t channels, format, sink, flags, frame_bytes, rate, period, latency_frames, target_frames;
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

// dh_audio_device.c. probe: the device's rate, period and latency in frames. open starts the unit; stop ends the callbacks for good.
int32_t dh_aeng_dev_probe(uint32_t *rate, uint32_t *period, uint32_t *latency);
int32_t dh_aeng_dev_open(dh_aeng *e);
void dh_aeng_dev_stop(dh_aeng *e);
#endif
