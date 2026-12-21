/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Guest test: kCSTypeSetCallBacks exists and a CFSet created with it works for distinct
 * pointers only. For Darling only: on macOS callbacks that retain or hash would receive
 * stack addresses.
 * Marker: coresymbolication-set-callbacks.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	void *lib = dlopen("/System/Library/PrivateFrameworks/CoreSymbolication.framework/CoreSymbolication", RTLD_NOW);
	const CFSetCallBacks *callbacks = lib ? dlsym(lib, "kCSTypeSetCallBacks") : NULL;
	if (!callbacks) {
		printf("FAIL kCSTypeSetCallBacks\n");
		return 1;
	}

	CFMutableSetRef set = CFSetCreateMutable(NULL, 0, callbacks);
	int ok = set != NULL;
	if (ok) {
		int first = 1, second = 2;
		CFSetAddValue(set, &first);
		CFSetAddValue(set, &first);
		ok = CFSetGetCount(set) == 1 && CFSetContainsValue(set, &first);
		CFSetAddValue(set, &second);
		ok = ok && CFSetGetCount(set) == 2;
		CFRelease(set);
	}
	if (!ok) {
		printf("FAIL kCSTypeSetCallBacks\n");
		return 1;
	}
	printf("PASS: coresymbolication-set-callbacks\n");
	return 0;
}
