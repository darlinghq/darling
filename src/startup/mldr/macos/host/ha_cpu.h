/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-cpu: what the host CPU is called, as uname, sysctl hw.machine and clang -arch spell it, and what a spinlock needs of it. */
#ifndef MACMLDR_HA_CPU_H
#define MACMLDR_HA_CPU_H

#include <stdint.h>

/* ha_cpu_thread_id is nonzero and distinct per live thread; it only reads the register libpthread keeps its pointer in,
 * so freestanding and signal-handler code can use it. */
#if defined(__aarch64__)
#define HA_CPU_NAME "arm64"
static inline void ha_cpu_pause(void) { __asm__ volatile("yield"); }
static inline uint64_t ha_cpu_thread_id(void)
{
	uint64_t v;
	__asm__ volatile("mrs %0, tpidrro_el0" : "=r"(v));
	return v & ~7ull; /* the low bits carry the CPU number on some kernels, and it changes under a live thread */
}
#elif defined(__x86_64__)
#define HA_CPU_NAME "x86_64"
static inline void ha_cpu_pause(void) { __asm__ volatile("pause"); }
static inline uint64_t ha_cpu_thread_id(void)
{
	uint64_t v;
	__asm__ volatile("movq %%gs:0, %0" : "=r"(v));
	return v;
}
#else
#error "unsupported host architecture"
#endif

#endif
