// SPDX-License-Identifier: GPL-3.0-only
// win_fuzz SEED ROUNDS: a hostile guest under dh-run, for a provider built with sanitizers (win_fuzz.sh). Speaks raw Mach: nearly valid requests
// with one bad value, wrong sizes, attachments nobody asked for, scribbling over the shared region, floods without reading replies. Ends 0 if an
// honest client is still served afterwards. It never shows a titled window, and the others only far outside every screen: a person works there.
#include "dh_bootstrap_raw.h"
#include "dh_menu_proto.h"
#include "dh_proto.h"
#include "dh_window_shm.h"
#include "dh_window_proto.h"
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static uint64_t rs;
static uint32_t R(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 16); }
static uint32_t nasty(void) {
	static const uint32_t v[] = { 0, 1, 2, 3, 7, 49, 50, 100, 200, 400, 401, 4095, 4096, 4097, 16384, 65535, 65536, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFFFFFF, 0xFFFFFFFE, 1000000, 1000001 };
	return R() % 4 ? v[R() % (sizeof v / 4)] : R();
}
static mach_port_t conn, mine, reply; static long sent, answered, reconnects, regions, shows, menus; static uint32_t queue; // queue: the handle of the connection queue, 0: none yet
typedef union { mach_msg_header_t h; uint8_t b[70000]; uint32_t w[17500]; } big;
static big in, out;
typedef struct { uint32_t handle; int shown_ok; uint32_t bytes; vm_address_t at; mach_port_t bell; } win;
static win W[6]; static int nw;

static void win_drop(int i) { if (W[i].at) vm_deallocate(mach_task_self(), W[i].at, W[i].bytes); if (W[i].bell) mach_port_deallocate(mach_task_self(), W[i].bell); W[i] = W[--nw]; }
// Sends q and waits shortly for an answer, which is left in "in" (0: an answer came).
static int call(mach_port_t to, mach_msg_header_t *q, unsigned wait) {
	q->msgh_remote_port = to; q->msgh_local_port = wait ? reply : MACH_PORT_NULL; q->msgh_voucher_port = 0;
	q->msgh_bits = (q->msgh_bits & MACH_MSGH_BITS_COMPLEX) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, wait ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	kern_return_t k = mach_msg(q, MACH_SEND_MSG | MACH_SEND_TIMEOUT, q->msgh_size, 0, 0, 200, 0);
	if (k) { mach_msg_destroy(q); return (int)k; }
	sent++;
	if (!wait) return 1;
	k = mach_msg(&in.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_LARGE, 0, sizeof in, reply, wait, 0);
	if (!k) answered++;
	return k ? 1 : 0;
}
static int connect_once(void) {
	mach_port_t svc; dh_msg_connect q; memset(&q, 0, sizeof q);
	while (nw) win_drop(0);
	if (conn) { mach_port_deallocate(mach_task_self(), conn); conn = 0; }
	if (mine) mach_port_mod_refs(mach_task_self(), mine, MACH_PORT_RIGHT_RECEIVE, -1);
	if (reply) mach_port_mod_refs(mach_task_self(), reply, MACH_PORT_RIGHT_RECEIVE, -1); // a late answer to an old request must not pass for a new one
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &mine) || mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &reply)) return 0;
	if (dh_bs_look_up(bootstrap_port, "org.darlinghq.host", &svc)) return 0;
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_CONNECT; q.b.msgh_descriptor_count = 1;
	q.client = (mach_msg_port_descriptor_t){ .name = mine, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q.body.api_version = DH_API_VERSION;
	int r = call(svc, &q.h, 3000); mach_port_deallocate(mach_task_self(), svc);
	dh_msg_connect_reply *a = (void *)&in;
	if (r || in.h.msgh_id != DH_MSG_CONNECT_REPLY || a->body.status) return 0;
	conn = a->conn.name; queue = 0; return 1;
}
static int connect_again(void) { for (int i = 0; i < 20; i++) { if (connect_once()) return 1; usleep(100000); } return 0; }

static void create(int honest) {
	static const uint32_t st[] = { DH_STYLE_BORDERLESS, DH_STYLE_BORDERLESS | DH_STYLE_POPUP, DH_STYLE_TITLED | DH_STYLE_RESIZABLE, DH_STYLE_TITLED, 0 };
	dhw_msg_create q; memset(&q, 0, sizeof q); mach_port_t rx;
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rx)) return;
	uint32_t s = honest ? st[0] : st[R() % 5];
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_CREATE; q.b.msgh_descriptor_count = 1;
	q.doorbell = (mach_msg_port_descriptor_t){ .name = rx, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	if (!honest && R() % 8 == 0) q.doorbell = (mach_msg_port_descriptor_t){ .name = R() % 2 ? mach_task_self() : conn, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR }; // a kernel object, the provider's own port
	uint32_t w = 1 + R() % 200, h = 1 + R() % 200;
	q.body.kind = honest || R() % 8 ? DHW_KIND_WINDOW : R() % 2 ? DHW_KIND_QUEUE : nasty();
	q.body.desc = (dh_window_desc){ 0, 0, w, h, w + R() % 200, h + R() % 200, s, 50 + R() % 351, 1 + R() % 2, 1 + R() % 2 };
	if (!honest && R() % 4 == 0) ((uint32_t *)&q.body.desc)[R() % 10] = nasty();
	s = q.body.desc.style;
	int r = call(conn, &q.h, 1000); dhw_msg_create_reply *a = (void *)&in;
	if (!r && in.h.msgh_id == DH_MSG_WIN_REPLY(DH_MSG_WIN_CREATE) && (in.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) && !a->body.status) {
		if (nw == 6) win_drop((int)(R() % 6)); // forgotten, not destroyed: the provider's limits are at work too
		win *n = &W[nw++]; *n = (win){ .handle = a->body.handle, .bytes = a->body.region_bytes, .bell = a->doorbell.name, .shown_ok = !(s & ~(uint32_t)(DH_STYLE_BORDERLESS | DH_STYLE_POPUP)) && (s & DH_STYLE_BORDERLESS) ? 1 : 0 };
		if (vm_map(mach_task_self(), &n->at, n->bytes, 0, VM_FLAGS_ANYWHERE, a->region.name, 0, 0, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE)) n->at = 0; else regions++;
		mach_port_deallocate(mach_task_self(), a->region.name);
	} else if (!r) mach_msg_destroy(&in.h);
	if (R() % 2) mach_port_mod_refs(mach_task_self(), rx, MACH_PORT_RIGHT_RECEIVE, -1); // half the doorbells are dead; the others stay, unread
}
// The connection's queue, which a menu needs.
static void open_queue(void) {
	dhw_msg_create q; memset(&q, 0, sizeof q); mach_port_t rx;
	if (queue || mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rx)) return;
	q.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_CREATE; q.b.msgh_descriptor_count = 1; q.body.kind = DHW_KIND_QUEUE;
	q.doorbell = (mach_msg_port_descriptor_t){ .name = rx, .disposition = MACH_MSG_TYPE_MAKE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	if (call(conn, &q.h, 1000)) return;
	if (in.h.msgh_id == DH_MSG_WIN_REPLY(DH_MSG_WIN_CREATE) && !((dhw_msg_create_reply *)&in)->body.status) queue = ((dhw_msg_create_reply *)&in)->body.handle;
	mach_msg_destroy(&in.h);
}
// A menu that fits; then, unless honest, one or two words of it or its size are spoiled. 1: taken.
static int menu(int honest, uint32_t n, unsigned wait) {
	open_queue();
	dhw_menu_body *b = (void *)(&out.h + 1); dhw_menu_item *it = (void *)(b + 1); uint32_t tl = 0, bar = 0; uint8_t *t = (uint8_t *)(it + n); static uint8_t depth[DHW_MENU_ITEMS];
	memset(&out, 0, sizeof out);
	for (uint32_t i = 0; i < n; i++) {
		uint32_t p = i ? 1 + R() % i : 0, len = R() % 24; if (bar < DHW_MENU_BAR && R() % 8 == 0) p = 0;
		if (p && (it[p - 1].kind != DHW_MK_SUBMENU || depth[p - 1] >= DHW_MENU_DEPTH)) p = 1;
		bar += !p; depth[i] = p ? depth[p - 1] + 1 : 1;
		it[i] = (dhw_menu_item){ i + 1, p, p ? 1 + R() % 3 : DHW_MK_SUBMENU, R() % 4, 0, 0, tl, len };
		if (it[i].kind == DHW_MK_ITEM && R() % 4 == 0) { it[i].key = 'a' + R() % 26; it[i].mods = DH_MOD_CMD; }
		for (uint32_t k = 0; k < len; k++) t[tl + k] = (uint8_t)(' ' + R() % 90);
		tl += len;
	}
	b->handle = queue; b->count = n; b->text_len = tl;
	uint32_t size = (uint32_t)sizeof(mach_msg_header_t) + dhw_menu_size(n, tl), words = size / 4;
	if (!honest) for (uint32_t k = R() % 3; k--;) out.w[6 + R() % (R() % 2 && n ? 8 * n + 3 : words - 6)] = nasty();
	if (!honest && R() % 16 == 0) size = R() % 2 ? DHW_MENU_MSG : DHW_MENU_MSG + 4;
	out.h.msgh_id = DH_MSG_WIN_MENU; out.h.msgh_size = size;
	if (call(conn, &out.h, wait)) return 0;
	int ok = in.h.msgh_id == DH_MSG_WIN_REPLY(DH_MSG_WIN_MENU) && !((dhw_msg_menu_reply *)&in)->status && ((dhw_msg_menu_reply *)&in)->serial;
	if (in.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) mach_msg_destroy(&in.h);
	menus += ok; return ok;
}
static void quit_answer(void) {
	dhw_msg_quit q; memset(&q, 0, sizeof q); q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_QUIT; q.body.handle = R() % 4 ? queue : nasty(); q.body.asking = R() % 2 ? R() % 2 : nasty();
	if (!call(conn, &q.h, 100)) mach_msg_destroy(&in.h);
}
static int32_t far(void) { int32_t v = 100000 + (int32_t)(R() % 1000000); return R() % 2 ? v : -v; } // now and then past the allowed 1000000
static void set(unsigned wait) {
	dhw_msg_set q; memset(&q, 0, sizeof q); win *w = nw ? &W[R() % (uint32_t)nw] : 0;
	q.h.msgh_size = sizeof q; q.h.msgh_id = DH_MSG_WIN_SET; q.body.handle = w && R() % 16 ? w->handle : nasty();
	uint32_t what = 1 + R() % 4;
	if (what == DH_WSET_SHOW && (!w || w->shown_ok != 2 || q.body.handle != w->handle)) what = DH_WSET_FRAME; // only a borderless one, after a far frame
	q.body.what = what; q.body.x = far(); q.body.y = far(); q.body.w = 1 + R() % 200; q.body.h = 1 + R() % 200; q.body.scale_pct = 50 + R() % 351;
	q.body.title_len = R() % (DHW_TITLE_MAX + 1); uint32_t clean = R() % 2; // a broken character early would hide what a wrong length does
	for (uint32_t i = 0; i < DHW_TITLE_MAX; i++) q.body.title[i] = clean || R() % 8 ? 'a' + R() % 26 : (uint8_t)R();
	if (R() % 4 == 0) { uint32_t n = nasty(); switch (R() % 4) { case 0: q.body.w = n; break; case 1: q.body.h = n; break; case 2: q.body.scale_pct = n; break; default: q.body.title_len = n; } }
	if (R() % 32 == 0) { q.body.what = nasty(); if (q.body.what == DH_WSET_SHOW) q.body.what = 5; }
	if (!call(conn, &q.h, wait)) {
		int32_t st = ((dhw_msg_status_reply *)&in)->body.status;
		if (in.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) mach_msg_destroy(&in.h);
		if (q.body.what == DH_WSET_SHOW && !st) shows++;
		if (what == DH_WSET_FRAME && w && w->shown_ok && !st && q.body.what == what && q.body.handle == w->handle) w->shown_ok = 2;
	}
}
static void other(void) {
	memset(&out, 0, 4096); static const int ids[] = { DH_MSG_WIN_DESTROY, DH_MSG_WIN_SCREEN, DH_MSG_WIN_INJECT, DH_MSG_WIN_ATTACH }; static const uint32_t sz[] = { sizeof(dhw_msg_destroy), sizeof(dhw_msg_screen), sizeof(dhw_msg_inject), sizeof(dhw_msg_attach) };
	uint32_t k = R() % 4; out.h.msgh_id = ids[k]; out.h.msgh_size = sz[k];
	for (uint32_t i = 6; i < sz[k] / 4; i++) out.w[i] = nasty();
	if (nw && R() % 4) out.w[6] = W[R() % (uint32_t)nw].handle;
	if (!call(conn, &out.h, 100)) mach_msg_destroy(&in.h);
}
// Any id, any size up to 64 KiB, and attachments of every type.
static void garbage(void) {
	static uint8_t page[20000]; uint32_t size = R() % 8 ? 24 + 4 * (R() % 300) : 24 + 4 * (R() % 16000), at = 6; memset(&out, 0, sizeof(mach_msg_header_t));
	out.h.msgh_id = R() % 4 ? 1000 + (int)(R() % 210) : (int)nasty();
	for (uint32_t i = 6; i < size / 4; i++) out.w[i] = R() % 3 ? nasty() : R();
	if (out.h.msgh_id == DH_MSG_WIN_SET && size >= 32 && out.w[7] == DH_WSET_SHOW) out.w[7] = 9;
	if (R() % 2) {
		uint32_t n = R() % 6; size = (size < 28 + n * 16 ? 28 + n * 16 : size); out.w[6] = n; at = 7; out.h.msgh_bits = MACH_MSGH_BITS_COMPLEX;
		for (uint32_t i = 0; i < n; i++) {
			if (R() % 3 == 0) { mach_msg_ool_descriptor_t d = { .address = page, .size = R() % sizeof page, .deallocate = 0, .copy = MACH_MSG_VIRTUAL_COPY, .type = MACH_MSG_OOL_DESCRIPTOR }; memcpy(&out.w[at], &d, sizeof d); at += sizeof d / 4; }
			else { mach_msg_port_descriptor_t d = { .name = R() % 3 ? mine : R() % 2 ? mach_task_self() : MACH_PORT_NULL, .type = MACH_MSG_PORT_DESCRIPTOR }; d.disposition = d.name == mine ? MACH_MSG_TYPE_MAKE_SEND : MACH_MSG_TYPE_COPY_SEND; memcpy(&out.w[at], &d, sizeof d); at += sizeof d / 4; }
		}
		// What follows the attachments may not look like SHOW for a window that stands on a screen.
		if (out.h.msgh_id == DH_MSG_WIN_SET) out.h.msgh_id = DH_MSG_WIN_INJECT;
	}
	out.h.msgh_size = size;
	if (!call(conn, &out.h, 20)) mach_msg_destroy(&in.h);
}
static void scribble(void) { // the region is ours to write: heads, tails, sizes, damage, and the pixels' place
	if (!nw) return;
	win *w = &W[R() % (uint32_t)nw]; if (!w->at) return;
	volatile uint32_t *p = (volatile uint32_t *)w->at;
	for (int n = 1 + (int)(R() % 24); n--;) p[R() % 2 ? R() % 64 : R() % (DHW_OFF_PIXELS / 4)] = nasty();
	dh_msg_doorbell b; memset(&b, 0, sizeof b); b.h.msgh_size = sizeof b; b.h.msgh_id = R() % 8 ? DH_MSG_DOORBELL : (int)nasty();
	b.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); b.h.msgh_remote_port = w->bell;
	mach_msg(&b.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof b, 0, 0, 0, 0);
}

int main(int argc, char **argv) {
	if (argc != 3) return 2;
	uint32_t seed = (uint32_t)atoi(argv[1]); long rounds = atol(argv[2]); rs = 0x9E3779B97F4A7C15ull ^ ((uint64_t)seed << 20 | seed); for (int i = 0; i < 8; i++) R();
	if (!connect_again()) { printf("FAIL no connection at the start\n"); return 1; }
	for (long i = 0; i < rounds; i++) {
		mach_port_type_t ty; if (mach_port_type(mach_task_self(), conn, &ty) || (ty & MACH_PORT_TYPE_DEAD_NAME)) { reconnects++; if (!connect_again()) { printf("FAIL round %ld: no new connection, is the provider gone?\n", i); return 1; } }
		switch (R() % 19) {
		case 16: case 17: menu(0, R() % 8 ? R() % 40 : R() % DHW_MENU_ITEMS, 500); break;
		case 18: if (R() % 64 == 0) for (int k = 0; k < 300; k++) menu(1, 200, 0); else quit_answer(); break; // a flood of whole menus
		case 0: case 1: create(0); break;
		case 2: case 3: case 4: case 5: set(500); break;
		case 6: case 7: other(); break;
		case 8: if (R() % 8 == 0) garbage(); break; // most of it ends the connection, as it must
		case 9: case 10: if (R() % 64 == 0) for (int k = 0; k < 2000; k++) set(0); break; // a flood, nobody reads
		case 11: if (R() % 64 == 0) { reconnects++; if (!connect_again()) { printf("FAIL round %ld: no new connection\n", i); return 1; } } break;
		default: scribble();
		}
	}
	int ok = connect_again(); if (ok) { create(1); ok = nw == 1 && menu(1, DHW_MENU_ITEMS, 3000); }
	printf("%s seed %u: %ld sent, %ld answered, %ld new connections, %ld regions, %ld windows shown; %ld menus taken; an honest window and the largest menu afterwards: %s\n", ok && regions > 20 && shows > 0 && menus > 10 ? "ok  " : "FAIL", seed, sent, answered, reconnects, regions, shows, menus, ok ? "served" : "refused");
	return ok && regions > 20 && shows > 0 && menus > 10 ? 0 : 1;
}
