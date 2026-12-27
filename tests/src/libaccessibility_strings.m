// CFLAGS: -framework Foundation
//
// Two strings of libAccessibility that apps import. Also passes on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = dlsym(library, name);
	if (value != NULL && [*value isEqual: expected]) {
		return 0;
	}
	printf("FAIL %s: %s\n", name, value == NULL ? "missing" : [*value UTF8String]);
	return 1;
}

int main(void)
{
	@autoreleasepool {
		void *library = dlopen("/usr/lib/libAccessibility.dylib", RTLD_NOW);
		int failures = checkString(library, "kAXSAccessibilityPreferenceDomain", @"com.apple.Accessibility")
			+ checkString(library, "kAXSApplicationAccessibilityEnabledNotification", @"com.apple.accessibility.application.status");
		if (failures == 0) {
			puts("PASS");
		}
		return failures != 0;
	}
}
