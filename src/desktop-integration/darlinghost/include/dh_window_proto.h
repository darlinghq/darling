// SPDX-License-Identifier: GPL-3.0-only
// dh_window_proto: the window kind's messages (ids 1200-1399), their schema rows, and the pure validators the provider runs on a private
// copy of each body. Host and native arm64 guests only, like dh_proto.h. Every body field is int32 or uint32, so the sizes are the same
// for a 32-bit guest. The core has already checked size, descriptor count and live send rights; the validators check the values.
#ifndef DH_WINDOW_PROTO_H
#define DH_WINDOW_PROTO_H
#include <stdint.h>
#include <mach/message.h>
#include "dh_proto.h"
#include "dh_window_shm.h"

#define DH_MSG_WIN_CREATE 1200
#define DH_MSG_WIN_DESTROY 1201
#define DH_MSG_WIN_SET 1202
#define DH_MSG_WIN_SCREEN 1203
#define DH_MSG_WIN_INJECT 1204
#define DH_MSG_WIN_ATTACH 1205
#define DH_MSG_WIN_MENU 1206 // dh_menu_proto.h; the one request without a fixed size
#define DH_MSG_WIN_QUIT 1207
#define DHW_MENU_MIN 36u     // bytes of the smallest menu message
#define DHW_MENU_MSG 65536u  // and of the largest
#define DH_MSG_WIN_REPLY(id) ((id) + 100)
#define DHW_KIND_WINDOW 0u
#define DHW_KIND_QUEUE 1u
#define DHW_TITLE_MAX 512u
#define DHW_STYLE_ALL (DH_STYLE_TITLED | DH_STYLE_CLOSABLE | DH_STYLE_RESIZABLE | DH_STYLE_MINIATURIZABLE | DH_STYLE_BORDERLESS | DH_STYLE_POPUP)
#define DHW_COORD_MAX 1000000

typedef struct { uint32_t kind; dh_window_desc desc; } dhw_create_body;
typedef struct { int32_t status; uint32_t handle, region_bytes; } dhw_create_reply_body;
typedef struct { uint32_t handle; } dhw_destroy_body;
typedef struct { uint32_t handle, what; int32_t x, y; uint32_t w, h, scale_pct, title_len; uint8_t title[DHW_TITLE_MAX]; } dhw_set_body;
typedef struct { uint32_t handle, index; } dhw_screen_body;
typedef struct { int32_t status; dh_screen_info_t info; } dhw_screen_reply_body;
typedef struct { uint32_t handle; dh_test_target target; dh_event ev; } dhw_inject_body;
typedef struct { uint32_t handle; dh_test_target target; } dhw_attach_body;
typedef struct { int32_t status; uint32_t region_bytes, max_w, max_h, pixel_order, alpha; } dhw_attach_reply_body;
typedef struct { int32_t status; } dhw_status_body;
typedef struct { uint32_t handle, asking; } dhw_quit_body;

#pragma pack(push, 4)
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t doorbell; dhw_create_body body; } dhw_msg_create;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t region, doorbell; dhw_create_reply_body body; } dhw_msg_create_reply;
typedef struct { mach_msg_header_t h; dhw_destroy_body body; } dhw_msg_destroy;
typedef struct { mach_msg_header_t h; dhw_status_body body; } dhw_msg_status_reply; // DESTROY, SET and INJECT
typedef struct { mach_msg_header_t h; dhw_set_body body; } dhw_msg_set;
typedef struct { mach_msg_header_t h; dhw_screen_body body; } dhw_msg_screen;
typedef struct { mach_msg_header_t h; dhw_screen_reply_body body; } dhw_msg_screen_reply;
typedef struct { mach_msg_header_t h; dhw_inject_body body; } dhw_msg_inject;
typedef struct { mach_msg_header_t h; dhw_attach_body body; } dhw_msg_attach;
typedef struct { mach_msg_header_t h; dhw_quit_body body; } dhw_msg_quit;
typedef struct { mach_msg_header_t h; int32_t status; uint32_t serial; } dhw_msg_menu_reply;
typedef struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t region; dhw_attach_reply_body body; } dhw_msg_attach_reply;
#pragma pack(pop)

DH_STATIC_ASSERT(sizeof(dhw_msg_create) == 84 && sizeof(dhw_msg_create_reply) == 64, win_create_sizes);
DH_STATIC_ASSERT(sizeof(dhw_msg_destroy) == 28 && sizeof(dhw_msg_status_reply) == 28, win_destroy_sizes);
DH_STATIC_ASSERT(sizeof(dhw_msg_set) == 568 && offsetof(dhw_set_body, title) == 32 && offsetof(dhw_set_body, title_len) == 28, win_set_sizes);
DH_STATIC_ASSERT(sizeof(dhw_msg_screen) == 32 && sizeof(dhw_msg_screen_reply) == 68, win_screen_sizes);
DH_STATIC_ASSERT(sizeof(dhw_msg_inject) == 72 && offsetof(dhw_inject_body, target) == 4 && offsetof(dhw_inject_body, ev) == 16, win_inject_sizes);
DH_STATIC_ASSERT(sizeof(dhw_msg_attach) == 40 && sizeof(dhw_msg_attach_reply) == 64, win_attach_sizes);
DH_STATIC_ASSERT(offsetof(dhw_create_body, desc) == 4 && sizeof(dhw_create_body) == 44, win_create_body);

// Requests arrive on a connection port, replies are client-bound. Rows are the window kind's own: the ops table lists them, dh_schema does not.
static const dh_msg_schema dh_window_schema[] = {
	{ DH_MSG_WIN_CREATE, DH_PORT_CONNECTION, sizeof(dhw_msg_create), 1, 1 },
	{ DH_MSG_WIN_DESTROY, DH_PORT_CONNECTION, sizeof(dhw_msg_destroy), 0, 0 },
	{ DH_MSG_WIN_SET, DH_PORT_CONNECTION, sizeof(dhw_msg_set), 0, 0 },
	{ DH_MSG_WIN_SCREEN, DH_PORT_CONNECTION, sizeof(dhw_msg_screen), 0, 0 },
	{ DH_MSG_WIN_INJECT, DH_PORT_CONNECTION, sizeof(dhw_msg_inject), 0, 0 },
	{ DH_MSG_WIN_ATTACH, DH_PORT_CONNECTION, sizeof(dhw_msg_attach), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_CREATE), DH_PORT_REPLY, sizeof(dhw_msg_create_reply), 1, 2 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_DESTROY), DH_PORT_REPLY, sizeof(dhw_msg_status_reply), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_SET), DH_PORT_REPLY, sizeof(dhw_msg_status_reply), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_SCREEN), DH_PORT_REPLY, sizeof(dhw_msg_screen_reply), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_INJECT), DH_PORT_REPLY, sizeof(dhw_msg_status_reply), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_ATTACH), DH_PORT_REPLY, sizeof(dhw_msg_attach_reply), 1, 1 },
	{ DH_MSG_WIN_MENU, DH_PORT_CONNECTION, DHW_MENU_MIN, 0, 0 }, // at least; up to DHW_MENU_MSG (dh_channel_ops.big_id)
	{ DH_MSG_WIN_QUIT, DH_PORT_CONNECTION, sizeof(dhw_msg_quit), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_MENU), DH_PORT_REPLY, sizeof(dhw_msg_menu_reply), 0, 0 },
	{ DH_MSG_WIN_REPLY(DH_MSG_WIN_QUIT), DH_PORT_REPLY, sizeof(dhw_msg_status_reply), 0, 0 },
};
#define DH_WINDOW_N_SCHEMA ((uint32_t)(sizeof(dh_window_schema) / sizeof(dh_window_schema[0])))

// What the provider knows about the connection and the handle a request names; each validator takes only what it needs.
typedef struct { uint32_t offscreen, test, is_queue, has_queue, n_screens, max_w, max_h, can_show; } dhw_ctx;

// Strict UTF-8 over exactly n bytes: no overlong forms, no surrogates, nothing above U+10FFFF, no sequence cut off by n.
static inline int dhw_utf8_ok(const uint8_t *s, uint32_t n) {
	uint32_t i = 0;
	while (i < n) {
		uint32_t c = s[i], need, cp, min;
		if (c < 0x80) { i++; continue; }
		if (c >= 0xC2 && c <= 0xDF) { need = 1; cp = c & 0x1Fu; min = 0x80; }
		else if (c >= 0xE0 && c <= 0xEF) { need = 2; cp = c & 0x0Fu; min = 0x800; }
		else if (c >= 0xF0 && c <= 0xF4) { need = 3; cp = c & 0x07u; min = 0x10000; }
		else return 0;
		if (n - i <= need) return 0;
		for (uint32_t k = 1; k <= need; k++) {
			if ((s[i + k] & 0xC0u) != 0x80) return 0;
			cp = (cp << 6) | (s[i + k] & 0x3Fu);
		}
		if (cp < min) return 0;
		if (cp > 0x10FFFF) return 0;
		if (cp >= 0xD800 && cp <= 0xDFFF) return 0;
		i += need + 1;
	}
	return 1;
}

static inline int dhw_scale_valid(uint32_t s) { return s >= 50 && s <= 400; }

// CREATE (c->offscreen, c->has_queue). A window on a connection that is not effectively offscreen is DH_E_UNSUPPORTED, before any field is read.
static inline int32_t dhw_check_create(const dhw_create_body *b, const dhw_ctx *c) {
	const dh_window_desc *d = &b->desc;
	if (b->kind == DHW_KIND_QUEUE) {
		const uint32_t *w = (const uint32_t *)d;
		for (uint32_t i = 0; i < sizeof *d / 4; i++) if (w[i]) return DH_E_INVAL;
		if (c->has_queue) return DH_E_INVAL;
		return DH_OK;
	}
	if (b->kind != DHW_KIND_WINDOW) return DH_E_INVAL;
	if (!c->offscreen && !c->can_show) return DH_E_UNSUPPORTED;
	if (d->max_w < 1 || d->max_w > DHW_MAX_DIM) return DH_E_INVAL;
	if (d->max_h < 1 || d->max_h > DHW_MAX_DIM) return DH_E_INVAL;
	if (d->w < 1 || d->w > d->max_w) return DH_E_INVAL;
	if (d->h < 1 || d->h > d->max_h) return DH_E_INVAL;
	if (!dhw_scale_valid(d->scale_pct)) return DH_E_INVAL;
	if (d->pixel_order != DH_PIX_BGRA_LE && d->pixel_order != DH_PIX_ARGB_BE) return DH_E_INVAL;
	if (d->alpha != DH_ALPHA_PREMUL && d->alpha != DH_ALPHA_OPAQUE_X) return DH_E_INVAL;
	if (d->style & ~DHW_STYLE_ALL) return DH_E_INVAL;
	if ((d->style & DH_STYLE_POPUP) && d->style != (DH_STYLE_BORDERLESS | DH_STYLE_POPUP)) return DH_E_INVAL;
	if (d->x != 0 || d->y != 0) return DH_E_INVAL;
	return DH_OK;
}

// SET on a window (a queue handle has no window to set) whose maximum is c->max_w x c->max_h. The title bytes are read only for DH_WSET_TITLE.
static inline int32_t dhw_check_set(const dhw_set_body *b, const dhw_ctx *c) {
	if (c->is_queue) return DH_E_INVAL;
	if (b->what < DH_WSET_TITLE || b->what > DH_WSET_HIDE) return DH_E_INVAL;
	if (b->title_len > DHW_TITLE_MAX) return DH_E_INVAL;
	if (b->what == DH_WSET_TITLE) return dhw_utf8_ok(b->title, b->title_len) ? DH_OK : DH_E_INVAL;
	if (b->what != DH_WSET_FRAME) return DH_OK;
	if (b->w < 1 || b->w > c->max_w) return DH_E_INVAL;
	if (b->h < 1 || b->h > c->max_h) return DH_E_INVAL;
	if (!dhw_scale_valid(b->scale_pct)) return DH_E_INVAL;
	if (b->x < -DHW_COORD_MAX || b->x > DHW_COORD_MAX) return DH_E_INVAL;
	if (b->y < -DHW_COORD_MAX || b->y > DHW_COORD_MAX) return DH_E_INVAL;
	return DH_OK;
}

// SCREEN: the handle must be the connection's queue; an index past the last screen (c->n_screens) is DH_E_INVAL.
static inline int32_t dhw_check_screen(const dhw_screen_body *b, const dhw_ctx *c) {
	if (!c->offscreen && !c->can_show) return DH_E_UNSUPPORTED;
	if (!c->is_queue) return DH_E_INVAL;
	if (b->index >= c->n_screens) return DH_E_INVAL;
	return DH_OK;
}

static inline int dhw_target_zero(const dh_test_target *t) { return !(t->pidversion_lo | t->pidversion_hi | t->win); }
// One Unicode scalar: 1 to 0x10FFFF, no surrogate.
static inline int dhw_scalar_ok(uint32_t v) { return v >= 1 && v <= 0x10FFFFu && !(v >= 0xD800u && v <= 0xDFFFu); }
static inline int dhw_type_for_queue(uint32_t t) { return t == DH_EV_APP_ACTIVATE || t == DH_EV_SCREEN_CHANGED || t == DH_EV_MENU || t == DH_EV_QUIT; }
static inline int dhw_type_for_window(uint32_t t) { return (t >= DH_EV_MOUSE_MOVE && t <= DH_EV_RESIZE && t != DH_EV_APP_ACTIVATE) || t == DH_EV_MOVE; }
static inline int dhw_coord_ok(int32_t v) { return v >= -DHW_COORD_MAX && v <= DHW_COORD_MAX; }

// INJECT. A zero target is the connection's own (c->offscreen needed): a window takes types 1-9, 11, 12 and 16, the queue 10, 13, 17 and 18.
// A target names another process's window or, with win 0, its queue; that needs a DH_TEST connection and the queue handle. PRESENT_DONE
// and unknown types are never accepted. Key events follow the text in darlinghost.h: KEY_DOWN x and y are 0 or a scalar, KEY_UP has none, modifier
// keys (codes 54 to 63) have none and no REPEAT, TEXT's code is a scalar. A RESIZE must fit the window's maximum, which the caller has resolved into c->max_w and c->max_h.
static inline int32_t dhw_check_inject(const dhw_inject_body *b, const dhw_ctx *c) {
	const dh_event *e = &b->ev;
	int target_queue;
	if (dhw_target_zero(&b->target)) {
		if (!c->offscreen) return DH_E_UNSUPPORTED;
		target_queue = c->is_queue;
	} else {
		if (!c->test) return DH_E_INVAL;
		if (!c->is_queue) return DH_E_INVAL;
		target_queue = b->target.win == 0;
	}
	if (target_queue ? !dhw_type_for_queue(e->type) : !dhw_type_for_window(e->type)) return DH_E_INVAL;
	if (e->type == DH_EV_KEY_DOWN) { // x and y are characters, not a position; codes 54 to 63 are modifier keys and carry none
		int mod_key = e->code >= 54 && e->code <= 63;
		if (mod_key && (e->x || e->y || (e->flags & DH_EVF_REPEAT))) return DH_E_INVAL;
		if ((e->x && !dhw_scalar_ok((uint32_t)e->x)) || (e->y && !dhw_scalar_ok((uint32_t)e->y))) return DH_E_INVAL;
	}
	if (e->type == DH_EV_KEY_UP && (e->x || e->y)) return DH_E_INVAL;
	if (e->type == DH_EV_SCROLL && DH_SCROLL_DX(e->code) == 0 && DH_SCROLL_DY(e->code) == 0) return DH_E_INVAL; // both 0 is never sent (darlinghost.h)
	if (e->type == DH_EV_TEXT && !dhw_scalar_ok(e->code)) return DH_E_INVAL;
	if (e->type == DH_EV_RESIZE) {
		if (e->x < 1 || (uint32_t)e->x > c->max_w) return DH_E_INVAL;
		if (e->y < 1 || (uint32_t)e->y > c->max_h) return DH_E_INVAL;
		if (!dhw_scale_valid(e->code)) return DH_E_INVAL;
	}
	if (e->type == DH_EV_SCROLL && e->code == 0) return DH_E_INVAL;
	if (e->type == DH_EV_MOVE && (!dhw_coord_ok(e->x) || !dhw_coord_ok(e->y))) return DH_E_INVAL;
	return DH_OK;
}

// ATTACH: a DH_TEST connection's queue handle, naming a window (win 0 would be a queue).
static inline int32_t dhw_check_attach(const dhw_attach_body *b, const dhw_ctx *c) {
	if (!c->test) return DH_E_INVAL;
	if (!c->is_queue) return DH_E_INVAL;
	if (b->target.win == 0) return DH_E_INVAL;
	return DH_OK;
}
#endif
