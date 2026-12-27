// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include <CoreFoundation/CoreFoundation.h>
#include <math.h>

// The com.apple.universalaccess payload defines mouseDriverCursorSize.
// A native macOS 26.7.3 call returned 1.0 with no cursor size configured.
double UACursorGetScale(void)
{
	CFPropertyListRef preference = CFPreferencesCopyAppValue(CFSTR("mouseDriverCursorSize"),
		CFSTR("com.apple.universalaccess"));
	if (!preference) {
		return 1.0;
	}

	double scale = 1.0;
	if (CFGetTypeID(preference) == CFNumberGetTypeID()) {
		CFNumberGetValue((CFNumberRef)preference, kCFNumberDoubleType, &scale);
	}
	CFRelease(preference);
	return isfinite(scale) && scale > 0.0 ? scale : 1.0;
}

// The functions below follow macOS 26.7.3 for each kind of preference value. Test: tests/src/small_private_functions.m

// Pointer control by head movement, a setting of its accessibility preferences.
Boolean UAHeadMouseIsEnabled(void)
{
	return CFPreferencesGetAppBooleanValue(CFSTR("headMouseEnabled"), CFSTR("com.apple.universalaccess"), NULL);
}

// Spring-loaded folders and controls: on, unless turned off with a Boolean or the number 0. A string does not count.
Boolean UASystemSpringingEnabled(void)
{
	CFPropertyListRef value = CFPreferencesCopyAppValue(CFSTR("com.apple.springing.enabled"), kCFPreferencesCurrentApplication);
	Boolean enabled = true;
	if (value) {
		double number;
		if (CFGetTypeID(value) == CFBooleanGetTypeID())
			enabled = CFBooleanGetValue(value);
		else if (CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberDoubleType, &number))
			enabled = number != 0;
		CFRelease(value);
	}
	return enabled;
}

// In seconds, from 0 to 1.
double UASystemGetSpringingDelay(void)
{
	CFPropertyListRef value = CFPreferencesCopyAppValue(CFSTR("com.apple.springing.delay"), kCFPreferencesCurrentApplication);
	double delay = 0.5;
	if (value) {
		if (CFGetTypeID(value) == CFNumberGetTypeID())
			CFNumberGetValue(value, kCFNumberDoubleType, &delay);
		else if (CFGetTypeID(value) == CFStringGetTypeID())
			delay = CFStringGetDoubleValue(value);
		CFRelease(value);
	}
	return delay > 0 ? fmin(delay, 1) : 0;
}
