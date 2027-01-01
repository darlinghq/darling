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
/* Tabs and tab groups driving a tab bar controller.  Needs a display. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main(void)
{
	@autoreleasepool {
		__block int made = 0;
		UIViewController *(^provider)(__kindof UITab *) = ^(__kindof UITab *tab) {
			made++;
			UIViewController *controller = [[UIViewController alloc] init];
			controller.title = tab.identifier;
			return controller;
		};
		UITab *one = [[UITab alloc] initWithTitle:@"One" image:nil identifier:@"one" viewControllerProvider:provider];
		UITab *child = [[UITab alloc] initWithTitle:@"Child" image:nil identifier:@"child" viewControllerProvider:provider];
		UITabGroup *group = [[UITabGroup alloc] initWithTitle:@"Group" image:nil identifier:@"group"
		                                             children:@[child] viewControllerProvider:nil];
		CHECK(child.parent == group && group.selectedChild == child);
		CHECK([group tabForIdentifier:@"child"] == child);
		CHECK(made == 0);

		UITabBarController *controller = [[UITabBarController alloc] initWithTabs:@[one, group]];
		CHECK(controller.viewControllers.count == 2);
		CHECK([controller.viewControllers[0].tabBarItem.title isEqual:@"One"]);
		CHECK(controller.viewControllers[0].tab == one);
		CHECK(one.tabBarController == controller && child.tabBarController == controller);
		CHECK([controller tabForIdentifier:@"child"] == child);
		controller.selectedTab = child;
		/* As on macOS 26.7.3 (mac-probes/uikit-tab-sidebar-groups.m), so is the sidebar below. */
		CHECK(controller.selectedTab == child);

		one.badgeValue = @"3";
		CHECK([controller.viewControllers[0].tabBarItem.badgeValue isEqual:@"3"]);
		CHECK(!controller.sidebar.hidden && controller.mode == UITabBarControllerModeAutomatic);
		UISearchTab *search = [[UISearchTab alloc] initWithViewControllerProvider:provider];
		CHECK(search.preferredPlacement == UITabPlacementPinned && [search.title isEqual:@"Search"]);

		printf("PASS uikit tabs\n");
	}
	return 0;
}
