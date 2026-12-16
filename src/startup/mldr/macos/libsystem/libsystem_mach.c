// SPDX-License-Identifier: GPL-3.0-only
// Self ports, port lifecycle, vm_allocate, mach_msg and the special-port calls for the private libSystem: wrappers over the Mach
// traps. Interface facts only, see PROVENANCE.md. No state, so they work without any initialiser having run.
#include "mach_msg.h"

typedef int kern_return_t;
typedef mach_u32 mach_port_t;

mach_port_t mach_task_self_ = 0;
mach_port_t bootstrap_port = 0;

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

// ---- MIG calls to kernel objects (task, host ports)
enum { MIG_KOBJECT = 3230, MIG_TASK_GET_SPECIAL = 3409, MIG_TASK_SET_SPECIAL = 3410, KOBJECT_NONE = 0xffffffffu, KR_INVALID_ARGUMENT = 4 };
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
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = which;
	int kr = mig_call(task, MIG_TASK_GET_SPECIAL, &m, sizeof(mach_hdr_t) + 12, 0);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) { *port = m.body[1]; return 0; } // reply: count, descriptor {name, ...}
	return (kern_return_t)m.body[2];
}

kern_return_t task_set_special_port(mach_port_t task, int which, mach_port_t port)
{
	mig_msg_t m = { { 0 } };
	m.body[0] = 1; m.body[1] = port; m.body[2] = 0; m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16; // one port descriptor
	m.body[4] = 0; m.body[5] = 1; m.body[6] = which;
	int kr = mig_call(task, MIG_TASK_SET_SPECIAL, &m, sizeof(mach_hdr_t) + 28, 1);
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

static int loopback_ok(void)
{
	mach_port_t t = mach_task_self(), p = 0;
	struct { mach_hdr_t h; mach_u32 v, pad[16]; } m = { { 0 } };
	if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p) || mach_port_insert_right(t, p, p, 20)) return 0;
	m.h.bits = MACH_DISP_COPY_SEND; m.h.size = sizeof(mach_hdr_t) + 4; m.h.remote = p; m.h.id = 77; m.v = 0x5e1f7e57;
	if (mach_msg(&m, MACH_OPT_SEND, m.h.size, 0, 0, 0, 0)) return 0;
	m.v = 0; m.h.id = 0;
	return !mach_msg(&m, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof m, p, 1000, 0) && m.h.id == 77 && m.v == 0x5e1f7e57;
}

static void say(const char *s)
{
	unsigned long n = 0;
	while (s[n]) n++;
	write(2, s, n);
}

void mach_msg_selftest(void)
{
	long child = 0;
	int err = 0, werr = 0, st = -1;
	long pid = bsd(2, 0, 0, 0, 0, 0, &child, &err); // fork: in the child x1 is set, checked only after the carry flag
	if (err) { say("libSystem: mach_msg self-test could not fork\n"); _exit(70); }
	if (child) _exit(loopback_ok() ? 0 : 1);
	if (bsd(7, pid, (long)&st, 0, 0, 0, 0, &werr) != pid || werr) { say("libSystem: mach_msg self-test could not wait for its child\n"); _exit(70); }
	if (st == 0) return;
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
	say("\n");
	_exit(70);
}
