// Copyright (C) 2026 Lubos Dolezel
//
// SecondsToDate, DateToSeconds, ReadDateTime and GetTime of the 32-bit CarbonCore: the seconds count from 1 January 1904 in the
// Gregorian calendar with no time zone, the day of the week runs from 1 (Sunday) to 7, fields beyond their range carry into
// the next unit, and ReadDateTime gives the local time. The expected values were observed on macOS 10.14.4 (i386).
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP carboncore_date_seconds (32-bit only)\n");
	return 0;
}
#else
static void s2d(unsigned long secs, int y, int mo, int d, int h, int mi, int s, int dow)
{
	DateTimeRec r;
	memset(&r, 0x55, sizeof r);
	SecondsToDate(secs, &r);
	if (r.year != y || r.month != mo || r.day != d || r.hour != h || r.minute != mi || r.second != s || r.dayOfWeek != dow) {
		printf("FAIL SecondsToDate(%lu) = %d-%02d-%02d %02d:%02d:%02d dow %d, expected %d-%02d-%02d %02d:%02d:%02d dow %d\n", secs,
			r.year, r.month, r.day, r.hour, r.minute, r.second, r.dayOfWeek, y, mo, d, h, mi, s, dow);
		g_failures++;
	}
}

static void d2s(int y, int mo, int d, int h, int mi, int s, int dow, unsigned long expected)
{
	DateTimeRec r = { (short) y, (short) mo, (short) d, (short) h, (short) mi, (short) s, (short) dow };
	unsigned long out = 0xdeadbeef;
	DateToSeconds(&r, &out);
	if (out != expected) {
		printf("FAIL DateToSeconds(%d-%02d-%02d %02d:%02d:%02d) = %lu, expected %lu\n", y, mo, d, h, mi, s, out, expected);
		g_failures++;
	}
}

int main(void)
{
	setbuf(stdout, NULL);

	// the seconds of the Mac epoch and their calendar dates; 1 January 1904 was a Friday
	s2d(0, 1904, 1, 1, 0, 0, 0, 6);
	s2d(1, 1904, 1, 1, 0, 0, 1, 6);
	s2d(3599, 1904, 1, 1, 0, 59, 59, 6);
	s2d(3600, 1904, 1, 1, 1, 0, 0, 6);
	s2d(86399, 1904, 1, 1, 23, 59, 59, 6);
	s2d(86400, 1904, 1, 2, 0, 0, 0, 7);
	s2d(5097600, 1904, 2, 29, 0, 0, 0, 2);       // 1904 is a leap year
	s2d(5184000, 1904, 3, 1, 0, 0, 0, 3);
	s2d(31536000, 1904, 12, 31, 0, 0, 0, 7);
	s2d(31622400, 1905, 1, 1, 0, 0, 0, 1);
	s2d(2082758399, 1969, 12, 30, 23, 59, 59, 3);
	s2d(2082844799, 1969, 12, 31, 23, 59, 59, 4);
	s2d(2082844800, 1970, 1, 1, 0, 0, 0, 5);      // the Unix epoch
	s2d(3029529599, 1999, 12, 31, 23, 59, 59, 6);
	s2d(3029529600, 2000, 1, 1, 0, 0, 0, 7);
	s2d(3034627200u, 2000, 2, 29, 0, 0, 0, 3);    // 2000 is a leap year
	s2d(3034713600u, 2000, 3, 1, 0, 0, 0, 4);
	s2d(3061065600u, 2000, 12, 31, 0, 0, 0, 1);
	s2d(3786825600u, 2023, 12, 31, 0, 0, 0, 1);
	s2d(1000000000, 1935, 9, 9, 1, 46, 40, 2);
	s2d(2147483648u, 1972, 1, 19, 3, 14, 8, 4);
	s2d(4000000000u, 2030, 10, 2, 7, 6, 40, 4);
	s2d(4294967295u, 2040, 2, 6, 6, 28, 15, 2);   // the last second

	// the inverse
	d2s(1904, 1, 1, 0, 0, 0, 0, 0);
	d2s(1904, 1, 1, 0, 0, 1, 0, 1);
	d2s(1970, 1, 1, 0, 0, 0, 0, 2082844800u);
	d2s(2000, 2, 29, 12, 30, 45, 0, 3034672245u);
	d2s(1999, 12, 31, 23, 59, 59, 7, 3029529599u);
	d2s(2039, 12, 31, 23, 59, 59, 7, 4291833599u);
	d2s(2040, 2, 6, 6, 28, 15, 0, 4294967295u);
	d2s(2040, 2, 6, 6, 28, 16, 0, 0);             // beyond the range the count wraps
	d2s(2000, 1, 1, 0, 0, 0, 99, 3029529600u);    // the day of the week is not an input

	// fields beyond their range carry into the next unit
	d2s(1904, 13, 1, 0, 0, 0, 0, 31622400);       // month 13 is January of the next year
	d2s(1904, 14, 1, 0, 0, 0, 0, 34300800);
	d2s(1904, 1, 32, 0, 0, 0, 0, 2678400);        // day 32 of January is 1 February
	d2s(1904, 1, 100, 0, 0, 0, 0, 8553600);
	d2s(1904, 12, 100, 0, 0, 0, 0, 37497600);
	d2s(1904, 2, 30, 0, 0, 0, 0, 5184000);        // 30 February of a leap year is 1 March
	d2s(1904, 2, 200, 0, 0, 0, 0, 19872000);
	d2s(1905, 2, 31, 0, 0, 0, 0, 36892800);
	d2s(1904, 1, 1, 24, 0, 0, 0, 86400);
	d2s(1904, 1, 1, 0, 60, 0, 0, 3600);
	d2s(1904, 1, 1, 0, 0, 60, 0, 60);
	d2s(1904, 1, 1, 1000, 0, 0, 0, 3600000);
	d2s(1904, 1, 1, 0, 1000, 0, 0, 60000);
	d2s(1904, 1, 1, -1, 0, 0, 0, 4294963696u);
	d2s(1904, 1, 1, 0, -1, 0, 0, 4294967236u);
	d2s(1904, 1, 1, 0, 0, -1, 0, 4294967295u);
	d2s(1904, 1, 2, -24, 0, 0, 0, 0);
	d2s(2000, 6, 15, 100, 100, 100, 0, 3044238100u);

	// every 37th day round-trips
	unsigned bad = 0;
	for (unsigned long s = 0; s < 4294967295ul - 86400ul * 37; s += 86400ul * 37 + 12345) {
		DateTimeRec r; unsigned long o;
		SecondsToDate(s, &r);
		DateToSeconds(&r, &o);
		if (o != s)
			bad++;
	}
	CHECK(bad == 0);

	// QUIRK pin (carboncore_date_quirk_read_date_time_is_local): ReadDateTime gives the local time like GetDateTime, in any zone
	const char* zones[] = { "UTC0", "XXX-5:30", "EST5EDT,M3.2.0,M11.1.0", "PST8" };
	for (unsigned i = 0; i < sizeof zones / sizeof *zones; i++) {
		setenv("TZ", zones[i], 1);
		tzset();
		unsigned long a = 0, b = 0;
		time_t now = time(NULL);
		struct tm lt;
		localtime_r(&now, &lt);
		long expected = (long) now + 2082844800L + lt.tm_gmtoff;
		CHECK(ReadDateTime(&a) == noErr);
		GetDateTime(&b);
		CHECK(labs((long) a - expected) <= 2);
		CHECK(labs((long) a - (long) b) <= 2);
		DateTimeRec r; unsigned long g;
		GetTime(&r);
		DateToSeconds(&r, &g);
		CHECK(labs((long) g - (long) a) <= 2);
	}

	if (g_failures) {
		printf("%d failure(s)\n", g_failures);
		return 1;
	}
	printf("PASS carboncore_date_seconds\n");
	return 0;
}
#endif
