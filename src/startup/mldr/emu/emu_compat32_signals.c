/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// The guest's signals in the compatibility-mode backend (emu_compat32.h). The guest's handlers are i386 code, and the
// kernel cannot be given them: it would deliver their signals in the i386 ABI wherever the thread is, also in 64-bit
// code, on the host's stack. So libsystem_kernel routes rt_sigaction, rt_sigprocmask and sigaltstack here (elf_calls
// linux_signal_syscall), mldr keeps the guest's actions and alternate stacks, and the kernel gets a 64-bit handler,
// emu_compat32_signal_entry, for each signal the guest handles:
// - A signal that interrupts guest code (CS is the 32-bit code segment) is delivered there: the handler builds the
//   frame Linux builds for an i386 handler (siginfo, ucontext with the FPU state in the fsave and FXSAVE/XSAVE
//   layouts) on the guest's stack or alternate stack, and changes the interrupted context so that the thread resumes
//   in the guest handler, which returns through the sigreturn trampoline of the gate page (emu_compat32_sigreturn).
// - A signal that arrives while the thread runs 64-bit code (a call into mldr, or a host library) waits: the guest
//   handler may need locks the host code holds. It is blocked in the interrupted context and queued again with its
//   siginfo (to the thread, or to the process if it was sent there, where another thread may take it), and recorded in
//   the block's `held`. The way back into guest code (emu_compat32_x86_64.S) unblocks what `held` records, and the
//   kernel delivers it right there, in guest code. So crossings make no syscall unless a signal waits.
// - A fault in 64-bit code takes the default action: no guest handler can run on host frames.
// - A thread that never runs guest code (a host library's) never runs guest handlers: what reaches it is blocked
//   there and sent to the process again.
// - Single-stepping guest code through the gates goes on in guest code (handle_gate_step).
// The guest's signal mask is the kernel's mask of its thread, less what `held` records. Masked waits (sigsuspend,
// ppoll, pselect6, rt_sigtimedwait, signalfd) go to the kernel as they are.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_compat32_internal.h"
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <ucontext.h>
#include <unistd.h>

// i386 Linux syscall numbers
#define NR32_RT_SIGACTION   174
#define NR32_RT_SIGPROCMASK 175
#define NR32_SIGALTSTACK    186

#define GUEST_NSIG 65
#define GUEST_SIG_DFL 0
#define GUEST_SIG_IGN 1
#define I386_MINSIGSTKSZ 2048
#define GUEST_SS_AUTODISARM (1U << 31)
#define LINUX_SI_KERNEL 0x80
#define LINUX_SI_TIMER  (-2)
#define LINUX_SI_SIGIO  (-5)
#define LINUX_SI_TKILL  (-6)
#define KERNEL_SA_RESTORER 0x04000000UL
#define UC_FP_XSTATE_ 1UL
#define UC_SIGCONTEXT_SS_ 2UL
#define UC_STRICT_RESTORE_SS_ 4UL
#define FP_XSTATE_MAGIC1 0x46505853U
#define FP_XSTATE_MAGIC2 0x46505845U
#define MAX_XSTATE_SIZE (32 * 1024)
#define EFLAGS_TF 0x100
#define EFLAGS_DF 0x400
#define EFLAGS_RF 0x10000
#define UNBLOCKABLE (SIGBIT(SIGKILL) | SIGBIT(SIGSTOP))

// The i386 kernel ABI.
struct i386_sigaction {
	uint32_t handler, flags, restorer;
	uint64_t mask;
} __attribute__((packed));

struct i386_stack {
	uint32_t ss_sp;
	int32_t ss_flags;
	uint32_t ss_size;
};

struct i386_sigcontext {
	uint16_t gs, gsh, fs, fsh, es, esh, ds, dsh;
	uint32_t di, si, bp, sp, bx, dx, cx, ax;
	uint32_t trapno, err, ip;
	uint16_t cs, csh;
	uint32_t flags, sp_at_signal;
	uint16_t ss, ssh;
	uint32_t fpstate, oldmask, cr2;
};

struct i386_ucontext {
	uint32_t uc_flags, uc_link;
	struct i386_stack uc_stack;
	struct i386_sigcontext uc_mcontext;
	uint32_t uc_sigmask[2]; // a 64-bit set, 4-byte aligned in this ABI
};

struct i386_rt_sigframe {
	uint32_t pretcode;
	int32_t sig;
	uint32_t pinfo, puc;
	uint8_t info[128];
	struct i386_ucontext uc;
	uint8_t retcode[8];
	// Not part of the Linux frame: the errno of the thread's last call into mldr. libsystem_kernel asks for it with a
	// second call (elf_calls get_errno), and this handler can run in between.
	int32_t call_errno;
};

// The x87 environment and registers in the fsave layout, in front of the FXSAVE area of an i386 frame's FPU state.
struct i386_fpstate_head {
	uint32_t cw, sw, tag, ipoff, cssel, dataoff, datasel;
	uint8_t st[8][10];
	uint16_t status, magic;
};

struct fxsave64 {
	uint16_t cwd, swd;
	uint8_t ftw, pad0;
	uint16_t fop;
	uint64_t rip, rdp;
	uint32_t mxcsr, mxcsr_mask;
	uint8_t st[8][16];
	uint8_t xmm[16][16];
	uint8_t pad1[48];
	uint32_t sw_magic1, sw_extended_size;
	uint64_t sw_xfeatures;
	uint32_t sw_xstate_size;
	uint32_t sw_pad[7];
};

_Static_assert(sizeof(struct i386_sigaction) == 20, "i386 struct sigaction");
_Static_assert(sizeof(struct i386_sigcontext) == 88, "i386 struct sigcontext");
_Static_assert(sizeof(struct i386_ucontext) == 116, "i386 struct ucontext");
_Static_assert(offsetof(struct i386_rt_sigframe, call_errno) == 268, "i386 struct rt_sigframe");
_Static_assert(offsetof(struct i386_rt_sigframe, uc) == 144, "i386 rt_sigframe uc");
_Static_assert(sizeof(struct i386_fpstate_head) == 112, "i386 struct _fpstate head");
_Static_assert(sizeof(struct fxsave64) == 512, "FXSAVE area");
_Static_assert(offsetof(struct fxsave64, sw_magic1) == 464, "fpx_sw_bytes");

// The kernel's struct sigaction on x86_64.
struct kernel_sigaction {
	uint64_t handler;
	uint64_t flags;
	uint64_t restorer;
	uint64_t mask;
};

struct guest_action {
	uint32_t handler, flags, restorer;
	uint64_t mask;
};

// Read by the handlers, so each field is loaded and stored whole; changed under the lock.
static struct guest_action g_actions[GUEST_NSIG];
static pthread_mutex_t g_actions_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t g_actions_once = PTHREAD_ONCE_INIT;
// Signals held on a thread that had no block yet (emu_compat32_signals_thread_init moves them there).
static __thread uint64_t t_host_held;

static long raw_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6)
{
	long ret;
	register long r10 __asm__("r10") = a4;
	register long r8 __asm__("r8") = a5;
	register long r9 __asm__("r9") = a6;
	__asm__ volatile("syscall" : "=a"(ret) : "0"(nr), "D"(a1), "S"(a2), "d"(a3), "r"(r10), "r"(r8), "r"(r9)
		: "rcx", "r11", "memory");
	return ret;
}

#define SYS(nr, ...) raw_syscall_n(nr, __VA_ARGS__, 0, 0, 0, 0, 0, 0)
#define raw_syscall_n(nr, a1, a2, a3, a4, a5, a6, ...) \
	raw_syscall(nr, (long)(a1), (long)(a2), (long)(a3), (long)(a4), (long)(a5), (long)(a6))

static long copy_in(void* dst, uint32_t src, size_t len)
{
	if (src == 0 || (uint64_t)src + len > (1ULL << 32))
		return -EFAULT;
	struct iovec local = { dst, len }, remote = { (void*)(uintptr_t)src, len };
	return SYS(SYS_process_vm_readv, SYS(SYS_getpid, 0), &local, 1, &remote, 1, 0) == (long)len ? 0 : -EFAULT;
}

static long copy_out(uint32_t dst, const void* src, size_t len)
{
	if (dst == 0 || (uint64_t)dst + len > (1ULL << 32))
		return -EFAULT;
	struct iovec local = { (void*)src, len }, remote = { (void*)(uintptr_t)dst, len };
	return SYS(SYS_process_vm_writev, SYS(SYS_getpid, 0), &local, 1, &remote, 1, 0) == (long)len ? 0 : -EFAULT;
}

static struct guest_action load_action(int sig)
{
	struct guest_action a;
	a.handler = __atomic_load_n(&g_actions[sig].handler, __ATOMIC_ACQUIRE);
	a.flags = __atomic_load_n(&g_actions[sig].flags, __ATOMIC_RELAXED);
	a.restorer = __atomic_load_n(&g_actions[sig].restorer, __ATOMIC_RELAXED);
	a.mask = __atomic_load_n(&g_actions[sig].mask, __ATOMIC_RELAXED);
	return a;
}

static void store_action(int sig, const struct guest_action* a)
{
	__atomic_store_n(&g_actions[sig].flags, a->flags, __ATOMIC_RELAXED);
	__atomic_store_n(&g_actions[sig].restorer, a->restorer, __ATOMIC_RELAXED);
	__atomic_store_n(&g_actions[sig].mask, a->mask, __ATOMIC_RELAXED);
	__atomic_store_n(&g_actions[sig].handler, a->handler, __ATOMIC_RELEASE);
}

// The guest starts with the dispositions it inherited: an ignored signal stays ignored across execve.
static void init_actions(void)
{
	for (int sig = 1; sig < GUEST_NSIG; sig++) {
		struct kernel_sigaction old;
		if (sig != SIGKILL && sig != SIGSTOP && SYS(SYS_rt_sigaction, sig, 0, &old, 8) == 0
				&& old.handler == (uint64_t)(uintptr_t)SIG_IGN)
			g_actions[sig].handler = GUEST_SIG_IGN;
	}
}

static long install_host_action(int sig, const struct guest_action* a)
{
	struct kernel_sigaction k;
	memset(&k, 0, sizeof(k));
	k.restorer = (uint64_t)(uintptr_t)emu_compat32_host_restorer;
	if (a->handler <= GUEST_SIG_IGN) {
		k.handler = a->handler;
		k.flags = KERNEL_SA_RESTORER | (a->flags & (SA_NOCLDSTOP | SA_NOCLDWAIT));
	} else {
		// Runs on the thread's host alternate stack with every signal blocked; the mask a guest handler runs with
		// is set in the context it returns to.
		k.handler = (uint64_t)(uintptr_t)emu_compat32_signal_entry;
		k.flags = KERNEL_SA_RESTORER | SA_SIGINFO | SA_ONSTACK | (a->flags & (SA_RESTART | SA_NOCLDSTOP | SA_NOCLDWAIT));
		k.mask = ~0ULL;
	}
	return SYS(SYS_rt_sigaction, sig, &k, 0, 8);
}

void emu_compat32_signals_thread_init(struct emu_compat32_thread* t)
{
	pthread_once(&g_actions_once, init_actions);
	__atomic_fetch_or(&t->held, t_host_held, __ATOMIC_RELAXED);
	t_host_held = 0;
}

void emu_compat32_signals_fork_lock(void)
{
	pthread_mutex_lock(&g_actions_lock);
}

void emu_compat32_signals_fork_unlock(bool is_child)
{
	if (is_child)
		pthread_mutex_init(&g_actions_lock, NULL);
	else
		pthread_mutex_unlock(&g_actions_lock);
}

static long sys_rt_sigaction(int32_t sig, uint32_t act, uint32_t oact, uint32_t size)
{
	if (size != sizeof(uint64_t) || sig < 1 || sig >= GUEST_NSIG)
		return -EINVAL;
	struct i386_sigaction in;
	if (act) {
		if (copy_in(&in, act, sizeof(in)) != 0)
			return -EFAULT;
		if (sig == SIGKILL || sig == SIGSTOP)
			return -EINVAL;
	}
	pthread_once(&g_actions_once, init_actions);
	pthread_mutex_lock(&g_actions_lock);
	const struct guest_action prev = load_action(sig);
	long ret = 0;
	if (act) {
		const struct guest_action a = { in.handler, in.flags, in.restorer, in.mask };
		// the table first: a signal that reaches the host handler must find the action it was installed for
		store_action(sig, &a);
		ret = install_host_action(sig, &a);
		if (ret != 0)
			store_action(sig, &prev);
	}
	pthread_mutex_unlock(&g_actions_lock);
	if (ret == 0 && oact) {
		const struct i386_sigaction out = { prev.handler, prev.flags, prev.restorer, prev.mask };
		ret = copy_out(oact, &out, sizeof(out));
	}
	return ret;
}

// The kernel's mask is the guest's, plus what `held` records (blocked to wait for guest code) and, on a guest
// thread, the C library's own signals.
static long sys_rt_sigprocmask(struct emu_compat32_thread* t, int32_t how, uint32_t set, uint32_t oset, uint32_t size)
{
	if (size != sizeof(uint64_t))
		return -EINVAL;
	uint64_t s = 0;
	if (set && copy_in(&s, set, sizeof(s)) != 0)
		return -EFAULT;
	const uint64_t held = __atomic_load_n(&t->held, __ATOMIC_RELAXED);
	const uint64_t internal = t->keeps_internal_blocked ? LIBC_INTERNAL_SIGNALS : 0;
	uint64_t old = 0, k;
	long ret;
	if (!set) {
		ret = SYS(SYS_rt_sigprocmask, SIG_BLOCK, 0, &old, 8);
	} else if (how == SIG_BLOCK) {
		k = s;
		ret = SYS(SYS_rt_sigprocmask, SIG_BLOCK, &k, &old, 8);
		__atomic_fetch_and(&t->held, ~s, __ATOMIC_RELAXED);
	} else if (how == SIG_UNBLOCK) {
		k = s & ~(internal | held);
		ret = SYS(SYS_rt_sigprocmask, SIG_UNBLOCK, &k, &old, 8);
	} else if (how == SIG_SETMASK) {
		k = s | internal | (held & ~s);
		ret = SYS(SYS_rt_sigprocmask, SIG_SETMASK, &k, &old, 8);
		__atomic_fetch_and(&t->held, ~s, __ATOMIC_RELAXED);
	} else {
		return -EINVAL;
	}
	if (ret != 0)
		return ret;
	if (oset) {
		const uint64_t guest_old = old & ~held;
		return copy_out(oset, &guest_old, sizeof(guest_old));
	}
	return 0;
}

// Linux's rules, with the guest's stack pointer `esp`; restore is sigreturn's, which ignores errors.
static long set_guest_altstack(struct emu_compat32_thread* t, const struct i386_stack* ss, uint32_t esp)
{
	struct emu_guest_stack* cur = &t->guest_altstack;
	if (emu_on_guest_stack(cur, esp))
		return -EPERM;
	const uint32_t mode = (uint32_t)ss->ss_flags & ~GUEST_SS_AUTODISARM;
	if (mode != 0 && mode != EMU_GUEST_SS_ONSTACK && mode != EMU_GUEST_SS_DISABLE)
		return -EINVAL;
	if (mode == EMU_GUEST_SS_DISABLE) {
		cur->sp = 0;
		cur->size = 0;
		cur->flags = EMU_GUEST_SS_DISABLE;
	} else {
		if (ss->ss_size < I386_MINSIGSTKSZ)
			return -ENOMEM;
		cur->sp = ss->ss_sp;
		cur->size = ss->ss_size;
		cur->flags = 0;
	}
	return 0;
}

static struct i386_stack guest_altstack_at(const struct emu_compat32_thread* t, uint32_t esp)
{
	const struct emu_guest_stack* cur = &t->guest_altstack;
	struct i386_stack out = { (uint32_t)cur->sp, 0, (uint32_t)cur->size };
	if (cur->flags & EMU_GUEST_SS_DISABLE)
		out.ss_flags = EMU_GUEST_SS_DISABLE;
	else if (emu_on_guest_stack(cur, esp))
		out.ss_flags = EMU_GUEST_SS_ONSTACK;
	return out;
}

static long sys_sigaltstack(struct emu_compat32_thread* t, uint32_t ss, uint32_t oss)
{
	const struct i386_stack old = guest_altstack_at(t, t->guest_esp);
	if (ss) {
		struct i386_stack in;
		if (copy_in(&in, ss, sizeof(in)) != 0)
			return -EFAULT;
		long ret = set_guest_altstack(t, &in, t->guest_esp);
		if (ret != 0)
			return ret;
	}
	return oss ? copy_out(oss, &old, sizeof(old)) : 0;
}

long emu_compat32_signal_syscall(uint32_t nr, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
	struct emu_compat32_thread* t = emu_compat32_thread_block();
	if (!t)
		return -ENOSYS;
	switch (nr) {
	case NR32_RT_SIGACTION:
		return sys_rt_sigaction((int32_t)a1, a2, a3, a4);
	case NR32_RT_SIGPROCMASK:
		return sys_rt_sigprocmask(t, (int32_t)a1, a2, a3, a4);
	case NR32_SIGALTSTACK:
		return sys_sigaltstack(t, a1, a2);
	default:
		return -ENOSYS;
	}
}

static uint64_t context_mask(const ucontext_t* uc)
{
	uint64_t m;
	memcpy(&m, &uc->uc_sigmask, sizeof(m));
	return m;
}

static void set_context_mask(ucontext_t* uc, uint64_t m)
{
	m &= ~UNBLOCKABLE;
	memcpy(&uc->uc_sigmask, &m, sizeof(m));
}

// A signal for what the thread itself just did. Many of them have a code of their own; a general protection fault (an
// address that is not canonical, a misaligned SSE operand) and int3 come with SI_KERNEL. Nobody can send either.
static bool is_fault(int sig, const siginfo_t* info)
{
	return (sig == SIGSEGV || sig == SIGBUS || sig == SIGILL || sig == SIGFPE || sig == SIGTRAP)
		&& info->si_code > 0 && info->si_code <= LINUX_SI_KERNEL;
}

// Whether returning to the interrupted code raises the signal again. Traps are reported after the instruction.
static bool fault_repeats(int sig, const siginfo_t* info)
{
	return sig != SIGTRAP && is_fault(sig, info);
}

// The default action, applied by the kernel: a fault that repeats happens again when the handler returns; any other
// signal is sent again, and arrives when the handler returns.
static void take_default_action(int sig, ucontext_t* uc, bool repeats)
{
	struct kernel_sigaction dfl;
	memset(&dfl, 0, sizeof(dfl));
	SYS(SYS_rt_sigaction, sig, &dfl, 0, 8);
	set_context_mask(uc, context_mask(uc) & ~SIGBIT(sig));
	if (!repeats)
		SYS(SYS_tgkill, SYS(SYS_getpid, 0), SYS(SYS_gettid, 0), sig);
}

// The thread runs 64-bit code: the signal waits, blocked, for guest code (see the top of the file).
static void hold_signal(struct emu_compat32_thread* t, int sig, siginfo_t* info, ucontext_t* uc)
{
	set_context_mask(uc, context_mask(uc) | SIGBIT(sig));
	if (t)
		__atomic_fetch_or(&t->held, SIGBIT(sig), __ATOMIC_RELAXED);
	else
		t_host_held |= SIGBIT(sig);
	const long pid = SYS(SYS_getpid, 0), tid = SYS(SYS_gettid, 0);
	// Sent to the process: back to it, so that a thread in guest code may take it. The kernel lets only the main
	// thread queue a siginfo it did not make up itself; on another thread it waits here.
	if (info->si_code != LINUX_SI_TKILL && SYS(SYS_rt_sigqueueinfo, pid, sig, info) == 0)
		return;
	if (!t && info->si_code != LINUX_SI_TKILL) {
		SYS(SYS_kill, pid, sig);
		return;
	}
	if (SYS(SYS_rt_tgsigqueueinfo, pid, tid, sig, info) != 0)
		SYS(SYS_tgkill, pid, tid, sig);
}

static void put32(uint8_t* p, uint32_t v)
{
	memcpy(p, &v, 4);
}

static uint32_t get32(const uint8_t* p)
{
	uint32_t v;
	memcpy(&v, p, 4);
	return v;
}

static uint64_t get64(const uint8_t* p)
{
	uint64_t v;
	memcpy(&v, p, 8);
	return v;
}

// The kernel's siginfo_t in the i386 (compat) layout, by the layout the signal and its code select.
static void convert_siginfo(const siginfo_t* in, uint8_t out[128])
{
	const uint8_t* s = (const uint8_t*)in;
	memset(out, 0, 128);
	const int32_t sig = in->si_signo, code = in->si_code;
	put32(out + 0, (uint32_t)sig);
	put32(out + 4, (uint32_t)in->si_errno);
	put32(out + 8, (uint32_t)code);
	enum { L_KILL, L_TIMER, L_RT, L_CHLD, L_FAULT, L_POLL, L_SYS } layout = L_KILL;
	if (code > 0 && code < LINUX_SI_KERNEL) {
		if (sig == SIGILL || sig == SIGFPE || sig == SIGSEGV || sig == SIGBUS || sig == SIGTRAP)
			layout = L_FAULT;
		else if (sig == SIGCHLD)
			layout = L_CHLD;
		else if (sig == SIGPOLL)
			layout = L_POLL;
		else if (sig == SIGSYS)
			layout = L_SYS;
	} else if (code == LINUX_SI_TIMER) {
		layout = L_TIMER;
	} else if (code == LINUX_SI_SIGIO) {
		layout = L_POLL;
	} else if (code < 0) {
		layout = L_RT;
	}
	// The 64-bit union starts at 16, the i386 one at 12.
	switch (layout) {
	case L_KILL:
		put32(out + 12, get32(s + 16));
		put32(out + 16, get32(s + 20));
		break;
	case L_TIMER:
	case L_RT:
		put32(out + 12, get32(s + 16));
		put32(out + 16, get32(s + 20));
		put32(out + 20, get32(s + 24));
		break;
	case L_CHLD:
		put32(out + 12, get32(s + 16));
		put32(out + 16, get32(s + 20));
		put32(out + 20, get32(s + 24));
		put32(out + 24, (uint32_t)get64(s + 32));
		put32(out + 28, (uint32_t)get64(s + 40));
		break;
	case L_FAULT:
		put32(out + 12, (uint32_t)get64(s + 16));
		if (sig == SIGBUS && (code == BUS_MCEERR_AR || code == BUS_MCEERR_AO)) {
			memcpy(out + 16, s + 24, 2);
		} else if (sig == SIGSEGV && code == SEGV_BNDERR) {
			put32(out + 20, (uint32_t)get64(s + 32));
			put32(out + 24, (uint32_t)get64(s + 40));
		} else if (sig == SIGSEGV && code == SEGV_PKUERR) {
			put32(out + 20, get32(s + 32));
		} else if (sig == SIGTRAP && code == 6) { // TRAP_PERF
			put32(out + 16, (uint32_t)get64(s + 24));
			put32(out + 20, get32(s + 32));
			put32(out + 24, get32(s + 36));
		}
		break;
	case L_POLL:
		put32(out + 12, (uint32_t)get64(s + 16));
		put32(out + 16, get32(s + 24));
		break;
	case L_SYS:
		put32(out + 12, (uint32_t)get64(s + 16));
		put32(out + 16, get32(s + 24));
		put32(out + 20, get32(s + 28));
		break;
	}
}

// The full x87 tag word from the abridged one of FXSAVE and the registers (Intel SDM, FXSAVE).
static uint32_t full_tag_word(const struct fxsave64* fx)
{
	const unsigned top = (fx->swd >> 11) & 7;
	uint32_t tag = 0;
	for (unsigned phys = 0; phys < 8; phys++) {
		uint32_t t;
		if (!(fx->ftw & (1u << phys))) {
			t = 3; // empty
		} else {
			const uint8_t* r = fx->st[(phys - top) & 7];
			uint64_t significand;
			uint16_t exponent;
			memcpy(&significand, r, 8);
			memcpy(&exponent, r + 8, 2);
			exponent &= 0x7fff;
			if (exponent == 0x7fff)
				t = 2; // special
			else if (exponent == 0)
				t = significand == 0 ? 1 : 2; // zero, or denormal
			else
				t = (significand >> 63) ? 0 : 2; // valid, or unnormal
		}
		tag |= t << (2 * phys);
	}
	return tag | 0xffff0000u;
}

static void fsave_head_from_fxsave(const struct fxsave64* fx, struct i386_fpstate_head* h)
{
	memset(h, 0, sizeof(*h));
	h->cw = fx->cwd | 0xffff0000u;
	h->sw = fx->swd | 0xffff0000u;
	h->tag = full_tag_word(fx);
	h->ipoff = (uint32_t)fx->rip;
	h->cssel = USER32_CS | ((uint32_t)fx->fop << 16);
	h->dataoff = (uint32_t)fx->rdp;
	h->datasel = USER_DS | 0xffff0000u;
	for (int i = 0; i < 8; i++)
		memcpy(h->st[i], fx->st[i], 10);
	h->status = fx->swd;
	h->magic = 0; // FXSAVE data follows
}

// What sigreturn takes from the fsave part of an i386 frame, over its FXSAVE part, as Linux does.
static void fxsave_from_fsave_head(const struct i386_fpstate_head* h, struct fxsave64* fx)
{
	fx->cwd = (uint16_t)h->cw;
	fx->swd = (uint16_t)h->sw;
	uint8_t ftw = 0;
	for (unsigned phys = 0; phys < 8; phys++) {
		if (((h->tag >> (2 * phys)) & 3) != 3)
			ftw |= (uint8_t)(1u << phys);
	}
	fx->ftw = ftw;
	fx->fop = (uint16_t)(h->cssel >> 16);
	fx->rip = h->ipoff;
	fx->rdp = h->dataoff;
	for (int i = 0; i < 8; i++) {
		memcpy(fx->st[i], h->st[i], 10);
		memset(fx->st[i] + 10, 0, 6);
	}
}

// The FPU state a handler starts with, as Linux gives it: the x87 and SSE state at reset, AVX and later off.
static void reset_fpu_state(struct fxsave64* fx, bool xsave)
{
	const uint32_t mxcsr_mask = fx->mxcsr_mask;
	const uint32_t magic1 = fx->sw_magic1, extended = fx->sw_extended_size, xsize = fx->sw_xstate_size;
	const uint64_t xfeatures = fx->sw_xfeatures;
	memset(fx, 0, offsetof(struct fxsave64, sw_magic1));
	fx->cwd = 0x37f;
	fx->mxcsr = 0x1f80;
	fx->mxcsr_mask = mxcsr_mask;
	fx->sw_magic1 = magic1;
	fx->sw_extended_size = extended;
	fx->sw_xfeatures = xfeatures;
	fx->sw_xstate_size = xsize;
	if (xsave) {
		uint64_t* xstate_bv = (uint64_t*)((uint8_t*)fx + 512);
		*xstate_bv &= 0x203; // x87, SSE (both at reset above) and PKRU, which stays
	}
}

// The size of the FPU state the host frame at `fx` holds (FXSAVE, or XSAVE with its trailer), 0 for none.
static uint32_t host_fpu_size(const struct fxsave64* fx, bool* xsave)
{
	*xsave = false;
	if (!fx)
		return 0;
	if (fx->sw_magic1 == FP_XSTATE_MAGIC1 && fx->sw_xstate_size >= 512 + 64 && fx->sw_xstate_size <= MAX_XSTATE_SIZE) {
		uint32_t magic2;
		memcpy(&magic2, (const uint8_t*)fx + fx->sw_xstate_size, 4);
		if (magic2 == FP_XSTATE_MAGIC2) {
			*xsave = true;
			return fx->sw_xstate_size + 4;
		}
	}
	return 512;
}

// Puts the frame of the guest handler for `sig` (action `a`) on the guest's stack, or its alternate stack, and sets the
// interrupted context to run it. false if the frame cannot be written there.
static bool deliver_frame(struct emu_compat32_thread* t, int sig, const siginfo_t* info, ucontext_t* uc,
	const struct guest_action* a, uint64_t guest_mask)
{
	greg_t* g = uc->uc_mcontext.gregs;
	const uint32_t esp = (uint32_t)g[REG_RSP];
	const int call_errno = errno;
	const struct emu_guest_stack alt = t->guest_altstack;
	uint32_t sp = esp;
	if ((a->flags & SA_ONSTACK) && !(alt.flags & EMU_GUEST_SS_DISABLE) && !emu_on_guest_stack(&alt, esp))
		sp = (uint32_t)(alt.sp + alt.size);

	struct fxsave64* hfx = (struct fxsave64*)uc->uc_mcontext.fpregs;
	bool xsave;
	const uint32_t fpu_size = host_fpu_size(hfx, &xsave);
	const uint64_t buf_fx = fpu_size ? (((uint64_t)sp - fpu_size) & ~63ULL) : sp;
	const uint64_t fpstate = fpu_size ? buf_fx - sizeof(struct i386_fpstate_head) : sp;
	const uint64_t frame64 = (((fpstate - sizeof(struct i386_rt_sigframe)) + 4) & ~15ULL) - 4;
	if (fpstate > sp || frame64 > fpstate || frame64 < 4096)
		return false;
	const uint32_t frame = (uint32_t)frame64;

	struct i386_rt_sigframe f;
	memset(&f, 0, sizeof(f));
	f.pretcode = emu_compat32_sigreturn_eip();
	f.sig = sig;
	f.pinfo = frame + offsetof(struct i386_rt_sigframe, info);
	f.puc = frame + offsetof(struct i386_rt_sigframe, uc);
	convert_siginfo(info, f.info);
	f.uc.uc_flags = xsave ? UC_FP_XSTATE_ : 0;
	f.uc.uc_stack = guest_altstack_at(t, esp);
	struct i386_sigcontext* sc = &f.uc.uc_mcontext;
	uint16_t gs;
	__asm__ volatile("movw %%gs, %0" : "=r"(gs));
	sc->gs = gs;
	sc->fs = t->block_sel;
	sc->es = sc->ds = USER_DS;
	sc->di = (uint32_t)g[REG_RDI];
	sc->si = (uint32_t)g[REG_RSI];
	sc->bp = (uint32_t)g[REG_RBP];
	sc->sp = esp;
	sc->bx = (uint32_t)g[REG_RBX];
	sc->dx = (uint32_t)g[REG_RDX];
	sc->cx = (uint32_t)g[REG_RCX];
	sc->ax = (uint32_t)g[REG_RAX];
	sc->trapno = (uint32_t)g[REG_TRAPNO];
	sc->err = (uint32_t)g[REG_ERR];
	sc->ip = (uint32_t)g[REG_RIP];
	sc->cs = USER32_CS;
	sc->flags = (uint32_t)g[REG_EFL];
	sc->sp_at_signal = esp;
	sc->ss = USER_DS;
	sc->fpstate = fpu_size ? (uint32_t)fpstate : 0;
	sc->oldmask = (uint32_t)guest_mask;
	sc->cr2 = (uint32_t)g[REG_CR2];
	memcpy(f.uc.uc_sigmask, &guest_mask, sizeof(guest_mask));
	static const uint8_t retcode[8] = { 0xb8, 0xad, 0x00, 0x00, 0x00, 0xcd, 0x80, 0x00 }; // movl $173, %eax; int $0x80
	memcpy(f.retcode, retcode, sizeof(retcode));
	f.call_errno = call_errno;

	struct i386_fpstate_head head;
	struct iovec local[3] = { { &f, sizeof(f) } }, remote[3] = { { (void*)(uintptr_t)frame, sizeof(f) } };
	size_t n = 1, total = sizeof(f);
	uint32_t extended = 0;
	if (fpu_size) {
		fsave_head_from_fxsave(hfx, &head);
		if (xsave) {
			// the i386 frame's XSAVE area also covers the fsave part in front of it
			extended = hfx->sw_extended_size;
			hfx->sw_extended_size = extended + sizeof(head);
		}
		local[1] = (struct iovec){ &head, sizeof(head) };
		remote[1] = (struct iovec){ (void*)(uintptr_t)fpstate, sizeof(head) };
		local[2] = (struct iovec){ hfx, fpu_size };
		remote[2] = (struct iovec){ (void*)(uintptr_t)buf_fx, fpu_size };
		n = 3;
		total += sizeof(head) + fpu_size;
	}
	const long written = SYS(SYS_process_vm_writev, SYS(SYS_getpid, 0), local, n, remote, n, 0);
	if (xsave)
		hfx->sw_extended_size = extended;
	if (written != (long)total)
		return false;

	g[REG_RIP] = a->handler;
	g[REG_RSP] = frame;
	g[REG_RAX] = (uint32_t)sig;
	g[REG_RDX] = f.pinfo;
	g[REG_RCX] = f.puc;
	g[REG_EFL] &= ~(greg_t)(EFLAGS_DF | EFLAGS_TF | EFLAGS_RF);
	if (fpu_size)
		reset_fpu_state(hfx, xsave);
	return true;
}

// The thread runs guest code: its handler runs now.
static void deliver_in_guest(struct emu_compat32_thread* t, int sig, siginfo_t* info, ucontext_t* uc)
{
	const struct guest_action a = load_action(sig);
	if (a.handler == GUEST_SIG_IGN)
		return; // ignored since the signal was sent
	if (a.handler == GUEST_SIG_DFL) {
		take_default_action(sig, uc, fault_repeats(sig, info));
		return;
	}
	const uint64_t kernel_mask = context_mask(uc);
	const uint64_t guest_mask = kernel_mask & ~__atomic_load_n(&t->held, __ATOMIC_RELAXED);
	if (!deliver_frame(t, sig, info, uc, &a, guest_mask)) {
		// No room for the frame: as Linux, a SIGSEGV instead, which its own handler may take on an alternate stack.
		if (sig == SIGSEGV) {
			take_default_action(SIGSEGV, uc, false);
		} else {
			set_context_mask(uc, kernel_mask & ~SIGBIT(SIGSEGV));
			SYS(SYS_tgkill, SYS(SYS_getpid, 0), SYS(SYS_gettid, 0), SIGSEGV);
		}
		return;
	}
	uint64_t blocked = kernel_mask | a.mask;
	if (!(a.flags & SA_NODEFER))
		blocked |= SIGBIT(sig);
	set_context_mask(uc, blocked);
	if (a.flags & SA_RESETHAND) {
		// not under the lock, which a handler cannot take; a concurrent rt_sigaction wins
		__atomic_store_n(&g_actions[sig].handler, GUEST_SIG_DFL, __ATOMIC_RELEASE);
		struct kernel_sigaction dfl;
		memset(&dfl, 0, sizeof(dfl));
		SYS(SYS_rt_sigaction, sig, &dfl, 0, 8);
	}
}

// Single-stepping guest code (the trap flag) traps at the first instruction of a 64-bit gate after the far call or
// jump: mldr's code runs without it, and the way back into guest code sets it again (T_STEP), so that the next step is
// in guest code, as after a syscall on macOS. True if the signal was that trap.
static bool handle_gate_step(struct emu_compat32_thread* t, int sig, ucontext_t* uc)
{
	uint32_t size;
	const uint32_t gate = emu_compat32_gate_page(&size);
	greg_t* g = uc->uc_mcontext.gregs;
	if (sig != SIGTRAP || !t || !gate || !(g[REG_EFL] & EFLAGS_TF)
			|| (uint64_t)g[REG_RIP] - gate >= EMU_COMPAT32_GATE_CODE64_SIZE
			|| (uint16_t)g[REG_CSGSFS] == emu_compat32_code32_sel)
		return false;
	g[REG_EFL] &= ~(greg_t)EFLAGS_TF;
	t->step = 1;
	return true;
}

void emu_compat32_signal_handler(int sig, siginfo_t* info, void* ucv, struct emu_compat32_thread* fs_block)
{
	const int saved_errno = errno;
	ucontext_t* uc = ucv;
	struct emu_compat32_thread* t = fs_block ? fs_block : emu_compat32_thread_block();
	const uint16_t cs = (uint16_t)uc->uc_mcontext.gregs[REG_CSGSFS];
	if (handle_gate_step(t, sig, uc)) {
		// the trap of a step into the gates
	} else if (t && cs == emu_compat32_code32_sel) {
		deliver_in_guest(t, sig, info, uc);
	} else if (is_fault(sig, info)) {
		take_default_action(sig, uc, fault_repeats(sig, info));
	} else {
		const struct guest_action a = load_action(sig);
		if (a.handler == GUEST_SIG_DFL)
			take_default_action(sig, uc, false);
		else if (a.handler != GUEST_SIG_IGN)
			hold_signal(t, sig, info, uc);
	}
	errno = saved_errno;
}

// The kernel refused a frame, or the guest gave one that cannot be read: as Linux, the process gets SIGSEGV.
static void bad_frame(void)
{
	struct kernel_sigaction dfl;
	memset(&dfl, 0, sizeof(dfl));
	SYS(SYS_rt_sigaction, SIGSEGV, &dfl, 0, 8);
	uint64_t segv = SIGBIT(SIGSEGV);
	SYS(SYS_rt_sigprocmask, SIG_UNBLOCK, &segv, 0, 8);
	SYS(SYS_tgkill, SYS(SYS_getpid, 0), SYS(SYS_gettid, 0), SIGSEGV);
	__builtin_trap();
}

void emu_compat32_sigreturn(struct emu_compat32_thread* t, uint32_t guest_esp)
{
	const uint32_t frame = guest_esp - 4;
	struct i386_rt_sigframe f;
	if (copy_in(&f, frame, sizeof(f)) != 0)
		bad_frame();
	const struct i386_sigcontext* sc = &f.uc.uc_mcontext;

	// the host's rt_sigframe: the slot of its return address, then the ucontext
	struct {
		uint64_t pretcode;
		ucontext_t uc;
	} hf __attribute__((aligned(16)));
	memset(&hf, 0, sizeof(hf));
	hf.uc.uc_flags = UC_SIGCONTEXT_SS_ | UC_STRICT_RESTORE_SS_;
	greg_t* g = hf.uc.uc_mcontext.gregs;
	g[REG_RAX] = sc->ax;
	g[REG_RBX] = sc->bx;
	g[REG_RCX] = sc->cx;
	g[REG_RDX] = sc->dx;
	g[REG_RSI] = sc->si;
	g[REG_RDI] = sc->di;
	g[REG_RBP] = sc->bp;
	g[REG_RSP] = sc->sp;
	g[REG_RIP] = sc->ip;
	g[REG_EFL] = sc->flags;
	g[REG_CSGSFS] = (greg_t)(USER32_CS | ((uint64_t)USER_DS << 48));

	uint8_t* fpbuf = NULL;
	if (sc->fpstate) {
		struct i386_fpstate_head head;
		struct fxsave64 fx;
		if (copy_in(&head, sc->fpstate, sizeof(head)) != 0
				|| copy_in(&fx, sc->fpstate + sizeof(head), sizeof(fx)) != 0)
			bad_frame();
		uint32_t size = 512;
		if (fx.sw_magic1 == FP_XSTATE_MAGIC1 && fx.sw_xstate_size >= 512 + 64 && fx.sw_xstate_size <= MAX_XSTATE_SIZE)
			size = fx.sw_xstate_size + 4;
		fpbuf = __builtin_alloca(size + 64);
		fpbuf = (uint8_t*)(((uintptr_t)fpbuf + 63) & ~(uintptr_t)63);
		if (copy_in(fpbuf, sc->fpstate + sizeof(head), size) != 0)
			bad_frame();
		fxsave_from_fsave_head(&head, (struct fxsave64*)fpbuf);
		if (size > 512)
			hf.uc.uc_flags |= UC_FP_XSTATE_;
		hf.uc.uc_mcontext.fpregs = (fpregset_t)fpbuf;
	}

	// The host's alternate stack stays (the kernel installs the one the ucontext names); the guest's is the one the
	// frame names, as with Linux's sigreturn, unless the guest is on it.
	stack_t host_alt;
	if (SYS(SYS_sigaltstack, 0, &host_alt) != 0)
		host_alt.ss_flags = SS_DISABLE;
	host_alt.ss_flags &= ~SS_ONSTACK;
	hf.uc.uc_stack = host_alt;
	set_guest_altstack(t, &f.uc.uc_stack, guest_esp);

	// What `held` records is unblocked with the frame's mask: the kernel delivers it in the guest code sigreturn goes
	// back to.
	uint64_t mask;
	memcpy(&mask, f.uc.uc_sigmask, sizeof(mask));
	if (t->keeps_internal_blocked)
		mask |= LIBC_INTERNAL_SIGNALS;
	__atomic_store_n(&t->held, 0, __ATOMIC_RELAXED);
	// A step the guest handler's return took into the gates ends there unless the frame goes back into the gates'
	// trampolines (a held signal's handler), which set the trap flag again: what the thread resumes is the frame's
	// state, its flags included, as with sigreturn on macOS.
	uint32_t gate_size;
	const uint32_t gate = emu_compat32_gate_page(&gate_size);
	if (!(sc->ip - gate < gate_size))
		t->step = 0;
	set_context_mask(&hf.uc, mask);
	errno = f.call_errno;
	emu_compat32_sigreturn64(&hf.uc, t->block_sel);
}
