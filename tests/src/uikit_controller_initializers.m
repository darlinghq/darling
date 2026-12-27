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
/* Which initializers of UIKit's view controllers call initWithNibName:bundle: of a subclass, as on macOS 26.7.3. A Swift
 * subclass that does not have this initializer ends the program when it is called. */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures, nib_calls, style_calls;

#define SUBCLASS(name, superclass) \
	@interface name : superclass \
	@end \
	@implementation name \
	- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle \
	{ \
		nib_calls++; \
		return [super initWithNibName:nibName bundle:bundle]; \
	} \
	@end

#pragma clang diagnostic ignored "-Wobjc-designated-initializers"
SUBCLASS(Plain, UIViewController)
SUBCLASS(Navigation, UINavigationController)
SUBCLASS(Tabs, UITabBarController)
SUBCLASS(Split, UISplitViewController)
SUBCLASS(Table, UITableViewController)
SUBCLASS(Cells, UICollectionViewController)
SUBCLASS(Pages, UIPageViewController)
SUBCLASS(Search, UISearchController)

@interface StyledTable : UITableViewController
@end
@implementation StyledTable
- (instancetype)initWithStyle:(UITableViewStyle)style
{
	style_calls++;
	return [super initWithStyle:style];
}
@end

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static id made(id controller, int expected, const char *what)
{
	if (controller == nil || nib_calls != expected) {
		printf("FAIL %s: %s, %d calls, not %d\n", what, controller != nil ? "an object" : "nil", nib_calls, expected);
		failures++;
	}
	nib_calls = 0;
	return controller;
}
#define MADE(expected, controller) made(controller, expected, #controller)

static NSKeyedUnarchiver *archive(void)
{
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:NO];
	[archiver finishEncoding];
	return [[NSKeyedUnarchiver alloc] initForReadingFromData:[archiver encodedData] error:NULL];
}

int main(void)
{
	@autoreleasepool {
		UIViewController *root = [UIViewController new];

		MADE(1, [[Plain alloc] init]);
		MADE(1, [[Navigation alloc] init]);
		MADE(1, [[Tabs alloc] init]);
		MADE(1, [[Tabs alloc] initWithTabs:@[]]);
		MADE(1, [[Split alloc] init]);
		MADE(1, [[Pages alloc] init]);
		MADE(1, [[Search alloc] init]);
		MADE(1, [[Table alloc] initWithNibName:nil bundle:nil]);

		UINavigationController *navigation = MADE(0, [[Navigation alloc] initWithRootViewController:root]);
		CHECK([navigation.viewControllers isEqual:@[root]]);
		navigation = MADE(0, [[Navigation alloc] initWithNavigationBarClass:nil toolbarClass:nil]);
		[navigation pushViewController:root animated:NO];
		CHECK(navigation.topViewController == root);
		UISplitViewController *split = MADE(0, [[Split alloc] initWithStyle:UISplitViewControllerStyleDoubleColumn]);
		CHECK(split.style == UISplitViewControllerStyleDoubleColumn);
		CHECK(split.preferredPrimaryColumnWidth == UISplitViewControllerAutomaticDimension);
		UITableViewController *table = MADE(0, [[Table alloc] initWithStyle:UITableViewStyleGrouped]);
		CHECK(table.clearsSelectionOnViewWillAppear);
		MADE(0, [[Table alloc] init]);
		UICollectionViewController *collection = MADE(0, [[Cells alloc]
			initWithCollectionViewLayout:[UICollectionViewFlowLayout new]]);
		CHECK(collection.clearsSelectionOnViewWillAppear);
		MADE(0, [[Pages alloc] initWithTransitionStyle:UIPageViewControllerTransitionStyleScroll
			navigationOrientation:UIPageViewControllerNavigationOrientationHorizontal options:nil]);
		MADE(0, [[Search alloc] initWithSearchResultsController:nil]);

		MADE(0, [[Plain alloc] initWithCoder:archive()]);
		navigation = MADE(0, [[Navigation alloc] initWithCoder:archive()]);
		[navigation pushViewController:root animated:NO];
		CHECK(navigation.topViewController == root);
		MADE(0, [[Tabs alloc] initWithCoder:archive()]);
		MADE(0, [[Split alloc] initWithCoder:archive()]);
		MADE(0, [[Table alloc] initWithCoder:archive()]);

		CHECK([[StyledTable alloc] init] != nil && style_calls == 1);
		CHECK([[StyledTable alloc] initWithNibName:nil bundle:nil] != nil && style_calls == 1);
	}
	printf(failures == 0 ? "PASS\n" : "%d checks failed\n", failures);
	return failures != 0;
}
