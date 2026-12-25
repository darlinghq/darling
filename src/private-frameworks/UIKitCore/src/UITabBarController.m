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
#import "UIKitPrivate.h"

static const CGFloat tabBarHeight = 49;

@implementation UITabBarController {
	NSArray<UIViewController *> *_controllers;
	UIViewController *_selected;
	UITabBar *_tabBar;
	UILayoutGuide *_contentGuide;
	NSLayoutConstraint *_contentBottom;
	__weak id<UITabBarControllerDelegate> _delegate;
}

- (UITabBar *)tabBar
{
	if (_tabBar == nil) {
		_tabBar = [[UITabBar alloc] initWithFrame:CGRectZero];
		[_tabBar setDelegate:self];
	}
	return _tabBar;
}

- (id<UITabBarControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UITabBarControllerDelegate>)delegate { _delegate = delegate; }
- (NSArray *)viewControllers { return _controllers; }
- (UIViewController *)selectedViewController { return _selected; }

- (NSUInteger)selectedIndex
{
	return _selected != nil ? [_controllers indexOfObjectIdenticalTo:_selected] : NSNotFound;
}

- (CGRect)_contentFrame
{
	CGRect frame = [[self view] bounds];
	CGFloat used = [[self tabBar] isHidden] ? 0 : tabBarHeight;
	used += [[[self bottomAccessory] contentView] frame].size.height;
	frame.size.height = MAX(frame.size.height - used, 0);
	return frame;
}

- (void)_show:(UIViewController *)controller
{
	UIViewController *old = _selected;
	if (controller == old)
		return;
	_selected = controller;
	[[self tabBar] setSelectedItem:[controller tabBarItem]];
	if (![self isViewLoaded])
		return;
	BOOL visible = [[self view] window] != nil;
	if (visible) {
		[old _beginAppearance:NO animated:NO];
		[controller _beginAppearance:YES animated:NO];
	}
	[[old viewIfLoaded] removeFromSuperview];
	if (controller != nil) {
		UIView *view = [controller view];
		[view setFrame:[self _contentFrame]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[[self view] insertSubview:view atIndex:0];
	}
	if (visible) {
		[old _endAppearance:NO animated:NO];
		[controller _endAppearance:YES animated:NO];
	}
}

- (void)setSelectedViewController:(UIViewController *)controller
{
	if ([_controllers indexOfObjectIdenticalTo:controller] != NSNotFound)
		[self _show:controller];
}

- (void)setSelectedIndex:(NSUInteger)index
{
	if (index < [_controllers count])
		[self _show:_controllers[index]];
}

- (void)setViewControllers:(NSArray<UIViewController *> *)controllers
{
	NSArray *old = _controllers;
	NSUInteger index = [self selectedIndex];
	_controllers = [controllers copy];
	for (UIViewController *controller in old)
		if (![_controllers containsObject:controller]) {
			[controller willMoveToParentViewController:nil];
			[controller removeFromParentViewController];
		}
	NSMutableArray *tabs = [NSMutableArray array];
	for (UIViewController *controller in _controllers) {
		if (![old containsObject:controller]) {
			[self addChildViewController:controller];
			[controller didMoveToParentViewController:self];
		}
		[tabs addObject:[controller tabBarItem]];
	}
	[[self tabBar] setItems:tabs];
	if (_selected == nil || ![_controllers containsObject:_selected]) {
		NSUInteger next = index < [_controllers count] ? index : 0;
		[self _show:next < [_controllers count] ? _controllers[next] : nil];
	} else {
		[[self tabBar] setSelectedItem:[_selected tabBarItem]];
	}
}

- (void)setViewControllers:(NSArray *)controllers animated:(BOOL)animated
{
	[self setViewControllers:controllers];
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	[[self view] addSubview:[self tabBar]];
	if ([self bottomAccessory] != nil)
		[[self view] addSubview:[[self bottomAccessory] contentView]];
	if (_selected != nil) {
		UIView *view = [_selected view];
		[view setFrame:[self _contentFrame]];
		[[self view] insertSubview:view atIndex:0];
	}
}

/* The part of the view the tab bar does not cover. */
- (UILayoutGuide *)contentLayoutGuide
{
	if (_contentGuide == nil) {
		UIView *view = [self view];
		_contentGuide = [[UILayoutGuide alloc] init];
		[view addLayoutGuide:_contentGuide];
		_contentBottom = [[_contentGuide bottomAnchor] constraintEqualToAnchor:[view bottomAnchor]
		    constant:[[self tabBar] isHidden] ? 0 : -tabBarHeight];
		[NSLayoutConstraint activateConstraints:@[
			[[_contentGuide leadingAnchor] constraintEqualToAnchor:[view leadingAnchor]],
			[[_contentGuide trailingAnchor] constraintEqualToAnchor:[view trailingAnchor]],
			[[_contentGuide topAnchor] constraintEqualToAnchor:[view topAnchor]],
			_contentBottom,
		]];
	}
	return _contentGuide;
}

- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	CGRect bounds = [[self view] bounds];
	[[self tabBar] setFrame:CGRectMake(0, bounds.size.height - tabBarHeight, bounds.size.width, tabBarHeight)];
	/* The accessory sits on the tab bar, or at the bottom when it is hidden. */
	UIView *accessory = [[self bottomAccessory] contentView];
	CGFloat height = [accessory frame].size.height;
	[accessory setFrame:CGRectMake(0, bounds.size.height - height - ([[self tabBar] isHidden] ? 0 : tabBarHeight),
	                               bounds.size.width, height)];
	[[_selected viewIfLoaded] setFrame:[self _contentFrame]];
	[_contentBottom setConstant:[[self tabBar] isHidden] ? 0 : -tabBarHeight];
}

- (void)tabBar:(UITabBar *)tabBar didSelectItem:(UITabBarItem *)item
{
	id<UITabBarControllerDelegate> delegate = _delegate;
	for (UIViewController *controller in _controllers) {
		if ([controller tabBarItem] != item)
			continue;
		if ([delegate respondsToSelector:@selector(tabBarController:shouldSelectViewController:)]
		    && ![delegate tabBarController:self shouldSelectViewController:controller]) {
			[tabBar setSelectedItem:[_selected tabBarItem]];
			return;
		}
		UITab *tab = [controller tab], *previous = [self selectedTab];
		if (tab != nil && [delegate respondsToSelector:@selector(tabBarController:shouldSelectTab:)]
		    && ![delegate tabBarController:self shouldSelectTab:tab]) {
			[tabBar setSelectedItem:[_selected tabBarItem]];
			return;
		}
		[self _show:controller];
		if (tab != nil && [delegate respondsToSelector:@selector(tabBarController:didSelectTab:previousTab:)])
			[delegate tabBarController:self didSelectTab:tab previousTab:previous];
		if ([delegate respondsToSelector:@selector(tabBarController:didSelectViewController:)])
			[delegate tabBarController:self didSelectViewController:controller];
		return;
	}
}

@end
