// SPDX-License-Identifier: GPL-3.0-only
// channel_test: the channel layer of dh-provider, driven by a raw client against the test build with test_kind.c in it.
// Usage: channel_test PROVIDER LOG MODE [ROUNDS]   MODE: core,
//        plain and offscreen (a provider without --test, and with --offscreen only)
// One line per case: "ok NAME" or "FAIL NAME: got G, want W". The provider's stderr is LOG; its counters are read with SIGUSR1.
#include "../client/dh_client_call.h"
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#include "machsrv.h"
#include "test_kind.h"
#include <fcntl.h>
#include <mach/notify.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifdef __x86_64__
#define WOBBLE 5 // dead names only: Rosetta frees the ports of dead threads late (known-issues.md); every leak case repeats often enough to pass it
#else
#define WOBBLE 0
#endif
#define T mach_task_self()
typedef union { mach_msg_header_t h; tk_open open; tk_open_rep orep; tk_ctl ctl; tk_ctl_rep crep; tk_destroy dst; tk_destroy_rep drep; tk_ports ports; tk_ports_rep prep; char b[2048]; } buf_t;
typedef struct { mach_port_t cp, conn; int32_t st; } conn_t;
static struct machsrv S;
static const char *logpath;
static pid_t prov, kid;
static int fails, ncases, rounds = 20;
static mach_port_t svc, R1, R2; // R1, R2: the rights sent in requests
static buf_t B;

static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); if (kid > 0) kill(kid, SIGKILL); _exit(128 + sig); }
static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
}

// The provider has ended by itself and is reaped: its pid may belong to anybody now, so nothing here may use it again, and no later case can mean anything.
static void lost(int st) { prov = 0; printf("FAIL the provider ended early, wait status %#x\n", st); on_kill(0); }

// The provider's counters: one SIGUSR1, then the next complete stats line in the log.
static char line[1500];
static int stats(void)
{
	static char b[1 << 16];
	int fd = open(logpath, O_RDONLY); off_t at = lseek(fd, 0, SEEK_END); int ok = 0;
	if (prov > 0) kill(prov, SIGUSR1);
	for (int i = 0; i < 3000 && !ok; i++) {
		ssize_t n = pread(fd, b, sizeof b - 1, at); char *p, *e; b[n > 0 ? n : 0] = 0;
		if ((p = strstr(b, "stats conns=")) && (e = strchr(p, '\n'))) { *e = 0; snprintf(line, sizeof line, "%s ", p + 6); ok = 1; } else usleep(5000);
	}
	int st; if (!ok && prov > 0 && waitpid(prov, &st, WNOHANG) == prov) lost(st);
	close(fd); return ok;
}
static int val(const char *key) { char k[32]; snprintf(k, sizeof k, "%s=", key); for (char *p = line; (p = strstr(p, k)); p++) if (p == line || p[-1] == ' ') return atoi(p + strlen(k)); return -1; }
static int stat1(const char *key) { return stats() ? val(key) : -1; }
static long now_ms(void) { return (long)(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000); }
static int wait_stat(const char *key, int want) { int v; long end = now_ms() + 15000; while ((v = stat1(key)) != want && now_ms() < end) usleep(10000); return v; }

#define IDLE 5 // empty reply ports of threads that come and go with load; also less than any repeated leak
static int b_refs, b_dead, b_recv, b_bad, b_idle;
// The system libraries make or drop a port of their own now and then, once each. A leak shows because the leak cases repeat 10 times or more; those that
// run once share their release code with one that repeats.
static int sys_(int got, int base) { return got < base - 2 || got > base + 2; }
static int near_(int got, int base) { return got >= base && got <= base + WOBBLE; }
// The provider is back where it was: connections, no channels, no bytes, and the same port names and user references. It may take a while, a
// leak never goes away. 0, or the number of things that are off; the next case then starts from what is there now.
static int back(int conns)
{
	int off = 9; long end = now_ms() + 15000;
	while (off && now_ms() < end) {
		if (off < 9) usleep(20000);
		off = !stats() || (val("conns") != conns) + (val("chans") != 0) + (val("bytes") != 0) + sys_(val("refs"), b_refs) + !near_(val("dead"), b_dead) + sys_(val("recv"), b_recv) + (val("idle") > b_idle + IDLE) + (val("entries") != 0) +
		      (val("badrefs") != b_bad) + (val("opens") < 0);
	}
	if (off) { printf("  %s\n  base refs=%d dead=%d recv=%d badrefs=%d idle=%d conns=%d\n", line, b_refs, b_dead, b_recv, b_bad, b_idle, conns); b_idle = val("idle"); b_refs = val("refs"); b_dead = val("dead"); b_recv = val("recv"); b_bad = val("badrefs"); }
	return off;
}
static void rebase(void) { int same = 0; for (int i = 0; i < 100 && same < 3; i++) { stats(); int r = val("refs"), d = val("dead"), v = val("recv"), e = val("idle"); same = r == b_refs && d == b_dead && v == b_recv && e == b_idle ? same + 1 : 0; b_idle = e; b_refs = r; b_dead = d; b_recv = v; usleep(50000); } b_bad = val("badrefs"); }

static mach_port_t recv_right(void) { mach_port_t p = 0; mach_port_allocate(T, MACH_PORT_RIGHT_RECEIVE, &p); return p; }
static mach_port_t newport(void) { mach_port_t p = recv_right(); mach_port_insert_right(T, p, p, MACH_MSG_TYPE_MAKE_SEND); return p; }
static void drop_recv(mach_port_t p) { mach_port_mod_refs(T, p, MACH_PORT_RIGHT_RECEIVE, -1); }
static void freeport(mach_port_t p) { drop_recv(p); mach_port_deallocate(T, p); }

// Sends B with a send-once right to rp, or none. The caller has filled in the descriptors and the body.
static kern_return_t post(mach_port_t to, int32_t id, uint32_t size, int complex, mach_port_t rp)
{
	B.h.msgh_bits = (complex ? MACH_MSGH_BITS_COMPLEX : 0) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, rp ? MACH_MSG_TYPE_MAKE_SEND_ONCE : 0);
	B.h.msgh_size = size; B.h.msgh_remote_port = to; B.h.msgh_local_port = rp; B.h.msgh_voucher_port = 0; B.h.msgh_id = id;
	kern_return_t kr = mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 20000, 0);
	if (kr == MACH_SEND_TIMED_OUT) mach_msg_destroy(&B.h);
	return kr;
}
enum { NONE = 1000, NOTICE = 1001, SHAPE = 1002 }; // no answer in time; the kernel's send-once notice; a reply of the wrong id, size or descriptors
// One message from rp into B, checked against the kind's schema row. Its status, or one of the above.
static int32_t answer(mach_port_t rp, int32_t want_id, int ms)
{
	static const dh_msg_schema a[] = TK_ROWS(TK_BASE), b[] = TK_ROWS(TK_BASE2);
	if (mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, ms, 0)) return NONE;
	if (B.h.msgh_id == MACH_NOTIFY_SEND_ONCE) return NOTICE;
	const dh_msg_schema *s = NULL;
	for (unsigned i = 0; i < sizeof a / sizeof *a; i++) { if (a[i].id == want_id) s = &a[i]; if (b[i].id == want_id) s = &b[i]; }
	if (!s || B.h.msgh_id != want_id || B.h.msgh_size != s->size || !(B.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) != !s->complex || (s->complex && B.open.b.msgh_descriptor_count != s->n_desc)) return SHAPE;
	return *(int32_t *)(B.b + 24 + (s->complex ? 4 + 12 * s->n_desc : 0));
}
static int32_t rpc(mach_port_t to, int32_t id, uint32_t size, int complex)
{
	mach_port_t rp = recv_right(); int32_t st = post(to, id, size, complex, rp) ? NONE : answer(rp, id + 100, 20000);
	drop_recv(rp); return st;
}
static void drop_rights(void) { if (B.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) mach_msg_destroy(&B.h); }
static int rights(void) { int n = 0; for (unsigned i = 0; i < B.orep.b.msgh_descriptor_count; i++) n += B.orep.d[i].type == MACH_MSG_PORT_DESCRIPTOR && B.orep.d[i].disposition == MACH_MSG_TYPE_PORT_SEND && MACH_PORT_VALID(B.orep.d[i].name); return n; }

static void set_req(mach_port_t p1, mach_port_t p2)
{
	memset(&B, 0, sizeof B); B.open.b.msgh_descriptor_count = 2;
	for (int i = 0; i < 2; i++) B.open.d[i] = (mach_msg_port_descriptor_t){ .name = i ? p2 : p1, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
}
#define OPEN_SIZE sizeof(tk_open)
// Opens a channel and drops the reply's rights; the handle goes to *h.
static int32_t open_b(mach_port_t conn, uint32_t flags, int32_t fail, uint64_t bytes, uint32_t *h)
{
	set_req(R1, R2); B.open.body.flags = flags; B.open.body.fail = fail; dh_set_u64(&B.open.body.reserve_lo, &B.open.body.reserve_hi, bytes);
	int32_t st = rpc(conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1);
	if (h) *h = st == DH_OK ? B.orep.body.handle : 0;
	if (st < NONE) drop_rights();
	return st;
}
static uint32_t open1(mach_port_t conn, uint32_t flags) { uint32_t h; open_b(conn, flags, 0, 0, &h); return h; }
static int32_t ctl_b(mach_port_t conn, int base, uint32_t h, uint32_t op, uint64_t a) { memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = op; dh_set_u64(&B.ctl.body.a_lo, &B.ctl.body.a_hi, a); return rpc(conn, base + TK_CTL, sizeof(tk_ctl), 0); }
static int32_t ctl(mach_port_t conn, uint32_t h, uint32_t op, uint64_t a) { return ctl_b(conn, TK_BASE, h, op, a); }
static int32_t destroy(mach_port_t conn, uint32_t h) { memset(&B, 0, sizeof B); B.dst.handle = h; return rpc(conn, TK_BASE + TK_DESTROY, sizeof(tk_destroy), 0); }
static int32_t ports(mach_port_t conn, uint32_t h, int32_t status, uint32_t bad, uint32_t fault) { set_req(R1, R2); B.ports.body.handle = h; B.ports.body.status = status; B.ports.body.bad = bad; B.ports.body.fault = fault; return rpc(conn, TK_BASE + TK_PORTS, sizeof(tk_ports), 1); }

static conn_t dial_port(mach_port_t cp, uint32_t flags)
{
	conn_t c = { cp, 0, NONE }; mach_port_t rp = recv_right(); memset(&B, 0, sizeof B);
	dh_msg_connect *q = (dh_msg_connect *)&B; q->b.msgh_descriptor_count = 1; q->body = (dh_connect_body){ DH_API_VERSION, flags };
	q->client = (mach_msg_port_descriptor_t){ .name = cp, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	if (!post(svc, DH_MSG_CONNECT, sizeof *q, 1, rp) && !mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 20000, 0) && B.h.msgh_id == DH_MSG_CONNECT_REPLY) {
		dh_msg_connect_reply *r = (dh_msg_connect_reply *)&B; c.st = r->body.status; c.conn = r->conn.name; }
	drop_recv(rp); return c;
}
static conn_t dial(void) { return dial_port(newport(), 0); }
static void hangup(conn_t *c) { memset(&B, 0, sizeof B); post(c->conn, DH_MSG_DISCONNECT, 24, 0, 0); mach_port_deallocate(T, c->conn); if (c->cp) freeport(c->cp); *c = (conn_t){ 0 }; }

// What open() sees for an ordinary client and for one that asks for DH_OFFSCREEN.
static void t_flags(const char *what, uint32_t mode)
{
	for (uint32_t f = 0; f <= DH_OFFSCREEN; f += DH_OFFSCREEN) {
		char n[120]; conn_t c = dial_port(newport(), f); set_req(R1, R2); int st = rpc(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1);
		long got = st ? -1 : (long)(B.orep.body.conn_flags << 8 | B.orep.body.provider_mode); if (st < NONE) drop_rights();
		snprintf(n, sizeof n, "%s provider, client flags %u: effective flags and provider mode", what, f); expect(n, got, (long)((f || (mode & DH_MODE_OFFSCREEN) ? DH_OFFSCREEN : 0) << 8 | mode)); hangup(&c);
	}
}

static void t_basic(void)
{
	conn_t a = dial(), b = dial(); rebase();
	int bad = 0;
	set_req(R1, R2); expect("open: status and exact shape", rpc(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1), DH_OK);
	uint32_t h = B.orep.body.handle, id = B.orep.body.conn_id; expect("open: 19 send rights", rights(), 19); expect("open: a handle and a connection id", h && id, 1); drop_rights();
	set_req(R1, R2); rpc(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1); uint32_t h2 = B.orep.body.handle; bad += h2 == h || !h2 || B.orep.body.conn_id != id; drop_rights();
	set_req(R1, R2); rpc(b.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1); uint32_t hb = B.orep.body.handle; bad += !hb || B.orep.body.conn_id == id; drop_rights();
	expect("open: handles differ, the connection id is per connection", bad, 0);
	expect("control: status", ctl(a.conn, h, TK_ECHO, 99), DH_OK); expect("control: the kind's words", B.crep.body.value, 99);
	expect("control: the kind's error", ctl(a.conn, h, TK_FAIL, (uint32_t)DH_E_TOO_BIG), DH_E_TOO_BIG); expect("control: words are sent with an error too", B.crep.body.value, (uint32_t)DH_E_TOO_BIG);
	expect("control: rights, status and exact shape", ports(a.conn, h, 0, 0, 0), DH_OK); expect("control: 24 send rights", rights(), 24); expect("control: the last body word", B.prep.body.w[62], 63); drop_rights();
	expect("control: rights with an error", ports(a.conn, h, DH_E_FAULT, 0, 0), DH_E_FAULT); drop_rights();
	for (int i = 1; i < 4; i += 2) { // reply right 1 is a COPY_SEND, 3 a MOVE_SEND; other MOVE_SEND rights stand before and after both
		char n[120]; const char *w = i == 1 ? "a COPY_SEND" : "a MOVE_SEND"; int k = stat1("closes"), o = val("opens");
		snprintf(n, sizeof n, "control: %s right that does not exist: no rights, no words", w); int st = ports(a.conn, h, 0, TK_BAD + i, 0); expect(n, st == DH_E_PROVIDER ? rights() + (int)B.prep.body.w[4] : 5000 + st, 0); drop_rights();
		set_req(R1, R2); B.open.body.bad = TK_BAD + i; st = rpc(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1);
		snprintf(n, sizeof n, "open: %s right that does not exist: no rights, no handle", w); expect(n, st == DH_E_PROVIDER ? rights() + (int)(B.orep.body.handle | B.orep.body.conn_id) : 5000 + st, 0); drop_rights();
		snprintf(n, sizeof n, "open: %s right that does not exist: the channel is closed again", w); expect(n, wait_stat("closes", k + 1) - k == 1 && val("opens") - o == 1, 1);
	}
	int c0 = stat1("controls"), k0 = val("closes");
	expect("handle 0: control", ctl(a.conn, 0, TK_ECHO, 0), DH_E_HANDLE); expect("handle 0: destroy", destroy(a.conn, 0), DH_E_HANDLE);
	expect("foreign handle: control", ctl(a.conn, hb, TK_ECHO, 0), DH_E_HANDLE); expect("foreign handle: destroy", destroy(a.conn, hb), DH_E_HANDLE);
	expect("another kind's handle: control", ctl_b(a.conn, TK_BASE2, h, TK_ECHO, 0), DH_E_HANDLE);
	expect("refused handles never reach the kind", (stat1("controls") != c0) + (val("closes") != k0), 0);
	expect("destroy: status and exact shape", destroy(a.conn, h), DH_OK); expect("destroy: one close", stat1("closes") - k0, 1);
	expect("stale handle: control", ctl(a.conn, h, TK_ECHO, 0), DH_E_HANDLE); expect("stale handle: destroy", destroy(a.conn, h), DH_E_HANDLE);
	uint32_t h3 = open1(a.conn, 0); expect("stale handle: also after a new open", h3 == h ? 1 : ctl(a.conn, h, TK_ECHO, 0), DH_E_HANDLE);
	expect("the other channels still work", ctl(a.conn, h2, TK_ECHO, 0) || ctl(b.conn, hb, TK_ECHO, 0) || ctl(a.conn, h3, TK_ECHO, 0), 0);
	expect("dh_chan_closed before close() is ignored", ctl(a.conn, h2, TK_EARLY_CLOSED, 0) || ctl(a.conn, h2, TK_ECHO, 0), 0);
	bad = 0; for (int i = 0; i < rounds; i++) { uint32_t x = open1(a.conn, i % 2 ? TK_INLINE : 0); bad += !x || ports(a.conn, x, 0, 0, 0); drop_rights(); bad += destroy(a.conn, x) != 0; }
	destroy(a.conn, h2); destroy(a.conn, h3); destroy(b.conn, hb);
	expect("open, control and destroy, repeated: results, and back to the baseline", bad + back(2), 0);
	static uint32_t seen[256]; int ns = 0; bad = 0; // no handle comes back, on either connection
	for (int i = 0; i < 256; i++) { conn_t *k = i % 3 ? &a : &b; seen[ns++] = open1(k->conn, TK_INLINE); bad += destroy(k->conn, seen[ns - 1]) != 0; for (int j = 0; j < ns - 1; j++) bad += seen[j] == seen[ns - 1]; }
	expect("256 opens and destroys on two connections: no handle repeats", bad, 0);
	int o0 = stat1("opens"), f0 = val("closes"); uint32_t x = 1; bad = 0;
	set_req(R1, R2); B.open.body.fail = DH_E_UNSUPPORTED; expect("failed open: status and exact shape", rpc(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1), DH_E_UNSUPPORTED);
	expect("failed open: no handle, no words, no rights", (B.orep.body.handle || B.orep.body.pad) + rights(), 0); drop_rights();
	for (int i = 0; i < rounds; i++) bad += open_b(a.conn, 0, DH_E_PROVIDER, 40000, &x) != DH_E_PROVIDER || x;
	expect("failed open: not closed", (stat1("opens") != o0 + rounds + 1) + (val("closes") != f0), 0);
	expect("failed open, repeated: results, and back to the baseline", bad + back(2), 0);
	hangup(&a); hangup(&b);
}

static uint32_t provider_pidversion(void)
{
	mach_port_t rp = recv_right(); memset(&B, 0, sizeof B); uint32_t pv = 0;
	if (!post(svc, DH_MSG_PING, 24, 0, rp) && !mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof B, rp, 20000, 0))
		pv = ((const mach_msg_audit_trailer_t *)(B.b + B.h.msgh_size))->msgh_audit.val[7];
	drop_recv(rp); return pv;
}

int main(int argc, char **argv)
{
	if (argc < 4) return 2;
	const char *mode = argv[3]; logpath = argv[2]; if (argc > 4) rounds = atoi(argv[4]);
	int sigs[] = { SIGALRM, SIGTERM, SIGINT, SIGHUP, SIGABRT, SIGSEGV, SIGBUS, SIGPIPE }; for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) signal(sigs[i], on_kill);
	int fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644); dup2(fd, 2); close(fd); setvbuf(stdout, 0, _IONBF, 0);
	int prod = !strcmp(mode, "plain") || !strcmp(mode, "offscreen");
	if (machsrv_init(&S) || machsrv_declare(&S, prod ? "org.darlinghq.host" : "org.darlinghq.host.test") == MACH_PORT_NULL) return 2;
	char *plain[] = { argv[1], "--test", NULL }, *mem[] = { argv[1], "--test", "--test-mem-cap", "163840", "--test-conn-mem-cap", "100000", NULL }, *off[] = { argv[1], "--offscreen", NULL }, *bare[] = { argv[1], NULL };
	if (machsrv_spawn(&S, !strcmp(mode, "mem") ? mem : !strcmp(mode, "plain") ? bare : prod ? off : plain, &prov) || prov <= 0) { prov = 0; return 3; }
	for (int i = 0; i < 1100 && S.table[0].kind != MS_CHECKED_IN; i++) machsrv_step(&S, 10);
	svc = S.table[0].port; R1 = newport(); R2 = newport();
	uint32_t pv = provider_pidversion(); expect("the test provider is up", pv != 0 && stats(), 1);
	if (!pv) on_kill(0);
	for (int i = 0; i < 20 && strcmp(mode, "last"); i++) { conn_t c = dial(); destroy(c.conn, open1(c.conn, 0)); hangup(&c); } // warm-up
	if (!strcmp(mode, "core")) { t_flags("a --test", DH_MODE_TEST | DH_MODE_OFFSCREEN); t_basic(); }
	else if (!strcmp(mode, "plain")) t_flags("a plain", 0); else if (!strcmp(mode, "offscreen")) t_flags("an --offscreen", DH_MODE_OFFSCREEN); else return on_kill(0), 2;
	if (prov > 0) { int st = 0, alive = waitpid(prov, &st, WNOHANG) == 0; if (alive) { kill(prov, SIGKILL); waitpid(prov, &st, 0); } prov = 0; expect("the provider lived through everything", alive, 1); }
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
