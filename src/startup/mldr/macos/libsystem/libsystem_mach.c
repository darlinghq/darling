// SPDX-License-Identifier: GPL-3.0-only
// Self ports, port lifecycle, vm_allocate, mach_msg and the special-port calls for the private libSystem: wrappers over the Mach
// traps. Interface facts only, see PROVENANCE.md. Runtime state stays in .bss so -init_offsets has zero rebase opcodes.
#include "mach_msg.h"
#include "mach_host_ops.h"

typedef int kern_return_t;
typedef mach_u32 mach_port_t;

mach_port_t mach_task_self_ = 0;
mach_port_t bootstrap_port = 0;
unsigned long vm_page_size = 16384;
unsigned char NDR_record[8] = { 0, 0, 0, 0, 1, 0, 0, 0 };
static const struct darling_mach_host_ops *g_host_ops;
static int g_use_fallback;

mach_port_t mach_task_self(void) { return (mach_port_t)MACH_T1(MACH_N_TASK_SELF, 0); }
mach_port_t mach_thread_self(void) { return (mach_port_t)MACH_T1(MACH_N_THREAD_SELF, 0); }
mach_port_t mach_host_self(void) { return (mach_port_t)MACH_T1(MACH_N_HOST_SELF, 0); }
mach_port_t mach_reply_port(void) { return (mach_port_t)MACH_T1(MACH_N_REPLY_PORT, 0); }

kern_return_t mach_port_allocate(mach_port_t task, mach_u32 right, mach_port_t *name)
{
	return (kern_return_t)MACH_T3(MACH_N_PORT_ALLOCATE, task, right, name);
}
kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name) { return (kern_return_t)MACH_T2(MACH_N_PORT_DEALLOCATE, task, name); }
kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, mach_u32 right, int delta)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_MOD_REFS, task, name, right, delta);
}
kern_return_t mach_port_insert_right(mach_port_t task, mach_port_t name, mach_port_t poly, mach_u32 how)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_INSERT_RIGHT, task, name, poly, how);
}
kern_return_t mach_port_construct(mach_port_t task, const void *options, mach_u64 context, mach_port_t *name)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_CONSTRUCT, task, options, context, name);
}
kern_return_t mach_port_destruct(mach_port_t task, mach_port_t name, int srdelta, mach_u64 guard)
{
	return (kern_return_t)MACH_T4(MACH_N_PORT_DESTRUCT, task, name, srdelta, guard);
}

kern_return_t vm_allocate(mach_port_t task, mach_u64 *addr, mach_u64 size, int flags) { return mach_vm_allocate_trap(task, addr, size, flags); }
kern_return_t vm_deallocate(mach_port_t task, mach_u64 addr, mach_u64 size) { return (kern_return_t)MACH_T3(MACH_N_VM_DEALLOCATE, task, addr, size); }

struct mach_timebase_info_data { mach_u32 numer, denom; };
struct mach_ts { mach_u32 tv_sec; int tv_nsec; };

kern_return_t mach_timebase_info(struct mach_timebase_info_data *info)
{
	return (kern_return_t)MACH_T1(MACH_N_TIMEBASE_INFO, info);
}

static mach_u64 read_cntvct(void)
{
	mach_u64 v;
	__asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(v));
	return v;
}

// Trap -3 returns sleep-adjusted uptime ticks from the kernel (matching host mach_absolute_time()
// without commpage access); mach_continuous_time() reads raw cntvct_el0.
mach_u64 mach_absolute_time(void) { return (mach_u64)MACH_T1(MACH_N_ABSOLUTE_TIME, 0); }
mach_u64 mach_continuous_time(void) { return read_cntvct(); }

kern_return_t thread_switch(mach_port_t thread_name, int option, mach_u32 option_time)
{
	return (kern_return_t)MACH_T3(MACH_N_THREAD_SWITCH, thread_name, option, option_time);
}

kern_return_t semaphore_signal(mach_port_t sem) { return (kern_return_t)MACH_T1(MACH_N_SEMAPHORE_SIGNAL, sem); }
kern_return_t semaphore_wait(mach_port_t sem) { return (kern_return_t)MACH_T1(MACH_N_SEMAPHORE_WAIT, sem); }
kern_return_t semaphore_timedwait(mach_port_t sem, struct mach_ts wait_time)
{
	return (kern_return_t)MACH_T3(MACH_N_SEMAPHORE_TIMEDWAIT, sem, wait_time.tv_sec, wait_time.tv_nsec);
}

// ---- MIG calls to kernel objects (task, host ports)
enum {
	MIG_KOBJECT = 3230, MIG_TASK_GET_SPECIAL = 3409, MIG_TASK_SET_SPECIAL = 3410,
	MIG_SEM_CREATE = 3418, MIG_SEM_DESTROY = 3419, KOBJECT_NONE = 0xffffffffu, KR_INVALID_ARGUMENT = 4
};
typedef struct { mach_hdr_t h; mach_u32 body[24]; } mig_msg_t;

// One request/reply to a kernel object: the request is in *m (header filled here), the reply replaces it. Returns the mach_msg result.
static int mig_call(mach_port_t dest, int id, mig_msg_t *m, mach_u32 size, int complex)
{
	mach_port_t rp = mach_reply_port();
	m->h.bits = (complex ? MACH_BITS_COMPLEX : 0) | MACH_DISP_COPY_SEND | (MACH_DISP_MAKE_ONCE << 8);
	m->h.size = size; m->h.remote = dest; m->h.local = rp; m->h.voucher = 0; m->h.id = id;
	int kr = mach_msg2_trap(m, MACH_OPT_SEND | MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_KOBJECT, size, sizeof *m, rp, 2000);
	mach_port_mod_refs(mach_task_self(), rp, MACH_RIGHT_RECEIVE, -1);
	return kr;
}
static void ndr(mig_msg_t *m) { m->body[0] = 0; m->body[1] = 1; } // NDR record: little endian

// Class for a send to `dest`: a plain message queue reports type ~0, anything else is a kernel object (observed: mach_port_kobject
// on queue, task, thread and host ports gives ~0, 2, 1, 3). A failed query is treated as a queue: the send then reports the bad name.
static mach_u64 dest_class(mach_port_t dest)
{
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = dest;
	if (mig_call(mach_task_self(), MIG_KOBJECT, &m, sizeof(mach_hdr_t) + 12, 0) || m.h.size < 40 || m.body[2]) return MACH_CLASS_QUEUE;
	return m.body[3] == KOBJECT_NONE ? MACH_CLASS_QUEUE : MACH_CLASS_KOBJECT;
}

kern_return_t mach_msg(void *msg, int option, mach_u32 send_size, mach_u32 rcv_size, mach_port_t rcv_name, mach_u32 timeout, mach_port_t notify)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->mach_msg_fn(msg, option, send_size, rcv_size, rcv_name, timeout, notify);
	mach_u64 cls = MACH_CLASS_QUEUE;
	(void)notify;
	if (option & MACH_OPT_SEND) cls = dest_class(((mach_hdr_t *)msg)->remote);
	// our choice: a kernel object is killed on a send-only call, so the reply is always received (from the message's reply port)
	if (cls == MACH_CLASS_KOBJECT && !(option & MACH_OPT_RCV)) {
		if (!rcv_size || !((mach_hdr_t *)msg)->local) return KR_INVALID_ARGUMENT;
		option |= MACH_OPT_RCV; rcv_name = ((mach_hdr_t *)msg)->local;
	}
	return mach_msg2_trap(msg, (mach_u64)(mach_u32)option | cls, send_size, rcv_size, rcv_name, timeout);
}

kern_return_t task_get_special_port(mach_port_t task, int which, mach_port_t *port)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->task_get_special_port_fn(task, which, port);
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = which;
	int kr = mig_call(task, MIG_TASK_GET_SPECIAL, &m, sizeof(mach_hdr_t) + 12, 0);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) { *port = m.body[1]; return 0; } // reply: count, descriptor {name, ...}
	return (kern_return_t)m.body[2];
}

kern_return_t task_set_special_port(mach_port_t task, int which, mach_port_t port)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->task_set_special_port_fn(task, which, port);
	mig_msg_t m = { { 0 } };
	m.body[0] = 1; m.body[1] = port; m.body[2] = 0; m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16; // one port descriptor
	m.body[4] = 0; m.body[5] = 1; m.body[6] = which;
	int kr = mig_call(task, MIG_TASK_SET_SPECIAL, &m, sizeof(mach_hdr_t) + 28, 1);
	return kr ? kr : (kern_return_t)m.body[2];
}

kern_return_t semaphore_create(mach_port_t task, mach_port_t *semaphore, int policy, int value)
{
	if (!semaphore) return KR_INVALID_ARGUMENT;
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = (mach_u32)policy; m.body[3] = (mach_u32)value;
	int kr = mig_call(task, MIG_SEM_CREATE, &m, sizeof(mach_hdr_t) + 16, 0);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) { *semaphore = m.body[1]; return 0; }
	return (kern_return_t)m.body[2];
}

kern_return_t semaphore_destroy(mach_port_t task, mach_port_t semaphore)
{
	mig_msg_t m = { { 0 } };
	m.body[0] = 1; m.body[1] = semaphore; m.body[2] = 0; m.body[3] = (mach_u32)MACH_DISP_MOVE_SEND << 16;
	int kr = mig_call(task, MIG_SEM_DESTROY, &m, sizeof(mach_hdr_t) + 16, 1);
	return kr ? kr : (kern_return_t)m.body[2];
}

// ---- self-test (D4): the mach_msg2 layout is per kernel release, so a loopback runs in a forked child. A wrong layout is a SIGKILL
// of the child, which this reports loudly (naming the kernel build) and exits 70, instead of the guest dying silently later.
extern long write(int, const void *, unsigned long);
extern void _exit(int);

// BSD syscall: x0 is the result, or the errno when the carry flag is set (*err = 1); *x1 gets x1 (fork reports the child there).
static long bsd(long n, long a, long b, long c, long d, long e, long *x1, int *err)
{
	register long x0 __asm__("x0") = a, r1 __asm__("x1") = b, x2 __asm__("x2") = c, x3 __asm__("x3") = d, x4 __asm__("x4") = e, x16 __asm__("x16") = n;
	long cf;
	__asm__ volatile("svc #0x80\n\tcset %2, cs" : "+r"(x0), "+r"(r1), "=r"(cf) : "r"(x2), "r"(x3), "r"(x4), "r"(x16) : "memory", "cc");
	if (x1) *x1 = r1;
	if (err) *err = (int)cf;
	return x0;
}

static int selftest_child(void)
{
	mach_port_t t = mach_task_self(), p = 0, q = 0;
	if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p) || mach_port_insert_right(t, p, p, 20)) return 1;
	struct { mach_hdr_t h; mach_u32 v, pad[16]; } m = { { 0 } };
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = p; m.h.id = 77; m.v = 0x5e1f7e57;
	if (mach_msg2_trap(&m, MACH_OPT_SEND | MACH_CLASS_QUEUE, m.h.size, 0, 0, 0)) return 1;
	m.v = 0; m.h.id = 0;
	if (mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, p, 1000) ||
	    m.h.id != 77 || m.v != 0x5e1f7e57) return 1;

	/* 2. queue timeout on empty port */
	if (mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, p, 1) != 0x10004003) return 2;

	/* 3. complex port-descriptor message over queue */
	if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &q) || mach_port_insert_right(t, q, q, 20)) return 3;
	struct { mach_hdr_t h; mach_u32 ndesc, name, pad1, disp, pad[16]; } cm = { { 0 } };
	cm.h.bits = MACH_BITS_COMPLEX | MACH_DISP_COPY_SEND;
	cm.h.size = sizeof(mach_hdr_t) + 16;
	cm.h.remote = p;
	cm.h.id = 88;
	cm.ndesc = 1;
	cm.name = q;
	cm.disp = (mach_u32)MACH_DISP_COPY_SEND << 16;
	if (mach_msg2_trap(&cm, MACH_OPT_SEND | MACH_CLASS_QUEUE, cm.h.size, 0, 0, 0)) return 3;
	cm.ndesc = 0; cm.name = 0;
	if (mach_msg2_trap(&cm, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof cm, p, 1000) ||
	    !(cm.h.bits & MACH_BITS_COMPLEX) || cm.ndesc != 1 || !cm.name) return 3;
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = cm.name; m.h.local = 0; m.h.id = 89; m.v = 0x4d334f4b;
	if (mach_msg2_trap(&m, MACH_OPT_SEND | MACH_CLASS_QUEUE, m.h.size, 0, 0, 0)) return 3;
	m.v = 0; m.h.id = 0;
	if (mach_msg2_trap(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT | MACH_CLASS_QUEUE, 0, sizeof m, q, 1000) ||
	    m.h.id != 89 || m.v != 0x4d334f4b) return 3;

	/* 4. kobject MIG 3230 classification + 5. MIG 3409 task_get_special_port (raw trap -47 even if fallback active) */
	if (dest_class(t) != MACH_CLASS_KOBJECT || dest_class(p) != MACH_CLASS_QUEUE) return 4;
	mig_msg_t sm = { { 0 } };
	ndr(&sm); sm.body[2] = 4;
	if (mig_call(t, MIG_TASK_GET_SPECIAL, &sm, sizeof(mach_hdr_t) + 12, 0) ||
	    !(sm.h.bits & MACH_BITS_COMPLEX) || !sm.body[1]) return 5;
	return 0;
}

static void say(const char *s)
{
	unsigned long n = 0;
	while (s[n]) n++;
	write(2, s, n);
}

static int eq_str(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static const char *after_prefix(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return s; }

static const struct darling_mach_host_ops *parse_host_ops(const char *s)
{
	if (!s || s[0] != '0' || s[1] != 'x' || !s[2]) return 0;
	mach_u64 v = 0;
	int n = 0;
	for (const char *c = s + 2; *c; c++, n++) {
		mach_u64 d;
		if (*c >= '0' && *c <= '9') d = (mach_u64)(*c - '0');
		else if (*c >= 'a' && *c <= 'f') d = (mach_u64)(*c - 'a' + 10);
		else if (*c >= 'A' && *c <= 'F') d = (mach_u64)(*c - 'A' + 10);
		else return 0;
		if (n >= 16) return 0;
		v = (v << 4) | d;
	}
	if (!v) return 0;
	const struct darling_mach_host_ops *ops = (const struct darling_mach_host_ops *)(unsigned long)v;
	if (ops->magic != DARLING_MACH_HOST_OPS_MAGIC || ops->version != DARLING_MACH_HOST_OPS_VER ||
	    !ops->mach_msg_fn || !ops->task_get_special_port_fn || !ops->task_set_special_port_fn)
		return 0;
	return ops;
}

static int run_selftest_forked(int *out_st)
{
	long child = 0;
	int err = 0, werr = 0, st = -1;
	long pid = bsd(2, 0, 0, 0, 0, 0, &child, &err); // fork: in the child x1 is set, checked only after the carry flag
	if (err) { say("libSystem: mach_msg self-test could not fork\n"); _exit(70); }
	if (child) _exit(selftest_child());
	if (bsd(7, pid, (long)&st, 0, 0, 0, 0, &werr) != pid || werr) { say("libSystem: mach_msg self-test could not wait for its child\n"); _exit(70); }
	if (st == 0) return 0;
	*out_st = st;
	return -1;
}

static void report_selftest_diag(int st, int fatal)
{
	char os[64] = "unknown";
	int mib[2] = { 1, 65 }; // CTL_KERN, KERN_OSVERSION
	unsigned long n = sizeof os - 1;
	int serr = 0;
	bsd(202, (long)mib, 2, (long)os, (long)&n, 0, 0, &serr); // sysctl
	if (!serr && n < sizeof os) os[n] = 0;
	say("libSystem: mach_msg2 self-test failed (the child ended with wait status ");
	char d[12]; int i = 11; unsigned v = (unsigned)st;
	d[i] = 0;
	do { d[--i] = '0' + v % 10; v /= 10; } while (v);
	say(d + i);
	say("); this kernel's mach_msg2 layout differs from the one assumed; kern.osversion=");
	say(os);
	if (fatal) {
		say("\n");
		_exit(70);
	}
	say("; switching to launcher host mach_msg fallback\n");
}

void libsystem_mach_init(char **envp, char **apple)
{
	g_host_ops = 0;
	g_use_fallback = 0;
	if (apple) {
		for (int i = 0; apple[i]; i++) {
			const char *v = after_prefix(apple[i], "darling_mach_ops=");
			if (v) g_host_ops = parse_host_ops(v);
		}
	}
	const char *mode = "auto";
	if (envp) {
		for (int i = 0; envp[i]; i++) {
			const char *v = after_prefix(envp[i], "DARLING_MACH_MSG_MODE=");
			if (v) mode = v;
		}
	}
	if (eq_str(mode, "fallback")) {
		if (!g_host_ops) {
			say("libSystem: DARLING_MACH_MSG_MODE=fallback requires valid darling_mach_ops from launcher\n");
			_exit(70);
		}
		g_use_fallback = 1;
		return;
	}
	int raw = eq_str(mode, "raw");
	if (!raw && !eq_str(mode, "auto")) {
		say("libSystem: invalid DARLING_MACH_MSG_MODE '");
		say(mode);
		say("'\n");
		_exit(70);
	}
	int st = -1;
	if (run_selftest_forked(&st) == 0) return;
	if (!raw && g_host_ops) {
		report_selftest_diag(st, 0);
		g_use_fallback = 1;
		return;
	}
	report_selftest_diag(st, 1);
}

void mach_msg_selftest(void)
{
	int st = -1;
	if (run_selftest_forked(&st) != 0) report_selftest_diag(st, 1);
}

struct ls_timespec { long tv_sec; long tv_nsec; };
extern int *__error(void);
extern int clock_gettime(int clk_id, struct ls_timespec *tp);
extern int sysctl(const int *name, unsigned int namelen, void *oldp, unsigned long *oldlenp, void *newp, unsigned long newlen);

kern_return_t mach_get_times(mach_u64 *abs_time, mach_u64 *cont_time, struct ls_timespec *tp)
{
	if (tp) {
		int saved = *__error();
		int rc = clock_gettime(0, tp);
		*__error() = saved;
		if (rc != 0) return 5; // KERN_FAILURE
	}
	if (abs_time) *abs_time = mach_absolute_time();
	if (cont_time) *cont_time = mach_continuous_time();
	return 0;
}

int sysctlbyname(const char *name, void *oldp, unsigned long *oldlenp, void *newp, unsigned long newlen)
{
	if (!name) {
		*__error() = 14; // EFAULT
		return -1;
	}
	int mib[2] = { 0, 3 }; // CTL_UNSPEC, name2oid
	int oid[32];
	unsigned long oidlen = sizeof oid;
	unsigned long nlen = 0;
	while (name[nlen]) nlen++;
	if (sysctl(mib, 2, oid, &oidlen, (void *)name, nlen) != 0) return -1;
	return sysctl(oid, (unsigned int)(oidlen / sizeof oid[0]), oldp, oldlenp, newp, newlen);
}

// Switch returning literals directly so -init_offsets emits zero rebase opcodes.
char *mach_error_string(int kr)
{
	switch (kr) {
	case 0: return (char *)"success";
	case 1: return (char *)"invalid address";
	case 2: return (char *)"protection failure";
	case 3: return (char *)"no space available";
	case 4: return (char *)"invalid argument";
	case 5: return (char *)"failure";
	case 6: return (char *)"resource shortage";
	case 7: return (char *)"not receiver";
	case 8: return (char *)"no access";
	case 9: return (char *)"memory failure";
	case 10: return (char *)"memory error";
	case 11: return (char *)"already in set";
	case 12: return (char *)"not in set";
	case 13: return (char *)"name exists";
	case 14: return (char *)"aborted";
	case 15: return (char *)"invalid name";
	case 16: return (char *)"invalid task";
	case 17: return (char *)"invalid right";
	case 18: return (char *)"invalid value";
	case 19: return (char *)"urefs overflow";
	case 20: return (char *)"invalid capability";
	case 21: return (char *)"right exists";
	case 22: return (char *)"invalid host";
	case 23: return (char *)"memory present";
	case 29: return (char *)"invalid object";
	case 37: return (char *)"object terminated";
	case 46: return (char *)"operation not supported";
	case 49: return (char *)"operation timed out";
	case 0x10000001: return (char *)"ipc send in progress";
	case 0x10000002: return (char *)"ipc send invalid data";
	case 0x10000003: return (char *)"ipc send invalid dest";
	case 0x10000004: return (char *)"ipc send timed out";
	case 0x10000005: return (char *)"ipc send invalid voucher";
	case 0x10000007: return (char *)"ipc send interrupted";
	case 0x10000008: return (char *)"ipc send msg too small";
	case 0x10000009: return (char *)"ipc send invalid reply";
	case 0x1000000a: return (char *)"ipc send invalid right";
	case 0x1000000b: return (char *)"ipc send invalid notify";
	case 0x1000000c: return (char *)"ipc send invalid memory";
	case 0x1000000d: return (char *)"ipc send no buffer";
	case 0x1000000e: return (char *)"ipc send too large";
	case 0x1000000f: return (char *)"ipc send invalid type";
	case 0x10000010: return (char *)"ipc send invalid header";
	case 0x10004001: return (char *)"ipc receive in progress";
	case 0x10004002: return (char *)"ipc receive invalid name";
	case 0x10004003: return (char *)"ipc receive timed out";
	case 0x10004004: return (char *)"ipc receive too large";
	case 0x10004005: return (char *)"ipc receive interrupted";
	case 0x10004006: return (char *)"ipc receive port changed";
	case 0x10004007: return (char *)"ipc receive invalid notify";
	case 0x10004008: return (char *)"ipc receive invalid data";
	case 0x10004009: return (char *)"ipc receive port died";
	case 0x1000400a: return (char *)"ipc receive in set";
	case 0x1000400b: return (char *)"ipc receive header error";
	case 0x1000400c: return (char *)"ipc receive body error";
	default: return (char *)"unknown mach error";
	}
}
