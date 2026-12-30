// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Private UINavigationBar backgroundEffects / setBackgroundEffects: methods:
// selector registration, encodings, copy semantics, nil/empty handling,
// ARC retention/release, instance independence, subclassing, and
// UINavigationController integration.

#import <UIKit/UIKit.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface UINavigationBar (TestBackgroundEffects)
@property (nullable, nonatomic, copy) NSArray<UIVisualEffect *> *backgroundEffects;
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
		SEL getter = @selector(backgroundEffects);
		SEL setter = @selector(setBackgroundEffects:);

		expect([UINavigationBar instancesRespondToSelector:getter], "UINavigationBar responds to backgroundEffects");
		expect([UINavigationBar instancesRespondToSelector:setter], "UINavigationBar responds to setBackgroundEffects:");
		expect([TestNavigationBarSubclass instancesRespondToSelector:getter], "subclass inherits backgroundEffects");
		expect([TestNavigationBarSubclass instancesRespondToSelector:setter], "subclass inherits setBackgroundEffects:");

		Method gm = class_getInstanceMethod([UINavigationBar class], getter);
		expect(gm != NULL, "getter method registered");
		if (gm) {
			char ret[8] = {0};
			method_getReturnType(gm, ret, sizeof(ret));
			expect(strcmp(ret, @encode(id)) == 0, "getter returns id");
			expect(method_getNumberOfArguments(gm) == 2, "getter takes 0 explicit args");
		}

		Method sm = class_getInstanceMethod([UINavigationBar class], setter);
		expect(sm != NULL, "setter method registered");
		if (sm) {
			char ret[8] = {0}, arg[8] = {0};
			method_getReturnType(sm, ret, sizeof(ret));
			expect(strcmp(ret, @encode(void)) == 0, "setter returns void");
			expect(method_getNumberOfArguments(sm) == 3, "setter takes 1 explicit arg");
			method_getArgumentType(sm, 2, arg, sizeof(arg));
			expect(strcmp(arg, @encode(id)) == 0, "setter arg is id");
		}

		if ([UINavigationBar instancesRespondToSelector:getter]
		    && [UINavigationBar instancesRespondToSelector:setter]) {
			UINavigationBar *bar1 = [[UINavigationBar alloc] initWithFrame:CGRectMake(0, 0, 320, 44)];
			UINavigationBar *bar2 = [[UINavigationBar alloc] init];
			expect([bar1 backgroundEffects] == nil, "default backgroundEffects is nil (initWithFrame:)");
			expect([bar2 backgroundEffects] == nil, "default backgroundEffects is nil (init)");

			UIBlurEffect *blur = [UIBlurEffect effectWithStyle:UIBlurEffectStyleDark];
			UIVisualEffect *plain = [[UIVisualEffect alloc] init];
			NSMutableArray<UIVisualEffect *> *mut = [NSMutableArray arrayWithObjects:blur, plain, nil];
			[bar1 setBackgroundEffects:mut];
			[mut removeAllObjects];

			NSArray<UIVisualEffect *> *stored = [bar1 backgroundEffects];
			expect(stored != nil && stored != mut, "setter copies mutable array");
			expect([stored count] == 2 && stored[0] == blur && stored[1] == plain,
				"stored array unaffected by mutating source array");
			expect([bar2 backgroundEffects] == nil, "instances keep independent backgroundEffects");

			[bar1 setBackgroundEffects:@[]];
			expect([bar1 backgroundEffects] != nil && [[bar1 backgroundEffects] count] == 0,
				"empty array round-trips as non-nil empty array");

			[bar1 setBackgroundEffects:nil];
			expect([bar1 backgroundEffects] == nil, "nil clears backgroundEffects");

			TestNavigationBarSubclass *sub = [[TestNavigationBarSubclass alloc] initWithFrame:CGRectZero];
			[sub setBackgroundEffects:@[blur]];
			expect([[sub backgroundEffects] count] == 1 && [sub backgroundEffects][0] == blur,
				"subclass round-trips backgroundEffects");

			__weak UIVisualEffect *weakEffect1 = nil;
			@autoreleasepool {
				__attribute__((objc_precise_lifetime)) UINavigationBar *bar = nil;
				@autoreleasepool {
					UIVisualEffect *eff = [[UIVisualEffect alloc] init];
					weakEffect1 = eff;
					bar = [[UINavigationBar alloc] initWithFrame:CGRectZero];
					[bar setBackgroundEffects:@[eff]];
					expect([[bar backgroundEffects] count] == 1 && [bar backgroundEffects][0] == eff,
						"bar stores effect before inner pool drains");
				}
				expect(weakEffect1 != nil, "bar retains backgroundEffects elements while set");
				@autoreleasepool {
					[bar setBackgroundEffects:nil];
				}
				expect(weakEffect1 == nil, "setting backgroundEffects to nil releases elements");
				bar = nil;
			}

			__weak UIVisualEffect *weakEffect2 = nil;
			@autoreleasepool {
				__attribute__((objc_precise_lifetime)) UINavigationBar *bar = nil;
				@autoreleasepool {
					UIVisualEffect *eff = [[UIVisualEffect alloc] init];
					weakEffect2 = eff;
					bar = [[UINavigationBar alloc] initWithFrame:CGRectZero];
					[bar setBackgroundEffects:@[eff]];
				}
				expect(weakEffect2 != nil, "bar retains effect before direct dealloc");
				bar = nil;
			}
			expect(weakEffect2 == nil, "deallocating bar releases backgroundEffects elements");

			UIViewController *root = [[UIViewController alloc] init];
			UINavigationController *nav = [[UINavigationController alloc] initWithRootViewController:root];
			UINavigationBar *navBar = [nav navigationBar];
			[navBar setBackgroundEffects:@[blur]];
			[navBar layoutSubviews];
			expect([[navBar backgroundEffects] count] == 1 && [navBar backgroundEffects][0] == blur,
				"UINavigationController navigationBar preserves backgroundEffects across layout");
		}

		printf("%s\n", failures == 0 ? "PASS" : "FAILED");
		fflush(stdout);
		return failures == 0 ? 0 : 1;
	}
}
