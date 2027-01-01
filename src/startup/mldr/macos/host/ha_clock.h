/* SPDX-License-Identifier: GPL-3.0-only */
/* HA-clock: the host's mach absolute time, which stops while the host sleeps, read without a call. The guest's counter
 * (patches/0004-apple-guest-clock.patch of the FEX port) reads the same two words. */
#ifndef MACMLDR_HA_CLOCK_H
#define MACMLDR_HA_CLOCK_H

#include <stdint.h>
#include <mach/mach_time.h>

#if defined(__aarch64__)
/* QUIRK: mach absolute time is CNTVCT_EL0 plus the 64-bit word at 0xfffffc088 of the host commpage, which the kernel
 * advances when the host wakes. Not a documented interface. Evidence (tier 1 and 2): XNU's
 * libsyscall/wrappers/mach_absolute_time.S (_COMM_PAGE_TIMEBASE_OFFSET) and comparison with mach_absolute_time on
 * macOS 26 (affected versions: all arm64 ones assumed, only 26 checked). The host must compare the two at start and refuse to run when they differ.
 * Test: guest_commpage_test (clock rows). */
#define HA_CLOCK_OFFSET_ADDR 0x0000000FFFFFC088ull

static inline uint64_t ha_clock_ticks(void)
{
	const volatile uint64_t *offset = (const volatile uint64_t *)HA_CLOCK_OFFSET_ADDR;
	uint64_t off, t;
	do {
		off = *offset;
		__asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(t) : : "memory"); /* isb: no earlier read */
	} while (off != *offset);
	return t + off;
}

static inline uint64_t ha_clock_frequency(void)
{
	uint64_t f;
	__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(f));
	return f;
}
#elif defined(__x86_64__)
static inline uint64_t ha_clock_ticks(void)
{
	return mach_absolute_time();
}

static inline uint64_t ha_clock_frequency(void)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	return 1000000000ull * tb.denom / tb.numer;
}
#else
#error "unsupported host architecture"
#endif

#endif
