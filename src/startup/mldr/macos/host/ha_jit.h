/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-jit: making freshly written code visible to the host CPU. x86_64 keeps the instruction cache coherent, so it is a no-op there. */
#ifndef MACMLDR_HA_JIT_H
#define MACMLDR_HA_JIT_H

#include <stdint.h>

#if defined(__aarch64__)
/* CTR_EL0 is not readable at EL0 on macOS; a stride of 64 is safe for cache lines of 64 bytes or more */
static inline void ha_jit_icache_inval(uint64_t a, uint64_t len)
{
	uint64_t p;
	for (p = a & ~63ULL; p < a + len; p += 64) __asm__ volatile("dc cvau, %0" : : "r"(p) : "memory");
	__asm__ volatile("dsb ish" : : : "memory");
	for (p = a & ~63ULL; p < a + len; p += 64) __asm__ volatile("ic ivau, %0" : : "r"(p) : "memory");
	__asm__ volatile("dsb ish\n\tisb" : : : "memory");
}
#elif defined(__x86_64__)
static inline void ha_jit_icache_inval(uint64_t a, uint64_t len) { (void)a; (void)len; }
#else
#error "unsupported host architecture"
#endif

#endif
