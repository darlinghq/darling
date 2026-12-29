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
/* Bar items, badges, groups, the appearance objects and the navigation
 * item's settings.  Needs a display for the layout checks. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static void Spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

int main(void)
{
	@autoreleasepool {
		__block int performed = 0;
		UIAction *action = [UIAction actionWithTitle:@"Go" image:nil identifier:nil handler:^(UIAction *a) { performed++; }];
		UIBarButtonItem *item = [[UIBarButtonItem alloc] initWithPrimaryAction:action];
		CHECK([item.title isEqual:@"Go"] && item.primaryAction == action);
		CHECK(!item.hidden && item.badge == nil);
		item.badge = [UIBarButtonItemBadge badgeWithCount:7];
		CHECK([item.badge.stringValue isEqual:@"7"] && [UIBarButtonItemBadge indicatorBadge].stringValue == nil);

		UIBarButtonItemGroup *group = [item creatingFixedGroup];
		CHECK(item.buttonGroup == group && group.barButtonItems.count == 1);

		/* An item that outlives its group has no group, and direct init/mutation keep buttonGroup in sync. */
		UIBarButtonItem *lone = [[UIBarButtonItem alloc] initWithPrimaryAction:action];
		UIBarButtonItem *peer = [[UIBarButtonItem alloc] initWithPrimaryAction:action];
		@autoreleasepool {
			UIBarButtonItemGroup *brief = [lone creatingFixedGroup];
			CHECK(lone.buttonGroup == brief);
		}
		CHECK(lone.buttonGroup == nil);
		UIBarButtonItemGroup *direct = [[UIBarButtonItemGroup alloc] initWithBarButtonItems:@[lone, peer]
		                                                                 representativeItem:nil];
		CHECK(lone.buttonGroup == direct && peer.buttonGroup == direct);
		direct.barButtonItems = @[lone];
		CHECK(lone.buttonGroup == direct && peer.buttonGroup == nil);
		UIBarButtonItemGroup *moved = [[UIBarButtonItemGroup alloc] initWithBarButtonItems:@[lone]
		                                                                representativeItem:nil];
		CHECK(lone.buttonGroup == moved);
		direct.barButtonItems = @[];
		CHECK(lone.buttonGroup == moved);

		/* Weak associated delegates clear when their target is gone. */
		UINavigationItem *navItem = [[UINavigationItem alloc] initWithTitle:@"Item"];
		UIToolbar *toolbar = [[UIToolbar alloc] initWithFrame:CGRectMake(0, 0, 100, 44)];
		@autoreleasepool {
			NSObject *renameDel = [NSObject new];
			NSObject *barDel = [NSObject new];
			navItem.renameDelegate = (id<UINavigationItemRenameDelegate>)renameDel;
			toolbar.delegate = (id<UIToolbarDelegate>)barDel;
			CHECK(navItem.renameDelegate == (id)renameDel && toolbar.delegate == (id)barDel);
		}
		CHECK(navItem.renameDelegate == nil);
		CHECK(toolbar.delegate == nil && [toolbar barPosition] == UIBarPositionBottom);

		// Colors with the same components are equal and hash alike (NSObject's isEqual: contract).
		CHECK([[UIColor redColor] isEqual:[UIColor colorWithRed:1 green:0 blue:0 alpha:1]]);
		CHECK([[UIColor redColor] hash] == [[UIColor colorWithRed:1 green:0 blue:0 alpha:1] hash]);
		CHECK(![[UIColor redColor] isEqual:[UIColor greenColor]] && ![[UIColor redColor] isEqual:@"red"]);

		UINavigationBarAppearance *appearance = [[UINavigationBarAppearance alloc] init];
		appearance.backgroundColor = [UIColor redColor];
		appearance.buttonAppearance.normal.titleTextAttributes = @{NSForegroundColorAttributeName: [UIColor greenColor]};
		UINavigationBarAppearance *copy = [appearance copy];
		CHECK(copy != appearance && [copy.backgroundColor isEqual:[UIColor redColor]]);
		CHECK(copy.buttonAppearance != appearance.buttonAppearance);
		CHECK([copy.buttonAppearance.normal.titleTextAttributes[NSForegroundColorAttributeName] isEqual:[UIColor greenColor]]);
		UIToolbarAppearance *fromNavigation = [[UIToolbarAppearance alloc] initWithBarAppearance:appearance];
		CHECK([fromNavigation.backgroundColor isEqual:[UIColor redColor]]);
		UITabBarAppearance *tabs = [[UITabBarAppearance alloc] init];
		tabs.stackedLayoutAppearance.selected.iconColor = [UIColor blueColor];
		CHECK([((UITabBarAppearance *)[tabs copy]).stackedLayoutAppearance.selected.iconColor isEqual:[UIColor blueColor]]);

		UIViewController *root = [[UIViewController alloc] init];
		root.title = @"Root";
		UINavigationController *nav = [[UINavigationController alloc] initWithRootViewController:root];
		root.navigationItem.subtitle = @"sub";
		root.navigationItem.trailingItemGroups = @[group];
		UIWindowScene *scene = [[UIWindowScene alloc] initWithSession:(id)nil connectionOptions:(id)nil];
		UIWindow *window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 500)];
		window.windowScene = scene;
		window.rootViewController = nav;
		[window makeKeyAndVisible];
		Spin(0.3);
		CGFloat compact = nav.navigationBar.frame.size.height;
		nav.navigationBar.prefersLargeTitles = YES;
		[nav.view layoutIfNeeded];
		Spin(0.3);
		CHECK(nav.navigationBar.frame.size.height > compact);
		CHECK(nav.interactivePopGestureRecognizer != nil && nav.hidesBarsOnTap == NO);

		printf("PASS uikit bar additions\n");
	}
	return 0;
}
