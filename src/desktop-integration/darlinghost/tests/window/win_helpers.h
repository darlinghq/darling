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
#include "win_proc.h"

extern int standin_region_fail;
#define T mach_task_self()
static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } fflush(stdout); } while (0)
#define FOFF DH_OFFSCREEN
#define FTEST (DH_OFFSCREEN | DH_TEST)

typedef struct G { dh_chan *ch; uint32_t handle, region_bytes, max_w, max_h; mach_port_t rx, entry, pbell, gbell; dhw_region *reg; dh_ring ring; int disp_ok; } G;

static uint64_t now_ms(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000; }
// Port names of this process, counted in groups. Group 0 (nports) must come back exactly: everything that is not made by a libdispatch worker
// thread for itself. Group 1: a receive right with no send right at all (its reply port for Mach calls). Group 2: the send right to the
// thread itself. Group 3: the send right to a Mach semaphore (its parking semaphore). Each of the groups 1 to 3 may grow by at most one per
// thread (ro_ok), so a reply port of ours that is left behind still shows.
static uint32_t count_ports(int group) {
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nc, tc; uint32_t c = 0;
	if (mach_port_names(T, &n, &nc, &t, &tc)) return 0;
	for (mach_msg_type_number_t i = 0; i < nc; i++) {
		int g = 0;
		if ((t[i] & MACH_PORT_TYPE_RECEIVE) && !(t[i] & (MACH_PORT_TYPE_SEND | MACH_PORT_TYPE_SEND_ONCE | MACH_PORT_TYPE_PORT_SET))) g = 1;
		else if ((t[i] & MACH_PORT_TYPE_SEND) && !(t[i] & MACH_PORT_TYPE_RECEIVE)) {
			natural_t kt = 0; mach_vm_address_t ka = 0;
			if (mach_port_kobject(T, n[i], &kt, &ka) == KERN_SUCCESS) g = kt == 1 /* IKOT_THREAD_CONTROL */ ? 2 : kt == 23 /* IKOT_SEMAPHORE */ ? 3 : 0;
		}
		if (g == group) c++;
	}
	vm_deallocate(T, (vm_address_t)n, nc * sizeof *n); vm_deallocate(T, (vm_address_t)t, tc * sizeof *t);
	return c;
}
typedef struct { uint32_t g[4]; } portcount;
static portcount ports_ro(void) { portcount p; for (int k = 0; k < 4; k++) p.g[k] = count_ports(k); return p; }
static mach_port_name_t snap_names[1024]; static uint32_t snap_n;
static void snap_ports(void) { // the names now, for dump_new()
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nc, tc; snap_n = 0;
	if (mach_port_names(T, &n, &nc, &t, &tc)) return;
	for (mach_msg_type_number_t i = 0; i < nc && i < 1024; i++) snap_names[snap_n++] = n[i];
	vm_deallocate(T, (vm_address_t)n, nc * sizeof *n); vm_deallocate(T, (vm_address_t)t, tc * sizeof *t);
}
static void dump_new(void) { // the names that are not in the snapshot
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nc, tc;
	if (mach_port_names(T, &n, &nc, &t, &tc)) return;
	for (mach_msg_type_number_t i = 0; i < nc; i++) {
		int old = 0; for (uint32_t k = 0; k < snap_n; k++) old |= snap_names[k] == n[i];
		if (old) continue;
		natural_t kt = 0; mach_vm_address_t ka = 0; mach_port_kobject(T, n[i], &kt, &ka);
		fprintf(stderr, "  new name %x type %x kobject %u\n", n[i], t[i], kt);
	}
	vm_deallocate(T, (vm_address_t)n, nc * sizeof *n); vm_deallocate(T, (vm_address_t)t, tc * sizeof *t);
}
static uint32_t nports(void) { return count_ports(0); }
static void dump_ports(const char *tag) { // debugging aid: the names and their right types
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nc, tc;
	if (mach_port_names(T, &n, &nc, &t, &tc)) return;
	for (mach_msg_type_number_t i = 0; i < nc; i++) {
		natural_t kt = 0; mach_vm_address_t ka = 0; mach_port_kobject(T, n[i], &kt, &ka);
		fprintf(stderr, "  %s name %x type %x kobject %u\n", tag, n[i], t[i], kt);
	}
	vm_deallocate(T, (vm_address_t)n, nc * sizeof *n); vm_deallocate(T, (vm_address_t)t, tc * sizeof *t);
}
static int ro_ok(portcount p0) {
	thread_act_array_t th; mach_msg_type_number_t nt = 0;
	if (task_threads(T, &th, &nt)) return 0;
	for (mach_msg_type_number_t i = 0; i < nt; i++) mach_port_deallocate(T, th[i]);
	vm_deallocate(T, (vm_address_t)th, nt * sizeof *th);
	portcount p = ports_ro(); int ok = 1;
	for (int k = 1; k < 4; k++) ok &= p.g[k] <= p0.g[k] + nt; // one per thread in each group
	return ok;
}
static dhw_create_body wb(uint32_t w, uint32_t h, uint32_t mw, uint32_t mh) {
	return (dhw_create_body){ DHW_KIND_WINDOW, { 0, 0, w, h, mw, mh, DH_STYLE_TITLED, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL } };
}
static dhw_create_body qb(void) { return (dhw_create_body){ DHW_KIND_QUEUE, { 0 } }; }

// The guest's doorbell: a port it receives on, and one send reference to a port of the helper process (win_proc.h) that the provider takes over.
static int32_t gopen(G *g, uint32_t conn, uint32_t flags, uint32_t mode, dhw_create_body b) {
	memset(g, 0, sizeof *g);
	mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &g->rx);
	mach_port_insert_right(T, g->rx, g->rx, MACH_MSG_TYPE_MAKE_SEND);
	mach_port_t bell = wp_bell(g->rx); // the provider rings a port of the helper process, which passes each ring on to g->rx
	g->ch = mc_new(&dh_window_ops, conn, flags, mode);
	dh_rsp r;
	mach_port_mod_refs(T, g->rx, MACH_PORT_RIGHT_SEND, -1); // the helper holds its own send right to rx
	g->gbell = bell;
	int32_t st = mc_open(g->ch, &b, sizeof b, &bell, 1, &r);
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
