// Copyright (C) 2026 Darling Developers
//
// UniversalAccess forwarding stub imported by VoiceOver Utility.app.

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/PrivateFrameworks/UniversalAccess.framework/Versions/A/UniversalAccess", RTLD_NOW);
		if (h == NULL) {
			printf("FAIL dlopen UniversalAccess: %s\n", dlerror());
			return 1;
		}

		Class wc = NSClassFromString(@"NSWindowController");
		Class responder = NSClassFromString(@"NSResponder");
		Class cls = NSClassFromString(@"UAShortcutPickerWindowController");
		CHECK(wc != Nil && responder != Nil && cls != Nil);
		if (wc != Nil && responder != Nil && cls != Nil) {
			CHECK([cls superclass] == wc);
			CHECK([wc superclass] == responder);
			CHECK([responder superclass] == [NSObject class]);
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
