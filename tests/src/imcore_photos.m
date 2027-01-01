// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The IMCore names that Photos imports. The selectors are made up: the classes are stubs.
// CFLAGS: -F/System/Library/PrivateFrameworks -framework IMCore

#import <Foundation/Foundation.h>
#import <objc/runtime.h>

extern NSString * const IMDaemonConnectionLostNotification;
extern NSString * const IMDaemonDidConnectNotification;
extern NSString * const IMDaemonDidDisconnectNotification;

#define CLASS(name) \
	@interface name : NSObject \
	@end
CLASS(IMAccount)
CLASS(IMAccountController)
CLASS(IMChatRegistry)
CLASS(IMDaemonController)
CLASS(IMHandle)
CLASS(IMServiceImpl)

@interface NSObject (DarlingProbe)
- (id)darlingProbeValueFor: (id)value;
+ (id)darlingProbeClassValueFor: (id)value;
- (id)initWithDarlingProbe: (id)value;
@end

static int failures;

static void expect(BOOL condition, const char *what, Class cls)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s %s\n", class_getName(cls), what);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect([IMDaemonConnectionLostNotification isEqualToString: @"IMDaemonConnectionLostNotification"],
			"connection lost text", [NSString class]);
		expect([IMDaemonDidConnectNotification isEqualToString: @"IMDaemonDidConnectNotification"],
			"did connect text", [NSString class]);
		expect([IMDaemonDidDisconnectNotification isEqualToString: @"IMDaemonDidDisconnectNotification"],
			"did disconnect text", [NSString class]);

		Class classes[] = { [IMAccount class], [IMAccountController class], [IMChatRegistry class],
			[IMDaemonController class], [IMHandle class], [IMServiceImpl class] };
		for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
			Class cls = classes[i];
			expect([cls darlingProbeClassValueFor: @"x"] == nil, "class message", cls);

			id object = [cls alloc];
			expect([object darlingProbeValueFor: @"x"] == nil, "instance message", cls);
			// An unknown initializer answers nil and leaves the allocation to its caller.
			expect([object initWithDarlingProbe: @"x"] == nil, "initializer", cls);
			[object release];
		}
	}

	if (failures != 0) {
		return 1;
	}
	printf("PASS\n");
	return 0;
}
