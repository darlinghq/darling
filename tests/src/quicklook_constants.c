// CFLAGS: -framework CoreFoundation -framework QuickLook
// Copyright (C) 2026 Darling developers
//
// QuickLook exports seamless opening display-state dictionary key constants as
// CFStringRefs. Their string values are not documented. The contents EDR strength,
// page and password keys have their own names as values, a guess. The screen frame and
// scroll keys are pinned to the values observed on macOS 26.1 arm64 (X54), the time key
// to macOS 26 (in6-probe7-20261226, p-contactsui-cs).
// Also verifies that they are non-NULL CFStrings pairwise
// distinct from each other and from existing thumbnail option keys.
// Prints OK, or the failures with a non-zero exit status.
#include <CoreFoundation/CoreFoundation.h>
#include <QuickLook/QuickLook.h>
#include <stdio.h>

extern const CFStringRef kQLThumbnailOptionIconModeKey;
extern const CFStringRef kQLThumbnailOptionScaleFactorKey;

static int failures;

static void check_cfstring(const char *name, CFStringRef value, CFStringRef expected)
{
	if (value == NULL || CFGetTypeID(value) != CFStringGetTypeID()) {
		printf("FAIL: %s is NULL or not a CFStringRef\n", name);
		failures++;
		return;
	}
	if (expected != NULL && !CFEqual(value, expected)) {
		printf("FAIL: %s does not match expected CFString\n", name);
		failures++;
	}
}

static void check_distinct(const char *name_a, CFStringRef a, const char *name_b, CFStringRef b)
{
	if (a != NULL && b != NULL &&
	    CFGetTypeID(a) == CFStringGetTypeID() &&
	    CFGetTypeID(b) == CFStringGetTypeID() &&
	    CFEqual(a, b)) {
		printf("FAIL: %s equals %s\n", name_a, name_b);
		failures++;
	}
}

int main(void)
{
	const struct {
		const char *name;
		CFStringRef value;
	} keys[] = {
		{ "QLSeamlessOpeningDisplayStateScreenFrameKey", QLSeamlessOpeningDisplayStateScreenFrameKey },
		{ "QLSeamlessOpeningDisplayStateScrollKey", QLSeamlessOpeningDisplayStateScrollKey },
		{ "QLSeamlessOpeningDisplayStateContentsEDRStrengthKey", QLSeamlessOpeningDisplayStateContentsEDRStrengthKey },
		{ "QLSeamlessOpeningDisplayStatePageKey", QLSeamlessOpeningDisplayStatePageKey },
		{ "QLSeamlessOpeningDisplayStatePasswordKey", QLSeamlessOpeningDisplayStatePasswordKey },
		{ "QLSeamlessOpeningDisplayStateTimeKey", QLSeamlessOpeningDisplayStateTimeKey },
		{ "kQLThumbnailOptionIconModeKey", kQLThumbnailOptionIconModeKey },
		{ "kQLThumbnailOptionScaleFactorKey", kQLThumbnailOptionScaleFactorKey },
	};
	size_t n = sizeof(keys) / sizeof(keys[0]);
	size_t i, j;

	check_cfstring("QLSeamlessOpeningDisplayStateScreenFrameKey",
		QLSeamlessOpeningDisplayStateScreenFrameKey,
		CFSTR("DisplayStateScreenFrame"));
	check_cfstring("QLSeamlessOpeningDisplayStateScrollKey",
		QLSeamlessOpeningDisplayStateScrollKey,
		CFSTR("DisplayStateScroll"));
	check_cfstring("QLSeamlessOpeningDisplayStateContentsEDRStrengthKey",
		QLSeamlessOpeningDisplayStateContentsEDRStrengthKey,
		CFSTR("QLSeamlessOpeningDisplayStateContentsEDRStrengthKey"));
	check_cfstring("QLSeamlessOpeningDisplayStatePageKey",
		QLSeamlessOpeningDisplayStatePageKey,
		CFSTR("QLSeamlessOpeningDisplayStatePageKey"));
	check_cfstring("QLSeamlessOpeningDisplayStatePasswordKey",
		QLSeamlessOpeningDisplayStatePasswordKey,
		CFSTR("QLSeamlessOpeningDisplayStatePasswordKey"));
	/* Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26. */
	check_cfstring("QLSeamlessOpeningDisplayStateTimeKey",
		QLSeamlessOpeningDisplayStateTimeKey,
		CFSTR("DisplayStateTime"));
	check_cfstring("kQLThumbnailOptionIconModeKey",
		kQLThumbnailOptionIconModeKey,
		NULL);
	check_cfstring("kQLThumbnailOptionScaleFactorKey",
		kQLThumbnailOptionScaleFactorKey,
		NULL);

	for (i = 0; i < n; i++) {
		for (j = i + 1; j < n; j++) {
			check_distinct(keys[i].name, keys[i].value, keys[j].name, keys[j].value);
		}
	}

	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("OK\n");
	return 0;
}
