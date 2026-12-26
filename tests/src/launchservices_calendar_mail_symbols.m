// Copyright (C) 2026 Darling Developers
//
// LaunchServices symbols imported by Calendar.app and Mail.app via CoreServices.

#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

typedef OSStatus (*LSSetDefaultSchemeHandlerURLFn)(CFStringRef, CFURLRef);
typedef OSStatus (*LSSetWeakBindingURLForUTIFn)(int, int, CFStringRef, UInt32, CFURLRef);

int main(void)
{
	@autoreleasepool {
		void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
		if (lib == NULL) {
			printf("FAIL dlopen CoreServices: %s\n", dlerror());
			return 1;
		}

		CFURLRef url = CFURLCreateWithString(kCFAllocatorDefault, CFSTR("file:///Applications/Dummy.app"), NULL);
		CHECK(url != NULL);

		// Only all-NULL calls were probed (paramErr); single-NULL and non-NULL expectations are Darling stub contracts.
		dlerror();
		LSSetDefaultSchemeHandlerURLFn setScheme = (LSSetDefaultSchemeHandlerURLFn)dlsym(lib, "_LSSetDefaultSchemeHandlerURL");
		CHECK(setScheme != NULL);
		if (setScheme != NULL) {
			CHECK(setScheme(NULL, NULL) == paramErr);
			CHECK(setScheme(CFSTR("mailto"), NULL) == paramErr);
			if (url != NULL) {
				CHECK(setScheme(NULL, url) == paramErr);
				CHECK(setScheme(CFSTR("mailto"), url) == kLSUnknownErr);
			}
		}

		dlerror();
		LSSetWeakBindingURLForUTIFn setWeakUTI = (LSSetWeakBindingURLForUTIFn)dlsym(lib, "_LSSetWeakBindingURLForUTI");
		CHECK(setWeakUTI != NULL);
		if (setWeakUTI != NULL) {
			CHECK(setWeakUTI(0, 0, NULL, 0, NULL) == paramErr);
			CHECK(setWeakUTI(0, 0, CFSTR("public.text"), 0, NULL) == paramErr);
			if (url != NULL) {
				CHECK(setWeakUTI(0, 0, NULL, 0, url) == paramErr);
				CHECK(setWeakUTI(0, 0, CFSTR("public.text"), 0, url) == kLSUnknownErr);
			}
		}

		if (url != NULL)
			CFRelease(url);

		Class cls = NSClassFromString(@"LSOpenWithMenuConstructor");
		CHECK(cls != Nil);
		if (cls != Nil) {
			CHECK([cls superclass] == [NSObject class]);
			CHECK(![cls conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![cls conformsToProtocol:@protocol(NSCopying)]);
			CHECK(![cls respondsToSelector:@selector(darlingStubClassProbe)]);
			CHECK([cls performSelector:@selector(darlingStubClassProbe)] == nil);
			id inst = [[cls alloc] init];
			CHECK(inst != nil);
			if (inst != nil) {
				CHECK(![inst respondsToSelector:@selector(darlingStubInstanceProbe)]);
				CHECK([inst performSelector:@selector(darlingStubInstanceProbe)] == nil);
			}
		}

		printf("%d failure(s)\n", g_failures);
	}
	return g_failures == 0 ? 0 : 1;
}
