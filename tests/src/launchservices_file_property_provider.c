// Copyright (C) 2026 Darling Developers
//
// LaunchServices defines the private _LSRegisterFilePropertyProvider that CoreServicesInternal calls.
// Without it dyld keeps the shared cache's definition, which aborts in the cache's libc++abi
// (darlinghq/darling#1733). The test finds the symbol in LaunchServices and calls it: it must return.
#include <dlfcn.h>
#include <stdio.h>

#define LS "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/LaunchServices.framework/Versions/A/LaunchServices"

int main(void)
{
	void* h = dlopen(LS, RTLD_NOW);
	if (!h) { printf("FAIL: dlopen LaunchServices: %s\n", dlerror()); return 1; }
	void* (*fn)(void) = (void* (*)(void)) dlsym(h, "_LSRegisterFilePropertyProvider");
	if (!fn) { printf("FAIL: _LSRegisterFilePropertyProvider is not exported\n"); return 1; }
	if (fn() != NULL) { printf("FAIL: _LSRegisterFilePropertyProvider returned non-NULL\n"); return 1; }
	printf("PASS\n");
	return 0;
}
