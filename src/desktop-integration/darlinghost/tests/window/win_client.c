// SPDX-License-Identifier: GPL-3.0-only
// win_client: the window calls of the client library (client/dh_client_window.c) against a real dh-provider process that has the window kind
// registered (tests/window/client.sh builds that provider for the test; the shipped one has no such kind).
// Usage: win_client MODE PROVIDER LOG    MODE: api present events thread lock overflow kill killwait killlock
// One line per case: "ok   NAME" or "FAIL NAME: got G, want W"; then "CASES n". Exit 1 if a case failed.
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#include "dh_client_chan.h"
#include "dh_proto.h"
#include "dh_test_spawn.h"
#include "dh_window_shm.h"
#include "machsrv.h"
#include <fcntl.h>
#include <mach/mach_vm.h>
#include <pthread.h>
#include <servers/bootstrap.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define T mach_task_self()
static int fails, ncases;
static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
	fflush(stdout);
}
static void nap_ms(int ms) { usleep((useconds_t)ms * 1000); }

static struct machsrv S;
static pid_t prov;
static atomic_int pstop;
static uint32_t conn;
static void *pump(void *a) { while (!atomic_load(&pstop)) machsrv_step(&S, 20); return a; }
static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); _exit(128 + sig); }
static uint32_t pidversion(mach_port_t svc)
{
	union { mach_msg_header_t h; char b[256]; } m = { 0 };
	mach_port_t rp = 0; uint32_t pv = 0;
	mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &rp);
	m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE); m.h.msgh_size = 24; m.h.msgh_remote_port = svc; m.h.msgh_local_port = rp; m.h.msgh_id = DH_MSG_PING;
	if (!mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 24, 0, 0, 20000, 0) &&
	    !mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof m, rp, 20000, 0))
		pv = ((const mach_msg_audit_trailer_t *)(m.b + m.h.msgh_size))->msgh_audit.val[7];
	mach_port_mod_refs(T, rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return pv;
}
static pthread_t reaper; static _Atomic int prov_killed;
// Says so, on stdout, when the provider ends by itself: its exit status or signal (the harness kills it on purpose only through kill_provider and at the end).
static void *reap(void *x)
{
	int st = 0; pid_t p = prov;
	if (waitpid(p, &st, 0) == p && !prov_killed) printf("PROVIDER DIED: %s %d\n", WIFSIGNALED(st) ? "signal" : "exit status", WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st)), fflush(stdout);
	return x;
}
// The provider runs under --test, so a client with flags 0 is offscreen (DH_PROVIDER_MODE=test says it may).
static int start_provider(const char *bin, const char *log)
{
	int fd = open(log, O_WRONLY | O_CREAT | O_APPEND, 0644); char e[16]; pthread_t th; uint32_t v, md, pv;
	int sigs[] = { SIGALRM, SIGTERM, SIGINT, SIGHUP, SIGABRT };
	if (fd < 0) return -1;
	dup2(fd, 2); close(fd);
	for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) signal(sigs[i], on_kill);
	if (machsrv_init(&S) || machsrv_declare(&S, "org.darlinghq.host.test") == MACH_PORT_NULL) return -1;
	char *av[] = { (char *)bin, "--test", NULL };
	if (dh_test_spawn_provider(&S, av, &prov) || prov <= 0) { prov = 0; return -1; }
	for (int i = 0; i < 1100 && S.table[0].kind != MS_CHECKED_IN; i++) machsrv_step(&S, 10);
	if (!(pv = pidversion(S.table[0].port))) return -1;
	bootstrap_port = S.service; snprintf(e, sizeof e, "%u", pv);
	setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	pthread_create(&reaper, 0, reap, 0);
	pthread_create(&th, 0, pump, 0);
	int r = dh_host_resolve();
	atomic_store(&pstop, 1); pthread_join(th, 0);
	return r || dh_connect(DH_API_VERSION, 0, &conn, &v, &md) ? -1 : 0;
}
static void kill_provider(void) { atomic_store(&prov_killed, 1); kill(prov, SIGKILL); pthread_join(reaper, 0); prov = 0; }

// Kernel objects of this task, for the cycles: memory entries, and the user references of every name that is not a kernel object.
static int entries(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k == IPC_OTYPE_NAMED_ENTRY) n++;
	}
	vm_deallocate(T, (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(T, (vm_address_t)ty, nt * sizeof *ty);
	return n;
}
#ifdef __x86_64__
#define SLACK 5 // Rosetta frees the ports of dead threads late
#define LAST_RIGHT MACH_PORT_RIGHT_SEND_ONCE
#else
#define SLACK 0
#define LAST_RIGHT MACH_PORT_RIGHT_DEAD_NAME
#endif
static int refs(void)
{
	mach_port_name_array_t nm; mach_port_type_array_t ty; mach_msg_type_number_t nn = 0, nt = 0; int n = 0;
	if (mach_port_names(T, &nm, &nn, &ty, &nt)) return -1;
	for (unsigned i = 0; i < nn; i++) {
		natural_t k = 0; mach_vm_address_t a; mach_port_urefs_t u = 0;
		if (!(ty[i] & MACH_PORT_TYPE_DEAD_NAME) && !mach_port_kobject(T, nm[i], &k, &a) && k && k != IPC_OTYPE_UNKNOWN) continue;
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= LAST_RIGHT; r++) if (!mach_port_get_refs(T, nm[i], r, &u)) n += (int)u;
	}
	vm_deallocate(T, (vm_address_t)nm, nn * sizeof *nm); vm_deallocate(T, (vm_address_t)ty, nt * sizeof *ty);
	return n;
}
static int mapped(uint64_t a)
{
	mach_vm_address_t at = a; mach_vm_size_t sz = 0; vm_region_basic_info_data_64_t i; mach_msg_type_number_t c = VM_REGION_BASIC_INFO_COUNT_64; mach_port_t o;
	return !mach_vm_region(T, &at, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&i, &c, &o) && at <= a;
}

static dh_window_desc desc(uint32_t w, uint32_t h) { return (dh_window_desc){ 0, 0, w, h, w, h, 0, 100, DH_PIX_BGRA_LE, DH_ALPHA_PREMUL }; }
static uint32_t mkwin(uint32_t w, uint32_t h) { dh_window_desc d = desc(w, h); uint32_t win = 0; return dh_window_create(conn, &d, &win) ? 0 : win; }
// The provider's region of a window, as the client mapped it (the record's internal region 1); valid until the window is closed.
static dhw_region *regof(uint32_t win)
{
	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW); uint64_t a = 0;
	if (c) { dh_cchan_region(c, 1, &a); dh_cchan_leave(c); }
	return (dhw_region *)(uintptr_t)a;
}
static dh_event key(uint32_t code) { return (dh_event){ .type = DH_EV_KEY_DOWN, .code = code }; }

static void api_cases(void)
{
	uint32_t w = 0, w2 = 0, q = 0; dh_window_desc d = desc(64, 48), b; dh_screen_info_t si; dh_event e;
	expect("create: NULL desc", dh_window_create(conn, NULL, &w), DH_E_INVAL);
	expect("create: NULL win", dh_window_create(conn, &d, NULL), DH_E_INVAL);
#define BAD(name, field, val) b = d; b.field = (val); expect("create: " name, dh_window_create(conn, &b, &w), DH_E_INVAL)
	BAD("w 0", w, 0); BAD("w above max", w, 65); BAD("max_w 4097", max_w, 4097); BAD("max_h 0", max_h, 0); BAD("scale 49", scale_pct, 49);
	BAD("pixel order 0", pixel_order, 0); BAD("alpha 0", alpha, 0); BAD("unknown style bit", style, 0x20); BAD("x 1", x, 1);
	expect("create: a stale connection", dh_window_create(conn + 1, &d, &w), DH_E_HANDLE);
	dh_screen_info(conn, 0, &si); // the queue, which stays open, is in the baseline
	int e0 = entries(), r0 = refs();
	expect("create", dh_window_create(conn, &d, &w), DH_OK);
	expect("create: the handle is not 0", w != 0, 1);
	expect("create: a second window", dh_window_create(conn, &d, &w2) + (w2 == w || !w2), DH_OK);
	expect("screen_info: NULL out", dh_screen_info(conn, 0, NULL), DH_E_INVAL);
	expect("screen_info: index 0", dh_screen_info(conn, 0, &si), DH_OK);
	expect("screen_info: 1440x900 at 100 %, 60 Hz", si.w == 1440 && si.h == 900 && si.scale_pct == 100 && si.refresh_mhz == 60000, 1);
	expect("screen_info: index 1 is past the last", dh_screen_info(conn, 1, &si), DH_E_INVAL);
	dh_cchan *qc = dh_cchan_enter(conn, 0, DH_CK_WINDOW);
	expect("the queue is registered as channel 0", qc != NULL, 1);
	if (qc) dh_cchan_leave(qc);
	expect("doorbell port of the queue", dh_doorbell_port(conn, 0, &q) + (q == 0), DH_OK);
	expect("doorbell port of a window", dh_doorbell_port(conn, w, &q) + (q == 0), DH_OK);
	const char *t = "caf\xc3\xa9", *bad8 = "\xc3\x28"; char big[513];
	memset(big, 'a', sizeof big);
	expect("set: title", dh_window_set(conn, w, DH_WSET_TITLE, NULL, t, 5), DH_OK);
	expect("set: an empty title", dh_window_set(conn, w, DH_WSET_TITLE, NULL, NULL, 0), DH_OK);
	expect("set: 512 bytes", dh_window_set(conn, w, DH_WSET_TITLE, NULL, big, 512), DH_OK);
	expect("set: 513 bytes", dh_window_set(conn, w, DH_WSET_TITLE, NULL, big, 513), DH_E_TOO_BIG);
	expect("set: NULL title with a length", dh_window_set(conn, w, DH_WSET_TITLE, NULL, NULL, 3), DH_E_INVAL);
	expect("set: invalid UTF-8", dh_window_set(conn, w, DH_WSET_TITLE, NULL, bad8, 2), DH_E_INVAL);
	expect("set: FRAME without a desc", dh_window_set(conn, w, DH_WSET_FRAME, NULL, NULL, 0), DH_E_INVAL);
	b = d; b.x = 10; b.y = -20; b.w = 32; b.h = 24;
	expect("set: FRAME", dh_window_set(conn, w, DH_WSET_FRAME, &b, NULL, 0), DH_OK);
	b.w = 65; expect("set: FRAME wider than max_w", dh_window_set(conn, w, DH_WSET_FRAME, &b, NULL, 0), DH_E_INVAL);
	b.w = 32; b.scale_pct = 0; expect("set: FRAME scale 0", dh_window_set(conn, w, DH_WSET_FRAME, &b, NULL, 0), DH_E_INVAL);
	b.scale_pct = 100; b.x = 1000001; expect("set: FRAME x 1000001", dh_window_set(conn, w, DH_WSET_FRAME, &b, NULL, 0), DH_E_INVAL);
	expect("set: SHOW and HIDE with no desc", dh_window_set(conn, w, DH_WSET_SHOW, NULL, NULL, 0) + dh_window_set(conn, w, DH_WSET_HIDE, NULL, NULL, 0), DH_OK);
	expect("set: what 0 and 5", dh_window_set(conn, w, 0, NULL, NULL, 0) + dh_window_set(conn, w, 5, NULL, NULL, 0), 2 * DH_E_INVAL);
	expect("set: win 0", dh_window_set(conn, 0, DH_WSET_SHOW, NULL, NULL, 0), DH_E_INVAL);
	expect("set: no such window", dh_window_set(conn, w + 1000, DH_WSET_SHOW, NULL, NULL, 0), DH_E_HANDLE);
	expect("inject: NULL event", dh_inject_event(conn, w, NULL), DH_E_INVAL);
	e = key(1); e.type = DH_EV_PRESENT_DONE; expect("inject: PRESENT_DONE cannot be forged", dh_inject_event(conn, w, &e), DH_E_INVAL);
	e.type = DH_EV_APP_ACTIVATE; expect("inject: APP_ACTIVATE into a window", dh_inject_event(conn, w, &e), DH_E_INVAL);
	expect("inject: APP_ACTIVATE into the queue", dh_inject_event(conn, 0, &e), DH_OK);
	e.type = DH_EV_MOUSE_DOWN; expect("inject: a mouse event into the queue", dh_inject_event(conn, 0, &e), DH_E_INVAL);
	e = key(5); e.x = 0xD800; expect("inject: KEY_DOWN with a surrogate", dh_inject_event(conn, w, &e), DH_E_INVAL);
	e = key(5); e.type = DH_EV_RESIZE; e.x = 65; e.y = 10; e.code = 100; expect("inject: RESIZE past the maximum", dh_inject_event(conn, w, &e), DH_E_INVAL);
	e = key(5); expect("inject: a key", dh_inject_event(conn, w, &e), DH_OK);
	expect("inject: no such window", dh_inject_event(conn, w + 1000, &e), DH_E_HANDLE);
	uint64_t a = (uint64_t)(uintptr_t)regof(w);
	expect("destroy: win 0", dh_window_destroy(conn, 0), DH_E_INVAL);
	expect("destroy", dh_window_destroy(conn, w), DH_OK);
	expect("destroy: the mapping is gone", mapped(a), 0);
	expect("destroy again", dh_window_destroy(conn, w), DH_E_HANDLE);
	expect("set after destroy", dh_window_set(conn, w, DH_WSET_SHOW, NULL, NULL, 0), DH_E_HANDLE);
	expect("inject after destroy", dh_inject_event(conn, w, &e), DH_E_HANDLE);
	expect("next_event after destroy", dh_next_event(conn, w, &e, 0), DH_E_HANDLE);
	expect("the other window is not affected", dh_inject_event(conn, w2, &e), DH_OK);
	dh_window_destroy(conn, w2);
	for (int i = 0; i < 100; i++) { uint32_t x = mkwin(256, 256); if (!x || dh_window_destroy(conn, x)) { expect("100 create and destroy cycles", i, 100); break; } }
	nap_ms(300); // the provider frees its side behind the reply
	expect("100 cycles: references back", refs() - r0 > SLACK, 0);
	expect("100 cycles: no memory entry left", entries() - e0 > SLACK, 0);
	dh_window_desc huge = desc(4096, 4096); uint32_t hw = 0;
	expect("create: 4096 x 4096", dh_window_create(conn, &huge, &hw), DH_OK);
	expect("create: its region is mapped", regof(hw) != NULL, 1);
	expect("create: 4096 x 4096 is destroyed", dh_window_destroy(conn, hw), DH_OK);
	expect("disconnect", dh_disconnect(conn), DH_OK);
}

static long now_ms(void) { return (long)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000); }
static uint32_t px(dhw_region *r, uint32_t max_w, uint32_t x, uint32_t y) { return *(uint32_t *)((uint8_t *)r + DHW_OFF_PIXELS + (size_t)y * dhw_stride(max_w) + (size_t)x * 4); }
static dh_present_desc pd(uint32_t w, uint32_t h, uint32_t sp, uint32_t flags) { return (dh_present_desc){ w, h, sp, 100, flags }; }
static void present_cases(void)
{
	enum { W = 64, H = 48 };
	static uint32_t a[W * H], bb[W * H], big[(W + 3) * H];
	dh_event e; uint32_t win = mkwin(W, H);
	expect("a window to present to", win != 0, 1);
	dhw_region *r = regof(win);
	for (int i = 0; i < W * H; i++) { a[i] = 0xff0000ff; bb[i] = 0xff00ff00; }
	dh_present_desc p = pd(W, H, W, 0);
	expect("present: the first frame, no rects", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_OK);
	expect("present: one present counted, the frame is in the region", r->present_count * 100 + (px(r, W, 0, 0) == 0xff0000ff) * 10 + (px(r, W, W - 1, H - 1) == 0xff0000ff), 111);
	dh_rect rc[17]; for (int i = 0; i < 17; i++) rc[i] = (dh_rect){ i, i, 4, 4 };
	dh_rect one = { 8, 8, 8, 8 };
	expect("present: one rect", dh_present(conn, win, &p, bb, sizeof bb, &one, 1), DH_OK);
	expect("present: only the rect was copied", (px(r, W, 8, 8) == 0xff00ff00) + 2 * (px(r, W, 7, 8) == 0xff0000ff) + 4 * (px(r, W, 16, 16) == 0xff0000ff) + 8 * (px(r, W, 0, 0) == 0xff0000ff), 15);
	expect("present: 16 rects", dh_present(conn, win, &p, bb, sizeof bb, rc, 16), DH_OK);
	expect("present: the 16th rect was copied", px(r, W, 16, 16) == 0xff00ff00, 1);
	uint32_t n0 = r->present_count;
#define NOTHING(name, want, call) expect("present: " name, (call), want); expect("present: " name ", nothing was presented", r->present_count, n0)
	NOTHING("17 rects", DH_E_LIMIT, dh_present(conn, win, &p, a, sizeof a, rc, 17));
	NOTHING("NULL rects with 1", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, NULL, 1));
	NOTHING("NULL rects with 17 is INVAL first", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, NULL, 17));
	dh_rect out = { 60, 0, 8, 8 }, empty = { 0, 0, 0, 5 }, neg = { -1, 0, 4, 4 }, wrap = { 2, 0, 0x7fffffff, 4 };
	NOTHING("a rect past the frame", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, &out, 1));
	NOTHING("an empty rect", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, &empty, 1));
	NOTHING("a negative x", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, &neg, 1));
	NOTHING("x + w that wraps in 32 bits", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a, &wrap, 1));
	dh_present_desc q = pd(W, H, W - 1, 0);
	NOTHING("stride below w", DH_E_INVAL, dh_present(conn, win, &q, a, sizeof a, NULL, 0));
	NOTHING("the buffer one byte short", DH_E_INVAL, dh_present(conn, win, &p, a, sizeof a - 1, NULL, 0));
	q = pd(W, H, W + 3, 0);
	for (int i = 0; i < (W + 3) * H; i++) big[i] = 0xff123456;
	uint32_t exact = (uint32_t)((((uint64_t)(H - 1) * (W + 3) + W) * 4));
	NOTHING("stride_px counts pixels: one byte short of ((h - 1) * stride + w) * 4", DH_E_INVAL, dh_present(conn, win, &q, big, exact - 1, NULL, 0));
	expect("present: a stride of w + 3 in exactly ((h - 1) * stride + w) * 4 bytes", dh_present(conn, win, &q, big, exact, NULL, 0), DH_OK);
	n0 = r->present_count;
	q = pd(4, 5, 0x40000000u, 0);
	NOTHING("a size that wraps in 32 bits", DH_E_INVAL, dh_present(conn, win, &q, a, 16, NULL, 0));
	q = pd(W, H, W, 2); NOTHING("an unknown flag", DH_E_INVAL, dh_present(conn, win, &q, a, sizeof a, NULL, 0));
	q = pd(W + 1, H, W + 1, 0); NOTHING("w above max_w", DH_E_INVAL, dh_present(conn, win, &q, a, sizeof a, NULL, 0));
	q = pd(0, H, W, 0); NOTHING("w 0", DH_E_INVAL, dh_present(conn, win, &q, a, sizeof a, NULL, 0));
	q = pd(W, H, W, 0); q.scale_pct = 49; NOTHING("scale 49", DH_E_INVAL, dh_present(conn, win, &q, a, sizeof a, NULL, 0));
	NOTHING("no desc", DH_E_INVAL, dh_present(conn, win, NULL, a, sizeof a, NULL, 0));
	NOTHING("no pixels", DH_E_INVAL, dh_present(conn, win, &p, NULL, sizeof a, NULL, 0));
	NOTHING("win 0", DH_E_INVAL, dh_present(conn, 0, &p, a, sizeof a, NULL, 0));
	NOTHING("no such window", DH_E_HANDLE, dh_present(conn, win + 1000, &p, a, sizeof a, NULL, 0));
	q = pd(W, H, W, DH_PRESENT_NOTIFY);
	expect("present: with NOTIFY", dh_present(conn, win, &q, a, sizeof a, NULL, 0), DH_OK);
	expect("present: PRESENT_DONE arrives (the provider was rung) with the count", dh_next_event(conn, win, &e, 5000000) == DH_OK && e.type == DH_EV_PRESENT_DONE ? e.code : 0, n0 + 1);
	q = pd(32, 24, 32, 0); q.scale_pct = 200;
	expect("present: a new size and scale is a full frame", dh_present(conn, win, &q, bb, 32 * 24 * 4, &one, 1), DH_OK);
	expect("present: so all of it was copied", (px(r, W, 0, 0) == 0xff00ff00) + 2 * (px(r, W, 31, 23) == 0xff00ff00) + 4 * (r->w == 32 && r->scale_pct == 200), 7);
	expect("destroy", dh_window_destroy(conn, win), DH_OK);
	expect("present after destroy", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_E_HANDLE);
	dh_disconnect(conn);
}

struct inj { uint32_t win, n; _Atomic int32_t r; };
static void *injector(void *x)
{
	struct inj *j = x;
	for (uint32_t i = 0; i < j->n; i++) { dh_event e = key(i); if ((j->r = dh_inject_event(conn, j->win, &e))) break; }
	return x;
}
struct delay { uint32_t win, ms; };
static void *late_inject(void *x) { struct delay *d = x; dh_event e = key(77); nap_ms((int)d->ms); dh_inject_event(conn, d->win, &e); return x; }

static void events_cases(void)
{
	dh_event e; uint32_t win = mkwin(64, 48), p = 0; long t;
	expect("a window", win != 0, 1);
	t = now_ms(); expect("next_event: nothing waiting, timeout 0", dh_next_event(conn, win, &e, 0), DH_E_TIMEOUT);
	expect("next_event: timeout 0 returns at once", now_ms() - t < 500, 1);
	t = now_ms(); expect("next_event: 150 ms timeout", dh_next_event(conn, win, &e, 150000), DH_E_TIMEOUT);
	expect("next_event: it waited the time, not much more", now_ms() - t >= 140 && now_ms() - t < 2000, 1);
	expect("next_event: NULL event", dh_next_event(conn, win, NULL, 0), DH_E_INVAL);
	e = key(7); e.x = 'a'; e.y = 'A'; e.mods = DH_MOD_SHIFT; dh_inject_event(conn, win, &e);
	memset(&e, 0, sizeof e);
	expect("next_event: an injected key", dh_next_event(conn, win, &e, 5000000), DH_OK);
	expect("next_event: its fields", e.type == DH_EV_KEY_DOWN && e.code == 7 && e.x == 'a' && e.y == 'A' && e.mods == DH_MOD_SHIFT, 1);
	for (uint32_t i = 0; i < 5; i++) { e = key(100 + i); dh_inject_event(conn, win, &e); }
	uint32_t ok = 0;
	for (uint32_t i = 0; i < 5; i++) ok += dh_next_event(conn, win, &e, 5000000) == DH_OK && e.code == 100 + i;
	expect("next_event: five in order", ok, 5);
	pthread_t th; struct delay dl = { win, 200 };
	pthread_create(&th, 0, late_inject, &dl); t = now_ms();
	expect("next_event: a wait for ever ends with the event", dh_next_event(conn, win, &e, DH_WAIT_FOREVER), DH_OK);
	expect("next_event: it came from the late event", e.code == 77 && now_ms() - t >= 150, 1);
	pthread_join(th, 0);
	expect("doorbell port", dh_doorbell_port(conn, win, &p) + (p == 0), DH_OK);
	union { mach_msg_header_t h; char b[128]; } m;
	nap_ms(100);
	while (!mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, p, 0, 0)) {} // the doorbells of the reads so far
	e = key(8); dh_inject_event(conn, win, &e);
	expect("the doorbell rings for an event", mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, p, 5000, 0), 0);
	expect("then the event is there", dh_next_event(conn, win, &e, 0) + (e.code != 8), DH_OK);
	expect("the queue is empty again", dh_next_event(conn, win, &e, 0), DH_E_TIMEOUT);
	struct inj j = { win, 1000, 0 }; uint32_t got = 0;
	pthread_create(&th, 0, injector, &j);
	pthread_join(th, 0); // all of them first: 256 are in the ring, the rest wait in the provider until the reads make room
	while (got < 1000 && dh_next_event(conn, win, &e, 10000000) == DH_OK && e.code == got) got++;
	expect("1000 events through the 256 of the ring, all in order", got, 1000);
	// the queue
	e = (dh_event){ .type = DH_EV_APP_ACTIVATE, .code = 1 }; dh_inject_event(conn, 0, &e);
	e = (dh_event){ .type = DH_EV_SCREEN_CHANGED }; dh_inject_event(conn, 0, &e);
	uint32_t types = 0;
	for (int i = 0; i < 2; i++) types = types * 100 + (dh_next_event(conn, 0, &e, 5000000) == DH_OK ? e.type : 0);
	expect("the queue (win 0) delivers its events", types, 1013);
	// a hostile provider: this process writes into the ring itself, on a window the provider never writes to
	uint32_t hw = mkwin(64, 48); dhw_region *r = regof(hw);
	dh_event bad[] = {
		{ .type = DH_EV_KEY_DOWN, .code = 1, .x = 0xD800, .y = -5, .flags = 0xff, .mods = 0xffff },
		{ .type = DH_EV_KEY_UP, .code = 2, .x = 65, .y = 66 },
		{ .type = DH_EV_TEXT, .code = 0x110000 },
		{ .type = DH_EV_KEY_DOWN, .code = 55, .x = 65, .y = 66, .flags = DH_EVF_REPEAT },
		{ .type = 99 }, { .type = DH_EV_APP_ACTIVATE }, { .type = DH_EV_RESIZE, .x = 0, .y = 5, .code = 100 }, { .type = DH_EV_RESIZE, .x = 65, .y = 5, .code = 100 },
		{ .type = DH_EV_RESIZE, .x = 10, .y = 5, .code = 49 }, { .type = DH_EV_TEXT, .code = 0x1f600, .flags = DH_EVF_REPEAT },
	};
	for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) r->events[i] = bad[i];
	__atomic_store_n(&r->head, (uint32_t)(sizeof bad / sizeof *bad), __ATOMIC_RELEASE);
	dh_event g[12]; int n = 0;
	while (n < 12 && dh_next_event(conn, hw, &g[n], 0) == DH_OK) n++;
	expect("hostile events: the unknown, misplaced and out of range ones are dropped", n, 5);
	expect("hostile events: invalid characters count as 0, flags and mods are masked", g[0].x == 0 && g[0].y == 0 && g[0].flags == (DH_EVF_REPEAT | DH_EVF_INSIDE) && g[0].mods == 0x1f, 1);
	expect("hostile events: KEY_UP carries no character", g[1].x == 0 && g[1].y == 0, 1);
	expect("hostile events: TEXT that is no scalar is 0", g[2].type == DH_EV_TEXT && g[2].code == 0, 1);
	expect("hostile events: a modifier key has no character and no REPEAT", g[3].code == 55 && g[3].x == 0 && g[3].y == 0 && !(g[3].flags & DH_EVF_REPEAT), 1);
	expect("hostile events: the valid TEXT after them is delivered", g[4].type == DH_EV_TEXT && g[4].code == 0x1f600, 1);
	__atomic_store_n(&r->head, 5000u, __ATOMIC_RELEASE);
	expect("hostile ring: a head that runs away", dh_next_event(conn, hw, &e, 0), DH_E_PROVIDER);
	expect("hostile ring: it stays broken", dh_next_event(conn, hw, &e, 0), DH_E_PROVIDER);
	// mouse, scroll and focus events of a window the provider never writes to (64 x 48)
	uint32_t mw = mkwin(64, 48); dhw_region *mr = regof(mw);
	dh_event mb[] = {
		{ .type = DH_EV_MOUSE_DOWN, .x = -2000000000, .y = 2000000000, .code = 3 }, { .type = DH_EV_MOUSE_UP, .code = 0xFFFFFFFFu },
		{ .type = DH_EV_MOUSE_MOVE, .x = 10, .y = 11, .code = 5 }, { .type = DH_EV_SCROLL, .code = 0 },
		{ .type = DH_EV_SCROLL, .x = 500, .y = -3, .code = DH_SCROLL_CODE(1, -1) }, { .type = DH_EV_FOCUS, .code = 77 }, { .type = DH_EV_FOCUS, .code = 1 },
		{ .type = DH_EV_RESIZE, .x = 32, .y = 24, .code = 100 }, { .type = DH_EV_MOUSE_DRAG, .x = 63, .y = 47, .code = 1 },
	};
	for (unsigned i = 0; i < sizeof mb / sizeof *mb; i++) mr->events[i] = mb[i];
	__atomic_store_n(&mr->head, (uint32_t)(sizeof mb / sizeof *mb), __ATOMIC_RELEASE);
	dh_event mo[12]; int mn = 0;
	while (mn < 12 && dh_next_event(conn, mw, &mo[mn], 0) == DH_OK) mn++;
	expect("mouse: a button above 31, a SCROLL of 0 and a FOCUS of 77 are dropped", mn, 6);
	expect("mouse: x is clamped to the largest size of the window", mo[0].type == DH_EV_MOUSE_DOWN && mo[0].x == 0 && mo[2].x == 63, 1);
	expect("mouse: y is clamped to the largest size of the window", mo[0].y == 47 && mo[2].y == 0, 1);
	expect("mouse: a button of 3 is kept", mo[0].code == 3, 1);
	expect("mouse: the button of MOUSE_MOVE is 0", mo[1].type == DH_EV_MOUSE_MOVE && mo[1].code == 0 && mo[1].x == 10 && mo[1].y == 11, 1);
	expect("mouse: a scroll is clamped too and keeps its code", mo[2].type == DH_EV_SCROLL && mo[2].x == 63 && mo[2].y == 0 && mo[2].code == DH_SCROLL_CODE(1, -1), 1);
	expect("mouse: FOCUS 1 is delivered", mo[3].type == DH_EV_FOCUS && mo[3].code == 1, 1);
	expect("mouse: a RESIZE does not change the clamp", mo[5].type == DH_EV_MOUSE_DRAG && mo[5].x == 63 && mo[5].y == 47 && mo[5].code == 1, 1);
	// a program that makes its window larger with DH_WSET_FRAME gets no RESIZE: a click in the new area arrives at its true position
	dh_window_desc sd = desc(32, 24), big = desc(64, 48); sd.max_w = 64; sd.max_h = 48; uint32_t sw = 0;
	expect("frame: a small window with a larger maximum", dh_window_create(conn, &sd, &sw), DH_OK);
	expect("frame: the program makes it larger", dh_window_set(conn, sw, DH_WSET_FRAME, &big, NULL, 0), DH_OK);
	dhw_region *sr = regof(sw); sr->events[0] = (dh_event){ .type = DH_EV_MOUSE_DOWN, .x = 60, .y = 40 };
	__atomic_store_n(&sr->head, 1u, __ATOMIC_RELEASE);
	dh_event se = { 0 };
	expect("mouse: a click in the area of a window that its program made larger arrives at its true position", dh_next_event(conn, sw, &se, 0) == DH_OK && se.x == 60 && se.y == 40, 1);
	dh_disconnect(conn);
}

struct first { uint32_t conn; _Atomic int32_t r; };
static atomic_int gate;
static void *screen_thread(void *x) { struct first *f = x; dh_screen_info_t si; while (!atomic_load(&gate)) {} f->r = dh_screen_info(f->conn, 0, &si); return x; }
struct pres { uint32_t win; _Atomic int32_t last; _Atomic long bad, n; };
static void *presenter(void *x)
{
	struct pres *p = x; static uint32_t px_[512 * 512]; dh_present_desc d = pd(512, 512, 512, 0);
	for (;;) {
		int32_t r = dh_present(conn, p->win, &d, px_, sizeof px_, NULL, 0);
		if (r) { p->last = r; break; }
		p->n++;
	}
	return x;
}
struct wait1 { uint32_t win; _Atomic int32_t r; _Atomic int done; };
static void *waiter(void *x) { struct wait1 *w = x; dh_event e; w->r = dh_next_event(conn, w->win, &e, DH_WAIT_FOREVER); w->done = 1; return x; }
static void thread_cases(void)
{
	int bad = 0;
	for (int i = 0; i < 20; i++) { // two threads that are first on a fresh connection
		uint32_t c, v, md; struct first f1 = { 0, 99 }, f2 = { 0, 99 }; pthread_t a, b;
		if (dh_connect(DH_API_VERSION, 0, &c, &v, &md)) { bad++; continue; }
		f1.conn = f2.conn = c; atomic_store(&gate, 0);
		pthread_create(&a, 0, screen_thread, &f1); pthread_create(&b, 0, screen_thread, &f2);
		nap_ms(5); atomic_store(&gate, 1); pthread_join(a, 0); pthread_join(b, 0);
		bad += f1.r != DH_OK || f2.r != DH_OK;
		dh_disconnect(c);
	}
	expect("two threads first on a connection: both get the screen, 20 times", bad, 0);
	int ends = 0, odd = 0;
	for (int i = 0; i < 20; i++) {
		uint32_t win = mkwin(512, 512); struct pres p = { win, 0, 0, 0 }; pthread_t th;
		pthread_create(&th, 0, presenter, &p);
		while (p.n < 3 && !p.last) nap_ms(1);
		dh_window_destroy(conn, win);
		pthread_join(th, 0);
		ends += p.last == DH_E_HANDLE; odd += p.last != DH_E_HANDLE;
	}
	expect("destroy during present on two threads: the presenter ends with DH_E_HANDLE, 20 times", ends * 100 + odd, 2000);
	uint32_t win = mkwin(64, 48); struct wait1 w = { win, 0, 0 }; pthread_t th; long t = now_ms();
	pthread_create(&th, 0, waiter, &w); nap_ms(100);
	dh_window_destroy(conn, win);
	while (!w.done && now_ms() - t < 3000) nap_ms(5);
	expect("destroy wakes a wait for ever: DH_E_HANDLE", w.done ? w.r : 1, DH_E_HANDLE);
	pthread_join(th, 0);
	win = mkwin(64, 48); w = (struct wait1){ win, 0, 0 }; t = now_ms();
	pthread_create(&th, 0, waiter, &w); nap_ms(100);
	dh_disconnect(conn);
	while (!w.done && now_ms() - t < 3000) nap_ms(5);
	expect("disconnect wakes a wait for ever: DH_E_HANDLE", w.done ? w.r : 1, DH_E_HANDLE);
	pthread_join(th, 0);
}

// Waits, up to 10 s, until the provider has taken the pending frame (the damage box is empty again) and its own word is 0; 1 if it did.
static int provider_took(dhw_region *r)
{
	for (long end = now_ms() + 10000; now_ms() < end; nap_ms(2))
		if (!__atomic_load_n(&r->x1, __ATOMIC_ACQUIRE) && !__atomic_load_n(&r->y1, __ATOMIC_ACQUIRE) && !__atomic_load_n(&r->lock_p, __ATOMIC_ACQUIRE)) return 1;
	return 0;
}
static _Atomic int wd_off;
static int wd_iters = 800;
static void *watchdog(void *x) { for (int i = 0; i < wd_iters && !wd_off; i++) nap_ms(10); if (!wd_off) { printf("FAIL %s\nCASES %d\n", (const char *)x, ncases); _exit(1); } return x; }
struct presone { uint32_t win; _Atomic int32_t r; _Atomic int done; };
static void *present_once(void *x)
{
	struct presone *p = x; static uint32_t px_[64 * 48]; dh_present_desc d = pd(64, 48, 64, 0);
	p->r = dh_present(conn, p->win, &d, px_, sizeof px_, NULL, 0); p->done = 1; return x;
}
// Two threads present full frames of two colours to one window. A sample is kept only if the guest word was 0 before and after the read and
// present_count (raised under the word, at the end of a present) was the same both times: then no present began and ended in between, and a present
// that began and was still inside at the second look would have shown the word. So an accepted sample can only be mixed if two writers were inside at
// once, or one was inside with the word clear: the fault. The frame is large (4 MB) so that overlaps are common, and after both threads are joined the
// last frame is compared as a whole.
struct twop { uint32_t win; uint32_t colour; int rounds; _Atomic int done; };
static _Atomic int two_at[2]; // round counters: a round starts when both threads have finished the one before
// The pixels are written by a present, by design, and a sample that a present touched is thrown away by the counts around it: only this read is not watched by TSan.
static __attribute__((no_sanitize("thread"), noinline)) void sample3(const uint8_t *px, uint32_t ds, uint32_t w, uint32_t h, uint32_t v[3])
{
	v[0] = *(const volatile uint32_t *)px; v[1] = *(const volatile uint32_t *)(px + (size_t)(h / 2) * ds + 4 * (w / 2)); v[2] = *(const volatile uint32_t *)(px + (size_t)(h - 1) * ds + 4 * (w - 1));
}
static void *two_presenter(void *x)
{
	struct twop *t = x; enum { W = 1024, H = 1024 }; static uint32_t f[2][W * H]; uint32_t *px = f[t->colour & 1];
	for (int i = 0; i < W * H; i++) px[i] = t->colour;
	dh_present_desc d = pd(W, H, W, 0);
	int me = t->colour & 1, other = !me;
	for (int i = 0; i < t->rounds; i++) {
		two_at[me] = i + 1; while (two_at[other] < i + 1) sched_yield();
		dh_present(conn, t->win, &d, px, sizeof f[0], NULL, 0);
	}
	t->done = 1; return x;
}
static void two_cases(void)
{
	enum { W = 1024, H = 1024 };
	dh_window_desc dd = desc(W, H); uint32_t win = 0;
	expect("two presenters: create", dh_window_create(conn, &dd, &win), DH_OK);
	dhw_region *r = regof(win); uint8_t *px = (uint8_t *)r + DHW_OFF_PIXELS; uint32_t ds = dhw_stride(W);
	struct twop a = { win, 0x11111111u, 300, 0 }, b = { win, 0x22222222u, 300, 0 };
	pthread_t ta, tb; pthread_create(&ta, 0, two_presenter, &a); pthread_create(&tb, 0, two_presenter, &b);
	long t0 = now_ms(); int kept = 0, torn = 0;
	while (now_ms() - t0 < 60000 && !(a.done && b.done)) {
		if (__atomic_load_n(&r->lock_g, __ATOMIC_ACQUIRE)) continue;
		uint32_t c0 = __atomic_load_n(&r->present_count, __ATOMIC_ACQUIRE);
		uint32_t sv[3]; sample3(px, ds, W, H, sv); uint32_t p0 = sv[0], p1 = sv[1], p2 = sv[2];
		__atomic_thread_fence(__ATOMIC_ACQUIRE);
		if (__atomic_load_n(&r->lock_g, __ATOMIC_ACQUIRE) || __atomic_load_n(&r->present_count, __ATOMIC_ACQUIRE) != c0 || !p0) continue;
		kept++; if (p0 != p1 || p1 != p2) torn++;
		if (kept > 200000) break;
	}
	pthread_join(ta, 0); pthread_join(tb, 0);
	expect("two presenters: samples were taken", kept > 100, 1);
	expect("two presenters mixed: no frame seen was a mix of the two", torn, 0);
	uint32_t last = *(uint32_t *)px; int mixed = last != 0x11111111u && last != 0x22222222u;
	for (uint32_t y = 0; y < H && !mixed; y++)
		for (uint32_t x = 0; x < W; x++) if (*(uint32_t *)(px + (size_t)y * ds + 4 * x) != last) { mixed = 1; break; }
	expect("two presenters mixed: the last frame is one whole frame", mixed, 0);
	dh_disconnect(conn);
}
static void lock_cases(void)
{
	enum { W = 64, H = 48 };
	static uint32_t a[W * H];
	uint32_t win = mkwin(W, H); dhw_region *r = regof(win); dh_present_desc p = pd(W, H, W, 0);
	expect("the first present", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_OK);
	expect("the provider took the first frame", provider_took(r), 1); // it clears its own word when it has taken the first frame: only then is the word held for ever
	uint32_t n0 = r->present_count; long t = now_ms();
	__atomic_store_n(&r->lock_p, DHW_LOCK_PROVIDER, __ATOMIC_SEQ_CST); // the provider's word set for ever: the provider side holds the region
	pthread_t wd; pthread_create(&wd, 0, watchdog, (void *)"a lock that is never released: DH_E_TIMEOUT");
	int32_t lr = dh_present(conn, win, &p, a, sizeof a, NULL, 0); wd_off = 1; pthread_join(wd, 0);
	expect("a lock that is never released: DH_E_TIMEOUT", lr, DH_E_TIMEOUT);
	expect("it took about 2 s", now_ms() - t >= 1900 && now_ms() - t < 6000, 1);
	expect("nothing was presented", r->present_count, n0);
	__atomic_store_n(&r->lock_p, DHW_LOCK_FREE, __ATOMIC_SEQ_CST);
	expect("the lock is free again: the next present works", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_OK);
	// a present that waits for the lock ends with DH_E_HANDLE when its window is destroyed, it does not hold the window for the 2 s
	uint32_t w2 = mkwin(W, H); dhw_region *r2 = regof(w2);
	dh_present(conn, w2, &p, a, sizeof a, NULL, 0); provider_took(r2);
	__atomic_store_n(&r2->lock_p, DHW_LOCK_PROVIDER, __ATOMIC_SEQ_CST);
	struct presone po = { w2, 0, 0 }; pthread_t th;
	pthread_create(&th, 0, present_once, &po); nap_ms(200);
	t = now_ms(); dh_window_destroy(conn, w2);
	while (!po.done && now_ms() - t < 1500) nap_ms(2);
	expect("a destroy ends a present that waits for the lock: DH_E_HANDLE", po.done ? po.r : 1, DH_E_HANDLE);
	expect("and at once, not after the 2 s", now_ms() - t < 1000, 1);
	pthread_join(th, 0);
	dh_disconnect(conn);
}

struct flood { uint32_t win; _Atomic int stop; };
// Fills the window's ring through the provider, which rings the client's bell after each event as a real provider does, with events that the client
// drops (a button above 31): the reader never waits long, and only the count of drops can end its call.
static void *flooder(void *x)
{
	struct flood *f = x;
	while (!f->stop) { dh_event e = { .type = DH_EV_MOUSE_DOWN, .code = 40 }; dh_inject_event(conn, f->win, &e); }
	return x;
}
static void overflow_cases(void)
{
	uint32_t win = mkwin(64, 48), idle = mkwin(64, 48); int32_t r = 0; int n = 0;
	struct wait1 w = { idle, 0, 0 }; pthread_t th;
	pthread_create(&th, 0, waiter, &w); // a wait for ever on another window of the same connection
	for (; n < 6000 && !(r = dh_inject_event(conn, win, &(dh_event){ .type = DH_EV_KEY_DOWN, .code = (uint32_t)n })); n++) {}
	expect("a guest that never reads: the provider ends the connection, its injects end with DH_E_DISCONNECTED", r, DH_E_DISCONNECTED);
	expect("it was allowed the 256 of the ring and 4096 waiting events", n >= 4096, 1);
	for (long end = now_ms() + 3000; !w.done && now_ms() < end; ) nap_ms(5);
	expect("the wait for ever on the other window ends with DH_E_DISCONNECTED", w.done ? w.r : 1, DH_E_DISCONNECTED);
	pthread_join(th, 0);
	dh_event e;
	expect("once the ring is read empty: DH_E_DISCONNECTED", ({ int32_t k = 0; for (int i = 0; i < 300 && (k = dh_next_event(conn, win, &e, 0)) == DH_OK; i++) {} k; }), DH_E_DISCONNECTED);
	static uint32_t px0[64 * 48]; dh_present_desc p0 = pd(64, 48, 64, 0);
	expect("a present says so too", dh_present(conn, win, &p0, px0, sizeof px0, NULL, 0), DH_E_DISCONNECTED);
	expect("disconnect", dh_disconnect(conn), DH_E_DISCONNECTED);
}
// A window whose ring never ends in events that are dropped: dh_next_event must stop, with DH_E_PROVIDER (separate connection: the one above is gone)
static void flood_cases(void)
{
	uint32_t v, md; dh_event e;
	expect("connect", dh_connect(DH_API_VERSION, 0, &conn, &v, &md), DH_OK);
	uint32_t win = mkwin(64, 48); struct flood f = { win, 0 }; pthread_t th, wd;
	// The call ends when 1025 dropped events have come in one call: that is 1025 injected events, each one call to the provider (about 1 ms unloaded, so about
	// 1 s; the reader is the faster side and waits for the bell in between). A machine at a load of 100 is 10 to 20 times slower, so the call timeout of 25 s
	// and the watchdog of 30 s are far above the need. DH_E_TIMEOUT here therefore means that the injecting thread was starved (the harness), never that the
	// client counts wrongly: the client can only end in DH_E_PROVIDER, DH_E_TIMEOUT or a call that does not come back (the watchdog).
	wd_iters = 3000;
	pthread_create(&th, 0, flooder, &f);
	pthread_create(&wd, 0, watchdog, (void *)"a flood of dropped events: the call ends with DH_E_PROVIDER");
	int32_t r = dh_next_event(conn, win, &e, 25000000); wd_off = 1; pthread_join(wd, 0); 
	if (r == DH_E_TIMEOUT) printf("# HARNESS: the injecting thread was starved for 25 s, a load problem and not a fault of the client\n");
	expect("a flood of dropped events: the call ends with DH_E_PROVIDER", r, DH_E_PROVIDER);
	f.stop = 1; pthread_join(th, 0);
	dh_disconnect(conn);
}

static void kill_cases(void)
{
	dh_event e = key(1); dh_screen_info_t si; uint32_t win = mkwin(64, 48), w2 = 0; dh_window_desc d = desc(64, 48); static uint32_t a[64 * 48];
	dh_present_desc p = pd(64, 48, 64, 0);
	expect("the queue is open", dh_screen_info(conn, 0, &si), DH_OK);
	uint32_t bw = mkwin(64, 48); dhw_region *br = regof(bw);
	__atomic_store_n(&br->head, 5000u, __ATOMIC_RELEASE); // a broken ring
	expect("a broken ring: DH_E_PROVIDER while the provider lives", dh_next_event(conn, bw, &e, 0), DH_E_PROVIDER);
	kill_provider();
	expect("a broken ring and a dead provider: DH_E_PROVIDER_GONE", dh_next_event(conn, bw, &e, 0), DH_E_PROVIDER_GONE);
	expect("create after the provider died", dh_window_create(conn, &d, &w2), DH_E_PROVIDER_GONE);
	expect("set after the provider died", dh_window_set(conn, win, DH_WSET_SHOW, NULL, NULL, 0), DH_E_PROVIDER_GONE);
	expect("screen_info after the provider died", dh_screen_info(conn, 0, &si), DH_E_PROVIDER_GONE);
	expect("inject after the provider died", dh_inject_event(conn, win, &e), DH_E_PROVIDER_GONE);
	expect("present after the provider died", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_E_PROVIDER_GONE);
	expect("next_event with a timeout of 0 after the provider died", dh_next_event(conn, win, &e, 0), DH_E_PROVIDER_GONE);
	expect("next_event with a wait for ever after the provider died", dh_next_event(conn, win, &e, DH_WAIT_FOREVER), DH_E_PROVIDER_GONE);
	expect("the queue's next_event after the provider died", dh_next_event(conn, 0, &e, 100000), DH_E_PROVIDER_GONE);
	expect("destroy after the provider died", dh_window_destroy(conn, win), DH_E_PROVIDER_GONE);
	expect("disconnect", dh_disconnect(conn), DH_E_PROVIDER_GONE);
}
static void killwait_cases(void)
{
	uint32_t win = mkwin(64, 48); struct wait1 w = { win, 0, 0 }; pthread_t th; long t;
	pthread_create(&th, 0, waiter, &w); nap_ms(200);
	t = now_ms(); kill_provider();
	while (!w.done && now_ms() - t < 5000) nap_ms(5);
	expect("a wait for ever when the provider is killed: DH_E_PROVIDER_GONE", w.done ? w.r : 1, DH_E_PROVIDER_GONE);
	expect("within 1 s of the kill", now_ms() - t < 1000, 1);
	pthread_join(th, 0);
}
static void *killer(void *x) { (void)x; nap_ms(500); kill_provider(); return x; }
static void killlock_cases(void)
{
	static uint32_t a[64 * 48];
	uint32_t win = mkwin(64, 48); dhw_region *r = regof(win); dh_present_desc p = pd(64, 48, 64, 0); pthread_t th;
	dh_present(conn, win, &p, a, sizeof a, NULL, 0);
	expect("the provider took the first frame", provider_took(r), 1); // only then is the provider's word held for ever
	__atomic_store_n(&r->lock_p, DHW_LOCK_PROVIDER, __ATOMIC_SEQ_CST);
	pthread_create(&th, 0, killer, 0); long t = now_ms();
	expect("a present waiting for the lock when the provider is killed: DH_E_PROVIDER_GONE", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_E_PROVIDER_GONE);
	expect("it did not wait the 2 s out", now_ms() - t < 1800, 1);
	pthread_join(th, 0);
}

struct two { uint32_t c, win; _Atomic int32_t r; _Atomic int done; };
static void *reader2(void *x) { struct two *t = x; dh_event e; t->r = dh_next_event(t->c, t->win, &e, DH_WAIT_FOREVER); t->done = 1; return x; }
static void multi_cases(void)
{
	dh_event e; uint32_t a = mkwin(64, 48), b = mkwin(64, 48); dh_event k1 = key(11);
	dh_inject_event(conn, a, &k1);
	expect("two windows: an event of A is not seen by B", dh_next_event(conn, b, &e, 0), DH_E_TIMEOUT);
	expect("two windows: A gets it", dh_next_event(conn, a, &e, 2000000) + (e.code != 11), DH_OK);
	static uint32_t px[64 * 48]; dh_present_desc pa = pd(64, 48, 64, 0); px[0] = 0xff00ff00u;
	expect("two windows: present to A", dh_present(conn, a, &pa, px, sizeof px, NULL, 0), DH_OK);
	expect("two windows: B's pixels are untouched", ((uint32_t *)((char *)regof(b) + DHW_OFF_PIXELS))[0] != 0xff00ff00u, 1);
	expect("two windows: destroy A", dh_window_destroy(conn, a), DH_OK);
	expect("two windows: B still works", dh_inject_event(conn, b, &k1) + dh_next_event(conn, b, &e, 2000000), DH_OK); // inject does not promise that the event is in the ring when it returns
	expect("two windows: A is gone", dh_next_event(conn, a, &e, 0), DH_E_HANDLE);
	uint32_t c2, v, md; dh_window_desc d = desc(64, 48); uint32_t w2 = 0;
	expect("two connections: connect", dh_connect(DH_API_VERSION, 0, &c2, &v, &md), DH_OK);
	expect("two connections: create on the second", dh_window_create(c2, &d, &w2), DH_OK);
	expect("two connections: the first one's window on the second is DH_E_HANDLE", dh_next_event(c2, b, &e, 0) == DH_E_HANDLE || b == w2, 1);
	dh_inject_event(c2, w2, &k1);
	expect("two connections: the first sees nothing of it", dh_next_event(conn, b, &e, 0), DH_E_TIMEOUT);
	expect("two connections: disconnect the second", dh_disconnect(c2), DH_OK);
	expect("two connections: the first still works", dh_inject_event(conn, b, &k1) + dh_next_event(conn, b, &e, 2000000), DH_OK);
	// a second reader on one window is against the contract: it must be memory-safe and must not hold up destroy or disconnect
	uint32_t w = mkwin(64, 48); struct two r1 = { conn, w, 0, 0 }, r2 = { conn, w, 0, 0 }; pthread_t t1, t2; long t = now_ms();
	pthread_create(&t1, 0, reader2, &r1); pthread_create(&t2, 0, reader2, &r2); nap_ms(100);
	for (int i = 0; i < 20; i++) { dh_event q = key(100 + i); dh_inject_event(conn, w, &q); }
	nap_ms(50);
	dh_window_destroy(conn, w);
	while ((!r1.done || !r2.done) && now_ms() - t < 3000) nap_ms(5);
	expect("a second reader: destroy ends both waits", r1.done && r2.done, 1);
	if (r1.done && r2.done) { pthread_join(t1, 0); pthread_join(t2, 0); }
	expect("two readers: disconnect returns", dh_disconnect(conn), DH_OK);
}

// Against a provider that lies in its reply to CREATE (client.sh builds it from a patched copy of dh_window.c; the variant is argv[4]): a window
// is never made, nothing is left behind and the connection still works.
static void fake_cases(const char *v)
{
	char n[96]; dh_window_desc d = desc(64, 48); dh_screen_info_t si; uint32_t w = 0x5a5a; int bad = 0;
	if (!strcmp(v, "screen")) { // the provider answers SCREEN with a visible area that does not fit in the screen
		memset(&si, 0x5a, sizeof si);
		expect("fake screen: a visible area outside the screen is DH_E_PROVIDER", dh_screen_info(conn, 0, &si), DH_E_PROVIDER);
		expect("fake screen: the caller's struct is not written", si.w == 0x5a5a5a5au, 1);
		expect("fake screen: the connection still works", dh_window_create(conn, &d, &w), DH_OK);
		expect("fake screen: disconnect", dh_disconnect(conn), DH_OK);
		return;
	}
	expect("the queue is open", dh_screen_info(conn, 0, &si), DH_OK);
	nap_ms(300);
	int e0 = entries(), r0 = refs();
	for (int i = 0; i < 40; i++) bad += dh_window_create(conn, &d, &w) != DH_E_PROVIDER; // more than the 32 channels of a connection: a window that is not destroyed shows as DH_E_LIMIT
	snprintf(n, sizeof n, "fake %s: create fails with DH_E_PROVIDER, 40 times", v); expect(n, bad, 0);
	snprintf(n, sizeof n, "fake %s: the window handle is not written", v); expect(n, w, 0x5a5a);
	nap_ms(300);
	snprintf(n, sizeof n, "fake %s: no references left", v); expect(n, refs() - r0 > SLACK, 0);
	snprintf(n, sizeof n, "fake %s: no memory entry left", v); expect(n, entries() - e0 > SLACK, 0);
	snprintf(n, sizeof n, "fake %s: the connection still works", v); expect(n, dh_screen_info(conn, 0, &si), DH_OK);
	snprintf(n, sizeof n, "fake %s: disconnect", v); expect(n, dh_disconnect(conn), DH_OK);
}

// For client.sh's reap section: a child that ignores everything but KILL stands in for a process that does not notice the end of its test, then this process waits to be killed.
static void reap_cases(void)
{
	pid_t k = fork();
	if (!k) { signal(SIGHUP, SIG_IGN); signal(SIGTERM, SIG_IGN); signal(SIGINT, SIG_IGN); for (;;) sleep(1000); }
	printf("PIDS %d %d %d\n", (int)getpid(), (int)prov, (int)k); fflush(stdout); // the harness ends exactly these, and only while they are still ours
	for (;;) pause();
}

// M1 (red until the common client files tag a channel with its kind): a window call on the channel of another kind is DH_E_HANDLE and touches nothing.
// A record of a foreign kind is registered by hand: its state is a block of bytes that no window call may read or write.
struct foreign { uint64_t words[64]; };
static void foreign_cases(void)
{
	enum { CH = 0x7700 };
	struct foreign *f = calloc(1, sizeof *f), snap; dh_event e = key(1); static uint32_t a[64 * 48]; dh_present_desc p = pd(64, 48, 64, 0);
	for (int i = 0; i < 64; i++) f->words[i] = 0x1111111111111111ull * (uint64_t)(i % 15 + 1);
	snap = *f;
	expect("a record of another kind is registered", dh_cchan_add(conn, CH, DH_CK_AUDIO, NULL, 0, NULL, NULL, f, free), DH_OK);
	expect("foreign: dh_window_set is DH_E_HANDLE", dh_window_set(conn, CH, DH_WSET_SHOW, NULL, NULL, 0), DH_E_HANDLE);
	expect("foreign: dh_inject_event is DH_E_HANDLE", dh_inject_event(conn, CH, &e), DH_E_HANDLE);
	expect("foreign: dh_present is DH_E_HANDLE", dh_present(conn, CH, &p, a, sizeof a, NULL, 0), DH_E_HANDLE);
	expect("foreign: dh_next_event is DH_E_HANDLE", dh_next_event(conn, CH, &e, 0), DH_E_HANDLE);
	expect("foreign: its state is unchanged", !memcmp(f, &snap, sizeof snap), 1);
	expect("foreign: dh_window_destroy is DH_E_HANDLE", dh_window_destroy(conn, CH), DH_E_HANDLE);
	dh_cchan *c = dh_cchan_enter(conn, CH, DH_CK_AUDIO);
	expect("foreign: the record is still registered after all of it", c != NULL, 1);
	if (c) dh_cchan_leave(c);
	dh_disconnect(conn);
}

// M2 (red until the channel table has an owner pid): a forked child that uses the parent's window gets DH_E_HANDLE, also when it exits normally or with
// _exit, and the parent goes on with the same window; a child may connect anew and open its own.
static int child_calls(uint32_t win)
{
	dh_event e; static uint32_t a[64 * 48]; dh_present_desc p = pd(64, 48, 64, 0); int bad = 0;
	bad += dh_present(conn, win, &p, a, sizeof a, NULL, 0) != DH_E_HANDLE;
	bad += dh_next_event(conn, win, &e, 0) != DH_E_HANDLE;
	bad += dh_window_destroy(conn, win) != DH_E_HANDLE;
	return bad;
}
static int run_child(uint32_t win, int how)
{
	pid_t k = fork(); int st = 0;
	if (k == 0) { int bad = child_calls(win); if (how == 0) exit(bad); if (how == 1) _exit(bad); _exit(0); }
	if (k < 0 || waitpid(k, &st, 0) != k) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 100 + WTERMSIG(st);
}
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
static char fk_name[96];
// A fork does not pass on S.service (a port of the parent): the parent registers it under a name with its pid, and serves it meanwhile (pump); the child looks it up.
static int child_resolve(void)
{
	mach_port_t real = MACH_PORT_NULL, sp = MACH_PORT_NULL;
	if (task_get_special_port(T, TASK_BOOTSTRAP_PORT, &real) || bootstrap_look_up(real, fk_name, &sp)) return -1;
	bootstrap_port = sp;
	return dh_host_resolve();
}
static pthread_t fk_pump;
static void fk_serve(int on) { if (on) { atomic_store(&pstop, 0); pthread_create(&fk_pump, 0, pump, 0); } else { atomic_store(&pstop, 1); pthread_join(fk_pump, 0); } }
void dh_test_qlock(int hold); // in the test build of dh_client_window.c
static _Atomic int qh_state; // 0 start, 1 the stripe locks are held, 2 let go
static void *qholder(void *x) { dh_test_qlock(1); qh_state = 1; while (qh_state != 2) nap_ms(1); dh_test_qlock(0); return x; }
static void fork_cases(void)
{
	static uint32_t a[64 * 48]; dh_present_desc p = pd(64, 48, 64, 0); dh_event e, k = key(9);
	uint32_t win = mkwin(64, 48); a[0] = 0xff123456u;
	expect("a window to present to", win != 0 && dh_present(conn, win, &p, a, sizeof a, NULL, 0) == DH_OK, 1);
	expect("fork: the child's present, next_event and destroy on the parent's window are DH_E_HANDLE, exit()", run_child(win, 0), 0);
	expect("fork: the same with _exit()", run_child(win, 1), 0);
	expect("fork: the parent still presents on the same window", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_OK);
	expect("fork: the parent still gets its events on the same window", dh_inject_event(conn, win, &k) + dh_next_event(conn, win, &e, 2000000) + (e.code != 9), DH_OK);
	{ mach_port_t real = MACH_PORT_NULL; snprintf(fk_name, sizeof fk_name, "org.darlinghq.host.test.wfork.%d", (int)getpid());
	  expect("fork: the test's machsrv is registered for the child", task_get_special_port(T, TASK_BOOTSTRAP_PORT, &real) | bootstrap_register(real, fk_name, S.service), KERN_SUCCESS); }
	fk_serve(1);
	pid_t c = fork(); int st = 0;
	if (c == 0) { // the child connects anew and opens its own window
		uint32_t cc, v, md, w2 = 0; dh_window_desc d = desc(64, 48); int bad = 0;
		int32_t r1 = child_resolve(), r2 = dh_connect(DH_API_VERSION, 0, &cc, &v, &md); bad += r1 != DH_OK; bad += r2 != DH_OK;
		printf("# child: resolve %d connect %d\n", r1, r2); fflush(stdout);
		bad += dh_window_create(cc, &d, &w2) != DH_OK; bad += dh_present(cc, w2, &p, a, sizeof a, NULL, 0) != DH_OK; bad += dh_disconnect(cc) != DH_OK;
		_exit(bad);
	}
	expect("fork: a child connects anew, opens its own window and presents", c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st) ? WEXITSTATUS(st) : 99, 0);
	fk_serve(0);
	expect("fork: the parent's window still works after the children", dh_present(conn, win, &p, a, sizeof a, NULL, 0), DH_OK);
	// another thread of the parent holds the locks of the queue's open while it forks: the child must not inherit them locked
	dh_screen_info_t si; expect("fork: the queue is open in the parent", dh_screen_info(conn, 0, &si), DH_OK);
	pthread_t th; qh_state = 0; pthread_create(&th, 0, qholder, 0); while (qh_state != 1) nap_ms(1);
	fk_serve(1);
	c = fork(); st = 0;
	if (c == 0) {
		uint32_t cc, v, md; int bad = 0; alarm(20); // a hang ends the child, and the case is red
		bad += child_resolve() != DH_OK; bad += dh_connect(DH_API_VERSION, 0, &cc, &v, &md) != DH_OK;
		bad += dh_screen_info(cc, 0, &si) != DH_OK; bad += dh_disconnect(cc) != DH_OK;
		_exit(bad);
	}
	int cr = c > 0 && waitpid(c, &st, 0) == c && WIFEXITED(st) ? WEXITSTATUS(st) : 99;
	fk_serve(0); qh_state = 2; pthread_join(th, 0);
	expect("fork: a child opens its queue although another thread held a stripe lock at the fork", cr, 0);
	dh_disconnect(conn);
}

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc < 4 || start_provider(argv[2], argv[3])) { printf("FAIL the provider did not start\nCASES 1\n"); return 1; }
	if (!strcmp(m, "api")) api_cases();
	else if (!strcmp(m, "present")) present_cases();
	else if (!strcmp(m, "events")) events_cases();
	else if (!strcmp(m, "thread")) thread_cases();
	else if (!strcmp(m, "lock")) lock_cases();
	else if (!strcmp(m, "two")) two_cases();
	else if (!strcmp(m, "overflow")) { overflow_cases(); flood_cases(); }
	else if (!strcmp(m, "kill")) kill_cases();
	else if (!strcmp(m, "killwait")) killwait_cases();
	else if (!strcmp(m, "killlock")) killlock_cases();
	else if (!strcmp(m, "multi")) multi_cases();
	else if (!strcmp(m, "reap")) reap_cases();
	else if (!strcmp(m, "foreign")) foreign_cases();
	else if (!strcmp(m, "fork")) fork_cases();
	else if (!strcmp(m, "fake")) fake_cases(argc > 4 ? argv[4] : "?");
	else { fprintf(stderr, "usage: win_client MODE PROVIDER LOG\n"); kill(prov, SIGKILL); return 2; }
	if (prov > 0) kill_provider();
	printf("CASES %d\n", ncases);
	return fails != 0;
}
