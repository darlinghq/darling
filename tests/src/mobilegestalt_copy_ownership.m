// Copyright (C) 2026 Lubos Dolezel
//
// The MobileGestalt_copy_*_obj accessors, despite "copy" in their names, return objects the caller does not own.
// Black-box observation of the retain counts on Intel macOS 26.7.3. A result that is made for the call ends with
// only the references of this test once the autorelease pool is drained; a cached one does not gain references
// from further calls.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
	static const char *const names[] = {
		"humanReadableProductVersionString", "productType", "supplementalBuildVersion", "userAssignedDeviceName",
		"runnableArchitectures", "uniqueDeviceID", "physicalHardwareNameString", "marketingSOCNameString",
		"hardwarePlatform",
	};
	NSAutoreleasePool *outer = [[NSAutoreleasePool alloc] init];
	void *library = dlopen("/usr/lib/libMobileGestalt.dylib", RTLD_NOW);
	int failures = 0;

	if (!library) {
		fputs("FAIL: cannot load libMobileGestalt\n", stderr);
		return 1;
	}
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
		char symbol[128];
		snprintf(symbol, sizeof(symbol), "MobileGestalt_copy_%s_obj", names[i]);
		id (*accessor)(id) = (id (*)(id)) dlsym(library, symbol);
		if (!accessor) {
			fprintf(stderr, "FAIL: %s is not exported\n", symbol);
			failures++;
			continue;
		}
		NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
		id first = [accessor(nil) retain];
		BOOL cached = accessor(nil) == first;
		[pool drain];
		if (!first)
			continue;

		NSUInteger count = [first retainCount];
		pool = [[NSAutoreleasePool alloc] init];
		for (int call = 0; call < 10; call++)
			accessor(nil);
		[pool drain];
		if ([first retainCount] != count || (!cached && count != 1)) {
			fprintf(stderr, "FAIL: %s leaves references behind (%lu, then %lu)\n", symbol, (unsigned long) count,
				(unsigned long) [first retainCount]);
			failures++;
		}
		[first release];
	}
	if (!failures)
		puts("PASS");
	[outer drain];
	return failures != 0;
}
