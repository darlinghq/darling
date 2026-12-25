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
/* UIViewController containment, appearance, preference, editing and show
 * target behaviour, from the public UIKit contract. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

@interface Recorder : UIViewController
@property (nonatomic, strong) NSMutableArray *log;
@end

@implementation Recorder
- (instancetype)init
{
	if ((self = [super init]))
		_log = [NSMutableArray array];
	return self;
}
- (void)viewWillAppear:(BOOL)animated { [_log addObject:@"will"]; }
- (void)viewIsAppearing:(BOOL)animated { [_log addObject:@"is"]; }
- (void)viewDidAppear:(BOOL)animated { [_log addObject:@"did"]; }
- (void)viewWillDisappear:(BOOL)animated { [_log addObject:@"willGo"]; }
- (void)viewDidDisappear:(BOOL)animated { [_log addObject:@"didGo"]; }
@end

@interface Shower : UIViewController
@property (nonatomic, strong) UIViewController *shown;
@end

@implementation Shower
- (void)showViewController:(UIViewController *)vc sender:(id)sender { self.shown = vc; }
@end

int main(void)
{
	@autoreleasepool {
		UIViewController *c = [[UIViewController alloc] init];
		CHECK(c.edgesForExtendedLayout == UIRectEdgeAll && !c.extendedLayoutIncludesOpaqueBars);
		CHECK(c.preferredStatusBarStyle == UIStatusBarStyleDefault && !c.prefersStatusBarHidden);
		CHECK(c.shouldAutomaticallyForwardAppearanceMethods);
		CHECK(!c.prefersHomeIndicatorAutoHidden && !c.prefersPointerLocked);
		CHECK(c.preferredScreenEdgesDeferringSystemGestures == UIRectEdgeNone);

		/* editButtonItem follows editing. */
		UIBarButtonItem *edit = c.editButtonItem;
		CHECK(edit == c.editButtonItem && [edit.title isEqual:@"Edit"]);
		[c setEditing:YES animated:NO];
		CHECK(c.editing && [edit.title isEqual:@"Done"] && edit.style == UIBarButtonItemStyleDone);
		c.editing = NO;
		CHECK([edit.title isEqual:@"Edit"]);

		/* Appearance transitions call the four callbacks in order. */
		Recorder *r = [[Recorder alloc] init];
		[r beginAppearanceTransition:YES animated:NO];
		[r endAppearanceTransition];
		[r beginAppearanceTransition:NO animated:NO];
		[r endAppearanceTransition];
		NSArray *expected = @[@"will", @"is", @"did", @"willGo", @"didGo"];
		CHECK([r.log isEqual:expected]);

		/* show: goes to the nearest ancestor that overrides it. */
		Shower *shower = [[Shower alloc] init];
		UIViewController *child = [[UIViewController alloc] init];
		UIViewController *grandchild = [[UIViewController alloc] init];
		[shower addChildViewController:child];
		[child addChildViewController:grandchild];
		CHECK([grandchild targetViewControllerForAction:@selector(showViewController:sender:) sender:nil] == shower);
		UIViewController *page = [[UIViewController alloc] init];
		[grandchild showViewController:page sender:nil];
		CHECK(shower.shown == page);

		UINavigationController *nav = [[UINavigationController alloc] initWithRootViewController:c];
		[c showViewController:page sender:nil];
		CHECK(nav.topViewController == page);

		/* A parent's override reaches the child's traits. */
		UIViewController *parent = [[UIViewController alloc] init];
		UIViewController *styled = [[UIViewController alloc] init];
		[parent addChildViewController:styled];
		[styled loadViewIfNeeded];
		[parent setOverrideTraitCollection:[UITraitCollection traitCollectionWithUserInterfaceStyle:UIUserInterfaceStyleDark]
		            forChildViewController:styled];
		CHECK(styled.traitCollection.userInterfaceStyle == UIUserInterfaceStyleDark);
		CHECK([parent overrideTraitCollectionForChildViewController:styled] != nil);

		/* The title of a navigation controller's root view controller becomes
		 * the navigation controller's title, and so its tab bar item's, also
		 * when set later or over a title of its own; pushed controllers and
		 * plain parents keep theirs (macOS 27.3). */
		UIViewController *listRoot = [[UIViewController alloc] init];
		listRoot.title = @"List";
		UINavigationController *titled = [[UINavigationController alloc] initWithRootViewController:listRoot];
		CHECK([titled.title isEqualToString:@"List"] && [titled.tabBarItem.title isEqualToString:@"List"]);
		UIViewController *detail = [[UIViewController alloc] init];
		detail.title = @"Detail";
		[titled pushViewController:detail animated:NO];
		detail.title = @"Detail2";
		CHECK([titled.title isEqualToString:@"List"]);
		UITabBarItem *item = titled.tabBarItem;
		listRoot.title = @"List2";
		CHECK([titled.title isEqualToString:@"List2"] && titled.tabBarItem == item && [item.title isEqualToString:@"List2"]);
		UIViewController *lateRoot = [[UIViewController alloc] init];
		UINavigationController *own = [[UINavigationController alloc] initWithRootViewController:lateRoot];
		own.title = @"Own";
		lateRoot.title = @"New";
		CHECK([own.title isEqualToString:@"New"]);
		UIViewController *plainParent = [[UIViewController alloc] init];
		UIViewController *plainChild = [[UIViewController alloc] init];
		plainChild.title = @"Bare";
		[plainParent addChildViewController:plainChild];
		CHECK(plainParent.title == nil);

		printf("PASS uikit view controller additions\n");
	}
	return 0;
}
