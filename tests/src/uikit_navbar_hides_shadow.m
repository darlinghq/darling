// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private UINavigationBar _hidesShadow getter/setter methods: default value,
// round-trip, BOOL normalization, per-instance isolation, and subclass inheritance.

#import <UIKit/UIKit.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UINavigationBar (TestHidesShadow)
- (BOOL)_hidesShadow;
- (void)_setHidesShadow:(BOOL)hidesShadow;
@end

@interface TestNavigationBarSubclass : UINavigationBar
@end

@implementation TestNavigationBarSubclass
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
		UINavigationBar *bar1 = [[UINavigationBar alloc] init];
		UINavigationBar *bar2 = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 0, 320, 44)];
		TestNavigationBarSubclass *sub = [[TestNavigationBarSubclass alloc] init];

		SEL getter = @selector(_hidesShadow);
		SEL setter = @selector(_setHidesShadow:);
		expect([bar1 respondsToSelector:getter], "UINavigationBar responds to _hidesShadow");
		expect([bar1 respondsToSelector:setter], "UINavigationBar responds to _setHidesShadow:");
		expect([sub respondsToSelector:getter] && [sub respondsToSelector:setter], "subclass inherits selectors");

		Method gm = class_getInstanceMethod([UINavigationBar class], getter);
		Method sm = class_getInstanceMethod([UINavigationBar class], setter);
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

		if ([bar1 respondsToSelector:getter] && [bar1 respondsToSelector:setter]) {
			expect(![bar1 _hidesShadow], "default is NO on init");
			expect(![bar2 _hidesShadow], "default is NO on initWithFrame:");
			expect(![sub _hidesShadow], "default is NO on subclass");

			[bar1 _setHidesShadow:YES];
			expect([bar1 _hidesShadow] == YES, "setting YES stores YES");
			expect(![bar2 _hidesShadow], "per-instance isolation: bar2 stays NO");

			[bar1 _setHidesShadow:NO];
			expect(![bar1 _hidesShadow], "setting NO clears back to NO");

			[bar1 _setHidesShadow:(BOOL)2];
			expect([bar1 _hidesShadow] == YES, "non-1 truthy value (2) normalizes to YES");
			[bar1 _setHidesShadow:(BOOL)-1];
			expect([bar1 _hidesShadow] == YES, "negative truthy value (-1) normalizes to YES");

			[bar2 _setHidesShadow:YES];
			expect([bar2 _hidesShadow] == YES, "initWithFrame: round-trips YES");

			UINavigationBarAppearance *appearance = [[UINavigationBarAppearance alloc] init];
			[bar2 setStandardAppearance:appearance];
			[bar2 setShadowImage:[[UIImage alloc] init]];
			[bar2 layoutIfNeeded];
			expect([bar2 _hidesShadow] == YES, "appearance, shadowImage, and layoutIfNeeded preserve _hidesShadow");

			UINavigationController *nav = [[UINavigationController alloc] init];
			UINavigationBar *navBar = [nav navigationBar];
			expect(navBar != nil && ![navBar _hidesShadow], "UINavigationController.navigationBar defaults to NO");
			[navBar _setHidesShadow:YES];
			expect([navBar _hidesShadow] == YES, "UINavigationController.navigationBar stores YES");
			[navBar _setHidesShadow:NO];
			expect(![navBar _hidesShadow], "UINavigationController.navigationBar clears to NO");

			[sub _setHidesShadow:YES];
			expect([sub _hidesShadow] == YES, "subclass stores YES");
			[sub _setHidesShadow:NO];
			expect(![sub _hidesShadow], "subclass clears to NO");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
