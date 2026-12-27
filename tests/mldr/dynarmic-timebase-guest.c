/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <mach/mach_time.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>

// Darwin's arm64 commpage: _COMM_PAGE_TIMEBASE_OFFSET and _COMM_PAGE_USER_TIMEBASE
#define COMM_PAGE_TIMEBASE_OFFSET 0x0000000FFFFFC088ULL
#define COMM_PAGE_USER_TIMEBASE 0x0000000FFFFFC090ULL

static uint64_t counter(void)
{
	uint64_t value;
	__asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(value) : : "memory");
	return value;
}

static uint64_t frequency(void)
{
	uint64_t value;
	__asm__ volatile("mrs %0, cntfrq_el0" : "=r"(value));
	return value;
}

static uint64_t wall_us(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
}

int main(void)
{
	if (*(volatile uint8_t*)COMM_PAGE_USER_TIMEBASE != 1)
		return 1;
	if (*(volatile uint64_t*)COMM_PAGE_TIMEBASE_OFFSET != 0)
		return 2;

	mach_timebase_info_data_t timebase;
	if (mach_timebase_info(&timebase) != KERN_SUCCESS || timebase.numer != 125 || timebase.denom != 3)
		return 3;
	if (frequency() != 24000000)
		return 4;

	// mach_absolute_time() is the counter
	for (int i = 0; i < 10000; ++i) {
		const uint64_t before = mach_absolute_time();
		const uint64_t now = counter();
		const uint64_t after = mach_absolute_time();
		if (before > now || now > after)
			return 5;
	}

	// at the rate of the wall clock: 24 ticks per microsecond, within 2 % over 300 ms
	const uint64_t ticks0 = mach_absolute_time(), us0 = wall_us();
	usleep(300000);
	const uint64_t ticks = mach_absolute_time() - ticks0, us = wall_us() - us0;
	if (us < 250000 || ticks * 100 < us * 24 * 98 || ticks * 100 > us * 24 * 102)
		return 6;

	// a deadline in mach time is not reached early by the clock that sleeps
	for (int i = 0; i < 20; ++i) {
		const uint64_t deadline = mach_absolute_time() + 24000 + i * 7; // a millisecond and some odd ticks
		if (mach_wait_until(deadline) != KERN_SUCCESS || mach_absolute_time() < deadline)
			return 7;
	}

	puts("PASS");
	return 0;
}
