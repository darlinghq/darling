// Copyright (C) 2026 Darling Developers
//
// CoreUI draw-option CFStringRef constants imported by Calendar.app.

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int check_const(void *handle, const char *name, CFStringRef expected)
{
	const CFStringRef *sym = (const CFStringRef *)dlsym(handle, name);
	if (sym == NULL) {
		printf("FAIL %s: dlsym returned NULL\n", name);
		return 1;
	}
	if (*sym == NULL) {
		printf("FAIL %s: constant value is NULL\n", name);
		return 1;
	}
	if (CFGetTypeID(*sym) != CFStringGetTypeID()) {
		printf("FAIL %s: not a CFStringRef\n", name);
		return 1;
	}
	if (CFStringCompare(*sym, expected, 0) != kCFCompareEqualTo) {
		printf("FAIL %s: value mismatch\n", name);
		return 1;
	}
	printf("PASS %s\n", name);
	return 0;
}

int main(void)
{
	void *h = dlopen("/System/Library/PrivateFrameworks/CoreUI.framework/CoreUI", RTLD_NOW);
	if (h == NULL) {
		printf("FAIL dlopen CoreUI: %s\n", dlerror());
		return 1;
	}

	int failures = 0;
	failures += check_const(h, "kCUIWidgetKey", CFSTR("widget"));
	failures += check_const(h, "kCUIIsFocusedKey", CFSTR("focus"));
	failures += check_const(h, "kCUIStateInactive", CFSTR("inactive"));
	failures += check_const(h, "kCUIVariantGradientFinderSideBar", CFSTR("variant.gradient.FinderSideBar"));
	failures += check_const(h, "kCUIVariantKey", CFSTR("kCUIVariantKey"));
	failures += check_const(h, "kCUIWidgetGradient", CFSTR("gradient"));

	printf("%d failure(s)\n", failures);
	return failures == 0 ? 0 : 1;
}
