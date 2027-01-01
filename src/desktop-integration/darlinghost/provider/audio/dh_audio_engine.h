// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_engine: the audio output engine of dh-provider. It takes frames out of a ring (dh_ring.h, a record ring whose records are
// one frame in the client's format, shared with a hostile guest) and plays them on the host device, or hands them to a test.
// No Mach IPC and no channel code here: the channel that sits on top supplies the ring memory and the callbacks.
//
// The engine is the CONSUMER of the ring: it writes only the tail word. The caller is the producer's owner and ends up ringing the space
// doorbell from the space callback.
//
// Sinks. DH_AENG_OFFSCREEN: no device and no threads; dh_aeng_pull takes frames when a test asks, the clock advances only by the
// frames taken, and an underrun is silence. DH_AENG_DEVICE: the default output device through CoreAudio. Its real-time callback only
// pulls from the ring and plays silence on an underrun: no locks, no allocation, no Mach messages but semaphore_signal, no logging. It
// wakes a worker thread, which calls the space callback. Device mode never changes the system volume, the default device or its rate.
//
// Accepted dh_audio_desc (anything else is the error named):
//   flags        0, else DH_E_INVAL
//   channels     1 or 2 accepted; 0 or above 8 DH_E_INVAL; 3 to 8 DH_E_UNSUPPORTED
//   format       DH_AFMT_S16LE, S16BE, F32LE, F32BE; any other value DH_E_UNSUPPORTED
//   latency_us   0 to 2000000, else DH_E_INVAL. The target: how much audio the writer should keep queued. It must fit the ring.
//   ring_frames  256 to 1048576 (DH_AENG_MIN_RING, DH_AENG_MAX_RING), else DH_E_INVAL; granted is the next power of two
//                (dh_aeng_ring_frames), so a caller can size the ring memory before create.
// Out fields (the in values of rate_hz and period_frames are ignored): ring_frames the granted size; rate_hz the device's nominal rate
// (8000 to 384000), or DH_AENG_OFFSCREEN_RATE; period_frames the device buffer size, or DH_AENG_OFFSCREEN_PERIOD; latency_us the
// latency the chain has when the writer keeps the queue at the target: target PLUS the device latency (latency_frames below).
// A DEVICE ring must hold the device period plus one writer block (cfg.block_frames, at least 1), else create is DH_E_INVAL; the
// period is known before create from dh_aeng_device_info, and dh_aeng_ring_for gives a ring that is enough.
//
// Sample conversion is to 32-bit float, native order, in the provider. Non-finite samples play as 0 and the rest is clamped to
// [-1, 1], because the content is the guest's. The device sink is always 2 channels (mono is played on both).
//
// Threads. create, close, status and clock may be called from any thread until close is called; after that the engine is freed when
// the done callback runs, and any call on it is a use after free. dh_aeng_pull is for one thread at a time, never after close.
// Device failure: with no output device create returns DH_E_PROVIDER. If the device goes away while playing, the callbacks stop, the
// clock stops, the ring fills and the writer's own timeout reports it; the engine does not reopen anything. A change of the default
// device or of its rate is followed by CoreAudio's default output unit, which converts the stream rate we started with: the rate and
// latency reported stay those at create (a channel that cares closes and opens again).
#ifndef DH_AUDIO_ENGINE_H
#define DH_AUDIO_ENGINE_H
#include <stdint.h>
#include "darlinghost.h"

#define DH_AENG_MIN_RING 256u
#define DH_AENG_MAX_RING (1u << 20)
#define DH_AENG_MAX_TARGET_US 2000000u
#define DH_AENG_OFFSCREEN_RATE 48000u
#define DH_AENG_OFFSCREEN_PERIOD 480u

enum { DH_AENG_OFFSCREEN = 0, DH_AENG_DEVICE = 1 };
#define DH_AENG_MUTE 0x1u /* device sink: plays digital silence whatever the ring holds (tests); consumption and clock go on */

typedef struct dh_aeng dh_aeng;
// worker thread; ring the doorbell. Called after a device callback that consumed frames, that ended the stream (status), or that ran
// into an underrun: the last one about once per period, so that a reader of the clock sees it move (frames, ticks, underruns) while
// nothing is consumed. Several callbacks' wake-ups may become one call.
// Promise: once the ring has run empty, the clock that space reads (dh_aeng_clock_get) shows consumed equal to the frames written and never more,
// within two periods of the last frame being played: the block after the last one that took frames is an underrun, and it wakes the worker
// (one wake for the first block after one that took frames, and one per block while the underrun lasts).
// It holds if the space callback returns promptly: the worker runs it, so a slow callback delays the next one and the clock it reads is later.
typedef void (*dh_aeng_space_fn)(void *ctx);
typedef void (*dh_aeng_done_fn)(void *ctx);  // once, on a thread of the engine's, after close

typedef struct dh_aeng_cfg {
	uint32_t sink, flags; // DH_AENG_OFFSCREEN or DH_AENG_DEVICE; DH_AENG_MUTE or 0
	const uint32_t *head; // the producer's word (guest-written)
	uint32_t *tail;       // ours; each word alone on a 128-byte line, both words zero (dh_ring.h)
	void *data;           // at least granted * frame bytes; it, head and tail stay mapped until the done callback
	uint64_t data_bytes;
	dh_aeng_space_fn space; // may be NULL (offscreen)
	void *ctx;
	uint32_t block_frames; // device: the writer's block size in frames; offscreen: ignored
} dh_aeng_cfg;

typedef struct dh_aeng_clock {
	uint64_t ticks;    // device sink: the render callback's output time stamp of device frame `frames` (host mach_absolute_time), as an IOProc's
	                   // inOutputTime. The device latency is NOT included: that frame is heard latency_frames later.
	                   // offscreen: a virtual clock, `frames` converted to nanoseconds (timebase 1/1), moving only with pulls. Do not
	                   // extrapolate it with the host clock.
	uint64_t frames;   // device frames, the silence of underruns included: counted by the engine from 0, never goes back
	uint64_t consumed; // the ring read count when device frame `frames` plays
	// Invariant, both sinks: consumed <= frames; frames - consumed is the silence played before that frame; a frame written to the
	// ring as the W-th (W >= consumed) plays at device frame W + (frames - consumed), if no underrun comes first. Device: the pair
	// is that of the START of a callback's block (its ring count before the pull). Offscreen: the END of the pull.
	uint32_t underruns, rate_hz, period_frames;
	uint32_t latency_frames; // device latency plus stream latency only: what comes AFTER `ticks` (whose time stamp already has the buffer and the safety offset)
	uint32_t timebase_numer, timebase_denom;
} dh_aeng_clock;

// The smallest ring, in frames, that the writer's blocks of `block` frames need against a device period of `period`: the writer can
// only add whole blocks, and the device takes a period at a time. Below it playback underruns all the time. Round up with
// dh_aeng_ring_frames; above DH_AENG_MAX_RING create refuses it.
// The default output device's rate and its period in frames, as create will use them (the stream always runs at the device's rate, so
// a ring holds frames of that rate). DH_OK, or the error of the probe (DH_E_PROVIDER: no device); both outputs are 0 then.
int32_t dh_aeng_device_info(uint32_t *rate_hz, uint32_t *period_frames);
uint32_t dh_aeng_ring_for(uint32_t block, uint32_t period);
// The ring size create will grant for a request, or 0 if out of range.
uint32_t dh_aeng_ring_frames(uint32_t requested);
// Checks d alone (no device): 0, DH_E_INVAL or DH_E_UNSUPPORTED.
int32_t dh_aeng_check(const dh_audio_desc *d);
// Whether a default output device with an output stream exists.
int dh_aeng_have_device(void);
// Device: the worker thread and the unit are running before create returns, so cfg->space can be called before create has returned and
// before *out is set (likely with an empty ring: the first callback ends in an underrun and wakes the worker). The space callback must
// therefore not use *out; a caller that needs the engine there publishes it itself (atomically) after create and lets an earlier call only ring.
int32_t dh_aeng_create(dh_audio_desc *d, const dh_aeng_cfg *cfg, dh_aeng **out);
// Offscreen only: writes exactly `frames` frames of float, the client's channels, and sets *took to those that came from the ring (the
// caller rings the doorbell if it is not 0). DH_E_DISCONNECTED once the ring's producer broke the rules: silence from then on.
int32_t dh_aeng_pull(dh_aeng *e, float *out, uint32_t frames, uint32_t *took);
// A consistent snapshot. The writer (the callback) takes no lock and never waits; a reader retries while a write is in progress.
// Device sink: every field is 0 until the first callback has run (ticks 0 means not started).
int32_t dh_aeng_clock_get(const dh_aeng *e, dh_aeng_clock *c);
void dh_aeng_clock_pack(const dh_aeng_clock *c, dh_audio_clock_t *out);
// DH_OK, or DH_E_DISCONNECTED once the stream ended for good.
int32_t dh_aeng_status(const dh_aeng *e);
// Never blocks. Starts the shutdown; done(ctx) runs when the device callback cannot fire again and every thread is joined, and e is
// freed. No space callback runs after that. Call it once per engine. DH_E_LIMIT if no thread could be made (nothing changed).
int32_t dh_aeng_close(dh_aeng *e, dh_aeng_done_fn done, void *ctx);
#endif
