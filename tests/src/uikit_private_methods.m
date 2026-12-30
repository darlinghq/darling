// CFLAGS: -Isrc/frameworks/UIKit/include -framework Foundation -framework CoreGraphics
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
/* Private UIKit methods that News calls while it builds its page views, with the results of macOS 26.7.3.
 * An application, because only a scroll view in a window animates. */
#import <UIKit/UIKit.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>

@interface UIViewController (Private)
- (UINavigationBar *)_hostingNavigationBar;
- (void)_updateTabBarLayout;
@end
@interface NSObject (DarlingScrollPocketContainerInit)
- (instancetype)initWithScrollView:(UIScrollView *)scrollView edge:(UIRectEdge)edge;
@end
@interface UIScrollView (Private)
- (BOOL)_isAnimatingScroll;
- (BOOL)_isAnimatingScrollTest;
- (BOOL)_pocketsEnabled;
- (void)_setPocketsEnabled:(BOOL)enabled;
@end
@interface UITabBarController (Private)
- (void)_setMaximumNumberOfItems:(NSUInteger)count;
@end
@interface UITabBarControllerSidebar (Private)
- (BOOL)_isVisible;
@end
@interface UIDevice (Private)
+ (NSString *)modelSpecificLocalizedStringKeyForKey:(NSString *)key;
@end
@interface UIScrollEdgeEffect (Private)
- (UIColor *)_color;
- (void)_setColor:(UIColor *)color;
@end
@interface UIView (Private)
- (id)coordinateSpace;
@end

static int failures;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL line %d: %s\n", __LINE__, #condition); failures++; } } while (0)
#define MAKE(name) [[NSClassFromString(@#name) alloc] init]

static void checkBars(void)
{
	UIViewController *root = MAKE(UIViewController);
	UINavigationController *navigation = [[NSClassFromString(@"UINavigationController") alloc] initWithRootViewController:root];
	CHECK([navigation _hostingNavigationBar] != nil && [navigation _hostingNavigationBar] == navigation.navigationBar);
	CHECK([root _hostingNavigationBar] == nil);
	navigation.navigationBarHidden = YES;
	CHECK([navigation _hostingNavigationBar] == nil);
	navigation.navigationBarHidden = NO;
	CHECK([navigation _hostingNavigationBar] == navigation.navigationBar);

	UINavigationController *empty = MAKE(UINavigationController);
	CHECK([empty _hostingNavigationBar] == nil);
	UINavigationBar *bar = empty.navigationBar;
	CHECK(bar != nil && [empty _hostingNavigationBar] == bar);

	UITabBarController *tabs = MAKE(UITabBarController);
	tabs.viewControllers = @[ MAKE(UIViewController), MAKE(UIViewController) ];
	[tabs _setMaximumNumberOfItems:7];
	CHECK(tabs.tabBar.items.count == 2);
	UITabBarControllerSidebar *sidebar = tabs.sidebar;
	sidebar.hidden = YES;
	CHECK(![sidebar _isVisible]);
	sidebar.hidden = NO;
	CHECK([sidebar _isVisible]);

	UIViewController *plain = MAKE(UIViewController);
	[plain _updateTabBarLayout];
	CHECK(!plain.isViewLoaded);
}

static void checkDevice(void)
{
	Class modes = NSClassFromString(@"UIKeyboardInputModeController");
	id controller = [modes performSelector:NSSelectorFromString(@"sharedInputModeController")];
	CHECK([controller isKindOfClass:modes]);
	CHECK(controller == [modes performSelector:NSSelectorFromString(@"sharedInputModeController")]);
	NSArray<NSString *> *identifiers = [controller performSelector:NSSelectorFromString(@"normalizedEnabledInputModeIdentifiers")];
	NSString *language = [[NSClassFromString(@"UITextInputMode") currentInputMode] primaryLanguage];
	CHECK(language.length > 0 && [identifiers.firstObject isEqual:[language stringByReplacingOccurrencesOfString:@"-" withString:@"_"]]);
	for (NSString *identifier in identifiers)
		CHECK(identifier.length > 0 && ![identifier containsString:@"@"] && ![identifier containsString:@"-"]);
	Class device = NSClassFromString(@"UIDevice");
	CHECK([[device modelSpecificLocalizedStringKeyForKey:@"HELLO"] isEqual:@"HELLO_IPAD"]);
	CHECK([[device modelSpecificLocalizedStringKeyForKey:@"a_%@"] isEqual:@"a_%@_IPAD"]);
	CHECK([[device modelSpecificLocalizedStringKeyForKey:@""] isEqual:@"_IPAD"]);
	CHECK([[device modelSpecificLocalizedStringKeyForKey:nil] isEqual:@"(null)_IPAD"]);
}

static void checkViews(void)
{
	UIView *view = MAKE(UIView);
	CHECK([view coordinateSpace] == view);

	UIScrollView *scroll = MAKE(UIScrollView);
	UIColor *color = [NSClassFromString(@"UIColor") colorWithRed:0.1 green:0.2 blue:0.3 alpha:1];
	CHECK([scroll.topEdgeEffect _color] == nil);
	[scroll.topEdgeEffect _setColor:color];
	CHECK([scroll.topEdgeEffect _color] == color && [scroll.bottomEdgeEffect _color] == nil);
	[scroll.topEdgeEffect _setColor:nil];
	CHECK([scroll.topEdgeEffect _color] == nil);

	CHECK([scroll _pocketsEnabled]);
	[scroll _setPocketsEnabled:NO];
	CHECK(![scroll _pocketsEnabled]);
	[scroll _setPocketsEnabled:YES];
	CHECK([scroll _pocketsEnabled]);

	id (*make)(id, SEL, UIScrollView *, NSUInteger, NSInteger) = (void *)objc_msgSend;
	id<UIInteraction> pocket = make([NSClassFromString(@"_UIScrollPocketInteraction") alloc],
	                                NSSelectorFromString(@"initWithScrollView:edge:style:"), scroll, UIRectEdgeTop, 2);
	CHECK(pocket != nil && [pocket view] == nil);
	[view addInteraction:pocket];
	CHECK([view.interactions containsObject:pocket] && [pocket view] == view);

	id<UIInteraction> container = [[NSClassFromString(@"_UIScrollPocketContainerInteraction") alloc]
	                               initWithScrollView:scroll edge:UIRectEdgeTop];
	CHECK(container != nil && [container view] == nil);
	[view addInteraction:container];
	CHECK([view.interactions containsObject:container] && [container view] == view);
}

@interface MethodsDelegate : UIResponder <UIApplicationDelegate>
@property (strong) UIWindow *window;
@end

@implementation MethodsDelegate {
	UIScrollView *_scroll;
	int _polls;
}

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	[self performSelector:@selector(start) withObject:nil afterDelay:0.5];
	return YES;
}

- (void)start
{
	checkBars();
	checkDevice();
	checkViews();
	self.window = [[NSClassFromString(@"UIWindow") alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
	self.window.rootViewController = MAKE(UIViewController);
	[self.window makeKeyAndVisible];
	_scroll = [[NSClassFromString(@"UIScrollView") alloc] initWithFrame:CGRectMake(0, 0, 300, 300)];
	_scroll.contentSize = CGSizeMake(300, 3000);
	[self.window.rootViewController.view addSubview:_scroll];
	CHECK(!_scroll.isScrollAnimating && ![_scroll _isAnimatingScroll] && ![_scroll _isAnimatingScrollTest]);
	[_scroll setContentOffset:CGPointMake(0, 900) animated:YES];
	CHECK(_scroll.isScrollAnimating && [_scroll _isAnimatingScroll] && ![_scroll _isAnimatingScrollTest]);
	[self performSelector:@selector(finish) withObject:nil afterDelay:0.1];
}

/* Waits for the end of the animation, for ten seconds at most. */
- (void)finish
{
	if ([_scroll _isAnimatingScroll] && ++_polls < 100) {
		[self performSelector:@selector(finish) withObject:nil afterDelay:0.1];
		return;
	}
	CHECK(_scroll.contentOffset.y == 900);
	CHECK(!_scroll.isScrollAnimating && ![_scroll _isAnimatingScroll]);
	[_scroll setContentOffset:CGPointMake(0, 100) animated:NO];
	CHECK(!_scroll.isScrollAnimating && ![_scroll _isAnimatingScroll]);
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	exit(failures != 0);
}
@end

int main(int argc, char *argv[])
{
	if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) {
		fprintf(stderr, "dlopen: %s\n", dlerror());
		return 2;
	}
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"MethodsDelegate");
	}
}
