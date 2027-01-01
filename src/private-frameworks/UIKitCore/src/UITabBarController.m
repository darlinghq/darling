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
#import "UIKitBarsPrivate.h"
#import "UITabSidebarPrivate.h"

static const CGFloat tabBarHeight = 49;

@implementation UITabBarController {
	NSArray<UIViewController *> *_controllers;
	UIViewController *_selected;
	UITabBar *_tabBar;
	UILayoutGuide *_contentGuide;
	NSLayoutConstraint *_contentBottom, *_contentLeading;
	__weak id<UITabBarControllerDelegate> _delegate;
}

// QUIRK: the controller loads its view while it is created, so -viewDidLoad of a
// subclass runs inside -initWithNibName:bundle:, before its own -init goes on. Not
// documented. Evidence: black-box observation through the public API on macOS 26.7.3
// (tier 2), probe mac-probes/uikit-tabbar-controller-load.m.
// Test: uikit_tab_bar_controller_load.
- (instancetype)initWithNibName:(NSString *)name bundle:(NSBundle *)bundle
{
	self = [super initWithNibName:name bundle:bundle];
	if (self != nil)
		[self loadViewIfNeeded];
	return self;
}

// QUIRK: the property is read-only in the public interface, but a subclass can put in a
// bar of its own class with -setValue:forKey:, which then takes over the place, the items
// and the delegate of the old one. Same evidence and test as above.
- (void)setTabBar:(UITabBar *)bar
{
	UITabBar *old = _tabBar;
	if (bar == old || bar == nil)
		return;
	_tabBar = bar;
	[bar setDelegate:self];
	if (old == nil)
		return;
	[bar setItems:[old items]];
	[bar setSelectedItem:[_selected tabBarItem]];
	[bar setHidden:[old isHidden]];
	[old setDelegate:nil];
	if ([old superview] != nil) {
		[bar setFrame:[old frame]];
		[[old superview] insertSubview:bar aboveSubview:old];
		[old removeFromSuperview];
	}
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

/* A pushed controller may ask for the tab bar to go while it is shown. */
- (BOOL)_tabBarHidden
{
	if ([[self tabBar] isHidden] || [self _sidebarView] != nil)
		return YES;
	if ([_selected isKindOfClass:[UINavigationController class]]) {
		NSArray *stack = [(UINavigationController *)_selected viewControllers];
		for (NSUInteger i = 1; i < [stack count]; i++)
			if ([stack[i] hidesBottomBarWhenPushed])
				return YES;
	}
	return NO;
}

/* The selected view extends under the tab bar unless the bar is opaque or the
 * controller does not ask for the bottom edge.  Beside a sidebar it gets the rest
 * of the width.  Different from macOS 26.7.3, where the view keeps the whole width
 * and lies under the sidebar. */
- (CGRect)_contentFrameFor:(UIViewController *)controller
{
	CGRect frame = [[self view] bounds];
	if ([self _sidebarView] != nil) {
		frame.origin.x += [UIKitTabSidebarView occupiedWidth];
		frame.size.width = MAX(frame.size.width - [UIKitTabSidebarView occupiedWidth], 0);
	}
	CGFloat bar = [self _tabBarHidden] ? 0 : tabBarHeight;
	CGFloat used = bar + [[[self bottomAccessory] contentView] frame].size.height;
	UIEdgeInsets covered = UIEdgeInsetsZero;
	if (used > 0) {
		if (_UIKitExtendsUnderBar(controller, UIRectEdgeBottom, [[self tabBar] isTranslucent]))
			covered.bottom = used;
		else
			frame.size.height = MAX(frame.size.height - used, 0);
	}
	[controller _setContainerSafeAreaInsets:covered];
	return frame;
}

- (void)_updateScrollEdges
{
	UIViewController *shown = _selected;
	if ([shown isKindOfClass:[UINavigationController class]])
		shown = [(UINavigationController *)shown topViewController];
	UIScrollView *content = [shown _barScrollViewForEdge:NSDirectionalRectEdgeBottom];
	[_tabBar _setAtScrollEdge:content != nil && _UIKitScrolledToEdge(content, YES)];
}

- (void)_show:(UIViewController *)controller
{
	UIViewController *old = _selected;
	if (controller == old)
		return;
	_selected = controller;
	[[self tabBar] setSelectedItem:[controller tabBarItem]];
	if (![self isViewLoaded]) {
		[self _noteSelectedTab];
		return;
	}
	BOOL visible = [[self view] window] != nil;
	if (visible) {
		[old _beginAppearance:NO animated:NO];
		[controller _beginAppearance:YES animated:NO];
	}
	[[old viewIfLoaded] removeFromSuperview];
	if (controller != nil) {
		UIView *view = [controller view];
		[view setFrame:[self _contentFrameFor:controller]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[[self view] insertSubview:view atIndex:0];
	}
	if (visible) {
		[old _endAppearance:NO animated:NO];
		[controller _endAppearance:YES animated:NO];
	}
	[self _noteSelectedTab];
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

// QUIRK: the first controllers make the controller load its view, also when it came from
// an archive and has none yet; an empty list does not. Not documented. Evidence: black-box
// observation on macOS 26.7.3 (tier 2), probe mac-probes/uikit-tabbar-controller-load-trigger.m.
// Test: uikit_tab_bar_controller_load.
- (void)setViewControllers:(NSArray<UIViewController *> *)controllers
{
	[self _setTabControllers:controllers];
	if ([controllers count] > 0)
		[self loadViewIfNeeded];
}

/* Without loading the view: controllers read from an archive wait for it. */
- (void)_setTabControllers:(NSArray<UIViewController *> *)controllers
{
	NSArray *old = _controllers;
	NSUInteger index = [self selectedIndex];
	_controllers = [controllers copy];
	for (UIViewController *controller in old)
		if (![_controllers containsObject:controller]) {
			[controller willMoveToParentViewController:nil];
			[controller removeFromParentViewController];
			[controller _setContainerSafeAreaInsets:UIEdgeInsetsZero];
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
	if ([[self view] backgroundColor] == nil)
		[[self view] setBackgroundColor:[UIColor systemBackgroundColor]];
	[[self view] addSubview:[self tabBar]];
	if ([self bottomAccessory] != nil)
		[[self view] addSubview:[[self bottomAccessory] contentView]];
	if (_selected != nil) {
		UIView *view = [_selected view];
		[view setFrame:[self _contentFrameFor:_selected]];
		[[self view] insertSubview:view atIndex:0];
	}
	[self _updateSidebar];
}

/* The part of the view the tab bar and the sidebar do not cover. */
- (UILayoutGuide *)contentLayoutGuide
{
	if (_contentGuide == nil) {
		UIView *view = [self view];
		_contentGuide = [[UILayoutGuide alloc] init];
		[view addLayoutGuide:_contentGuide];
		_contentBottom = [[_contentGuide bottomAnchor] constraintEqualToAnchor:[view bottomAnchor]
		    constant:[[self tabBar] isHidden] ? 0 : -tabBarHeight];
		_contentLeading = [[_contentGuide leadingAnchor] constraintEqualToAnchor:[view leadingAnchor]
		    constant:[self _sidebarView] != nil ? [UIKitTabSidebarView occupiedWidth] : 0];
		[NSLayoutConstraint activateConstraints:@[
			_contentLeading,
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
	[self _updateSidebar];
	UIKitTabSidebarView *sidebar = [self _sidebarView];
	[sidebar setFrame:[sidebar frameInBounds:bounds]];
	BOOL hidden = [self _tabBarHidden];
	[[self tabBar] setFrame:CGRectMake(0, bounds.size.height - (hidden && ![[self tabBar] isHidden] ? 0 : tabBarHeight),
	                                   bounds.size.width, tabBarHeight)];
	/* The accessory sits on the tab bar, or at the bottom when it is hidden. */
	UIView *accessory = [[self bottomAccessory] contentView];
	CGFloat height = [accessory frame].size.height;
	[accessory setFrame:CGRectMake(0, bounds.size.height - height - (hidden ? 0 : tabBarHeight),
	                               bounds.size.width, height)];
	if ([_selected viewIfLoaded] != nil)
		[[_selected view] setFrame:[self _contentFrameFor:_selected]];
	[_contentBottom setConstant:hidden ? 0 : -tabBarHeight];
	[_contentLeading setConstant:sidebar != nil ? [UIKitTabSidebarView occupiedWidth] : 0];
	[self _updateScrollEdges];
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
		UITab *tab = [controller tab];
		if (tab != nil && [delegate respondsToSelector:@selector(tabBarController:shouldSelectTab:)]
		    && ![delegate tabBarController:self shouldSelectTab:tab]) {
			[tabBar setSelectedItem:[_selected tabBarItem]];
			return;
		}
		[self _show:controller];
		if ([delegate respondsToSelector:@selector(tabBarController:didSelectViewController:)])
			[delegate tabBarController:self didSelectViewController:controller];
		return;
	}
}

@end
