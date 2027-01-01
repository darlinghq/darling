// SPDX-License-Identifier: GPL-3.0-only
// h0_provider_test: hosts the machsrv library, spawns dh-provider and acts as a raw client of it, so every wire-level rule of the
// provider is checked without libdarlinghost in the way.
// Usage: h0_provider_test PROVIDER LOG MODE [BATCH]   MODE: main (production provider), test (--test with both caps), test2 (--test),
//                                                      v2 (a provider built with API major 2). BATCH: cycles per stress batch.
//        h0_provider_test --client LOG SERVICE FLAGS NCONN TDPID   (internal: another process that connects, reports, waits to be killed)
// One line per case: "ok NAME" or "FAIL NAME: got G, want W". The provider's stderr is LOG; teardown lines and SIGUSR1 stats in it
// are how teardowns and port counts are observed.
#include "dh_bootstrap_raw.h"
#include "dh_proto.h"
#include "dh_hostile.h"
#include "machsrv.h"
#include "dh_test_spawn.h"
#include <errno.h>
#include <fcntl.h>
#include <mach/notify.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;

#ifdef __x86_64__
#define WOBBLE 3 // Rosetta moves the provider's port count by 1-3 with no trend (known-issues.md)
#else
#define WOBBLE 0
#endif
typedef union { mach_msg_header_t h; char b[9000]; } buf_t;
typedef struct { int32_t st; uint32_t pver, mode; mach_port_t conn; } rep_t;

static struct machsrv s;
static const char *logpath;
static pid_t prov, kids[80]; static int nkids;
static int ncases, fails, conns, ports, base_ports;
static buf_t B;
// The provider has the Mac's own bootstrap port now: no reply may carry a right other than the one connection port of a connect reply (so never its
// bootstrap port, its task port or a right from a Mac service). Every reply received goes through here: aud_bad counts what breaks that rule.
static int aud_replies, aud_rights, aud_bad;
static void audit_reply(const mach_msg_header_t *h)
{
	if (h->msgh_id == MACH_NOTIFY_SEND_ONCE) return;
	aud_replies++;
	unsigned d = 0;
	if (h->msgh_bits & MACH_MSGH_BITS_COMPLEX) d = ((const mach_msg_body_t *)(h + 1))->msgh_descriptor_count;
	aud_rights += (int)d;
	if (h->msgh_remote_port != MACH_PORT_NULL) aud_bad++; // the sender's own port would arrive here
	if (h->msgh_id == DH_MSG_CONNECT_REPLY) { if (d > 1) aud_bad++; } else if (d || (h->msgh_bits & MACH_MSGH_BITS_COMPLEX)) aud_bad++;
	if (h->msgh_id != DH_MSG_CONNECT_REPLY && h->msgh_id != DH_MSG_PING_REPLY && h->msgh_id != DH_MSG_CONN_PING_REPLY) aud_bad++; // and no other reply id exists in H0
}
// Whatever ends this program (bound's TERM, a crash, ^C), the provider (SIGKILL ends a stopped one too) and the --client processes go with it.
static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); for (int i = 0; i < nkids; i++) if (kids[i] > 0) kill(kids[i], SIGKILL); _exit(128 + sig); }

static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name);
	else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
}

static char *slurp(void) { static char b[1 << 24]; FILE *f = fopen(logpath, "r"); size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0; if (f) fclose(f); b[n] = 0; return b; }
static int count(const char *needle) { int c = 0; for (char *p = slurp(); (p = strstr(p, needle)); p++) c++; return c; }
static int last_int(const char *prefix, const char *field) // field=N on the last line that contains prefix
{
	int v = -1;
	for (char *p = slurp(), *q; (q = strstr(p, prefix)); p = q + 1) { char *e = strchr(q, '\n'), *x = strstr(q, field); if (x && (!e || x < e)) v = atoi(x + strlen(field)); }
	return v;
}
static void pump(int ms) { for (int i = 0; i < ms / 10; i++) machsrv_step(&s, 10); }
static int wait_for(const char *needle, int n) { for (int i = 0; i < 300; i++) { if (count(needle) >= n) return 1; machsrv_step(&s, 10); } return 0; }
static int stats_ok = 1;
static int stats(void) // SIGUSR1: the provider prints its connection and port counts
{
	int before = count("stats conns="); kill(prov, SIGUSR1);
	if (!(stats_ok = wait_for("stats conns=", before + 1))) return 0;
	conns = last_int("stats conns=", "conns="); ports = last_int("stats conns=", "ports="); return 1;
}
// ports minus the baseline, 0 when within the host's allowed wobble
// Exact on arm64. On x86_64 only growth beyond the wobble counts: Rosetta frees ports late, so a count 4 below the baseline was seen, and a shrinking count is no leak.
static long drift(void) { int d = ports - base_ports; return (WOBBLE ? d <= WOBBLE : d == 0) ? 0 : d; }
static int nthreads(void) { char cmd[96]; snprintf(cmd, sizeof cmd, "ps -M %d | tail -n +2 | wc -l", prov); FILE *f = popen(cmd, "r"); int n = 0; if (f && fscanf(f, "%d", &n) != 1) n = 0; if (f) pclose(f); return n; }
// libdispatch worker threads own ports and come and go with load, so counts are only compared once the provider is back to its idle
// thread count (the floor, taken at start-up) for two samples in a row
static int floor_threads;
static void settle(void) { int i = 0, idle = 0; for (; i < 60 && idle < 2; i++) { pump(500); idle = nthreads() <= floor_threads ? idle + 1 : 0; } if (idle < 2) printf("  note: settle gave up, threads=%d floor=%d\n", nthreads(), floor_threads); }
// stats() until the port count has read the same twice in a row: Rosetta releases a few ports late, so one reading can be 5 off
static void stable_stats(void) { int same = 0, last = -1; for (int i = 0; i < 20 && same < 2; i++) { stats(); same = ports == last ? same + 1 : 0; last = ports; pump(300); } }
static void rebase(void) { settle(); stable_stats(); base_ports = ports; }
// connections other than want, plus port drift, counted as two anomalies at most; the detail line says which
static long quiet(int want)
{
	settle(); stable_stats(); long bad = (conns != want) + (drift() != 0) + !stats_ok; // a stats request that got no answer is an anomaly, not a reading
	if (bad) printf("  conns=%d (want %d) ports=%d baseline=%d threads=%d\n", conns, want, ports, base_ports, nthreads());
	return bad;
}

static mach_port_t newport(void) { mach_port_t p; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p); mach_port_insert_right(mach_task_self(), p, p, MACH_MSG_TYPE_MAKE_SEND); return p; }
static void freeport(mach_port_t p) { mach_port_mod_refs(mach_task_self(), p, MACH_PORT_RIGHT_RECEIVE, -1); mach_port_deallocate(mach_task_self(), p); }
static kern_return_t post(mach_port_t to, int32_t id, uint32_t size, uint32_t bits, mach_port_t rp) // B must be filled in by the caller
{
	B.h.msgh_bits = bits | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, rp ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	B.h.msgh_remote_port = to; B.h.msgh_local_port = rp; B.h.msgh_size = size; B.h.msgh_id = id;
	return mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 2000, 0);
}
static kern_return_t call(mach_port_t to, int32_t id, uint32_t size, uint32_t bits) // the reply replaces B
{
	mach_port_t rp; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
	kern_return_t kr = post(to, id, size, bits, rp);
	if (!kr) kr = mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 2000, 0);
	if (!kr) audit_reply(&B.h);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return kr;
}
// 0 when nothing but the kernel's send-once notice comes back
static int reply_seen(mach_port_t to, int32_t id, uint32_t size, uint32_t bits, int *sent)
{
	mach_port_t rp; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
	*sent = post(to, id, size, bits, rp);
	kern_return_t kr = mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 400, 0);
	int seen = kr == KERN_SUCCESS && B.h.msgh_id != MACH_NOTIFY_SEND_ONCE;
	if (kr == KERN_SUCCESS) audit_reply(&B.h);
	mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return seen;
}
static void fill_connect(mach_port_t cp, uint32_t ver, uint32_t flags, int disp)
{
	dh_msg_connect *q = (dh_msg_connect *)&B; memset(&B, 0, sizeof B); q->b.msgh_descriptor_count = 1;
	q->client = (mach_msg_port_descriptor_t){ .name = cp, .disposition = disp, .type = MACH_MSG_PORT_DESCRIPTOR };
	q->body = (dh_connect_body){ ver, flags };
}
static int connect_ex(mach_port_t svc, mach_port_t cp, uint32_t ver, uint32_t flags, rep_t *r)
{
	fill_connect(cp, ver, flags, MACH_MSG_TYPE_COPY_SEND);
	if (call(svc, DH_MSG_CONNECT, sizeof(dh_msg_connect), MACH_MSGH_BITS_COMPLEX)) return -1;
	dh_msg_connect_reply *p = (dh_msg_connect_reply *)&B;
	if (B.h.msgh_id != DH_MSG_CONNECT_REPLY || B.h.msgh_size != sizeof *p) return -2;
	*r = (rep_t){ p->body.status, p->body.provider_version, p->body.provider_mode, p->conn.name };
	return 0;
}
static int32_t connect_st(mach_port_t svc, uint32_t ver, uint32_t flags) { rep_t r; mach_port_t cp = newport(); return connect_ex(svc, cp, ver, flags, &r) ? 1000 : r.st; }
static void drop(mach_port_t conn) { memset(&B, 0, sizeof B); post(conn, DH_MSG_DISCONNECT, 24, 0, 0); mach_port_deallocate(mach_task_self(), conn); }
static void send_driver(mach_port_t svc, int32_t pid) { dh_msg_test_driver *t = (dh_msg_test_driver *)&B; memset(&B, 0, sizeof B); t->body.driver_pid = (uint32_t)pid; post(svc, DH_MSG_TEST_DRIVER, sizeof *t, 0, 0); }
static void gof(pid_t p, const char *tag) { char f[512]; snprintf(f, sizeof f, "%s.%s.%d", logpath, tag, p); close(open(f, O_CREAT | O_WRONLY, 0644)); }
#define go(p) gof(p, "go")
// the first n results a --client process wrote, or 0 on timeout
static int results_t(pid_t p, int n, int *v, const char *tag)
{
	char f[512]; snprintf(f, sizeof f, "%s.%s.%d", logpath, tag, p);
	for (int i = 0; i < 1000; i++) { machsrv_step(&s, 10); FILE *fp = fopen(f, "r"); int k = 0; if (fp) { while (k < n && fscanf(fp, "%d", &v[k]) == 1) k++; fclose(fp); } if (k == n) return 1; }
	return 0;
}
#define results(p, n, v) results_t(p, n, v, "res")
static void reap(pid_t p) { if (p <= 0) return; kill(p, SIGKILL); waitpid(p, NULL, 0); for (int i = 0; i < nkids; i++) if (kids[i] == p) kids[i] = 0; }
static pid_t spawn_client(const char *me, const char *svc, const char *flags, const char *n, const char *td, const char *again)
{
	char *a[] = { (char *)me, "--client", (char *)logpath, (char *)svc, (char *)flags, (char *)n, (char *)td, (char *)again, NULL }; pid_t p = 0;
	if (machsrv_spawn(&s, a, &p) || p <= 0) { expect("spawn a test client", 0, 1); on_kill(0); } // never hand on a pid that kill() reads as "everyone"
	kids[nkids++] = p; return p;
}

// Each stress cycle ends when the provider has no connection left (its stats, not a teardown line: the provider limits the lines a guest can cause),
// so the next cycle starts only after the provider is done with the last. A PING first: it is in the service queue behind the CONNECT.
static int cycle(mach_port_t svc, int kind)
{
	mach_port_t cc = newport(), rp = MACH_PORT_NULL; rep_t r;
	if (kind == 1) { // CONNECT, then the reply port dies before the provider answers
		mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
		fill_connect(cc, DH_API_VERSION, 0, MACH_MSG_TYPE_COPY_SEND); post(svc, DH_MSG_CONNECT, sizeof(dh_msg_connect), MACH_MSGH_BITS_COMPLEX, rp);
		mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	} else {
		if (connect_ex(svc, cc, DH_API_VERSION, 0, &r) || r.st) return 0;
		drop(r.conn);
	}
	if (kind == 0) { mach_port_mod_refs(mach_task_self(), cc, MACH_PORT_RIGHT_RECEIVE, -1); mach_port_deallocate(mach_task_self(), cc); cc = MACH_PORT_NULL; } // the client port dies right behind DISCONNECT
	int ok = call(svc, DH_MSG_PING, 24, 0) == 0;
	for (int i = 0; ok && i < 300 && !(stats() && conns == 0); i++) machsrv_step(&s, 10);
	ok = ok && stats_ok && conns == 0;
	if (cc) freeport(cc);
	return ok;
}
static int batch(mach_port_t svc, int kind, int n) { for (int i = 0; i < n; i++) if (!cycle(svc, kind)) return 0; return 1; }

static int client_main(char **a) // --client LOG SERVICE FLAGS NCONN TDPID
{
	logpath = a[2]; char res[512], tmp[520], g[512]; snprintf(g, sizeof g, "%s.go.%d", logpath, getpid());
	pid_t parent = getppid(); int again = getenv("H0_P2") != NULL; char *ph = again ? "res2" : "res"; snprintf(res, sizeof res, "%s.%s.%d", logpath, ph, getpid()); snprintf(tmp, sizeof tmp, "%s.tmp", res);
	while (access(g, F_OK)) { if (getppid() != parent) return 1; usleep(10000); }
	mach_port_t bs, svc; int n = atoi(a[5]), td = atoi(a[6]);
	task_get_special_port(mach_task_self(), TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, a[3], &svc)) return 5;
	if (td) send_driver(svc, td < 0 ? getpid() : td);
	FILE *f = fopen(tmp, "w");
	for (int i = 0; i < n; i++) { rep_t r; int rc = connect_ex(svc, newport(), DH_API_VERSION, (uint32_t)atoi(a[4]), &r); fprintf(f, "%d ", rc ? 1000 + rc : r.st); }
	fclose(f); rename(tmp, res);
	char g2[512]; snprintf(g2, sizeof g2, "%s.go2.%d", logpath, getpid());
	for (;;) { // wait to be killed, or (the "again" client) to be told to exec itself once
		if (getppid() != parent) return 1; // the harness is gone
		if (a[7] && !again && !access(g2, F_OK)) { setenv("H0_P2", "1", 1); execv(a[0], a); return 1; }
		usleep(50000);
	}
}

// The provider's stderr is a pipe that nobody reads and that the test has filled itself (what a guest that inherits it can do): no line of the provider
// may wait for it (provider/dh_log.h). "pipe": a second guest still connects and is answered, 3000 messages to the service port from a process that is
// no driver do not stop it, and the count of what was not logged comes out once the pipe is read again. "pipeend": a provider that ends by itself
// (its starter is gone) does so within 2 s although its last line cannot be written.
static int pipe_w = -1, pipe_r = -1;
static void pipe_start(void) { int pf[2]; if (pipe(pf)) return; pipe_r = pf[0]; pipe_w = pf[1]; fcntl(pipe_r, F_SETFL, O_NONBLOCK); s.log = fopen("/dev/null", "w"); dup2(pipe_w, 2); }
static void pipe_fill(void) { int fl = fcntl(pipe_w, F_GETFL); fcntl(pipe_w, F_SETFL, fl | O_NONBLOCK); char z[4096]; memset(z, 'g', sizeof z); while (write(pipe_w, z, sizeof z) > 0) { } fcntl(pipe_w, F_SETFL, fl); }
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }
static char *pipe_slurp(int ms) { static char b[1 << 20]; size_t n = 0; for (long t0 = now_ms(); now_ms() - t0 < ms;) { ssize_t r = n < sizeof b - 1 ? read(pipe_r, b + n, sizeof b - 1 - n) : -1; if (r > 0) n += (size_t)r; else usleep(5000); } b[n] = 0; return b; }
static int pipe_case(const char *p)
{
	pipe_start(); char *am[] = { (char *)p, "--offscreen", NULL };
	if (dh_test_spawn_provider(&s, am, &prov)) return 3;
	int up = 0; for (int i = 0; i < 1100 && !up; i++) { machsrv_step(&s, 10); up = s.table[0].kind == MS_CHECKED_IN; }
	expect("pipe: the provider checks in", up, 1); if (!up) { kill(prov, SIGKILL); return 3; }
	pipe_slurp(200); pipe_fill(); // whatever the provider wrote so far is read again and the pipe is filled to the top
	mach_port_t svc = s.table[0].port, cp = newport(); rep_t r;
	long t0 = now_ms(); int st = connect_ex(svc, cp, DH_API_VERSION, 0, &r) ? 1000 : r.st;
	expect("pipe: a guest connects while stderr is full", st == 0 && now_ms() - t0 < 2000, 1);
	if (!st) drop(r.conn);
	expect("pipe: a PING is answered while stderr is full", call(svc, DH_MSG_PING, 24, 0) == 0 && B.h.msgh_id == DH_MSG_PING_REPLY, 1);
	for (int i = 0; i < 3000; i++) send_driver(svc, getpid()); // no driver was named: each message is a line a guest can cause at will
	t0 = now_ms(); int alive_reply = call(svc, DH_MSG_PING, 24, 0) == 0;
	expect("pipe: 3000 messages of a guest that is no driver, then a PING is answered at once", alive_reply && now_ms() - t0 < 2000, 1);
	for (int i = 0; i < 20; i++) { cp = newport(); if (!connect_ex(svc, cp, DH_API_VERSION, 0, &r) && !r.st) drop(r.conn); }
	expect("pipe: 20 more connects while stderr is full", call(svc, DH_MSG_PING, 24, 0) == 0, 1);
	expect("pipe: the provider is alive", waitpid(prov, NULL, WNOHANG) == 0, 1);
	char *out = pipe_slurp(3500); char *q = strstr(out, " messages of guests not logged"); int dropped = 0;
	if (q) { while (q > out && q[-1] != ' ') q--; dropped = atoi(q); }
	expect("pipe: once the pipe is read, the count of messages not logged is there although the flood stopped", dropped > 0, 1);
	int seen = 0; for (char *x = out; (x = strstr(x, "test driver message ignored")); x++) seen++;
	expect("pipe: of 3000 lines of the guest at most the burst and the refill were written", seen > 0 && seen <= 110, 1);
	kill(prov, SIGTERM); int w = 0; for (int i = 0; i < 300 && !waitpid(prov, &w, WNOHANG); i++) pump(10);
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
static int pipeend_case(const char *p, const char *probe, int full)
{
	char pf[600]; snprintf(pf, sizeof pf, "%s.pid", logpath); unlink(pf); pipe_start(); if (full) pipe_fill();
	char *sv[] = { (char *)probe, "--starter", pf, (char *)p, "--offscreen", NULL };
	pid_t ip; int w = 0, pid = 0;
	if (dh_test_spawn_provider(&s, sv, &ip) || waitpid(ip, &w, 0) < 0) return 3;
	FILE *f = fopen(pf, "r"); if (f) { if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f); }
	long t0 = now_ms(); if (pid > 1) kill(pid, SIGCONT);
	int gone = 0; for (int i = 0; i < 1100 && !gone && pid > 1; i++) { machsrv_step(&s, 10); gone = kill(pid, 0) && errno == ESRCH; }
	long dt = now_ms() - t0;
	if (!full) { char *out = pipe_slurp(200); expect("pipelast: the last line of a provider that ends is written, not lost in the queue", strstr(out, "no connection left: ending") != NULL, 1); }
	else {
	expect("pipeend: a provider whose stderr is full and that has no parent ends by itself within 3 s", gone, 1);
	expect("pipeend: and within 2 s of its start (the flush waits half a second at most)", gone && dt < 2000, 1); }
	if (pid > 1 && !gone) kill(pid, SIGKILL);
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}

static void bad_options(const char *p)
{
	const char *bad[][4] = { { "--test-mem-cap", "100" }, { "--test-conn-mem-cap", "100" }, { "--test", "--test-mem-cap", "abc" }, { "--test", "--test-mem-cap", "10x" }, { "--test", "--test-conn-mem-cap", "-5" },
		{ "--test", "--test-conn-mem-cap", "536870912" }, { "--test", "--test-mem-cap", "99999999999999999999999" }, { "--test", "--test-mem-cap" }, { "--bogus" }, { "--test", "--test-mem-cap", "" }, { "--test", "--test-mem-cap", " 5" }, { "--test", "--test-mem-cap", "+5" } };
	int wrong = 0;
	for (size_t k = 0; k < sizeof bad / sizeof bad[0]; k++) {
		char *av[8] = { (char *)p }; int n = 1, w = 0; pid_t pp;
		for (int j = 0; j < 4 && bad[k][j]; j++) av[n++] = (char *)bad[k][j];
		posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa); posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
		if (posix_spawn(&pp, p, &fa, NULL, av, environ) || waitpid(pp, &w, 0) < 0 || !WIFEXITED(w) || WEXITSTATUS(w) != 2) wrong++;
	}
	expect("options: bad sets exit 2 (wrong count)", wrong, 0);
}

// A provider whose starter exits before the provider's main (it is started suspended by h0_boot_probe --starter, which writes its pid and ends):
// its parent is launchd then, and machsrv still lives, so only the parent check can end it.
static int orphan_case(const char *prov, const char *probe)
{
	char pf[600]; snprintf(pf, sizeof pf, "%s.pid", logpath); unlink(pf);
	char *sv[] = { (char *)probe, "--starter", pf, (char *)prov, "--offscreen", NULL };
	pid_t ip; int w = 0, pid = 0;
	if (dh_test_spawn_provider(&s, sv, &ip) || waitpid(ip, &w, 0) < 0) return 3;
	FILE *f = fopen(pf, "r"); if (f) { if (fscanf(f, "%d", &pid) != 1) pid = 0; fclose(f); }
	if (pid > 1) kill(pid, SIGCONT);
	int up = 0; for (int i = 0; i < 1100 && !up && pid > 1; i++) { machsrv_step(&s, 10); up = s.table[0].kind == MS_CHECKED_IN; }
	expect("orphan: a provider whose starter exited before its main checks in", up, 1);
	int gone = 0; for (int i = 0; i < 300 && !gone && pid > 1; i++) { machsrv_step(&s, 10); gone = kill(pid, 0) && errno == ESRCH; }
	expect("orphan: and ends by itself within 3 s though machsrv still lives", gone, 1);
	if (pid > 1 && !gone) kill(pid, SIGKILL);
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "--client")) return client_main(argv);
	if (argc < 4) return 2;
	const char *p = argv[1], *mode = argv[3]; logpath = argv[2]; for (int sg = 1; sg < 32; sg++) if (sg == SIGALRM || sg == SIGTERM || sg == SIGINT || sg == SIGHUP || sg == SIGABRT || sg == SIGSEGV || sg == SIGBUS || sg == SIGPIPE) signal(sg, on_kill);
	int nb = argc > 4 ? atoi(argv[4]) : 1000, main_mode = !strcmp(mode, "main"), test = !strcmp(mode, "test"), test2 = !strcmp(mode, "test2"), v2 = !strcmp(mode, "v2");
	int fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC, 0644); dup2(fd, 2); close(fd); setvbuf(stdout, 0, _IONBF, 0);
	const char *svcname = test || test2 ? "org.darlinghq.host.test" : "org.darlinghq.host";
	if (machsrv_init(&s) || (s.log = stderr, 0) || machsrv_declare(&s, svcname) == MACH_PORT_NULL) return 2;
	if (!strcmp(mode, "orphan")) return argc > 4 ? orphan_case(p, argv[4]) : 2;
	if (!strcmp(mode, "pipe")) return pipe_case(p);
	if (!strcmp(mode, "pipeend") || !strcmp(mode, "pipelast")) return argc > 4 ? pipeend_case(p, argv[4], mode[4] == 'e') : 2;
	char *am[] = { (char *)p, "--offscreen", NULL }, *at[] = { (char *)p, "--test", "--test-mem-cap", "1048576", "--test-conn-mem-cap", "4096", NULL }, *a2[] = { (char *)p, "--test", NULL };
	int sp = dh_test_spawn_provider(&s, test ? at : test2 ? a2 : am, &prov); // it checks in on the registered port (dh_regport.h)
	if (sp) return 3;
	int up = 0; for (int i = 0; i < 1100 && !up; i++) { machsrv_step(&s, 10); up = s.table[0].kind == MS_CHECKED_IN; } // the provider's own check-in limit is 10 s
	expect("provider checks in", up && wait_for("dh-provider: up", 1), 1);
	mach_port_t svc = s.table[0].port, cp, conn; rep_t r; int td;
	uint32_t newer[] = { (1u << 16) | 1u, 0xffffu << 16, 7u << 16 };

	if (v2) { // the provider is major 2: a major-0 client is older than it, and the same major with any minor is accepted
		cp = newport(); expect("version: older client refused", connect_ex(svc, cp, 1u, 0, &r) ? 1000 : r.st, DH_E_VERSION);
		expect("version: refusal carries the provider's version", r.pver, (2u << 16) | 1u); expect("version: no connection port", r.conn, 0);
		cp = newport(); expect("version: same major, other minor accepted", connect_ex(svc, cp, (2u << 16) | 7u, 0, &r) ? 1000 : r.st, 0);
		expect("version: newer client refused", connect_st(svc, 3u << 16, 0), DH_E_VERSION);
	} else if (test) { // the DH_TEST gate with a named driver: only the process the launcher named, once, before any CONNECT
		expect("test: both caps reach the provider", count("mem_cap=1048576 conn_mem_cap=4096"), 1);
		pid_t x = spawn_client(argv[0], svcname, "2", "0", "-1", 0), d = spawn_client(argv[0], svcname, "2", "2", "0", "again"), e = spawn_client(argv[0], svcname, "2", "2", "0", 0);
		go(x); expect("test: naming by a non-parent is ignored", wait_for("test driver message ignored", 1) && count("test driver named") == 0, 1);
		send_driver(svc, d); expect("test: naming by the parent is accepted", wait_for("test driver named pid=", 1), 1);
		send_driver(svc, e); expect("test: a second naming is ignored", wait_for("test driver message ignored", 2) && count("test driver named") == 1, 1);
		cp = newport(); expect("test: DH_TEST from a non-driver refused", connect_ex(svc, cp, DH_API_VERSION, DH_TEST, &r) ? 1000 : r.st, DH_E_INVAL);
		expect("test: provider reports test mode", r.mode, DH_MODE_TEST | DH_MODE_OFFSCREEN);
		int vd[2] = { 99, 99 }, ve[2] = { 99, 99 }; go(e); go(d); // e was never named
		expect("test: the named driver's DH_TEST connects accepted", results(d, 2, vd) && vd[0] == 0 && vd[1] == 0, 1);
		expect("test: an unnamed process's DH_TEST connects refused", results(e, 2, ve) && ve[0] == DH_E_INVAL && ve[1] == DH_E_INVAL, 1);
		stats(); expect("test: two driver connections live", conns, 2);
		int vr[2] = { 99, 99 }; gof(d, "go2"); // the driver re-executes itself: same pid, new pidversion, so it is no longer the driver
		expect("test: a re-executed driver's DH_TEST connects refused", results_t(d, 2, vr, "res2") && vr[0] == DH_E_INVAL && vr[1] == DH_E_INVAL, 1);
		reap(d); reap(e); reap(x); pump(500); stats(); expect("test: driver death reaps them", conns, 0);
	} else if (test2) { // before any naming, and after a CONNECT has been seen
		cp = newport(); expect("test2: DH_TEST before any naming refused", connect_ex(svc, cp, DH_API_VERSION, DH_TEST, &r) ? 1000 : r.st, DH_E_INVAL);
		send_driver(svc, getpid()); expect("test2: naming after a CONNECT ignored", wait_for("test driver message ignored", 1) && count("test driver named") == 0, 1);
		cp = newport(); expect("test2: DH_TEST still refused for the parent", connect_ex(svc, cp, DH_API_VERSION, DH_TEST, &r) ? 1000 : r.st, DH_E_INVAL);
		cp = newport(); expect("test2: a plain connect works", connect_ex(svc, cp, DH_API_VERSION, 0, &r) ? 1000 : r.st, 0);
		expect("test2: provider reports test mode", r.mode, DH_MODE_TEST | DH_MODE_OFFSCREEN);
	}
	if (!main_mode) goto done;

	// before the first CONNECT: after one, naming is refused for that reason and a missing --test check would not show
	send_driver(svc, getpid()); expect("test gate: naming ignored without --test", wait_for("test driver message ignored", 1) && count("test driver named") == 0, 1);
	for (int i = 0; i < 50; i++) cycle(svc, 2); // warm-up: dispatch's own ports settle before the baseline
	for (int i = 0, n; i < 12; i++) { pump(500); n = nthreads(); if (!floor_threads || n < floor_threads) floor_threads = n; } // the idle thread count
	rebase(); expect("baseline: no connections", conns, 0);
	memset(&B, 0, sizeof B);
	expect("ping: reply", call(svc, DH_MSG_PING, 24, 0) == 0 && B.h.msgh_id == DH_MSG_PING_REPLY && B.h.msgh_size == 24, 1);
	expect("ping: no port growth", quiet(0), 0);

	rebase(); cp = newport(); td = count("teardown conn=");
	expect("connect: status", connect_ex(svc, cp, DH_API_VERSION, 0, &r) ? 1000 : r.st, 0); conn = r.conn;
	expect("connect: provider_version", r.pver, DH_API_VERSION); expect("connect: mode", r.mode, DH_MODE_OFFSCREEN);
	stats(); expect("connect: one connection", conns, 1);
	drop(conn); expect("disconnect: one teardown, by DISCONNECT or by the dropped right", wait_for("teardown conn=", td + 1) && count("teardown conn=") == td + 1, 1);
	expect("disconnect: no connections, no port growth", quiet(0), 0); freeport(cp);

	rebase(); pid_t kid = spawn_client(argv[0], svcname, "0", "1", "0", 0); go(kid);
	for (int i = 0; i < 300 && !(stats() && conns == 1); i++) ;
	td = count("teardown conn="); int dn = count("reason=dead-name"), ns = count("reason=no-senders"); reap(kid); wait_for("teardown conn=", td + 1); pump(300);
	expect("client death: exactly one teardown", count("teardown conn=") - td, 1);
	expect("client death: one dead-name or no-senders reason", count("reason=dead-name") - dn + count("reason=no-senders") - ns, 1);
	expect("client death: reaped", quiet(0), 0);

	rebase(); td = count("teardown conn="); ns = count("reason=no-senders"); cp = newport(); connect_ex(svc, cp, DH_API_VERSION, 0, &r); mach_port_deallocate(mach_task_self(), r.conn);
	expect("dropped send right: torn down by no-senders", wait_for("teardown conn=", td + 1) && count("reason=no-senders") - ns == 1, 1);
	expect("dropped send right: no port growth", quiet(0), 0); freeport(cp);

	rebase(); td = count("teardown conn="); dn = count("reason=dead-name"); cp = newport(); connect_ex(svc, cp, DH_API_VERSION, 0, &r); conn = r.conn; // only the client port's receive right dies, the connection port's send right is kept
	mach_port_mod_refs(mach_task_self(), cp, MACH_PORT_RIGHT_RECEIVE, -1);
	expect("dead client port: torn down by dead-name while the send right is held", wait_for("teardown conn=", td + 1) && count("reason=dead-name") - dn == 1, 1);
	mach_port_deallocate(mach_task_self(), conn); freeport(cp); pump(300); expect("dead client port: exactly one teardown", count("teardown conn=") - td, 1);
	expect("dead client port: no port growth", quiet(0), 0);

	rebase(); td = count("teardown conn="); { // the reply port dies before the provider answers
		mach_port_t rp, cc = newport(); mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
		fill_connect(cc, DH_API_VERSION, 0, MACH_MSG_TYPE_COPY_SEND); post(svc, DH_MSG_CONNECT, sizeof(dh_msg_connect), MACH_MSGH_BITS_COMPLEX, rp);
		mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1); wait_for("teardown conn=", td + 1); pump(200); freeport(cc); }
	expect("dead reply port: exactly one teardown", count("teardown conn=") - td, 1);
	expect("dead reply port: no port growth", quiet(0), 0);

	rebase(); { // a second CONNECT with a client port already in use is refused and must not disturb the first
		mach_port_t c1, c2; rep_t r2; cp = newport(); td = count("reason=disconnect");
		connect_ex(svc, cp, DH_API_VERSION, 0, &r); c1 = r.conn;
		expect("duplicate client port: refused", connect_ex(svc, cp, DH_API_VERSION, 0, &r2) ? 1000 : r2.st, DH_E_INVAL); c2 = r2.conn;
		pump(100); stats(); expect("duplicate client port: first connection survives", conns + (c2 != 0), 1);
		drop(c1); wait_for("reason=disconnect", td + 1); freeport(cp); expect("duplicate client port: no port growth", quiet(0), 0); }

	rebase();
	for (int k = 0; k < 3; k++) { char n[64]; snprintf(n, sizeof n, "version: newer major %u refused", newer[k] >> 16); expect(n, connect_st(svc, newer[k], 0), DH_E_VERSION); }
	expect("version: same major, other minor accepted", connect_ex(svc, newport(), 99u, 0, &r) ? 1000 : r.st, 0); drop(r.conn); pump(300);
	uint32_t badflags[] = { 0x4u, 0x80000000u, 0x13u };
	for (int k = 0; k < 3; k++) { char n[64]; snprintf(n, sizeof n, "flags: unknown bits %#x refused", badflags[k]); expect(n, connect_st(svc, DH_API_VERSION, badflags[k]), DH_E_INVAL); }
	expect("flags: DH_OFFSCREEN accepted", connect_ex(svc, newport(), DH_API_VERSION, DH_OFFSCREEN, &r) ? 1000 : r.st, 0); drop(r.conn); pump(300);
	expect("test gate: DH_TEST refused without --test", connect_st(svc, DH_API_VERSION, DH_TEST), DH_E_INVAL);
	expect("version, flags, gate: no connections, no port growth", quiet(0), 0);
	{ const char *kn[] = { "memory entry", "semaphore", "host", "task name", "clock" }; rep_t kr; char n[96]; // a guest's client port that is a kernel object
		for (int k = 0; k < DH_HOSTILE_KINDS; k++) {
			mach_port_t p = dh_hostile_port(k); int c = connect_ex(svc, p, DH_API_VERSION, 0, &kr);
			snprintf(n, sizeof n, "connect: a %s as the client port: the provider answers DH_E_INVAL", kn[k]); expect(n, c ? 1000 : kr.st, DH_E_INVAL);
			if (!c && kr.st == DH_OK) { drop(kr.conn); pump(3); }
			mach_port_deallocate(mach_task_self(), p);
		}
		expect("connect: and another client connects after them", connect_ex(svc, newport(), DH_API_VERSION, 0, &kr) ? 1000 : kr.st, DH_OK); drop(kr.conn); pump(3);
		expect("connect: kernel objects as client ports leave no connection", quiet(0), 0); }

	rebase(); { mach_port_t held[8]; // per-pid cap: 8 held, the 9th is refused
	  for (int i = 0; i < 8; i++) { connect_ex(svc, newport(), DH_API_VERSION, 0, &r); held[i] = r.conn; }
	  expect("per-pid cap: 9th connect", connect_st(svc, DH_API_VERSION, 0), DH_E_LIMIT);
	  int accepted = 0; // at the cap, DISCONNECT and CONNECT queued together while the provider is stopped: the dying slot must not count
	  for (int round = 0; round < 10; round++) {
		mach_port_t cc = newport(), rp; mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &rp);
		kill(prov, SIGSTOP); memset(&B, 0, sizeof B); post(held[0], DH_MSG_DISCONNECT, 24, 0, 0); mach_port_deallocate(mach_task_self(), held[0]);
		fill_connect(cc, DH_API_VERSION, 0, MACH_MSG_TYPE_COPY_SEND); post(svc, DH_MSG_CONNECT, sizeof(dh_msg_connect), MACH_MSGH_BITS_COMPLEX, rp); kill(prov, SIGCONT);
		held[0] = 0; memset(&B, 0, sizeof B);
		if (!mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 2000, 0) && ((dh_msg_connect_reply *)&B)->body.status == 0) { accepted++; held[0] = ((dh_msg_connect_reply *)&B)->conn.name; }
		mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
		if (!held[0]) { pump(100); connect_ex(svc, newport(), DH_API_VERSION, 0, &r); held[0] = r.conn; } // the CONNECT won the race and the table was legitimately full
	  }
	  expect("per-pid cap: reconnect right after DISCONNECT at the cap (accepted at least once)", accepted >= 1, 1);
	  pid_t k[8]; int v[8];
	  for (int i = 0; i < 8; i++) k[i] = spawn_client(argv[0], svcname, "0", i < 7 ? "8" : "1", "0", 0);
	  for (int i = 0; i < 7; i++) { go(k[i]); results(k[i], 8, v); }
	  go(k[7]); expect("global cap: the 65th connect", results(k[7], 1, v) ? v[0] : 1000, DH_E_LIMIT);
	  stats(); expect("global cap: table full", conns, 64);
	  for (int i = 0; i < 8; i++) drop(held[i]);
	  for (int i = 0; i < 8; i++) reap(k[i]);
	  for (int i = 0; i < 300; i++) { pump(10); if (stats() && conns == 0) break; }
	  expect("caps: all released", conns, 0); }
	expect("caps: refusals leave no port growth", quiet(0), 0);

	rebase(); cp = newport(); connect_ex(svc, cp, DH_API_VERSION, 0, &r); conn = r.conn; // CONN_PING: answered by the core when it carries a reply right, else dropped
	rebase(); memset(&B, 0, sizeof B);
	int sent, seen = reply_seen(conn, DH_MSG_CONN_PING, 24, 0, &sent) && B.h.msgh_id == DH_MSG_CONN_PING_REPLY && B.h.msgh_size == 24;
	for (int i = 0; i < 20; i++) { memset(&B, 0, sizeof B); post(conn, DH_MSG_CONN_PING, 24, 0, 0); }
	settle(); expect("conn ping: with a reply right the core answers, id 1104 and 24 bytes", seen && !sent, 1); expect("conn ping: connection alive, no port growth", quiet(1), 0);
	td = count("reason=disconnect"); drop(conn); wait_for("reason=disconnect", td + 1); freeport(cp);

	rebase(); { // hostile messages: dropped, no reply, no connection, no port growth
		struct { const char *name; mach_port_t to; int32_t id; uint32_t size, bits; int mode; } h[] = {
			{ "wrong size", svc, DH_MSG_PING, 32, 0, 0 }, { "reply id", svc, DH_MSG_PING_REPLY, 24, 0, 0 }, { "unknown id", svc, 4242, 24, 0, 0 },
			{ "oversized (8192 bytes)", svc, DH_MSG_PING, 8192, 0, 0 }, { "complex bit with an out-of-line descriptor", svc, DH_MSG_CONNECT, 48, MACH_MSGH_BITS_COMPLEX, 1 },
			{ "complex bit with a receive right", svc, DH_MSG_CONNECT, 48, MACH_MSGH_BITS_COMPLEX, 2 } };
		for (size_t i = 0; i < sizeof h / sizeof h[0]; i++) {
			char n[96]; static char ool[16]; int before = count("teardown conn="); snprintf(n, sizeof n, "hostile: %s", h[i].name); memset(&B, 0, sizeof B);
			if (h[i].mode) { fill_connect(MACH_PORT_NULL, DH_API_VERSION, 0, MACH_MSG_TYPE_PORT_SEND); dh_msg_connect *q = (dh_msg_connect *)&B;
				if (h[i].mode == 1) { mach_msg_ool_descriptor_t o = { .address = ool, .size = sizeof ool, .type = MACH_MSG_OOL_DESCRIPTOR }; memcpy(&q->client, &o, sizeof o); /* 4 bytes longer: its size lands in api_version, 16, a valid major 0 */ } else { q->client.name = newport(); q->client.disposition = MACH_MSG_TYPE_MOVE_RECEIVE; } }
			int sent2, seen2 = reply_seen(h[i].to, h[i].id, h[i].size, h[i].bits, &sent2);
			int q = quiet(0); expect(n, seen2 + sent2 + q + count("teardown conn=") - before, 0);
		}
		// The kernel translates port names only in counted descriptors. Without them the name is the sender's raw number, so the provider must not
		// even start a connection for it (it would log a teardown).
		for (int i = 0; i < 2; i++) {
			int before = count("teardown conn="); fill_connect(0xdead03, DH_API_VERSION, 0, MACH_MSG_TYPE_PORT_SEND); ((dh_msg_connect *)&B)->b.msgh_descriptor_count = i ? 0 : 1;
			int sent2, seen2 = reply_seen(svc, DH_MSG_CONNECT, sizeof(dh_msg_connect), i ? MACH_MSGH_BITS_COMPLEX : 0, &sent2), q = quiet(0);
			expect(i ? "hostile: raw port name, complex bit but no descriptors" : "hostile: raw port name, no complex bit", seen2 + sent2 + q + count("teardown conn=") - before, 0);
		}
		mach_port_t c2, cc2 = newport(); // a message that fails the schema on a connection port ends that connection only; the other client survives
		connect_ex(svc, cc2, DH_API_VERSION, 0, &r); c2 = r.conn; rebase(); // the baseline holds the survivor only
		for (int k = 0; k < 2; k++) {
			mach_port_t c1, cc1 = newport(); connect_ex(svc, cc1, DH_API_VERSION, 0, &r); c1 = r.conn; int m0 = count("reason=malformed message"), s3, seen3;
			memset(&B, 0, sizeof B); seen3 = k ? reply_seen(c1, DH_MSG_DISCONNECT, 32, 0, &s3) : reply_seen(c1, MACH_NOTIFY_DEAD_NAME, 40, 0, &s3);
			int ended = wait_for("reason=malformed message", m0 + 1); pump(300); mach_port_deallocate(mach_task_self(), c1); freeport(cc1); pump(300);
			expect(k ? "hostile: wrong-size disconnect on a connection port ends that connection, the other survives" : "hostile: forged dead-name on a connection port ends that connection, the other survives", seen3 + s3 + !ended + quiet(1), 0);
		}
		drop(c2); pump(300); freeport(cc2); }

	bad_options(p);
	{ char want[96]; uint64_t ms = 0; size_t z = sizeof ms; sysctlbyname("hw.memsize", &ms, &z, 0, 0);
	  snprintf(want, sizeof want, "mem_cap=%llu conn_mem_cap=536870912", (unsigned long long)(ms / 4 < (4ull << 30) ? ms / 4 : (4ull << 30))); expect("options: default caps", count(want), 1); }

	for (int kind = 0; kind < 3; kind++) { // leak stress: warm-up, then two measured batches that must leave the port count where it was
		static const char *nm[] = { "disconnect then client port death", "connect then reply port death", "connect and disconnect" }; char n[96];
		batch(svc, kind, nb); settle();
		for (int rep = 0; rep < 2; rep++) {
			rebase(); int ok = batch(svc, kind, nb); snprintf(n, sizeof n, "stress %d x %s, batch %d", nb, nm[kind], rep + 1);
			expect(n, !ok + quiet(0), 0);
		}
	}
done: { // the provider must have lived through everything, and end on our SIGTERM
	int st = 0, alive = waitpid(prov, &st, WNOHANG) == 0; pid_t w = 0; if (alive) kill(prov, SIGTERM);
	for (int i = 0; i < 300 && !(w = waitpid(prov, &st, WNOHANG)); i++) pump(10);
	expect("provider alive at the end, and ended by SIGTERM", alive && w == prov && (WIFSIGNALED(st) ? WTERMSIG(st) == SIGTERM : WEXITSTATUS(st) == 0), 1); if (w == prov) prov = 0; }
	if (main_mode) {
		expect("replies: the audit saw replies and connect replies carried rights (positive control)", aud_replies > 20 && aud_rights > 0, 1);
		expect("replies: no reply carried a right but the connection port of a connect reply (never a bootstrap, task or Mac service port)", aud_bad, 0);
	}
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
