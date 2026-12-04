#ifndef _MLDR_FEX_SYSCALL_SHARED_H_
#define _MLDR_FEX_SYSCALL_SHARED_H_

#include <stdint.h>

// What the x86_64 dispatcher (fex_syscall.c) shares with the i386 one (fex_syscall32.c).

// The host syscall `nr` (an aarch64 number) for a syscall the guest itself made: its kernel entry is the one host
// signal handlers recognise as the entry of a guest syscall, so use it for calls that can block. Returns the
// result or -errno.
long fex_guest_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6);
// The O_* values of the x86 ABIs (i386 and x86_64 agree) and of the aarch64 host differ in four flags.
long fex_open_flags_x86_to_host(long flags);
// The same for a call that does not block and is not the guest's own.
long fex_host_syscall(long nr, long a1, long a2, long a3, long a4, long a5, long a6);
long fex_open_flags_host_to_x86(long flags);
// The guest's blocked signal set, which both ABIs keep the same way (a 64-bit mask; the JIT's signals are never
// really blocked on the host).
long fex_guest_rt_sigprocmask(long how, uintptr_t new_set, uintptr_t old_set, long sigsetsize);

#endif // _MLDR_FEX_SYSCALL_SHARED_H_
