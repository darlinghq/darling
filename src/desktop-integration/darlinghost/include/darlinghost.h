// SPDX-License-Identifier: GPL-3.0-only
// darlinghost: public C API of libdarlinghost.dylib (host provider client). One install name for the native library and
// the bridge's guest stub, so it is the same for every guest arch: fixed-width types only (no long, size_t, bool), no
// struct by value, no function pointers, at most 8 arguments. Struct fields are int32/uint32, so the layout is the same
// on i386, ppc32, x86_64 and arm64. API structs are in the caller's native byte order; a 64-bit value is two fields
// (x_lo, x_hi) read and written through dh_u64/dh_i64/dh_set_u64.
//
// So far only dh_connect and dh_disconnect do real work. Every other call returns DH_E_UNSUPPORTED after its argument checks, on every
// connection; the comments below are the contract that the channels will implement.
//
// Threads. Every dh_* call may be made from any thread, and calls on one connection may overlap: a wait on one channel never holds up a
// call on another. On one channel, at most one thread at a time per direction: one that writes, presents or submits, and one that reads
// events or frames. (Video decoding: submit and flush are one direction; next, copy_frame and release the other.) Closing a channel or
// disconnecting while another thread is inside a call on it is memory-safe: that call returns DH_E_HANDLE, or its normal result if it had
// already finished its work. A channel handle is never reused while the provider runs, so a late call cannot reach a newer channel.
#ifndef DARLINGHOST_H
#define DARLINGHOST_H
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// gnu99 compilers (the ppc toolchain) lack _Static_assert, so fall back to a negative-size array.
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define DH_STATIC_ASSERT(c, n) _Static_assert(c, #n)
#else
#define DH_STATIC_ASSERT(c, n) typedef char dh_assert_##n[(c) ? 1 : -1]
#endif

#define DH_API_VERSION ((0u << 16) | 1u) /* major << 16 | minor; a different major is DH_E_VERSION. 0.1 until the first PR merges; from then on every change of a message id or size raises it */

/* status: 0 or a negative DH_E_* (video maps them to OSStatus) */
#define DH_OK 0
#define DH_E_INVAL (-1)
#define DH_E_HANDLE (-2)
#define DH_E_VERSION (-3)
#define DH_E_LIMIT (-4)       /* over a cap: rectangles, connections (8 per pid, live ones only), channels (32 per connection, 64 per process),
                                 shared memory (512 MiB per connection, a quarter of the provider's total per process), a kind's own maximum
                                 per process, or a total over all clients. For channels and memory a process is its pid and pidversion, over
                                 all its connections; the connections are counted by pid alone. A channel that is still closing counts until
                                 its work has ended, also when its connection has ended, so DH_E_LIMIT can pass by itself: a guest that
                                 closes one channel and opens the next at once should wait a moment and try again */
#define DH_E_TOO_BIG (-5)
#define DH_E_TIMEOUT (-6)
#define DH_E_DISCONNECTED (-7) /* the provider closed the connection or channel by policy */
#define DH_E_FAULT (-8)       /* a guest pointer or buffer is outside the guest window or unreadable/unwritable */
#define DH_E_PROVIDER (-9)    /* host framework error; detail in an out field where a call has one */
#define DH_E_UNSUPPORTED (-10)
#define DH_E_PROVIDER_GONE (-11) /* the provider process died or restarted; reconnect */

/* dh_connect flags */
#define DH_OFFSCREEN 0x1u /* no NSWindow, no device: tests */
#define DH_TEST 0x2u      /* black-box driver; only a launcher-started --test provider accepts it */
/* provider_mode bits */
#define DH_MODE_TEST 0x1u
#define DH_MODE_OFFSCREEN 0x2u

#define DH_WAIT_FOREVER 0xFFFFFFFFu /* timeout_us: 0 polls */

/* dh_event.type */
#define DH_EV_MOUSE_MOVE 1u
#define DH_EV_MOUSE_DOWN 2u
#define DH_EV_MOUSE_UP 3u
#define DH_EV_MOUSE_DRAG 4u
#define DH_EV_SCROLL 5u /* code: DH_SCROLL_CODE */
#define DH_EV_KEY_DOWN 6u
#define DH_EV_KEY_UP 7u
#define DH_EV_TEXT 8u
#define DH_EV_FOCUS 9u
#define DH_EV_APP_ACTIVATE 10u /* connection queue (win 0) */
#define DH_EV_CLOSE_REQUEST 11u
#define DH_EV_RESIZE 12u /* resize or scale changed */
#define DH_EV_SCREEN_CHANGED 13u /* connection queue (win 0) */
#define DH_EV_PRESENT_DONE 14u /* code = present_count */
/* dh_event.code of DH_EV_SCROLL: whole lines, dx in the high and dy in the low 16 bits, both signed. The sender limits them to that range. */
#define DH_SCROLL_CODE(dx, dy) (((uint32_t)(uint16_t)(dx) << 16) | (uint16_t)(dy))
#define DH_SCROLL_DX(code) ((int32_t)(int16_t)((uint32_t)(code) >> 16))
#define DH_SCROLL_DY(code) ((int32_t)(int16_t)((uint32_t)(code) & 0xffffu))
/* dh_event.flags */
#define DH_EVF_REPEAT 0x1u
#define DH_EVF_INSIDE 0x2u
/* dh_event.mods: levels */
#define DH_MOD_SHIFT 0x1u
#define DH_MOD_CTRL 0x2u
#define DH_MOD_ALT 0x4u
#define DH_MOD_CMD 0x8u
#define DH_MOD_CAPS 0x10u

/* window pixel_order and alpha */
#define DH_PIX_BGRA_LE 1u /* bytes B,G,R,A */
#define DH_PIX_ARGB_BE 2u /* 0xAARRGGBB words, big-endian; the provider converts */
#define DH_ALPHA_PREMUL 1u
#define DH_ALPHA_OPAQUE_X 2u
/* dh_window_desc.style bits */
#define DH_STYLE_TITLED 0x1u
#define DH_STYLE_CLOSABLE 0x2u
#define DH_STYLE_RESIZABLE 0x4u
#define DH_STYLE_MINIATURIZABLE 0x8u
#define DH_STYLE_BORDERLESS 0x10u
/* dh_window_set what */
#define DH_WSET_TITLE 1u /* utf8 */
#define DH_WSET_FRAME 2u /* d->x, y, w, h, scale_pct */
#define DH_WSET_SHOW 3u
#define DH_WSET_HIDE 4u

/* audio formats: the provider converts, the bridge never swaps payloads */
#define DH_AFMT_S16LE 1u
#define DH_AFMT_F32LE 2u
#define DH_AFMT_S16BE 3u
#define DH_AFMT_F32BE 4u

/* video decode */
#define DH_FOURCC(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))
#define DH_VCODEC_AVC1 DH_FOURCC('a', 'v', 'c', '1')
#define DH_VCODEC_HVC1 DH_FOURCC('h', 'v', 'c', '1')
#define DH_VCODEC_2VUY DH_FOURCC('2', 'v', 'u', 'y')
#define DH_VPIX_420V DH_FOURCC('4', '2', '0', 'v')
#define DH_VPIX_420F DH_FOURCC('4', '2', '0', 'f')
#define DH_VPIX_BGRA DH_FOURCC('B', 'G', 'R', 'A')
#define DH_VDEC_LOW_LATENCY 0x1u /* dh_vdec_desc.flags */
#define DH_VDEC_MAX_PLANES 3u
/* dh_vdec_record.flags */
#define DH_VREC_KEYFRAME 0x1u
#define DH_VREC_DISCONTINUITY 0x2u
#define DH_VREC_END 0x4u
#define DH_VREC_BARRIER 0x8u
#define DH_VREC_FORMAT 0x10u /* the payload is new extradata */
/* dh_vdec_frame.kind and flags */
#define DH_VFRAME_FRAME 1u
#define DH_VFRAME_DROPPED 2u /* no slot */
#define DH_VFRAME_BARRIER 3u /* no slot; token is the dh_vdec_flush token */
#define DH_VFF_DROPPED 0x1u
#define DH_VFF_KEYFRAME 0x2u
#define DH_VFF_TERMINAL 0x4u /* last descriptor of this session, because its bitstream was poisoned; no frame or barrier follows, only
                               dh_vdec_destroy is useful */

/* dh_map regions: channel buffers, multiples of 16 KiB */
#define DH_REGION_SURFACE 1u
#define DH_REGION_SLOT_0 0x100u
#define DH_REGION_SLOT(n) (DH_REGION_SLOT_0 + (uint32_t)(n))
#define DH_MAP_READ 0x1u
#define DH_MAP_WRITE 0x2u
#define DH_SYNC_TO_PROVIDER 0x1u
#define DH_SYNC_FROM_PROVIDER 0x2u

typedef struct dh_window_desc {
	int32_t x, y; /* DH_WSET_FRAME only */
	uint32_t w, h, max_w, max_h, style, scale_pct, pixel_order, alpha;
} dh_window_desc;

/* Largest window edge in pixels. The limit may grow: use the constant, never the number, and treat DH_E_INVAL as "too large". */
#define DH_WINDOW_MAX_DIM 4096u
/* dh_present_desc.flags: ask for a DH_EV_PRESENT_DONE event for this present */
#define DH_PRESENT_NOTIFY 0x1u
#define DH_MAX_RECTS 16u /* dh_present: more is DH_E_LIMIT */

typedef struct dh_present_desc {
	uint32_t w, h, stride_px, scale_pct, flags;
} dh_present_desc;

typedef struct dh_rect { int32_t x, y, w, h; } dh_rect;

typedef struct dh_screen_info_s {
	int32_t x, y; /* origin in global points */
	uint32_t w, h /* points */, scale_pct, refresh_mhz;
	int32_t vis_x, vis_y;
	uint32_t vis_w, vis_h;
} dh_screen_info_t;

/* Mouse and scroll events: x, y are surface pixels at the size and scale the client was last told (by dh_window_create, then by each
   DH_EV_RESIZE in queue order), clamped to that size. DH_EVF_INSIDE is decided before the clamping: the pointer was inside the window.
   Mouse events: code is the button, 0 left, 1 right, 2 and up the others; 0 for MOUSE_MOVE. MOUSE_DRAG comes only while a button is down.
   DH_EV_SCROLL: signs as in NSEvent deltaX and deltaY: dy above 0 scrolls up, dx above 0 left. Both 0 is never sent.
   DH_EV_RESIZE: x, y the new size in pixels, code the new scale_pct.
   DH_EV_PRESENT_DONE comes only for a present with DH_PRESENT_NOTIFY, and to an attached test driver.
   DH_EV_APP_ACTIVATE and DH_EV_SCREEN_CHANGED come only on the connection queue (win 0), all others only on a window. */
/* Key events. code is the Mac virtual key code (kVK_*). x and y are not a position.
   DH_EV_KEY_DOWN: x is the character the key press produced, y the one without modifiers other than Shift (like charactersIgnoringModifiers), each
   one Unicode scalar (1 to 0x10FFFF, no surrogate) or 0 for none. Return, Tab, Escape and Backspace give 13, 9, 27 and 127, Enter on
   the keypad (code 76) 3, Tab with Shift 25 in x and y. Arrows, function keys, Help, Home, End, Page Up, Page Down, Forward Delete and Clear on
   the keypad (code 71) give 0 and 0: use the key code. Ctrl and A gives x 1, y 'a'. Ctrl with Space, or with the key that gives '@', produces U+0000,
   which x cannot tell from none: x is 0, y is ' ' or '@', and a client that wants the NUL makes it from mods and y. With Cmd held x is not
   text to insert; the client decides that from mods. A held key repeats with DH_EVF_REPEAT and x and y filled.
   DH_EV_KEY_UP: x and y are 0; a client that needs the character remembers it from the KEY_DOWN. KEY_DOWN and KEY_UP stay a pair: a key whose
   KEY_DOWN was sent always gets its KEY_UP, any other key none. When a window loses the focus, a KEY_UP comes for every key whose KEY_DOWN was sent
   and that is still held, then DH_EV_FOCUS 0. When it gains the focus, DH_EV_FOCUS 1 comes, then a KEY_DOWN for every modifier key that is down.
   A key that an input method uses, such as the letters of a composition or the Return that ends it, is not sent at all, neither down nor up; its
   result, if any, comes as DH_EV_TEXT. If the input method becomes active or ends while a key is held, the pair rule decides.
   Modifier keys are always reported, also during a composition.
   DH_EV_TEXT: text that is not one key and one character: an input method, the result of a dead key, several characters. code is one Unicode scalar;
   a longer text is one event after the other. One key press never gives its text twice: if TEXT follows, its KEY_DOWN has x 0. A dead key itself has x 0
   and no TEXT. Text need not belong to a key at all; TEXT that comes from a held key carries DH_EVF_REPEAT, other text never.
   Modifier keys alone come as KEY_DOWN and KEY_UP with codes 54 to 63, x and y 0, mods as they are AFTER the change, never with DH_EVF_REPEAT. Caps Lock
   (57) is DOWN when it goes on and UP when it goes off.
   An injected key event with any other value in x or y, or TEXT with code 0 or no scalar, is DH_E_INVAL. A client treats such a value as 0. */
typedef struct dh_event {
	uint32_t type, flags;
	int32_t x, y; /* top-left origin, surface pixels */
	uint32_t code, mods, time_lo, time_hi; /* ns, CLOCK_UPTIME_RAW domain */
} dh_event;

typedef struct dh_test_target { uint32_t pidversion_lo, pidversion_hi, win; } dh_test_target;

typedef struct dh_audio_desc {
	uint32_t channels, format;
	uint32_t flags; /* reserved, must be 0 (DH_E_INVAL otherwise) */
	uint32_t latency_us;     /* in: target; out: actual */
	uint32_t ring_frames;    /* in: requested; out: granted */
	uint32_t rate_hz;        /* out: the device rate the ring runs at */
	uint32_t period_frames;  /* out */
} dh_audio_desc;

typedef struct dh_audio_clock_s {
	uint32_t ticks_lo, ticks_hi;       /* time stamp of device frame frames_*, in timebase_numer/timebase_denom ns per tick, like an IOProc's
	                                      output time, which already includes the device's buffer and safety offset: the frame is heard latency_frames later (device and stream latency only, no buffer). Real device: host
	                                      mach_absolute_time. Offscreen connection: a virtual clock in ns (timebase 1/1) that the provider moves
	                                      by itself, 480 frames every 10 ms at 48000 Hz; do not extrapolate it with the host clock */
	uint32_t frames_lo, frames_hi;     /* device frames counted from 0, silence on underrun included, never going back */
	uint32_t consumed_lo, consumed_hi; /* the ring read count (frames taken out of the ring) when device frame frames_* plays; consumed <= frames,
	                                      and frames - consumed is the silence played so far */
	uint32_t rate_hz, period_frames, latency_frames, timebase_numer, timebase_denom, underruns;
} dh_audio_clock_t;

/* w, h: 1 to 8192. ring_bytes: a power of two from 64 KiB to 128 MiB, 0 = 8 MiB. slots: 2 to 16, 0 = 8. Out of range is
   DH_E_INVAL; an unknown codec or out_format is DH_E_UNSUPPORTED. */
typedef struct dh_vdec_desc {
	uint32_t codec, w, h, out_format, flags, ring_bytes, slots;
} dh_vdec_desc;

typedef struct dh_vdec_record {
	uint32_t len, flags, pts_lo, pts_hi, dts_lo, dts_hi, dur_lo, dur_hi, timescale, token_lo, token_hi;
} dh_vdec_record;

typedef struct dh_vdec_frame {
	uint32_t kind, slot;
	int32_t status, host_status;
	uint32_t flags, pts_lo, pts_hi, dur_lo, dur_hi, timescale, token_lo, token_hi, w, h;
	uint32_t pixel_format, cicp_primaries, cicp_transfer, cicp_matrix, full_range, n_planes;
	uint32_t plane_offset[DH_VDEC_MAX_PLANES], plane_bytes_per_row[DH_VDEC_MAX_PLANES], plane_height[DH_VDEC_MAX_PLANES];
} dh_vdec_frame;

typedef struct dh_plane_layout {
	uint32_t n_planes;
	uint32_t dst_offset[DH_VDEC_MAX_PLANES], bytes_per_row[DH_VDEC_MAX_PLANES];
} dh_plane_layout;

DH_STATIC_ASSERT(sizeof(dh_window_desc) == 40, window_desc);
DH_STATIC_ASSERT(sizeof(dh_present_desc) == 20, present_desc);
DH_STATIC_ASSERT(sizeof(dh_rect) == 16, rect);
DH_STATIC_ASSERT(sizeof(dh_screen_info_t) == 40, screen_info);
DH_STATIC_ASSERT(sizeof(dh_event) == 32, event);
DH_STATIC_ASSERT(offsetof(dh_event, type) == 0 && offsetof(dh_event, flags) == 4 && offsetof(dh_event, x) == 8 &&
                 offsetof(dh_event, y) == 12 && offsetof(dh_event, code) == 16 && offsetof(dh_event, mods) == 20 &&
                 offsetof(dh_event, time_lo) == 24 && offsetof(dh_event, time_hi) == 28, event_offsets);
DH_STATIC_ASSERT(sizeof(dh_test_target) == 12, test_target);
DH_STATIC_ASSERT(sizeof(dh_audio_desc) == 28, audio_desc);
DH_STATIC_ASSERT(sizeof(dh_audio_clock_t) == 48, audio_clock);
DH_STATIC_ASSERT(sizeof(dh_vdec_desc) == 28, vdec_desc);
DH_STATIC_ASSERT(sizeof(dh_vdec_record) == 44, vdec_record);
DH_STATIC_ASSERT(sizeof(dh_vdec_frame) == 116, vdec_frame);
DH_STATIC_ASSERT(sizeof(dh_plane_layout) == 28, plane_layout);

static inline uint64_t dh_u64(uint32_t lo, uint32_t hi) { return ((uint64_t)hi << 32) | lo; }
// Values above INT64_MAX convert as two's complement (clang and gcc).
static inline int64_t dh_i64(uint32_t lo, uint32_t hi) { return (int64_t)dh_u64(lo, hi); }
static inline void dh_set_u64(uint32_t *lo, uint32_t *hi, uint64_t v) { *lo = (uint32_t)v; *hi = (uint32_t)(v >> 32); }

/* timeout_us: 0 polls, DH_WAIT_FOREVER blocks. Every buffer argument carries buf_bytes and is checked against it. */
/* flags: DH_OFFSCREEN, DH_TEST or 0. The client refuses a provider mode it did not ask for with DH_E_PROVIDER: a --test provider unless it passes
   DH_TEST or was launched with DH_PROVIDER_MODE=test (as dh-run --test does), also if it passes DH_OFFSCREEN; an --offscreen provider if flags is 0.
   A connection is offscreen if the client asked for it OR the provider runs offscreen, so a program launched in test mode is, with flags 0 too.
   A connection belongs to the process that made it and ends when that process exits or execs. A process that forks keeps none of it in
   the child: every handle of the parent (connection or channel) is DH_E_HANDLE there, for every call and for closing too (nothing is released, the parent's
   rights and memory stay the parent's), and the child makes its own connection with dh_connect. That holds in a native guest once the guest libSystem's fork gives the child its own
   mach_task_self_ and bootstrap_port (until then dh_connect in the child is DH_E_PROVIDER), and on the host build after a second dh_host_resolve. A fork while
   another thread is inside a call does not hang the child. vfork (a child that calls the library would reset the parent's tables, which it shares) and posix_spawn are not affected.
   When the process that started the provider (dh-run) is gone, the provider takes no new connection and ends when the last one is closed: a
   dh_connect then returns DH_E_PROVIDER_GONE at once, also while other connections are alive, and one that was queued when the provider ended
   gets the same from the kernel's notice. It never waits for a provider that is ending, and there is no new provider without a new dh-run. What
   counts is the last CONNECTION: a client that closes its last channel and opens another on the same connection is not affected. */
int32_t dh_connect(uint32_t api_version, uint32_t flags, uint32_t *conn, uint32_t *provider_version, uint32_t *provider_mode);
int32_t dh_disconnect(uint32_t conn);
/* Native guests only; emulated ones get DH_E_UNSUPPORTED and poll. ch: a channel, or 0 for the connection queue. *port_name is a port to receive
   on. It belongs to the library: do not deallocate it, destroy it or change its attributes. It is valid until the channel is closed (ch 0: until
   dh_disconnect). The connection queue (ch 0) exists once a call that opens it has been made (dh_screen_info, or dh_next_event with win 0, for windows); before that, and for
   a kind with no queue, ch 0 is DH_E_UNSUPPORTED also on a native guest. Doorbells coalesce: one message can stand for several events. A caller that waits on the port itself
     1. takes the message out first,
     2. then calls the channel's own poll call (dh_next_event, dh_vdec_next) with timeout 0 until it returns something other than DH_OK,
     3. and only then, if that was DH_E_TIMEOUT (empty), waits again. Any other result means that no more doorbells will come. Reading the queue before taking the message can lose a wake-up. */
int32_t dh_doorbell_port(uint32_t conn, uint32_t ch, uint32_t *port_name);

/* window: GUI, Classic. The provider cannot show a window yet: on a connection that is not offscreen (see dh_connect) dh_window_create and
   dh_screen_info return DH_E_UNSUPPORTED.
   dh_window_create: x, y must be 0. w, h: the size in PIXELS at scale_pct, 1..max_w and 1..max_h. max_w, max_h: the largest size the window
   will ever have, 1..DH_WINDOW_MAX_DIM, at every scale it can have; the shared memory is reserved for it. style: known DH_STYLE_* bits only.
   scale_pct: device pixels per point times 100, 50..400. pixel_order, alpha: one of DH_PIX_*, DH_ALPHA_*. Anything else is DH_E_INVAL. *win is never 0: that is the connection queue. */
int32_t dh_window_create(uint32_t conn, const dh_window_desc *d, uint32_t *win);
/* DH_WSET_FRAME: x, y is the top-left corner in global points, origin at the top-left of the primary screen, y down, each within +-1,000,000. w, h is
   the size in PIXELS at the scale_pct of THIS call (50..400, not 0), within the window's max_w and max_h; anything else is DH_E_INVAL. A size or scale other than the one last told to the window comes back as
   a DH_EV_RESIZE. DH_WSET_TITLE: buf_bytes bytes of UTF-8 without a NUL; more than 512 is DH_E_TOO_BIG, invalid UTF-8 DH_E_INVAL.
   d may be NULL for TITLE, SHOW and HIDE; SHOW and HIDE read no other argument. */
int32_t dh_window_set(uint32_t conn, uint32_t win, uint32_t what, const dh_window_desc *d, const void *utf8, uint32_t buf_bytes);
/* The window's doorbell port goes with it: a run loop source made from the port must be invalidated BEFORE this call. Pending events are dropped. */
int32_t dh_window_destroy(uint32_t conn, uint32_t win);
/* index 0, 1, ...; past the last screen: DH_E_INVAL. x, y are global points as for DH_WSET_FRAME. The first call opens the connection queue. */
int32_t dh_screen_info(uint32_t conn, uint32_t index, dh_screen_info_t *out);
int32_t dh_present(uint32_t conn, uint32_t win, const dh_present_desc *pd, const void *pixels, uint32_t buf_bytes,
                   const dh_rect *rects, uint32_t n_rects);
/* dh_present: pd->w, h: the frame in PIXELS, within the window's max_w and max_h. stride_px, in pixels, is at least w; buf_bytes covers
   ((h - 1) * stride_px + w) * 4. scale_pct 50..400. flags: DH_PRESENT_NOTIFY or 0. Anything else is DH_E_INVAL.
   rects: surface pixels, top-left origin, each inside the frame and not empty. n_rects 0 is a full frame (rects may then be NULL), so a
   caller with no damage must not call it at all. NULL rects with n_rects > 0 is DH_E_INVAL, checked first. More than DH_MAX_RECTS is
   DH_E_LIMIT and nothing is presented; the caller may merge its rects or present again with n_rects 0. The first present, and one with a new
   size or scale, is always taken as a full frame.
   The pixels are copied before the call returns. It waits up to 2 s for the window's memory, then returns DH_E_TIMEOUT with nothing presented. */
/* An empty queue with timeout_us 0 is DH_E_TIMEOUT. */
int32_t dh_next_event(uint32_t conn, uint32_t win, dh_event *ev, uint32_t timeout_us);
/* BGRA bytes for every pixel_order. A buffer that is too small is DH_E_TOO_BIG, with *w and *h filled in. DH_E_TIMEOUT as for dh_present. */
int32_t dh_readback(uint32_t conn, uint32_t win, void *out, uint32_t buf_bytes, uint32_t stride_px, uint32_t *w, uint32_t *h,
                    uint32_t *present_count);
/* Event types 1 to 13: PRESENT_DONE cannot be forged. APP_ACTIVATE and SCREEN_CHANGED only with win 0, the others only with a window. */
int32_t dh_inject_event(uint32_t conn, uint32_t win, const dh_event *ev);
int32_t dh_test_readback(uint32_t conn, const dh_test_target *t, void *out, uint32_t buf_bytes, uint32_t stride_px,
                         uint32_t *w, uint32_t *h, uint32_t *present_count);
int32_t dh_test_inject(uint32_t conn, const dh_test_target *t, const dh_event *ev);

/* audio: CoreAudio HAL backend, CarbonSound via it */
int32_t dh_audio_open(uint32_t conn, dh_audio_desc *d, uint32_t *ch); /* d is in and out */
int32_t dh_audio_write(uint32_t conn, uint32_t ch, const void *frames, uint32_t buf_bytes, uint32_t timeout_us, uint32_t *frames_written);
int32_t dh_audio_clock(uint32_t conn, uint32_t ch, dh_audio_clock_t *out);
int32_t dh_audio_read_offscreen(uint32_t conn, uint32_t ch, void *out, uint32_t buf_bytes, uint32_t *frames);
int32_t dh_audio_close(uint32_t conn, uint32_t ch);
/* The default output device, asked without a channel: see the comment below. */
typedef struct { uint32_t flags, rate_hz, period_frames, latency_frames, generation; } dh_audio_device_info;
#define DH_AUDIO_DEVICE_PRESENT 1u
int32_t dh_audio_get_device(uint32_t conn, dh_audio_device_info *out);
/* dh_audio_open: the samples are 1 or 2 channels (3 to 8: DH_E_UNSUPPORTED) of one of the DH_AFMT_* formats, interleaved, in the byte order the
   format names; the provider converts and the bridge never swaps. ring_frames 256 to 1048576, granted as the next power of two, or more on a device channel whose period asks for a larger ring (the provider says so and the client opens once more); latency_us 0 to
   2,000,000 is the target queue depth and must fit the ring. Out: the granted ring_frames, rate_hz (the device's, or 48000 offscreen), period_frames,
   latency_us (the target plus the device and stream latency). A just closed channel still counts against the limits: DH_E_LIMIT, retry.
   dh_audio_write: buf_bytes is a whole number of frames (else DH_E_INVAL). It writes what fits, and waits for room until the one absolute deadline
   timeout_us (0 polls, a signal never shortens it); *frames_written, also after DH_E_TIMEOUT or another error, is what went into the ring. DH_E_HANDLE
   after a close by another thread, DH_E_PROVIDER_GONE for a provider that died (within about 100 ms), DH_E_DISCONNECTED if the stream ended for good. A write
   never rings a doorbell with dh_cchan_ring, so the sentence about a ring and HANDLE does not apply to it: DH_E_HANDLE from a write means that this process
   closed the channel or the connection, and is never a sign that the provider lives.
   One writer thread at a time; a second one is memory-safe but its frames may interleave with the first's.
   dh_audio_clock: a consistent snapshot, with no message to the provider; see dh_audio_clock_t for the meaning of the fields. On a device channel the clock is
   0 in every field but rate_hz, period_frames, latency_frames, timebase_numer and timebase_denom until the device has taken its first period. To wait for a drain: once the ring has run empty,
   consumed equals the number of frames written (never more, and never going back), on a device channel within two device periods; it means that the provider
   has handed the last of them to the device, and they are HEARD latency_frames after the time stamp of that frame. The provider refreshes the clock about once per
   period while the ring is empty. On an offscreen channel the clock moves by itself, 480 frames every 10 ms at 48000 Hz (a channel of a --test provider opened with the fast mode moves it with dh_audio_read_offscreen).
   dh_audio_read_offscreen: only for a fast-mode channel of a --test provider (tests); every other channel, an offscreen one included, takes its frames by its own
   clock and the call is DH_E_UNSUPPORTED. Takes whole frames, as many as fit buf_bytes, out of the ring:
   float32, interleaved, in the channel's channels, silence where the ring is empty. *frames is out only: the frames written to out. The clock
   advances by them. Several threads are memory-safe; each call is serialised.
   dh_audio_get_device: the default output device. flags DH_AUDIO_DEVICE_PRESENT and rate_hz, period_frames (the device buffer) and latency_frames
   (device plus stream latency, no target; what dh_audio_clock_t calls latency_frames) when there is one; no device: DH_OK with all fields 0.
   Offscreen: always present, 48000 Hz, period 480, latency 0. generation changes whenever the device, its rate or its presence changes (compare it
   for equality; it may wrap). It starts no device and changes nothing. The first answer can take up to 150 ms (the provider asks CoreAudio once);
   then it answers from a cache the provider keeps fresh. It counts as one channel of the connection while the connection lives (DH_E_LIMIT if
   there is none left), made by the first call, one per connection however many threads ask: threads that ask while a question of the connection is on its
   way share its answer. DH_E_TIMEOUT if CoreAudio hangs: the channel stays, and the next question is answered when CoreAudio has answered. generation also
   changes when the default device is another one with equal values. */

/* video decode: VideoToolbox backend */
int32_t dh_vdec_create(uint32_t conn, const dh_vdec_desc *d, const void *extradata, uint32_t buf_bytes, uint32_t *s);
int32_t dh_vdec_submit(uint32_t conn, uint32_t s, const dh_vdec_record *r, const void *payload, uint32_t buf_bytes, uint32_t timeout_us);
int32_t dh_vdec_next(uint32_t conn, uint32_t s, dh_vdec_frame *f, uint32_t timeout_us);
int32_t dh_vdec_copy_frame(uint32_t conn, uint32_t s, uint32_t slot, void *dst, uint32_t buf_bytes, const dh_plane_layout *layout);
int32_t dh_vdec_release(uint32_t conn, uint32_t s, uint32_t slot);
int32_t dh_vdec_flush(uint32_t conn, uint32_t s, uint32_t token_lo, uint32_t token_hi, uint32_t timeout_us);
int32_t dh_vdec_destroy(uint32_t conn, uint32_t s);

/* buffer mapping, every guest: native maps the memory entry; emulated gets a bridge copy buffer synced at sync points */
int32_t dh_map(uint32_t conn, uint32_t ch, uint32_t region, uint32_t flags, uint32_t *addr_lo, uint32_t *addr_hi, uint32_t *len);
int32_t dh_sync(uint32_t conn, uint32_t ch, uint32_t region, uint32_t dir, uint32_t offset, uint32_t bytes);
int32_t dh_unmap(uint32_t conn, uint32_t ch, uint32_t region);

#ifdef __cplusplus
}
#endif
#endif
