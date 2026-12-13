// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>

// This regression changes a guest user preference and restores its original value.
int main(void)
{
	void *image = dlopen("/System/Library/PrivateFrameworks/UniversalAccess.framework/Versions/A/UniversalAccess", RTLD_NOW);
	if (!image) {
		fprintf(stderr, "%s\n", dlerror());
		return 1;
	}
	double (*scale)(void) = dlsym(image, "UACursorGetScale");
	if (!scale) {
		return 1;
	}

	CFStringRef key = CFSTR("mouseDriverCursorSize");
	CFStringRef domain = CFSTR("com.apple.universalaccess");
	CFPropertyListRef original = CFPreferencesCopyValue(key, domain, kCFPreferencesCurrentUser, kCFPreferencesAnyHost);
	CFPreferencesSetAppValue(key, NULL, domain);
	bool passed = scale() == 1.0;
	const double requested = 2.25;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberDoubleType, &requested);
	CFPreferencesSetAppValue(key, number, domain);
	passed = (scale() == requested) && passed;
	CFPreferencesSetAppValue(key, CFSTR("invalid"), domain);
	passed = (scale() == 1.0) && passed;
	CFPreferencesSetAppValue(key, original, domain);
	CFPreferencesAppSynchronize(domain);
	if (original) {
		CFRelease(original);
	}
	CFRelease(number);
	if (!passed) {
		fprintf(stderr, "Incorrect accessibility cursor scale\n");
		return 1;
	}
	puts("PASS: UniversalAccess cursor scale defaults and preferences");
	return 0;
}
