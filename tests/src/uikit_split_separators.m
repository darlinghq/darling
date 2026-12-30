// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <stdio.h>

@interface UISplitViewController (DarlingPrivateSeparatorsTest)
- (BOOL)_showsSeparators;
- (void)_setShowsSeparators:(BOOL)shows;
@end

@interface CustomSplitViewController : UISplitViewController
@end

@implementation CustomSplitViewController
@end

static int failures = 0;

static void expect(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		CustomSplitViewController *split = [[CustomSplitViewController alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn];
		expect([split respondsToSelector:@selector(_showsSeparators)], "responds to _showsSeparators");
		expect([split respondsToSelector:@selector(_setShowsSeparators:)], "responds to _setShowsSeparators:");
		if (![split respondsToSelector:@selector(_showsSeparators)] ||
		    ![split respondsToSelector:@selector(_setShowsSeparators:)]) {
			printf("FAILED %d\n", failures);
			return 1;
		}

		expect([split _showsSeparators] == YES, "_showsSeparators defaults to YES");

		UIViewController *primary = [[UIViewController alloc] init];
		UIViewController *secondary = [[UIViewController alloc] init];
		[split setViewController:primary forColumn:UISplitViewControllerColumnPrimary];
		[split setViewController:secondary forColumn:UISplitViewControllerColumnSecondary];
		[[split view] setFrame:CGRectMake(0, 0, 800, 600)];
		[split viewDidLayoutSubviews];

		CGFloat primaryW = [[primary view] frame].size.width;
		CGFloat secXWithSep = [[secondary view] frame].origin.x;
		expect(primaryW > 0 && secXWithSep == primaryW + 1, "secondary column offset includes 1pt separator by default");

		[split _setShowsSeparators:NO];
		expect([split _showsSeparators] == NO, "_showsSeparators reflects NO");
		CGFloat secXNoSep = [[secondary view] frame].origin.x;
		expect(secXNoSep == primaryW, "secondary column offset drops 1pt gap when _showsSeparators is NO");

		[split _setShowsSeparators:YES];
		expect([split _showsSeparators] == YES, "_showsSeparators reflects YES");
		expect([[secondary view] frame].origin.x == primaryW + 1, "secondary column offset restores 1pt gap when _showsSeparators is YES");

		// Verify setting _setShowsSeparators:NO before view load takes effect on initial layout.
		CustomSplitViewController *pre = [[CustomSplitViewController alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn];
		[pre _setShowsSeparators:NO];
		expect(![pre isViewLoaded], "_setShowsSeparators: does not eagerly load view");
		UIViewController *preP = [[UIViewController alloc] init];
		UIViewController *preS = [[UIViewController alloc] init];
		[pre setViewController:preP forColumn:UISplitViewControllerColumnPrimary];
		[pre setViewController:preS forColumn:UISplitViewControllerColumnSecondary];
		[[pre view] setFrame:CGRectMake(0, 0, 800, 600)];
		[pre viewDidLayoutSubviews];
		expect([[preS view] frame].origin.x == [[preP view] frame].size.width, "pre-load _setShowsSeparators:NO applies on initial layout");
	}
	printf("%s\n", failures == 0 ? "PASS" : "FAILED");
	return failures == 0 ? 0 : 1;
}
