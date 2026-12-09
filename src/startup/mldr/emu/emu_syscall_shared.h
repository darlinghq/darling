#ifndef _MLDR_EMU_SYSCALL_SHARED_H_
#define _MLDR_EMU_SYSCALL_SHARED_H_

#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include "emu_bridge.h"

// What the x86_64 dispatcher (emu_syscall.c) shares with the i386 one (emu_syscall32.c).

// The host syscall `nr` (an aarch64 number) for a syscall the guest itself made: its kernel entry is the one host
// signal handlers recognise as the entry of a guest syscall, so use it for calls that can block. Returns the
// result or -errno.
long emu_guest_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6);
// The O_* values of the x86 ABIs (i386 and x86_64 agree) and of the aarch64 host differ in four flags.
long emu_open_flags_x86_to_host(long flags);
// The same for a call that does not block and is not the guest's own.
long emu_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6);
long emu_open_flags_host_to_x86(long flags);
// The guest's blocked signal set, which both ABIs keep the same way (a 64-bit mask; the JIT's signals are never
// really blocked on the host).
long emu_guest_rt_sigprocmask(long how, uintptr_t new_set, uintptr_t old_set, long sigsetsize);
// Shared guest signal table, alternate stack, rt_sigreturn, pending/suspend waits, and syscall-return delivery.
long emu_guest_rt_sigaction_struct(int sig, const struct emu_guest_sigaction* new_act, struct emu_guest_sigaction* old_act);
long emu_guest_sigaltstack_struct(const struct emu_guest_stack* new_ss, struct emu_guest_stack* old_ss, uint64_t guest_sp);
long emu_guest_rt_sigreturn(uint8_t* frame_restored);
long emu_guest_rt_sigpending(uintptr_t set, long sigsetsize);
long emu_guest_rt_sigsuspend(uint64_t wait_mask);
long emu_guest_masked_wait(long nr, const long args[6], uint64_t wait, uint64_t* host_mask);
void emu_guest_set_wait_timeout_left(long timeout_ms);
long emu_guest_take_wait_timeout_left(void);
int emu_guest_take_kept_signal(uint64_t set, siginfo_t* info);
void emu_guest_set_default_restorer32(uint32_t restorer);
// The restorer set by emu_guest_set_default_restorer32, or 0
uint32_t emu_guest_default_restorer32(void);
// Makes the request for the guest's handler of a fault of its own code (see emu_syscall.c); false if the default
// action applies.
bool emu_guest_fault_request(int sig, const siginfo_t* info, const struct emu_signal_request** out_req);
bool emu_guest_signals_has_hooks(void);
void emu_guest_syscall_release_held(void);
void emu_guest_syscall_reset(void);
// Returns true when the syscall is done (delivering *out_req if non-null), false to restart with entry state.
bool emu_guest_syscall_finish(long ret, uint8_t unwind_thread, uint8_t frame_restored,
	const struct emu_signal_request** out_req);
// Invalidates cached JIT blocks and SMC write-protect entries for [start, start + length).
void emu_invalidate_code_range(uint64_t start, uint64_t length);
// Reports the protection of [start, start + length) to the backend, if it keeps track of it (emu_protect_code_fn_t).
void emu_protect_code_range(uint64_t start, uint64_t length, int prot);
// Restores original page protections on SMC-tracked pages and invalidates JIT blocks before mremap.
void emu_prepare_mremap_code_range(uint64_t start, uint64_t length);
// Runs execve while preserving pending blocked signals across the image replacement.
long emu_guest_execve(long path, long argv, long envp);

#endif // _MLDR_EMU_SYSCALL_SHARED_H_
