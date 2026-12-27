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
mach_port_t thread_get_special_reply_port(void) { return (mach_port_t)MACH_T1(MACH_N_THREAD_GET_SPECIAL_REPLY_PORT, 0); }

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
	MIG_HOST_REQ_NOTIFY = 217, MIG_HOST_GET_SPECIAL = 412,
	MIG_PORT_REQ_NOTIFY = 3213, MIG_KOBJECT = 3230,
	MIG_TASK_GET_SPECIAL = 3409, MIG_TASK_SET_SPECIAL = 3410,
	MIG_SEM_CREATE = 3418, MIG_SEM_DESTROY = 3419,
	MIG_THREAD_POLICY = 3616,
	MIG_VM_MAP = 4811, MIG_VM_REMAP = 4813, MIG_MAKE_MEM_ENTRY_64 = 4817,
	KOBJECT_NONE = 0xffffffffu, KR_INVALID_ARGUMENT = 4,
	MACH_PORT_DEAD_VAL = 0xffffffffu,
	MACH_BITS_REMOTE_MASK = 0x1fu, MACH_BITS_LOCAL_MASK = 0x1f00u, MACH_BITS_VOUCHER_MASK = 0x1f0000u,
	MACH_TYPE_PORT_RECEIVE = 16u, MACH_TYPE_PORT_SEND = 17u, MACH_TYPE_PORT_SEND_ONCE = 18u,
	MACH_DESC_PORT = 0u, MACH_DESC_OOL = 1u, MACH_DESC_OOL_PORTS = 2u,
	MACH_DESC_OOL_VOLATILE = 3u, MACH_DESC_GUARDED_PORT = 4u,
	MACH_GUARD_UNGUARDED_ON_SEND = 0x2u
};
typedef struct { mach_hdr_t h; mach_u32 body[80]; } mig_msg_t; // 80 words: room for a 68-word ARM_THREAD_STATE64 reply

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

kern_return_t mach_vm_allocate(mach_port_t target, mach_u64 *address, mach_u64 size, int flags)
{
	if (!address) return KR_INVALID_ARGUMENT;
	return mach_vm_allocate_trap(target, address, size, flags);
}

kern_return_t mach_vm_deallocate(mach_port_t target, mach_u64 address, mach_u64 size)
{
	return (kern_return_t)MACH_T3(MACH_N_VM_DEALLOCATE, target, address, size);
}

kern_return_t thread_destruct_special_reply_port(mach_port_t reply_port, int rights)
{
	mach_port_t self = mach_task_self();
	switch (rights) {
	case 0: /* THREAD_SPECIAL_REPLY_PORT_ALL */
		return mach_port_destruct(self, reply_port, -1, 0);
	case 1: /* THREAD_SPECIAL_REPLY_PORT_RECEIVE_ONLY */
		return mach_port_destruct(self, reply_port, 0, 0);
	case 2: /* THREAD_SPECIAL_REPLY_PORT_SEND_ONLY */
		return mach_port_deallocate(self, reply_port);
	default:
		return KR_INVALID_ARGUMENT;
	}
}

static mach_u32 rd_u32(const unsigned char *p)
{
	mach_u32 v = 0;
	__builtin_memcpy(&v, p, sizeof v);
	return v;
}

static mach_u64 rd_u64(const unsigned char *p)
{
	mach_u64 v = 0;
	__builtin_memcpy(&v, p, sizeof v);
	return v;
}

static void destroy_port_right(mach_port_t self, mach_port_t name, mach_u32 disp)
{
	if (!name || name == MACH_PORT_DEAD_VAL) return;
	if (disp == MACH_TYPE_PORT_RECEIVE)
		mach_port_mod_refs(self, name, MACH_RIGHT_RECEIVE, -1);
	else if (disp == MACH_TYPE_PORT_SEND || disp == MACH_TYPE_PORT_SEND_ONCE)
		mach_port_deallocate(self, name);
}

// Reclaims port rights and OOL memory attached to a received message (descriptor widths on arm64:
// 12B port, 16B ool / ool_ports / guarded_port, with type at byte offset 11).
void mach_msg_destroy(mach_hdr_t *msg)
{
	if (!msg || msg->size < sizeof(mach_hdr_t)) return;
	mach_port_t self = mach_task_self();
	mach_u32 bits = msg->bits;
	destroy_port_right(self, msg->remote, bits & MACH_BITS_REMOTE_MASK);
	/* msg->local is the receiver's own receive port, not a transferred right. */
	destroy_port_right(self, msg->voucher, (bits & MACH_BITS_VOUCHER_MASK) >> 16);
	if (!(bits & MACH_BITS_COMPLEX) || msg->size < sizeof(mach_hdr_t) + 4) return;
	const unsigned char *base = (const unsigned char *)msg;
	mach_u32 count = rd_u32(base + sizeof(mach_hdr_t));
	mach_u32 off = sizeof(mach_hdr_t) + 4;
	for (mach_u32 i = 0; i < count; i++) {
		if (off > msg->size || msg->size - off < 12u) break;
		unsigned char type = base[off + 11];
		if (type == MACH_DESC_PORT) {
			destroy_port_right(self, rd_u32(base + off), base[off + 10]);
			off += 12u;
		} else if (type == MACH_DESC_OOL || type == MACH_DESC_OOL_VOLATILE) {
			if (msg->size - off < 16u) break;
			mach_u64 addr = rd_u64(base + off);
			mach_u32 sz = rd_u32(base + off + 12);
			if (addr && sz) vm_deallocate(self, addr, sz);
			off += 16u;
		} else if (type == MACH_DESC_OOL_PORTS) {
			if (msg->size - off < 16u) break;
			mach_u64 addr = rd_u64(base + off);
			mach_u32 disp = base[off + 10];
			mach_u32 pcnt = rd_u32(base + off + 12);
			if (addr && pcnt) {
				const unsigned char *pbytes = (const unsigned char *)(unsigned long)addr;
				for (mach_u32 j = 0; j < pcnt; j++)
					destroy_port_right(self, rd_u32(pbytes + (mach_u64)j * 4u), disp);
				vm_deallocate(self, addr, (mach_u64)pcnt * sizeof(mach_port_t));
			}
			off += 16u;
		} else if (type == MACH_DESC_GUARDED_PORT) {
			if (msg->size - off < 16u) break;
			mach_u64 guard = rd_u64(base + off);
			mach_u32 flags = (mach_u32)base[off + 8] | ((mach_u32)base[off + 9] << 8);
			mach_u32 disp = base[off + 10];
			mach_port_t name = rd_u32(base + off + 12);
			if (name && name != MACH_PORT_DEAD_VAL) {
				if (disp == MACH_TYPE_PORT_RECEIVE && !(flags & MACH_GUARD_UNGUARDED_ON_SEND))
					mach_port_destruct(self, name, 0, guard);
				else
					destroy_port_right(self, name, disp);
			}
			off += 16u;
		} else {
			break;
		}
	}
}

kern_return_t host_get_special_port(mach_port_t host, int node, int which, mach_port_t *port)
{
	if (!port) return KR_INVALID_ARGUMENT;
	*port = 0;
	if (g_use_fallback && g_host_ops)
		return g_host_ops->host_get_special_port_fn(host, node, which, port);
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = (mach_u32)node; m.body[3] = (mach_u32)which;
	int kr = mig_call(host, MIG_HOST_GET_SPECIAL, &m, sizeof(mach_hdr_t) + 16, 0);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) {
		if (m.h.size < sizeof(mach_hdr_t) + 16) return KR_INVALID_ARGUMENT;
		*port = m.body[1];
		return 0;
	}
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	return (kern_return_t)m.body[2];
}

kern_return_t host_request_notification(mach_port_t host, int notify_type, mach_port_t notify_port)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->host_request_notification_fn(host, notify_type, notify_port);
	mig_msg_t m = { { 0 } };
	m.body[0] = 1;
	m.body[1] = notify_port;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_MAKE_ONCE << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)notify_type;
	int kr = mig_call(host, MIG_HOST_REQ_NOTIFY, &m, sizeof(mach_hdr_t) + 28, 1);
	if (kr) return kr;
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	return (kern_return_t)m.body[2];
}

kern_return_t mach_port_request_notification(mach_port_t task, mach_port_t name, int msgid,
	mach_u32 sync, mach_port_t notify, mach_u32 notify_poly, mach_port_t *previous)
{
	if (!previous) return KR_INVALID_ARGUMENT;
	*previous = 0;
	if (g_use_fallback && g_host_ops)
		return g_host_ops->mach_port_request_notification_fn(task, name, msgid, sync, notify, notify_poly, previous);
	mig_msg_t m = { { 0 } };
	m.body[0] = 1;
	m.body[1] = notify;
	m.body[2] = 0;
	m.body[3] = (notify_poly & 0xffu) << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = name;
	m.body[7] = (mach_u32)msgid;
	m.body[8] = sync;
	int kr = mig_call(task, MIG_PORT_REQ_NOTIFY, &m, sizeof(mach_hdr_t) + 36, 1);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) {
		if (m.h.size < sizeof(mach_hdr_t) + 16) return KR_INVALID_ARGUMENT;
		*previous = m.body[1];
		return 0;
	}
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	return (kern_return_t)m.body[2];
}

kern_return_t mach_make_memory_entry_64(mach_port_t target_task, mach_u64 *size, mach_u64 offset,
	int permission, mach_port_t *object_handle, mach_port_t parent_entry)
{
	if (!size || !object_handle) return KR_INVALID_ARGUMENT;
	*object_handle = 0;
	if (g_use_fallback && g_host_ops) {
		uint64_t sz = *size;
		int kr = g_host_ops->mach_make_memory_entry_64_fn(target_task, &sz, offset, permission, object_handle, parent_entry);
		*size = (mach_u64)sz;
		return kr;
	}
	mig_msg_t m = { { 0 } };
	m.body[0] = 1;
	m.body[1] = parent_entry;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)(*size & 0xffffffffu);
	m.body[7] = (mach_u32)(*size >> 32);
	m.body[8] = (mach_u32)(offset & 0xffffffffu);
	m.body[9] = (mach_u32)(offset >> 32);
	m.body[10] = (mach_u32)permission;
	int kr = mig_call(target_task, MIG_MAKE_MEM_ENTRY_64, &m, sizeof(mach_hdr_t) + 44, 1);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) {
		if (m.h.size < sizeof(mach_hdr_t) + 32) return KR_INVALID_ARGUMENT;
		*object_handle = m.body[1];
		*size = (mach_u64)m.body[6] | ((mach_u64)m.body[7] << 32);
		return 0;
	}
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	return (kern_return_t)m.body[2];
}

// mach_vm_map(target, *address, size, mask, flags, object, offset, copy, cur, max, inherit): MIG 4811, complex (the object is a port
// descriptor, so it precedes the NDR). Request words after the NDR: address(2) size(2) mask(2) flags offset(2) copy cur max inherit.
// Reply {NDR, RetCode, address(2)}. A NULL address is KERN_INVALID_ARGUMENT where the host crashes (deliberate).
kern_return_t mach_vm_map(mach_port_t target, mach_u64 *address, mach_u64 size, mach_u64 mask, int flags,
	mach_port_t object, mach_u64 offset, int copy, int cur, int max, int inheritance)
{
	if (!address) return KR_INVALID_ARGUMENT;
	if (g_use_fallback && g_host_ops) {
		uint64_t a = *address;
		int kr = g_host_ops->mach_vm_map_fn(target, &a, size, mask, flags, object, offset, copy, cur, max, inheritance);
		if (!kr) *address = (mach_u64)a;
		return kr;
	}
	mig_msg_t m = { { 0 } };
	m.body[0] = 1;
	m.body[1] = object;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)(*address & 0xffffffffu); m.body[7] = (mach_u32)(*address >> 32);
	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = (mach_u32)(size >> 32);
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(offset & 0xffffffffu); m.body[14] = (mach_u32)(offset >> 32);
	m.body[15] = (mach_u32)copy;
	m.body[16] = (mach_u32)cur;
	m.body[17] = (mach_u32)max;
	m.body[18] = (mach_u32)inheritance;
	int kr = mig_call(target, MIG_VM_MAP, &m, sizeof(mach_hdr_t) + 76, 1);
	if (kr) return kr;
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	if (m.body[2]) return (kern_return_t)m.body[2];
	if (m.h.size < sizeof(mach_hdr_t) + 20) return KR_INVALID_ARGUMENT;
	*address = (mach_u64)m.body[3] | ((mach_u64)m.body[4] << 32);
	return 0;
}

// mach_vm_remap(target, *target_address, size, mask, flags, src_task, src_address, copy, *cur, *max, inherit): MIG 4813, complex (the
// src_task descriptor precedes the NDR). Request words after the NDR: target_address(2) size(2) mask(2) flags src_address(2) copy
// inherit. Reply {NDR, RetCode, target_address(2), cur, max}. NULL out-pointers are KERN_INVALID_ARGUMENT where the host crashes.
kern_return_t mach_vm_remap(mach_port_t target, mach_u64 *target_address, mach_u64 size, mach_u64 mask, int flags,
	mach_port_t src_task, mach_u64 src_address, int copy, int *cur, int *max, int inheritance)
{
	if (!target_address || !cur || !max) return KR_INVALID_ARGUMENT;
	if (g_use_fallback && g_host_ops) {
		uint64_t a = *target_address;
		int c = 0, x = 0;
		int kr = g_host_ops->mach_vm_remap_fn(target, &a, size, mask, flags, src_task, src_address, copy, &c, &x, inheritance);
		if (!kr) { *target_address = (mach_u64)a; *cur = c; *max = x; }
		return kr;
	}
	mig_msg_t m = { { 0 } };
	m.body[0] = 1;
	m.body[1] = src_task;
	m.body[2] = 0;
	m.body[3] = (mach_u32)MACH_DISP_COPY_SEND << 16;
	m.body[4] = 0; m.body[5] = 1;
	m.body[6] = (mach_u32)(*target_address & 0xffffffffu); m.body[7] = (mach_u32)(*target_address >> 32);
	m.body[8] = (mach_u32)(size & 0xffffffffu); m.body[9] = (mach_u32)(size >> 32);
	m.body[10] = (mach_u32)(mask & 0xffffffffu); m.body[11] = (mach_u32)(mask >> 32);
	m.body[12] = (mach_u32)flags;
	m.body[13] = (mach_u32)(src_address & 0xffffffffu); m.body[14] = (mach_u32)(src_address >> 32);
	m.body[15] = (mach_u32)copy;
	m.body[16] = (mach_u32)inheritance;
	int kr = mig_call(target, MIG_VM_REMAP, &m, sizeof(mach_hdr_t) + 68, 1);
	if (kr) return kr;
	if (m.h.size < sizeof(mach_hdr_t) + 12) return KR_INVALID_ARGUMENT;
	if (m.body[2]) return (kern_return_t)m.body[2];
	if (m.h.size < sizeof(mach_hdr_t) + 28) return KR_INVALID_ARGUMENT;
	*target_address = (mach_u64)m.body[3] | ((mach_u64)m.body[4] << 32);
	*cur = (int)m.body[5];
	*max = (int)m.body[6];
	return 0;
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
	*semaphore = 0;
	if (g_use_fallback && g_host_ops)
		return g_host_ops->semaphore_create_fn(task, semaphore, policy, value);
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = (mach_u32)policy; m.body[3] = (mach_u32)value;
	int kr = mig_call(task, MIG_SEM_CREATE, &m, sizeof(mach_hdr_t) + 16, 0);
	if (kr) return kr;
	if (m.h.bits & MACH_BITS_COMPLEX) { *semaphore = m.body[1]; return 0; }
	return (kern_return_t)m.body[2];
}

kern_return_t semaphore_destroy(mach_port_t task, mach_port_t semaphore)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->semaphore_destroy_fn(task, semaphore);
	mig_msg_t m = { { 0 } };
	m.body[0] = 1; m.body[1] = semaphore; m.body[2] = 0; m.body[3] = (mach_u32)MACH_DISP_MOVE_SEND << 16;
	int kr = mig_call(task, MIG_SEM_DESTROY, &m, sizeof(mach_hdr_t) + 16, 1);
	return kr ? kr : (kern_return_t)m.body[2];
}

// thread_policy(thread, policy, base[count], set_limit = TRUE): base is a variable array (max 5), so set_limit follows its last word.
kern_return_t libsystem_thread_policy(mach_port_t thread, int policy, const int *base, mach_u32 count)
{
	if (g_use_fallback && g_host_ops)
		return g_host_ops->thread_policy_fn(thread, policy, base, count, 1);
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = (mach_u32)policy; m.body[3] = count;
	for (mach_u32 i = 0; i < count; i++) m.body[4 + i] = (mach_u32)base[i];
	m.body[4 + count] = 1;
	int kr = mig_call(thread, MIG_THREAD_POLICY, &m, sizeof(mach_hdr_t) + 4 * (5 + count), 0);
	return kr ? kr : (kern_return_t)m.body[2];
}

// ---- task, thread-state and port-set calls for objc4 and CoreFoundation (message ids from the public subsystems 3400, 3600 and 3200,
// confirmed by libsystem_objcsup.sh). The host's mach_msg cannot reach kernel objects, so launcher fallback mode answers KERN_FAILURE.
enum { MIG_TASK_THREADS = 3402, MIG_THREAD_GET_STATE = 3603, MIG_PORT_INSERT_MEMBER = 3226, MIG_PORT_EXTRACT_MEMBER = 3227,
	KR_FAILURE = 5, MIG_ARRAY_TOO_LARGE = -307, THREAD_STATE_WORDS = 76 };

// reply: complex, one out-of-line port array (address, flags, count) whose ports are send rights; the caller vm_deallocates the array
kern_return_t task_threads(mach_port_t task, mach_port_t **threads, mach_u32 *count)
{
	if (!threads || !count) return KR_INVALID_ARGUMENT;
	if (g_use_fallback && g_host_ops) return KR_FAILURE;
	mig_msg_t m = { { 0 } };
	int kr = mig_call(task, MIG_TASK_THREADS, &m, sizeof(mach_hdr_t), 0);
	if (kr) return kr;
	if (!(m.h.bits & MACH_BITS_COMPLEX)) return (kern_return_t)m.body[2];
	*threads = (mach_port_t *)(((mach_u64)m.body[2] << 32) | m.body[1]);
	*count = m.body[4];
	return 0;
}

// A state larger than THREAD_STATE_WORDS (ARM_NEON_STATE64 and up) does not fit the reply buffer: the call fails in mach_msg.
kern_return_t thread_get_state(mach_port_t thread, int flavor, mach_u32 *state, mach_u32 *count)
{
	if (!state || !count) return KR_INVALID_ARGUMENT;
	if (g_use_fallback && g_host_ops) return KR_FAILURE;
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = (mach_u32)flavor; m.body[3] = *count;
	int kr = mig_call(thread, MIG_THREAD_GET_STATE, &m, sizeof(mach_hdr_t) + 16, 0);
	if (kr) return kr;
	if (m.body[2]) return (kern_return_t)m.body[2];
	mach_u32 n = m.body[3], cap = *count;
	if (n > THREAD_STATE_WORDS) return KR_FAILURE;
	for (mach_u32 i = 0; i < n && i < cap; i++) state[i] = m.body[4 + i];
	*count = n;
	return n > cap ? MIG_ARRAY_TOO_LARGE : 0;
}

static kern_return_t port_member_call(int id, mach_port_t task, mach_port_t name, mach_port_t pset)
{
	if (g_use_fallback && g_host_ops) return KR_FAILURE;
	mig_msg_t m = { { 0 } };
	ndr(&m); m.body[2] = name; m.body[3] = pset;
	int kr = mig_call(task, id, &m, sizeof(mach_hdr_t) + 16, 0);
	return kr ? kr : (kern_return_t)m.body[2];
}
kern_return_t mach_port_insert_member(mach_port_t task, mach_port_t name, mach_port_t pset) { return port_member_call(MIG_PORT_INSERT_MEMBER, task, name, pset); }
kern_return_t mach_port_extract_member(mach_port_t task, mach_port_t name, mach_port_t pset) { return port_member_call(MIG_PORT_EXTRACT_MEMBER, task, name, pset); }

// objc's block trampolines map pages with vm_remap only for the Qt and Steam executables (objc-block-trampolines.mm); a caller that
// reaches it gets KERN_FAILURE and falls back to copying.
kern_return_t vm_remap(mach_port_t target, mach_u64 *address, mach_u64 size, mach_u64 mask, int flags, mach_port_t src_task,
	mach_u64 src_address, int copy, int *cur_prot, int *max_prot, int inheritance)
{
	(void)target; (void)address; (void)size; (void)mask; (void)flags; (void)src_task; (void)src_address; (void)copy;
	(void)cur_prot; (void)max_prot; (void)inheritance;
	return KR_FAILURE;
}

// mk_timer traps (-91 to -94): the timer is a port that receives a message at the absolute deadline (mach_absolute_time ticks).
mach_port_t mk_timer_create(void) { return (mach_port_t)MACH_T1(-91, 0); }
kern_return_t mk_timer_destroy(mach_port_t timer) { return (kern_return_t)MACH_T1(-92, timer); }
kern_return_t mk_timer_arm(mach_port_t timer, mach_u64 expire_time) { return (kern_return_t)MACH_T2(-93, timer, expire_time); }
kern_return_t mk_timer_cancel(mach_port_t timer, mach_u64 *result_time) { return (kern_return_t)MACH_T2(-94, timer, result_time); }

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
	    !ops->mach_msg_fn || !ops->task_get_special_port_fn || !ops->task_set_special_port_fn ||
	    !ops->semaphore_create_fn || !ops->semaphore_destroy_fn ||
	    !ops->host_get_special_port_fn || !ops->host_request_notification_fn ||
	    !ops->mach_port_request_notification_fn || !ops->mach_make_memory_entry_64_fn || !ops->thread_policy_fn ||
	    !ops->mach_vm_map_fn || !ops->mach_vm_remap_fn)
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
			if (!v) continue;
			g_host_ops = parse_host_ops(v);
			// a launcher/dylib version or table mismatch must stop here, not call through a stale table
			if (!g_host_ops) { say("libSystem: darling_mach_ops from launcher is invalid or a different version\n"); _exit(70); }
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
