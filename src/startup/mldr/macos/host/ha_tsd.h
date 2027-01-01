/* SPDX-License-Identifier: GPL-3.0-only */
/* Host seam: word N of the calling thread's host TSD block (the block the host libpthread keeps; a guest reads its own copy
 * through the same register). Host code that runs on a guest thread must leave slot 8 as it found it (0 at guest entry). */
#ifndef HA_TSD_H
#define HA_TSD_H

static inline unsigned long ha_tsd_word(unsigned n)
{
	unsigned long v;
#if defined(__aarch64__)
	__asm__ volatile("mrs %0, tpidrro_el0" : "=r"(v));
	return ((const unsigned long *)(v & ~7ul))[n];
#elif defined(__x86_64__)
	__asm__ volatile("movq %%gs:(%1), %0" : "=r"(v) : "r"((unsigned long)n * 8));
	return v;
#else
#error "ha_tsd.h: unsupported host architecture"
#endif
}

#endif
