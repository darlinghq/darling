// CFLAGS: -Isrc/private-frameworks/CoreCDPUI/include -fno-objc-arc -framework Foundation -F/System/Library/PrivateFrameworks -framework CoreCDPUI -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreCDPUI/CoreCDPUI.h>
#import <objc/runtime.h>
#include <stdio.h>

@interface NSObject (CoreCDPUITest)
- (id)darlingTestUnknownMessage: (id)first with: (id)second;
@end

static int failures;

static void expect(BOOL ok, const char *class_name, const char *what)
{
	printf("%s: %s %s\n", ok ? "ok" : "FAIL", class_name, what);
	failures += !ok;
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	Class classes[] = {
		[CDPUIDeviceToDeviceEncryptionFlowContext class],
		[CDPUIDeviceToDeviceEncryptionHelper class],
	};

	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		const char *name = class_getName(classes[i]);
		id object = [[classes[i] alloc] init];

		expect(class_getSuperclass(classes[i]) == [NSObject class], name, "derives from NSObject");
		expect([object isMemberOfClass: classes[i]], name, "init returns an instance");
		/* Darling's stub only: a class without forwarding raises here. */
		@try {
			expect([object darlingTestUnknownMessage: @"a" with: @"b"] == nil, name, "answers an unknown message with nil");
			expect([(id)classes[i] darlingTestUnknownMessage: @"a" with: @"b"] == nil, name, "class answers an unknown message with nil");
		} @catch (NSException *exception) {
			expect(NO, name, [[exception reason] UTF8String]);
		}
		[object release];
	}

	[pool drain];
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
