/* SPDX-License-Identifier: GPL-3.0-only */
/* The arm64 thread-state flavour and layout, from the public Mach ABI. Only the general-purpose state is described. */
#ifndef LS_MACH_MACHINE_THREAD_STATUS_H
#define LS_MACH_MACHINE_THREAD_STATUS_H
#include <mach/std_types.h>
#define ARM_THREAD_STATE64 6
typedef struct {
	uint64_t __x[29];
	uint64_t __fp;
	uint64_t __lr;
	uint64_t __sp;
	uint64_t __pc;
	uint32_t __cpsr;
	uint32_t __pad;
} arm_thread_state64_t;
#define ARM_THREAD_STATE64_COUNT ((unsigned)(sizeof(arm_thread_state64_t) / sizeof(uint32_t)))
#define arm_thread_state64_get_pc(ts) ((uintptr_t)(ts).__pc)
#endif
