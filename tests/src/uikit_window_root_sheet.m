// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private -[UIWindow _rootSheetPresentationController] method:
// selector registration, inheritance, encoding, nil return on plain and
// rootViewController-backed windows, and KVC lookup.

#import <UIKit/UIKit.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UIWindow (TestRootSheetPresentationController)
- (nullable UISheetPresentationController *)_rootSheetPresentationController;
@end

@interface TestWindowSubclass : UIWindow
@end

@implementation TestWindowSubclass
@end

static int failures = 0;

static void expect(int cond, const char *what)
{
	printf("%s: %s\n", cond ? "ok" : "FAIL", what);
	if (!cond) failures++;
}

int main(void)
{
	@autoreleasepool {
		SEL sel = @selector(_rootSheetPresentationController);
		expect([UIWindow instancesRespondToSelector:sel], "UIWindow responds to _rootSheetPresentationController");
		expect([TestWindowSubclass instancesRespondToSelector:sel], "subclass inherits _rootSheetPresentationController");

		Method m = class_getInstanceMethod([UIWindow class], sel);
		expect(m != NULL, "instance method registered");
		if (m) {
			char ret[8] = {0};
			method_getReturnType(m, ret, sizeof(ret));
			expect(strcmp(ret, @encode(id)) == 0, "returns id");
			expect(method_getNumberOfArguments(m) == 2, "takes 0 explicit args");
		}

		if ([UIWindow instancesRespondToSelector:sel]) {
			UIWindow *w1 = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 320, 480)];
			expect([w1 _rootSheetPresentationController] == nil, "plain initWithFrame: window returns nil");

			UIWindow *w2 = [[UIWindow alloc] init];
			expect([w2 _rootSheetPresentationController] == nil, "plain init window returns nil");

			UIViewController *root = [[UIViewController alloc] init];
			[w1 setRootViewController:root];
			expect([w1 _rootSheetPresentationController] == nil, "window with rootViewController returns nil");
			expect([w1 valueForKey:@"_rootSheetPresentationController"] == nil, "KVC lookup returns nil");

			TestWindowSubclass *sub = [[TestWindowSubclass alloc] initWithFrame:CGRectZero];
			expect([sub _rootSheetPresentationController] == nil, "subclass instance returns nil");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
