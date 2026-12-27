/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 guest test for the 9 Mach APIs in private libSystem.B.dylib,
 * plus fallback-mode semaphore/MIG coverage. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#include "probes/mach/mach_raw.h"
#pragma clang diagnostic pop
#include <stdint.h>

typedef int kern_return_t;
typedef uint32_t mach_port_t;
typedef uint32_t mach_u32;
typedef uint64_t mach_u64;

typedef struct {
	mach_u32 bits;
	mach_u32 size;
	mach_u32 remote;
	mach_u32 local;
	mach_u32 voucher;
	int id;
} mach_hdr_t;

enum {
	MACH_RIGHT_RECEIVE = 1,
	MACH_MSG_TYPE_MOVE_SEND = 17,
	MACH_MSG_TYPE_COPY_SEND = 19,
	MACH_MSG_TYPE_MAKE_SEND = 20,
	MACH_MSG_TYPE_MAKE_SEND_ONCE = 21,
	MACH_BITS_COMPLEX = 0x80000000u,
	MACH_OPT_SEND = 0x1,
	MACH_OPT_RCV = 0x2,
	MACH_OPT_RCV_TIMEOUT = 0x100,
	MACH_RCV_TIMED_OUT = 0x10004003,
	MACH_NOTIFY_NO_SENDERS = 70,
	MACH_NOTIFY_SEND_ONCE = 71,
	MACH_DESC_PORT = 0,
	MACH_DESC_OOL = 1,
	MACH_DESC_OOL_PORTS = 2,
	MACH_DESC_GUARDED_PORT = 4,
	MACH_MSG_TYPE_PORT_RECEIVE = 16,
	MACH_GUARD_UNGUARDED_ON_SEND = 0x2,
	MPO_CONTEXT_AS_GUARD = 0x01,
	MPO_STRICT = 0x20,
	KR_INVALID_NAME = 15,
	VM_FLAGS_ANYWHERE = 1,
	VM_PROT_READ = 1,
	VM_PROT_WRITE = 2,
	KR_PROTECTION_FAILURE = 2,
	HOST_LOCAL_NODE = -1,
	HOST_NOTIFY_CALENDAR_CHANGE = 0,
	KR_INVALID_ARGUMENT = 4,
	KR_INVALID_ADDRESS = 1,
	VM_INHERIT_COPY = 1,
	VM_INHERIT_NONE = 2,
	VM_FLAGS_OVERWRITE = 0x4000,
	KR_NO_SPACE = 3,
	PG = 16384,
	/* host-measured on macOS 26.1: an unknown port name in the port descriptor is a send error */
	KR_SEND_INVALID_RIGHT = 0x1000000a,
	SYNC_POLICY_FIFO = 0,
};

extern mach_port_t mach_task_self(void);
extern mach_port_t mach_host_self(void);
extern kern_return_t mach_port_allocate(mach_port_t task, mach_u32 right, mach_port_t *name);
extern kern_return_t mach_port_deallocate(mach_port_t task, mach_port_t name);
extern kern_return_t mach_port_mod_refs(mach_port_t task, mach_port_t name, mach_u32 right, int delta);
extern kern_return_t mach_port_insert_right(mach_port_t task, mach_port_t name, mach_port_t poly, mach_u32 how);
extern kern_return_t mach_port_construct(mach_port_t task, const void *options, mach_u64 context, mach_port_t *name);
extern kern_return_t mach_port_destruct(mach_port_t task, mach_port_t name, int srdelta, mach_u64 guard);
extern kern_return_t mach_msg(void *msg, int option, mach_u32 send_size, mach_u32 rcv_size,
	mach_port_t rcv_name, mach_u32 timeout, mach_port_t notify);
extern void mach_msg_destroy(mach_hdr_t *msg);
extern kern_return_t mach_vm_allocate(mach_port_t target, mach_u64 *address, mach_u64 size, int flags);
extern kern_return_t mach_vm_deallocate(mach_port_t target, mach_u64 address, mach_u64 size);
extern kern_return_t host_get_special_port(mach_port_t host, int node, int which, mach_port_t *port);
extern kern_return_t host_request_notification(mach_port_t host, int notify_type, mach_port_t notify_port);
extern kern_return_t mach_port_request_notification(mach_port_t task, mach_port_t name, int msgid,
	mach_u32 sync, mach_port_t notify, mach_u32 notify_poly, mach_port_t *previous);
extern kern_return_t mach_make_memory_entry_64(mach_port_t target_task, mach_u64 *size, mach_u64 offset,
	int permission, mach_port_t *object_handle, mach_port_t parent_entry);
extern kern_return_t mach_vm_map(mach_port_t target, mach_u64 *address, mach_u64 size, mach_u64 mask, int flags,
	mach_port_t object, mach_u64 offset, int copy, int cur, int max, int inheritance);
extern kern_return_t mach_vm_remap(mach_port_t target, mach_u64 *target_address, mach_u64 size, mach_u64 mask, int flags,
	mach_port_t src_task, mach_u64 src_address, int copy, int *cur, int *max, int inheritance);
extern kern_return_t semaphore_create(mach_port_t task, mach_port_t *sem, int policy, int value);
extern kern_return_t semaphore_destroy(mach_port_t task, mach_port_t sem);
extern kern_return_t semaphore_signal(mach_port_t sem);
extern kern_return_t semaphore_wait(mach_port_t sem);

extern long write(int fd, const void *buf, unsigned long n);
extern int pipe(int fds[2]);
extern int close(int fd);
extern int *__error(void);
extern int printf(const char *fmt, ...);
extern int fflush(void *stream);
struct sched_param { int sched_priority; char __opaque[4]; };
extern void *pthread_self(void);
extern int pthread_setschedparam(void *t, int policy, const struct sched_param *param);
extern int mprotect(void *addr, unsigned long len, int prot);
extern void _exit(int status);
extern mach_port_t mach_reply_port(void);
extern mach_port_t mach_task_self_;
extern mach_port_t thread_get_special_reply_port(void);
extern kern_return_t thread_destruct_special_reply_port(mach_port_t port, int rights);
extern kern_return_t bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *sp);
extern int pthread_create(void **t, const void *attr, void *(*fn)(void *), void *arg);
extern int pthread_join(void *t, void **ret);
extern mach_port_t pthread_mach_thread_np(void *t);

static void wr_u32(unsigned char *p, mach_u32 v) { __builtin_memcpy(p, &v, sizeof v); }
static void wr_u64(unsigned char *p, mach_u64 v) { __builtin_memcpy(p, &v, sizeof v); }
static mach_u64 rd_u64(const unsigned char *p) { mach_u64 v = 0; __builtin_memcpy(&v, p, sizeof v); return v; }

/* Uses kernel write() EFAULT detection to confirm whether addr is mapped without faulting. */
static int is_unmapped(int wr_fd, mach_u64 addr)
{
	*__error() = 0;
	long r = write(wr_fd, (const void *)(unsigned long)addr, 1);
	return r == -1 && *__error() == 14;
}

static int wait_notify_id(mach_port_t port, int want_id, mach_u32 timeout_ms)
{
	unsigned char buf[64];
	__builtin_memset(buf, 0, sizeof buf);
	int kr = mach_msg(buf, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof buf, port, timeout_ms, 0);
	if (kr != 0) return kr;
	mach_hdr_t *h = (mach_hdr_t *)buf;
	return h->id == want_id ? 0 : -1;
}

static int wait_no_senders(mach_port_t port, mach_u32 timeout_ms)
{
	return wait_notify_id(port, MACH_NOTIFY_NO_SENDERS, timeout_ms);
}

static void arm_ns(mach_port_t t, mach_port_t p)
{
	mach_port_t prev = 0;
	int kr = mach_port_request_notification(t, p, MACH_NOTIFY_NO_SENDERS, 0, p, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev);
	if (kr == 0 && prev) mach_port_deallocate(t, prev);
}

// Raw mach_msg2 (trap -47) to a kernel object. Not the exported mach_msg: in fallback mode that is the host's 7-argument call,
// which the kernel kills on a task-port request.
static int kobject_call(mach_hdr_t *m, mach_u32 rcv_size)
{
	return (int)trap(-47, (long)m, 0x200000000l | MACH_OPT_SEND | MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, (long)(m->bits | ((mach_u64)m->size << 32)),
	                 (long)(m->remote | ((mach_u64)m->local << 32)), (long)((mach_u64)(mach_u32)m->id << 32), (long)((mach_u64)m->local << 32), rcv_size, 2000);
}

// MIG mach_port_get_refs (id 3207 in the SDK's mach/mach_port.h): the call's result, with the user reference count in *refs.
static int get_refs(mach_port_t name, mach_u32 right, mach_u32 *refs)
{
	struct { mach_hdr_t h; mach_u32 body[12]; } m;
	__builtin_memset(&m, 0, sizeof m);
	mach_port_t t = mach_task_self_, rp = mach_reply_port();
	m.h.bits = MACH_MSG_TYPE_COPY_SEND | (MACH_MSG_TYPE_MAKE_SEND_ONCE << 8);
	m.h.size = sizeof(mach_hdr_t) + 16;
	m.h.remote = t;
	m.h.local = rp;
	m.h.id = 3207;
	m.body[1] = 1; /* NDR: little endian */
	m.body[2] = name;
	m.body[3] = right;
	int kr = kobject_call(&m.h, sizeof m);
	mach_port_mod_refs(t, rp, MACH_RIGHT_RECEIVE, -1);
	if (kr) return kr;
	if (m.h.id != 3307 || m.h.size < sizeof(mach_hdr_t) + 12) return -1;
	*refs = m.body[3];
	return (int)m.body[2];
}

static mach_port_t worker_port;
static void *port_worker(void *arg)
{
	worker_port = pthread_mach_thread_np(pthread_self());
	return arg;
}

// The kernel drops an exiting thread's own right a moment after join returns, so wait for the name to go. A leaked right never goes.
static int name_gone(mach_port_t name, mach_port_t idle)
{
	for (int i = 0; i < 500; i++) {
		mach_u32 n = 0;
		unsigned char buf[64];
		if (get_refs(name, 0 /* send */, &n) == KR_INVALID_NAME) return 1;
		mach_msg(buf, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof buf, idle, 2, 0);
	}
	return 0;
}

int main(void)
{
	mach_port_t t = mach_task_self();
	mach_port_t h = mach_host_self();
	int fail = 0;

	/* 1. mach_vm_allocate / mach_vm_deallocate */
	int vm_ok = 0;
	{
		mach_u64 addr = 0;
		int kr_null = mach_vm_allocate(t, 0, PG, VM_FLAGS_ANYWHERE);
		int kr = mach_vm_allocate(t, &addr, PG, VM_FLAGS_ANYWHERE);
		if (kr_null == KR_INVALID_ARGUMENT && kr == 0 && addr != 0) {
			unsigned char *p = (unsigned char *)(unsigned long)addr;
			p[0] = 0xa5; p[PG - 1] = 0x5a;
			if (p[0] == 0xa5 && p[PG - 1] == 0x5a && mach_vm_deallocate(t, addr, PG) == 0)
				vm_ok = 1;
		}
	}
	printf("vm_ok=%d\n", vm_ok);
	fail |= !vm_ok;

	/* 2. mach_port_request_notification (arm, rearm prev, cancel prev, fire id=70, NULL guard) */
	int notify_ok = 0;
	{
		mach_port_t p = 0, prev1 = 0xdeadu, prev2 = 0, prev3 = 0;
		int kr_null = mach_port_request_notification(t, 0, MACH_NOTIFY_NO_SENDERS, 0, 0, MACH_MSG_TYPE_MAKE_SEND_ONCE, 0);
		if (kr_null == KR_INVALID_ARGUMENT &&
		    mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p) == 0 &&
		    mach_port_insert_right(t, p, p, MACH_MSG_TYPE_MAKE_SEND) == 0) {
			int k1 = mach_port_request_notification(t, p, MACH_NOTIFY_NO_SENDERS, 1, p, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev1);
			int k2 = mach_port_request_notification(t, p, MACH_NOTIFY_NO_SENDERS, 1, p, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev2);
			int k3 = mach_port_request_notification(t, p, MACH_NOTIFY_NO_SENDERS, 0, 0, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev3);
			if (prev2) mach_port_deallocate(t, prev2);
			if (prev3) mach_port_deallocate(t, prev3);
			int so1 = wait_notify_id(p, MACH_NOTIFY_SEND_ONCE, 500);
			int so2 = wait_notify_id(p, MACH_NOTIFY_SEND_ONCE, 500);
			mach_port_t prev4 = 0;
			int k4 = mach_port_request_notification(t, p, MACH_NOTIFY_NO_SENDERS, 0, p, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev4);
			if (prev4) mach_port_deallocate(t, prev4);
			mach_port_deallocate(t, p);
			int kn = wait_no_senders(p, 500);
			if (k1 == 0 && prev1 == 0 && k2 == 0 && prev2 != 0 && k3 == 0 && prev3 != 0 &&
			    so1 == 0 && so2 == 0 && k4 == 0 && kn == 0)
				notify_ok = 1;
			mach_port_mod_refs(t, p, MACH_RIGHT_RECEIVE, -1);
		}
	}
	printf("notify_ok=%d\n", notify_ok);
	fail |= !notify_ok;

	/* 3. host_get_special_port */
	int host_sp_ok = 0;
	{
		mach_port_t hp1 = 0x1234u, hp2 = 0x5678u;
		int k_null = host_get_special_port(h, HOST_LOCAL_NODE, 99, 0);
		int k_bad = host_get_special_port(h, HOST_LOCAL_NODE, 99, &hp1);
		int k_priv = host_get_special_port(h, HOST_LOCAL_NODE, 2, &hp2);
		if (k_null == KR_INVALID_ARGUMENT &&
		    k_bad == KR_INVALID_ARGUMENT && hp1 == 0 &&
		    k_priv == KR_INVALID_ARGUMENT && hp2 == 0)
			host_sp_ok = 1;
	}
	printf("host_sp_ok=%d\n", host_sp_ok);
	fail |= !host_sp_ok;

	/* 4. host_request_notification */
	int host_notify_ok = 0;
	{
		mach_port_t np = 0;
		if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &np) == 0) {
			int k_ok = host_request_notification(h, HOST_NOTIFY_CALENDAR_CHANGE, np);
			int k_bad = host_request_notification(h, 99, np);
			if (k_ok == 0 && k_bad == KR_INVALID_ARGUMENT)
				host_notify_ok = 1;
			mach_port_mod_refs(t, np, MACH_RIGHT_RECEIVE, -1);
		}
	}
	printf("host_notify_ok=%d\n", host_notify_ok);
	fail |= !host_notify_ok;

	/* 5. mach_make_memory_entry_64 */
	int mem_entry_ok = 0;
	{
		mach_u64 addr = 0, esz = PG;
		mach_port_t eh = 0xbeefu, eh_bad = 0xbeefu;
		int k_null = mach_make_memory_entry_64(t, 0, 0, VM_PROT_READ, &eh, 0);
		int k_null2 = mach_make_memory_entry_64(t, &esz, 0, VM_PROT_READ, 0, 0);
		if (k_null == KR_INVALID_ARGUMENT && k_null2 == KR_INVALID_ARGUMENT &&
		    mach_vm_allocate(t, &addr, PG, VM_FLAGS_ANYWHERE) == 0) {
			*(unsigned char *)(unsigned long)addr = 0x42;
			int kr = mach_make_memory_entry_64(t, &esz, addr, VM_PROT_READ | VM_PROT_WRITE, &eh, 0);
			mach_u64 bsz = PG;
			int kr_bad = mach_make_memory_entry_64(t, &bsz, 0x100000000ull, VM_PROT_READ, &eh_bad, 0);
			/* Read-only page must reject VM_PROT_READ | VM_PROT_WRITE entry creation. */
			int mp_rc = mprotect((void *)(unsigned long)addr, PG, VM_PROT_READ);
			mach_u64 rosz = PG;
			mach_port_t eh_ro = 0;
			int kr_ro = mach_make_memory_entry_64(t, &rosz, addr, VM_PROT_READ | VM_PROT_WRITE, &eh_ro, 0);
			if (kr == 0 && eh != 0 && esz == PG && kr_bad != 0 && eh_bad == 0 &&
			    mp_rc == 0 && kr_ro == KR_PROTECTION_FAILURE && eh_ro == 0)
				mem_entry_ok = 1;
			if (eh) mach_port_deallocate(t, eh);
			if (eh_ro) mach_port_deallocate(t, eh_ro);
			mach_vm_deallocate(t, addr, PG);
		}
	}
	printf("mem_entry_ok=%d\n", mem_entry_ok);
	fail |= !mem_entry_ok;

	/* 6. mach_msg_destroy: port right + OOL page + OOL ports array + simple header + NULL/trunc */
	int destroy_ok = 0;
	{
		int pfds[2] = { -1, -1 };
		mach_port_t q = 0, p_desc = 0, p_ool = 0, p_hdr = 0;
		mach_u64 src_page = 0;
		if (pipe(pfds) == 0 &&
		    mach_vm_allocate(t, &src_page, PG, VM_FLAGS_ANYWHERE) == 0 &&
		    mach_port_allocate(t, MACH_RIGHT_RECEIVE, &q) == 0 &&
		    mach_port_insert_right(t, q, q, MACH_MSG_TYPE_MAKE_SEND) == 0 &&
		    mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p_desc) == 0 &&
		    mach_port_insert_right(t, p_desc, p_desc, MACH_MSG_TYPE_MAKE_SEND) == 0 &&
		    mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p_ool) == 0 &&
		    mach_port_insert_right(t, p_ool, p_ool, MACH_MSG_TYPE_MAKE_SEND) == 0 &&
		    mach_port_allocate(t, MACH_RIGHT_RECEIVE, &p_hdr) == 0 &&
		    mach_port_insert_right(t, p_hdr, p_hdr, MACH_MSG_TYPE_MAKE_SEND) == 0) {
			unsigned char *sp = (unsigned char *)(unsigned long)src_page;
			sp[0] = 0x7e;

			/* 6a: complex msg with port desc (12B) + OOL desc (16B) + OOL_PORTS desc (16B) */
			unsigned char msg[128];
			__builtin_memset(msg, 0, sizeof msg);
			mach_hdr_t *mh = (mach_hdr_t *)msg;
			mh->bits = MACH_BITS_COMPLEX | MACH_MSG_TYPE_COPY_SEND;
			mh->size = 24 + 4 + 12 + 16 + 16;
			mh->remote = q;
			mh->id = 0x1234;
			wr_u32(msg + 24, 3);
			/* desc 0: port p_desc */
			wr_u32(msg + 28, p_desc);
			msg[28 + 10] = MACH_MSG_TYPE_COPY_SEND;
			msg[28 + 11] = MACH_DESC_PORT;
			/* desc 1: OOL PGB */
			wr_u64(msg + 40, src_page);
			msg[40 + 8] = 0; /* keep src_page mapped */
			msg[40 + 9] = 0; /* PHYSICAL/VIRTUAL default copy */
			msg[40 + 11] = MACH_DESC_OOL;
			wr_u32(msg + 40 + 12, PG);
			/* desc 2: OOL_PORTS holding [p_ool] */
			mach_port_t ool_arr[1] = { p_ool };
			wr_u64(msg + 56, (mach_u64)(unsigned long)ool_arr);
			msg[56 + 8] = 0;
			msg[56 + 10] = MACH_MSG_TYPE_COPY_SEND;
			msg[56 + 11] = MACH_DESC_OOL_PORTS;
			wr_u32(msg + 56 + 12, 1);

			int ks = mach_msg(msg, MACH_OPT_SEND, mh->size, 0, 0, 0, 0);
			__builtin_memset(msg, 0, sizeof msg);
			int kr = mach_msg(msg, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof msg, q, 500, 0);
			arm_ns(t, p_desc);
			arm_ns(t, p_ool);
			mach_port_deallocate(t, p_desc);
			mach_port_deallocate(t, p_ool);
			int pre_desc = wait_no_senders(p_desc, 20);
			int pre_ool = wait_no_senders(p_ool, 20);
			mach_u64 rcv_ool = rd_u64(msg + 40);
			mach_u64 rcv_oolp = rd_u64(msg + 56);
			int ool_mapped_before = !is_unmapped(pfds[1], rcv_ool);
			int oolp_mapped_before = !is_unmapped(pfds[1], rcv_oolp);

			mach_msg_destroy((mach_hdr_t *)msg);
			mach_msg_destroy(0);
			mach_hdr_t tiny = { 0, 8, 0, 0, 0, 0 };
			mach_msg_destroy(&tiny);

			int post_desc = wait_no_senders(p_desc, 500);
			int post_ool = wait_no_senders(p_ool, 500);
			int ool_unmapped_after = is_unmapped(pfds[1], rcv_ool);
			int oolp_unmapped_after = is_unmapped(pfds[1], rcv_oolp);

			/* 6b: simple message with header local right */
			unsigned char sm[64];
			__builtin_memset(sm, 0, sizeof sm);
			mach_hdr_t *sh = (mach_hdr_t *)sm;
			sh->bits = MACH_MSG_TYPE_COPY_SEND | (MACH_MSG_TYPE_COPY_SEND << 8);
			sh->size = sizeof(mach_hdr_t);
			sh->remote = q;
			sh->local = p_hdr;
			sh->id = 0x5678;
			int ks2 = mach_msg(sm, MACH_OPT_SEND, sh->size, 0, 0, 0, 0);
			__builtin_memset(sm, 0, sizeof sm);
			int kr2 = mach_msg(sm, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof sm, q, 500, 0);
			arm_ns(t, p_hdr);
			mach_port_deallocate(t, p_hdr);
			int pre_hdr = wait_no_senders(p_hdr, 20);
			mach_msg_destroy((mach_hdr_t *)sm);
			int post_hdr = wait_no_senders(p_hdr, 500);

			/* 6c: guarded receive-only port descriptor (srdelta=0) and UNGUARDED_ON_SEND flag. */
			struct { mach_u32 flags; mach_u32 qlimit; mach_u64 reserved[2]; } gopts = { MPO_CONTEXT_AS_GUARD | MPO_STRICT, 0, { 0, 0 } };
			struct { mach_u32 flags; mach_u32 qlimit; mach_u64 reserved[2]; } uopts = { 0, 0, { 0, 0 } };
			mach_port_t gp = 0, gp2 = 0;
			mach_u64 gval = 0x1122334455667788ull;
			int g_ok = 0;
			if (mach_port_construct(t, &gopts, gval, &gp) == 0 &&
			    mach_port_construct(t, &uopts, 0, &gp2) == 0) {
				unsigned char gm[64];
				__builtin_memset(gm, 0, sizeof gm);
				mach_hdr_t *gh = (mach_hdr_t *)gm;
				gh->bits = MACH_BITS_COMPLEX;
				gh->size = 24 + 4 + 16 + 16;
				wr_u32(gm + 24, 2);
				/* desc 0: guarded receive-only port */
				wr_u64(gm + 28, gval);
				gm[28 + 8] = 0;
				gm[28 + 9] = 0;
				gm[28 + 10] = MACH_MSG_TYPE_PORT_RECEIVE;
				gm[28 + 11] = MACH_DESC_GUARDED_PORT;
				wr_u32(gm + 28 + 12, gp);
				/* desc 1: UNGUARDED_ON_SEND receive-only port */
				wr_u64(gm + 44, 0xdeadbeefull);
				gm[44 + 8] = MACH_GUARD_UNGUARDED_ON_SEND;
				gm[44 + 9] = 0;
				gm[44 + 10] = MACH_MSG_TYPE_PORT_RECEIVE;
				gm[44 + 11] = MACH_DESC_GUARDED_PORT;
				wr_u32(gm + 44 + 12, gp2);
				mach_msg_destroy(gh);
				int kg1 = mach_port_destruct(t, gp, 0, gval);
				int kg2 = mach_port_mod_refs(t, gp2, MACH_RIGHT_RECEIVE, -1);
				if (kg1 == KR_INVALID_NAME && kg2 == KR_INVALID_NAME)
					g_ok = 1;
				if (kg1 == 0) mach_port_destruct(t, gp, 0, gval);
				if (kg2 == 0) mach_port_mod_refs(t, gp2, MACH_RIGHT_RECEIVE, -1);
			}

			if (ks == 0 && kr == 0 && g_ok &&
			    pre_desc == MACH_RCV_TIMED_OUT && pre_ool == MACH_RCV_TIMED_OUT &&
			    ool_mapped_before && oolp_mapped_before &&
			    post_desc == 0 && post_ool == 0 &&
			    ool_unmapped_after && oolp_unmapped_after &&
			    ks2 == 0 && kr2 == 0 && pre_hdr == MACH_RCV_TIMED_OUT && post_hdr == 0)
				destroy_ok = 1;
		}
		if (src_page) mach_vm_deallocate(t, src_page, PG);
		if (p_hdr) mach_port_mod_refs(t, p_hdr, MACH_RIGHT_RECEIVE, -1);
		if (p_ool) mach_port_mod_refs(t, p_ool, MACH_RIGHT_RECEIVE, -1);
		if (p_desc) mach_port_mod_refs(t, p_desc, MACH_RIGHT_RECEIVE, -1);
		if (q) mach_port_mod_refs(t, q, MACH_RIGHT_RECEIVE, -1);
		if (pfds[0] >= 0) close(pfds[0]);
		if (pfds[1] >= 0) close(pfds[1]);
	}
	printf("destroy_ok=%d\n", destroy_ok);
	fail |= !destroy_ok;

	/* 7. semaphore_create / signal / wait / destroy (exercises mig_call under fallback too) */
	int sem_ok = 0;
	{
		mach_port_t sem = 0;
		if (semaphore_create(t, &sem, SYNC_POLICY_FIFO, 0) == 0 && sem != 0) {
			if (semaphore_signal(sem) == 0 &&
			    semaphore_wait(sem) == 0 &&
			    semaphore_destroy(t, sem) == 0)
				sem_ok = 1;
		}
	}
	printf("sem_ok=%d\n", sem_ok);
	fail |= !sem_ok;

	/* 8. thread_policy through pthread_setschedparam (a MIG call to the thread port, raw and via host ops) */
	int thread_policy_ok = 0;
	{
		struct sched_param sp = { 37, { 0 } };
		void *self = pthread_self();
		int a = pthread_setschedparam(self, 2, &sp);
		sp.sched_priority = 128;
		int b = pthread_setschedparam(self, 2, &sp);
		sp.sched_priority = 31;
		int c = pthread_setschedparam(self, 1, &sp);
		thread_policy_ok = a == 0 && b == 22 && c == 0;
	}
	printf("thread_policy_ok=%d\n", thread_policy_ok);
	fail |= !thread_policy_ok;

	/* 9. mach_vm_map of a memory entry: shared both ways, bad object is the host's send error */
	int vm_map_ok = 0;
	{
		mach_u64 addr = 0, m = 0, esz = PG;
		mach_port_t eh = 0;
		int k_null = mach_vm_map(t, 0, PG, 0, VM_FLAGS_ANYWHERE, 0, 0, 0, 3, 3, VM_INHERIT_COPY);
		if (k_null == KR_INVALID_ARGUMENT && mach_vm_allocate(t, &addr, PG, VM_FLAGS_ANYWHERE) == 0) {
			volatile unsigned char *a = (volatile unsigned char *)(unsigned long)addr;
			a[0] = 0x11;
			if (mach_make_memory_entry_64(t, &esz, addr, VM_PROT_READ | VM_PROT_WRITE, &eh, 0) == 0 && eh) {
				int kr = mach_vm_map(t, &m, PG, 0, VM_FLAGS_ANYWHERE, eh, 0, 0, 3, 3, VM_INHERIT_COPY);
				volatile unsigned char *b = (volatile unsigned char *)(unsigned long)m;
				int shared = 0;
				if (kr == 0 && m != 0 && m != addr && b[0] == 0x11) {
					a[0] = 0x22;
					int s1 = b[0] == 0x22;
					b[PG - 1] = 0x33;
					shared = s1 && a[PG - 1] == 0x33;
				}
				mach_u64 mb = 0;
				int k_bad = mach_vm_map(t, &mb, PG, 0, VM_FLAGS_ANYWHERE, 0x7777u, 0, 0, 3, 3, VM_INHERIT_COPY);
				/* COPY_SEND leaves our right to the entry intact; MOVE_SEND would consume it */
				int k_dealloc_eh = mach_port_deallocate(t, eh);
				if (shared && k_bad == KR_SEND_INVALID_RIGHT && mb == 0 && k_dealloc_eh == 0 && mach_vm_deallocate(t, m, PG) == 0)
					vm_map_ok = 1;
			}
			mach_vm_deallocate(t, addr, PG);
		}
	}
	/* offset, 64-bit size and offset, mask and FIXED|OVERWRITE reach the kernel intact (host-measured results) */
	{
		mach_u64 base = 0, esz = 3 * PG, m = 0, fx = 0, fy;
		mach_port_t e = 0;
		int ok = 0;
		if (mach_vm_allocate(t, &base, 3 * PG, VM_FLAGS_ANYWHERE) == 0) {
			volatile unsigned char *a = (volatile unsigned char *)(unsigned long)base;
			a[PG] = 2; a[2 * PG + 5] = 9;
			if (mach_make_memory_entry_64(t, &esz, base, VM_PROT_READ | VM_PROT_WRITE, &e, 0) == 0 && e) {
				int k_off = mach_vm_map(t, &m, PG, 0, VM_FLAGS_ANYWHERE, e, 2 * PG, 0, 3, 3, VM_INHERIT_COPY);
				int v_off = k_off == 0 && ((volatile unsigned char *)(unsigned long)m)[5] == 9;
				if (k_off == 0) mach_vm_deallocate(t, m, PG);
				m = 0;
				int k_bs = mach_vm_map(t, &m, 0x100000000ull + PG, 0, VM_FLAGS_ANYWHERE, e, 0, 0, 3, 3, VM_INHERIT_COPY);
				m = 0;
				int k_bo = mach_vm_map(t, &m, PG, 0, VM_FLAGS_ANYWHERE, e, 0x100000000ull, 0, 3, 3, VM_INHERIT_COPY);
				m = 0;
				int k_mask = mach_vm_map(t, &m, PG, 0xfffffffull, VM_FLAGS_ANYWHERE, e, 0, 0, 3, 3, VM_INHERIT_COPY);
				int v_mask = k_mask == 0 && (m & 0xfffffffull) == 0;
				if (k_mask == 0) mach_vm_deallocate(t, m, PG);
				mach_vm_allocate(t, &fx, PG, VM_FLAGS_ANYWHERE);
				mach_u64 fx0 = fx;
				int k_fo = mach_vm_map(t, &fx, PG, 0, VM_FLAGS_OVERWRITE, e, PG, 0, 3, 3, VM_INHERIT_COPY);
				int v_fo = 0;
				if (k_fo == 0 && fx == fx0) {
					((volatile unsigned char *)(unsigned long)fx)[1] = 7;
					v_fo = a[PG + 1] == 7;
				}
				fy = fx0;
				int k_fn = mach_vm_map(t, &fy, PG, 0, 0, e, PG, 0, 3, 3, VM_INHERIT_COPY);
				mach_vm_deallocate(t, fx0, PG);
				ok = v_off && k_bs == KR_INVALID_ARGUMENT && k_bo == KR_INVALID_ARGUMENT && v_mask && v_fo && k_fn == KR_NO_SPACE;
				mach_port_deallocate(t, e);
			}
			mach_vm_deallocate(t, base, 3 * PG);
		}
		vm_map_ok &= ok;
	}
	printf("vm_map_ok=%d\n", vm_map_ok);
	fail |= !vm_map_ok;

	/* 10. mach_vm_remap of our own region: shared and private, cur/max as the host reports (3/7 for a vm_allocate region) */
	int vm_remap_ok = 0;
	{
		mach_u64 addr = 0, rs = 0, rc = 0, tmp = 0;
		int cs = 9, xs = 9, cc = 9, xc = 9, ce = 0, xe = 0;
		int k_n1 = mach_vm_remap(t, 0, PG, 0, VM_FLAGS_ANYWHERE, t, 0, 0, &ce, &xe, VM_INHERIT_NONE);
		int k_n2 = mach_vm_remap(t, &tmp, PG, 0, VM_FLAGS_ANYWHERE, t, 0, 0, 0, &xe, VM_INHERIT_NONE);
		int k_n3 = mach_vm_remap(t, &tmp, PG, 0, VM_FLAGS_ANYWHERE, t, 0, 0, &ce, 0, VM_INHERIT_NONE);
		if (k_n1 == KR_INVALID_ARGUMENT && k_n2 == KR_INVALID_ARGUMENT && k_n3 == KR_INVALID_ARGUMENT &&
		    mach_vm_allocate(t, &addr, PG, VM_FLAGS_ANYWHERE) == 0) {
			volatile unsigned char *a = (volatile unsigned char *)(unsigned long)addr;
			a[0] = 0x11;
			int ks = mach_vm_remap(t, &rs, PG, 0, VM_FLAGS_ANYWHERE, t, addr, 0, &cs, &xs, VM_INHERIT_NONE);
			int kc = mach_vm_remap(t, &rc, PG, 0, VM_FLAGS_ANYWHERE, t, addr, 1, &cc, &xc, VM_INHERIT_NONE);
			volatile unsigned char *s = (volatile unsigned char *)(unsigned long)rs;
			volatile unsigned char *c = (volatile unsigned char *)(unsigned long)rc;
			int sem_ok2 = 0;
			if (ks == 0 && kc == 0 && rs && rc && rs != addr && rc != addr && cs == 3 && xs == 7 && cc == 3 && xc == 7 &&
			    s[0] == 0x11 && c[0] == 0x11) {
				a[0] = 0x22;
				int sh = s[0] == 0x22;
				int priv1 = c[0] == 0x11;
				c[0] = 0x66;
				sem_ok2 = sh && priv1 && a[0] == 0x22 && s[0] == 0x22;
			}
			int k_bad = mach_vm_remap(t, &tmp, PG, 0, VM_FLAGS_ANYWHERE, 0x7777u, addr, 1, &ce, &xe, VM_INHERIT_NONE);
			int k_unm = mach_vm_remap(t, &tmp, PG, 0, VM_FLAGS_ANYWHERE, t, 0x10, 1, &ce, &xe, VM_INHERIT_NONE);
			/* COPY_SEND leaves our task right intact, so the cleanup through it must still work */
			int k_d1 = rs ? mach_vm_deallocate(t, rs, PG) : -1;
			int k_d2 = rc ? mach_vm_deallocate(t, rc, PG) : -1;
			int k_d3 = mach_vm_deallocate(t, addr, PG);
			if (sem_ok2 && k_bad == KR_SEND_INVALID_RIGHT && k_unm == KR_INVALID_ADDRESS && !k_d1 && !k_d2 && !k_d3)
				vm_remap_ok = 1;
		}
	}
	/* remap mask, FIXED|OVERWRITE and a 64-bit size reach the kernel intact */
	{
		mach_u64 base = 0, r = 0, rf = 0;
		int ok = 0, c = 9, x = 9;
		if (mach_vm_allocate(t, &base, 3 * PG, VM_FLAGS_ANYWHERE) == 0) {
			volatile unsigned char *a = (volatile unsigned char *)(unsigned long)base;
			a[PG] = 2;
			int k_mask = mach_vm_remap(t, &r, PG, 0xfffffffull, VM_FLAGS_ANYWHERE, t, base, 0, &c, &x, VM_INHERIT_NONE);
			int v_mask = k_mask == 0 && (r & 0xfffffffull) == 0;
			if (k_mask == 0) mach_vm_deallocate(t, r, PG);
			mach_vm_allocate(t, &rf, PG, VM_FLAGS_ANYWHERE);
			mach_u64 rf0 = rf;
			int k_fo = mach_vm_remap(t, &rf, PG, 0, VM_FLAGS_OVERWRITE, t, base + PG, 0, &c, &x, VM_INHERIT_NONE);
			int v_fo = 0;
			if (k_fo == 0 && rf == rf0) {
				((volatile unsigned char *)(unsigned long)rf)[1] = 7;
				v_fo = a[PG + 1] == 7;
			}
			mach_vm_deallocate(t, rf0, PG);
			r = 0;
			int k_bs = mach_vm_remap(t, &r, 0x100000000ull + PG, 0, VM_FLAGS_ANYWHERE, t, base, 0, &c, &x, VM_INHERIT_NONE);
			ok = v_mask && v_fo && k_bs == KR_INVALID_ADDRESS;
			mach_vm_deallocate(t, base, 3 * PG);
		}
		vm_remap_ok &= ok;
	}
	printf("vm_remap_ok=%d\n", vm_remap_ok);
	fail |= !vm_remap_ok;

	/* 11. library calls add no user reference to the task port; the mach_task_self function adds one per call, as on the host */
	int self_refs_ok = 0;
	{
		mach_u32 before = 0, after = 0;
		mach_port_t q = 0;
		if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &q) == 0 &&
		    mach_port_insert_right(t, q, q, MACH_MSG_TYPE_MAKE_SEND) == 0 &&
		    get_refs(t, 0 /* send */, &before) == 0 && before) {
			int calls_ok = 1;
			for (int i = 0; i < 100 && calls_ok; i++) {
				mach_port_t hp = 0;
				unsigned char buf[64];
				__builtin_memset(buf, 0, sizeof buf);
				mach_hdr_t *mh = (mach_hdr_t *)buf;
				mh->bits = MACH_MSG_TYPE_COPY_SEND;
				mh->size = sizeof(mach_hdr_t);
				mh->remote = q;
				calls_ok &= mach_msg(buf, MACH_OPT_SEND, mh->size, 0, 0, 0, 0) == 0;
				calls_ok &= mach_msg(buf, MACH_OPT_RCV | MACH_OPT_RCV_TIMEOUT, 0, sizeof buf, q, 500, 0) == 0;
				mach_msg_destroy(mh);
				calls_ok &= thread_destruct_special_reply_port(thread_get_special_reply_port(), 0) == 0;
				calls_ok &= bootstrap_look_up(0xdead00, "no.server", &hp) != 0; /* fails at the send, still drops its reply port */
				calls_ok &= host_get_special_port(h, HOST_LOCAL_NODE, 99, &hp) == KR_INVALID_ARGUMENT;
			}
			self_refs_ok = calls_ok && get_refs(t, 0, &after) == 0 && after == before;
			for (int i = 0; i < 10; i++) self_refs_ok &= mach_task_self() == t;
			self_refs_ok &= get_refs(t, 0, &after) == 0 && after == before + 10;
		}
		if (q) mach_port_mod_refs(t, q, MACH_RIGHT_RECEIVE, -1);
	}
	printf("self_refs_ok=%d\n", self_refs_ok);
	fail |= !self_refs_ok;

	/* 12. a joined thread leaves no right under its port name, and the loop adds none to the task port */
	int thread_refs_ok = 0;
	{
		mach_u32 before = 0, after = 0;
		mach_port_t idle = 0;
		if (mach_port_allocate(t, MACH_RIGHT_RECEIVE, &idle) == 0 && get_refs(t, 0, &before) == 0) {
			int ok = 1;
			for (int i = 0; i < 50 && ok; i++) {
				void *th = 0;
				worker_port = 0;
				ok = pthread_create(&th, 0, port_worker, 0) == 0 && pthread_join(th, 0) == 0 && worker_port &&
				     name_gone(worker_port, idle);
			}
			thread_refs_ok = ok && get_refs(t, 0, &after) == 0 && after == before;
		}
		if (idle) mach_port_mod_refs(t, idle, MACH_RIGHT_RECEIVE, -1);
	}
	printf("thread_refs_ok=%d\n", thread_refs_ok);
	fail |= !thread_refs_ok;

	printf("ALL_OK=%d\n", fail ? 0 : 1);
	fflush(0);
	_exit(fail ? 1 : 0);
	return fail ? 1 : 0;
}
