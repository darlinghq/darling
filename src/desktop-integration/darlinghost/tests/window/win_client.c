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
	int fd = open(log, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644); char e[16]; pthread_t th; uint32_t v, md, pv;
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
	dh_cchan *c = dh_cchan_enter(conn, win); uint64_t a = 0;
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
	dh_cchan *qc = dh_cchan_enter(conn, 0);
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

int main(int argc, char **argv)
{
	const char *m = argc > 1 ? argv[1] : "";
	setvbuf(stdout, 0, _IOLBF, 0);
	if (argc < 4 || start_provider(argv[2], argv[3])) { printf("FAIL the provider did not start\nCASES 1\n"); return 1; }
	if (!strcmp(m, "api")) api_cases();
	else { fprintf(stderr, "usage: win_client MODE PROVIDER LOG\n"); kill(prov, SIGKILL); return 2; }
	if (prov > 0) kill_provider();
	printf("CASES %d\n", ncases);
	return fails != 0;
}
