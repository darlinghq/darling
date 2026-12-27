/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* Content under navigation bars, toolbars and tab bars: edgesForExtendedLayout,
 * extendedLayoutIncludesOpaqueBars, the safe area and content inset of scroll
 * views, and the scroll edge appearance of the bars.  Geometry as observed on
 * macOS 26.7.3 (Mac Catalyst), with the bars' own heights. */
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static void spin(void)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
}

static UIViewController *content(UIScrollView **scroll)
{
	UIViewController *controller = [UIViewController new];
	controller.title = @"T";
	UIScrollView *view = [[UIScrollView alloc] initWithFrame:controller.view.bounds];
	view.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
	view.contentSize = CGSizeMake(10, 3000);
	/* not the first subview: the safe area still reaches it */
	controller.view.backgroundColor = UIColor.blueColor;
	[controller.view addSubview:view];
	*scroll = view;
	return controller;
}

static CGRect inWindow(UIView *view)
{
	return [view convertRect:view.bounds toView:view.window];
}

static void navigation(UIWindow *window)
{
	UIScrollView *scroll;
	UIViewController *controller = content(&scroll);
	CHECK(controller.edgesForExtendedLayout == UIRectEdgeAll);
	CHECK(!controller.extendedLayoutIncludesOpaqueBars);
	UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:controller];
	window.rootViewController = navigation;
	spin();
	CGRect bar = inWindow(navigation.navigationBar);
	CGRect all = inWindow(navigation.view);
	CHECK(CGRectEqualToRect(inWindow(controller.view), all));
	CHECK(controller.view.safeAreaInsets.top == CGRectGetMaxY(bar));
	CHECK(controller.topLayoutGuide.length == CGRectGetMaxY(bar));
	CHECK(controller.view.safeAreaInsets.bottom == 0);
	CHECK(scroll.contentInset.top == 0);
	CHECK(scroll.adjustedContentInset.top == CGRectGetMaxY(bar));
	CHECK(scroll.contentOffset.y == -CGRectGetMaxY(bar));

	/* the toolbar covers the bottom in the same way */
	navigation.toolbarHidden = NO;
	controller.toolbarItems = @[[[UIBarButtonItem alloc] initWithTitle:@"X" style:UIBarButtonItemStylePlain
	                                                            target:nil action:nil]];
	[navigation.view setNeedsLayout];
	spin();
	CGRect toolbar = inWindow(navigation.toolbar);
	CHECK(CGRectEqualToRect(inWindow(controller.view), all));
	CHECK(controller.view.safeAreaInsets.bottom == CGRectGetMaxY(all) - CGRectGetMinY(toolbar));
	CHECK(scroll.adjustedContentInset.bottom == controller.view.safeAreaInsets.bottom);

	/* without extended edges the view lies between the bars */
	controller.edgesForExtendedLayout = UIRectEdgeNone;
	[navigation.view setNeedsLayout];
	spin();
	CHECK(CGRectGetMinY(inWindow(controller.view)) == CGRectGetMaxY(bar));
	CHECK(CGRectGetMaxY(inWindow(controller.view)) == CGRectGetMinY(toolbar));
	CHECK(UIEdgeInsetsEqualToEdgeInsets(controller.view.safeAreaInsets, UIEdgeInsetsZero));
	CHECK(scroll.adjustedContentInset.top == 0 && scroll.contentOffset.y == 0);

	/* an opaque bar is extended under only by a controller that includes them */
	controller.edgesForExtendedLayout = UIRectEdgeAll;
	navigation.navigationBar.translucent = NO;
	spin();
	CHECK(CGRectGetMinY(inWindow(controller.view)) == CGRectGetMaxY(bar));
	CHECK(controller.view.safeAreaInsets.top == 0);
	controller.extendedLayoutIncludesOpaqueBars = YES;
	[navigation.view setNeedsLayout];
	spin();
	CHECK(CGRectGetMinY(inWindow(controller.view)) == CGRectGetMinY(all));
	CHECK(controller.view.safeAreaInsets.top == CGRectGetMaxY(bar));

	/* a hidden bar covers nothing */
	navigation.navigationBarHidden = YES;
	spin();
	CHECK(controller.view.safeAreaInsets.top == 0);
}

/* The colour of the window at a point. */
static void pixel(UIWindow *window, CGPoint point, unsigned char rgba[4])
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(rgba, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, -point.x, point.y + 1);
	CGContextScaleCTM(context, 1, -1);
	[window.layer renderInContext:context];
	CGContextRelease(context);
	CGColorSpaceRelease(space);
}

#define IS(p, r, g, b) (abs(p[0] - r) < 40 && abs(p[1] - g) < 40 && abs(p[2] - b) < 40)

static void scrollEdge(UIWindow *window)
{
	UIScrollView *scroll;
	UIViewController *controller = content(&scroll);
	UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:controller];
	UINavigationBarAppearance *standard = [UINavigationBarAppearance new];
	[standard configureWithOpaqueBackground];
	standard.backgroundColor = UIColor.redColor;
	navigation.navigationBar.standardAppearance = standard;
	window.rootViewController = navigation;
	spin();
	CGRect bar = inWindow(navigation.navigationBar);
	CGPoint point = CGPointMake(3, CGRectGetMinY(bar) + 3);
	unsigned char p[4];

	/* at the top the bar is transparent: the view under it shows */
	pixel(window, point, p);
	CHECK(IS(p, 0, 0, 255));
	[scroll setContentOffset:CGPointMake(0, 100)];
	spin();
	pixel(window, point, p);
	CHECK(IS(p, 255, 0, 0));

	UINavigationBarAppearance *edge = [UINavigationBarAppearance new];
	[edge configureWithOpaqueBackground];
	edge.backgroundColor = UIColor.greenColor;
	navigation.navigationBar.scrollEdgeAppearance = edge;
	[scroll setContentOffset:CGPointMake(0, -scroll.adjustedContentInset.top)];
	spin();
	pixel(window, point, p);
	CHECK(IS(p, 0, 255, 0));
}

static void tabs(UIWindow *window)
{
	UIScrollView *scroll;
	UIViewController *controller = content(&scroll);
	UITabBarController *tabs = [UITabBarController new];
	tabs.viewControllers = @[controller];
	window.rootViewController = tabs;
	spin();
	CGRect bar = inWindow(tabs.tabBar);
	CGRect all = inWindow(tabs.view);
	CHECK(CGRectEqualToRect(inWindow(controller.view), all));
	CHECK(controller.view.safeAreaInsets.bottom == bar.size.height);
	CHECK(scroll.adjustedContentInset.bottom == bar.size.height);

	tabs.tabBar.translucent = NO;
	[tabs.view setNeedsLayout];
	spin();
	CHECK(CGRectGetMaxY(inWindow(controller.view)) == CGRectGetMinY(bar));
	CHECK(controller.view.safeAreaInsets.bottom == 0);

	/* a navigation controller in a tab: both bars, and a pushed controller
	 * that hides the tab bar */
	UIScrollView *inner, *pushed;
	UIViewController *root = content(&inner);
	UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:root];
	tabs.tabBar.translucent = YES;
	tabs.viewControllers = @[navigation];
	spin();
	CHECK(root.view.safeAreaInsets.bottom == bar.size.height);
	CHECK(root.view.safeAreaInsets.top == CGRectGetMaxY(inWindow(navigation.navigationBar)));
	UIViewController *next = content(&pushed);
	next.hidesBottomBarWhenPushed = YES;
	[navigation pushViewController:next animated:NO];
	spin();
	CHECK(next.view.safeAreaInsets.bottom == 0);
	CHECK(CGRectGetMinY(inWindow(tabs.tabBar)) >= CGRectGetMaxY(all));
	[navigation popViewControllerAnimated:NO];
	spin();
	CHECK(root.view.safeAreaInsets.bottom == bar.size.height);
}

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation AppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 400, 600)];
	self.window.rootViewController = [UIViewController new];
	[self.window makeKeyAndVisible];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 2), dispatch_get_main_queue(), ^{
		navigation(self.window);
		scrollEdge(self.window);
		tabs(self.window);
		printf("PASS\n");
		exit(0);
	});
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
