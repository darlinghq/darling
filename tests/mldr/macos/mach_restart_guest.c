/* SPDX-License-Identifier: GPL-3.0-only */
/* mach_msg under signals. Built twice from this one file, as a guest on the private libSystem and against the host's, and the
 * two outputs must be equal, except the own_ lines, which hold what only ours does. Nothing is timed: a signal is sent only
 * while the thread is seen to wait, the next one only after the handler ran; libsystem_mach_ext.sh bounds the run with an
 * alarm. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "probes/mach/mach_raw.h"
#pragma clang diagnostic pop

extern int mach_msg(void *msg, int option, u32 send_size, u32 rcv_size, u32 rcv_name, u32 timeout, u32 notify);
extern int mach_port_allocate(u32 task, u32 right, u32 *name);
extern int mach_port_mod_refs(u32 task, u32 name, u32 right, int delta);
extern int mach_port_insert_right(u32 task, u32 name, u32 poly, u32 how);
extern int semaphore_create(u32 task, u32 *sem, int policy, int value);
extern int semaphore_destroy(u32 task, u32 sem);
extern int pthread_create(void **t, const void *attr, void *(*fn)(void *), void *arg);
extern int pthread_join(void *t, void **ret);
extern u32 pthread_mach_thread_np(void *t);
extern void _exit(int status);

enum { SND_INTR_OPT = 0x40, RCV_INTR_OPT = 0x400, RCV_TIMED_OUT = 0x10004003, SIG = 30 /* SIGUSR1 */, ROUNDS = 5 };
typedef struct { hdr_t h; u32 body[20]; } msg_t;

static u32 self;
static int handled, entering, done;
#define GET(v) __atomic_load_n(&(v), __ATOMIC_SEQ_CST)
#define SET(v, x) __atomic_store_n(&(v), (x), __ATOMIC_SEQ_CST)

static void handler(int sig) { (void)sig; }
// The kernel enters here, not at the handler: count, then sigreturn.
static void tramp(void *catcher, int style, int sig, void *info, void *uctx, u64 token)
{
	(void)catcher; (void)sig; (void)info;
	__atomic_add_fetch(&handled, 1, __ATOMIC_SEQ_CST);
	sys(184 /* sigreturn */, (long)uctx, style, (long)token);
	__builtin_trap();
}
static void arm(int flags)
{
	struct { void (*h)(int); void (*t)(void *, int, int, void *, void *, u64); u32 mask; int flags; } act = { handler, tramp, 0, flags };
	sys(46 /* sigaction */, SIG, (long)&act, 0);
}

static void nap(void) { T(N_THREAD_SWITCH, 0, 2 /* wait */, 1); }
static int waiting(u32 thread)
{
	mig_t r;
	u32 a[2] = { 3 /* THREAD_BASIC_INFO */, 10 };
	if (mig(thread, 3612 /* thread_info */, a, sizeof a, &r, MSG2_KOBJ) || r.body[2]) return 0;
	return r.body[4 + 6] == 3; /* run_state == TH_STATE_WAITING */
}
// Up to `rounds` signals, each while the thread waits; stops when the call under test has returned. Returns the signals sent.
static int signal_while_blocked(u32 thread, int rounds)
{
	int n = 0;
	while (!GET(entering)) nap();
	for (; n < rounds; n++) {
		for (int seen = 0; seen < 3 && !GET(done); nap()) seen = waiting(thread) ? seen + 1 : 0;
		if (GET(done)) break;
		int h = GET(handled);
		sys(328 /* __pthread_kill */, thread, SIG, 0);
		while (!GET(done) && GET(handled) == h) nap();
	}
	return n;
}

static struct { msg_t m; int option; u32 ssz, rsz, rn, timeout; int kr; } call;
static void *caller(void *arg)
{
	SET(entering, 1);
	call.kr = mach_msg(&call.m, call.option, call.ssz, call.rsz, call.rn, call.timeout, 0);
	SET(done, 1);
	return arg;
}
static void *start(void)
{
	void *th = 0;
	SET(entering, 0);
	SET(done, 0);
	if (pthread_create(&th, 0, caller, 0)) _exit(9);
	return th;
}

static u32 new_port(int send_refs)
{
	u32 p = 0;
	if (mach_port_allocate(self, RECEIVE, &p)) _exit(8);
	for (int i = 0; i < send_refs; i++)
		if (mach_port_insert_right(self, p, p, MAKE_SEND)) _exit(8);
	return p;
}
static void drop(u32 p) { mach_port_mod_refs(self, p, RECEIVE, -1); }
static long send_refs(u32 name)
{
	mig_t r;
	u32 a[2] = { name, 0 /* send */ };
	if (mig(self, 3207 /* mach_port_get_refs */, a, sizeof a, &r, MSG2_KOBJ) || r.body[2]) return -1;
	return r.body[3];
}
// Send-once rights that exist for a receive right: MIG mach_port_get_attributes, MACH_PORT_RECEIVE_STATUS, mps_sorights.
static long send_once_rights(u32 name)
{
	mig_t r;
	u32 a[3] = { name, 2, 10 };
	if (mig(self, 3217, a, sizeof a, &r, MSG2_KOBJ) || r.body[2]) return -1;
	return r.body[4 + 5];
}
static int send_plain(u32 port, u32 disp, int id)
{
	msg_t m = { { disp, 24, port, 0, 0, id }, { 0 } };
	return mach_msg(&m, O_SEND | O_SEND_TIMEOUT, 24, 0, 0, 2000, 0);
}
static int receive(msg_t *m, u32 port, u32 timeout)
{
	return mach_msg(m, O_RCV | O_RCV_TIMEOUT, 0, sizeof *m, port, timeout, 0);
}

static void result(const char *name, const char *what, long v)
{
	char b[64];
	int i = 0;
	while (*name) b[i++] = *name++;
	b[i++] = '_';
	while (*what) b[i++] = *what++;
	b[i] = 0;
	outn(b, v);
}

// A receive without a timeout, signalled, then given a message.
static void rcv_case(const char *name, int flags, int extra)
{
	u32 q = new_port(1);
	arm(flags);
	call.option = O_RCV | extra; call.ssz = 0; call.rsz = sizeof call.m; call.rn = q;
	call.m.h.id = 0;
	void *th = start();
	int n = signal_while_blocked(pthread_mach_thread_np(th), ROUNDS);
	send_plain(q, COPY_SEND, 0x11);
	pthread_join(th, 0);
	result(name, "kr", call.kr);
	result(name, "id", call.kr ? 0 : call.m.h.id);
	result(name, "signals", n);
	drop(q);
}

// A send to a full queue that carries a moved send right and makes a send-once right, signalled, then drained.
static void send_case(const char *name, int extra)
{
	u32 q = new_port(1), p = new_port(3), r = new_port(0);
	for (int i = 0; i < 5; i++) send_plain(q, COPY_SEND, 0x50); /* the default queue limit */
	arm(0);
	msg_t m = { { COMPLEX | BITS(COPY_SEND, MAKE_ONCE), 40, q, r, 0, 0x77 }, { 1, p, 0, (u32)MOVE_SEND << 16 } };
	call.m = m; call.option = O_SEND | extra; call.ssz = 40; call.rsz = 0; call.rn = 0;
	void *th = start();
	int n = signal_while_blocked(pthread_mach_thread_np(th), ROUNDS);
	long refs_blocked = send_refs(p);
	msg_t in;
	int first = receive(&in, q, 2000); /* makes room */
	pthread_join(th, 0);
	int copies = 0, others = first == 0 && in.h.id == 0x50;
	while (receive(&in, q, 50) == 0) {
		if (in.h.id != 0x77) { others++; continue; }
		copies++;
		result(name, "same_name", in.body[1] == p);
		send_plain(in.h.remote, 18 /* MOVE_SEND_ONCE */, 0x23);
	}
	result(name, "kr", call.kr);
	result(name, "signals", n);
	result(name, "copies", copies);
	result(name, "fillers", others);
	result(name, "refs_blocked", refs_blocked);
	result(name, "refs_end", send_refs(p));
	/* rights the header makes: one of each after any number of restarts. The host's library loses one per restart. */
	char own[32] = "own_";
	for (int i = 0; name[i]; i++) own[4 + i] = name[i];
	result(own, "q_refs", send_refs(q));
	result(own, "r_send_once", send_once_rights(r));
	drop(q); drop(p); drop(r);
}

// Send plus receive, signalled once the request has arrived, so in the receive half.
static void rpc_case(const char *name, int extra)
{
	u32 q = new_port(1), rp = new_port(0);
	arm(0);
	msg_t m = { { BITS(COPY_SEND, MAKE_ONCE), 24, q, rp, 0, 0x21 }, { 0 } };
	call.m = m; call.option = O_SEND | O_RCV | extra; call.ssz = 24; call.rsz = sizeof call.m; call.rn = rp;
	void *th = start();
	msg_t req, again;
	int got = receive(&req, q, 5000);
	int n = signal_while_blocked(pthread_mach_thread_np(th), ROUNDS);
	int sent_again = 0;
	while (receive(&again, q, 100) == 0) {
		sent_again++;
		send_plain(again.h.remote, 18, 0x23);
	}
	send_plain(req.h.remote, 18, 0x22);
	pthread_join(th, 0);
	result(name, "request_kr", got);
	result(name, "kr", call.kr);
	result(name, "id", call.kr ? 0 : call.m.h.id);
	result(name, "signals", n);
	result(name, "sent_again", sent_again);
	drop(q); drop(rp);
}

// A finite timeout holds for the repeated receive too: one signal, no message. The bound below only ends a receive that lost it.
static void timeout_case(void)
{
	u32 q = new_port(1), idle = new_port(0);
	arm(0);
	call.option = O_RCV | O_RCV_TIMEOUT; call.ssz = 0; call.rsz = sizeof call.m; call.rn = q; call.timeout = 3000;
	void *th = start();
	int n = signal_while_blocked(pthread_mach_thread_np(th), 1);
	msg_t in;
	for (int i = 0; i < 100 && !GET(done); i++) receive(&in, idle, 100);
	if (!GET(done)) send_plain(q, COPY_SEND, 0x11);
	pthread_join(th, 0);
	call.timeout = 0;
	result("timeout", "kr", call.kr);
	result("timeout", "signals", n);
	drop(q); drop(idle);
}

static int mig_stop, mig_failed, mig_until;
static void *mig_loop(void *arg)
{
	SET(entering, 1);
	for (int i = 0; i < 3000 || GET(handled) < mig_until; i++) { /* not over before signals arrived */
		u32 s = 0;
		if (semaphore_create(self, &s, 0, 0) || semaphore_destroy(self, s)) SET(mig_failed, GET(mig_failed) + 1);
	}
	SET(mig_stop, 1);
	return arg;
}
// Library calls that are MIG requests to the kernel, under a stream of signals.
static void mig_case(void)
{
	void *th = 0;
	arm(0);
	SET(entering, 0);
	int before = GET(handled);
	mig_until = before + 20;
	if (pthread_create(&th, 0, mig_loop, 0)) _exit(9);
	u32 port = pthread_mach_thread_np(th);
	while (!GET(entering)) nap();
	while (!GET(mig_stop)) {
		int h = GET(handled);
		sys(328, port, SIG, 0);
		while (!GET(mig_stop) && GET(handled) == h) T(N_SWTCH_PRI, 0);
	}
	pthread_join(th, 0);
	outn("mig_signalled", GET(handled) > before);
	outn("mig_failed", GET(mig_failed));
}

int main(void)
{
	self = task_self();
	rcv_case("rcv", 0, 0);
	rcv_case("rcv_sarestart", 2 /* SA_RESTART */, 0);
	rcv_case("rcv_intr", 0, RCV_INTR_OPT);
	rcv_case("rcv_sendintr", 0, SND_INTR_OPT);
	send_case("send", 0);
	send_case("send_intr", SND_INTR_OPT);
	send_case("send_rcvintr", RCV_INTR_OPT);
	rpc_case("rpc", 0);
	rpc_case("rpc_intr", RCV_INTR_OPT);
	rpc_case("rpc_sendintr", SND_INTR_OPT);
	timeout_case();
	mig_case();
	_exit(0);
	return 0;
}
