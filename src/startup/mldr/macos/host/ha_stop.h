/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-stop: what stopping the other guest threads asks of the host. The signal and the address wait are the same on every
 * host; the registers of an interrupted context and the instruction barrier are not. The waits are raw syscalls, so that a
 * signal handler can use them without touching errno. */
#ifndef MACMLDR_HA_STOP_H
#define MACMLDR_HA_STOP_H

#include <signal.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <sys/ucontext.h>

/* taken for the guest threads: the guest cannot install handlers, and macOS has no use of its own for it that we know of */
#define HA_STOP_SIGNAL SIGEMT

/* compare-and-wait and wake-all; no public header has them. dyld-port/ulock_obs.c observed the codes on arm64 only, with
 * ulock_wait2. That ulock_wait takes the same codes, also on x86_64, rests on the stop rows here. */
enum { HA_STOP_UL_COMPARE_AND_WAIT = 1, HA_STOP_ULF_WAKE_ALL = 0x100 };

/* The waits need ha_trap.h included first: its shims define PROT_ names that <sys/mman.h> defines again. */
#ifdef MACMLDR_HA_TRAP_H
/* sleeps while *word == value; may return early */
static inline void ha_stop_wait(const void *word, uint32_t value)
{
	sys_call6(SYS_ulock_wait, HA_STOP_UL_COMPARE_AND_WAIT, (long)word, value, 0, 0, 0);
}

static inline void ha_stop_wake_all(const void *word)
{
	sys_call6(SYS_ulock_wake, HA_STOP_UL_COMPARE_AND_WAIT | HA_STOP_ULF_WAKE_ALL, (long)word, 0, 0, 0, 0);
}
#endif

/* QUIRK: when a thread-directed SIGEMT and a synchronous SIGBUS or SIGSEGV are pending together, macOS builds the SIGEMT
 * frame first and the fault's frame on top of it, so the fault handler runs first. The context it interrupted is the start
 * of libsystem's signal trampoline (_sigtramp), not the SIGEMT handler, with the first argument register holding that
 * handler and the third SIGEMT. Not documented. Evidence: tests/mldr/macos/guest_stop_probe.c (tier 2), macOS 26.1
 * (25B78), arm64 and x86_64 under Rosetta: every such delivery was at _sigtramp+0, none at the handler. Frames can also
 * stack the other way round; the SIGEMT handler then interrupts the trampoline. Test: guest_thr_run.sh. */

/* ha_stop_interrupted: the pc of a signal context, and what its first and third argument registers hold.
 * ha_stop_barrier: before running code another core may have rewritten. */
#if defined(__aarch64__)
static inline void ha_stop_interrupted(const void *uc, uint64_t *pc, uint64_t *arg0, uint64_t *arg2)
{
	const ucontext_t *c = (const ucontext_t *)uc;
	*pc = c->uc_mcontext->__ss.__pc;
	*arg0 = c->uc_mcontext->__ss.__x[0];
	*arg2 = c->uc_mcontext->__ss.__x[2];
}
/* for the tests: makes a context say that */
static inline void ha_stop_forge(ucontext_t *c, uint64_t pc, uint64_t arg0, uint64_t arg2)
{
	c->uc_mcontext->__ss.__pc = pc;
	c->uc_mcontext->__ss.__x[0] = arg0;
	c->uc_mcontext->__ss.__x[2] = arg2;
}
static inline void ha_stop_barrier(void) { __asm__ volatile("isb" : : : "memory"); }
#elif defined(__x86_64__)
static inline void ha_stop_interrupted(const void *uc, uint64_t *pc, uint64_t *arg0, uint64_t *arg2)
{
	const ucontext_t *c = (const ucontext_t *)uc;
	*pc = c->uc_mcontext->__ss.__rip;
	*arg0 = c->uc_mcontext->__ss.__rdi;
	*arg2 = c->uc_mcontext->__ss.__rdx;
}
static inline void ha_stop_forge(ucontext_t *c, uint64_t pc, uint64_t arg0, uint64_t arg2)
{
	c->uc_mcontext->__ss.__rip = pc;
	c->uc_mcontext->__ss.__rdi = arg0;
	c->uc_mcontext->__ss.__rdx = arg2;
}
static inline void ha_stop_barrier(void)
{
	uint32_t a = 0, b, c = 0, d;
	__asm__ volatile("cpuid" : "+a"(a), "=b"(b), "+c"(c), "=d"(d) : : "memory"); /* a serializing instruction */
}
#else
#error "unsupported host architecture"
#endif

#endif
