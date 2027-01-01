// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private UINavigationController _clipUnderlapWhileTransitioning getter/setter
// methods: default value, round-trip, BOOL normalization, per-instance isolation,
// and subclass inheritance.

#import <UIKit/UIKit.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UINavigationController (TestClipUnderlap)
- (BOOL)_clipUnderlapWhileTransitioning;
- (void)_setClipUnderlapWhileTransitioning:(BOOL)clip;
@end

@interface TestNavigationSubclass : UINavigationController
@end

@implementation TestNavigationSubclass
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
		UINavigationController *nav1 = [[UINavigationController alloc] init];
		UINavigationController *nav2 = [[UINavigationController alloc] initWithRootViewController:[[UIViewController alloc] init]];
		TestNavigationSubclass *sub = [[TestNavigationSubclass alloc] init];

		SEL getter = @selector(_clipUnderlapWhileTransitioning);
		SEL setter = @selector(_setClipUnderlapWhileTransitioning:);
		expect([nav1 respondsToSelector:getter], "UINavigationController responds to _clipUnderlapWhileTransitioning");
		expect([nav1 respondsToSelector:setter], "UINavigationController responds to _setClipUnderlapWhileTransitioning:");
		expect([sub respondsToSelector:getter] && [sub respondsToSelector:setter], "subclass inherits selectors");

		Method gm = class_getInstanceMethod([UINavigationController class], getter);
		Method sm = class_getInstanceMethod([UINavigationController class], setter);
		expect(gm != NULL && sm != NULL, "instance methods registered");
		if (gm && sm) {
			char ret[8] = {0}, arg[8] = {0};
			method_getReturnType(gm, ret, sizeof(ret));
			expect(strcmp(ret, @encode(BOOL)) == 0, "getter returns BOOL");
			expect(method_getNumberOfArguments(gm) == 2, "getter takes no explicit args");
			method_getReturnType(sm, ret, sizeof(ret));
			expect(strcmp(ret, @encode(void)) == 0, "setter returns void");
			expect(method_getNumberOfArguments(sm) == 3, "setter takes 1 explicit arg");
			method_getArgumentType(sm, 2, arg, sizeof(arg));
			expect(strcmp(arg, @encode(BOOL)) == 0, "setter arg is BOOL");
		}

		if ([nav1 respondsToSelector:getter] && [nav1 respondsToSelector:setter]) {
			expect(![nav1 _clipUnderlapWhileTransitioning], "default is NO on init");
			expect(![nav2 _clipUnderlapWhileTransitioning], "default is NO on initWithRootViewController:");
			expect(![sub _clipUnderlapWhileTransitioning], "default is NO on subclass");

			[nav1 _setClipUnderlapWhileTransitioning:YES];
			expect([nav1 _clipUnderlapWhileTransitioning] == YES, "setting YES stores YES");
			expect(![nav2 _clipUnderlapWhileTransitioning], "per-instance isolation: nav2 stays NO");

			[nav1 _setClipUnderlapWhileTransitioning:NO];
			expect(![nav1 _clipUnderlapWhileTransitioning], "setting NO clears back to NO");

			[nav1 _setClipUnderlapWhileTransitioning:(BOOL)2];
			expect([nav1 _clipUnderlapWhileTransitioning] == YES, "non-1 truthy value normalizes to YES");

			[nav2 _setClipUnderlapWhileTransitioning:YES];
			expect([nav2 _clipUnderlapWhileTransitioning] == YES, "initWithRootViewController: round-trips YES");

			[sub _setClipUnderlapWhileTransitioning:YES];
			expect([sub _clipUnderlapWhileTransitioning] == YES, "subclass stores YES");
			[sub _setClipUnderlapWhileTransitioning:NO];
			expect(![sub _clipUnderlapWhileTransitioning], "subclass clears to NO");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
