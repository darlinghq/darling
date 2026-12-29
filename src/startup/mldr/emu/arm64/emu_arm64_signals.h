/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_MLDR_ARM64_SIGNALS_H
#define DARLING_MLDR_ARM64_SIGNALS_H

#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include "emu_arm64_backend.h"

struct emu_arm64_vm;

// Linux AArch64 LP64 UAPI. The host has a different ucontext and mcontext.
struct emu_arm64_sigstack {
	uint64_t base;
	uint32_t flags;
	uint32_t pad;
	uint64_t size;
};

struct emu_arm64_sigaction {
	uint64_t handler;
	uint32_t flags;
	uint32_t pad;
	uint64_t restorer;
	uint64_t mask;
};

struct emu_arm64_signals {
	struct emu_arm64_sigstack stack;
	struct darling_emu_arm64* cpu;
	void (*interrupt)(struct darling_emu_arm64*);
	uint64_t mask;
	_Atomic uint64_t captured;
	siginfo_t pending[64];
};

void emu_arm64_signal_adopt(struct emu_arm64_signals* thread);
long emu_arm64_signal_exec(struct emu_arm64_signals* thread, const char* path,
	char* const argv[], char* const envp[]);
bool emu_arm64_signal_fork_lock(void);
void emu_arm64_signal_fork_finish(struct emu_arm64_signals* thread, bool child);
bool emu_arm64_signal_set_mask(struct emu_arm64_signals* thread, uint64_t mask);
long emu_arm64_signal_procmask(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	int how, uintptr_t new_mask, uintptr_t old_mask, size_t mask_size);
long emu_arm64_signal_action(struct emu_arm64_vm* vm, int signum, uintptr_t new_action,
	uintptr_t old_action, size_t mask_size);
long emu_arm64_signal_pending_mask(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t address, size_t size);
bool emu_arm64_signal_pending(struct emu_arm64_signals* thread, siginfo_t* info);
// Whether a recorded signal waits for the guest, and what its handler means for an interrupted call (SA_RESTART).
enum emu_arm64_signal_wait { EMU_ARM64_SIGNAL_NONE, EMU_ARM64_SIGNAL_RESTARTS, EMU_ARM64_SIGNAL_INTERRUPTS };
enum emu_arm64_signal_wait emu_arm64_signal_waiting(struct emu_arm64_signals* thread);
bool emu_arm64_signal_get_action(int signum, struct emu_arm64_sigaction* action);
// On success the guest mask stays temporary and the caller enters the handler.
long emu_arm64_signal_suspend(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t mask_address, size_t mask_size, struct emu_arm64_sigaction* action, siginfo_t* info);
// rt_sigtimedwait: takes a signal of the set, which can be recorded here already or still wait in the host kernel.
long emu_arm64_signal_timedwait(struct emu_arm64_vm* vm, struct emu_arm64_signals* thread,
	uintptr_t set_address, uintptr_t info_address, uintptr_t timeout_address, size_t set_size);
void emu_arm64_signal_fatal(int signum) __attribute__((noreturn));
// The default action of a signal the guest left at SIG_DFL.
void emu_arm64_signal_default(int signum);
// Installs the host handlers for SIGSEGV and SIGBUS. Call once, before the first CPU exists.
void emu_arm64_signal_install_fault_handlers(void);

long emu_arm64_signal_stack(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	uintptr_t sp, uintptr_t new_stack, uintptr_t old_stack);
// call_errno: the errno of the thread's last elfcall, which the frame keeps while the handler runs.
bool emu_arm64_signal_frame(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	struct darling_emu_arm64_state* state, const struct emu_arm64_sigaction* action,
	const siginfo_t* info, uint64_t mask, uintptr_t default_restorer, int call_errno);
// The handler runs without PSTATE.SS and DARLING_EMU_ARM64_PSTATE_DEBUG, which the frame keeps. debug: the breakpoint and
// watchpoint registers the frame brings, if *has_debug is set.
bool emu_arm64_signal_restore(struct emu_arm64_vm* vm, struct emu_arm64_sigstack* stack,
	struct darling_emu_arm64_state* state, uint64_t* mask, int* call_errno,
	struct darling_emu_arm64_debug_registers* debug, bool* has_debug);

#endif
