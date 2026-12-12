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
