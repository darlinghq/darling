/* SPDX-License-Identifier: APSL-2.0 */
/* Mach traps dyld calls, over raw svc. Trap numbers are the public syscall_sw.h values. */
#include "rt.h"

typedef unsigned int port_t;
enum { KR_OK = 0, KR_INVALID_ARGUMENT = 4, KR_FAIL = 5, KR_NOT_SUPPORTED = 46 };
enum { T_VM_ALLOCATE = 10, T_VM_DEALLOCATE = 12, T_VM_PROTECT = 14, T_PORT_ALLOCATE = 16, T_PORT_DEALLOCATE = 18,
	T_PORT_MOD_REFS = 19, T_PORT_INSERT_RIGHT = 21, T_PORT_CONSTRUCT = 24, T_PORT_DESTRUCT = 25, T_REPLY_PORT = 26,
	T_THREAD_SELF = 27, T_TASK_SELF = 28, T_MACH_MSG2 = 47, T_THREAD_SWITCH = 61, T_TIMEBASE = 89 };
enum { M_OPT_SEND = 0x1, M_OPT_RCV = 0x2, M_OPT_RCV_TIMEOUT = 0x100 };
enum { M_DISP_COPY_SEND = 19, M_DISP_MAKE_ONCE = 21, M_RIGHT_RECEIVE = 1 };
enum { M_BITS_COMPLEX = 0x80000000u, M_MIG_KOBJECT = 3230, M_KOBJECT_NONE = 0xffffffffu };
#define M_CLASS_QUEUE 0x400000000ULL
#define M_CLASS_KOBJECT 0x200000000ULL
typedef struct { unsigned bits, size, remote, local, voucher; int id; } rt_mh_t;
typedef struct { rt_mh_t h; unsigned body[24]; } rt_mig_t;

port_t mach_task_self_;
unsigned long vm_page_size = 16384, vm_kernel_page_mask = 16383;

/* dyld calls this after it fixed itself up; the apple vector holds nothing macOS needs. */
void mach_init(const char **apple)
{
	(void)apple;
	mach_task_self_ = (port_t)rt_trap(T_TASK_SELF, 0, 0, 0, 0, 0, 0, 0, 0);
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
	unsigned long long v;
	__asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(v));
	return v;
}

/* Trap -47 (mach_msg2_trap): header fields ride in x2..x5 and must match *m; option selects queue vs kobject class. */
static int msg2_trap(void *m, unsigned long long opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to)
{
	rt_mh_t z = { 0, 0, 0, 0, 0, 0 }, *h = (opt & M_OPT_SEND) ? (rt_mh_t *)m : &z;
	unsigned ndesc = (h->bits & M_BITS_COMPLEX) ? ((const unsigned *)m)[6] : 0;
	return (int)rt_trap(T_MACH_MSG2, (long)m, (long)opt,
		(long)((unsigned long long)h->bits | ((unsigned long long)ssz << 32)),
		(long)((unsigned long long)h->remote | ((unsigned long long)h->local << 32)),
		(long)((unsigned long long)h->voucher | ((unsigned long long)(unsigned)h->id << 32)),
		(long)(ndesc | ((unsigned long long)rn << 32)), (long)rsz, (long)to);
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

int mach_msg(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify)
{
	unsigned long long cls = M_CLASS_QUEUE;
	(void)notify;
	if (opt & M_OPT_SEND) {
		if (!m || ssz < sizeof(rt_mh_t)) return KR_INVALID_ARGUMENT;
		if ((((const rt_mh_t *)m)->bits & M_BITS_COMPLEX) && ssz < sizeof(rt_mh_t) + 4)
			return KR_INVALID_ARGUMENT;
		cls = dest_class(((const rt_mh_t *)m)->remote);
		if (cls == M_CLASS_KOBJECT && !(opt & M_OPT_RCV)) {
			if (!rsz || !((const rt_mh_t *)m)->local) return KR_INVALID_ARGUMENT;
			opt |= M_OPT_RCV;
			rn = ((const rt_mh_t *)m)->local;
		}
	}
	return msg2_trap(m, (unsigned long long)(unsigned)opt | cls, ssz, rsz, rn, to);
}

int mach_msg_overwrite(void *m, int opt, unsigned ssz, unsigned rsz, port_t rn, unsigned to, port_t notify, void *rm, unsigned rl)
{
	if (!rm || rm == m) return mach_msg(m, opt, ssz, rm ? rl : rsz, rn, to, notify);
	return KR_NOT_SUPPORTED;
}
void mach_msg_destroy(void *m) { (void)m; }
int task_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int thread_info(port_t t, int flavor, void *out, unsigned *n) { (void)t; (void)flavor; (void)out; (void)n; return KR_NOT_SUPPORTED; }
int task_dyld_process_info_notify_get(void *names, unsigned *n) { (void)names; (void)n; return KR_NOT_SUPPORTED; }
