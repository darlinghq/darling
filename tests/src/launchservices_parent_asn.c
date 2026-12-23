/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Guest test: _kLSParentASNKey, which Activity Monitor imports, has the string a program in a Darling
 * guest read from the macOS 26.6.2 (25G83) shared cache. It does not test the item of that key.
 * Marker: appsyms-ls-parentasn-1.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
	const CFStringRef *key = lib ? (const CFStringRef *) dlsym(lib, "_kLSParentASNKey") : NULL;
	if (!key || !*key || !CFEqual(*key, CFSTR("LSParentASN"))) {
		printf("FAIL _kLSParentASNKey\n");
		return 1;
	}
	printf("PASS: appsyms-ls-parentasn-1\n");
	return 0;
}
