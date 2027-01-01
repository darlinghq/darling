// Copyright (C) 2026 Lubos Dolezel
// Which controller presents with the current-context styles, and where the presented view goes. The values are those of
// macOS 27.3 (Mac Catalyst).
#import <UIKit/UIKit.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(condition, ...) do { if (!(condition)) { failures++; printf("FAIL " __VA_ARGS__); printf("\n"); } } while (0)

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation AppDelegate {
	UIViewController *_root, *_inner;
	UINavigationController *_navigation;
}

- (void)present:(UIModalPresentationStyle)style navigationDefines:(BOOL)navigationDefines innerDefines:(BOOL)innerDefines
	expect:(UIViewController *)presenter then:(void (^)(void))next
{
	_navigation.definesPresentationContext = navigationDefines;
	_inner.definesPresentationContext = innerDefines;
	UIViewController *presented = [[UIViewController alloc] init];
	presented.modalPresentationStyle = style;
	[_inner presentViewController:presented animated:NO completion:^{
		dispatch_async(dispatch_get_main_queue(), ^{
			CHECK(presented.presentingViewController == presenter, "style %d, navigation %d, inner %d: presented by %s",
				(int)style, navigationDefines, innerDefines, [NSStringFromClass([presented.presentingViewController class]) UTF8String]);
			CGRect frame = [presented.view convertRect:presented.view.bounds toView:nil];
			CGRect expected = presenter == self->_root ? self.window.bounds : CGRectMake(150, 60, 300, 250);
			CHECK(CGRectEqualToRect(frame, expected), "style %d, navigation %d, inner %d: at %.1f %.1f, %.1f x %.1f",
				(int)style, navigationDefines, innerDefines, frame.origin.x, frame.origin.y, frame.size.width, frame.size.height);
			[presented dismissViewControllerAnimated:NO completion:^{ dispatch_async(dispatch_get_main_queue(), next); }];
		});
	}];
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	CHECK([[UINavigationController alloc] init].definesPresentationContext, "a navigation controller defines no context");
	CHECK([[UITabBarController alloc] init].definesPresentationContext, "a tab bar controller defines no context");
	CHECK(![[UISplitViewController alloc] init].definesPresentationContext, "a split view controller defines a context");
	CHECK(![[UIViewController alloc] init].definesPresentationContext, "a view controller defines a context");

	_root = [[UIViewController alloc] init];
	_inner = [[UIViewController alloc] init];
	_navigation = [[UINavigationController alloc] initWithRootViewController:_inner];
	self.window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 720, 500)];
	self.window.rootViewController = _root;
	[self.window makeKeyAndVisible];
	[_root addChildViewController:_navigation];
	_navigation.view.autoresizingMask = UIViewAutoresizingNone;
	_navigation.view.frame = CGRectMake(150, 60, 300, 250);
	[_root.view addSubview:_navigation.view];
	[_navigation didMoveToParentViewController:_root];

	UIModalPresentationStyle over = UIModalPresentationOverCurrentContext;
	[self present:over navigationDefines:YES innerDefines:NO expect:_navigation then:^{
	[self present:over navigationDefines:YES innerDefines:YES expect:self->_inner then:^{
	[self present:over navigationDefines:NO innerDefines:NO expect:self->_root then:^{
	[self present:UIModalPresentationOverFullScreen navigationDefines:YES innerDefines:YES expect:self->_root then:^{
		printf(failures ? "FAILED\n" : "PASS\n");
		fflush(stdout);
		exit(failures != 0);
	}]; }]; }]; }];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 40 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		printf("FAIL timed out\n");
		exit(1);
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
