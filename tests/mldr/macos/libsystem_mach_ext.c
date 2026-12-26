/* SPDX-License-Identifier: GPL-3.0-only */
/* Release -O2 guest test for the 7 Mach APIs in private libSystem.B.dylib,
 * plus fallback-mode semaphore/MIG coverage. */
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

int main(void)
{
	mach_port_t t = mach_task_self();
	mach_port_t h = mach_host_self();
	int fail = 0;

	/* 1. mach_vm_allocate / mach_vm_deallocate */
	int vm_ok = 0;
	{
		mach_u64 addr = 0;
		int kr_null = mach_vm_allocate(t, 0, 16384, VM_FLAGS_ANYWHERE);
		int kr = mach_vm_allocate(t, &addr, 16384, VM_FLAGS_ANYWHERE);
		if (kr_null == KR_INVALID_ARGUMENT && kr == 0 && addr != 0) {
			unsigned char *p = (unsigned char *)(unsigned long)addr;
			p[0] = 0xa5; p[16383] = 0x5a;
			if (p[0] == 0xa5 && p[16383] == 0x5a && mach_vm_deallocate(t, addr, 16384) == 0)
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
		mach_u64 addr = 0, esz = 16384;
		mach_port_t eh = 0xbeefu, eh_bad = 0xbeefu;
		int k_null = mach_make_memory_entry_64(t, 0, 0, VM_PROT_READ, &eh, 0);
		int k_null2 = mach_make_memory_entry_64(t, &esz, 0, VM_PROT_READ, 0, 0);
		if (k_null == KR_INVALID_ARGUMENT && k_null2 == KR_INVALID_ARGUMENT &&
		    mach_vm_allocate(t, &addr, 16384, VM_FLAGS_ANYWHERE) == 0) {
			*(unsigned char *)(unsigned long)addr = 0x42;
			int kr = mach_make_memory_entry_64(t, &esz, addr, VM_PROT_READ | VM_PROT_WRITE, &eh, 0);
			mach_u64 bsz = 16384;
			int kr_bad = mach_make_memory_entry_64(t, &bsz, 0x100000000ull, VM_PROT_READ, &eh_bad, 0);
			/* Read-only page must reject VM_PROT_READ | VM_PROT_WRITE entry creation. */
			int mp_rc = mprotect((void *)(unsigned long)addr, 16384, VM_PROT_READ);
			mach_u64 rosz = 16384;
			mach_port_t eh_ro = 0;
			int kr_ro = mach_make_memory_entry_64(t, &rosz, addr, VM_PROT_READ | VM_PROT_WRITE, &eh_ro, 0);
			if (kr == 0 && eh != 0 && esz == 16384 && kr_bad != 0 && eh_bad == 0 &&
			    mp_rc == 0 && kr_ro == KR_PROTECTION_FAILURE && eh_ro == 0)
				mem_entry_ok = 1;
			if (eh) mach_port_deallocate(t, eh);
			if (eh_ro) mach_port_deallocate(t, eh_ro);
			mach_vm_deallocate(t, addr, 16384);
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
		    mach_vm_allocate(t, &src_page, 16384, VM_FLAGS_ANYWHERE) == 0 &&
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
			/* desc 1: OOL 16384B */
			wr_u64(msg + 40, src_page);
			msg[40 + 8] = 0; /* keep src_page mapped */
			msg[40 + 9] = 0; /* PHYSICAL/VIRTUAL default copy */
			msg[40 + 11] = MACH_DESC_OOL;
			wr_u32(msg + 40 + 12, 16384);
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
		if (src_page) mach_vm_deallocate(t, src_page, 16384);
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

	printf("ALL_OK=%d\n", fail ? 0 : 1);
	fflush(0);
	_exit(fail ? 1 : 0);
	return fail ? 1 : 0;
}
