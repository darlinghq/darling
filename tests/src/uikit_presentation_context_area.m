// Copyright (C) 2026 Lubos Dolezel
//
// A presentation in the context of a child view controller covers that child's view: what is next to it still takes the
// clicks. The container follows the view, and a presentation that covers the screen leaves nothing else usable.
#import <UIKit/UIKit.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d (style %ld): %s\n", __LINE__, (long)style, #cond); g_failures++; } } while (0)

static void spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static CGRect inWindow(UIView *view) { return [view convertRect:view.bounds toView:nil]; }

static void check(UIWindow *window, UIModalPresentationStyle style, BOOL animated)
{
	UIViewController *root = [UIViewController new], *child = [UIViewController new], *presented = [UIViewController new];
	window.rootViewController = root;
	UIView *side = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 600)];
	[root.view addSubview:side];
	[root addChildViewController:child];
	child.view.frame = CGRectMake(300, 0, 500, 600);
	child.definesPresentationContext = YES;
	[root.view addSubview:child.view];
	[child didMoveToParentViewController:root];
	[window layoutIfNeeded];

	presented.modalPresentationStyle = style;
	__block BOOL done = NO;
	[child presentViewController:presented animated:animated completion:^{ done = YES; }];
	for (int i = 0; i < 60 && !done; i++)
		spin(0.05);
	CHECK(done);
	BOOL covers = style == UIModalPresentationOverFullScreen;
	CGRect area = covers ? window.bounds : CGRectMake(300, 0, 500, 600);
	CHECK(CGRectEqualToRect(inWindow(presented.presentationController.containerView), area));
	CHECK(CGRectEqualToRect(inWindow(presented.view), area));
	UIView *left = [window hitTest:CGPointMake(100, 200) withEvent:nil];
	CHECK(covers ? [left isDescendantOfView:presented.view] : left == side);
	CHECK([[window hitTest:CGPointMake(500, 200) withEvent:nil] isDescendantOfView:presented.view]);

	if (style == UIModalPresentationOverCurrentContext) {
		child.view.frame = CGRectMake(200, 0, 600, 600);
		[window layoutIfNeeded];
		spin(0.1);
		CHECK(CGRectEqualToRect(inWindow(presented.view), CGRectMake(200, 0, 600, 600)));
	}
	done = NO;
	[child dismissViewControllerAnimated:animated completion:^{ done = YES; }];
	for (int i = 0; i < 60 && !done; i++)
		spin(0.05);
	CHECK(done);
	CHECK([child.view superview] == root.view);
	CHECK([root.view.subviews count] == 2);
	CHECK([[window hitTest:CGPointMake(500, 200) withEvent:nil] isDescendantOfView:child.view]);
}

int main(void)
{
	@autoreleasepool {
		UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 600)];
		window.windowScene = scene;
		window.rootViewController = [UIViewController new];
		[window makeKeyAndVisible];
		spin(0.2);
		for (int animated = 0; animated < 2; animated++) {
			check(window, UIModalPresentationOverCurrentContext, animated);
			check(window, UIModalPresentationCurrentContext, animated);
			check(window, UIModalPresentationOverFullScreen, animated);
		}
	}
	printf(g_failures ? "%d failures\n" : "OK\n", g_failures);
	return g_failures != 0;
}
