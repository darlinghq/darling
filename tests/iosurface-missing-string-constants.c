// Copyright (C) 2026 Lubos Dolezel
//
// Regression test: IOSurface exports string constants that the public SDK headers declare and that
// Xcode-era clients import. Without them the executable does not link or load (missing symbol).
// Expected values were observed at runtime by printing each constant on macOS's own IOSurface in a test guest.
// Build as a Darwin executable linked against CoreFoundation and IOSurface, then run inside Darling.

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <string.h>

static int failures;

extern const CFStringRef kIOSurfaceContentHeadroom;
extern const CFStringRef kIOSurfaceICCProfile;

static void checkValue(const char *name, CFStringRef actual, const char *expected)
{
	char buf[256];
	if (actual == NULL || !CFStringGetCString(actual, buf, sizeof(buf), kCFStringEncodingUTF8) || strcmp(buf, expected) != 0) {
		printf("FAIL %s\n", name);
		failures++;
	}
}

int main(void)
{
	checkValue("kIOSurfaceContentHeadroom", kIOSurfaceContentHeadroom, "IOSurfaceContentHeadroom");
	checkValue("kIOSurfaceICCProfile", kIOSurfaceICCProfile, "IOSurfaceICCProfile");
	printf(failures ? "FAILED\n" : "PASSED\n");
	return failures != 0;
}
