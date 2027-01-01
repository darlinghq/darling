/* SPDX-License-Identifier: GPL-3.0-only */
/* The vdec decode engine: a feed thread (records in, VideoToolbox) and a deliver thread (frames out, into slots). Host code.
 * It talks to its transport only through vdec_io, so the rings (T5) and the tests' in-process fake plug in alike. The flag, kind
 * and status values equal DH_VREC_*, DH_VFRAME_* and DH_E_* in darlinghost.h. */
#ifndef VDEC_ENGINE_H
#define VDEC_ENGINE_H

#include "vdec_fmt.h"

#define VDEC_REC_KEYFRAME 0x1u
/* Drains VT, then decodes the record with ResetDecoderBeforeDecoding. That discards the references, so on a non-sync sample every
 * frame until the next keyframe comes back DROPPED with VT's status (-12909); put it on a keyframe. */
#define VDEC_REC_DISCONTINUITY 0x2u
#define VDEC_REC_END 0x4u
#define VDEC_REC_BARRIER 0x8u
#define VDEC_REC_FORMAT 0x10u
#define VDEC_FRAME_FRAME 1u
#define VDEC_FRAME_DROPPED 2u
#define VDEC_FRAME_BARRIER 3u
#define VDEC_FF_DROPPED 0x1u
#define VDEC_FF_KEYFRAME 0x2u
/* Only on the one DROPPED descriptor that ends a poisoned ring (token 0, status VDEC_E_INVAL, after every frame in flight): a
 * rejected record with token 0 looks the same without it. */
#define VDEC_FF_TERMINAL 0x4u
#define VDEC_E_INVAL (-1)
#define VDEC_E_PROVIDER (-9)
#define VDEC_E_UNSUPPORTED (-10)

typedef struct {
	uint32_t flags;
	uint64_t token;
	CMTime pts, dts;
	/* Must be a private copy, which the guest cannot change while the engine reads it. Valid until the next pop. */
	const uint8_t *data;
	size_t len;
} vdec_rec;

typedef struct {
	uint32_t kind, flags, slot, gen;
	int32_t status, host_status;
	uint64_t token;
	CMTime pts;
	uint32_t w, h, pixel_format, cicp[3], full_range, n_planes, plane_offset[3], plane_bpr[3], plane_height[3];
} vdec_desc;

/* Called from the engine's threads, never from the VT callback. */
typedef struct {
	void *ctx;
	/* feed: 1 and a record, 0 after timeout_ms (wake() ends a wait early), or -1 when the ring is poisoned (broken framing or
	 * tampered indices): the engine then emits one terminal DROPPED descriptor and consumes nothing more */
	int (*pop)(void *ctx, vdec_rec *r, int timeout_ms);
	void (*wake)(void *ctx);
	/* deliver: 1, or 0 when the descriptor ring is full (the engine waits, it never drops) */
	int (*publish)(void *ctx, const vdec_desc *d);
	/* descriptors the guest consumed since the last call: each returns one credit */
	uint32_t (*tail_advanced)(void *ctx);
	int (*pop_release)(void *ctx, uint32_t *slot, uint32_t *gen);
	uint8_t *(*slot_base)(void *ctx, uint32_t slot);
} vdec_io;

typedef struct {
	uint32_t slots, slot_bytes;
	vdec_out_fmt fmt;
	int low_latency;
} vdec_engine_cfg;

typedef struct {
	uint32_t inflight, decode_calls, cb_calls, drain_timeouts, bad_release, published, fmt_accepted, fmt_recreated;
} vdec_engine_stats;

typedef struct vdec_engine vdec_engine;

/* Called exactly once, on the feed thread, before close() returns: status 0, VDEC_E_INVAL (no record 0, not FORMAT, bad avcC)
 * or VDEC_E_PROVIDER (VT refused; host_status is its OSStatus). It must not block or dispatch_sync to the control queue. The
 * START reply that T4 sends from it must be guarded by a once-flag (an atomic swap on the reply right), because close() may send
 * DISCONNECTED on the same right. */
typedef void (*vdec_started_fn)(void *ctx, int32_t status, int32_t host_status);

/* Spawns the threads and returns at once, so the control queue never waits on VT. Record 0 must already be readable through
 * io.pop(timeout 0). A failed start leaves the engine to be close()d. started may be NULL. Returns VDEC_E_PROVIDER if a
 * thread cannot be created, with nothing left running. */
OSStatus vdec_engine_create(const vdec_engine_cfg *cfg, const vdec_io *io, vdec_started_fn started, void *ctx,
    vdec_engine **out);
/* Poll form of the hook: 1 once the start outcome is known. */
int vdec_engine_started(vdec_engine *e, int32_t *status, int32_t *host_status);
/* The transport calls this when a descriptor was consumed or a release arrived. */
void vdec_engine_poke(vdec_engine *e);
void vdec_engine_stats_get(vdec_engine *e, vdec_engine_stats *s);
/* Sets stop, wakes both threads, joins them, then frees. The VT drain is bounded at 2 s; past it the engine is dead (frames in
 * flight come back DROPPED) and Invalidate is left to a background block, so the close-time drain adds no second 2 s. close()
 * therefore returns within 2 s plus at most one VideoToolbox call that was already in flight. */
void vdec_engine_close(vdec_engine *e);
/* The same, and *out (may be NULL) gets the final counts, read after both threads have ended. */
void vdec_engine_close_stats(vdec_engine *e, vdec_engine_stats *out);
#ifdef DH_TEST_HOOKS
/* Waits up to secs for such background blocks to end; 1 when none is left. For tests and leak checks. */
int vdec_engine_wait_background(int secs);
/* A gate on the VT callbacks: those numbered below `from` run normally, the rest are parked (VT gets them back at once, and a
 * drain waits for them) until release(), which also resets the hook. */
void vdec_engine_test_hold(unsigned from);
/* Called by the deliver thread with the io ctx each time it is about to wait for a free slot (after it has read the releases). */
extern void (*vdec_engine_test_slot_wait)(void *ctx);
void vdec_engine_test_release(void);
/* A gate on START: a feed thread parks just before it reports its START, until release_start(). parked() counts the threads in it. */
void vdec_engine_test_hold_start(void);
void vdec_engine_test_release_start(void);
unsigned vdec_engine_test_start_parked(void);
/* The n-th thread the next vdec_engine_create starts fails to start (1: deliver, 2: feed); 0 clears it. */
void vdec_engine_test_fail_spawn(int n);
#endif
int vdec_engine_live_threads(void);

#endif
