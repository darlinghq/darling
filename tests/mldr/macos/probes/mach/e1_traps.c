/* SPDX-License-Identifier: GPL-3.0-only */
/* Mach traps issued with svc #0x80, no libSystem calls. Prints name=0xVALUE. Modes (argv[1]) that
 * must be killed: s = legacy mach_msg_trap send, k = send-only to a kernel object, v = vector form. */
#include "mach_raw.h"

static long mig_try(u32 port, i32 id, i32 a, i32 b, mig_t *r) { i32 x[2] = { a, b }; return mig(port, id, x, 8, r, MSG2_KOBJ); }

int main(int argc, char **argv)
{
	u32 task = task_self(), thr = (u32)T(N_THREAD_SELF), host = (u32)T(N_HOST_SELF), rp = (u32)T(N_REPLY_PORT), name = 0;
	char mode = argc > 1 ? argv[1][0] : 0;
	if (mode == 'b') T(-200); /* invalid trap number: SIGSYS */
	T(N_PORT_ALLOCATE, task, RECEIVE, &name);
	long ins = T(N_PORT_INSERT_RIGHT, task, name, name, MAKE_SEND);
	if (mode == 's') { /* legacy send: killed by a guard */
		struct { hdr_t h; u32 p; } g = { { BITS(COPY_SEND, 0), 28, name, 0, 0, 1 }, 1 };
		T(N_MSG, &g, O_SEND, 28, 0, 0, 0, 0);
	}
	if (mode == 'k') { /* send-only to the task port */
		hdr_t g = { BITS(COPY_SEND, 0), 24, task, 0, 0, 3409 };
		mmsg(&g, O_SEND | MSG2_KOBJ, 24, 0, 0, 0, 0);
	}
	if (mode == 'v') { /* vector form */
		struct { hdr_t h; u32 p; } g = { { BITS(COPY_SEND, 0), 28, name, 0, 0, 1 }, 1 };
		u64 vec[2] = { (u64)&g, 28 };
		trap(N_MSG2, (long)vec, O_SEND | 0x1000000000UL | MSG2, (u64)g.h.bits | (28UL << 32), name, 1UL << 32, 0, 0, 0);
	}
	if (mode) { out("survived\n"); sys(1, 0, 0, 0); }
	/* identities: four different names with different rights and kernel-object types */
	outn("task_self_stable", task_self() == task);
	outn("names_distinct", task != thr && task != host && task != rp && thr != host && thr != rp && host != rp);
	struct { hdr_t h; u32 pad[16]; } t = { { 0 } };
	outn("reply_port_is_receive_right", mmsg(&t, O_RCV | O_RCV_TIMEOUT, 0, rp, sizeof t, 5, 0) == 0x10004003);
	outn("thread_self_is_not_receive", mmsg(&t, O_RCV | O_RCV_TIMEOUT, 0, thr, sizeof t, 5, 0) == 0x10004002);
	mig_t r = { { 0 }, { 0 } };
	outn("host_info_on_host_rc", (mig_try(host, 200, 1, 12, &r), mig_rc(&r))); /* HOST_BASIC_INFO */
	outn("host_info_on_thread_rc", (mig_try(thr, 200, 1, 12, &r), mig_rc(&r))); /* 4: not a host port */
	i32 which = 4;
	outn("mig_reply_id_is_request_plus_100", (mig(task, 3409, &which, 4, &r, MSG2_KOBJ), r.h.id == 3509));
	outn("mig_bad_args_rc", (mig(task, 3410, &which, 4, &r, MSG2_KOBJ), mig_rc(&r))); /* needs a descriptor: -304 */
	outn("mig_bad_id_rc", (mig(task, 3999, &which, 4, &r, MSG2_KOBJ), mig_rc(&r)));
	/* ports: allocate, send to ourselves via mach_msg2, receive */
	outn("insert_right_kr", ins);
	struct { hdr_t h; u32 payload; u32 pad[16]; } m = { { BITS(COPY_SEND, 0), sizeof(hdr_t) + 4, name, 0, 0, 4242 }, 0xfeedbeef };
	outn("send_kr", mmsg(&m, O_SEND, m.h.size, 0, 0, 0, 0));
	struct { hdr_t h; u32 payload; u32 pad[16]; } q = { { 0 } };
	outn("recv_kr", mmsg(&q, O_RCV | O_RCV_TIMEOUT, 0, name, sizeof q, 1000, 0));
	outn("recv_id", q.h.id); outn("recv_payload", q.payload);
	outn("old_trap_rcv_timeout_kr", T(N_MSG, &q, O_RCV | O_RCV_TIMEOUT, 0, sizeof q, name, 10, 0));
	outn("dealloc_kr", T(N_PORT_DEALLOCATE, task, name));
	outn("dealloc_again_kr", T(N_PORT_DEALLOCATE, task, name)); /* 0x11 invalid right, as observed */
	u32 n2 = 0; T(N_PORT_ALLOCATE, task, RECEIVE, &n2);
	outn("mod_refs_drop_kr", T(N_PORT_MOD_REFS, task, n2, RECEIVE, -1));
	outn("mod_refs_again_fails", T(N_PORT_MOD_REFS, task, n2, RECEIVE, -1) != 0);
	/* swtch_pri returns a boolean (0 or 1); thread_switch returns 0 */
	outn("swtch_pri_ok", (u64)T(N_SWTCH_PRI, 0) <= 1); outn("thread_switch_kr", T(N_THREAD_SWITCH, 0, 1, 0));
	/* port_construct (-24): options {flags, pad, queue limit, ...} layout is our guess; kr 0 is the evidence */
	struct { u32 flags, pad; u64 qlimit; u32 stflags, pad2; u64 ctx; } co = { 1, 0, 5, 0, 0, 0 };
	u32 cn = 0; outn("port_construct_kr", T(-24, task, &co, 0, &cn)); outn("port_destruct_kr", T(N_PORT_DESTRUCT, task, cn, 0, 0));
	u64 addr = 0;
	outn("vm_allocate_kr", T(N_VM_ALLOCATE, task, &addr, 0x4000, 1)); outn("vm_allocate_aligned", addr && (addr & 0x3fff) == 0);
	if (addr) { *(volatile int *)addr = 7; outn("vm_dealloc_kr", T(N_VM_DEALLOCATE, task, addr, 0x4000)); }
	/* semaphores: create by MIG on the task port (id 3418: policy, value), then signal and wait by trap */
	u32 sem = 0;
	outn("sem_create_kr", mig_try(task, 3418, 0, 0, &r)); outn("sem_create_rc", mig_rc(&r));
	if (r.h.bits & COMPLEX) sem = r.body[1];
	outn("sem_create_name_nonzero", sem != 0); outn("sem_signal_kr", T(N_SEM_SIGNAL, sem)); outn("sem_wait_kr", T(N_SEM_WAIT, sem));
	outn("sem_bad_name_kr", T(N_SEM_SIGNAL, 0x1234));
	u32 tm_ = (u32)T(N_MK_TIMER_CREATE);
	outn("mk_timer_create_nonzero", tm_ != 0);
	if (tm_) {
		outn("mk_timer_arm_kr", T(N_MK_TIMER_ARM, tm_, 1)); /* absolute time 1 is in the past */
		struct { hdr_t h; u32 body[16]; } tm = { { 0 } };
		outn("mk_timer_fire_kr", mmsg(&tm, O_RCV | O_RCV_TIMEOUT, 0, tm_, sizeof tm, 2000, 0));
		outn("mk_timer_destroy_kr", T(N_MK_TIMER_DESTROY, tm_));
	}
	int pid = 0;
	outn("pid_for_task_kr", T(N_PID_FOR_TASK, task, &pid)); outn("pid_matches_getpid", pid == sys(20, 0, 0, 0));
	u32 other = 0; outn("task_for_pid_self_kr", T(N_TASK_FOR_PID, task, sys(20, 0, 0, 0), &other));
	other = 0; outn("task_for_pid_1_kr", T(N_TASK_FOR_PID, task, 1, &other));
	sys(1, 0, 0, 0);
	return 0;
}
