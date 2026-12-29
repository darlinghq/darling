/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "emu_arm64_signals.h"
#include "emu_arm64_blocking.h"
#include "emu_arm64_vm.h"

#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <unistd.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <ucontext.h>

// The wire offsets are defined by Linux arch/arm64/include/uapi/asm/{signal,
// sigcontext,ucontext}.h. Base AArch64 supplies an FPSIMD record and no SVE.
enum {
	ARM64_SIGSTACK_MIN = 5120,
	ARM64_FPSIMD_MAGIC = 0x46508001,
	ARM64_DEBUG_MAGIC = 0x44425201, // Darling's own
	ARM64_SA_RESTORER = 0x04000000,
	ARM64_SS_AUTODISARM = 0x80000000u,
	ARM64_PSTATE_NZCV = 0xf0000000u,
};

struct arm64_fpsimd_record {
	uint32_t type, size;
	uint32_t fpsr, fpcr;
	uint64_t v[32][2];
};

// Not a record of Linux: the breakpoint and watchpoint registers darlingserver arms, which the guest's handler puts
// behind the FPSIMD record when it sets DARLING_EMU_ARM64_PSTATE_DEBUG (sigexc.c).
struct arm64_debug_record {
	uint32_t type, size;
	struct darling_emu_arm64_debug_registers registers;
};

struct arm64_signal_context {
	uint64_t flags;
	uint64_t link;
	struct emu_arm64_sigstack stack;
	uint64_t mask;
	uint8_t mask_reserved[120];
	_Alignas(16) uint64_t fault_address;
	uint64_t x[31];
	uint64_t sp, pc, pstate;
	_Alignas(16) uint8_t records[4096];
};

struct arm64_signal_frame {
	siginfo_t info;
	struct arm64_signal_context context;
	uint64_t frame_link[2];
	// Not part of the Linux frame: behind it, where a guest does not look.
	_Alignas(16) int call_errno;
};

_Static_assert(sizeof(siginfo_t) == 128, "Linux LP64 siginfo size");
_Static_assert(offsetof(struct arm64_signal_context, fault_address) == 176, "Linux AArch64 mcontext offset");
_Static_assert(offsetof(struct arm64_signal_context, records) == 464, "Linux AArch64 context record offset");
_Static_assert(sizeof(struct arm64_fpsimd_record) == 528, "Linux AArch64 FPSIMD record size");
_Static_assert(offsetof(struct arm64_signal_frame, frame_link) == 4688, "Linux AArch64 frame record offset");

static _Thread_local struct emu_arm64_signals* current_signals;
static _Thread_local _Atomic(sigjmp_buf*) exec_boundary;
_Static_assert(ATOMIC_POINTER_LOCK_FREE == 2, "signal-safe exec boundary");
static pthread_mutex_t actions_lock = PTHREAD_MUTEX_INITIALIZER;
static struct emu_arm64_sigaction actions[65];
_Static_assert(ATOMIC_LLONG_LOCK_FREE == 2 && ATOMIC_LONG_LOCK_FREE == 2, "signal-safe pending mask");

static uint64_t signal_bit(int signum)
{
	return UINT64_C(1) << (signum - 1);
}

// Signals the host raises for faulting instructions. Their host handler is installed once, before the CPU backend's
// handler, which passes on the faults that are not its own (DARLING_EMU_ARM64_DIRECT_MEMORY). The guest's actions for
// them are kept here only, and the host never blocks them: the kernel kills a thread that faults with the signal
// blocked. Both are standard signals, so a second instance sent while one is captured merges with it, as on a host.
#define FAULT_SIGNALS (signal_bit(SIGSEGV) | signal_bit(SIGBUS))

static bool fault_signal(int signum)
{
	return signum == SIGSEGV || signum == SIGBUS;
}

static void prepare_fault_signals_for_exec(bool exec);

static uint64_t host_mask_of(struct emu_arm64_signals* thread)
{
	return (thread->mask | atomic_load(&thread->captured)) & ~FAULT_SIGNALS;
}

void emu_arm64_signal_adopt(struct emu_arm64_signals* thread)
{
	if (thread) {
		syscall(SYS_rt_sigprocmask, SIG_SETMASK, NULL, &thread->mask, sizeof(thread->mask));
		// An inherited mask can block the fault signals, which the host must not.
		if (thread->mask & FAULT_SIGNALS) {
			const uint64_t host_mask = thread->mask & ~FAULT_SIGNALS;
			syscall(SYS_rt_sigprocmask, SIG_SETMASK, &host_mask, NULL, sizeof(host_mask));
		}
	} else {
		const uint64_t all = UINT64_MAX;
		syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all));
	}
	emu_arm64_blocking_adopt(thread ? &thread->captured : NULL, thread ? &thread->mask : NULL);
	current_signals = thread;
}

bool emu_arm64_signal_set_mask(struct emu_arm64_signals* thread, uint64_t mask)
{
	// Block delivery during the read of captured and the kernel mask update,
	// so a newly arrived host signal cannot have its temporary block lost.
	const uint64_t all = UINT64_MAX;
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all)) < 0)
		return false;
	thread->mask = mask & ~(signal_bit(SIGKILL) | signal_bit(SIGSTOP));
	const uint64_t host_mask = host_mask_of(thread);
	return syscall(SYS_rt_sigprocmask, SIG_SETMASK, &host_mask, NULL, sizeof(host_mask)) == 0;
}

bool emu_arm64_signal_fork_lock(void)
{
	const uint64_t all = UINT64_MAX;
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all)) < 0)
		return false;
	pthread_mutex_lock(&actions_lock);
	return true;
}

void emu_arm64_signal_fork_finish(struct emu_arm64_signals* thread, bool child)
{
	if (child) {
		actions_lock = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
		atomic_store(&thread->captured, 0);
	} else {
		pthread_mutex_unlock(&actions_lock);
	}
	if (!emu_arm64_signal_set_mask(thread, thread->mask))
		_exit(1);
}

long emu_arm64_signal_exec(struct emu_arm64_signals* thread, const char* path,
	char* const argv[], char* const envp[])
{
	const uint64_t all = UINT64_MAX;
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all)) < 0)
		return -errno;

	const uint64_t captured = atomic_load(&thread->captured);
	if (captured & ~thread->mask) {
		emu_arm64_signal_set_mask(thread, thread->mask);
		return -EINTR;
	}
	if (captured) {
		const pid_t pid = getpid();
		const pid_t tid = syscall(SYS_gettid);
		for (uint64_t pending = captured; pending; pending &= pending - 1) {
			const unsigned int index = (unsigned int)__builtin_ctzll(pending);
			const int signum = index + 1;
			if (syscall(SYS_rt_tgsigqueueinfo, pid, tid, signum, &thread->pending[index]) < 0 &&
					syscall(SYS_tgkill, pid, tid, signum) < 0) {
				const int error = errno;
				emu_arm64_signal_set_mask(thread, thread->mask);
				return -error;
			}
			atomic_fetch_and(&thread->captured, ~signal_bit(signum));
		}
	}

	// Catch an unblocked signal between restoring the guest mask and the
	// kernel accepting the exec. The caller delivers it before retrying.
	sigjmp_buf boundary;
	if (sigsetjmp(boundary, 1)) {
		prepare_fault_signals_for_exec(false);
		atomic_store(&exec_boundary, NULL);
		emu_arm64_signal_set_mask(thread, thread->mask);
		return -EINTR;
	}

	atomic_store(&exec_boundary, &boundary);
	prepare_fault_signals_for_exec(true);
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &thread->mask, NULL, sizeof(thread->mask)) == 0)
		syscall(SYS_execve, path, argv, envp);
	const int error = errno;
	prepare_fault_signals_for_exec(false);
	atomic_store(&exec_boundary, NULL);
	emu_arm64_signal_set_mask(thread, thread->mask);
	return -error;
}

long emu_arm64_signal_procmask(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	int how, uintptr_t new_mask, uintptr_t old_mask, size_t mask_size)
{
	const uint64_t old = thread->mask;
	if (mask_size != sizeof(old))
		return -EINVAL;
	if (new_mask) {
		uint64_t next;
		if (!emu_arm64_vm_read(vm, new_mask, &next, sizeof(next), false))
			return -EFAULT;
		switch (how) {
		case SIG_BLOCK:
			next |= old;
			break;
		case SIG_UNBLOCK:
			next = old & ~next;
			break;
		case SIG_SETMASK:
			break;
		default:
			return -EINVAL;
		}
		if (!emu_arm64_signal_set_mask(thread, next))
			return -errno;
	}
	return !old_mask || emu_arm64_vm_write(vm, old_mask, &old, sizeof(old)) ? 0 : -EFAULT;
}

static void reset_host_signal(int signum)
{
	struct sigaction action = { .sa_handler = SIG_DFL };
	sigemptyset(&action.sa_mask);
	sigaction(signum, &action, NULL);
}

void emu_arm64_signal_default(int signum)
{
	// The fault signals' host handler would capture the signal again.
	if (fault_signal(signum))
		emu_arm64_signal_fatal(signum);
	raise(signum);
}

void emu_arm64_signal_fatal(int signum)
{
	reset_host_signal(signum);
	sigset_t unblock;
	sigemptyset(&unblock);
	sigaddset(&unblock, signum);
	pthread_sigmask(SIG_UNBLOCK, &unblock, NULL);
	raise(signum);
	_exit(128 + signum);
}

static void handle_host_signal(int signum, siginfo_t* info, void* context)
{
	struct emu_arm64_signals* thread = current_signals;
	if (info->si_code <= 0 && fault_signal(signum)) {
		// Sent, not raised by a fault. The host handler stays installed whatever the guest's action is.
		const uint64_t handler = __atomic_load_n(&actions[signum].handler, __ATOMIC_RELAXED);
		if (handler == 1)
			return;
		if (!thread || (!handler && !(thread->mask & signal_bit(signum))))
			emu_arm64_signal_fatal(signum);
	} else if (!thread || (info->si_code > 0 && (signum == SIGSEGV || signum == SIGBUS ||
		signum == SIGILL || signum == SIGTRAP || signum == SIGFPE))) {
		emu_arm64_signal_fatal(signum);
	}

	// Keep subsequent instances in the host kernel until this record is
	// consumed. This preserves kernel queue limits and realtime ordering
	// without allocating memory in the signal handler.
	memcpy(&thread->pending[signum - 1], info, sizeof(*info));
	atomic_fetch_or(&thread->captured, signal_bit(signum));
	if (!fault_signal(signum))
		sigaddset(&((ucontext_t*)context)->uc_sigmask, signum);
	thread->interrupt(thread->cpu);
	emu_arm64_blocking_interrupt(context);
	sigjmp_buf* boundary = atomic_load(&exec_boundary);
	if (boundary)
		siglongjmp(*boundary, 1);
}

void emu_arm64_signal_install_fault_handlers(void)
{
	struct sigaction host = {0};
	sigfillset(&host.sa_mask);
	host.sa_sigaction = handle_host_signal;
	host.sa_flags = SA_SIGINFO | SA_RESTART;
	const int signals[] = {SIGSEGV, SIGBUS};
	for (size_t i = 0; i < sizeof(signals) / sizeof(*signals); ++i) {
		struct sigaction previous;
		if (sigaction(signals[i], &host, &previous) < 0) {
			perror("mldr: cannot install the ARM64 fault handlers");
			_exit(1);
		}
		// An ignored signal stays ignored across exec.
		if (!(previous.sa_flags & SA_SIGINFO) && previous.sa_handler == SIG_IGN)
			actions[signals[i]].handler = 1;
	}
}

// exec keeps ignored signals ignored. The fault signals' host handler stands for the guest action, so hand the
// guest's SIG_IGN to the host for the exec (or restore the handler when it fails).
static void prepare_fault_signals_for_exec(bool exec)
{
	const int signals[] = {SIGSEGV, SIGBUS};
	for (size_t i = 0; i < sizeof(signals) / sizeof(*signals); ++i) {
		if (actions[signals[i]].handler != 1)
			continue;
		struct sigaction host = {0};
		sigfillset(&host.sa_mask);
		if (exec) {
			host.sa_handler = SIG_IGN;
		} else {
			host.sa_sigaction = handle_host_signal;
			host.sa_flags = SA_SIGINFO | SA_RESTART;
		}
		sigaction(signals[i], &host, NULL);
	}
}

long emu_arm64_signal_action(struct emu_arm64_vm* vm, int signum, uintptr_t new_action,
	uintptr_t old_action, size_t mask_size)
{
	if (mask_size != sizeof(uint64_t) || signum <= 0 ||
		(size_t)signum >= sizeof(actions) / sizeof(*actions))
		return -EINVAL;
	struct emu_arm64_sigaction next;
	if (new_action && !emu_arm64_vm_read(vm, new_action, &next, sizeof(next), false))
		return -EFAULT;
	pthread_mutex_lock(&actions_lock);
	struct emu_arm64_sigaction old = actions[signum];
	struct sigaction host_previous;
	int error = 0;
	if (fault_signal(signum)) {
		if (new_action)
			actions[signum] = next;
		pthread_mutex_unlock(&actions_lock);
		if (old_action && !emu_arm64_vm_write(vm, old_action, &old, sizeof(old)))
			return -EFAULT;
		return 0;
	}
	if (new_action) {
		struct sigaction host = {0};
		sigfillset(&host.sa_mask);
		host.sa_flags = next.flags & (SA_RESTART | SA_NOCLDSTOP | SA_NOCLDWAIT);
		if (next.handler <= 1)
			host.sa_handler = next.handler ? SIG_IGN : SIG_DFL;
		else {
			host.sa_sigaction = handle_host_signal;
			host.sa_flags |= SA_SIGINFO;
		}
		if (sigaction(signum, &host, &host_previous) < 0)
			error = -errno;
		else
			actions[signum] = next;
	} else if (sigaction(signum, NULL, &host_previous) < 0) {
		error = -errno;
	}
	if (!error && !(host_previous.sa_flags & SA_SIGINFO) && host_previous.sa_handler == SIG_IGN)
		old.handler = 1;
	pthread_mutex_unlock(&actions_lock);
	if (!error && old_action && !emu_arm64_vm_write(vm, old_action, &old, sizeof(old)))
		return -EFAULT;
	return error;
}

bool emu_arm64_signal_get_action(int signum, struct emu_arm64_sigaction* action)
{
	pthread_mutex_lock(&actions_lock);
	*action = actions[signum];
	if (action->handler > 1 && (action->flags & SA_RESETHAND)) {
		if (!fault_signal(signum))
			reset_host_signal(signum);
		actions[signum] = (struct emu_arm64_sigaction){0};
	}
	pthread_mutex_unlock(&actions_lock);
	return action->handler > 1;
}

long emu_arm64_signal_pending_mask(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t address, size_t size)
{
	uint64_t pending;
	if (size > sizeof(pending))
		return -EINVAL;
	if (!size)
		return 0;
	if (syscall(SYS_rt_sigpending, &pending, sizeof(pending)) < 0)
		return -errno;

	// Host delivery temporarily blocks captured signals. Only include
	// signals blocked by the guest, including ones already captured here.
	pending = (pending | atomic_load(&thread->captured)) & thread->mask;
	return emu_arm64_vm_write(vm, address, &pending, size) ? 0 : -EFAULT;
}

bool emu_arm64_signal_pending(struct emu_arm64_signals* thread, siginfo_t* info)
{
	const uint64_t available = atomic_load(&thread->captured) & ~thread->mask;
	if (!available)
		return false;

	const unsigned int index = (unsigned int)__builtin_ctzll(available);
	// The native signal stays blocked until the guest mask is next applied.
	*info = thread->pending[index];
	atomic_fetch_and(&thread->captured, ~signal_bit(index + 1));
	return true;
}

enum emu_arm64_signal_wait emu_arm64_signal_waiting(struct emu_arm64_signals* thread)
{
	uint64_t available = atomic_load(&thread->captured) & ~thread->mask;
	enum emu_arm64_signal_wait result = available ? EMU_ARM64_SIGNAL_RESTARTS : EMU_ARM64_SIGNAL_NONE;
	pthread_mutex_lock(&actions_lock);
	for (; available; available &= available - 1) {
		const struct emu_arm64_sigaction* action = &actions[__builtin_ctzll(available) + 1];
		if (action->handler > 1 && !(action->flags & SA_RESTART))
			result = EMU_ARM64_SIGNAL_INTERRUPTS;
	}
	pthread_mutex_unlock(&actions_lock);
	return result;
}

long emu_arm64_signal_suspend(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t mask_address, size_t mask_size, struct emu_arm64_sigaction* action, siginfo_t* info)
{
	uint64_t mask;
	if (mask_size != sizeof(mask))
		return -EINVAL;
	if (!emu_arm64_vm_read(vm, mask_address, &mask, sizeof(mask), false))
		return -EFAULT;

	// Block native delivery between checking the captured records and entering
	// the atomic mask replacement in rt_sigsuspend.
	const uint64_t all = UINT64_MAX;
	if (syscall(SYS_rt_sigprocmask, SIG_SETMASK, &all, NULL, sizeof(all)) < 0)
		return -errno;
	const uint64_t previous = thread->mask;
	thread->mask = mask & ~(signal_bit(SIGKILL) | signal_bit(SIGSTOP));
	for (;;) {
		while (emu_arm64_signal_pending(thread, info)) {
			if (emu_arm64_signal_get_action(info->si_signo, action))
				return 0;
			if (!action->handler)
				emu_arm64_signal_default(info->si_signo);
		}

		const uint64_t host_mask = thread->mask | atomic_load(&thread->captured);
		if (syscall(SYS_rt_sigsuspend, &host_mask, sizeof(host_mask)) < 0 && errno != EINTR) {
			const int error = errno;
			emu_arm64_signal_set_mask(thread, previous);
			return -error;
		}
	}
}

long emu_arm64_signal_timedwait(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t set_address, uintptr_t info_address, uintptr_t timeout_address, size_t set_size)
{
	uint64_t set;
	struct timespec timeout;
	if (set_size != sizeof(set))
		return -EINVAL;
	if (!emu_arm64_vm_read(vm, set_address, &set, sizeof(set), false) ||
			(timeout_address && !emu_arm64_vm_read(vm, timeout_address, &timeout, sizeof(timeout), false)))
		return -EFAULT;
	set &= ~(signal_bit(SIGKILL) | signal_bit(SIGSTOP));

	// The host never blocks the fault signals otherwise. Blocked for the wait, one that is sent stays in the kernel.
	const uint64_t faults = set & FAULT_SIGNALS;
	if (faults && syscall(SYS_rt_sigprocmask, SIG_BLOCK, &faults, NULL, sizeof(faults)) < 0)
		return -errno;

	siginfo_t info;
	long result;
	const uint64_t recorded = atomic_load(&thread->captured) & set;
	if (recorded) {
		const unsigned int index = (unsigned int)__builtin_ctzll(recorded);
		info = thread->pending[index];
		atomic_fetch_and(&thread->captured, ~signal_bit(index + 1));
		result = index + 1;
	} else if (timeout_address && !timeout.tv_sec && !timeout.tv_nsec) {
		// Does not wait, so a signal outside the set cannot end it.
		result = syscall(SYS_rt_sigtimedwait, &set, &info, &timeout, sizeof(set));
		if (result < 0)
			result = -errno;
	} else {
		result = emu_arm64_blocking_call(SYS_rt_sigtimedwait, (long)&set, (long)&info,
			timeout_address ? (long)&timeout : 0, sizeof(set), 0, 0);
		// Linux does not restart this call after a handler, whatever its SA_RESTART says.
		if (result == -EMU_ARM64_RESTART)
			result = -EINTR;
	}
	if ((recorded || faults) && !emu_arm64_signal_set_mask(thread, thread->mask))
		return -errno;
	if (result > 0 && info_address && !emu_arm64_vm_write(vm, info_address, &info, sizeof(info)))
		return -EFAULT;
	return result;
}

static bool on_signal_stack(const struct emu_arm64_sigstack* stack, uintptr_t sp)
{
	return stack->size && !(stack->flags & ARM64_SS_AUTODISARM) &&
		sp > stack->base && sp - stack->base <= stack->size;
}

static struct emu_arm64_sigstack current_stack(const struct emu_arm64_sigstack* stack, uintptr_t sp)
{
	struct emu_arm64_sigstack current = *stack;
	current.flags &= ARM64_SS_AUTODISARM;
	if (!current.size)
		current.flags |= SS_DISABLE;
	else if (on_signal_stack(stack, sp))
		current.flags |= SS_ONSTACK;
	return current;
}

static int update_stack(struct emu_arm64_sigstack* stack, const struct emu_arm64_sigstack* next, uintptr_t sp)
{
	if (on_signal_stack(stack, sp))
		return -EPERM;
	switch (next->flags & ~ARM64_SS_AUTODISARM) {
	case SS_DISABLE:
		*stack = (struct emu_arm64_sigstack){0};
		return 0;
	case SS_ONSTACK:
	case 0:
		if (next->size < ARM64_SIGSTACK_MIN)
			return -ENOMEM;
		if (next->size > UINT64_MAX - next->base)
			return -EINVAL;
		*stack = (struct emu_arm64_sigstack){
			.base = next->base, .flags = next->flags & ARM64_SS_AUTODISARM, .size = next->size,
		};
		return 0;
	default:
		return -EINVAL;
	}
}

long emu_arm64_signal_stack(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	uintptr_t sp, uintptr_t new_stack, uintptr_t old_stack)
{
	const struct emu_arm64_sigstack old = current_stack(stack, sp);
	if (new_stack) {
		struct emu_arm64_sigstack next;
		if (!emu_arm64_vm_read(vm, new_stack, &next, sizeof(next), false))
			return -EFAULT;
		const int result = update_stack(stack, &next, sp);
		if (result)
			return result;
	}
	return !old_stack || emu_arm64_vm_write(vm, old_stack, &old, sizeof(old)) ? 0 : -EFAULT;
}

bool emu_arm64_signal_frame(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	struct darling_emu_arm64_state* state, const struct emu_arm64_sigaction* action,
	const siginfo_t* info, uint64_t mask, uintptr_t default_restorer, int call_errno)
{
	struct arm64_signal_frame frame = {
		.info = *info,
		.context = {
			.stack = current_stack(stack, state->sp), .mask = mask,
			.sp = state->sp, .pc = state->pc, .pstate = state->pstate,
		},
		.frame_link = {state->x[29], state->x[30]},
		.call_errno = call_errno,
	};
	if (info->si_code > 0 && (info->si_signo == SIGSEGV || info->si_signo == SIGBUS ||
		info->si_signo == SIGILL || info->si_signo == SIGTRAP || info->si_signo == SIGFPE))
		frame.context.fault_address = (uintptr_t)info->si_addr;
	memcpy(frame.context.x, state->x, sizeof(state->x));
	struct arm64_fpsimd_record fpsimd = {
		.type = ARM64_FPSIMD_MAGIC, .size = sizeof(fpsimd), .fpcr = state->fpcr, .fpsr = state->fpsr,
	};
	memcpy(fpsimd.v, state->v, sizeof(state->v));
	memcpy(frame.context.records, &fpsimd, sizeof(fpsimd));

	uintptr_t top = state->sp;
	const bool use_altstack = (action->flags & SA_ONSTACK) && stack->size && !on_signal_stack(stack, top);
	if (use_altstack)
		top = stack->base + stack->size;
	top &= ~(uintptr_t)15;
	if (top < sizeof(frame))
		return false;
	const uintptr_t address = top - sizeof(frame);
	if ((use_altstack || on_signal_stack(stack, top)) && address < stack->base)
		return false;
	if (!emu_arm64_vm_write(vm, address, &frame, sizeof(frame)))
		return false;
	if (stack->flags & ARM64_SS_AUTODISARM)
		*stack = (struct emu_arm64_sigstack){0};

	// The frame has PSTATE.SS, for the instruction the signal came before; the handler runs without it. It runs without
	// the breakpoints and watchpoints too: it is Darling's own, which macOS has in the kernel (SIGTRAP is blocked in it).
	state->pstate &= ~(DARLING_EMU_ARM64_PSTATE_SS | DARLING_EMU_ARM64_PSTATE_DEBUG);
	state->sp = address;
	state->pc = action->handler;
	state->x[0] = info->si_signo;
	if (action->flags & SA_SIGINFO) {
		state->x[1] = address + offsetof(struct arm64_signal_frame, info);
		state->x[2] = address + offsetof(struct arm64_signal_frame, context);
	}
	state->x[29] = address + offsetof(struct arm64_signal_frame, frame_link);
	state->x[30] = action->flags & ARM64_SA_RESTORER ? action->restorer : default_restorer;
	return true;
}

bool emu_arm64_signal_restore(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	struct darling_emu_arm64_state* state, uint64_t* mask, int* call_errno,
	struct darling_emu_arm64_debug_registers* debug, bool* has_debug)
{
	if ((state->sp & 15) || state->sp > UINTPTR_MAX - sizeof(struct arm64_signal_frame))
		return false;
	struct arm64_signal_context context;
	const uintptr_t address = state->sp + offsetof(struct arm64_signal_frame, context);
	int saved_errno;
	if (!emu_arm64_vm_read(vm, address, &context, sizeof(context), false) ||
		!emu_arm64_vm_read(vm, state->sp + offsetof(struct arm64_signal_frame, call_errno),
			&saved_errno, sizeof(saved_errno), false) ||
		(context.pstate & ~((uint64_t)ARM64_PSTATE_NZCV | DARLING_EMU_ARM64_PSTATE_SS |
			DARLING_EMU_ARM64_PSTATE_DEBUG)) || (context.pc & 3))
		return false;

	// This backend exposes only FPSIMD (and debug registers) for now. Reject malformed or
	// unsupported records before applying any register changes.
	struct arm64_fpsimd_record fpsimd;
	memcpy(&fpsimd, context.records, sizeof(fpsimd));
	struct arm64_debug_record record;
	memcpy(&record, context.records + sizeof(fpsimd), sizeof(record));
	*has_debug = record.type == ARM64_DEBUG_MAGIC && record.size == sizeof(record);
	uint64_t terminator;
	memcpy(&terminator, context.records + sizeof(fpsimd) + (*has_debug ? sizeof(record) : 0), sizeof(terminator));
	if (fpsimd.type != ARM64_FPSIMD_MAGIC || fpsimd.size != sizeof(fpsimd) || terminator)
		return false;

	if (*has_debug)
		*debug = record.registers;
	update_stack(stack, &context.stack, state->sp);
	*mask = context.mask;
	*call_errno = saved_errno;
	memcpy(state->x, context.x, sizeof(state->x));
	memcpy(state->v, fpsimd.v, sizeof(state->v));
	state->pc = context.pc;
	state->sp = context.sp;
	state->pstate = context.pstate;
	state->fpcr = fpsimd.fpcr;
	state->fpsr = fpsimd.fpsr;
	return true;
}
