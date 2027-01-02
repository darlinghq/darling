/* SPDX-License-Identifier: APSL-2.0 */
/* What _pthread_set_self of libpthread calls, for an emulated x86_64 guest: XNU numbers, served by the engine. */
#include <sys/syscall.h>
#include "rt.h"

static long call1(long nr, long a)
{
	long r;
	__asm__ volatile("syscall" : "=a"(r), "+D"(a) : "a"(nr) : "rcx", "r11", "rdx", "r8", "r9", "r10", "cc", "memory");
	return r;
}
/* class 2 (unix) thread_selfid, xnu bsd/kern/syscalls.master */
uint64_t __thread_selfid(void)
{
	long r = sys_call6(SYS_thread_selfid, 0, 0, 0, 0, 0, 0);
	return r < 0 ? (uint64_t)-1 : (uint64_t)r;
}
/* class 3 (machine) thread_fast_set_cthread_self64, xnu osfmk/i386/machdep_call.c: the base of gs */
void _thread_set_tsd_base(void *base) { call1(0x3000003, (long)base); }
