// SPDX-License-Identifier: GPL-3.0-only
// h0_host_client: hosts machsrv and a dh-provider itself (dh-run kills its guest the moment the provider dies, which these cases
// need to survive), then runs one case as a host-side client (the DH_HOST_SIDE build of libdarlinghost) or spawns a native guest.
// Usage: h0_host_client PROVIDER CASE [GUEST_ARGV...]
//   CASE: resolve, resolve-nopv, resolve-big, resolve-x, resolve-noname, died, rights, mode (--test provider), stall (10-20 s),
//         guest (guest runs under the provider, which it may kill: DH_TEST_PROVIDER_PID), guest-noprov (no provider at all)
#include "darlinghost.h"
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include "machsrv.h"
#include "dh_test_spawn.h"
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
extern uint32_t dh_test_lookups; extern mach_port_t bootstrap_port;
static struct machsrv S; static volatile int stop, fails; static pid_t prov;
static void reap_provider(void) { if (prov > 0) { kill(prov, SIGKILL); waitpid(prov, NULL, 0); prov = 0; } } // else it holds the caller's pipe open
static pid_t guest;
// Whatever ends this program (bound's TERM, a crash, ^C), the provider (SIGKILL ends a stopped one too) and the guest go with it.
static void die(int sig) { if (prov > 0) kill(prov, SIGKILL); if (guest > 0) kill(guest, SIGKILL); _exit(128 + sig); }
static void check(const char *name, long got, long want) { printf(got == want ? "ok   %s\n" : "FAIL %s: got %ld, want %ld\n", name, got, want); fails += got != want; }
static void *pump(void *a) { while (!stop) machsrv_step(&S, 20); return a; }
static int names(int what) { // of this task: 0 port names, 1 dead names, 2 user references over all rights, dead names included
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nn, nt; int k = 0; mach_port_urefs_t u;
	mach_port_names(mach_task_self(), &n, &nn, &t, &nt);
	for (unsigned i = 0; i < nn; i++) {
		if (what < 2) k += !what || (t[i] & MACH_PORT_TYPE_DEAD_NAME);
		else for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= MACH_PORT_RIGHT_DEAD_NAME; r++) k += !mach_port_get_refs(mach_task_self(), n[i], r, &u) ? (int)u : 0;
	}
	vm_deallocate(mach_task_self(), (vm_address_t)n, nn * sizeof *n); vm_deallocate(mach_task_self(), (vm_address_t)t, nt * sizeof *t); return k;
}
static int logged(const char *s) { // the provider's stderr is our stderr, a file named by H0_LOG
	static char b[1 << 20]; const char *p = getenv("H0_LOG"); FILE *f = fopen(p ? p : "/dev/null", "r"); size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0;
	if (f) fclose(f);
	b[n] = 0; return strstr(b, s) != NULL;
}
static long drift(int before, int after) { return after - before; } // exact: a case that fails on Rosetta reports its numbers
static long now_ms(void) { struct timeval tv; gettimeofday(&tv, 0); return tv.tv_sec * 1000L + tv.tv_usec / 1000; }

// The provider's pidversion from the audit trailer of its PING reply, as dh-run takes it.
static int pidversion(const char *name, uint32_t *pv) {
	mach_port_t svc, rp; union { mach_msg_header_t h; char b[sizeof(dh_msg_ping_reply) + 128]; } r; dh_msg_ping q = { 0 };
	if (dh_bs_look_up(S.service, name, &svc) || mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp)) return -1;
	q.h = (mach_msg_header_t){ MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE), sizeof q, svc, rp, 0, DH_MSG_PING };
	kern_return_t kr = mach_msg(&q.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof q, 0, 0, 3000, 0);
	if (!kr) kr = mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof r, rp, 3000, 0);
	if (!kr) *pv = ((const mach_msg_audit_trailer_t *)(r.b + r.h.msgh_size))->msgh_audit.val[7];
	return kr;
}
// Declares the service, starts the provider (NULL: none), and points this process's bootstrap port at machsrv, with the provider's
// pidversion and pid in the environment. 0 on success.
static int start(const char *p, int test) {
	const char *svc = test ? "org.darlinghq.host.test" : "org.darlinghq.host";
	char *argv[] = { (char *)p, test ? "--test" : NULL, NULL }, e[16]; uint32_t pv = 1; pthread_t th;
	if (machsrv_init(&S) || (p && machsrv_declare(&S, svc) == MACH_PORT_NULL)) return -1; // no declared name when there is no provider
	bootstrap_port = S.service; // the host libSystem's global, which the client library's raw lookup uses
	pthread_create(&th, 0, pump, 0);
	if (test) { setenv("DH_PROVIDER_SERVICE", svc, 1); setenv("DH_PROVIDER_MODE", "test", 1); }
	if (p) {
		if (dh_test_spawn_provider(&S, argv, &prov)) return -1; // the provider checks in on the registered port (dh_regport.h)
		for (int i = 0; i < 200 && *(volatile enum machsrv_kind *)&S.table[0].kind != MS_CHECKED_IN; i++) usleep(50000);
		if (pidversion(svc, &pv)) return -1;
		snprintf(e, sizeof e, "%d", prov); setenv("DH_TEST_PROVIDER_PID", e, 1);
	}
	snprintf(e, sizeof e, "%u", pv); return setenv("DH_PROVIDER_PIDVERSION", e, 1);
}
static void *thr(void *a) { uint32_t c, v, m, w; long *r = a; r[0] = dh_connect(DH_API_VERSION, 0, &c, &v, &m); r[1] = dh_window_create(c, 0, &w); r[2] = dh_disconnect(c); return a; }
static volatile int go, done, release; // the stall threads stay alive through the measurement: Rosetta frees thread ports at unpredictable times
static void *stalled(void *a) { uint32_t c, v, m; while (!go) usleep(1000); *(long *)a = dh_connect(DH_API_VERSION, 0, &c, &v, &m); __sync_add_and_fetch(&done, 1); while (!release) usleep(1000); return a; }
static void run_threads(void *(*f)(void *), long *res, int n) { pthread_t t[12]; for (int i = 0; i < n; i++) pthread_create(&t[i], 0, f, res + i); for (int i = 0; i < n; i++) pthread_join(t[i], 0); }

int main(int argc, char **argv) {
	if (argc < 3) return 2;
	const char *cs = argv[2]; uint32_t c = 0, v = 0, m = 0, w = 0; long r[12] = { 0 };
	setvbuf(stdout, 0, _IONBF, 0); for (int sg = 1; sg < 32; sg++) if (sg == SIGALRM || sg == SIGTERM || sg == SIGINT || sg == SIGHUP || sg == SIGABRT || sg == SIGPIPE) signal(sg, die); // SEGV and BUS stay with ASan; bound then kills the group
	if (start(!strcmp(cs, "guest-noprov") ? NULL : argv[1], !strcmp(cs, "mode"))) { printf("FAIL setup: the provider did not start\n"); return 1; }
	if (!strncmp(cs, "guest", 5)) { // the guest's own output is the result; its exit status is ours
		int st = 3 << 8; if (!machsrv_spawn(&S, argv + 3, &guest)) waitpid(guest, &st, 0);
		guest = 0; reap_provider(); return WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
	}
	if (!strncmp(cs, "resolve-", 8)) { // each variant breaks one thing a resolve depends on
		if (!strcmp(cs, "resolve-nopv")) unsetenv("DH_PROVIDER_PIDVERSION");
		char *pv = getenv("DH_PROVIDER_PIDVERSION"), e[40]; // the real pidversion, made unparsable in the two ways a lax parser would accept
		if (!strcmp(cs, "resolve-big") && pv) { snprintf(e, sizeof e, "%llu", strtoull(pv, 0, 10) + (1ull << 32)); setenv("DH_PROVIDER_PIDVERSION", e, 1); }
		if (!strcmp(cs, "resolve-x") && pv) { snprintf(e, sizeof e, "%sx", pv); setenv("DH_PROVIDER_PIDVERSION", e, 1); }
		if (!strcmp(cs, "resolve-noname")) { setenv("DH_PROVIDER_SERVICE", "org.darlinghq.nosuch", 1); setenv("DH_PROVIDER_MODE", "test", 1); }
		check(cs, dh_host_resolve(), DH_E_PROVIDER);
	} else if (!strcmp(cs, "resolve")) {
		check("connect before a resolve", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_E_PROVIDER); check("no lookup yet", dh_test_lookups, 0);
		check("resolve", dh_host_resolve(), DH_OK); check("one lookup", dh_test_lookups, 1);
		run_threads(thr, r, 1); // a second thread connects with the cached right
		check("thread: connect", r[0], DH_OK); check("thread: channel call", r[1], DH_E_UNSUPPORTED); check("thread: disconnect", r[2], DH_OK);
		check("main thread: connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK); check("provider_version", v, DH_API_VERSION);
		check("main thread: disconnect", dh_disconnect(c), DH_OK); check("second resolve", dh_host_resolve(), DH_E_INVAL);
		check("still one lookup after the connects", dh_test_lookups, 1);
	} else if (!strcmp(cs, "died")) {
		check("resolve", dh_host_resolve(), DH_OK); check("connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK); reap_provider();
		check("channel call after the provider died", dh_window_create(c, 0, &w), DH_E_PROVIDER_GONE); check("disconnect", dh_disconnect(c), DH_E_PROVIDER_GONE);
		check("connect after the provider died", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_E_PROVIDER_GONE);
	} else if (!strcmp(cs, "rights")) { // 300 rounds through every refusal path: version, DH_TEST, a wrong pidversion
		char *good = strdup(getenv("DH_PROVIDER_PIDVERSION")), bad[16]; int wrong = 0; snprintf(bad, sizeof bad, "%lu", strtoul(good, 0, 10) + 1);
		check("resolve", dh_host_resolve(), DH_OK); if (!dh_connect(DH_API_VERSION, 0, &c, &v, &m)) dh_disconnect(c); int before = names(0), refs0 = names(2); // the warm-up connect above settles lazy state
		for (int i = 0; i < 300; i++) {
			wrong += dh_connect(DH_API_VERSION, 0, &c, &v, &m) || dh_disconnect(c);
			wrong += dh_connect(5u << 16, 0, &c, &v, &m) != DH_E_VERSION;
			wrong += dh_connect(DH_API_VERSION, DH_TEST, &c, &v, &m) != DH_E_INVAL;
			setenv("DH_PROVIDER_PIDVERSION", bad, 1); wrong += dh_connect(DH_API_VERSION, 0, &c, &v, &m) != DH_E_PROVIDER; setenv("DH_PROVIDER_PIDVERSION", good, 1);
		}
		check("300 rounds: every result as expected (misses)", wrong, 0);
		check("300 rounds: port names (drift)", drift(before, names(0)), 0); check("300 rounds: references (drift)", drift(refs0, names(2)), 0);
	} else if (!strcmp(cs, "pingfull")) { // CONN_PING into a full queue must not leak a reference (the dead-name teardown ends the connection anyway: only the reference count shows the leak)
		check("resolve", dh_host_resolve(), DH_OK); check("connect", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_OK);
		kill(prov, SIGSTOP); int before = names(2);
		for (int i = 0; i < 120; i++) dh_doorbell_port(c, 0, &w); // the queue holds 5, the rest time out
		check("references after 120 pings to a stopped provider (drift)", drift(before, names(2)), 0);
		check("disconnect with the queue full", dh_disconnect(c), DH_OK); kill(prov, SIGCONT);
		for (int i = 0; i < 100 && !logged("teardown conn=1 "); i++) usleep(50000);
		check("the provider tore the connection down", logged("teardown conn=1 "), 1);
	} else if (!strcmp(cs, "mode")) { // a client that did not ask for test mode must not attach to a test provider
		check("resolve", dh_host_resolve(), DH_OK); unsetenv("DH_PROVIDER_MODE");
		check("flags 0 refused", dh_connect(DH_API_VERSION, 0, &c, &v, &m), DH_E_PROVIDER); check("DH_OFFSCREEN refused", dh_connect(DH_API_VERSION, DH_OFFSCREEN, &c, &v, &m), DH_E_PROVIDER);
	} else if (!strcmp(cs, "stall")) { // connects to a stopped provider time out and leave no dead names
		check("resolve", dh_host_resolve(), DH_OK);
		int timeouts = 0; pthread_t th[12]; for (int i = 0; i < 12; i++) pthread_create(&th[i], 0, stalled, r + i);
		sleep(1); int d0 = names(1); kill(prov, SIGSTOP); long t0 = now_ms(); go = 1;
		while (done < 12 && now_ms() - t0 < 60000) usleep(10000);
		for (int i = 0; i < 12; i++) timeouts += r[i] == DH_E_TIMEOUT;
		check("12 connects to a stopped provider all time out", timeouts, 12); check("they returned within 30 s", now_ms() - t0 < 30000, 1);
		sleep(1); check("dead names left (drift)", drift(d0, names(1)), 0); release = 1; for (int i = 0; i < 12; i++) pthread_join(th[i], 0);
	}
	reap_provider();
	return fails != 0;
}
