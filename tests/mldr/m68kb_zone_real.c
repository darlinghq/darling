// Copyright (C) 2026 Darling contributors
//
// The guest wrapper's own time zone (cfm_m68k_stub.c, guest_zone_at), without the seam of the other tests: the wrapper is included
// here as it is built into the guest, and its zone is compared with the host libc's for TZ set to a zone east of UTC, one west, and
// one with a half hour, for a date in northern winter and one in summer. The expected values are written out (so that a wrong
// reading of tm_gmtoff cannot agree with itself), and also computed another way, as timegm() of the broken-down local time less
// the time: daylight saving time is in both.
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
// the wrapper's functions under other names: this process links the engine, which has m68k_create and the rest
#define CFM_M68K_STUB_NAME(n) stub_##n
#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_m68k_stub.c"

static int failures;
static const time_t WINTER = 1800014400; // 2027-01-15 12:00 UTC
static const time_t SUMMER = 1815652800; // 2027-07-15 12:00 UTC

static void check_zone(const char* tz, time_t t, const char* when, int32_t want)
{
	struct tm local;
	setenv("TZ", tz, 1);
	tzset();
	localtime_r(&t, &local);
	const int32_t other = (int32_t) (timegm(&local) - t);
	const int32_t got = (int32_t) guest_zone_at(t);
	if (got != want || other != want)
	{
		printf("FAIL: %s, %s: the wrapper gives %d, the libc's broken-down time %d, %d expected\n", tz, when, got, other, want);
		failures++;
	}
}

int main(void)
{
	check_zone("Asia/Kolkata", WINTER, "winter", 19800);              // east, half an hour
	check_zone("Asia/Kolkata", SUMMER, "summer", 19800);
	check_zone("America/Los_Angeles", WINTER, "winter", -28800);      // west
	check_zone("America/Los_Angeles", SUMMER, "summer", -25200);      // west, daylight saving time
	check_zone("Europe/Berlin", WINTER, "winter", 3600);              // east
	check_zone("Europe/Berlin", SUMMER, "summer", 7200);
	check_zone("Australia/Adelaide", WINTER, "northern winter", 37800); // east, half an hour, southern summer time
	check_zone("Australia/Adelaide", SUMMER, "northern summer", 34200);
	check_zone("UTC", SUMMER, "summer", 0);
	if (failures)
	{
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("PASS m68kb_zone_real\n");
	return 0;
}
