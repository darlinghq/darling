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
/* What a view controller gives the containers around it: its items, and the
 * nearest container of each kind. */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

@interface _UIViewControllerItems : NSObject {
@public
	UINavigationItem *_navigationItem;
	UITabBarItem *_tabBarItem;
	NSArray *_toolbarItems;
	BOOL _hidesBottomBar;
}
@end

@implementation _UIViewControllerItems
@end

static const void *itemsKey = &itemsKey;

static _UIViewControllerItems *items(UIViewController *controller)
{
	_UIViewControllerItems *info = objc_getAssociatedObject(controller, itemsKey);
	if (info == nil) {
		info = [[_UIViewControllerItems alloc] init];
		objc_setAssociatedObject(controller, itemsKey, info, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return info;
}

@implementation UIViewController (UIContainerItems)

/* The items take the controller's title, and follow it. */
- (void)_titleChanged
{
	/* The root view controller of a navigation controller names it. */
	UIViewController *parent = [self parentViewController];
	if ([parent isKindOfClass:[UINavigationController class]] &&
	    [[(UINavigationController *)parent viewControllers] firstObject] == self)
		[parent setTitle:[self title]];
	_UIViewControllerItems *info = objc_getAssociatedObject(self, itemsKey);
	if (info == nil)
		return;
	[info->_navigationItem setTitle:[self title]];
	[info->_tabBarItem setTitle:[self title]];
}

- (UINavigationItem *)navigationItem
{
	_UIViewControllerItems *info = items(self);
	if (info->_navigationItem == nil) {
		info->_navigationItem = [[UINavigationItem alloc] init];
		[info->_navigationItem setTitle:[self title]];
	}
	return info->_navigationItem;
}

- (UITabBarItem *)tabBarItem
{
	_UIViewControllerItems *info = items(self);
	if (info->_tabBarItem == nil)
		info->_tabBarItem = [[UITabBarItem alloc] initWithTitle:[self title] image:nil tag:0];
	return info->_tabBarItem;
}

- (void)setTabBarItem:(UITabBarItem *)item { items(self)->_tabBarItem = item; }
- (NSArray *)toolbarItems { return items(self)->_toolbarItems; }

- (void)setToolbarItems:(NSArray *)toolbarItems
{
	items(self)->_toolbarItems = [toolbarItems copy];
	UINavigationController *navigation = [self navigationController];
	if ([navigation topViewController] == self)
		[[navigation toolbar] setItems:toolbarItems];
}

- (void)setToolbarItems:(NSArray *)toolbarItems animated:(BOOL)animated { [self setToolbarItems:toolbarItems]; }
- (BOOL)hidesBottomBarWhenPushed { return items(self)->_hidesBottomBar; }
- (void)setHidesBottomBarWhenPushed:(BOOL)hides { items(self)->_hidesBottomBar = hides; }

- (id)_ancestorOfClass:(Class)cls
{
	for (UIViewController *controller = [self parentViewController]; controller != nil;
	     controller = [controller parentViewController])
		if ([controller isKindOfClass:cls])
			return controller;
	return nil;
}

- (UITabBarController *)tabBarController { return [self _ancestorOfClass:[UITabBarController class]]; }
- (UISplitViewController *)splitViewController { return [self _ancestorOfClass:[UISplitViewController class]]; }

/* The nearest container that shows controllers its own way handles these
 * (targetViewControllerForAction:); without one the controller is presented. */
- (void)showViewController:(UIViewController *)controller sender:(id)sender
{
	UIViewController *target = [self targetViewControllerForAction:@selector(showViewController:sender:) sender:sender];
	if (target != nil && target != self)
		[target showViewController:controller sender:sender];
	else
		[self presentViewController:controller animated:YES completion:nil];
}

- (void)showDetailViewController:(UIViewController *)controller sender:(id)sender
{
	UIViewController *target = [self targetViewControllerForAction:@selector(showDetailViewController:sender:) sender:sender];
	if (target != nil && target != self)
		[target showDetailViewController:controller sender:sender];
	else
		[self presentViewController:controller animated:YES completion:nil];
}

@end
