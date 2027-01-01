// SPDX-License-Identifier: GPL-3.0-only
// Shared by win_test.c and win_life.c: a guest of the window kind in one process, driven through the stand-in core (standin/mock_core.h).
#ifndef WIN_HELPERS_H
#define WIN_HELPERS_H
#pragma clang diagnostic ignored "-Wunused-function" // each test program uses some of the helpers
#include <dispatch/dispatch.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "dh_bell.h"
#include "dh_ring.h"
#include "dh_window.h"
#include "dh_window_proto.h"
#include "dh_region.h"
#include "mock_core.h"

extern int standin_region_fail;
#define T mach_task_self()
static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } fflush(stdout); } while (0)
#define FOFF DH_OFFSCREEN
#define FTEST (DH_OFFSCREEN | DH_TEST)

typedef struct G { dh_chan *ch; uint32_t handle, region_bytes, max_w, max_h; mach_port_t rx, entry, pbell; dhw_region *reg; dh_ring ring; int disp_ok; } G;

static uint64_t now_ms(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000; }
static uint32_t nports(void) {
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nc, tc;
	if (mach_port_names(T, &n, &nc, &t, &tc)) return 0;
	vm_deallocate(T, (vm_address_t)n, nc * sizeof *n); vm_deallocate(T, (vm_address_t)t, tc * sizeof *t);
	return nc;
}
static dhw_create_body wb(uint32_t w, uint32_t h, uint32_t mw, uint32_t mh) {
	return (dhw_create_body){ DHW_KIND_WINDOW, { 0, 0, w, h, mw, mh, DH_STYLE_TITLED, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL } };
}
static dhw_create_body qb(void) { return (dhw_create_body){ DHW_KIND_QUEUE, { 0 } }; }

// The guest's doorbell: a port it receives on, and one send reference that the provider takes over (the core's copy of the descriptor).
static int32_t gopen(G *g, uint32_t conn, uint32_t flags, uint32_t mode, dhw_create_body b) {
	memset(g, 0, sizeof *g);
	mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &g->rx);
	mach_port_insert_right(T, g->rx, g->rx, MACH_MSG_TYPE_MAKE_SEND);
	g->ch = mc_new(&dh_window_ops, conn, flags, mode);
	dh_rsp r;
	int32_t st = mc_open(g->ch, &b, sizeof b, &g->rx, 1, &r);
	if (st) { g->ch = NULL; return st; }
	g->handle = r.body[1]; g->region_bytes = r.body[2]; g->entry = r.ports[0].name; g->pbell = r.ports[1].name;
	g->disp_ok = r.ports[0].disposition == MACH_MSG_TYPE_COPY_SEND && r.ports[1].disposition == MACH_MSG_TYPE_COPY_SEND;
	mach_vm_address_t a = 0;
	if (mach_vm_map(T, &a, g->region_bytes, 0, VM_FLAGS_ANYWHERE, g->entry, 0, FALSE, VM_PROT_READ | VM_PROT_WRITE, VM_PROT_READ | VM_PROT_WRITE, VM_INHERIT_NONE)) { fprintf(stderr, "map failed\n"); exit(2); }
	g->reg = (dhw_region *)a; g->max_w = b.desc.max_w; g->max_h = b.desc.max_h;
	dh_ring_init(&g->ring, DH_RING_CONSUMER, &g->reg->head, &g->reg->tail, g->reg->events, DHW_RING_N, sizeof(dh_event));
	return DH_OK;
}
// close() and the wait for dh_chan_closed. The guest's own port goes too; 0 if dh_chan_closed came.
static int gclose(G *g, int release_rx) {
	int rc = 0;
	if (g->ch) { mc_close(g->ch); rc = mc_wait_closed(g->ch, 30000); g->ch = NULL; }
	if (g->reg) mach_vm_deallocate(T, (mach_vm_address_t)g->reg, g->region_bytes);
	g->reg = NULL;
	if (release_rx && g->rx) { mach_port_mod_refs(T, g->rx, MACH_PORT_RIGHT_RECEIVE, -1); g->rx = MACH_PORT_NULL; }
	return rc;
}
static int32_t ctl(G *g, int32_t id, const void *body, uint32_t n) { dh_rsp r; return mc_control(g->ch, id, body, n, &r); }
__attribute__((unused)) static int32_t ctl_r(G *g, int32_t id, const void *body, uint32_t n, dh_rsp *r) { return mc_control(g->ch, id, body, n, r); }
static dh_event ev(uint32_t type, int32_t x, int32_t y, uint32_t code) { return (dh_event){ type, 0, x, y, code, 0, 0, 0 }; }
static int32_t inject_t(G *g, dh_test_target t, dh_event e) { dhw_inject_body b = { g->handle, t, e }; return ctl(g, DH_MSG_WIN_INJECT, &b, sizeof b); }
static int32_t inject(G *g, dh_event e) { return inject_t(g, (dh_test_target){ 0 }, e); }
__attribute__((unused)) static int32_t set_frame(G *g, uint32_t w, uint32_t h) { dhw_set_body b = { g->handle, DH_WSET_FRAME, 0, 0, w, h, 100, 0, { 0 } }; return ctl(g, DH_MSG_WIN_SET, &b, sizeof b); }

// Reads up to want events, waiting for the doorbell (after taking it, the ring is read again) and ringing the provider after each pop. guard_ms
// only ends a wait that would never end; it is never what a case measures.
static int read_events(G *g, dh_event *out, int want, uint64_t guard_ms) {
	int n = 0; uint64_t end = now_ms() + guard_ms;
	while (n < want) {
		uint32_t done = 0;
		if (dh_ring_pop(&g->ring, out + n, (uint32_t)(want - n), &done) < 0) break;
		if (done) { n += (int)done; dh_bell_ring(g->pbell); continue; }
		if (now_ms() > end) break;
		dh_bell_wait(g->rx, 100000);
	}
	return n;
}
static int stat_of(const char *key) {
	char b[128], k[32]; snprintf(k, sizeof k, "%s=", key);
	dh_window_ops.stats(b, sizeof b);
	char *p = strstr(b, k);
	return p ? atoi(p + strlen(k)) : -1;
}
static int wait_until(int (*f)(void *), void *a, uint64_t guard_ms) { uint64_t end = now_ms() + guard_ms; while (!f(a)) { if (now_ms() > end) return 0; usleep(500); } return 1; }

// A present as the guest makes it, with the doorbell after it.
static int32_t present(G *g, uint32_t w, uint32_t h, uint32_t notify) {
	static uint32_t px[64 * 64]; dh_present_desc d = { w, h, w, 100, notify ? DH_PRESENT_NOTIFY : 0 };
	dhw_wait wt = { 1000000, NULL, NULL };
	int32_t st = dhw_publish(g->reg, g->max_w, g->max_h, &d, px, sizeof px, NULL, 0, notify, &wt);
	dh_bell_ring(g->pbell);
	return st;
}
#endif
