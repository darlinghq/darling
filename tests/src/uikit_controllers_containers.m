/* Navigation, tab bar, split and page view controllers and the bar items,
 * from the documented contracts.  Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static UIViewController *Make(NSString *title)
{
    UIViewController *c = [[UIViewController alloc] init];
    c.title = title;
    return c;
}

int main(void)
{
    @autoreleasepool {
        UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
        UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 500)];
        window.windowScene = scene;

        UIViewController *a = Make(@"A"), *b = Make(@"B");
        UINavigationController *nav = [[UINavigationController alloc] initWithRootViewController:a];
        window.rootViewController = nav;
        [window makeKeyAndVisible];
        Spin(0.3);
        CHECK(a.navigationController == nav && [a.navigationItem.title isEqual:@"A"]);
        CHECK(nav.navigationBar.topItem == a.navigationItem && nav.toolbarHidden);
        CHECK(a.view.window == window);

        [nav pushViewController:b animated:YES];
        CHECK(nav.topViewController == b && nav.navigationBar.items.count == 2);
        CHECK(nav.navigationBar.backItem == a.navigationItem && nav.transitionCoordinator != nil);
        Spin(1);
        CHECK(b.view.window == window && a.view.window == nil && nav.transitionCoordinator == nil);
        CHECK([nav popViewControllerAnimated:NO] == b && nav.topViewController == a);
        CHECK(nav.navigationBar.items.count == 1 && b.parentViewController == nil);

        UIViewController *one = Make(@"one"), *two = Make(@"two");
        UITabBarController *tabs = [[UITabBarController alloc] init];
        tabs.viewControllers = @[one, two];
        window.rootViewController = tabs;
        Spin(0.3);
        CHECK(tabs.selectedIndex == 0 && tabs.tabBar.items.count == 2 && one.view.window == window);
        CHECK(one.tabBarController == tabs && [one.tabBarItem.title isEqual:@"one"]);
        tabs.selectedIndex = 1;
        CHECK(tabs.selectedViewController == two && tabs.tabBar.selectedItem == two.tabBarItem);
        CHECK(two.view.window == window && one.view.window == nil);

        UISplitViewController *split = [[UISplitViewController alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn];
        UIViewController *primary = Make(@"p"), *secondary = Make(@"s");
        [split setViewController:primary forColumn:UISplitViewControllerColumnPrimary];
        [split setViewController:secondary forColumn:UISplitViewControllerColumnSecondary];
        window.rootViewController = split;
        Spin(0.3);
        CHECK(split.viewControllers.count == 2 && primary.splitViewController == split);
        CHECK(primary.view.frame.size.width == split.primaryColumnWidth);
        CHECK(secondary.view.frame.origin.x > primary.view.frame.origin.x);

        UIPageViewController *pages = [[UIPageViewController alloc]
            initWithTransitionStyle:UIPageViewControllerTransitionStyleScroll
              navigationOrientation:UIPageViewControllerNavigationOrientationHorizontal options:nil];
        window.rootViewController = pages;
        Spin(0.3);
        __block int done = 0;
        UIViewController *p1 = Make(@"1"), *p2 = Make(@"2");
        [pages setViewControllers:@[p1] direction:UIPageViewControllerNavigationDirectionForward
                         animated:NO completion:nil];
        [pages setViewControllers:@[p2] direction:UIPageViewControllerNavigationDirectionForward
                         animated:YES completion:^(BOOL finished) { done++; }];
        Spin(1);
        CHECK(done == 1 && [pages.viewControllers isEqual:@[p2]] && p1.parentViewController == nil);

        UIToolbar *toolbar = [[UIToolbar alloc] initWithFrame:CGRectMake(0, 0, 300, 44)];
        UIBarButtonItem *done2 = [[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone
                                                                               target:nil action:NULL];
        toolbar.items = @[UIBarButtonItem.flexibleSpaceItem, done2];
        [toolbar layoutIfNeeded];
        CHECK(toolbar.subviews.count == 1 && CGRectGetMaxX([toolbar.subviews[0] frame]) > 280);

        puts("PASS UIKit containers");
    }
    return 0;
}
