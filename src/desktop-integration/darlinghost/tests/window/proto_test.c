// SPDX-License-Identifier: GPL-3.0-only
// Unit tests of dh_window_proto.h: schema rows and the hostile-input table of every validator. Prints "ok   case" or "FAIL case", exits 1 on any FAIL.
#include <stdio.h>
#include <string.h>
#include "dh_window_proto.h"

static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)
#define OK DH_OK
#define INV DH_E_INVAL
#define UNS DH_E_UNSUPPORTED
enum { A = 0xFFFFFFFFu };

static void test_schema(void) {
	int ids = 1, sizes = 1, blocks = 1, replies = 1, classes = 1;
	for (uint32_t i = 0; i < DH_WINDOW_N_SCHEMA; i++) {
		const dh_msg_schema *s = &dh_window_schema[i];
		for (uint32_t j = i + 1; j < DH_WINDOW_N_SCHEMA; j++) ids &= s->id != dh_window_schema[j].id;
		sizes &= s->size >= 24 && s->size < 1024 && s->size % 4 == 0;
		blocks &= s->id >= DH_ID_WINDOW_FIRST && s->id <= DH_ID_WINDOW_LAST;
		classes &= s->port_class == (s->id < 1300 ? DH_PORT_CONNECTION : DH_PORT_REPLY);
	}
	for (int id = DH_MSG_WIN_CREATE; id <= DH_MSG_WIN_QUIT; id++) {
		const dh_msg_schema *q = 0, *r = 0;
		for (uint32_t i = 0; i < DH_WINDOW_N_SCHEMA; i++) { if (dh_window_schema[i].id == id) q = &dh_window_schema[i]; if (dh_window_schema[i].id == DH_MSG_WIN_REPLY(id)) r = &dh_window_schema[i]; }
		replies &= q && r;
	}
	CHECK("schema: sixteen rows, ids unique", DH_WINDOW_N_SCHEMA == 16 && ids);
	CHECK("schema: ids inside the window block, requests on the connection port, replies on the reply port", blocks && classes);
	CHECK("schema: every request has a reply row, sizes are sane", replies && sizes);
	const dh_msg_schema *c = &dh_window_schema[0], *cr = &dh_window_schema[6], *ar = &dh_window_schema[11];
	CHECK("schema: sizes 84, 28, 568, 32, 72, 40 and replies 64, 28, 28, 68, 28, 64",
	      c[0].size == 84 && c[1].size == 28 && c[2].size == 568 && c[3].size == 32 && c[4].size == 72 && c[5].size == 40 && cr[0].size == 64 && cr[1].size == 28 && cr[2].size == 28 && cr[3].size == 68 && cr[4].size == 28 && ar->size == 64);
	CHECK("schema: descriptors 1 in, 2 out for CREATE and 1 out for ATTACH, none elsewhere", c[0].n_desc == 1 && cr[0].n_desc == 2 && ar->n_desc == 1 && c[1].n_desc + c[2].n_desc + c[3].n_desc + c[4].n_desc + c[5].n_desc + cr[1].n_desc + cr[2].n_desc + cr[3].n_desc + cr[4].n_desc == 0);
	CHECK("schema: complex bit only where descriptors are", c[0].complex && cr[0].complex && ar->complex && !c[1].complex && !c[2].complex && !cr[3].complex);
}

static void test_utf8(void) {
	struct { const char *name; const uint8_t s[8]; uint32_t n; int ok; } t[] = {
		{ "empty", { 0 }, 0, 1 }, { "ascii", { 'a', 'b' }, 2, 1 }, { "NUL byte", { 'a', 0, 'b' }, 3, 1 },
		{ "U+00E9", { 0xC3, 0xA9 }, 2, 1 }, { "U+20AC", { 0xE2, 0x82, 0xAC }, 3, 1 }, { "U+10FFFF", { 0xF4, 0x8F, 0xBF, 0xBF }, 4, 1 }, { "U+1F600", { 0xF0, 0x9F, 0x98, 0x80 }, 4, 1 },
		{ "lone continuation", { 0x80 }, 1, 0 }, { "C0 80 overlong", { 0xC0, 0x80 }, 2, 0 }, { "C1 BF overlong", { 0xC1, 0xBF }, 2, 0 },
		{ "E0 80 80 overlong", { 0xE0, 0x80, 0x80 }, 3, 0 }, { "F0 80 80 80 overlong", { 0xF0, 0x80, 0x80, 0x80 }, 4, 0 },
		{ "surrogate ED A0 80", { 0xED, 0xA0, 0x80 }, 3, 0 }, { "above U+10FFFF", { 0xF4, 0x90, 0x80, 0x80 }, 4, 0 }, { "F5", { 0xF5, 0x80, 0x80, 0x80 }, 4, 0 },
		{ "FF", { 0xFF }, 1, 0 }, { "cut after the lead byte", { 'a', 0xC3 }, 2, 0 }, { "cut inside a 4-byte form", { 0xF0, 0x9F, 0x98 }, 3, 0 },
		{ "bad continuation", { 0xE2, 0x28, 0xA1 }, 3, 0 }, { "the byte after n is not read", { 'a', 0xC3, 0xA9 }, 1, 1 },
		{ "a 2-byte form cut by one byte, its tail just beyond n", { 0xC3, 0xA9 }, 1, 0 }, { "a 3-byte form cut by one byte", { 0xE2, 0x82, 0xAC }, 2, 0 },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) { char nm[80]; snprintf(nm, sizeof nm, "utf8: %s", t[i].name); CHECK(nm, dhw_utf8_ok(t[i].s, t[i].n) == t[i].ok); }
}

typedef struct { const char *name; uint32_t idx, val; int32_t want; } row; // one word of a valid body changed to val
static void test_create(void) {
	dhw_ctx on = { .offscreen = 1 }, off = { 0 };
	dhw_create_body g = { DHW_KIND_WINDOW, { 0, 0, 64, 48, 4096, 4096, DHW_STYLE_ALL & ~DH_STYLE_POPUP, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL } };
	CHECK("create: a valid window at the limits", dhw_check_create(&g, &on) == OK);
	row t[] = { // idx into dh_window_desc: x y w h max_w max_h style scale pixel_order alpha
		{ "x 1", 0, 1, INV }, { "y A", 1, A, INV }, { "w 0", 2, 0, INV }, { "w max", 2, 4096, OK }, { "w max+1", 2, 4097, INV }, { "h 0", 3, 0, INV }, { "h max+1", 3, 4097, INV },
		{ "max_w 0", 4, 0, INV }, { "max_w 4097", 4, 4097, INV }, { "max_w 1 with w 64", 4, 1, INV }, { "max_h 0", 5, 0, INV }, { "max_h 4097", 5, 4097, INV },
		{ "style unknown bit", 6, 0x40, INV }, { "style popup", 6, 0x30, OK }, { "style popup not borderless", 6, 0x20, INV }, { "style popup titled", 6, 0x31, INV }, { "style 0", 6, 0, OK }, { "style A", 6, A, INV }, { "scale 49", 7, 49, INV }, { "scale 50", 7, 50, OK }, { "scale 400", 7, 400, OK }, { "scale 401", 7, 401, INV },
		{ "order 0", 8, 0, INV }, { "order ARGB_BE", 8, DH_PIX_ARGB_BE, OK }, { "order 3", 8, 3, INV }, { "alpha 0", 9, 0, INV }, { "alpha OPAQUE_X", 9, DH_ALPHA_OPAQUE_X, OK }, { "alpha 3", 9, 3, INV },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		dhw_create_body b = g; uint32_t *w = (uint32_t *)&b.desc; w[t[i].idx] = t[i].val; char nm[80]; snprintf(nm, sizeof nm, "create: %s", t[i].name);
		CHECK(nm, dhw_check_create(&b, &on) == t[i].want);
	}
	dhw_create_body b = g; b.desc.max_w = 4096; b.desc.max_h = 4096; b.desc.w = 4096; b.desc.h = 4096;
	CHECK("create: 4096x4096 at 4096x4096", dhw_check_create(&b, &on) == OK);
	b = g; b.desc.w = 1; b.desc.h = 1; b.desc.max_w = 1; b.desc.max_h = 1;
	CHECK("create: 1x1", dhw_check_create(&b, &on) == OK);
	b = g; b.kind = 2; CHECK("create: kind 2", dhw_check_create(&b, &on) == INV);
	b.kind = A; CHECK("create: kind 2^32-1", dhw_check_create(&b, &on) == INV);
	CHECK("create: a window on a connection that is not offscreen", dhw_check_create(&g, &off) == UNS);
	b = g; b.desc.w = 0; CHECK("create: not offscreen wins over a bad field", dhw_check_create(&b, &off) == UNS);
	dhw_create_body q = { DHW_KIND_QUEUE, { 0 } }; dhw_ctx hq = { .has_queue = 1 };
	CHECK("create: a queue on any connection", dhw_check_create(&q, &off) == OK && dhw_check_create(&q, &on) == OK);
	CHECK("create: a second queue", dhw_check_create(&q, &hq) == INV);
	for (uint32_t i = 0; i < 10; i++) { dhw_create_body z = q; ((uint32_t *)&z.desc)[i] = 1; char nm[48]; snprintf(nm, sizeof nm, "create: queue with desc word %u set", i); CHECK(nm, dhw_check_create(&z, &on) == INV); }
}

static dhw_set_body S(uint32_t what) { dhw_set_body b; memset(&b, 0, sizeof b); b.handle = 1; b.what = what; return b; }
static void test_set(void) {
	dhw_ctx c = { .max_w = 800, .max_h = 600 };
	dhw_set_body f = S(DH_WSET_FRAME); f.x = -DHW_COORD_MAX; f.y = DHW_COORD_MAX; f.w = 800; f.h = 600; f.scale_pct = 400;
	CHECK("set: FRAME at every limit", dhw_check_set(&f, &c) == OK);
	struct { const char *name; uint32_t what; int32_t x, y; uint32_t w, h, sc, len; int32_t want; } t[] = {
		{ "what 0", 0, 0, 0, 1, 1, 100, 0, INV }, { "what 5", 5, 0, 0, 1, 1, 100, 0, INV }, { "what 2^32-1", A, 0, 0, 1, 1, 100, 0, INV },
		{ "FRAME w 0", 2, 0, 0, 0, 1, 100, 0, INV }, { "FRAME w 801", 2, 0, 0, 801, 1, 100, 0, INV }, { "FRAME h 0", 2, 0, 0, 1, 0, 100, 0, INV }, { "FRAME h 601", 2, 0, 0, 1, 601, 100, 0, INV },
		{ "FRAME scale 49", 2, 0, 0, 1, 1, 49, 0, INV }, { "FRAME scale 401", 2, 0, 0, 1, 1, 401, 0, INV }, { "FRAME x -1000001", 2, -1000001, 0, 1, 1, 100, 0, INV },
		{ "FRAME x 1000001", 2, 1000001, 0, 1, 1, 100, 0, INV }, { "FRAME y -1000001", 2, 0, -1000001, 1, 1, 100, 0, INV }, { "FRAME y INT32_MIN", 2, 0, INT32_MIN, 1, 1, 100, 0, INV },
		{ "FRAME 1x1", 2, 0, 0, 1, 1, 50, 0, OK }, { "SHOW ignores frame fields", 3, 99999999, 0, 0, 0, 0, 0, OK }, { "HIDE", 4, 0, 0, 0, 0, 0, 0, OK },
		{ "title_len 513", 1, 0, 0, 0, 0, 0, 513, INV }, { "title_len 2^32-1", 1, 0, 0, 0, 0, 0, A, INV }, { "SHOW with title_len 513", 3, 0, 0, 0, 0, 0, 513, INV },
		{ "title_len 512", 1, 0, 0, 0, 0, 0, 512, OK }, { "title_len 0", 1, 0, 0, 0, 0, 0, 0, OK },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		dhw_set_body b = S(t[i].what); b.x = t[i].x; b.y = t[i].y; b.w = t[i].w; b.h = t[i].h; b.scale_pct = t[i].sc; b.title_len = t[i].len;
		memset(b.title, 'a', sizeof b.title); char nm[80]; snprintf(nm, sizeof nm, "set: %s", t[i].name);
		CHECK(nm, dhw_check_set(&b, &c) == t[i].want);
	}
	dhw_set_body b = S(DH_WSET_TITLE); memset(b.title, 'a', sizeof b.title); b.title_len = 4; b.title[2] = 0xFF;
	CHECK("set: bad UTF-8 inside the title", dhw_check_set(&b, &c) == INV);
	b.title_len = 2; CHECK("set: bad UTF-8 after title_len is not looked at", dhw_check_set(&b, &c) == OK);
	b.title_len = 512; memset(b.title, 0xE2, sizeof b.title); CHECK("set: a 512-byte title of lead bytes", dhw_check_set(&b, &c) == INV);
	for (uint32_t k = DH_WSET_TITLE; k <= DH_WSET_HIDE; k++) { b = S(k); b.w = 1; b.h = 1; b.scale_pct = 100; dhw_ctx qc = c; qc.is_queue = 1; char nm[64]; snprintf(nm, sizeof nm, "set: what %u on a queue handle", k); CHECK(nm, dhw_check_set(&b, &qc) == INV); }
	b = S(DH_WSET_FRAME); b.w = 1; b.h = 1; b.scale_pct = 100; dhw_ctx z = { 0 };
	CHECK("set: FRAME for a window whose maximum is unknown (0)", dhw_check_set(&b, &z) == INV);
}

static void test_screen_attach(void) {
	dhw_screen_body s = { 7, 0 }; dhw_ctx q = { .offscreen = 1, .is_queue = 1, .n_screens = 1 }, w = q, off = q, none = q;
	w.is_queue = 0; off.offscreen = 0; none.n_screens = 0;
	CHECK("screen: index 0 of 1", dhw_check_screen(&s, &q) == OK);
	s.index = 1; CHECK("screen: index 1 of 1", dhw_check_screen(&s, &q) == INV);
	s.index = A; CHECK("screen: index 2^32-1", dhw_check_screen(&s, &q) == INV);
	s.index = 0; CHECK("screen: a window handle", dhw_check_screen(&s, &w) == INV);
	CHECK("screen: a connection that is not offscreen", dhw_check_screen(&s, &off) == UNS);
	CHECK("screen: a table with no screen", dhw_check_screen(&s, &none) == INV);
	dhw_attach_body a = { 7, { 1, 0, 5 } }; dhw_ctx t = { .test = 1, .is_queue = 1 }, nt = t, nq = t;
	nt.test = 0; nq.is_queue = 0;
	CHECK("attach: a driver's queue naming a window", dhw_check_attach(&a, &t) == OK);
	CHECK("attach: a connection that is not DH_TEST", dhw_check_attach(&a, &nt) == INV);
	CHECK("attach: a window handle", dhw_check_attach(&a, &nq) == INV);
	a.target.win = 0; CHECK("attach: a queue as the target", dhw_check_attach(&a, &t) == INV);
	a.target.win = A; a.target.pidversion_lo = A; a.target.pidversion_hi = A; CHECK("attach: every target word 2^32-1", dhw_check_attach(&a, &t) == OK);
}

static dhw_inject_body I(uint32_t type, uint32_t pvlo, uint32_t win, int32_t x, int32_t y, uint32_t code) {
	dhw_inject_body b; memset(&b, 0, sizeof b); b.handle = 3; b.target.pidversion_lo = pvlo; b.target.win = win; b.ev.type = type; b.ev.x = x; b.ev.y = y; b.ev.code = code; return b;
}
static void test_inject(void) {
	dhw_ctx win = { .offscreen = 1, .max_w = 800, .max_h = 600 }, q = { .offscreen = 1, .is_queue = 1 }, drv = { .test = 1, .is_queue = 1, .max_w = 800, .max_h = 600 };
	dhw_ctx off = { .max_w = 800, .max_h = 600 }, offq = { .is_queue = 1 }, tw = { .test = 1, .max_w = 800, .max_h = 600 };
	for (uint32_t t = 0; t <= 19; t++) {
		int kx = (t == DH_EV_KEY_UP) ? 0 : 5; dhw_inject_body b = I(t, 0, 0, kx, kx, 100); int wok = (t >= 1 && t <= 12 && t != 10) || t == 16, qok = t == 10 || t == 13 || t == 17 || t == 18;
		char nm[80]; snprintf(nm, sizeof nm, "inject: own window, type %u", t); CHECK(nm, dhw_check_inject(&b, &win) == (wok ? OK : INV));
		snprintf(nm, sizeof nm, "inject: own queue, type %u", t); CHECK(nm, dhw_check_inject(&b, &q) == (qok ? OK : INV));
		b = I(t, 5, 9, kx, kx, 100); snprintf(nm, sizeof nm, "inject: test target window, type %u", t); CHECK(nm, dhw_check_inject(&b, &drv) == (wok ? OK : INV));
		b = I(t, 5, 0, kx, kx, 100); snprintf(nm, sizeof nm, "inject: test target queue, type %u", t); CHECK(nm, dhw_check_inject(&b, &drv) == (qok ? OK : INV));
	}
	dhw_inject_body b = I(DH_EV_MOUSE_MOVE, 0, 0, 1, 1, 0);
	{ dhw_inject_body s0 = I(DH_EV_SCROLL, 0, 0, 5, 5, DH_SCROLL_CODE(0, 0)), s1 = I(DH_EV_SCROLL, 0, 0, 5, 5, DH_SCROLL_CODE(-3, 0)), s2 = I(DH_EV_SCROLL, 0, 0, 5, 5, DH_SCROLL_CODE(0, 1));
	  CHECK("inject: a scroll of 0 and 0 is refused", dhw_check_inject(&s0, &win) == INV);
	  CHECK("inject: a scroll with one amount is accepted", dhw_check_inject(&s1, &win) == OK && dhw_check_inject(&s2, &win) == OK); }
	CHECK("inject: own window on a connection that is not offscreen", dhw_check_inject(&b, &off) == UNS && dhw_check_inject(&(dhw_inject_body){ .ev.type = DH_EV_APP_ACTIVATE }, &offq) == UNS);
	b = I(DH_EV_MOUSE_MOVE, 5, 9, 1, 1, 0);
	CHECK("inject: a target on a connection that is not DH_TEST", dhw_check_inject(&b, &win) == INV && dhw_check_inject(&b, &q) == INV);
	CHECK("inject: a target through a window handle", dhw_check_inject(&b, &tw) == INV);
	b = I(DH_EV_MOUSE_MOVE, 0, 9, 1, 1, 0); CHECK("inject: a target with only a window set", dhw_check_inject(&b, &drv) == OK);
	b = I(DH_EV_MOUSE_MOVE, 0, 0, 1, 1, 0); b.target.pidversion_hi = 1; CHECK("inject: a target with only pidversion_hi set", dhw_check_inject(&b, &drv) == INV);
	struct { const char *name; int32_t x, y; uint32_t code; int32_t want; } t[] = {
		{ "RESIZE 800x600 scale 400", 800, 600, 400, OK }, { "RESIZE 1x1 scale 50", 1, 1, 50, OK }, { "RESIZE x 0", 0, 5, 100, INV }, { "RESIZE x 801", 801, 5, 100, INV }, { "RESIZE y 0", 5, 0, 100, INV },
		{ "RESIZE y 601", 5, 601, 100, INV }, { "RESIZE x -1", -1, 5, 100, INV }, { "RESIZE y INT32_MIN", 5, INT32_MIN, 100, INV }, { "RESIZE scale 49", 5, 5, 49, INV }, { "RESIZE scale 401", 5, 5, 401, INV },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		b = I(DH_EV_RESIZE, 0, 0, t[i].x, t[i].y, t[i].code); char nm[80]; snprintf(nm, sizeof nm, "inject: %s", t[i].name); CHECK(nm, dhw_check_inject(&b, &win) == t[i].want);
	}
	b = I(DH_EV_RESIZE, 0, 0, 5, 5, 100); dhw_ctx z = { .offscreen = 1 };
	CHECK("inject: RESIZE for a window whose maximum is unknown (0)", dhw_check_inject(&b, &z) == INV);
	b = I(DH_EV_MOUSE_MOVE, 0, 0, INT32_MIN, INT32_MAX, A);
	CHECK("inject: extreme positions pass, the provider clamps them", dhw_check_inject(&b, &win) == OK);
}

static void test_keys(void) {
	dhw_ctx win = { .offscreen = 1, .max_w = 800, .max_h = 600 };
	struct { const char *name; uint32_t type, flags; int32_t x, y; uint32_t code; int32_t want; } t[] = {
		{ "key down: no characters", DH_EV_KEY_DOWN, 0, 0, 0, 0, OK }, { "key down: a and a", DH_EV_KEY_DOWN, 0, 97, 97, 0, OK },
		{ "key down: U+10FFFF", DH_EV_KEY_DOWN, 0, 0x10FFFF, 0x10FFFF, 0, OK }, { "key down: x past U+10FFFF", DH_EV_KEY_DOWN, 0, 0x110000, 0, 0, INV },
		{ "key down: x a surrogate", DH_EV_KEY_DOWN, 0, 0xD800, 0, 0, INV }, { "key down: x the last surrogate", DH_EV_KEY_DOWN, 0, 0xDFFF, 0, 0, INV },
		{ "key down: x negative", DH_EV_KEY_DOWN, 0, -1, 0, 0, INV }, { "key down: y a surrogate", DH_EV_KEY_DOWN, 0, 0, 0xD800, 0, INV },
		{ "key down: y past U+10FFFF", DH_EV_KEY_DOWN, 0, 0, 0x110000, 0, INV }, { "key down: a repeat with characters", DH_EV_KEY_DOWN, DH_EVF_REPEAT, 97, 97, 0, OK },
		{ "key down: modifier key 54", DH_EV_KEY_DOWN, 0, 0, 0, 54, OK }, { "key down: modifier key 63", DH_EV_KEY_DOWN, 0, 0, 0, 63, OK },
		{ "key down: modifier key 54 with x", DH_EV_KEY_DOWN, 0, 97, 0, 54, INV }, { "key down: modifier key 63 with y", DH_EV_KEY_DOWN, 0, 0, 97, 63, INV },
		{ "key down: modifier key with REPEAT", DH_EV_KEY_DOWN, DH_EVF_REPEAT, 0, 0, 57, INV }, { "key down: code 64 is not a modifier key", DH_EV_KEY_DOWN, 0, 97, 97, 64, OK },
		{ "key down: code 53 is not a modifier key", DH_EV_KEY_DOWN, DH_EVF_REPEAT, 97, 97, 53, OK },
		{ "key up: no characters", DH_EV_KEY_UP, 0, 0, 0, 0, OK }, { "key up: x 5", DH_EV_KEY_UP, 0, 5, 0, 0, INV }, { "key up: y 5", DH_EV_KEY_UP, 0, 0, 5, 0, INV },
		{ "key up: modifier key", DH_EV_KEY_UP, 0, 0, 0, 56, OK },
		{ "text: a", DH_EV_TEXT, 0, 0, 0, 97, OK }, { "text: U+10FFFF", DH_EV_TEXT, 0, 0, 0, 0x10FFFF, OK }, { "text: code 0", DH_EV_TEXT, 0, 0, 0, 0, INV },
		{ "text: past U+10FFFF", DH_EV_TEXT, 0, 0, 0, 0x110000, INV }, { "text: a surrogate", DH_EV_TEXT, 0, 0, 0, 0xD800, INV },
	};
	for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
		dhw_inject_body b = I(t[i].type, 0, 0, t[i].x, t[i].y, t[i].code); b.ev.flags = t[i].flags;
		CHECK(t[i].name, dhw_check_inject(&b, &win) == t[i].want);
	}
}

int main(void) {
	test_schema(); test_utf8(); test_create(); test_set(); test_screen_attach(); test_inject(); test_keys();
	puts(fails ? "proto_test: FAILED" : "proto_test: ok");
	return fails != 0;
}
