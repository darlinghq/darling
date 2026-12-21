// Copyright (C) 2026 Lubos Dolezel
//
// Small CarbonCore calls: LongDateToSeconds, Delay, dtox80 and x80tod, GetVRefNum. The expected
// values of the 32-bit calls are what Mac OS X 10.14.4 (i386) gives (marked "observed"); dtox80 and x80tod follow the IEEE 754
// double format and the 80-bit extended format (a sign and 15 bit exponent, a 64 bit significand with an explicit integer
// bit, as in AIFF), which is stored as big-endian words.
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int bytes_are(const void *p, const unsigned char *want)
{
	return memcmp(p, want, 10) == 0;
}

static void test_x80(void)
{
	// The bytes are the AIFF/68k image of the number (observed on Mac OS X 10.14.4 for these values)
	struct { double v; unsigned char x[10]; } cases[] = {
		{ 1.0, { 0x3f, 0xff, 0x80, 0, 0, 0, 0, 0, 0, 0 } },
		{ -2.5, { 0xc0, 0x00, 0xa0, 0, 0, 0, 0, 0, 0, 0 } },
		{ 0.0, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
		{ 3.141592653589793, { 0x40, 0x00, 0xc9, 0x0f, 0xda, 0xa2, 0x21, 0x68, 0xc0, 0x00 } },
		{ 1e300, { 0x43, 0xe3, 0xbf, 0x21, 0xe4, 0x40, 0x03, 0xac, 0xe0, 0x00 } },
		{ 5e-324, { 0x3b, 0xcd, 0x80, 0, 0, 0, 0, 0, 0, 0 } },
	};
	for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		extended80 x;
		memset(&x, 0xAA, sizeof x);
		dtox80(&cases[i].v, &x);
		CHECK(bytes_are(&x, cases[i].x));
		CHECK(x80tod(&x) == cases[i].v);
	}

	// Every double survives the round trip, special values included
	double specials[] = { INFINITY, -INFINITY, 0.5, 65536.0, 1.0 / 3.0, 2.2250738585072014e-308, 2.225073858507201e-308, 1.7976931348623157e308, 123456789.123 };
	for (unsigned i = 0; i < sizeof specials / sizeof specials[0]; i++) {
		extended80 x;
		dtox80(&specials[i], &x);
		CHECK(x80tod(&x) == specials[i]);
	}
	double nan_in = NAN;
	extended80 xn;
	dtox80(&nan_in, &xn);
	CHECK(isnan(x80tod(&xn)));
	double negzero = -0.0;
	extended80 xz;
	dtox80(&negzero, &xz);
	CHECK(x80tod(&xz) == 0.0 && signbit(x80tod(&xz)));
	CHECK(((unsigned char *) &xz)[0] == 0x80);

	// An extended value that a double cannot hold exactly is rounded to the nearest double, half to even
	const unsigned char halfway_even[10] = { 0x3f, 0xff, 0x80, 0, 0, 0, 0, 0, 0x04, 0x00 };  // 1 + 2^-53: ties to 1
	const unsigned char halfway_odd[10]  = { 0x3f, 0xff, 0x80, 0, 0, 0, 0, 0, 0x0c, 0x00 }; // 1 + 3 * 2^-53 -> 1 + 2^-51 (odd below: rounds up)
	const unsigned char above[10]        = { 0x3f, 0xff, 0x80, 0, 0, 0, 0, 0, 0x04, 0x01 };
	const unsigned char huge[10]         = { 0x7f, 0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0 };
	const unsigned char tiny[10]         = { 0x00, 0x01, 0x80, 0, 0, 0, 0, 0, 0, 0 };
	CHECK(x80tod((const extended80 *) halfway_even) == 1.0);
	CHECK(x80tod((const extended80 *) halfway_odd) == 1.0 + 0x1p-51);
	CHECK(x80tod((const extended80 *) above) > 1.0);
	CHECK(isinf(x80tod((const extended80 *) huge)));
	CHECK(x80tod((const extended80 *) tiny) == 0.0);
}

#if !__LP64__
static void test_dates(void)
{
	LongDateRec ld;
	LongDateTime ls = 7;

	// 2000-01-01 12:30:15 and 1904-01-01 (observed); no time zone is applied
	memset(&ld, 0, sizeof ld);
	ld.ld.year = 2000; ld.ld.month = 1; ld.ld.day = 1; ld.ld.hour = 12; ld.ld.minute = 30; ld.ld.second = 15;
	LongDateToSeconds(&ld, &ls);
	CHECK(ls == 3029574615LL);
	ld.ld.year = 1904; ld.ld.month = 1; ld.ld.day = 1; ld.ld.hour = 0; ld.ld.minute = 0; ld.ld.second = 0;
	LongDateToSeconds(&ld, &ls);
	CHECK(ls == 0);

	// Fields beyond their range carry into the next unit (observed); a year past 2040 does not wrap at 32 bits
	ld.ld.year = 2040; ld.ld.month = 13; ld.ld.day = 40;
	LongDateToSeconds(&ld, &ls);
	CHECK(ls == 4326825600LL);

	// LongSecondsToDate (observed on macOS 10.14.4): the fields of a date, the weeks begin on Sunday and week 1 holds 1 January
	{
		LongDateRec d;
		LongDateTime s = 0;
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.era == 0 && d.ld.year == 1904 && d.ld.month == 1 && d.ld.day == 1 && d.ld.hour == 0 && d.ld.dayOfWeek == 6);
		CHECK(d.ld.dayOfYear == 1 && d.ld.weekOfYear == 1 && d.ld.pm == 0);
		s = 3786825600LL;  // 2023-12-31, a Sunday, 00:00
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.year == 2023 && d.ld.month == 12 && d.ld.day == 31 && d.ld.dayOfWeek == 1 && d.ld.dayOfYear == 365 && d.ld.weekOfYear == 53);
		s = 3786911999LL;  // the last second of that day
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.hour == 23 && d.ld.minute == 59 && d.ld.second == 59 && d.ld.pm == 1);
		s = 43200;  // noon is pm
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.hour == 12 && d.ld.pm == 1);
		s = 3000000000LL;  // 1999-01-24 05:20:00, a Sunday
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.year == 1999 && d.ld.month == 1 && d.ld.day == 24 && d.ld.hour == 5 && d.ld.minute == 20 && d.ld.dayOfWeek == 1 && d.ld.weekOfYear == 5);
		s = -1;  // the last second before 1904
		LongSecondsToDate(&s, &d);
		CHECK(d.ld.year == 1903 && d.ld.month == 12 && d.ld.day == 31 && d.ld.hour == 23 && d.ld.dayOfWeek == 5 && d.ld.dayOfYear == 365 && d.ld.weekOfYear == 53);
		s = 4326825600LL;  // the date of the carry test above, as seconds and back
		LongSecondsToDate(&s, &d);
		LongDateTime back = 0;
		LongDateToSeconds(&d, &back);
		CHECK(back == s);
		DateCacheRecord cache;
		memset(&cache, 0x55, sizeof cache);
		CHECK(InitDateCache(&cache) == 0 && cache.hidden[0] == 0 && cache.hidden[255] == 0);
		CHECK(InitDateCache(NULL) != 0);
	}

	// DateToSeconds agrees for dates in its range
	DateTimeRec dt = { 2000, 1, 1, 12, 30, 15, 0 };
	unsigned long secs = 0;
	DateToSeconds(&dt, &secs);
	CHECK(secs == 3029574615UL);
}

static void test_delay(void)
{
	unsigned long start = TickCount(), fin = 0;

	Delay(6, &fin);
	unsigned long end = TickCount();
	CHECK(end - start >= 6);
	CHECK(fin >= start + 6 && fin <= end);
	Delay(0, NULL);
}

static void test_vrefnum(void)
{
	char path[] = "/tmp/carboncore_utilities.XXXXXX";
	int fd = mkstemp(path);
	if (fd < 0) { CHECK(0); return; }
	CHECK(write(fd, "x", 1) == 1);
	close(fd);

	FSRef ref;
	HFSUniStr255 fork;
	FSIORefNum rn = -9;
	CHECK(FSPathMakeRef((const UInt8 *) path, &ref, NULL) == noErr);
	FSGetDataForkName(&fork);
	CHECK(FSOpenFork(&ref, fork.length, fork.unicode, fsRdPerm, &rn) == noErr);

	FSCatalogInfo ci;
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoVolume, &ci, NULL, NULL, NULL) == noErr);

	// The volume of the open file; a reference number that is not open gives fnOpnErr and leaves the result alone (observed)
	short v = 12345;
	CHECK(GetVRefNum(rn, &v) == noErr);
	CHECK(v == ci.volume);
	v = 12345;
	CHECK(GetVRefNum(777, &v) == fnOpnErr);
	CHECK(v == 12345);
	CHECK(GetVRefNum(0, &v) == fnOpnErr);
	FSCloseFork(rn);
	CHECK(GetVRefNum(rn, &v) == fnOpnErr);
	unlink(path);
}
#endif

int main(void)
{
	test_x80();
#if !__LP64__
	test_dates();
	test_delay();
	test_vrefnum();
#endif
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
