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
/* Scroll indicators: flashScrollIndicators shows them for a moment, they keep to the
 * indicator insets and the safe area, only scrollable directions have one, the style
 * colours them and "Show scroll bars: Always" (AppleShowScrollBars) keeps them up.
 * The indicators are looked at as the layers Darling draws above the content. */
#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static void spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

/* The vertical or horizontal indicator that can be seen, or nil. */
static CALayer *indicator(UIScrollView *view, BOOL vertical)
{
	for (CALayer *layer in view.layer.sublayers)
		if (layer.zPosition == 1000 && !layer.hidden && layer.opacity > 0
		    && (layer.frame.size.height > layer.frame.size.width) == vertical)
			return layer;
	return nil;
}

static CGFloat white(CALayer *layer)
{
	const CGFloat *components = CGColorGetComponents(layer.backgroundColor);
	return components[0];
}

static void run(UIWindow *window)
{
	UIViewController *controller = [UIViewController new];
	UIScrollView *scroll = [[UIScrollView alloc] initWithFrame:controller.view.bounds];
	scroll.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
	scroll.contentSize = CGSizeMake(10, 3000);
	[controller.view addSubview:scroll];
	UINavigationController *navigation = [[UINavigationController alloc] initWithRootViewController:controller];
	window.rootViewController = navigation;
	spin(0.5);
	BOOL always = [[[NSUserDefaults standardUserDefaults] stringForKey:@"AppleShowScrollBars"] isEqualToString:@"Always"];
	CHECK((indicator(scroll, YES) != nil) == always);
	CHECK(scroll.automaticallyAdjustsScrollIndicatorInsets);
	CGFloat top = scroll.safeAreaInsets.top, height = scroll.bounds.size.height;
	CHECK(top > 0);

	[scroll flashScrollIndicators];
	spin(0.3);
	CALayer *bar = indicator(scroll, YES);
	CHECK(bar != nil && indicator(scroll, NO) == nil);
	CHECK(white(bar) == 0);
	CGRect frame = CGRectOffset(bar.frame, 0, -scroll.bounds.origin.y);
	CHECK(CGRectGetMinY(frame) >= top && CGRectGetMinY(frame) <= top + 4);
	spin(1.7);
	CHECK((indicator(scroll, YES) != nil) == always);
	if (always)
		return;

	scroll.automaticallyAdjustsScrollIndicatorInsets = NO;
	scroll.indicatorStyle = UIScrollViewIndicatorStyleWhite;
	[scroll flashScrollIndicators];
	bar = indicator(scroll, YES);
	CHECK(white(bar) == 1);
	CHECK(CGRectGetMinY(bar.frame) - scroll.bounds.origin.y <= 4);

	scroll.verticalScrollIndicatorInsets = UIEdgeInsetsMake(50, 0, 30, 10);
	[scroll setContentOffset:CGPointMake(0, 3000 - height)];
	[scroll flashScrollIndicators];
	[scroll layoutIfNeeded];
	frame = CGRectOffset(indicator(scroll, YES).frame, 0, -scroll.bounds.origin.y);
	CHECK(CGRectGetMaxY(frame) <= height - 30 && CGRectGetMaxY(frame) >= height - 34);
	CHECK(CGRectGetMaxX(frame) <= scroll.bounds.size.width - 10);

	scroll.contentSize = CGSizeMake(3000, 10);
	scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
	[scroll setContentOffset:CGPointZero];
	[scroll flashScrollIndicators];
	CHECK(indicator(scroll, YES) == nil && indicator(scroll, NO) != nil);
	scroll.showsHorizontalScrollIndicator = NO;
	[scroll flashScrollIndicators];
	CHECK(indicator(scroll, NO) == nil);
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
	/* A timer and not a main queue block, which would keep the indicators' own from running. */
	[NSTimer scheduledTimerWithTimeInterval:0.5 repeats:NO block:^(NSTimer *timer) {
		run(self.window);
		printf("PASS\n");
		exit(0);
	}];
	return YES;
}
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"AppDelegate");
	}
}
