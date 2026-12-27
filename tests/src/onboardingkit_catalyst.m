// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -F/System/iOSSupport/System/Library/Frameworks -framework Foundation -framework UIKit -framework CoreGraphics
// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The classes of the Mac Catalyst OnBoardingKit: what they inherit from, the sizes of the buttons, and the navigation.
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <math.h>

static int failures;
static void expect(BOOL ok, NSString *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what.UTF8String);
	failures += !ok;
}

static void checkButton(NSString *name, BOOL ready, BOOL fixedHeight)
{
	Class class = NSClassFromString(name);
	BOOL sizes = YES, flags = YES;
	for (int way = 0; way < 3; way++) {
		for (NSNumber *points in @[@8, @24, @60]) {
			UIButton *button, *plain;
			if (way == 0) {
				button = [[class alloc] initWithFrame:CGRectZero];
				plain = [[UIButton alloc] initWithFrame:CGRectZero];
			} else {
				UIButtonType type = way == 1 ? UIButtonTypeCustom : UIButtonTypeSystem;
				button = [class buttonWithType:type];
				plain = [UIButton buttonWithType:type];
				flags &= [button isKindOfClass:class] && button.buttonType == type;
			}
			flags &= button.translatesAutoresizingMaskIntoConstraints == !(ready && way > 0);
			for (UIButton *each in @[button, plain]) {
				[each setTitle:@"Continue" forState:UIControlStateNormal];
				each.titleLabel.font = [UIFont systemFontOfSize:points.doubleValue];
			}
			CGSize size = button.intrinsicContentSize, expected = plain.intrinsicContentSize;
			sizes &= size.width == expected.width && fabs(size.height - (fixedHeight ? 46.44 : expected.height)) < 0.001;
			CGSize room = CGSizeMake(400, 1000);
			sizes &= CGSizeEqualToSize([button sizeThatFits:room], [plain sizeThatFits:room]);
		}
	}
	expect(sizes, [name stringByAppendingString:@": size"]);
	expect(flags, [name stringByAppendingString:@": kind, type and constraints"]);

	__block int actions = 0;
	UIButton *button = [class buttonWithType:UIButtonTypeSystem];
	UIControlEvents event = UIControlEventPrimaryActionTriggered;
	[button addAction:[UIAction actionWithHandler:^(UIAction *action) { actions++; }] forControlEvents:event];
	[button sendActionsForControlEvents:event];
	expect(actions == 1, [name stringByAppendingString:@": action"]);
}

int main(void)
{
	@autoreleasepool {
		if (!dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/OnBoardingKit.framework/Versions/A/OnBoardingKit", RTLD_NOW)) {
			printf("FAIL: %s\n", dlerror());
			return 1;
		}
		NSDictionary *parents = @{
			@"OBBoldTrayButton": @"UIButton", @"OBLinkTrayButton": @"UIButton", @"OBBulletedListItemLinkButton": @"UIButton",
			@"OBNavigationController": @"UINavigationController", @"OBWelcomeController": @"UIViewController",
			@"OBTableWelcomeController": @"OBWelcomeController", @"OBPrivacySplashController": @"OBWelcomeController",
			@"OBPrivacyLinkController": @"UIViewController", @"OBPrivacyPresenter": @"NSObject", @"OBPrivacyFlow": @"NSObject",
			@"OBBundle": @"NSObject",
		};
		for (NSString *name in [parents.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
			Class class = NSClassFromString(name);
			expect([class isSubclassOfClass:NSClassFromString(parents[name])] && [[class alloc] init], name);
		}
		expect(![NSClassFromString(@"OBPrivacyLinkController") isSubclassOfClass:NSClassFromString(@"OBWelcomeController")], @"the page of a link is no welcome page");

		checkButton(@"OBBoldTrayButton", YES, YES);
		checkButton(@"OBLinkTrayButton", YES, NO);
		checkButton(@"OBBulletedListItemLinkButton", NO, NO);

		UIViewController *first = [UIViewController new], *second = [NSClassFromString(@"OBWelcomeController") new];
		UINavigationController *navigation = [[NSClassFromString(@"OBNavigationController") alloc] initWithRootViewController:first];
		[navigation pushViewController:second animated:NO];
		expect(navigation.topViewController == second && second.navigationController == navigation, @"a page can be pushed");
		[navigation popViewControllerAnimated:NO];
		expect(navigation.topViewController == first && navigation.viewControllers.count == 1, @"and popped");
		printf("%s: onboardingkit_catalyst\n", failures ? "FAIL" : "PASS");
	}
	return failures != 0;
}
