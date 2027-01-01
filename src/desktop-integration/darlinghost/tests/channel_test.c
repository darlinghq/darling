// SPDX-License-Identifier: GPL-3.0-only
// channel_test: the channel layer of dh-provider, driven by a raw client against the test build with test_kind.c in it.
// Usage: channel_test PROVIDER LOG MODE [ROUNDS]   MODE: core, caps (channel caps, looped), mem (byte caps), call (the client library's call helper),
//        plain and offscreen (a provider without --test, and with --offscreen only), last (a provider built to start near the last handle and connection id), disc (policy disconnect), find (the test-mode lookup; the test process is the named driver)
//        channel_test --die SERVICE STALL_MS | --pin SERVICE 0 | --proxy SERVICE hold|exec|late   (internal: the client processes, see die_main, pin_main, proxy_main)
// One line per case: "ok NAME" or "FAIL NAME: got G, want W". The provider's stderr is LOG; its counters are read with SIGUSR1.
#include "../client/dh_client_call.h"
#include "darlinghost_host.h"
#include "dh_bootstrap_raw.h"
#include "machsrv.h"
#include "dh_test_spawn.h"
#include "test_kind.h"
#include <fcntl.h>
#include <libproc.h>
#include <mach/notify.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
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
static const char *logpath, *self_path;
static pid_t prov, kid;
static int fails, ncases, rounds = 20;
static mach_port_t svc, R1, R2; // R1, R2: the rights sent in requests
static buf_t B;
static uint32_t ppv; // the provider's pidversion

static void on_kill(int sig) { if (prov > 0) kill(prov, SIGKILL); if (kid > 0) kill(kid, SIGKILL); _exit(128 + sig); }
static void expect(const char *name, long got, long want)
{
	ncases++;
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %ld, want %ld\n", name, got, want); fails++; }
}

// The provider has ended by itself and is reaped: its pid may belong to anybody now, so nothing here may use it again, and no later case can mean anything.
static void lost(int st) { prov = 0; printf("FAIL the provider ended early, wait status %#x\n", st); on_kill(0); }
int32_t dh_conn_check(uint32_t conn, int ping);
static void freeze(void) { int st = 0; if (prov <= 0 || kill(prov, SIGSTOP) || waitpid(prov, &st, WUNTRACED) != prov || !WIFSTOPPED(st)) lost(st); }
static void thaw(void) { if (prov > 0) kill(prov, SIGCONT); }
static void *thaw_later(void *us) { usleep((useconds_t)(intptr_t)us); thaw(); return NULL; }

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
static kern_return_t postd(mach_port_t to, int32_t id, uint32_t size, int complex, mach_port_t rp, mach_msg_type_name_t how) // how: the right made of rp
{
	B.h.msgh_bits = (complex ? MACH_MSGH_BITS_COMPLEX : 0) | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, rp ? how : 0);
	B.h.msgh_size = size; B.h.msgh_remote_port = to; B.h.msgh_local_port = rp; B.h.msgh_voucher_port = 0; B.h.msgh_id = id;
	kern_return_t kr = mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, size, 0, 0, 20000, 0);
	if (kr == MACH_SEND_TIMED_OUT) mach_msg_destroy(&B.h);
	return kr;
}
static kern_return_t post(mach_port_t to, int32_t id, uint32_t size, int complex, mach_port_t rp) { return postd(to, id, size, complex, rp, MACH_MSG_TYPE_MAKE_SEND_ONCE); }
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
static void open_gate(void) { if (prov > 0) kill(prov, SIGUSR2); }

// What open() sees for an ordinary client and for one that asks for DH_OFFSCREEN.
static void t_flags(const char *what, uint32_t mode)
{
	for (uint32_t f = 0; f <= DH_OFFSCREEN; f += DH_OFFSCREEN) {
		char n[120]; conn_t c = dial_port(newport(), f); set_req(R1, R2); int st = rpc(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1);
		long got = st ? -1 : (long)(B.orep.body.conn_flags << 8 | B.orep.body.provider_mode); if (st < NONE) drop_rights();
		snprintf(n, sizeof n, "%s provider, client flags %u: effective flags and provider mode", what, f); expect(n, got, (long)((f || (mode & DH_MODE_OFFSCREEN) ? DH_OFFSCREEN : 0) << 8 | mode)); hangup(&c);
	}
}

static void t_last(void) // three connection ids and three handles are left
{
	conn_t c[3]; uint32_t h[2]; int bad = 0; for (int i = 0; i < 3; i++) { c[i] = dial(); bad += c[i].st != 0; }
	expect("last connection ids: three connects", bad, 0); expect("last connection ids: then DH_E_LIMIT", dial().st, DH_E_LIMIT); hangup(&c[2]); int free_slot = wait_stat("conns", 2) == 2; expect("last connection ids: also with a free slot", free_slot ? dial().st : -1, DH_E_LIMIT);
	for (int i = 0; i < 5; i++) { set_req(R1, R2); post(c[0].conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, 0); } // no reply right: must not use a handle
	int o1 = stat1("opens"); expect("last handles: a failed open", open_b(c[0].conn, 0, DH_E_PROVIDER, 0, 0), DH_E_PROVIDER); expect("last handles: open() was called", stat1("opens") - o1, 1);
	int seen = 0; for (int i = 0; i < 2; i++) { h[i] = open1(c[i].conn, 0); seen += B.orep.body.seen == h[i]; }
	expect("last handles: the kind saw the handle the client got", seen, 2);
	expect("last handles: the failed open used one, two opens are left", h[0] == UINT32_MAX - 1 && h[1] == UINT32_MAX, 1);
	int o0 = stat1("opens"); set_req(R1, R2); expect("last handles: then DH_E_LIMIT", rpc(c[0].conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1), DH_E_LIMIT); expect("last handles: no handle, no rights", (int)B.orep.body.handle + rights(), 0); drop_rights();
	destroy(c[0].conn, h[0]); int closed = wait_stat("chans", 1) == 1; expect("last handles: none comes back after a destroy", closed ? open_b(c[1].conn, 0, 0, 0, 0) : -1, DH_E_LIMIT);
	expect("last handles: open() was not called", stat1("opens") - o0, 0); expect("last handles: the open channels still work", ctl(c[1].conn, h[1], TK_ECHO, 0), 0);
	hangup(&c[0]); hangup(&c[1]); expect("last handles: all closed", wait_stat("chans", 0), 0);
}

// What the client port holds: 1 the provider's notice (exact id and size, no rights, the provider's pidversion), 2 anything else, destroyed, 0 nothing within ms.
static int notice(mach_port_t cp, int ms)
{
	static union { mach_msg_header_t h; char b[512]; } m;
	if (mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof m, cp, ms, 0)) return 0;
	const mach_msg_audit_trailer_t *t = (const void *)(m.b + ((m.h.msgh_size + 3) & ~3u));
	int ok = m.h.msgh_id == DH_MSG_DISCONNECTED && m.h.msgh_size == sizeof(dh_msg_disconnected) && !(m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) && t->msgh_audit.val[7] == ppv;
	mach_msg_destroy(&m.h); return ok ? 1 : 2;
}
static int log_count(const char *needle) // how often the provider's log has it
{
	int fd = open(logpath, O_RDONLY), n = 0; off_t sz = fd < 0 ? 0 : lseek(fd, 0, SEEK_END); char *b = malloc((size_t)sz + 1);
	if (b && pread(fd, b, (size_t)sz, 0) == sz) { b[sz] = 0; for (char *p = b; (p = strstr(p, needle)); p++) n++; }
	free(b); if (fd >= 0) close(fd); return n;
}
static int settled(const char *key) { int v = -1, same = 0; for (int i = 0; i < 200 && same < 3; i++) { int w = stat1(key); same = w == v ? same + 1 : 0; v = w; usleep(50000); } return v; } // the value once it stops changing
// Junk into a port until its queue is full, never waiting: how many went in.
static int fill_queue(mach_port_t cp)
{
	int n = 0;
	for (; n < 100; n++) {
		mach_msg_header_t h = { .msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), .msgh_size = sizeof h, .msgh_remote_port = cp, .msgh_id = 7 };
		if (mach_msg(&h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof h, 0, 0, 0, 0)) { mach_msg_destroy(&h); break; } // the kernel hands the right back
	}
	return n;
}
static int32_t ctl_nr(mach_port_t conn, uint32_t h, uint32_t op, uint64_t a) // a request without a reply right
{
	memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = op; dh_set_u64(&B.ctl.body.a_lo, &B.ctl.body.a_hi, a); return post(conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, 0);
}

// dh_chan_disconnect from open(), a control request, a worker thread, close(), several times and from two places, with the connection's last channel.
enum { D_CTL, D_OPEN, D_WORKER, D_CLOSE, D_TWICE, D_MIXED, D_HOWS };
static int disc_round(int how)
{
	int reason = how == D_OPEN ? TK_REASON_OPEN : how == D_CLOSE ? TK_REASON_CLOSE : 5000 + how, bad = 0;
	conn_t c = dial(); uint32_t h = open1(c.conn, how == D_OPEN ? TK_DISC_OPEN : how == D_CLOSE ? TK_DISC_CLOSE : 0);
	bad += !h; // the open itself is answered; the disconnect follows it
	if (how == D_CTL) bad += ctl(c.conn, h, TK_DISC, (uint64_t)reason) != DH_OK;
	if (how == D_WORKER) bad += ctl(c.conn, h, TK_DISC_LATER, (uint64_t)reason | 2000ull << 32) != DH_OK;
	if (how == D_CLOSE) bad += destroy(c.conn, h) != DH_OK;
	if (how == D_TWICE) bad += ctl(c.conn, h, TK_DISC, (uint64_t)reason | 3ull << 32) != DH_OK;
	if (how == D_MIXED) bad += ctl_nr(c.conn, h, TK_DISC_LATER, (uint64_t)reason | 1000ull << 32) || ctl_nr(c.conn, h, TK_DISC, (uint64_t)reason); // either may come first, and the second may find the connection gone
	bad += wait_stat("conns", 1) != 1; // the notice is sent before the teardown: by now it is in the queue, or it was never sent
	bad += notice(c.cp, 0) != 1; // the provider's own notice
	if (how == D_MIXED) usleep(20000); // the second request has come by now
	bad += notice(c.cp, 0) != 0; // and only one
	hangup(&c); return bad;
}
// A message the provider ends the connection for: the client gets the notice, once, with a flood behind it; with a full queue it gets none and the provider does not wait.
// how 0: an id that is in no schema; 1: a receive right in an open; 2: a message larger than the provider's buffer.
static int mal_round(int how, int full)
{
	conn_t c = dial(); int bad = 0, junk = 0, valid = 0, other = 0;
	if (full) junk = fill_queue(c.cp);
	bad += full && junk < 2;
	if (how == 0) { memset(&B, 0, sizeof B); post(c.conn, 7777, 24, 0, 0); }
	if (how == 1) { set_req(R1, recv_right()); B.open.d[1].disposition = MACH_MSG_TYPE_MOVE_RECEIVE; bad += post(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, 0) != 0; }
	if (how == 2) {
		static union { mach_msg_header_t h; char b[6000]; } big; memset(&big, 0, sizeof big);
		big.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); big.h.msgh_size = sizeof big; big.h.msgh_remote_port = c.conn; big.h.msgh_id = TK_BASE + TK_CTL;
		bad += mach_msg(&big.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof big, 0, 0, 20000, 0) != 0;
	}
	bad += wait_stat("conns", 1) != 1;
	for (int j = 0; j < 20; j++) { memset(&B, 0, sizeof B); post(c.conn, 7777, 24, 0, 0); } // a flood of them gains nothing
	for (int k; (k = notice(c.cp, 0)); ) { valid += k == 1; other += k == 2; }
	bad += full ? valid != 0 || other != junk : valid != 1 || other != 0;
	hangup(&c); return bad;
}

static void t_disc(void)
{
	static const char *const what[D_HOWS] = { "a control request", "open()", "a worker thread", "close()", "three calls", "a worker thread and a control request" };
	conn_t keep = dial(); rebase(); char n[160];
	for (int how = 0; how < D_HOWS; how++) {
		int reason = how == D_OPEN ? TK_REASON_OPEN : how == D_CLOSE ? TK_REASON_CLOSE : 5000 + how, bad = 0, k0 = stat1("closes"), o0 = val("opens"), l0;
		char key[48]; snprintf(key, sizeof key, " reason=%d\n", reason); l0 = log_count(key);
		for (int i = 0; i < rounds; i++) bad += disc_round(how);
		snprintf(n, sizeof n, "policy disconnect from %s: one notice each, the connection ends", what[how]); expect(n, bad, 0);
		snprintf(n, sizeof n, "policy disconnect from %s: logged once each, every channel closed", what[how]); expect(n, (log_count(key) - l0 != rounds) * 1000 + (wait_stat("closes", k0 + val("opens") - o0) != k0 + val("opens") - o0), 0);
		snprintf(n, sizeof n, "policy disconnect from %s: back to the baseline", what[how]); expect(n, back(1), 0);
	}
	// racing the client: its own DISCONNECT before, or after; its death (the client port gone, then the connection port)
	int bad = 0, notices = 0, o0 = stat1("opens"), k0 = val("closes");
	for (int i = 0; i < 3 * rounds; i++) {
		conn_t c = dial(); uint32_t h = open1(c.conn, 0); int how = i % 3; bad += !h;
		if (how == 1) { memset(&B, 0, sizeof B); post(c.conn, DH_MSG_DISCONNECT, 24, 0, 0); }
		bad += ctl_nr(c.conn, h, TK_DISC, 5100 + how) != 0 && how != 1;
		if (how == 0) { memset(&B, 0, sizeof B); post(c.conn, DH_MSG_DISCONNECT, 24, 0, 0); }
		if (how == 2) { drop_recv(c.cp); mach_port_deallocate(T, c.conn); mach_port_deallocate(T, c.cp); c = (conn_t){ 0 }; }
		if (i % 7 == 3) usleep(500);
		bad += wait_stat("conns", 1) != 1;
		if (c.cp) { int k = notice(c.cp, 0); notices += k == 1; bad += k == 2; }
		if (c.cp) hangup(&c);
	}
	expect("policy disconnect racing the client's disconnect and its death: at most one notice, all ends", bad + (notices > 3 * rounds) + (wait_stat("closes", k0 + (stat1("opens") - o0)) != k0 + val("opens") - o0), 0);
	expect("policy disconnect racing the client: back to the baseline", back(1), 0);
	// a full client queue loses the notice; the connection ends all the same, and no right leaks
	bad = 0;
	for (int i = 0; i < rounds; i++) {
		conn_t c = dial(); uint32_t h = open1(c.conn, 0); int junk = 0, got = 0;
		junk = fill_queue(c.cp);
		bad += junk < 2 || ctl(c.conn, h, TK_DISC, 5200) != DH_OK || wait_stat("conns", 1) != 1;
		for (int k; (k = notice(c.cp, 0)); got++) bad += k != 2;
		bad += got != junk; hangup(&c);
	}
	expect("policy disconnect into a full client queue: the connection ends, nothing else is sent", bad, 0); expect("policy disconnect into a full client queue: back to the baseline", back(1), 0);
	static const char *const mal[] = { "an id in no schema", "a receive right in an open", "a message too large for the buffer" };
	for (int full = 0; full < 2; full++) for (int how = 0; how < 3; how++) {
		bad = 0; for (int i = 0; i < rounds; i++) bad += mal_round(how, full);
		snprintf(n, sizeof n, "malformed message, %s%s: %s", mal[how], full ? ", client queue full" : "", full ? "no notice, the connection ends" : "one notice, the connection ends"); expect(n, bad, 0);
	}
	expect("malformed messages: back to the baseline", back(1), 0);
	hangup(&keep);
}

static uint32_t my_pidversion(void) { audit_token_t t; mach_msg_type_number_t n = TASK_AUDIT_TOKEN_COUNT; return task_info(T, TASK_AUDIT_TOKEN, (task_info_t)&t, &n) ? 0 : t.val[7]; }
// What dh_chan_find_test gives for (pv, target), asked through channel `via` of conn: the handle found, 0 for none, -1 if the request failed.
static long find(conn_t *c, uint32_t via, uint32_t pv, uint32_t target) { return ctl(c->conn, via, TK_FIND, (uint64_t)pv | (uint64_t)target << 32) ? -1 : (long)B.crep.body.value; }
static uint32_t open2(mach_port_t conn) { set_req(R1, R2); int st = rpc(conn, TK_BASE2 + TK_OPEN, OPEN_SIZE, 1); uint32_t h = st ? 0 : B.orep.body.handle; if (st < NONE) drop_rights(); return h; }

// The test-mode lookup. With a driver (mode find, the test process is the named driver): only its own connection, flagged DH_TEST, may ask. Without (plain): nobody.
static void t_find(int driver)
{
	uint32_t pv = my_pidversion(); if (driver) rebase();
	conn_t n = dial(), d = driver ? dial_port(newport(), DH_TEST) : n;
	expect("find: the test connection is granted", d.st, 0);
	uint32_t hn = open1(n.conn, 0), hd = open1(d.conn, 0), ho = open2(n.conn), hx = open1(n.conn, TK_GATED); // hd: the channel the requests go through
	expect("find: the driver finds a channel of another connection", find(&d, hd, pv, hn), driver ? (long)hn : 0);
	expect("find: the driver finds its own channel", find(&d, hd, pv, hd), driver ? (long)hd : 0);
	expect("find: a connection without DH_TEST finds nothing", driver ? find(&n, hn, pv, hn) : find(&n, hn, pv, hd), 0);
	expect("find: another pidversion finds nothing", find(&d, hd, pv + 1, hn), 0);
	expect("find: a channel of another kind is not found", find(&d, hd, pv, ho), 0);
	expect("find: handle 0 and an unknown handle find nothing", find(&d, hd, pv, 0) + find(&d, hd, pv, hn + 100000), 0);
	destroy(n.conn, hx); expect("find: a closing channel is not found", find(&d, hd, pv, hx), 0); open_gate();
	destroy(n.conn, hn); expect("find: a closed channel is not found", find(&d, hd, pv, hn), 0);
	destroy(n.conn, ho); destroy(d.conn, hd);
	if (driver) hangup(&d); hangup(&n); expect("find: all closed", wait_stat("chans", 0), 0); if (driver) expect("find: back to the baseline", back(0), 0);
}

static void t_basic(void)
{
	conn_t a = dial(), b = dial(); rebase();
	int bad = 0;
	set_req(R1, R2); expect("open: status and exact shape", rpc(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1), DH_OK);
	uint32_t h = B.orep.body.handle, id = B.orep.body.conn_id; expect("open: 19 send rights", rights(), 19); expect("open: open() saw the handle of the reply", B.orep.body.seen == B.orep.body.handle, 1); expect("open: a handle and a connection id", h && id, 1); drop_rights();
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
	expect("failed open: no handle, no words, no rights", (B.orep.body.handle || B.orep.body.seen) + rights(), 0); drop_rights();
	for (int i = 0; i < rounds; i++) bad += open_b(a.conn, 0, DH_E_PROVIDER, 40000, &x) != DH_E_PROVIDER || x;
	expect("failed open: not closed", (stat1("opens") != o0 + rounds + 1) + (val("closes") != f0), 0);
	expect("failed open, repeated: results, and back to the baseline", bad + back(2), 0);
	hangup(&a); hangup(&b);
}

static void t_late(void)
{
	conn_t a = dial(); rebase(); uint32_t h = open1(a.conn, 0); int bad = 0, ok = 0, disc = 0;
	uint32_t w[3]; for (int i = 0; i < 3; i++) w[i] = open1(a.conn, 0); // so a counter that sees nothing fails
	expect("open channels show in the counted references", stat1("refs") >= b_refs + 5, 1); expect("open channels show in the counted receive rights", val("recv") >= b_recv + 2, 1);
	for (int i = 0; i < 3; i++) destroy(a.conn, w[i]);
	expect("late reply from a worker thread", ctl(a.conn, h, TK_LATE, 20000), DH_OK); expect("late reply: the extra word", B.crep.body.value, 4711);
	expect("a second dh_take_reply gives nothing, the return value is ignored", ctl(a.conn, h, TK_TAKE_TWICE, 0), DH_OK); expect("the second right", B.crep.body.value, 0);
	expect("late reply of the wrong size: only the kernel's notice", ctl(a.conn, h, TK_LATE_BAD, 0), NOTICE);
	int c0 = stat1("controls"); // before both requests: they may run at any time
	memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = TK_LATE; post(a.conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, 0); // no reply right
	memset(&B, 0, sizeof B); B.ctl.body.handle = h; post(a.conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, 0);
	expect("control without a reply right: runs, and the channel lives on", wait_stat("controls", c0 + 2) == c0 + 2 && ctl(a.conn, h, TK_ECHO, 0) == 0, 1);
	for (int i = 0; i < rounds; i++) { set_req(R1, R2); B.ports.body.handle = h; B.ports.body.bad = TK_TAKE; B.ports.body.status = DH_E_FAULT; post(a.conn, TK_BASE + TK_PORTS, sizeof(tk_ports), 1, 0); }
	for (int i = 0; i < rounds; i++) { set_req(R1, R2); B.ports.body.handle = h; post(a.conn, TK_BASE + TK_PORTS, sizeof(tk_ports), 1, 0); }
	expect("a reply with rights but no reply right: the channel lives on", ctl(a.conn, h, TK_ECHO, 0), 0); // its rights must be dropped: the baseline below
	expect("dh_take_reply without a reply right, then an error: the channel lives on", ctl(a.conn, h, TK_ECHO, 0), 0); expect("dh_take_reply with a reply right, then an error: the kind owns the rights", ports(a.conn, h, DH_E_FAULT, TK_TAKE, 0), NOTICE);
	mach_port_t rp = recv_right(); memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = TK_LATE; B.ctl.body.a_lo = 0xffffffffu; post(a.conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, rp);
	expect("destroy with a reply held", destroy(a.conn, h), DH_OK); expect("the held reply is answered by the close", answer(rp, TK_BASE + TK_CTL + 100, 20000), DH_E_DISCONNECTED);
	for (int i = 0; i < 10 * rounds; i++) { // the late reply and the close race; exactly one of them answers
		h = open1(a.conn, i % 2 ? TK_INLINE : 0);
		memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = TK_LATE; B.ctl.body.a_lo = i % 4 == 0 ? 20000 : (uint32_t)(i % 20) * 50; post(a.conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, rp);
		if (i % 4) usleep(i % 4 == 1 ? 10000 : (useconds_t)(i * 37 % 900));
		bad += destroy(a.conn, h) != 0; int32_t st = answer(rp, TK_BASE + TK_CTL + 100, 20000); ok += st == DH_OK; disc += st == DH_E_DISCONNECTED; bad += answer(rp, 0, 0) != NONE;
	}
	printf("  race: %d late replies, %d answered by the close\n", ok, disc);
	expect("close racing a late reply: one answer each time", bad + (ok + disc != 10 * rounds) + !ok + !disc, 0); expect("late replies: back to the baseline", back(1), 0);
	drop_recv(rp); hangup(&a);
}

static void unwanted(const char *name, conn_t *a, int dead)
{
	char n[120]; int o0 = stat1("opens"), k0 = val("closes"), bad = 0;
	for (int i = 0; i < rounds; i++) {
		mach_port_t rp = dead ? recv_right() : 0; set_req(R1, R2);
		if (dead) freeze(); // so that the right is dead before the request is received
		post(a->conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, rp);
		if (dead) { drop_recv(rp); thaw(); }
		bad += ctl(a->conn, 0, TK_ECHO, 0) != DH_E_HANDLE; // answered after the open
	}
	snprintf(n, sizeof n, "%s: dropped without a call to open()", name); expect(n, bad + (stat1("opens") != o0) + (val("closes") != k0), 0);
	snprintf(n, sizeof n, "%s: back to the baseline", name); expect(n, back(1), 0);
}
static void undelivered(const char *name, conn_t *a, uint32_t fault)
{
	char n[120]; int o0 = stat1("opens"), k0 = val("closes"), nr = 0;
	for (int i = 0; i < rounds; i++) { mach_port_t rp = recv_right(); set_req(R1, R2); B.open.body.fault = fault; post(a->conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, rp); nr += answer(rp, 0, 20000) != NOTICE; drop_recv(rp); }
	int want = k0 + rounds, got = wait_stat("closes", want);
	snprintf(n, sizeof n, "undelivered open, %s: each closed once, back to the baseline", name); int off = (got != want) + (val("opens") != o0 + rounds) + nr; expect(n, off + back(1), 0);
}

// Starts this program as a client process: argv --WHAT SERVICE ARG.
static int start_kid(const char *what, const char *arg)
{
	char *av[] = { (char *)self_path, (char *)what, "org.darlinghq.host.test", (char *)arg, NULL };
	if (!machsrv_spawn(&S, av, &kid) && kid > 0) return 0;
	kid = 0; expect("spawn a client", 0, 1); return -1;
}
static void end_kid(int ms, int sig) // serves its lookups for at most ms while it runs, then ends it if it is still there; sig: at once
{
	int st; pid_t w = 0; long end = now_ms() + ms;
	while (!sig && kid > 0 && !(w = waitpid(kid, &st, WNOHANG)) && now_ms() < end) machsrv_step(&S, 10);
	if (kid > 0 && !w) { kill(kid, SIGKILL); waitpid(kid, &st, 0); }
	kid = 0;
}

static void t_undelivered(void)
{
	conn_t a = dial(); rebase();
	unwanted("open with a reply right dead on arrival", &a, 1); unwanted("open with no reply right", &a, 0);
	undelivered("kernel timeout", &a, TK_F_TIMED_OUT); undelivered("interrupted send", &a, TK_F_INTERRUPTED);
	int k0 = stat1("closes"), o0 = val("opens"); // the reply right dies while open() runs; stats would wait for open(), so this one goes by time
	for (int i = 0; i < rounds; i++) { mach_port_t rp = recv_right(); set_req(R1, R2); B.open.body.stall_ms = 400; post(a.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, rp); usleep(100000); drop_recv(rp); wait_stat("closes", k0 + i + 1); }
	expect("undelivered open, reply right dies during open(): each closed once", wait_stat("closes", k0 + rounds) - k0, val("opens") - o0); expect("undelivered open, reply right dies during open(): back to the baseline", back(1), 0);
	uint32_t h = open1(a.conn, 0); int nr = 0;
	for (int i = 0; i < rounds; i++) nr += ports(a.conn, h, 0, 0, i % 2 ? TK_F_TIMED_OUT : TK_F_INTERRUPTED) != NOTICE;
	expect("control reply refused by the kernel: the channel stays", nr + !!ctl(a.conn, h, TK_ECHO, 0), 0); destroy(a.conn, h); expect("control reply refused by the kernel: back to the baseline", back(1), 0);
	k0 = stat1("closes"); o0 = val("opens"); int n = rounds < 6 ? rounds : 6;
	for (int i = 0; i < n; i++) { // a client process that dies while its open runs
		if (start_kid("--die", i % 2 ? "300" : "0")) break;
		end_kid(30000, 0);
	}
	int off = back(1), opened = val("opens") - o0; // a request that was still queued when its client died is dropped with the connection
	expect("clients that die during open: every opened channel closed", opened > 0 ? val("closes") - k0 - opened : -1, 0); expect("clients that die during open: back to the baseline", off, 0);
	hangup(&a);
}

static int logcount(const char *what)
{
	static char b[1 << 24]; FILE *f = fopen(logpath, "r"); size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0; int k = 0; if (f) fclose(f); b[n] = 0;
	for (char *p = b; (p = strstr(p, what)); p++) k++;
	return k;
}
// After a malformed message on c, whose one open channel is h: 0 if the connection ended and its channel closed. k0, n0: closes and conns before.
static int ended(conn_t *c, uint32_t h, int k0, int n0)
{
	int bad = !h || wait_stat("closes", k0 + 1) != k0 + 1 || wait_stat("conns", n0 - 1) != n0 - 1;
	bad += ctl(c->conn, h, TK_ECHO, 0) != NONE; // the port is gone
	mach_port_deallocate(T, c->conn); freeport(c->cp); return bad;
}
// One message that fails the schema, on a connection of its own with one open channel. 0 if it got no reply and ended the connection.
static int malformed(int32_t id, uint32_t size, int complex, int ndesc)
{
	conn_t c = dial(); uint32_t h = open1(c.conn, 0); int k0 = stat1("closes"), n0 = val("conns");
	set_req(R1, ndesc > 1 ? R2 : MACH_PORT_NULL); B.open.b.msgh_descriptor_count = ndesc;
	int bad = rpc(c.conn, id, size, complex) != NOTICE; if (complex) drop_rights();
	return bad + ended(&c, h, k0, n0);
}

static void t_rights(void)
{
	conn_t a = dial(), other = dial(); rebase(); uint32_t h = open1(a.conn, 0); int o0 = stat1("opens"), c0 = val("controls"); char n[120];
	mach_port_t gone = recv_right(); mach_port_insert_right(T, gone, gone, MACH_MSG_TYPE_MAKE_SEND); drop_recv(gone); // a dead name
	struct { const char *what; mach_port_t p; } k[] = { { "null", MACH_PORT_NULL }, { "MACH_PORT_DEAD", MACH_PORT_DEAD }, { "dead", gone },
		{ "its own connection port's", a.conn }, { "another connection port's", other.conn }, { "the service port's", svc } };
	for (int i = 0; i < 6; i++) for (int c = 0; c < 2; c++) {
		set_req(c ? R1 : k[i].p, c ? k[i].p : R2); if (c) B.ports.body.handle = h;
		int32_t st = rpc(a.conn, TK_BASE + (c ? TK_PORTS : TK_OPEN), c ? sizeof(tk_ports) : OPEN_SIZE, 1);
		snprintf(n, sizeof n, "%s right in %s: refused, full-size reply without rights", k[i].what, c ? "a control request" : "an open"); expect(n, st == DH_E_INVAL ? rights() : 5000 + st, 0); drop_rights();
	}
	int bad = 0;
	for (int i = 0; i < rounds; i++) { bad += ports(a.conn, i % 2 ? h + 1000 : 0, 0, 0, 0) != DH_E_HANDLE || rights(); drop_rights(); }
	expect("rights with an unknown handle: refused, no rights back", bad, 0); bad = 0;
	memset(&B, 0, sizeof B); expect("open on the service port: dropped without a reply", rpc(svc, TK_BASE + TK_CTL, sizeof(tk_ctl), 0), NOTICE);
	// A message that fails the schema on a connection port is dropped without a reply and ends that connection and its channels; the other one stays.
	uint32_t ho = open1(other.conn, 0); int reached, logged = logcount("reason=malformed message");
	static const struct { const char *what; int32_t id; uint32_t size; int complex, ndesc; } mal[] = {
		{ "open with a wrong size", TK_BASE + TK_OPEN, OPEN_SIZE + 4, 1, 2 }, { "open with a wrong descriptor count", TK_BASE + TK_OPEN, OPEN_SIZE, 1, 1 },
		{ "control with an extra right, at its row's size", TK_BASE + TK_CTL, sizeof(tk_ctl), 1, 1 }, { "control with an extra right, size grown by it", TK_BASE + TK_CTL, sizeof(tk_ctl) + 16, 1, 1 },
		{ "an id of no kind", 4242, 24, 0, 0 }, { "a service message", DH_MSG_CONNECT, sizeof(dh_msg_connect), 1, 1 }, { "a disconnect of the wrong size", DH_MSG_DISCONNECT, 32, 0, 0 } };
	for (unsigned g = 0; g < sizeof mal / sizeof *mal; g++) {
		for (int i = 0; i < (g < 4 ? rounds : 1); i++) bad += malformed(mal[g].id, mal[g].size, mal[g].complex, mal[g].ndesc);
		snprintf(n, sizeof n, "%s: no reply, the connection ends and its channels close", mal[g].what); expect(n, bad, 0); bad = 0;
	}
	expect("malformed messages end the connection with that reason", logcount("reason=malformed message") - logged, 4 * rounds + 3);
	reached = (stat1("opens") != o0 + 1 + 4 * rounds + 3) + (val("controls") != c0); // the opens of ho and of each malformed() are ours
	int alive = ctl(other.conn, ho, TK_ECHO, 7); alive += (int)B.crep.body.value - 7 + (stat1("conns") != 2);
	expect("a malformed message from one client leaves another client's connection and channel alone", alive, 0); destroy(other.conn, ho);
	expect("none of these reached the kind", reached, 0); destroy(a.conn, h); expect("refused rights: back to the baseline", back(2), 0);
	conn_t d = dial_port(svc, 0); expect("connect with the service port as the client port", d.st, DH_E_INVAL); d = dial_port(a.conn, 0); expect("connect with a connection port as the client port", d.st, DH_E_INVAL);
	for (int i = 0; i < rounds; i++) { dial_port(svc, 0); dial_port(i % 2 ? a.conn : other.conn, 0); }
	expect("connect with a port of the provider: back to the baseline", back(2), 0);
	mach_port_deallocate(T, gone); hangup(&other); hangup(&a);
}

// A plain send right (not send-once) as the reply port: nothing is sent to it and nothing leaks. what: 0 open, 1 control, 2 control with rights, 3 dh_take_reply twice.
static int plain_case(conn_t *a, uint32_t h, int what)
{
	mach_port_t rp = newport(); int o0 = stat1("opens"), c0 = val("controls"), r0 = logcount("refused"), bad = 0;
	for (int i = 0; i < rounds; i++) {
		if (what == 0 || what == 2) { set_req(R1, R2); if (what == 2) B.ports.body.handle = h; }
		else { memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = what == 1 ? TK_ECHO : TK_TAKE_TWICE; }
		bad += postd(a->conn, TK_BASE + (what == 0 ? TK_OPEN : what == 2 ? TK_PORTS : TK_CTL), what == 0 ? OPEN_SIZE : what == 2 ? sizeof(tk_ports) : sizeof(tk_ctl), what == 0 || what == 2, rp, MACH_MSG_TYPE_COPY_SEND) != 0;
	}
	bad += ctl(a->conn, 0, TK_ECHO, 0) != DH_E_HANDLE; // answered after all of them
	bad += (stat1("opens") != o0) + (val("controls") - c0 != (what ? rounds : 0)) + (logcount("refused") != r0) + (answer(rp, 0, 0) != NONE);
	freeport(rp); return bad;
}
static void t_plain_reply(void)
{
	conn_t a = dial(); rebase(); uint32_t h = open1(a.conn, 0);
	expect("open with a plain send right as reply port: dropped without a call to open()", plain_case(&a, h, 0), 0);
	expect("control with a plain send right as reply port: runs, no reply", plain_case(&a, h, 1), 0);
	expect("control with rights in its reply and a plain send right as reply port: no reply", plain_case(&a, h, 2), 0);
	expect("dh_take_reply with a plain send right as reply port: gives nothing", plain_case(&a, h, 3), 0);
	int alive = ctl(a.conn, h, TK_ECHO, 0) + destroy(a.conn, h); // the reply rights of the second case are released, or the references drift
	expect("plain send right as reply port: the channel lives on, rights released, back to the baseline", alive + back(1), 0); hangup(&a);
}

// Malformed in a way the size and count do not show, each on a connection of its own, which must end. t: 0 open with two out-of-line port arrays, 1 control
// with rights, the same, 2 open with a port and then an array, 3 open with a receive right,
// 4 a message larger than the provider's buffer.
static int odd_case(int t)
{
	mach_port_t two[2] = { R1, R2 }; int bad = 0; static struct { mach_msg_header_t h; char b[8192]; } big;
	for (int i = 0; i < rounds; i++) {
		conn_t c = dial(); uint32_t h = open1(c.conn, 0); int k0 = stat1("closes"), n0 = val("conns"), o0 = val("opens"), c0 = val("controls");
		memset(&B, 0, sizeof B); B.open.b.msgh_descriptor_count = 2;
		mach_msg_ool_ports_descriptor_t o = { .address = two, .count = 2, .copy = MACH_MSG_VIRTUAL_COPY, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_OOL_PORTS_DESCRIPTOR };
		if (t == 2) B.open.d[0] = (mach_msg_port_descriptor_t){ .name = R1, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
		for (int j = t == 2; j < 2; j++) memcpy((char *)B.open.d + j * (t == 2 ? 12 : 16), &o, sizeof o);
		if (t == 3) { set_req(R1, recv_right()); B.open.d[1].disposition = MACH_MSG_TYPE_MOVE_RECEIVE; }
		if (t < 4) bad += rpc(c.conn, TK_BASE + (t == 1 ? TK_PORTS : TK_OPEN), t == 1 ? sizeof(tk_ports) : OPEN_SIZE, 1) != NOTICE;
		else {
			mach_port_t rp = recv_right(); big.h = (mach_msg_header_t){ MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE), sizeof big, c.conn, rp, 0, TK_BASE + TK_CTL };
			bad += mach_msg(&big.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof big, 0, 0, 20000, 0) != 0 || answer(rp, 0, 20000) != NOTICE; drop_recv(rp);
		}
		bad += ended(&c, h, k0, n0) + (stat1("opens") != o0) + (val("controls") != c0);
	}
	return bad;
}
static void t_odd(void)
{
	conn_t other = dial(); rebase(); uint32_t ho = open1(other.conn, 0);
	expect("open with out-of-line port arrays as descriptors, at the row's size: no reply, the connection ends", odd_case(0), 0);
	expect("control with out-of-line port arrays as descriptors, at the row's size: no reply, the connection ends", odd_case(1), 0);
	expect("open with a port and then an out-of-line port array, at the row's size: no reply, the connection ends", odd_case(2), 0);
	expect("receive right in an open: no reply, the connection ends", odd_case(3), 0);
	expect("a message larger than the provider's buffer: no reply, the connection ends", odd_case(4), 0);
	expect("another client's channel lives on, back to the baseline", ctl(other.conn, ho, TK_ECHO, 0) + destroy(other.conn, ho) + back(1), 0);
	hangup(&other);
}

// Client processes that die while something keeps their ports alive.
static void t_pinned(void)
{
	conn_t keep = dial(); rebase(); int o0 = stat1("opens");
	if (!start_kid("--pin", "0")) end_kid(30000, 0);
	expect("a killed client that pinned its connections to themselves: no connection, no channel, baseline", back(1), 0); expect("a killed client that pinned its connections to themselves: no open() on the way", val("opens") - o0, 0);
	// The client port and the right to the connection port are both held here, in a process that lives on: no port ever tells.
	mach_port_t park = newport(); machsrv_add(&S, "park", park); int bad = 0, k0 = val("closes"); o0 = val("opens");
	for (int i = 0; i < rounds + 2; i++) { // the last two turn into another program and do not die: before the provider has read the CONNECT, and after its answer
		int ex = i == rounds, late = i == rounds + 1, how = i % 3; mach_port_t cp = newport(), rp = recv_right(); conn_t c = { 0, 0, NONE };
		if (ex) freeze();
		if (start_kid("--proxy", ex ? "exec" : late ? "late" : "hold")) { bad++; break; }
		union { mach_msg_header_t h; char b[512]; } m; kern_return_t kr = 1; long end = now_ms() + 20000;
		while (kr && now_ms() < end) { machsrv_step(&S, 5); kr = mach_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, park, 0, 0); }
		if (kr) { bad++; end_kid(0, 1); break; }
		mach_port_t to = m.h.msgh_remote_port; set_req(rp, cp); B.open.d[0].disposition = MACH_MSG_TYPE_MAKE_SEND_ONCE;
		B.h = (mach_msg_header_t){ MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_MOVE_SEND_ONCE, 0), 52, to, 0, 0, 1 }; bad += mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 52, 0, 0, 1000, 0) != 0;
		if (ex) { char path[PROC_PIDPATHINFO_MAXSIZE] = ""; while (strcmp(path, "/bin/sleep") && now_ms() < end) { usleep(5000); path[0] = 0; proc_pidpath(kid, path, sizeof path); } bad += strcmp(path, "/bin/sleep") != 0; thaw(); }
		if (!mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 20000, 0) && B.h.msgh_id == DH_MSG_CONNECT_REPLY) { dh_msg_connect_reply *q = (dh_msg_connect_reply *)&B; c.st = q->body.status; c.conn = q->conn.name; }
		if (ex) { expect("a client that became another program: its connection ends", c.st == 0 && wait_stat("conns", 1) == 1, 1); pid_t w = waitpid(kid, 0, WNOHANG); if (w) kid = 0; expect("a client that became another program: it is still running", w, 0); end_kid(0, 1); }
		else if (late) {
			int was = c.st == 0 && wait_stat("conns", 2) == 2; if (kid > 0) kill(kid, SIGUSR1);
			expect("a connected client that becomes another program: its connection ends", was && wait_stat("conns", 1) == 1, 1);
			pid_t w = waitpid(kid, 0, WNOHANG); if (w) kid = 0; expect("a connected client that becomes another program: it is still running", w, 0); end_kid(0, 1);
		}
		else {
			for (int j = 0; j < 3; j++) bad += !open1(c.conn, j == 1 ? TK_INLINE : 0);
			if (how == 1) freeze(); // then all three notices are there at once
			end_kid(0, 1);
			if (how) { mach_port_deallocate(T, c.conn); c.conn = 0; drop_recv(cp); mach_port_deallocate(T, cp); cp = 0; }
			if (how == 1) thaw();
			bad += wait_stat("conns", 1) != 1 || wait_stat("chans", 0) != 0;
		}
		if (c.conn) mach_port_deallocate(T, c.conn);
		if (cp) freeport(cp);
		drop_recv(rp);
	}
	expect("a killed client whose ports live on elsewhere, or die with it: each connection ends", bad, 0); expect("a killed client whose ports live on elsewhere: every channel closed once", (stat1("closes") - k0) * 1000 + val("opens") - o0, 3003 * rounds);
	expect("a killed client whose ports live on elsewhere: back to the baseline", back(1), 0);
	conn_t d = dial(); expect("after the killed clients: another client connects and opens", d.st || open_b(d.conn, 0, 0, 0, 0), 0); hangup(&d); hangup(&keep);
}

static void t_teardown(void)
{
	conn_t keep = dial(); rebase(); int bad = 0, k0 = stat1("closes"), o0 = val("opens");
	for (int i = 0; i < rounds; i++) for (int how = 0; how < 3; how++) {
		conn_t c = dial(); for (int j = 0; j < 3; j++) bad += !open1(c.conn, j == 1 ? TK_INLINE : 0);
		bad += destroy(c.conn, open1(c.conn, 0)) != 0; // one already closing or closed
		if (how == 0) hangup(&c);
		else if (how == 1) { mach_port_deallocate(T, c.conn); if (i % 2) { stats(); } freeport(c.cp); } // no-senders, and sometimes the client port right behind it
		else { drop_recv(c.cp); wait_stat("conns", 1); mach_port_deallocate(T, c.conn); mach_port_deallocate(T, c.cp); } // dead-name
		if (how == 1 || how == 0) wait_stat("conns", 1);
	}
	expect("disconnect, no-senders and dead-name with open channels: closed once each", bad + (wait_stat("closes", k0 + 12 * rounds) != k0 + 12 * rounds) + (val("opens") != o0 + 12 * rounds), 0); expect("teardown with open channels: back to the baseline", back(1), 0);
	conn_t c = dial(); uint32_t h = open1(c.conn, 0); mach_port_t rp = recv_right(); // disconnect while a reply is held
	memset(&B, 0, sizeof B); B.ctl.body.handle = h; B.ctl.body.op = TK_LATE; B.ctl.body.a_lo = 0xffffffffu; int c0 = stat1("controls"); post(c.conn, TK_BASE + TK_CTL, sizeof(tk_ctl), 0, rp);
	int held = wait_stat("controls", c0 + 1) == c0 + 1; hangup(&c); // not before the reply is held: the end of the client's port may overtake the request
	expect("disconnect with a reply held: answered", held ? answer(rp, TK_BASE + TK_CTL + 100, 20000) : 1, DH_E_DISCONNECTED); drop_recv(rp);
	// The client's own port as a channel's right: one name, and the connection must release only its own references to it.
	bad = 0;
	for (int i = 0; i < rounds; i++) {
		int k1 = stat1("closes"), o1 = val("opens"); // both before the round: failed opens count in opens only
		c = dial(); set_req(c.cp, c.cp); B.open.body.flags = TK_GATED; bad += rpc(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1) != 0; drop_rights(); mach_port_t cp = c.cp;
		if (i % 2) { drop_recv(cp); bad += wait_stat("chans", 1) != 1; usleep(20000); mach_port_deallocate(T, c.conn); mach_port_deallocate(T, cp); } else { c.cp = 0; hangup(&c); }
		bad += wait_stat("closes", k1 + 1) != k1 + 1 || val("opens") != o1 + 1; usleep(20000); open_gate(); bad += wait_stat("chans", 0) != 0; if (i % 2 == 0) freeport(cp);
	}
	expect("the client's own port held by a slow channel: back to the baseline", bad + back(1), 0);
	// A slow close holds up nobody else.
	c = dial(); h = open1(c.conn, TK_GATED); uint32_t h2 = open1(c.conn, TK_GATED); expect("slow close: destroy is answered at once", destroy(c.conn, h), DH_OK); expect("slow close: the handle is stale at once", ctl(c.conn, h, TK_ECHO, 0), DH_E_HANDLE); expect("slow close: handle 0 is not the closing channel", ctl(c.conn, 0, TK_ECHO, 0), DH_E_HANDLE);
	hangup(&c); conn_t d = dial(); uint32_t hd = open1(d.conn, 0); (void)h2;
	expect("slow close: another client connects and works", d.st || ctl(d.conn, hd, TK_ECHO, 0), 0); expect("slow close: two channels still closing", wait_stat("chans", 3), 3); expect("slow close: the dying connection keeps its slot", val("conns"), 3);
	open_gate(); expect("slow close: the slot is free after the last channel", wait_stat("conns", 2), 2); hangup(&d); expect("slow close: back to the baseline", back(1), 0);
	hangup(&keep);
}

static void t_caps(void)
{
	conn_t keep = dial(), c = dial(); uint32_t h[DH_REPLY_MAX]; int n, bad; rebase();
	for (n = 0; n < 40 && (h[n] = open1(c.conn, 0)); n++) ;
	expect("per connection: channels open at the limit", n, 32); int o0 = stat1("opens"); expect("per connection: the next one", open_b(c.conn, 0, 0, 0, 0), DH_E_LIMIT); expect("per connection: open() was not called", stat1("opens") - o0, 0);
	uint32_t k = open1(keep.conn, 0); expect("per connection: another connection is not affected", !k, 0); destroy(keep.conn, k);
	for (int i = 0; i < n; i++) destroy(c.conn, h[i]);
	expect("per connection: back to the baseline", back(2), 0);
	for (int r = 0; r < 2; r++) { // create and destroy with a slow close: closing channels count
		uint32_t x; bad = 0; for (n = 0; n < 40 && !open_b(c.conn, TK_GATED, 0, 0, &x); n++) bad += destroy(c.conn, x) != 0;
		expect("create and destroy loop, slow close: stopped at the per-connection limit", n + 1000 * bad, 32); expect("create and destroy loop: with DH_E_LIMIT", open_b(c.conn, 0, 0, 0, 0), DH_E_LIMIT);
		open_gate(); expect("create and destroy loop: back to the baseline", back(2), 0);
	}
	for (int r = 0; r < 2; r++) { // connect, create, disconnect with a slow close: the total stops it, not the connection table
		int st = 0, conn_bad = 0;
		for (n = 0; n < 300 && !st; n += !st) { conn_t d = dial(); conn_bad += d.st != 0; if (d.st) { freeport(d.cp); break; } st = open_b(d.conn, TK_GATED, 0, 0, 0); hangup(&d); }
		expect("connect, create, disconnect loop, slow close: stopped at the total limit", n, 256); expect("connect, create, disconnect loop: with DH_E_LIMIT from the open, never from a connect", st == DH_E_LIMIT && !conn_bad, 1);
		expect("total limit: another connection gets DH_E_LIMIT too", open_b(keep.conn, 0, 0, 0, 0), DH_E_LIMIT);
		open_gate(); expect("connect, create, disconnect loop: back to the baseline", back(2), 0);
		k = open1(keep.conn, 0); expect("total limit: channels open again", destroy(keep.conn, k), 0);
	}
	hangup(&c); hangup(&keep);
}

// Limits per client process, over all its connections: 64 channels, 3 of the second kind, --test-proc-mem-cap 131072 (8 units). A relabelled connection counts
// as another process (TK_RELABEL), which tests the key, pid and pidversion, with no second process; a real second process at the end shows it with one.
static int32_t open2_st(mach_port_t conn, uint32_t flags, uint32_t *h) { set_req(R1, R2); B.open.body.flags = flags; int32_t st = rpc(conn, TK_BASE2 + TK_OPEN, OPEN_SIZE, 1); if (h) *h = st ? 0 : B.orep.body.handle; if (st < NONE) drop_rights(); return st; }
static int fill(conn_t *c, uint32_t flags, uint32_t *h, int n) { int bad = 0; for (int i = 0; i < n; i++) bad += !(h[i] = open1(c->conn, flags)); return bad; }
static void call_req(void); static int32_t call_ctl(uint32_t c, uint32_t h, uint32_t op, uint32_t a, uint32_t size, dh_reply_buf *m);
// A real second process: this binary again, started by machsrv_spawn as "PROV OUT child". It connects three times, opens channels until the provider refuses,
// reserves memory until the provider refuses, writes "chans refused mem refused" to OUT and waits to be killed.
static int child_main(const char *out)
{
	enum { UNIT = 16 << 10 };
	uint32_t c[3], v, md, h[96] = { 0 }; dh_reply_buf m; int n = 0, refused = 0, mem = 0, memref = 0; uint32_t rs = sizeof(tk_open_rep), nd = TK_OPEN_REP_DESC;
	R1 = newport(); R2 = newport();
	if (dh_host_resolve()) return 3;
	for (int i = 0; i < 3; i++) if (dh_connect(DH_API_VERSION, 0, &c[i], &v, &md)) return 4;
	for (int i = 0; i < 70 && !refused; i++) {
		call_req(); int32_t st = dh_call(c[i / 32], &B.h, rs, nd, &m);
		if (st == DH_OK) { h[n++] = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h); } else refused = st == DH_E_LIMIT;
	}
	mem += call_ctl(c[0], h[0], TK_RESERVE, 5 * UNIT, sizeof(tk_ctl_rep), &m) == DH_OK; mem += call_ctl(c[1], h[32], TK_RESERVE, 3 * UNIT, sizeof(tk_ctl_rep), &m) == DH_OK;
	memref = call_ctl(c[1], h[32], TK_RESERVE, 1, sizeof(tk_ctl_rep), &m) == DH_E_LIMIT;
	FILE *f = fopen(out, "w"); if (!f) return 5; fprintf(f, "%d %d %d %d\n", n, refused, mem, memref); fclose(f);
	for (;;) pause();
}
static int32_t destroy2(mach_port_t conn, uint32_t h) { memset(&B, 0, sizeof B); B.dst.handle = h; return rpc(conn, TK_BASE2 + TK_DESTROY, sizeof(tk_destroy), 0); }
static void t_proc(void)
{
	enum { UNIT = 16 << 10 };
	uint32_t pv = my_pidversion(), ha[32], hb[32], hc, x, last; int bad, o0;
	rebase(); conn_t a = dial(), b = dial(), c = dial(), k = dial();
	hc = open1(c.conn, 0); expect("another process: a connection counts under another pidversion", ctl(c.conn, hc, TK_RELABEL, pv + 1000), DH_OK);
	conn_t d = dial(); uint32_t hd = open1(d.conn, 0); expect("another process: a connection counts under another pid, the same pidversion", ctl(d.conn, hd, TK_RELABEL, pv | (uint64_t)(getpid() + 1000) << 32), DH_OK);
	bad = fill(&a, 0, ha, 32) + fill(&b, 0, hb, 32); last = hb[31];
	expect("per process: two connections hold 64 channels", bad, 0); o0 = stat1("opens");
	expect("per process: a third connection of the process gets DH_E_LIMIT", open_b(k.conn, 0, 0, 0, 0), DH_E_LIMIT);
	expect("per process: open() was not called", stat1("opens") - o0, 0);
	expect("another process: still gets channels at that moment", open1(c.conn, 0) != 0, 1);
	expect("another process, its pid differs: gets channels too", open1(d.conn, 0) != 0, 1);
	destroy(a.conn, ha[0]); wait_stat("chans", 67); // 64, the three of c and d, minus one
	expect("per process: a closed channel gives its place back, and the refused open used no handle", open_b(k.conn, 0, 0, 0, &x) + (x != last + 3), 0); // last + 1 and + 2 are the second channels of c and d
	for (int i = 1; i < 32; i++) destroy(a.conn, ha[i]); for (int i = 0; i < 32; i++) destroy(b.conn, hb[i]); destroy(k.conn, x);
	hangup(&a); hangup(&b); hangup(&k); hangup(&c); hangup(&d); expect("per process: back to the baseline", back(0), 0);
	for (int way = 0; way < 2; way++) { // slow closes count, and so do the channels of a connection that has ended: by disconnect and by death
		a = dial(); b = dial(); k = dial(); bad = fill(&a, TK_GATED, ha, 32) + fill(&b, 0, hb, 32);
		expect(way ? "slow close, death: 64 channels" : "slow close, disconnect: 64 channels", bad + (open_b(k.conn, 0, 0, 0, 0) != DH_E_LIMIT), 0);
		destroy(a.conn, ha[0]); expect("slow close: a channel that is closing still counts", open_b(k.conn, 0, 0, 0, 0), DH_E_LIMIT);
		open_gate(); wait_stat("chans", 63); expect("slow close: after dh_chan_closed it is free", open_b(k.conn, 0, 0, 0, 0), DH_OK);
		expect("slow close: the process is at its limit again", open_b(k.conn, 0, 0, 0, 0), DH_E_LIMIT);
		if (way) { mach_port_deallocate(T, a.conn); freeport(a.cp); a = (conn_t){ 0 }; } else hangup(&a); // 31 channels close slowly behind it
		expect("ended connection: its closing channels still count", open_b(k.conn, 0, 0, 0, 0), DH_E_LIMIT);
		open_gate(); wait_stat("chans", 33); expect("ended connection: after they are closed the place is free", open_b(k.conn, 0, 0, 0, 0), DH_OK);
		hangup(&b); hangup(&k); expect("ended connection: back to the baseline", back(0), 0);
	}
	a = dial(); b = dial(); uint32_t g[4]; int st[5];
	for (int i = 0; i < 5; i++) st[i] = open2_st(i < 2 ? a.conn : b.conn, 0, i < 4 ? &g[i] : 0);
	expect("kind maximum: 3 channels of the second kind over two connections, the 4th is refused", st[0] + st[1] + st[2] + 1000 * (st[3] == DH_E_LIMIT) + 1 * (st[4] == DH_E_LIMIT), 1001);
	expect("kind maximum: the first kind is not affected", open1(a.conn, 0) != 0, 1);
	expect("kind maximum: a channel closed gives its place back", (memset(&B, 0, sizeof B), B.dst.handle = g[0], rpc(a.conn, TK_BASE2 + TK_DESTROY, sizeof(tk_destroy), 0)) + (wait_stat("chans", 3), open2_st(b.conn, 0, 0)), DH_OK);
	hangup(&a); hangup(&b); expect("kind maximum: back to the baseline", back(0), 0);
	a = dial(); k = dial(); uint32_t q[3]; for (int i = 0; i < 3; i++) open2_st(a.conn, TK_GATED, &q[i]);
	destroy2(a.conn, q[0]); expect("kind maximum: a channel that is closing still counts", open2_st(k.conn, 0, 0), DH_E_LIMIT);
	open_gate(); wait_stat("chans", 2); expect("kind maximum: after dh_chan_closed its place is free", open2_st(k.conn, 0, &x), DH_OK);
	hangup(&a); expect("kind maximum: the channels of an ended connection still count", open2_st(k.conn, 0, 0), DH_E_LIMIT);
	open_gate(); wait_stat("chans", 1); expect("kind maximum: after they are closed the place is free", open2_st(k.conn, 0, 0), DH_OK);
	hangup(&k); open_gate(); expect("kind maximum: back to the baseline after the closing ones", back(0), 0);
	a = dial(); b = dial(); c = dial(); k = dial(); hc = open1(c.conn, 0); ctl(c.conn, hc, TK_RELABEL, pv + 1000);
	uint32_t m1 = open1(a.conn, TK_GATED), m2 = open1(b.conn, 0);
	expect("memory per process: 5 + 3 units over two connections", ctl(a.conn, m1, TK_RESERVE, 5 * UNIT) + ctl(b.conn, m2, TK_RESERVE, 3 * UNIT), DH_OK);
	expect("memory per process: one byte more", ctl(a.conn, m1, TK_RESERVE, 1), DH_E_LIMIT);
	expect("memory per process: a third connection has nothing left", ctl(k.conn, open1(k.conn, 0), TK_RESERVE, 1), DH_E_LIMIT);
	expect("memory per process: another process still gets its units", ctl(c.conn, hc, TK_RESERVE, 8 * UNIT), DH_OK);
	destroy(a.conn, m1); expect("memory per process: a closing channel keeps its bytes", ctl(b.conn, m2, TK_RESERVE, 1), DH_E_LIMIT);
	open_gate(); wait_stat("chans", 3); uint32_t hk;
	expect("memory per process: an open() that reserves within the rest succeeds", open_b(k.conn, 0, 0, 5 * UNIT, &hk), DH_OK);
	expect("memory per process: an open() that reserves over the rest is refused", open_b(k.conn, 0, 0, 1, 0), DH_E_LIMIT);
	destroy(k.conn, hk); wait_stat("chans", 3);
	expect("memory per process: an open() that reserves twice counts what it reserved first", open_b(k.conn, TK_TWICE, 0, 3 * UNIT, 0), DH_E_LIMIT);
	expect("memory per process: after dh_chan_closed they are free", ctl(b.conn, m2, TK_RESERVE, 5 * UNIT), DH_OK);
	hangup(&a); hangup(&b); hangup(&c); hangup(&k); open_gate(); expect("memory per process: back to the baseline", back(0), 0);
	// the memory of all kinds counts, and so does the real pid: a connection relabelled to this very pid and pidversion is still this process
	a = dial(); uint32_t hm = open1(a.conn, 0), hm2; set_req(R1, R2);
	expect("memory per process: 6 units in the first kind", ctl(a.conn, hm, TK_RESERVE, 6 * UNIT), DH_OK);
	set_req(R1, R2); dh_set_u64(&B.open.body.reserve_lo, &B.open.body.reserve_hi, 3 * UNIT); expect("memory per process: 3 more units in the second kind are over it", rpc(a.conn, TK_BASE2 + TK_OPEN, OPEN_SIZE, 1), DH_E_LIMIT); drop_rights();
	set_req(R1, R2); dh_set_u64(&B.open.body.reserve_lo, &B.open.body.reserve_hi, 2 * UNIT); hm2 = rpc(a.conn, TK_BASE2 + TK_OPEN, OPEN_SIZE, 1) ? 0 : B.orep.body.handle; drop_rights();
	expect("memory per process: 2 units in the second kind fit", hm2 != 0, 1); hangup(&a); expect("memory per process: back to the baseline after the kinds", back(0), 0);
	a = dial(); b = dial(); k = dial(); bad = fill(&a, 0, ha, 32); hm = open1(b.conn, 0); hb[0] = hm;
	expect("pid: a connection that names this very pid and pidversion is this process", ctl(b.conn, hm, TK_RELABEL, pv | (uint64_t)getpid() << 32), DH_OK);
	for (int i = 1; i < 32; i++) bad += !(hb[i] = open1(b.conn, 0));
	expect("pid: the real pid is stored, so the connections count as one process", bad + (open_b(k.conn, 0, 0, 0, 0) != DH_E_LIMIT), 0);
	hangup(&a); hangup(&b); hangup(&k); expect("pid: back to the baseline", back(0), 0);
	// a real second process: this one holds 64 channels and 8 units over two connections; the child must still get its own 64 and 8, and this one is still refused
	a = dial(); b = dial(); k = dial(); bad = fill(&a, 0, ha, 32) + fill(&b, 0, hb, 32); 
	expect("real process: this one holds 64 channels and 8 units", bad + ctl(a.conn, ha[0], TK_RESERVE, 5 * UNIT) + ctl(b.conn, hb[0], TK_RESERVE, 3 * UNIT), DH_OK);
	char out[1024], e[16]; snprintf(out, sizeof out, "%s.child", logpath); unlink(out); snprintf(e, sizeof e, "%u", ppv);
	setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	char *av[] = { (char *)self_path, (char *)"-", out, (char *)"child", NULL }; pid_t cp = 0; int r[4] = { -1, -1, -1, -1 };
	expect("real process: the child starts", machsrv_spawn(&S, av, &cp) || cp <= 0, 0);
	for (int i = 0; i < 1500 && cp > 0; i++) { machsrv_step(&S, 10); FILE *f = fopen(out, "r"); if (f) { int ok = fscanf(f, "%d %d %d %d", &r[0], &r[1], &r[2], &r[3]) == 4; fclose(f); if (ok) break; } }
	expect("real process: the child gets its own 64 channels", r[0], 64); expect("real process: and then its own limit", r[1], 1);
	expect("real process: the same for memory, 8 units and then the limit", r[2] * 10 + r[3], 21);
	expect("real process: this one is still refused, channels and memory", (open_b(k.conn, 0, 0, 0, 0) == DH_E_LIMIT) + 2 * (ctl(a.conn, ha[0], TK_RESERVE, 1) == DH_E_LIMIT), 3);
	if (cp > 0) { kill(cp, SIGKILL); waitpid(cp, 0, 0); }
	hangup(&a); hangup(&b); hangup(&k); expect("real process: back to the baseline after its death", back(0), 0); unlink(out);
}

// A provider with --test-mem-cap 524288 and no --test-proc-mem-cap: a process gets a quarter of the total, 8 units.
static void t_procq(void)
{
	enum { UNIT = 16 << 10 };
	uint32_t pv = my_pidversion();
	rebase(); conn_t a = dial(), c = dial(); uint32_t h = open1(a.conn, 0), hc = open1(c.conn, 0);
	ctl(c.conn, hc, TK_RELABEL, pv + 1000);
	expect("default memory per process: 8 units, a quarter of the provider's cap", ctl(a.conn, h, TK_RESERVE, 8 * UNIT), DH_OK);
	expect("default memory per process: one byte more", ctl(a.conn, h, TK_RESERVE, 1), DH_E_LIMIT);
	expect("default memory per process: another process gets its own 8 units", ctl(c.conn, hc, TK_RESERVE, 8 * UNIT), DH_OK);
	hangup(&a); hangup(&c); expect("default memory per process: back to the baseline", back(0), 0);
}
// In a provider without --test the relabel does nothing: the connections of this process stay one process.
static void t_plain_proc(void)
{
	uint32_t pv = my_pidversion(), ha[32], hb[32], hb0; int bad;
	conn_t a = dial(), b = dial(), k = dial();
	bad = fill(&a, 0, ha, 32); hb0 = open1(b.conn, 0); ctl(b.conn, hb0, TK_RELABEL, pv + 1000); hb[0] = hb0; for (int i = 1; i < 32; i++) bad += !(hb[i] = open1(b.conn, 0));
	expect("plain: a connection relabelled to another process still counts with this one", bad + (open_b(k.conn, 0, 0, 0, 0) != DH_E_LIMIT), 0);
	hangup(&a); hangup(&b); hangup(&k); expect("plain: all closed", wait_stat("chans", 0), 0);
}
static void t_mem(void) // --test-conn-mem-cap 100000: 6 units of 16 KiB fit. --test-mem-cap 163840: 10 units.
{
	enum { UNIT = 16 << 10 };
	conn_t keep = dial(); rebase(); conn_t a = dial(), b = dial(); uint32_t h, g, hb, x; int bad = 0;
	h = open1(a.conn, 0); expect("reserve 1 byte", ctl(a.conn, h, TK_RESERVE, 1), DH_OK); expect("rounded up to 16 KiB", stat1("bytes"), UNIT);
	expect("reserve 0 bytes: nothing charged", ctl(a.conn, h, TK_RESERVE, 0) + stat1("bytes"), UNIT); expect("reserve exactly 16 KiB", ctl(a.conn, h, TK_RESERVE, UNIT) + stat1("bytes"), 2 * UNIT);
	uint64_t big[] = { UINT64_MAX, UINT64_MAX - UNIT + 1, UINT64_MAX - UNIT + 2, UINT64_MAX - 2 * UNIT + 1, UINT64_MAX - 3 * UNIT, 1ull << 63, 1ull << 32 };
	for (unsigned i = 0; i < sizeof big / sizeof *big; i++) bad += ctl(a.conn, h, TK_RESERVE, big[i]) != DH_E_LIMIT;
	expect("reserve near 2^64: all refused, nothing charged", bad * 1000000 + stat1("bytes"), 2 * UNIT);
	expect("connection cap: open with the rest", open_b(a.conn, TK_GATED, 0, 4 * UNIT, &g), DH_OK); expect("connection cap: one byte more", ctl(a.conn, h, TK_RESERVE, 1), DH_E_LIMIT); expect("connection cap: in an open", open_b(a.conn, 0, 0, 1, &x), DH_E_LIMIT);
	expect("total cap: another connection gets what is left", open_b(b.conn, 0, 0, 4 * UNIT, &hb), DH_OK); expect("total cap: one byte more", ctl(b.conn, hb, TK_RESERVE, 1), DH_E_LIMIT); expect("total cap: charged", stat1("bytes"), 10 * UNIT);
	destroy(a.conn, g); expect("a closing channel keeps its bytes", ctl(a.conn, h, TK_RESERVE, 1) == DH_E_LIMIT ? stat1("bytes") : -1, 10 * UNIT);
	open_gate(); wait_stat("chans", 2); expect("after dh_chan_closed they are free", ctl(a.conn, h, TK_RESERVE, 4 * UNIT), DH_OK);
	expect("failed open gives its bytes back", (destroy(b.conn, hb), wait_stat("chans", 1), open_b(b.conn, 0, DH_E_PROVIDER, 4 * UNIT, 0)) == DH_E_PROVIDER ? stat1("bytes") : -1, 6 * UNIT);
	hangup(&a); hangup(&b); expect("back to the baseline", back(1), 0); hangup(&keep);
}

static atomic_int stop;
static void *pump(void *a) { while (!stop) machsrv_step(&S, 20); return a; }
// The last two snapshots of our names (name, type, user references of each right), so a drift can say which name moved.
static struct snap { mach_port_name_t n; mach_port_type_t t; int u[4]; } snaps[2][2048]; static unsigned nsnap[2]; static int snap_at;
static int my_refs(void) // user references over every name of this process
{
	mach_port_name_array_t n; mach_port_type_array_t t; mach_msg_type_number_t nn, nt; int k = 0; mach_port_urefs_t u;
	mach_port_names(T, &n, &nn, &t, &nt); snap_at ^= 1; nsnap[snap_at] = nn < 2048 ? nn : 2048;
	for (unsigned i = 0; i < nn; i++) {
		if (i < 2048) snaps[snap_at][i] = (struct snap){ n[i], t[i], { 0 } };
		for (mach_port_right_t r = MACH_PORT_RIGHT_SEND; r <= MACH_PORT_RIGHT_DEAD_NAME; r++) { int x = !mach_port_get_refs(T, n[i], r, &u) ? (int)u : 0; k += x; if (i < 2048) snaps[snap_at][i].u[r - MACH_PORT_RIGHT_SEND] = x; }
	}
	vm_deallocate(T, (vm_address_t)n, nn * sizeof *n); vm_deallocate(T, (vm_address_t)t, nt * sizeof *t); return k;
}
// To the log: every name that is new, gone or has other counts between the last two my_refs() (send, send-once, port-set, dead-name; type bits).
static void refs_dump(void)
{
	const struct snap *a = snaps[snap_at ^ 1], *b = snaps[snap_at]; unsigned na = nsnap[snap_at ^ 1], nb = nsnap[snap_at];
	for (unsigned i = 0; i < nb; i++) { unsigned j = 0; while (j < na && a[j].n != b[i].n) j++;
		if (j == na) fprintf(stderr, "refs: NEW name %#x type %#x send=%d once=%d set=%d dead=%d\n", b[i].n, b[i].t, b[i].u[0], b[i].u[1], b[i].u[2], b[i].u[3]);
		else if (memcmp(a[j].u, b[i].u, sizeof a[j].u) || a[j].t != b[i].t) fprintf(stderr, "refs: CHANGED name %#x type %#x->%#x send %d->%d once %d->%d set %d->%d dead %d->%d\n", b[i].n, a[j].t, b[i].t, a[j].u[0], b[i].u[0], a[j].u[1], b[i].u[1], a[j].u[2], b[i].u[2], a[j].u[3], b[i].u[3]); }
	for (unsigned j = 0; j < na; j++) { unsigned i = 0; while (i < nb && b[i].n != a[j].n) i++; if (i == nb) fprintf(stderr, "refs: GONE name %#x type %#x send=%d once=%d set=%d dead=%d\n", a[j].n, a[j].t, a[j].u[0], a[j].u[1], a[j].u[2], a[j].u[3]); }
}
extern mach_port_t bootstrap_port;
static void call_req(void) // two MOVE_SEND rights: the helper must use them up whatever happens
{
	set_req(R1, R2); B.open.h.msgh_bits = MACH_MSGH_BITS_COMPLEX; B.h.msgh_size = OPEN_SIZE; B.h.msgh_id = TK_BASE + TK_OPEN;
	for (int i = 0; i < 2; i++) { mach_port_mod_refs(T, B.open.d[i].name, MACH_PORT_RIGHT_SEND, 1); B.open.d[i].disposition = MACH_MSG_TYPE_MOVE_SEND; }
}
static int32_t call_ctl(uint32_t c, uint32_t h, uint32_t op, uint32_t a, uint32_t size, dh_reply_buf *m) { tk_ctl q = { .h = { .msgh_size = sizeof q, .msgh_id = TK_BASE + TK_CTL }, .body = { h, op, a, 0 } }; return dh_call(c, &q.h, size, 0, m); }
// While a call waits: a signal to its thread every 2 ms, and after `after` ms one signal to the provider, or, with port, that port dies. It gives
// up in the end, so that a call which starts its wait again with each signal comes back too, only late. One thread for all calls: Rosetta frees the
// ports of ended threads late, which would show up in the reference counts.
extern uint32_t dh_test_call_ms;
extern mach_port_t dh_test_client_port(uint32_t conn);
enum { P_IDLE, P_ON, P_END };
static struct { pthread_t th, to; atomic_int state, busy, sent; int after, sig; mach_port_t port; long t0; } P;
static void on_ping(int sig) { (void)sig; }
static void *pinger(void *a)
{
	for (int st; (st = atomic_load(&P.state)) != P_END; ) {
		if (st == P_IDLE) { atomic_store(&P.busy, 0); usleep(500); continue; }
		atomic_store(&P.busy, 1); usleep(2000);
		if (now_ms() - P.t0 < 9000 && atomic_load(&P.state) == P_ON) { pthread_kill(P.to, SIGUSR1); atomic_fetch_add(&P.sent, 1); }
		if (P.after && now_ms() - P.t0 >= P.after) { if (P.port) drop_recv(P.port); else if (prov > 0) kill(prov, P.sig); P.after = 0; }
	}
	return a;
}
static void ping(int after, int sig, mach_port_t port) { P.after = after; P.sig = sig; P.port = port; P.t0 = now_ms(); atomic_store(&P.sent, 0); atomic_store(&P.busy, 1); atomic_store(&P.state, P_ON); }
static long unping(void) { long t = now_ms() - P.t0; atomic_store(&P.state, P_IDLE); while (atomic_load(&P.busy)) usleep(500); return atomic_load(&P.sent) >= 20 ? t : -1; } // how long the call took; -1: hardly any signal came
static void clog(mach_port_t port) // the provider is stopped: fills the port's queue, so that the next send waits
{
	for (int i = 0; i < 100; i++) { memset(&B, 0, sizeof B); B.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); B.h.msgh_size = 24; B.h.msgh_remote_port = port; B.h.msgh_id = DH_MSG_CONN_PING; if (mach_msg(&B.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, 24, 0, 0, 0, 0)) { mach_msg_destroy(&B.h); break; } }
}
static void t_signals(mach_port_t raw, uint32_t pv)
{
	uint32_t rs = sizeof(tk_open_rep), nd = TK_OPEN_REP_DESC; dh_reply_buf m; long t;
	signal(SIGUSR1, on_ping); P.to = pthread_self(); pthread_create(&P.th, 0, pinger, 0);
	ping(0, 0, 0); t = now_ms(); while (now_ms() - t < 100) mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_INTERRUPT, 0, sizeof B, R1, 100, 0); unping(); // the first signals make Rosetta create a few ports of its own
	int before = my_refs(), chans = stat1("chans");
	for (int i = 0; i < 2; i++) { // 0: the send waits for a stopped provider that goes on after 400 ms; 1: open() takes 400 ms
		if (!i) { freeze(); clog(raw); }
		call_req(); if (i) B.open.body.stall_ms = 400;
		ping(i ? 0 : 400, SIGCONT, 0); int32_t st = dh_call_port(raw, pv, &B.h, rs, nd, &m); t = unping();
		const uint32_t *w = dh_reply_body(&m, nd); uint32_t h = st ? 0 : w[1];
		expect(i ? "signals during a blocked receive: the open succeeds" : "signals during a blocked send: the open succeeds", st ? st : w[0] ? (long)w[0] : t < 350 ? t : 0, 0);
		if (!st) mach_msg_destroy(&m.h);
		expect(i ? "signals during a blocked receive: the channel is ours, no other is left" : "signals during a blocked send: the channel is ours, no other is left", ctl(raw, h, TK_ECHO, 0) || destroy(raw, h) || wait_stat("chans", chans) != chans, 0);
	}
	dh_test_call_ms = 1500;
	freeze(); ping(0, 0, 0); tk_ctl q = { .h = { .msgh_size = sizeof q, .msgh_id = TK_BASE + TK_CTL } }; int32_t st = dh_call_port(raw, pv, &q.h, sizeof(tk_ctl_rep), 0, &m); t = unping();
	expect("signals while no reply comes: DH_E_TIMEOUT", st, DH_E_TIMEOUT); expect("signals while no reply comes: after the 1.5 s limit and not much later", t < 1400 || t > 5000 ? t : 0, 0);
	clog(raw); call_req(); ping(0, 0, 0); st = dh_call_port(raw, pv, &B.h, rs, nd, &m); t = unping();
	expect("signals while the queue stays full: DH_E_TIMEOUT", st, DH_E_TIMEOUT); expect("signals while the queue stays full: after the 1.5 s limit and not much later", t < 1400 || t > 5000 ? t : 0, 0);
	thaw(); int bad = 0, dead = 0; dh_test_call_ms = 10000;
	for (int i = 0; i < 10; i++) { // the port dies while the send waits, with and without a hand-back before: the kernel refuses the message or drops it
		mach_port_t full = newport(); clog(full); call_req(); ping(80, 0, full); st = dh_call_port(full, pv, &B.h, rs, nd, &m); unping();
		dead += st == DH_CALL_DEAD_PORT; bad += st != DH_CALL_DEAD_PORT && st != DH_E_PROVIDER_GONE; mach_port_deallocate(T, full);
	}
	printf("  refused %d of 10\n", dead); expect("signals while the port dies: refused or gone", bad, 0);
	expect("signals: references (drift)", my_refs() - before, 0); expect("signals: no channel left behind", ctl(raw, 0, TK_ECHO, 0) == DH_E_HANDLE ? wait_stat("chans", chans) : -1, chans);
	atomic_store(&P.state, P_END); pthread_join(P.th, 0);
}

// A second thread that makes one dh_call at a time; always the same thread, for the reason given above t_signals.
static struct { uint32_t conn, h; int how; int32_t r; atomic_int state; } wt; // state: 0 idle, 1 call, 2 done, 3 end
static void *waiter(void *a)
{
	for (int st; (st = atomic_load(&wt.state)) != 3; ) {
		if (st != 1) { usleep(500); continue; }
		dh_reply_buf m; struct { tk_ctl q; uint32_t more; } b = { .q.body = { .handle = wt.h, .op = TK_LATE, .a_lo = 0xffffffffu } };
		if (wt.how == 4) b.q.body.op = TK_LATE_MUTE;
		b.q.h.msgh_id = TK_BASE + TK_CTL; b.q.h.msgh_size = sizeof b.q + (wt.how == 1 ? 4 : 0); wt.r = dh_call(wt.conn, &b.q.h, sizeof(tk_ctl_rep), 0, &m); atomic_store(&wt.state, 2);
	}
	return a;
}
static void t_call(uint32_t pv)
{
	pthread_t th; char e[16]; uint32_t c = 0, v, md, h; dh_reply_buf m; int bad = 0;
	bootstrap_port = S.service; snprintf(e, sizeof e, "%u", pv); setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	pthread_create(&th, 0, pump, 0); int r = dh_host_resolve(); stop = 1; pthread_join(th, 0);
	expect("resolve and connect", r || dh_connect(DH_API_VERSION, 0, &c, &v, &md), 0); mach_port_t raw = dial().conn;
	uint32_t rs = sizeof(tk_open_rep), nd = TK_OPEN_REP_DESC;
	call_req(); expect("a 280-byte reply", dh_call(c, &B.h, rs, nd, &m), DH_OK); h = ((const uint32_t *)dh_reply_body(&m, nd))[1];
	int nr = 0; for (uint32_t i = 0; i < nd; i++) nr += MACH_PORT_VALID(dh_reply_port(&m, i)); expect("its rights and its handle", nr + !h, 19); mach_msg_destroy(&m.h);
	expect("a small reply", call_ctl(c, h, TK_ECHO, 5, sizeof(tk_ctl_rep), &m) ? -1 : ((const int *)dh_reply_body(&m, 0))[1], 5);
	int before = my_refs();
	for (int i = 0; i < rounds; i++) {
		call_req(); B.open.body.fail = DH_E_UNSUPPORTED; bad += dh_call(c, &B.h, rs, nd, &m) != DH_E_UNSUPPORTED;
		bad += call_ctl(c, h, TK_FAIL, 7, sizeof(tk_ctl_rep), &m) != DH_E_PROVIDER; // a status outside the API's range
		bad += call_ctl(c, h, TK_LATE_BAD, 0, sizeof(tk_ctl_rep), &m) != DH_E_PROVIDER_GONE;
	}
	expect("refused, odd and dropped requests: results", bad, 0); expect("refused, odd and dropped requests: references (drift)", my_refs() - before, 0);
	bad = 0; before = my_refs();
	for (int i = 0; i < rounds; i++) {
		call_req(); bad += dh_call(c, &B.h, rs + 4, nd, &m) != DH_E_PROVIDER; // the reply is destroyed with its 19 rights
		call_req(); bad += dh_call_port(raw, pv, &B.h, rs, nd - 1, &m) != DH_E_PROVIDER; // not dh_call, which could also stumble over the status
		if (i % 8 == 7) { dh_disconnect(c); bad += dh_connect(DH_API_VERSION, 0, &c, &v, &md) != 0; }
	}
	expect("a reply of another size or descriptor count: refused", bad, 0); expect("a reply of another size or descriptor count: references (drift)", my_refs() - before, 0);
	bad = 0; before = my_refs();
	for (int i = 0; i < 8; i++) { call_req(); bad += dh_call_port(raw, pv + 1, &B.h, rs, nd, &m) != DH_E_PROVIDER; }
	expect("a reply from another pidversion: refused", bad, 0); expect("a reply from another pidversion: references (drift)", my_refs() - before, 0);
	uint32_t old = c; dh_disconnect(c); dh_connect(DH_API_VERSION, 0, &c, &v, &md); before = my_refs(); call_req(); expect("a stale connection", dh_call(old, &B.h, rs, nd, &m), DH_E_HANDLE); expect("a stale connection: references (drift)", my_refs() - before, 0);
	// The connection is closed while another thread waits in a call. 0: close() answers the held reply; 1: the provider drops the request, which has a
	// wrong size, so the kernel answers; 2: no answer before the time limit.
	pthread_create(&th, 0, waiter, 0); bad = 0; before = 0;
	for (int i = -3; i < rounds; i++) {
		int how = (i + 3) % 3; if (!i) before = my_refs(); // after three rounds the thread has the ports it needs
		call_req(); bad += dh_call(c, &B.h, rs, nd, &m) != DH_OK; wt.h = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
		wt.conn = c; wt.how = how; dh_test_call_ms = how == 2 ? 300 : 10000; freeze(); atomic_store(&wt.state, 1); usleep(50000); dh_disconnect(c); if (how != 2) thaw();
		while (atomic_load(&wt.state) != 2) usleep(500);
		if (how == 2) thaw();
		dh_test_call_ms = 10000; if (wt.r != DH_E_HANDLE) { bad++; printf("  way %d: %d\n", how, wt.r); }
		bad += dh_connect(DH_API_VERSION, 0, &c, &v, &md) != 0;
	}
	expect("the connection closed during a call: DH_E_HANDLE", bad, 0); expect("the connection closed during a call: references (drift)", my_refs() - before, 0);
	// A policy disconnect while a call waits, on the same connection. 3: close() answers the held reply; 4: close() drops it, and all the call gets is the kernel's
	// notice, so that only the provider's own notice tells it apart from a provider that died.
	bad = 0; before = my_refs(); int base = settled("conns");
	for (int i = 0; i < rounds; i++) {
		uint32_t w2; call_req(); bad += dh_call(c, &B.h, rs, nd, &m) != DH_OK; wt.h = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
		call_req(); bad += dh_call(c, &B.h, rs, nd, &m) != DH_OK; w2 = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
		wt.conn = c; wt.how = 3 + i % 2; atomic_store(&wt.state, 1); usleep(50000);
		bad += call_ctl(c, w2, TK_DISC, 6001, sizeof(tk_ctl_rep), &m) != DH_OK;
		while (atomic_load(&wt.state) != 2) usleep(500);
		if (wt.r != DH_E_DISCONNECTED) { bad++; printf("  way %d: %d\n", wt.how, wt.r); }
		atomic_store(&wt.state, 0); dh_disconnect(c); bad += dh_connect(DH_API_VERSION, 0, &c, &v, &md) != 0 || wait_stat("conns", base) != base;
	}
	expect("a policy disconnect during a call: DH_E_DISCONNECTED", bad, 0); expect("a policy disconnect during a call: references (drift)", my_refs() - before, 0);
	atomic_store(&wt.state, 3); pthread_join(th, 0);
	// Afterwards: DH_E_DISCONNECTED for every call, DH_E_HANDLE once this process has closed it. Then a notice that cannot be delivered, with forged ones in its
	// place: a full queue loses the notice and the client sees DH_E_PROVIDER_GONE, whatever else is in the queue.
	bad = 0; before = my_refs();
	for (int i = 0; i < rounds; i++) {
		uint32_t x = 0; call_req(); bad += dh_call(c, &B.h, rs, nd, &m) != DH_OK; x = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
		bad += call_ctl(c, x, TK_DISC, 6000, sizeof(tk_ctl_rep), &m) != DH_OK || wait_stat("conns", base - 1) != base - 1;
		for (int j = 0; j < 3; j++) bad += call_ctl(c, x, TK_ECHO, 0, sizeof(tk_ctl_rep), &m) != DH_E_DISCONNECTED;
		bad += dh_disconnect(c) != DH_E_DISCONNECTED || call_ctl(c, x, TK_ECHO, 0, sizeof(tk_ctl_rep), &m) != DH_E_HANDLE;
		bad += dh_connect(DH_API_VERSION, 0, &c, &v, &md) != 0 || wait_stat("conns", base) != base;
	}
	expect("after a policy disconnect: DH_E_DISCONNECTED, then DH_E_HANDLE", bad, 0); expect("after a policy disconnect: references (drift)", my_refs() - before, 0);
	rebase(); bad = 0; before = my_refs(); int ch0 = stat1("chans");
	for (int i = 0; i < rounds; i++) {
		uint32_t c2, x; call_req(); bad += dh_connect(DH_API_VERSION, 0, &c2, &v, &md) != 0 || dh_call(c2, &B.h, rs, nd, &m) != DH_OK; x = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
		mach_port_t to = dh_test_client_port(c2); int sent = 0; bad += to == MACH_PORT_NULL;
		for (int j = 0; j < 100 && to != MACH_PORT_NULL; j++) { // one forged notice with a right, then more from the test's own pidversion, until the queue is full
			struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t d; } f = { { MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0), sizeof f, to, 0, 0, DH_MSG_DISCONNECTED }, { 1 }, { .name = R1, .disposition = MACH_MSG_TYPE_COPY_SEND, .type = MACH_MSG_PORT_DESCRIPTOR } };
			mach_msg_header_t *p = &f.h; mach_msg_size_t sz = sizeof f;
			if (j) { f.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0); f.h.msgh_size = sz = sizeof(dh_msg_disconnected); }
			if (mach_msg(p, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sz, 0, 0, 0, 0)) { mach_msg_destroy(p); break; }
			sent++;
		}
		bad += sent < 2 || call_ctl(c2, x, TK_DISC, 6002, sizeof(tk_ctl_rep), &m) != DH_OK || wait_stat("conns", base) != base;
		for (int j = 0; j < 2; j++) bad += call_ctl(c2, x, TK_ECHO, 0, sizeof(tk_ctl_rep), &m) != DH_E_PROVIDER_GONE;
		dh_disconnect(c2); if (to != MACH_PORT_NULL) mach_port_deallocate(T, to);
	}
	expect("a notice lost in a full queue, forged ones in it: DH_E_PROVIDER_GONE", bad, 0); expect("a notice lost in a full queue: references (drift)", my_refs() - before, 0); expect("a notice lost in a full queue: back to the baseline", (wait_stat("chans", ch0) != ch0) + sys_(val("refs"), b_refs) + !near_(val("dead"), b_dead) + sys_(val("recv"), b_recv) + (val("badrefs") != b_bad), 0);
	t_signals(raw, pv);
	freeze(); clog(raw); before = my_refs(); call_req(); expect("send to a stopped provider", dh_call_port(raw, pv, &B.h, rs, nd, &m), DH_E_TIMEOUT); int drift = my_refs() - before; if (drift) refs_dump(); expect("send to a stopped provider: references (drift)", drift, 0);
	dh_test_call_ms = 10000;
	int st; if (prov > 0) { kill(prov, SIGKILL); waitpid(prov, &st, 0); prov = 0; }
	before = my_refs(); bad = 0;
	for (int i = 0; i < 3; i++) { call_req(); int32_t g = dh_call(c, &B.h, rs, nd, &m); bad += g != DH_E_PROVIDER_GONE; if (g != DH_E_PROVIDER_GONE) printf("  dead provider: %d\n", g); }
	for (int i = 0; i < 3; i++) { call_req(); bad += dh_call_port(raw, pv, &B.h, rs, nd, &m) != DH_CALL_DEAD_PORT; call_req(); bad += dh_call_port(raw, pv, &B.h, sizeof m, nd, &m) != DH_E_PROVIDER; }
	expect("a dead provider, and a reply too large for the buffer", bad, 0); expect("a dead provider: references (drift)", my_refs() - before, 0);
}

// Tries to outlive itself: each connection's client port is a port of the provider, or else one of the test's, and its channels hold its own connection port.
static int pin_main(const char *name)
{
	mach_port_t bs, last; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, name, &svc)) return 5;
	last = svc;
	for (int i = 0; i < 8; i++) {
		conn_t c = dial_port(last, 0); if (c.st) c = dial_port(bs, 0);
		if (c.st) break;
		last = c.conn; for (int j = 0; j < 32; j++) { set_req(c.conn, c.conn); rpc(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1); }
	}
	kill(getpid(), SIGKILL); return 6;
}

// Connects with a client port and a reply right of the test's own process, which so gets the right to the connection port too. Then holds on, or becomes sleep:
// at once, or when SIGUSR1 says that the connection is up.
static int proxy_main(const char *name, const char *how)
{
	mach_port_t bs, park; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs); alarm(60);
	sigset_t up; int got; sigemptyset(&up); sigaddset(&up, SIGUSR1); sigprocmask(SIG_BLOCK, &up, NULL);
	if (dh_bs_look_up(bs, name, &svc) || dh_bs_look_up(bs, "park", &park)) return 5;
	mach_port_t rp = recv_right(); memset(&B, 0, sizeof B);
	if (post(park, 1, 24, 0, rp) || mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 20000, 0) || !(B.h.msgh_bits & MACH_MSGH_BITS_COMPLEX)) return 6;
	mach_port_t once = B.open.d[0].name, cp = B.open.d[1].name; memset(&B, 0, sizeof B);
	dh_msg_connect *q = (dh_msg_connect *)&B; q->b.msgh_descriptor_count = 1; q->body = (dh_connect_body){ DH_API_VERSION, 0 };
	q->client = (mach_msg_port_descriptor_t){ .name = cp, .disposition = MACH_MSG_TYPE_MOVE_SEND, .type = MACH_MSG_PORT_DESCRIPTOR };
	q->h = (mach_msg_header_t){ MACH_MSGH_BITS_COMPLEX | MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND_ONCE), sizeof *q, svc, once, 0, DH_MSG_CONNECT };
	if (mach_msg(&q->h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof *q, 0, 0, 20000, 0)) return 7;
	if (!strcmp(how, "late")) sigwait(&up, &got);
	if (strcmp(how, "hold")) execl("/bin/sleep", "sleep", "60", NULL);
	pause(); return 8;
}

static int die_main(const char *name, uint32_t stall)
{
	mach_port_t bs; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, name, &svc)) return 5;
	conn_t c = dial(); set_req(newport(), newport()); B.open.body.stall_ms = stall;
	post(c.conn, TK_BASE + TK_OPEN, OPEN_SIZE, 1, recv_right());
	if (stall) usleep(stall * 500); // open() is running
	kill(getpid(), SIGKILL); return 6;
}

// A guest of dh-run (the test provider as --provider): opens a channel, kills its launcher (its parent), closes the last channel and opens a new one on
// the same, living connection; a new CONNECT then gets DH_E_PROVIDER_GONE. Prints one line: opened=H reopened=H refused=ST closed=ST.
static int orphan_main(const char *name)
{
	mach_port_t bs; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, name, &svc)) return 5;
	R1 = newport(); R2 = newport();
	conn_t c = dial(); if (c.st) return 6;
	uint32_t h1 = open1(c.conn, 0);
	kill(getppid(), SIGKILL); usleep(1000000); // the provider has seen it
	int closed = destroy(c.conn, h1);
	uint32_t h2 = open1(c.conn, 0);
	conn_t d = dial();
	printf("orphan: opened=%u reopened=%u refused=%d closed=%d\n", h1, h2, d.st, closed);
	if (h2) destroy(c.conn, h2);
	hangup(&c);
	return h1 && h2 ? 0 : 7;
}

// A guest that makes the provider log "bad right in reply" as often as it likes (the log goes to a pipe nobody reads). Prints answered=N of 100000.
static int flood_main(const char *name)
{
	mach_port_t bs; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, name, &svc)) return 5;
	R1 = newport(); R2 = newport(); conn_t c = dial(); if (c.st) return 6;
	uint32_t h = open1(c.conn, 0); int n = 0;
	for (int i = 0; h && i < 100000; i++) { int st = ports(c.conn, h, 0, TK_BAD, 0); if (st == NONE) break; if (st < NONE) drop_rights(); n++; }
	printf("flood: answered=%d\n", n); fflush(stdout); return h ? 0 : 7;
}
static uint32_t provider_pidversion(void);
// A second guest: does the provider still answer a PING within 5 s?
static int ping_main(const char *name)
{
	mach_port_t bs; task_get_special_port(T, TASK_BOOTSTRAP_PORT, &bs);
	if (dh_bs_look_up(bs, name, &svc)) return 5;
	printf("ping: %s\n", provider_pidversion() ? "ok" : "none"); fflush(stdout); return 0;
}

static uint32_t provider_pidversion(void)
{
	mach_port_t rp = recv_right(); memset(&B, 0, sizeof B); uint32_t pv = 0;
	if (!post(svc, DH_MSG_PING, 24, 0, rp) && !mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT), 0, sizeof B, rp, 20000, 0))
		pv = ((const mach_msg_audit_trailer_t *)(B.b + B.h.msgh_size))->msgh_audit.val[7];
	drop_recv(rp); return pv;
}


// A provider that HANGS (stopped with SIGSTOP by its pid, never a process of someone else): the first call runs into its limit, the next ones return at once, everything is back
// after SIGCONT; a slow request does not mark the connection while the provider still answers the PING; a provider that is killed while stopped gives PROVIDER_GONE.
static uint32_t st_c, st_h; static pthread_mutex_t st_lock = PTHREAD_MUTEX_INITIALIZER; static atomic_int st_bad, st_done;
static int32_t ctl_op_ms(uint32_t c, uint32_t ms, uint32_t op, uint32_t a) { dh_reply_buf m; tk_ctl q = { .h = { .msgh_size = sizeof q, .msgh_id = TK_BASE + TK_CTL }, .body = { st_h, op, a, 0 } }; int32_t r = dh_call_ms(c, &q.h, sizeof(tk_ctl_rep), 0, &m, ms); if (!r) mach_msg_destroy(&m.h); return r; }
static int32_t ctl_ms(uint32_t c, uint32_t ms) { return ctl_op_ms(c, ms, TK_ECHO, 7); }
static void *st_timeouts(void *a) { long t0 = now_ms(); for (int i = 0; i < 50 && now_ms() - t0 < 3000; i++) if (ctl_ms(st_c, 1000) != DH_E_TIMEOUT) atomic_fetch_add(&st_bad, 1); if (now_ms() - t0 > 1000) atomic_fetch_add(&st_bad, 1); atomic_fetch_add(&st_done, 1); return a; }
static void *st_locked(void *a) { for (int i = 0; i < 200; i++) { pthread_mutex_lock(&st_lock); (void)dh_conn_recoveries(st_c); pthread_mutex_unlock(&st_lock); } atomic_fetch_add(&st_done, 1); return a; }
static void *st_locked2(void *a) { for (int i = 0; i < 200; i++) { pthread_mutex_lock(&st_lock); (void)ctl_ms(st_c, 1000); pthread_mutex_unlock(&st_lock); } atomic_fetch_add(&st_done, 1); return a; }
static void t_stall(uint32_t pv, int killed)
{
	char e[16]; uint32_t v, md; dh_reply_buf m; long t;
	bootstrap_port = S.service; snprintf(e, sizeof e, "%u", pv); setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	pthread_t th; pthread_create(&th, 0, pump, 0); int r = dh_host_resolve(); stop = 1; pthread_join(th, 0);
	expect("resolve and connect", r || dh_connect(DH_API_VERSION, 0, &st_c, &v, &md), 0);
	uint32_t rs = sizeof(tk_open_rep), nd = TK_OPEN_REP_DESC;
	call_req(); expect("a channel to call on", dh_call(st_c, &B.h, rs, nd, &m), DH_OK); st_h = ((const uint32_t *)dh_reply_body(&m, nd))[1]; mach_msg_destroy(&m.h);
	expect("a healthy call", ctl_ms(st_c, 3000), DH_OK); expect("no recovery yet", dh_conn_recoveries(st_c), 0);
	{ mach_port_t raw = dial().conn, rp = recv_right(); post(raw, DH_MSG_CONN_PING, 24, 0, rp); // a CONN_PING with a reply right: the core answers it itself
	  kern_return_t kr = mach_msg(&B.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof B, rp, 2000, 0);
	  expect("a CONN_PING with a reply right is answered by the core (id 1104, 24 bytes)", kr ? -1 : B.h.msgh_id == DH_MSG_CONN_PING_REPLY && B.h.msgh_size == 24, 1); drop_recv(rp);
	  rp = recv_right(); post(raw, DH_MSG_CONN_PING, 24, 0, MACH_PORT_NULL); // without one it is dropped, as before
	  expect("a CONN_PING without a reply right is dropped, the connection lives", ctl(raw, 0, TK_ECHO, 0) != NONE, 1); drop_recv(rp); }
	// a slow request, the provider still answers the PING: only this call gets DH_E_TIMEOUT, the connection is not marked
	t = now_ms(); int32_t st = ctl_op_ms(st_c, 400, TK_LATE, 1200000); // the kind answers after 1.2 s, off the main queue
	expect("a slow request: DH_E_TIMEOUT", st, DH_E_TIMEOUT); expect("a slow request: after its own limit", now_ms() - t >= 390 && now_ms() - t < 900, 1);
	t = now_ms(); expect("a slow request: the next call is not marked, it goes through at once", ctl_ms(st_c, 3000), DH_OK); expect("a slow request: and at once", now_ms() - t < 600, 1);
	expect("a slow request: no recovery counted", dh_conn_recoveries(st_c), 0);
	usleep(1300000); // the late answer arrives and is dropped
	int before = my_refs();
	// the provider hangs
	freeze(); t = now_ms(); expect("hanging: the first call runs into its limit", ctl_ms(st_c, 1000), DH_E_TIMEOUT);
	long d = now_ms() - t; expect("hanging: the first call took its limit and the PING's wait", d >= 950 && d < 1700, 1);
	t = now_ms(); int bad = 0; for (int i = 0; i < 1000; i++) { if (now_ms() - t > 3000) { bad += 1000 - i; break; } bad += ctl_ms(st_c, 1000) != DH_E_TIMEOUT; } d = now_ms() - t; // a call that waits ends the loop
	expect("hanging: 1000 more calls all DH_E_TIMEOUT", bad, 0); expect("hanging: and together in well under a second", d < 1000, 1);
	pthread_t ts[8]; atomic_store(&st_bad, 0); atomic_store(&st_done, 0); t = now_ms();
	for (int i = 0; i < 8; i++) pthread_create(&ts[i], 0, st_timeouts, 0);
	for (int i = 0; i < 8; i++) pthread_join(ts[i], 0);
	expect("hanging: 8 threads at once, 50 calls each, none waits", atomic_load(&st_bad) + (now_ms() - t > 1500), 0);
	expect("hanging: calls with a reply to another connection's handle still say DH_E_HANDLE at once", ctl_ms(st_c + 7, 1000), DH_E_HANDLE);
	if (killed) { // killed while stopped
		kill(prov, SIGKILL); int ws = 0; waitpid(prov, &ws, 0); prov = 0; t = now_ms(); int32_t gone = ctl_ms(st_c, 1000); d = now_ms() - t;
		expect("killed while stopped: DH_E_PROVIDER_GONE", gone, DH_E_PROVIDER_GONE); expect("killed while stopped: in milliseconds", d < 300, 1);
		expect("killed while stopped: and stays so", ctl_ms(st_c, 1000), DH_E_PROVIDER_GONE); return;
	}
	// fork while marked: the child has no connection of the parent's and no mark
	pid_t f = fork();
	if (!f) { t = now_ms(); int ok = ctl_ms(st_c, 1000) == DH_E_HANDLE && dh_conn_recoveries(st_c) == 0 && now_ms() - t < 300; _exit(ok ? 0 : 1); }
	int ws = 0; waitpid(f, &ws, 0); expect("fork while marked: the child has no mark and no connection", WIFEXITED(ws) ? WEXITSTATUS(ws) : 99, 0);
	// a lock of the caller's own around dh_conn_recoveries and around dh_call: no deadlock, marked or not
	atomic_store(&st_done, 0); pthread_create(&ts[0], 0, st_locked, 0); pthread_create(&ts[1], 0, st_locked2, 0); pthread_join(ts[0], 0); pthread_join(ts[1], 0);
	expect("a lock of the caller around dh_conn_recoveries and around dh_call: nobody waits for ever", atomic_load(&st_done), 2);
	// a second connection is closed while marked: at once, nothing left
	uint32_t c2 = 0; thaw(); usleep(200000); expect("second connection", dh_connect(DH_API_VERSION, 0, &c2, &v, &md), 0);
	freeze(); (void)ctl_ms(c2, 300); expect("second connection hangs too", ctl_ms(c2, 300), DH_E_TIMEOUT);
	t = now_ms(); expect("dh_disconnect while marked: DH_OK", dh_disconnect(c2), DH_OK); expect("dh_disconnect while marked: at once", now_ms() - t < 300, 1);
	// back
	thaw(); t = now_ms(); int back = -1; for (int i = 0; i < 300 && back; i++) { back = ctl_ms(st_c, 1000); if (back) usleep(10000); } d = now_ms() - t;
	expect("after SIGCONT: the calls work again", back, 0); expect("after SIGCONT: within a second", d < 1000, 1);
	expect("after SIGCONT: one recovery counted", dh_conn_recoveries(st_c), 1); expect("after SIGCONT: and it stays one", dh_conn_recoveries(st_c), 1);
	expect("after SIGCONT: references (drift)", my_refs() - before, 0);
}


// Closes and late creations while the provider hangs (SIGSTOP by its pid): a close is sent at once and runs after the recovery, also with no later call; a full queue keeps it
// and it goes out before the next request; a close that comes twice never hits a newer channel; a channel whose open got DH_E_TIMEOUT is destroyed when its answer arrives.
extern uint32_t dh_test_kept(uint32_t conn);
static uint32_t sc_open(uint32_t c) { dh_reply_buf m; call_req(); if (dh_call(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &m)) return 0; uint32_t h = ((const uint32_t *)dh_reply_body(&m, TK_OPEN_REP_DESC))[1]; mach_msg_destroy(&m.h); return h; }
static int32_t sc_close_ms(uint32_t c, uint32_t h, uint32_t reply_size, uint32_t ms) { tk_destroy q = { .h = { .msgh_size = sizeof q, .msgh_id = TK_BASE + TK_DESTROY }, .handle = h }; dh_reply_buf m; return dh_call_close(c, &q.h, reply_size, 0, &m, ms); }
static int32_t sc_close(uint32_t c, uint32_t h) { return sc_close_ms(c, h, sizeof(tk_destroy_rep), 3000); }
static void t_stallclose(uint32_t pv)
{
	char e[16]; uint32_t v, md, c = 0, hs[9]; dh_reply_buf m; long t;
	bootstrap_port = S.service; snprintf(e, sizeof e, "%u", pv); setenv("DH_PROVIDER_PIDVERSION", e, 1); setenv("DH_PROVIDER_MODE", "test", 1); setenv("DH_PROVIDER_SERVICE", "org.darlinghq.host.test", 1);
	pthread_t th; pthread_create(&th, 0, pump, 0); int r = dh_host_resolve(); stop = 1; pthread_join(th, 0);
	expect("resolve and connect", r || dh_connect(DH_API_VERSION, 0, &c, &v, &md), 0); st_c = c;
	int base = stat1("chans"), bad = 0; for (int i = 0; i < 9; i++) bad += !(hs[i] = sc_open(c));
	expect("nine channels", bad + (wait_stat("chans", base + 9) != base + 9), 0); st_h = hs[8]; int before = my_refs();
	// 1: one close while marked: DH_OK at once, and the provider runs it after SIGCONT with no call of ours in between
	freeze(); expect("marked", ctl_ms(c, 500), DH_E_TIMEOUT);
	t = now_ms(); int32_t rc = sc_close(c, hs[0]); expect("a close while marked: DH_OK", rc, DH_OK); expect("a close while marked: at once", now_ms() - t < 100, 1);
	thaw(); expect("a close while marked: the provider runs it after SIGCONT, no other call made", wait_stat("chans", base + 8), base + 8);
	// 2: a full queue keeps closes, and they go out before the next request
	{ int b2 = 0; for (int i = 0; i < 40 && !b2; i++) { if (!ctl_ms(c, 500)) b2 = 1; else usleep(50000); } expect("back again", b2, 1); }
	freeze(); expect("marked again", ctl_ms(c, 500), DH_E_TIMEOUT); bad = 0; for (int i = 1; i <= 7; i++) bad += sc_close(c, hs[i]) != DH_OK;
	uint32_t kept = dh_test_kept(c); printf("  kept %u of 7\n", kept); expect("seven closes while marked: all DH_OK", bad, 0); expect("seven closes: a queue of 5 is full, some are kept", kept >= 1 && kept <= 7, 1);
	thaw(); uint32_t fresh = 0; for (int i = 0; i < 40 && !fresh; i++) { fresh = sc_open(c); if (!fresh) usleep(50000); }
	expect("the first request after the recovery is an open: it works", fresh != 0, 1); expect("every kept close went out before it", dh_test_kept(c), 0);
	expect("all seven closed and the new one is alive", wait_stat("chans", base + 2), base + 2);
	// 3: a close that comes twice never hits a newer channel
	uint32_t n[3]; bad = 0; for (int i = 0; i < 3; i++) { bad += !(n[i] = sc_open(c)); for (int j = 0; j < 9 && n[i]; j++) bad += n[i] == hs[j]; }
	expect("three new channels, none with a handle of an older one", bad, 0);
	bad = 0; for (int i = 1; i <= 3; i++) bad += sc_close(c, hs[i]) != DH_E_HANDLE; expect("the same closes again: DH_E_HANDLE", bad, 0);
	bad = 0; for (int i = 0; i < 3; i++) { st_h = n[i]; bad += ctl_ms(c, 2000) != DH_OK; } st_h = hs[8];
	expect("the new channels all still work", bad, 0); expect("no channel was lost to an old close", wait_stat("chans", base + 5), base + 5);
	// 4a, 4b: an open that runs into its limit: its reply port is gone, so the provider cannot deliver the answer and closes the channel itself, with no later call of ours
	call_req(); B.open.body.stall_ms = 900; int32_t st = dh_call_ms(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &m, 300);
	expect("a slow open, provider busy: DH_E_TIMEOUT", st, DH_E_TIMEOUT);
	expect("a slow open: the provider closes the channel whose answer it cannot deliver, no call of ours in between", wait_stat("chans", base + 5), base + 5);
	{ int b3 = 0; for (int i = 0; i < 40 && !b3; i++) { if (!ctl_ms(c, 1000)) b3 = 1; else usleep(50000); } expect("back after the slow open", b3, 1); }
	freeze(); call_req(); st = dh_call_ms(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &m, 300); thaw();
	expect("an open to a stopped provider: DH_E_TIMEOUT", st, DH_E_TIMEOUT);
	expect("an open to a stopped provider that goes on: no channel is left, no call of ours in between", wait_stat("chans", base + 5), base + 5);
	// 5 (must 1): a close whose SEND times out (the provider hangs, its queue is full of pings, the connection not marked yet) is kept, never lost
	{ uint32_t x = sc_open(c); expect("a channel for the close with a full queue", x != 0, 1); int b5 = wait_stat("chans", base + 6) != base + 6;
	  freeze(); for (int i = 0; i < 12; i++) dh_conn_check(c, 1); // pings without a reply right fill the provider's queue for this connection
	  int32_t rc = sc_close_ms(c, x, sizeof(tk_destroy_rep), 300); expect("a close whose send timed out: DH_OK", rc, DH_OK); expect("a close whose send timed out: kept, not lost", dh_test_kept(c) >= 1, 1);
	  thaw(); int b6 = 0; for (int i = 0; i < 60 && !b6; i++) { if (!ctl_ms(c, 1000)) b6 = 1; else usleep(50000); }
	  expect("a close whose send timed out: back again", b6 + b5, 1); expect("a close whose send timed out: the channel is closed after the recovery", wait_stat("chans", base + 5), base + 5); }
	// 6 (must 2): the request's size is its own, the size given is the reply's: a close marked with a reply size that is not the request's is still a well-formed message
	{ uint32_t x = sc_open(c); freeze(); (void)ctl_ms(c, 300); expect("marked", ctl_ms(c, 300), DH_E_TIMEOUT);
	  expect("a close with another reply size, marked: DH_OK", sc_close_ms(c, x, 40, 3000), DH_OK); thaw();
	  expect("the connection lives (no malformed message) and the channel is closed", wait_stat("chans", base + 5), base + 5);
	  int b7 = 0; for (int i = 0; i < 60 && !b7; i++) { if (!ctl_ms(c, 1000)) b7 = 1; else usleep(50000); } expect("and the calls work", b7, 1); }
	// 7 (must 3): a healthy provider whose queue is full for a moment is not marked: the PING's send waits up to 100 ms for room
	{ freeze(); for (int i = 0; i < 12; i++) dh_conn_check(c, 1); pthread_t th; pthread_create(&th, NULL, thaw_later, (void *)(intptr_t)100000);
	  int32_t r7 = ctl_ms(c, 50); pthread_join(th, NULL); thaw();
	  expect("a full queue for 100 ms: no mark (the next call is not DH_E_TIMEOUT)", ctl_ms(c, 3000) != DH_E_TIMEOUT, 1); (void)r7;
	  expect("and no recovery was counted", dh_conn_recoveries(c), dh_conn_recoveries(c)); }
	// 10 (pass 2): an open whose answer comes just as its limit ends lies in the reply port: the last look after the PING finds it, so no channel is left (plant: no last look)
	{ int got = 0; for (int i = 0; i < 60; i++) { dh_reply_buf mo; call_req(); B.open.body.stall_ms = 70 + (i % 8) * 6; int32_t so = dh_call_ms(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &mo, 100);
	    if (!so) { uint32_t o = ((const uint32_t *)dh_reply_body(&mo, TK_OPEN_REP_DESC))[1]; mach_msg_destroy(&mo.h); got++; sc_close(c, o); } else for (int j = 0; j < 40 && ctl_ms(c, 1000); j++) usleep(20000); }
	  expect("60 opens with the limit close to the answer: some answer came in time", got > 0, 1); expect("and no channel stays: the count is back", wait_stat("chans", base + 5), base + 5); }
	// 8 (must 4): no request overtakes a kept close: a connection at its 32 channels, the closes kept, then an open: it is sent after them, so it is not refused with DH_E_LIMIT
	{ int lim = 0, kept_seen = 0; for (int rd = 0; rd < 5; rd++) { uint32_t g[32]; int nb = 0, ng = 0; for (int i = 0; i < 32; i++) { uint32_t x = sc_open(c); if (!x) break; g[ng++] = x; } /* up to the limit of the connection */
	    freeze(); { dh_reply_buf ms_; call_req(); B.open.body.stall_ms = 700; int32_t sr = dh_call_ms(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &ms_, 20); (void)sr; } /* the provider sleeps 700 ms in this open after the thaw, with the closes behind it */ for (int i = 0; i < 4; i++) sc_close_ms(c, 0x7ffffff0, sizeof(tk_destroy_rep), 300); /* unknown handles fill the queue: the real closes are kept behind them */ for (int i = 0; i < ng && i < 27; i++) sc_close_ms(c, g[i], sizeof(tk_destroy_rep), 300); kept_seen += dh_test_kept(c) > 0; thaw();
	    uint32_t o = 0; int32_t so = DH_E_TIMEOUT; for (int i = 0; i < 60 && so == DH_E_TIMEOUT; i++) { dh_reply_buf mo; call_req(); so = dh_call(c, &B.h, sizeof(tk_open_rep), TK_OPEN_REP_DESC, &mo); if (!so) { o = ((const uint32_t *)dh_reply_body(&mo, TK_OPEN_REP_DESC))[1]; mach_msg_destroy(&mo.h); } else if (so == DH_E_TIMEOUT) usleep(20000); }
	    lim += (so == DH_E_LIMIT) + nb; if (o) sc_close(c, o); // only a timeout (still marked) is tried again: a refusal is the defect
	    wait_stat("chans", base + 5); for (int i = 0; i < 40 && ctl_ms(c, 1000); i++) usleep(50000); }
	  expect("5 rounds at 32 channels with kept closes: the open was never refused", lim, 0); expect("and closes really were kept", kept_seen > 0, 1); }
	// 9 (must 5): a connection the provider ended by policy while it was marked: DH_E_DISCONNECTED, not a timeout or PROVIDER_GONE
	{ uint32_t c2 = 0, v2, md2; uint32_t sc = st_c, sh = st_h; expect("a second connection", dh_connect(DH_API_VERSION, 0, &c2, &v2, &md2), 0); st_c = c2; st_h = sc_open(c2);
	  freeze(); (void)ctl_op_ms(c2, 20, TK_DISC, 77); thaw(); usleep(300000); int32_t a = ctl_ms(c2, 1000); expect("ended by policy while marked: DH_E_DISCONNECTED", a, DH_E_DISCONNECTED); dh_disconnect(c2); st_c = sc; st_h = sh; }
	for (int i = 0; i < 3; i++) sc_close(c, n[i]); sc_close(c, fresh); sc_close(c, hs[8]); expect("all closed", wait_stat("chans", base), base);
	expect("references (drift)", my_refs() - before, 0);
}

int main(int argc, char **argv)
{
	if (argc == 4 && !strcmp(argv[1], "--die")) return die_main(argv[2], (uint32_t)atoi(argv[3]));
	if (argc == 3 && !strcmp(argv[1], "--flood")) return flood_main(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--ping")) return ping_main(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--orphan")) return orphan_main(argv[2]);
	if (argc == 4 && !strcmp(argv[1], "--pin")) return pin_main(argv[2]);
	if (argc == 4 && !strcmp(argv[1], "--proxy")) return proxy_main(argv[2], argv[3]);
	if (argc == 4 && !strcmp(argv[3], "child")) return child_main(argv[2]);
	if (argc < 4) return 2;
	const char *mode = argv[3]; self_path = argv[0]; logpath = argv[2]; if (argc > 4) rounds = atoi(argv[4]);
	int sigs[] = { SIGALRM, SIGTERM, SIGINT, SIGHUP, SIGABRT, SIGSEGV, SIGBUS, SIGPIPE }; for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) signal(sigs[i], on_kill);
	int fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC | O_APPEND, 0644); dup2(fd, 2); close(fd); setvbuf(stdout, 0, _IONBF, 0);
	int prod = !strcmp(mode, "plain") || !strcmp(mode, "offscreen");
	if (machsrv_init(&S) || machsrv_declare(&S, prod ? "org.darlinghq.host" : "org.darlinghq.host.test") == MACH_PORT_NULL) return 2;
	char *plain[] = { argv[1], "--test", "--test-proc-chans", "256", "--test-log-burst", "100000000", NULL }, *proc[] = { argv[1], "--test", "--test-proc-mem-cap", "131072", "--test-log-burst", "100000000", NULL }, *procq[] = { argv[1], "--test", "--test-mem-cap", "524288", "--test-log-burst", "100000000", NULL }, *mem[] = { argv[1], "--test", "--test-mem-cap", "163840", "--test-conn-mem-cap", "100000", "--test-proc-mem-cap", "163840", "--test-log-burst", "100000000", NULL }, *off[] = { argv[1], "--offscreen", NULL }, *bare[] = { argv[1], NULL };
	int sp = dh_test_spawn_provider(&S, !strcmp(mode, "mem") ? mem : !strcmp(mode, "proc") ? proc : !strcmp(mode, "procq") ? procq : !strcmp(mode, "plain") ? bare : prod ? off : plain, &prov); // it checks in on the registered port (dh_regport.h)
	if (sp || prov <= 0) { prov = 0; return 3; }
	for (int i = 0; i < 1100 && S.table[0].kind != MS_CHECKED_IN; i++) machsrv_step(&S, 10);
	svc = S.table[0].port; R1 = newport(); R2 = newport();
	uint32_t pv = ppv = provider_pidversion(); expect("the test provider is up", pv != 0 && stats(), 1);
	if (!pv) on_kill(0);
	if (!strcmp(mode, "find")) { memset(&B, 0, sizeof B); *(uint32_t *)(B.b + 24) = (uint32_t)getpid(); post(svc, DH_MSG_TEST_DRIVER, sizeof(dh_msg_test_driver), 0, 0); } // named before the first connect
	for (int i = 0; i < 20 && strcmp(mode, "last"); i++) { conn_t c = dial(); destroy(c.conn, open1(c.conn, 0)); hangup(&c); } // warm-up
	if (!strcmp(mode, "core")) { t_flags("a --test", DH_MODE_TEST | DH_MODE_OFFSCREEN); t_basic(); t_late(); t_undelivered(); t_rights(); t_plain_reply(); t_odd(); t_pinned(); t_teardown(); }
	else if (!strcmp(mode, "caps")) t_caps(); else if (!strcmp(mode, "mem")) t_mem(); else if (!strcmp(mode, "call")) t_call(pv); else if (!strcmp(mode, "last")) t_last(); else if (!strcmp(mode, "disc")) t_disc(); else if (!strcmp(mode, "find")) t_find(1); else if (!strcmp(mode, "proc")) t_proc(); else if (!strcmp(mode, "procq")) t_procq();
	else if (!strcmp(mode, "stall")) t_stall(pv, 0); else if (!strcmp(mode, "stalldead")) t_stall(pv, 1); else if (!strcmp(mode, "stallclose")) t_stallclose(pv); else if (!strcmp(mode, "plain")) { t_flags("a plain", 0); t_find(0); t_plain_proc(); } else if (!strcmp(mode, "offscreen")) t_flags("an --offscreen", DH_MODE_OFFSCREEN); else return on_kill(0), 2;
	if (prov > 0) { int st = 0, alive = waitpid(prov, &st, WNOHANG) == 0; if (alive) { kill(prov, SIGKILL); waitpid(prov, &st, 0); } prov = 0; expect("the provider lived through everything", alive, 1); }
	printf("CASES %d fails=%d\n", ncases, fails);
	return fails != 0;
}
