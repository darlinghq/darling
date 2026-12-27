// CFLAGS: -fobjc-arc -Isrc/frameworks/UIKit/include -framework Foundation -framework CoreGraphics
/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * How much of a view's safe area and layout margins reaches its subviews, also when the view scrolls.
 * Expectations were observed in a Mac Catalyst process on macOS 26.7.3.
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static UIWindow *window;

static void expect(const char *what, CGRect frame, UIEdgeInsets got, UIEdgeInsets wanted)
{
	BOOL ok = UIEdgeInsetsEqualToEdgeInsets(got, wanted);
	printf("%s %s, subview %s: %s", ok ? "PASS" : "FAIL", what, NSStringFromCGRect(frame).UTF8String, NSStringFromUIEdgeInsets(got).UTF8String);
	printf(ok ? "\n" : ", expected %s\n", NSStringFromUIEdgeInsets(wanted).UTF8String);
	failures += !ok;
}

/* The view of a controller with a safe area, 200 x 200 points, that shows its content from y on. */
static UIView *shownFrom(CGFloat y, UIView *view, UIEdgeInsets safeArea, CGFloat margin)
{
	UIViewController *controller = [[UIViewController alloc] init];
	if ([view isKindOfClass:[UIScrollView class]])
		((UIScrollView *)view).contentSize = CGSizeMake(200, 5000);
	controller.view = view;
	view.frame = CGRectMake(100, 50, 200, 200);
	view.insetsLayoutMarginsFromSafeArea = NO;
	view.layoutMargins = UIEdgeInsetsMake(margin, margin, margin, margin);
	controller.additionalSafeAreaInsets = safeArea;
	[window.rootViewController addChildViewController:controller];
	[window.rootViewController.view addSubview:view];
	[window layoutIfNeeded];
	view.bounds = CGRectMake(0, y, 200, 200);
	return view;
}

static void safeAreaOfSubview(const char *what, UIView *view, CGRect frame, UIEdgeInsets wanted)
{
	UIView *subview = [[UIView alloc] initWithFrame:frame];
	[view addSubview:subview];
	[window layoutIfNeeded];
	expect(what, frame, subview.safeAreaInsets, wanted);
	[subview removeFromSuperview];
}

/* The margins of a subview that keeps its superview's; its own are 8. */
static void marginsOfSubview(const char *what, UIView *view, CGRect frame, UIEdgeInsets wanted)
{
	UIView *subview = [[UIView alloc] initWithFrame:frame];
	subview.insetsLayoutMarginsFromSafeArea = NO;
	subview.preservesSuperviewLayoutMargins = YES;
	[view addSubview:subview];
	[window layoutIfNeeded];
	expect(what, frame, subview.layoutMargins, wanted);
	[subview removeFromSuperview];
}

int main(void)
{
	@autoreleasepool {
		window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 500, 400)];
		window.rootViewController = [[UIViewController alloc] init];
		window.hidden = NO; /* no safe area without this */
		UIEdgeInsets safe = UIEdgeInsetsMake(20, 10, 30, 15), none = UIEdgeInsetsZero;
		CGRect same = CGRectMake(0, 0, 200, 200), inside = CGRectMake(5, 5, 190, 190), middle = CGRectMake(50, 50, 100, 100);
		CGRect larger = CGRectMake(-50, -50, 300, 300), tall = CGRectMake(0, -1000, 200, 3000), above = CGRectMake(0, -1000, 200, 500), below = CGRectMake(0, 500, 200, 100);

		UIView *view = shownFrom(0, [[UIView alloc] init], safe, 8);
		const char *what = "safe area";
		safeAreaOfSubview(what, view, same, safe);
		safeAreaOfSubview(what, view, inside, UIEdgeInsetsMake(15, 5, 25, 10));
		safeAreaOfSubview(what, view, middle, none);
		safeAreaOfSubview(what, view, larger, safe);
		safeAreaOfSubview(what, view, tall, safe);
		safeAreaOfSubview(what, view, above, UIEdgeInsetsMake(20, 10, 0, 15));
		safeAreaOfSubview(what, view, below, UIEdgeInsetsMake(0, 10, 30, 15));

		what = "safe area, bounds moved";
		view = shownFrom(1000, [[UIView alloc] init], safe, 8);
		safeAreaOfSubview(what, view, same, UIEdgeInsetsMake(20, 10, 0, 15));
		safeAreaOfSubview(what, view, CGRectMake(0, 1000, 200, 200), safe);
		safeAreaOfSubview(what, view, CGRectMake(0, 1010, 200, 50), UIEdgeInsetsMake(10, 10, 0, 15));

		view = shownFrom(1000, [[UIView alloc] init], none, 8);
		safeAreaOfSubview("no safe area, bounds moved", view, same, none);
		safeAreaOfSubview("no safe area, bounds moved", view, tall, none);

		/* The scroll view has added the top and the bottom to its content inset. */
		view = shownFrom(1000, [[UIScrollView alloc] init], safe, 8);
		safeAreaOfSubview("in a scroll view", view, same, UIEdgeInsetsMake(0, 10, 0, 15));
		safeAreaOfSubview("in a scroll view", view, inside, UIEdgeInsetsMake(0, 5, 0, 10));
		safeAreaOfSubview("in a scroll view", view, tall, UIEdgeInsetsMake(0, 10, 0, 15));

		/* One that never does passes on what covers its visible part. */
		UIScrollView *never = [[UIScrollView alloc] init];
		never.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
		view = shownFrom(1000, never, safe, 8);
		safeAreaOfSubview("in a scroll view without adjustment", view, same, UIEdgeInsetsMake(20, 10, 0, 15));
		safeAreaOfSubview("in a scroll view without adjustment", view, CGRectMake(0, 1000, 200, 200), safe);
		safeAreaOfSubview("in a scroll view without adjustment", view, CGRectMake(0, 1010, 200, 50), UIEdgeInsetsMake(10, 10, 0, 15));

		view = shownFrom(0, [[UIView alloc] init], none, 40);
		marginsOfSubview("margins", view, inside, UIEdgeInsetsMake(35, 35, 35, 35));
		marginsOfSubview("margins", view, larger, UIEdgeInsetsMake(40, 40, 40, 40));
		view = shownFrom(1000, [[UIView alloc] init], none, 40);
		marginsOfSubview("margins, bounds moved", view, same, UIEdgeInsetsMake(40, 40, 8, 40));
		view = shownFrom(1000, [[UIScrollView alloc] init], none, 40);
		marginsOfSubview("margins in a scroll view", view, same, UIEdgeInsetsMake(40, 40, 40, 40));
		marginsOfSubview("margins in a scroll view", view, CGRectMake(0, 1000, 200, 200), UIEdgeInsetsMake(8, 40, 40, 40));

		/* Margins that include the safe area. */
		view = shownFrom(1000, [[UIScrollView alloc] init], safe, 40);
		view.insetsLayoutMarginsFromSafeArea = YES;
		marginsOfSubview("margins with the safe area in a scroll view", view, same, UIEdgeInsetsMake(40, 50, 40, 55));
		marginsOfSubview("margins with the safe area in a scroll view", view, CGRectMake(0, 1000, 200, 200), UIEdgeInsetsMake(8, 50, 40, 55));

		/* An inner scroll view stays where it is while the outer one scrolls. */
		for (int insets = 0; insets < 2; insets++) {
			UIScrollView *outer = (UIScrollView *)shownFrom(0, [[UIScrollView alloc] init], insets ? safe : none, 8);
			UIScrollView *inner = [[UIScrollView alloc] initWithFrame:CGRectMake(0, 0, 200, 3000)];
			inner.contentSize = CGSizeMake(200, 6000);
			[outer addSubview:inner];
			outer.contentOffset = CGPointMake(0, 1000);
			[window layoutIfNeeded];
			BOOL ok = inner.contentOffset.y == 0 && UIEdgeInsetsEqualToEdgeInsets(inner.adjustedContentInset, none);
			printf("%s inner scroll view%s: offset %g, inset %s\n", ok ? "PASS" : "FAIL", insets ? " with a safe area" : "", inner.contentOffset.y, NSStringFromUIEdgeInsets(inner.adjustedContentInset).UTF8String);
			failures += !ok;
		}
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
