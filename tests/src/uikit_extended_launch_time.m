// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UIKit: private -[UIApplication shouldRecordExtendedLaunchTime].
// Not yet directly measured on macOS 26; verifies the instance method returns NO.
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface UIApplication (PrivateExtendedLaunchTime)
- (BOOL)shouldRecordExtendedLaunchTime;
@end

@interface TestExtendedLaunchApplication : UIApplication
@end
@implementation TestExtendedLaunchApplication
@end

static int failures;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

@interface ExtendedLaunchAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation ExtendedLaunchAppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	(void)options;
	SEL sel = @selector(shouldRecordExtendedLaunchTime);
	expect(application != nil, "UIApplication instance is non-nil");
	expect([UIApplication instancesRespondToSelector:sel],
		"UIApplication instancesRespondToSelector:shouldRecordExtendedLaunchTime");
	if (![UIApplication instancesRespondToSelector:sel]) {
		puts("FAIL");
		fflush(stdout);
		exit(1);
	}
	expect([application respondsToSelector:sel] && [application shouldRecordExtendedLaunchTime] == NO,
		"-[UIApplication shouldRecordExtendedLaunchTime] returns NO");

	Method m = class_getInstanceMethod([UIApplication class], sel);
	expect(m != NULL, "class_getInstanceMethod finds shouldRecordExtendedLaunchTime");
	expect([TestExtendedLaunchApplication instancesRespondToSelector:sel]
		&& class_getInstanceMethod([TestExtendedLaunchApplication class], sel) == m,
		"UIApplication subclass inherits -shouldRecordExtendedLaunchTime");
	if (m != NULL) {
		char retType[16] = {0};
		method_getReturnType(m, retType, sizeof(retType));
		expect(strcmp(retType, @encode(BOOL)) == 0, "return type encodes as BOOL");
		expect(method_getNumberOfArguments(m) == 2, "takes no explicit arguments");
#ifdef DARLING
		Dl_info info = {0};
		IMP imp = method_getImplementation(m);
		expect(imp != NULL && dladdr((const void *)imp, &info) != 0
			&& info.dli_fname != NULL && strstr(info.dli_fname, "UIKitCore.framework/") != NULL,
			"IMP lives in UIKitCore.framework");
#endif
	}
	puts(failures ? "FAIL" : "PASS");
	fflush(stdout);
	exit(failures != 0);
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"ExtendedLaunchAppDelegate");
	}
}
