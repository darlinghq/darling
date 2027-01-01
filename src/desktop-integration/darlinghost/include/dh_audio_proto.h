// SPDX-License-Identifier: GPL-3.0-only
// dh_audio_proto: wire format and shared-memory layout of the audio channel (provider/audio/dh_audio_channel.c, client/dh_client_audio.c).
// Internal, not installed. Only open, read_offscreen (a control request) and destroy are Mach messages; write and clock use the region.
//
// Two memory objects, made by the provider, because the cache mode belongs to the whole object (a guest that may write one page of an object can change
// it for all of it, and then an unaligned access or an atomic read-modify-write by the provider in that object ends the provider):
//   object 1 (the ring), read-write entry for the guest, rw_bytes (a multiple of 16 KiB): the producer's index word (the ring head) at 0 on its own
//     128-byte line, then the ring data from 128: ring_frames frames of the guest's format. The provider reads it only through dh_ring.h (dh_shared.h).
//   object 2, a read-only entry for the guest (it cannot make it writable or change its cache mode), ro_bytes: the consumer's index word (the tail) at
//     0 on its own line, the clock page at 128, and on an offscreen channel the scratch area from 16 KiB, where the provider puts the floats that
//     dha_read asks for. The provider may use it freely.
// The provider never reads the guest's memory except the head word, which the ring validates, and the sample data.
// Index words are little-endian. The clock page is written by the provider only, under one lock, and read with a seqlock: seq is odd while a
// write is on. Words are native-endian uint32, the layout of dh_audio_clock_t.
#ifndef DH_AUDIO_PROTO_H
#define DH_AUDIO_PROTO_H
#include "dh_proto.h"

enum { DHA_OPEN = 1400, DHA_READ = 1401, DHA_DESTROY = 1402, DHA_START = 1403, DHA_DEVICE = 1404 }; // requests; a reply is the request + 100
enum { DHA_X_SILENT_DEVICE = 1, DHA_X_SLOW_START = 2, DHA_X_FAIL_START = 4, DHA_X_QUERY = 8, DHA_X_BIG_PERIOD = 16, DHA_X_SLOW_PUBLISH = 32, DHA_X_FAST = 64 }; // open, xflags. SILENT_DEVICE: the device sink, muted. SLOW_START: the start (also of an
// offscreen channel) waits 500 ms before it creates the engine. FAST: (a --test provider only, any connection) an offscreen channel without a clock, pulled only by dha_read, as fast as the client asks (for tests; without it an offscreen channel takes 480 frames every 10 ms by its own clock and has no dha_read). FAIL_START: the start fails with DH_E_PROVIDER. Only a --test provider and a connection with DH_TEST accept any
enum { DHA_UNIT = 16 << 10, DHA_HEAD_OFF = 0, DHA_DATA_OFF = 128, DHA_TAIL_OFF = 0, DHA_CLOCK_OFF = 128, DHA_SCRATCH_OFF = 16 << 10, DHA_SCRATCH_BYTES = 64 << 10 };

#pragma pack(push, 4)
// The request carries the guest's space doorbell (a send right; the provider rings it after it took frames out of the ring).
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t bell; struct { dh_audio_desc d; uint32_t xflags; } body; } dha_open;
// Rights: the read-write entry of the ring (object 1), the read-only entry of object 2. ring_frames: the granted ring. Offscreen: rate_hz, period_frames and latency_us are
// granted too and pending is 0. A device channel has no engine yet (creating one takes 10 to 200 ms and must not hold the control queue): the three are 0 and
// pending is 1, and the channel is used only after its dha_start is answered.
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d[2]; struct { int32_t status; uint32_t handle, ring_frames, rate_hz, period_frames, latency_us, rw_bytes, ro_bytes, pending; } body; } dha_open_rep;
// Offscreen only: pulls `frames` frames (1 to scratch bytes / (channels * 4)) into the scratch area. took: those that came from the ring.
typedef struct { mach_msg_header_t h; struct { uint32_t handle, frames; } body; } dha_read;
typedef struct { mach_msg_header_t h; struct { int32_t status; uint32_t took; } body; } dha_read_rep;
// Only when pending: the provider creates the engine on its own serial queue (a start waits behind the others) and answers when it is there. At most one per
// channel. Status DH_OK with rate_hz 0 and a ring size in period_frames: the ring was too small for this device's period; open again (the period is known now).
typedef struct { mach_msg_header_t h; uint32_t handle; } dha_start;
typedef struct { mach_msg_header_t h; struct { int32_t status; uint32_t rate_hz, period_frames, latency_us; } body; } dha_start_rep;
// The device query (dh_audio_get_device): a channel opened with DHA_X_QUERY has no region, doorbell or engine (both reply entries MACH_PORT_NULL, every size 0);
// it only answers dha_device. A first question waits for the provider's cache (the reply is held, at most one per channel). hook 0 is the real question; a
// test provider takes hook 1 from a DH_TEST connection: the cache is set as if CoreAudio had called the provider's listener with flags, rate, period, latency.
typedef struct { mach_msg_header_t h; struct { uint32_t handle, hook, flags, rate_hz, period_frames, latency_frames, device_id; } body; } dha_device;
typedef struct { mach_msg_header_t h; struct { int32_t status; uint32_t flags, rate_hz, period_frames, latency_frames, generation; } body; } dha_device_rep;
typedef struct { mach_msg_header_t h; uint32_t handle; } dha_destroy;
typedef struct { mach_msg_header_t h; int32_t status; } dha_destroy_rep;
#pragma pack(pop)
DH_STATIC_ASSERT(sizeof(dha_open) == 72 && sizeof(dha_open_rep) == 88 && sizeof(dha_start) == 28 && sizeof(dha_start_rep) == 40 && sizeof(dha_device) == 52 && sizeof(dha_device_rep) == 48 && sizeof(dha_read) == 32 && sizeof(dha_read_rep) == 32 && sizeof(dha_destroy) == 28 && sizeof(dha_destroy_rep) == 28, dha_sizes);

#define DHA_ROWS { \
	{ DHA_OPEN, DH_PORT_CONNECTION, sizeof(dha_open), 1, 1 }, { DHA_OPEN + 100, DH_PORT_REPLY, sizeof(dha_open_rep), 1, 2 }, \
	{ DHA_READ, DH_PORT_CONNECTION, sizeof(dha_read), 0, 0 }, { DHA_READ + 100, DH_PORT_REPLY, sizeof(dha_read_rep), 0, 0 }, \
	{ DHA_DESTROY, DH_PORT_CONNECTION, sizeof(dha_destroy), 0, 0 }, { DHA_DESTROY + 100, DH_PORT_REPLY, sizeof(dha_destroy_rep), 0, 0 }, \
	{ DHA_START, DH_PORT_CONNECTION, sizeof(dha_start), 0, 0 }, { DHA_START + 100, DH_PORT_REPLY, sizeof(dha_start_rep), 0, 0 }, \
	{ DHA_DEVICE, DH_PORT_CONNECTION, sizeof(dha_device), 0, 0 }, { DHA_DEVICE + 100, DH_PORT_REPLY, sizeof(dha_device_rep), 0, 0 } }

// The clock page at DHA_CLOCK_OFF of part 2. status: 0, or DH_E_DISCONNECTED once the stream ended for good (the ring's producer broke the rules).
typedef struct { uint32_t seq; int32_t status; uint32_t w[12]; } dha_clock_page; // w: dh_audio_clock_t as uint32 words

static inline uint32_t dha_frame_bytes(uint32_t channels, uint32_t format) { return channels * (format == DH_AFMT_S16LE || format == DH_AFMT_S16BE ? 2u : 4u); }
// Part 1 for a granted ring size: head line, data, rounded up to a unit. Both values fit 32 bits for the granted sizes (at most 2^20 frames of 8 bytes).
static inline uint32_t dha_rw_bytes(uint32_t ring_frames, uint32_t frame_bytes) { return (uint32_t)(((uint64_t)DHA_DATA_OFF + (uint64_t)ring_frames * frame_bytes + DHA_UNIT - 1) / DHA_UNIT * DHA_UNIT); }
static inline uint32_t dha_ro_bytes(int offscreen) { return DHA_UNIT + (offscreen ? DHA_SCRATCH_BYTES : 0); }
#endif
