/* SPDX-License-Identifier: GPL-3.0-only */
/* Standalone unit test compiling dyld-port/rt/rt_mach.c directly at -O2: verifies mach_init, mach_msg queue loopback,
 * kobject MIG query, mach_msg_overwrite in-place vs distinct receive buffer rejection, and the restart after a signal. */
#include <dlfcn.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stddef.h>
#include "../../../src/startup/mldr/macos/libsystem/mach_host_ops.h"

typedef unsigned int port_t;
extern port_t mach_task_self_;
void mach_init(const char **apple);
port_t task_self_trap(void);
unsigned long long mach_absolute_time(void);
int mach_port_allocate(port_t t, int right, port_t *name);
int mach_port_mod_refs(port_t t, port_t name, int right, int delta);
int mach_port_insert_right(port_t t, port_t name, port_t poly, int ptype);
int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify);
int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl);

int rt_errno;

typedef struct { unsigned bits, size, remote, local, voucher; int id; } hdr_t;
enum { O_SEND = 1, O_RCV = 2, O_RCV_TIMEOUT = 0x100, RIGHT_RECEIVE = 1, MAKE_SEND = 20, MAKE_ONCE = 21, COPY_SEND = 19 };
enum { KR_INVALID_ARGUMENT = 4, KR_NOT_SUPPORTED = 46 };

static int g_msg_hits, g_ow_hits;
static void *g_last_ow_rm;
static unsigned g_last_ow_rl;

static int fake_msg(void *msg, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify)
{
	(void)msg; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify;
	g_msg_hits++;
	return 0x2a2a;
}

static int fake_ow(void *msg, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl)
{
	(void)msg; (void)opt; (void)ssz; (void)rsz; (void)rn; (void)to; (void)notify;
	g_ow_hits++;
	g_last_ow_rm = rm;
	g_last_ow_rl = rl;
	return 0x3b3b;
}

static int expect_init_die70(const char **apple)
{
	fflush(NULL);
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		mach_init(apple);
		_exit(0);
	}
	int st = 0;
	if (waitpid(pid, &st, 0) != pid) return -1;
	return (WIFEXITED(st) && WEXITSTATUS(st) == 70) ? 0 : -1;
}

/* ---- restart after a signal. A signal is sent only while the thread is seen to wait, the next one only after the handler ran. */
enum { O_SEND_INTERRUPT = 0x40, O_RCV_INTERRUPT = 0x400, SEND_INTERRUPTED = 0x10000007, RCV_INTERRUPTED = 0x10004005, MOVE_SEND = 17,
	MOVE_ONCE = 18, ROUNDS = 5 };
typedef struct { hdr_t h; unsigned body[20]; } umsg_t;
static int (*host_thread_info)(port_t, int, int *, unsigned *); /* rt_mach.o has a stub of that name */
static int (*host_get_refs)(port_t, port_t, int, unsigned *);
static int (*host_get_attributes)(port_t, port_t, int, int *, unsigned *);
static volatile sig_atomic_t g_signals;
static int g_entering, g_done;
#define GET(v) __atomic_load_n(&(v), __ATOMIC_SEQ_CST)
#define SET(v, x) __atomic_store_n(&(v), (x), __ATOMIC_SEQ_CST)
static struct { umsg_t m, out; int opt, kr, overwrite; unsigned ssz, rsz, to; port_t rn; } g_call;

static void on_signal(int sig) { (void)sig; g_signals++; }
static void *caller(void *arg)
{
	SET(g_entering, 1);
	g_call.kr = g_call.overwrite
		? mach_msg_overwrite(&g_call.m, g_call.opt, g_call.ssz, g_call.rsz, g_call.rn, g_call.to, 0, &g_call.out, 0)
		: mach_msg(&g_call.m, g_call.opt, g_call.ssz, g_call.rsz, g_call.rn, g_call.to, 0);
	SET(g_done, 1);
	return arg;
}
static int waiting(pthread_t th)
{
	int info[10];
	unsigned n = 10;
	return host_thread_info(pthread_mach_thread_np(th), 3 /* THREAD_BASIC_INFO */, info, &n) == 0 && info[6] == 3 /* waiting */;
}
static int signal_while_blocked(pthread_t th, int rounds)
{
	int n = 0;
	while (!GET(g_entering)) sched_yield();
	for (; n < rounds; n++) {
		for (int seen = 0; seen < 3 && !GET(g_done); usleep(1000)) seen = waiting(th) ? seen + 1 : 0;
		if (GET(g_done)) break;
		int h = g_signals;
		pthread_kill(th, SIGUSR1);
		while (!GET(g_done) && g_signals == h) sched_yield();
	}
	return n;
}
static pthread_t start_call(void)
{
	pthread_t th;
	SET(g_entering, 0);
	SET(g_done, 0);
	if (pthread_create(&th, 0, caller, 0)) _exit(90);
	return th;
}
static port_t new_port(int send_refs)
{
	port_t p = 0;
	if (mach_port_allocate(mach_task_self_, RIGHT_RECEIVE, &p)) _exit(91);
	for (int i = 0; i < send_refs; i++)
		if (mach_port_insert_right(mach_task_self_, p, p, MAKE_SEND)) _exit(91);
	return p;
}
static void drop(port_t p) { mach_port_mod_refs(mach_task_self_, p, RIGHT_RECEIVE, -1); }
static unsigned send_refs(port_t p)
{
	unsigned n = 0;
	return host_get_refs(mach_task_self_, p, 0, &n) ? ~0u : n;
}
/* send-once rights that exist for a receive right: MACH_PORT_RECEIVE_STATUS, mps_sorights */
static int send_once_rights(port_t p)
{
	int st[10];
	unsigned n = 10;
	return host_get_attributes(mach_task_self_, p, 2, st, &n) ? -1 : st[5];
}
static int receive(umsg_t *m, port_t q, unsigned ms) { return mach_msg(m, O_RCV | O_RCV_TIMEOUT, 0, sizeof *m, q, ms, 0); }
static int send_plain(port_t to, unsigned disp, int id)
{
	umsg_t m = { .h = { disp, 24, to, 0, 0, id } };
	return mach_msg(&m, O_SEND, 24, 0, 0, 0, 0);
}

/* receive without a timeout: extra is the caller's option bits, interrupted the expected outcome */
static int rcv_case(int extra, int interrupted)
{
	port_t q = new_port(1);
	memset(&g_call, 0, sizeof g_call);
	g_call.opt = O_RCV | extra; g_call.rsz = sizeof g_call.m; g_call.rn = q;
	pthread_t th = start_call();
	int n = signal_while_blocked(th, ROUNDS);
	send_plain(q, COPY_SEND, 0x11);
	pthread_join(th, 0);
	drop(q);
	if (interrupted) return g_call.kr == RCV_INTERRUPTED && n == 1;
	return g_call.kr == 0 && g_call.m.h.id == 0x11 && n == ROUNDS;
}
/* send to a full queue carrying a moved send right and making a send-once right. overwrite: 1 = called as mach_msg_overwrite */
static int send_case(int extra, int interrupted, int overwrite)
{
	port_t q = new_port(1), p = new_port(3), r = new_port(0);
	for (int i = 0; i < 5; i++) send_plain(q, COPY_SEND, 0x50);
	memset(&g_call, 0, sizeof g_call);
	umsg_t m = { .h = { 0x80000000u | COPY_SEND | (MAKE_ONCE << 8), 40, q, r, 0, 0x77 }, .body = { 1, p, 0, (unsigned)MOVE_SEND << 16 } };
	g_call.m = m; g_call.opt = O_SEND | extra; g_call.ssz = 40; g_call.overwrite = overwrite; g_call.rsz = overwrite ? sizeof g_call.out : 0;
	pthread_t th = start_call();
	int n = signal_while_blocked(th, ROUNDS);
	umsg_t in;
	int first = receive(&in, q, 2000);
	pthread_join(th, 0);
	int copies = 0, fillers = first == 0 && in.h.id == 0x50, same = 1;
	while (receive(&in, q, 50) == 0) {
		if (in.h.id != 0x77) { fillers++; continue; }
		copies++;
		same &= in.body[1] == p;
		send_plain(in.h.remote, MOVE_ONCE, 0x23);
	}
	unsigned refs = send_refs(p), q_refs = send_refs(q);
	int once = send_once_rights(r);
	drop(q); drop(p); drop(r);
	if (refs != 3 || fillers != 5) return 0;
	/* a restart that sends the first header again leaks one of each per signal */
	if (!interrupted && (q_refs != 1 || once != 1)) return 0;
	if (interrupted) return g_call.kr == SEND_INTERRUPTED && n == 1 && copies == 0;
	return g_call.kr == 0 && n == ROUNDS && copies == 1 && same;
}
/* send plus receive, signalled after the request arrived. limit: 0 = mach_msg, else mach_msg_overwrite's receive limit */
static int rpc_case(int extra, int interrupted, unsigned limit)
{
	port_t q = new_port(1), rp = new_port(0);
	memset(&g_call, 0, sizeof g_call);
	umsg_t m = { .h = { COPY_SEND | (MAKE_ONCE << 8), 48, q, rp, 0, 0x21 } };
	g_call.m = m; g_call.opt = O_SEND | O_RCV | extra; g_call.ssz = 48; g_call.rsz = sizeof g_call.m; g_call.rn = rp;
	g_call.overwrite = limit != 0;
	if (limit) g_call.rsz = limit;
	pthread_t th = start_call();
	umsg_t req, again;
	int got = receive(&req, q, 5000);
	int n = signal_while_blocked(th, ROUNDS);
	int sent_again = 0;
	while (receive(&again, q, 100) == 0) {
		sent_again++;
		send_plain(again.h.remote, MOVE_ONCE, 0x23);
	}
	send_plain(req.h.remote, MOVE_ONCE, 0x22);
	pthread_join(th, 0);
	drop(q); drop(rp);
	if (got || sent_again) return 0;
	if (interrupted) return g_call.kr == RCV_INTERRUPTED && n == 1;
	return g_call.kr == 0 && (limit ? g_call.out.h.id : g_call.m.h.id) == 0x22 && n == ROUNDS;
}
/* a finite timeout holds for the repeated receive too: one signal, no message; the bound only ends a receive that lost it */
static int timeout_case(void)
{
	port_t q = new_port(1), idle = new_port(0);
	memset(&g_call, 0, sizeof g_call);
	g_call.opt = O_RCV | O_RCV_TIMEOUT; g_call.rsz = sizeof g_call.m; g_call.rn = q; g_call.to = 3000;
	pthread_t th = start_call();
	int n = signal_while_blocked(th, 1);
	umsg_t in;
	for (int i = 0; i < 100 && !GET(g_done); i++) receive(&in, idle, 100);
	if (!GET(g_done)) send_plain(q, COPY_SEND, 0x11);
	pthread_join(th, 0);
	drop(q); drop(idle);
	return g_call.kr == 0x10004003 && n == 1;
}
/* 0, or the exit code naming the first failed case */
static int restart_cases(void *libsys)
{
	host_thread_info = (int (*)(port_t, int, int *, unsigned *))dlsym(libsys, "thread_info");
	host_get_refs = (int (*)(port_t, port_t, int, unsigned *))dlsym(libsys, "mach_port_get_refs");
	host_get_attributes = (int (*)(port_t, port_t, int, int *, unsigned *))dlsym(libsys, "mach_port_get_attributes");
	if (!host_thread_info || !host_get_refs || !host_get_attributes) return 50;
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_signal;
	if (sigaction(SIGUSR1, &sa, 0)) return 51;
	if (!rcv_case(0, 0)) return 52;
	if (!rcv_case(O_SEND_INTERRUPT, 0)) return 53;
	if (!rcv_case(O_RCV_INTERRUPT, 1)) return 54;
	if (!send_case(0, 0, 0)) return 55;
	if (!send_case(O_RCV_INTERRUPT, 0, 0)) return 56;
	if (!send_case(O_SEND_INTERRUPT, 1, 0)) return 57;
	if (!send_case(0, 0, 1)) return 58;
	if (!rpc_case(0, 0, 0)) return 59;
	if (!rpc_case(O_SEND_INTERRUPT, 0, 0)) return 60;
	if (!rpc_case(O_RCV_INTERRUPT, 1, 0)) return 61;
	if (!rpc_case(0, 0, sizeof g_call.out)) return 62; /* limit >= ssz: staged in the receive buffer */
	if (!rpc_case(0, 0, 40)) return 63; /* limit < ssz: staged on the stack */
	if (!timeout_case()) return 64;
	return 0;
}

int main(void)
{
	const char *apple[1] = { 0 };
	mach_init(apple);
	if (!mach_task_self_ || mach_task_self_ != task_self_trap()) return 2;

	port_t t = mach_task_self_, q = 0;
	if (mach_port_allocate(t, RIGHT_RECEIVE, &q)) return 3;
	if (mach_port_insert_right(t, q, q, MAKE_SEND)) return 4;

	struct { hdr_t h; unsigned val, pad[8]; } m;
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x1234; m.val = 0xfeedfaceu;
	if (mach_msg(&m, O_SEND, 28, 0, 0, 0, 0)) return 5;
	memset(&m, 0, sizeof m);
	if (mach_msg(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0)) return 6;
	if (m.h.id != 0x1234 || m.val != 0xfeedfaceu) return 7;

	/* Kobject MIG call (task_get_special_port bootstrap=4): exercises dest_class() M_CLASS_KOBJECT path. */
	port_t rp = 0;
	if (mach_port_allocate(t, RIGHT_RECEIVE, &rp)) return 8;
	struct { hdr_t h; unsigned ndr0, ndr1, which, pad[16]; } km;
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	if (mach_msg(&km, O_SEND | O_RCV | O_RCV_TIMEOUT, 36, sizeof km, rp, 2000, 0)) return 9;
	if (!(km.h.bits & 0x80000000u) || !km.ndr1) return 10;
	/* Kobject send-only call with rsz > 0 and valid local port promotes to send+rcv without SIGKILL. */
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	if (mach_msg(&km, O_SEND | O_RCV_TIMEOUT, 36, sizeof km, 0, 2000, 0)) return 18;
	if (!(km.h.bits & 0x80000000u) || !km.ndr1) return 19;

	/* Null send buffer, undersized complex send, and send-only kobject without rcv must return KR_INVALID_ARGUMENT. */
	if (mach_msg(0, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 11;
	struct { hdr_t h; unsigned pad[8]; } badk;
	memset(&badk, 0, sizeof badk);
	badk.h.bits = 0x80000000u | COPY_SEND; badk.h.size = 24; badk.h.remote = q;
	if (mach_msg(&badk, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 17;
	memset(&badk, 0, sizeof badk);
	badk.h.bits = COPY_SEND; badk.h.size = 24; badk.h.remote = t;
	if (mach_msg(&badk, O_SEND, 24, 0, 0, 0, 0) != KR_INVALID_ARGUMENT) return 12;

	/* mach_msg_overwrite: separate receive buffer (rm != m), plus rm == m and rm == 0. */
	unsigned alt[24];
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x54; m.val = 0x11223344u;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 13;
	memset(&m, 0xaa, sizeof m);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof alt, q, 1000, 0, alt, 0)) return 32;
	if (alt[5] != 0x54 || alt[6] != 0x11223344u || m.h.bits != 0xaaaaaaaau || m.val != 0xaaaaaaaau) return 33;

	/* Send+Rcv with rm != m and limit >= ssz: kobject MIG 3409 leaves send buffer km byte-identical. */
	memset(&km, 0, sizeof km);
	km.h.bits = COPY_SEND | (MAKE_ONCE << 8);
	km.h.size = 36; km.h.remote = t; km.h.local = rp; km.h.id = 3409;
	km.ndr1 = 1; km.which = 4;
	unsigned char km_orig[sizeof km];
	memcpy(km_orig, &km, sizeof km);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&km, O_SEND | O_RCV | O_RCV_TIMEOUT, 36, sizeof alt, rp, 2000, 0, alt, 0)) return 34;
	if (memcmp(&km, km_orig, sizeof km) != 0) return 35;
	if (!(alt[0] & 0x80000000u) || !alt[7]) return 36;

	/* Send+Rcv with rm != m and limit < ssz (ssz = 64 <= 4096, limit = 48): queue 32B first so reply fits in 48B. */
	struct { hdr_t h; unsigned val, pad[9]; } big;
	memset(&big, 0, sizeof big);
	big.h.bits = COPY_SEND; big.h.size = 32; big.h.remote = q; big.h.id = 0x57; big.val = 0x55aa55aau;
	if (mach_msg_overwrite(&big, O_SEND, 32, 0, 0, 0, 0, 0, 0)) return 37;
	memset(&big, 0, sizeof big);
	memset(big.pad, 0x33, sizeof big.pad);
	big.h.bits = COPY_SEND; big.h.size = 64; big.h.remote = q; big.h.id = 0x58; big.val = 0x12345678u;
	unsigned char big_orig[sizeof big];
	memcpy(big_orig, &big, sizeof big);
	memset(alt, 0, sizeof alt);
	if (mach_msg_overwrite(&big, O_SEND | O_RCV | O_RCV_TIMEOUT, 64, 48, q, 1000, 0, alt, 0)) return 38;
	if (memcmp(&big, big_orig, sizeof big) != 0) return 39;
	if (alt[5] != 0x57 || alt[6] != 0x55aa55aau) return 41;
	/* Drain the 64B message we just sent so the queue is clean for subsequent rm == m checks (64B + 8B trailer). */
	if (mach_msg(alt, O_RCV | O_RCV_TIMEOUT, 0, sizeof alt, q, 1000, 0)) return 42;

	/* Send+Rcv with rm != m, limit < ssz, and ssz > 4096: refused with KR_NOT_SUPPORTED. */
	if (mach_msg_overwrite(&big, O_SEND | O_RCV, 4100, 48, q, 0, 0, alt, 0) != KR_NOT_SUPPORTED) return 40;

	/* rm == m and rm == 0: the same limit, the fourth argument. */
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x55; m.val = 0xcafebabeu;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 14;
	memset(&m, 0, sizeof m);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0, &m, 4)) return 15;
	if (m.h.id != 0x55 || m.val != 0xcafebabeu) return 16;
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x56; m.val = 0xdeadbeefu;
	if (mach_msg_overwrite(&m, O_SEND, 28, 0, 0, 0, 0, 0, 0)) return 20;
	if (mach_msg_overwrite(&m, O_RCV | 0x4 | O_RCV_TIMEOUT, 0, 4, q, 1000, 0, &m, sizeof m) == 0) return 21;
	memset(&m, 0, sizeof m);
	if (mach_msg_overwrite(&m, O_RCV | O_RCV_TIMEOUT, 0, sizeof m, q, 1000, 0, 0, 4)) return 22;
	if (m.h.id != 0x56 || m.val != 0xdeadbeefu) return 23;

	/* as dyld2.cpp calls it: a reply buffer of header plus largest trailer, its size fourth, 0 last. First a message that fits it,
	 * then one larger than it, with the reply already queued. */
	unsigned char reply[24 + 68];
	memset(&m, 0, sizeof m);
	m.h.bits = COPY_SEND; m.h.size = 28; m.h.remote = q; m.h.id = 0x59; m.val = 0x59595959u;
	if (mach_msg_overwrite(&m, O_SEND | O_RCV, m.h.size, sizeof reply, q, 0, 0, reply, 0)) return 43;
	if (((hdr_t *)reply)->id != 0x59) return 44;
	static struct { hdr_t h; unsigned pad[40]; } large;
	large.h.bits = COPY_SEND; large.h.size = sizeof large; large.h.remote = q; large.h.id = 0x5b;
	if (send_plain(q, COPY_SEND, 0x5a)) return 45;
	if (mach_msg_overwrite(&large, O_SEND | O_RCV, sizeof large, sizeof reply, q, 0, 0, reply, 0)) return 46;
	if (((hdr_t *)reply)->id != 0x5a) return 47;
	static unsigned drain[64];
	if (mach_msg(drain, O_RCV | O_RCV_TIMEOUT, 0, sizeof drain, q, 1000, 0)) return 48;

	mach_port_mod_refs(t, rp, RIGHT_RECEIVE, -1);
	mach_port_mod_refs(t, q, RIGHT_RECEIVE, -1);

	/* Host fallback ops table via apple[] ("darling_mach_ops=0x..." + "darling_mach_mode=fallback"). */
	_Static_assert(offsetof(struct darling_mach_host_ops, mach_msg_fn) == 8 &&
		offsetof(struct darling_mach_host_ops, mach_msg_overwrite_fn) == 16, "host ops layout drifted from rt_mach.c");
	struct darling_mach_host_ops fake = { .magic = DARLING_MACH_HOST_OPS_MAGIC, .version = DARLING_MACH_HOST_OPS_VER, .mach_msg_fn = (void *)fake_msg, .mach_msg_overwrite_fn = (void *)fake_ow };
	char ops_str[64];
	snprintf(ops_str, sizeof ops_str, "darling_mach_ops=0x%llx", (unsigned long long)(uintptr_t)&fake);
	const char *fb_apple[3] = { ops_str, "darling_mach_mode=fallback", 0 };
	mach_init(fb_apple);
	if (mach_msg(&m, O_SEND, 28, 0, 0, 0, 0) != 0x2a2a || g_msg_hits != 1) return 24;
	if (mach_msg_overwrite(&m, O_RCV, 0, sizeof m, q, 0, 0, alt, sizeof alt) != 0x3b3b ||
	    g_ow_hits != 1 || g_last_ow_rm != alt || g_last_ow_rl != sizeof alt) return 25;

	/* mach_msg_overwrite_fn == NULL: rejected at init, never a silent raw-trap fallback. */
	fake.mach_msg_overwrite_fn = NULL;
	if (expect_init_die70(fb_apple) != 0) return 29;
	fake.mach_msg_overwrite_fn = (void *)fake_ow;

	/* Negative fallback controls: missing ops or bad mode must exit 70 loudly. */
	const char *no_ops[2] = { "darling_mach_mode=fallback", 0 };
	if (expect_init_die70(no_ops) != 0) return 26;
	fake.magic = 0xdeadbeefu;
	if (expect_init_die70(fb_apple) != 0) return 27;
	const char *bad_mode[2] = { "darling_mach_mode=bogus", 0 };
	if (expect_init_die70(bad_mode) != 0) return 28;

	const char *rst[1] = { 0 };
	mach_init(rst);

	/* mach_absolute_time must match host sleep-adjusted uptime (trap -3, not raw cntvct_el0). */
	void *ls = dlopen("/usr/lib/libSystem.B.dylib", RTLD_NOW);
	unsigned long long (*host_abs)(void) = ls ? (unsigned long long (*)(void))dlsym(ls, "mach_absolute_time") : NULL;
	if (!ls || !host_abs) return 31;
	unsigned long long h0 = host_abs();
	unsigned long long g = mach_absolute_time();
	unsigned long long h1 = host_abs();
	if (!g || g < h0 || g > h1) return 30;
	return restart_cases(ls);
}
