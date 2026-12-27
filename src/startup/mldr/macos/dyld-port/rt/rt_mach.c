/* SPDX-License-Identifier: APSL-2.0 */
/* Mach traps dyld calls, over raw svc. Trap numbers are the public syscall_sw.h values.
 * Host fallback ops support added 2026-12-17 under the same APSL-2.0 terms (no GPL headers included). */
#include "rt.h"

typedef unsigned int port_t;
enum { KR_OK = 0, KR_INVALID_ARGUMENT = 4, KR_FAIL = 5, KR_NOT_SUPPORTED = 46 };
enum { T_ABSOLUTE_TIME = 3, T_VM_ALLOCATE = 10, T_VM_DEALLOCATE = 12, T_VM_PROTECT = 14, T_PORT_ALLOCATE = 16, T_PORT_DEALLOCATE = 18,
	T_PORT_MOD_REFS = 19, T_PORT_INSERT_RIGHT = 21, T_PORT_CONSTRUCT = 24, T_PORT_DESTRUCT = 25, T_REPLY_PORT = 26,
	T_THREAD_SELF = 27, T_TASK_SELF = 28, T_MACH_MSG2 = 47, T_THREAD_SWITCH = 61, T_TIMEBASE = 89 };
enum { M_OPT_SEND = 0x1, M_OPT_RCV = 0x2, M_OPT_SEND_INTERRUPT = 0x40, M_OPT_RCV_TIMEOUT = 0x100, M_OPT_RCV_INTERRUPT = 0x400 };
enum { M_SEND_INTERRUPTED = 0x10000007, M_RCV_INTERRUPTED = 0x10004005 };
enum { M_DISP_COPY_SEND = 19, M_DISP_MAKE_ONCE = 21, M_RIGHT_RECEIVE = 1 };
enum { M_BITS_COMPLEX = 0x80000000u, M_MIG_KOBJECT = 3230, M_KOBJECT_NONE = 0xffffffffu };
#define M_CLASS_QUEUE 0x400000000ULL
#define M_CLASS_KOBJECT 0x200000000ULL
#define RT_OPS_MAGIC 0x444d4f50u /* "DMOP" */
#define RT_OPS_VER 1u
typedef struct { unsigned bits, size, remote, local, voucher; int id; } rt_mh_t;
typedef struct { rt_mh_t h; unsigned body[24]; } rt_mig_t;
typedef struct {
	unsigned magic, version;
	int (*mach_msg_fn)(void *, int, unsigned, unsigned, port_t, unsigned, port_t);
	int (*mach_msg_overwrite_fn)(void *, int, unsigned, unsigned, port_t, unsigned, port_t, void *, unsigned);
} rt_mach_host_ops_t;
_Static_assert(__builtin_offsetof(rt_mach_host_ops_t, mach_msg_fn) == 8 &&
	__builtin_offsetof(rt_mach_host_ops_t, mach_msg_overwrite_fn) == 16, "host ops layout drifted from libsystem/mach_host_ops.h");

port_t mach_task_self_;
unsigned long vm_page_size = 16384, vm_kernel_page_mask = 16383;
static const rt_mach_host_ops_t *g_rt_ops;
static int g_rt_fallback;

static void rt_say(const char *s)
{
	unsigned long n = 0;
	while (s[n]) n++;
	sys_call6(4 /* SYS_write */, 2, (long)s, (long)n, 0, 0, 0);
}

static void rt_exit(int code)
{
	sys_call6(1 /* SYS_exit */, code, 0, 0, 0, 0, 0);
	__builtin_unreachable();
}

static int rt_eq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static const char *rt_after(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return s; }

static const rt_mach_host_ops_t *rt_parse_ops(const char *s)
{
	if (!s || s[0] != '0' || s[1] != 'x' || !s[2]) return 0;
	unsigned long long v = 0;
	int n = 0;
	for (const char *c = s + 2; *c; c++, n++) {
		unsigned long long d;
		if (*c >= '0' && *c <= '9') d = (unsigned long long)(*c - '0');
		else if (*c >= 'a' && *c <= 'f') d = (unsigned long long)(*c - 'a' + 10);
		else if (*c >= 'A' && *c <= 'F') d = (unsigned long long)(*c - 'A' + 10);
		else return 0;
		if (n >= 16) return 0;
		v = (v << 4) | d;
	}
	if (!v) return 0;
	const rt_mach_host_ops_t *ops = (const rt_mach_host_ops_t *)(unsigned long)v;
	if (ops->magic != RT_OPS_MAGIC || ops->version != RT_OPS_VER || !ops->mach_msg_fn || !ops->mach_msg_overwrite_fn) return 0;
	return ops;
}

/* dyld calls this after it fixed itself up; reads optional host fallback ops and mode from apple[]. */
void mach_init(const char **apple)
{
	mach_task_self_ = (port_t)rt_trap(T_TASK_SELF, 0, 0, 0, 0, 0, 0, 0, 0);
	g_rt_ops = 0;
	g_rt_fallback = 0;
	const char *mode = "auto";
	if (apple) {
		for (int i = 0; apple[i]; i++) {
			const char *v = rt_after(apple[i], "darling_mach_ops=");
			if (v) g_rt_ops = rt_parse_ops(v);
			else if ((v = rt_after(apple[i], "darling_mach_mode="))) mode = v;
		}
	}
	if (rt_eq(mode, "fallback")) {
		if (!g_rt_ops) {
			rt_say("dyld rt_mach: darling_mach_mode=fallback requires valid darling_mach_ops\n");
			rt_exit(70);
		}
		g_rt_fallback = 1;
	} else if (!rt_eq(mode, "auto") && !rt_eq(mode, "raw")) {
		rt_say("dyld rt_mach: invalid darling_mach_mode\n");
		rt_exit(70);
	}
}
port_t task_self_trap(void) { return (port_t)rt_trap(T_TASK_SELF, 0, 0, 0, 0, 0, 0, 0, 0); }
port_t mach_thread_self(void) { return (port_t)rt_trap(T_THREAD_SELF, 0, 0, 0, 0, 0, 0, 0, 0); }
int vm_allocate(port_t t, unsigned long *a, unsigned long n, int flags) { return (int)rt_trap(T_VM_ALLOCATE, t, (long)a, (long)n, flags, 0, 0, 0, 0); }
int vm_deallocate(port_t t, unsigned long a, unsigned long n) { return (int)rt_trap(T_VM_DEALLOCATE, t, (long)a, (long)n, 0, 0, 0, 0, 0); }
int vm_protect(port_t t, unsigned long a, unsigned long n, int max, int prot) { return (int)rt_trap(T_VM_PROTECT, t, (long)a, (long)n, max, prot, 0, 0, 0); }
void *memmove(void *, const void *, unsigned long);
int vm_copy(port_t t, unsigned long src, unsigned long n, unsigned long dst) { (void)t; memmove((void *)dst, (void *)src, n); return KR_OK; }
int mach_port_allocate(port_t t, int right, port_t *name) { return (int)rt_trap(T_PORT_ALLOCATE, t, right, (long)name, 0, 0, 0, 0, 0); }
int mach_port_deallocate(port_t t, port_t name) { return (int)rt_trap(T_PORT_DEALLOCATE, t, name, 0, 0, 0, 0, 0, 0); }
int mach_port_insert_right(port_t t, port_t name, port_t poly, int ptype) { return (int)rt_trap(T_PORT_INSERT_RIGHT, t, name, poly, ptype, 0, 0, 0, 0); }
int mach_port_construct(port_t t, void *opts, unsigned long ctx, port_t *name) { return (int)rt_trap(T_PORT_CONSTRUCT, t, (long)opts, (long)ctx, (long)name, 0, 0, 0, 0); }
int mach_port_destruct(port_t t, port_t name, int srdelta, unsigned long guard) { return (int)rt_trap(T_PORT_DESTRUCT, t, name, srdelta, (long)guard, 0, 0, 0, 0); }
int thread_switch(port_t t, int opt, unsigned time) { return (int)rt_trap(T_THREAD_SWITCH, t, opt, time, 0, 0, 0, 0, 0); }
int mach_timebase_info(void *info) { return (int)rt_trap(T_TIMEBASE, (long)info, 0, 0, 0, 0, 0, 0, 0); }
unsigned long long mach_absolute_time(void)
{
	return (unsigned long long)rt_trap(T_ABSOLUTE_TIME, 0, 0, 0, 0, 0, 0, 0, 0);
}

/* Trap -47 (mach_msg2_trap): header fields ride in x2..x5 and must match *m; option selects queue vs kobject class. */
static int msg2_once(void *m, unsigned long long opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to)
{
	rt_mh_t z = { 0, 0, 0, 0, 0, 0 }, *h = (opt & M_OPT_SEND) ? (rt_mh_t *)m : &z;
	unsigned ndesc = (h->bits & M_BITS_COMPLEX) ? ((const unsigned *)m)[6] : 0;
	return (int)rt_trap(T_MACH_MSG2, (long)m, (long)opt,
		(long)((unsigned long long)h->bits | ((unsigned long long)ssz << 32)),
		(long)((unsigned long long)h->remote | ((unsigned long long)h->local << 32)),
		(long)((unsigned long long)h->voucher | ((unsigned long long)(unsigned)h->id << 32)),
		(long)(ndesc | ((unsigned long long)rn << 32)), (long)rsz, (long)to);
}

/* Restarts after a signal as Apple's mach_msg does, unless the caller asked for the error (those two options stay here): the whole call
 * after an interrupted send, whose message the kernel wrote back, and only the receive after an interrupted receive. */
static int msg2_trap(void *m, unsigned long long opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to)
{
	unsigned long long o = opt & ~(unsigned long long)(M_OPT_SEND_INTERRUPT | M_OPT_RCV_INTERRUPT);
	int kr;
	do kr = msg2_once(m, o, ssz, rsz, rn, to);
	while (kr == M_SEND_INTERRUPTED && !(opt & M_OPT_SEND_INTERRUPT));
	while (kr == M_RCV_INTERRUPTED && !(opt & M_OPT_RCV_INTERRUPT))
		kr = msg2_once(m, o & ~(unsigned long long)M_OPT_SEND, 0, rsz, rn, to);
	return kr;
}

static unsigned long long dest_class(port_t dest)
{
	port_t self = mach_task_self_ ? mach_task_self_ : task_self_trap();
	port_t rp = (port_t)rt_trap(T_REPLY_PORT, 0, 0, 0, 0, 0, 0, 0, 0);
	rt_mig_t q;
	for (unsigned i = 0; i < sizeof q / 4; i++) ((unsigned *)&q)[i] = 0;
	q.h.bits = M_DISP_COPY_SEND | (M_DISP_MAKE_ONCE << 8);
	q.h.size = (unsigned)(sizeof(rt_mh_t) + 12);
	q.h.remote = self;
	q.h.local = rp;
	q.h.id = M_MIG_KOBJECT;
	q.body[1] = 1;
	q.body[2] = dest;
	int kr = msg2_trap(&q, M_OPT_SEND | M_OPT_RCV | M_OPT_RCV_TIMEOUT | M_CLASS_KOBJECT,
		q.h.size, (unsigned)sizeof q, rp, 2000);
	rt_trap(T_PORT_MOD_REFS, self, rp, 1, -1, 0, 0, 0, 0);
	if (kr || q.h.size < 40 || q.body[2]) return M_CLASS_QUEUE;
	return q.body[3] == M_KOBJECT_NONE ? M_CLASS_QUEUE : M_CLASS_KOBJECT;
}

static int prepare_send(const void *m, int *opt, unsigned ssz, unsigned rsz, port_t *rn, unsigned long long *cls)
{
	if (!m || ssz < sizeof(rt_mh_t)) return KR_INVALID_ARGUMENT;
	if ((((const rt_mh_t *)m)->bits & M_BITS_COMPLEX) && ssz < sizeof(rt_mh_t) + 4)
		return KR_INVALID_ARGUMENT;
	*cls = dest_class(((const rt_mh_t *)m)->remote);
	if (*cls == M_CLASS_KOBJECT && !(*opt & M_OPT_RCV)) {
		if (!rsz || !((const rt_mh_t *)m)->local) return KR_INVALID_ARGUMENT;
		*opt |= M_OPT_RCV;
		*rn = ((const rt_mh_t *)m)->local;
	}
	return KR_OK;
}

int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify)
{
	if (g_rt_fallback)
		return g_rt_ops->mach_msg_fn(m, opt, ssz, rsz, rn, to, notify);
	unsigned long long cls = M_CLASS_QUEUE;
	(void)notify;
	if (opt & M_OPT_SEND) {
		int kr = prepare_send(m, &opt, ssz, rsz, &rn, &cls);
		if (kr) return kr;
	}
	return msg2_trap(m, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to);
}

/* The arguments mean what they mean in Apple's: rsz limits the receive into rm, or into m without one. The last one is Apple's scatter
 * list size, not a limit; dyld passes 0. */
int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl)
{
	if (g_rt_fallback)
		return g_rt_ops->mach_msg_overwrite_fn(m, opt, ssz, rsz, rn, to, notify, rm, rl);
	if (!rm || rm == m) return mach_msg(m, opt, ssz, rsz, rn, to, notify);
	if (!(opt & M_OPT_SEND)) return mach_msg(rm, opt, 0, rsz, rn, to, notify);
	unsigned long long cls = M_CLASS_QUEUE;
	int kr = prepare_send(m, &opt, ssz, rsz, &rn, &cls);
	if (kr) return kr;
	(void)notify;
	(void)rl;
	if (!(opt & M_OPT_RCV)) return msg2_trap(m, (unsigned long long)(unsigned)opt | cls, ssz, 0, rn, to);
	if (rsz >= ssz) {
		memmove(rm, m, ssz);
		return msg2_trap(rm, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to);
	}
	if (ssz > 4096) return KR_NOT_SUPPORTED;
	unsigned tmp[1024];
	memmove(tmp, m, ssz);
	kr = msg2_trap(tmp, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to);
	if (rsz) memmove(rm, tmp, rsz);
	return kr;
}
void mach_msg_destroy(void *m) { (void)m; }
int task_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int thread_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int task_dyld_process_info_notify_get(void *names, unsigned *n) { (void)names; (void)n; return KR_NOT_SUPPORTED; }
