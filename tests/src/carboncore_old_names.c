// Copyright (C) 2026 Lubos Dolezel
//
// The older names of calls that CarbonCore has under a newer one: NewPtrSys and NewHandleSys (the system heap zone: there is one heap),
// IUDateString and IUTimeString (DateString and TimeString with the current international resources), and IUMagIDString
// (IdenticalText: 0 for identical strings, 1 for not), from Inside Macintosh: Memory and Text.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the classic names: 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	Ptr p = NewPtrSys(100);
	Handle h = NewHandleSys(200);

	CHECK(p != NULL && GetPtrSize(p) == 100 && MemError() == noErr);
	CHECK(h != NULL && GetHandleSize(h) == 200 && MemError() == noErr);
	DisposePtr(p);
	DisposeHandle(h);

	Str255 a, b;
	unsigned long now = 3600UL * 24 * 365 * 40;

	IUDateString((long) now, shortDate, a);
	DateString((long) now, shortDate, b, NULL);
	CHECK(a[0] > 0 && memcmp(a, b, a[0] + 1) == 0);
	IUDateString((long) now, longDate, a);
	DateString((long) now, longDate, b, NULL);
	CHECK(a[0] > 0 && memcmp(a, b, a[0] + 1) == 0);
	IUTimeString((long) now, true, a);
	TimeString((long) now, true, b, NULL);
	CHECK(a[0] > 0 && memcmp(a, b, a[0] + 1) == 0);

	CHECK(IUMagIDString("abc", "abc", 3, 3) == 0);
	CHECK(IUMagIDString("abc", "abd", 3, 3) == 1);
	CHECK(IUMagIDString("abc", "abcd", 3, 4) == 1);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
#endif
