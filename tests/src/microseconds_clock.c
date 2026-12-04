// Copyright (C) 2026 Lubos Dolezel
//
// Microseconds: the microseconds since the system started, in the 64-bit UnsignedWide, increasing with the real
// time. Compared with the uptime clock (mach_absolute_time converted with the time base).
#include <CoreServices/CoreServices.h>
#include <mach/mach_time.h>
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static uint64_t value(UnsignedWide w)
{
	return ((uint64_t) w.hi << 32) | w.lo;
}

static uint64_t uptimeMicroseconds(void)
{
	mach_timebase_info_data_t tb;
	mach_timebase_info(&tb);
	return (uint64_t) ((double) mach_absolute_time() * tb.numer / tb.denom / 1000.0);
}

int main(void)
{
	UnsignedWide a, b, c;
	uint64_t before, after;

	setbuf(stdout, NULL);
	before = uptimeMicroseconds();
	Microseconds(&a);
	after = uptimeMicroseconds();
	// the value is in the interval of the two uptime readings (to a small tolerance for the clock rounding)
	CHECK(value(a) + 2 >= before && value(a) <= after + 2);

	// it is monotonic and a sleep of 50 ms shows as 50 to 150 ms
	usleep(50000);
	Microseconds(&b);
	CHECK(value(b) >= value(a) + 49000 && value(b) < value(a) + 150000);
	// and it keeps growing across a second boundary, which a clock of seconds and microseconds would not
	usleep(1100000);
	Microseconds(&c);
	CHECK(value(c) >= value(b) + 1099000 && value(c) < value(b) + 1300000);

	printf(g_failures ? "FAILED %d checks\n" : "PASS microseconds_clock\n", g_failures);
	return g_failures != 0;
}
