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
/* The tab objects of the tab bar controller.  A controller given tabs builds
 * its view controllers and tab bar items from them. */
#import "UITabSidebarPrivate.h"
#import <objc/runtime.h>

@interface UITab ()
- (void)_setParent:(UITabGroup *)parent;
- (void)_setTabBarController:(UITabBarController *)controller;
- (UITabBarItem *)_tabBarItem;
- (void)_changed;
/* The controller shown when the tab is selected. */
- (UIViewController *)_shownViewController;
@end

@interface UITabBarControllerSidebar (UIKitCoreSidebar)
- (void)_setController:(UITabBarController *)controller;
@end

@interface UITabBarController (UIKitCoreSidebarMode)
- (BOOL)_showsSidebarWhenVisible;
@end

static const void *tabKey = &tabKey, *sidebarViewKey = &sidebarViewKey, *notedTabKey = &notedTabKey;

@implementation UITab {
	NSString *_identifier;
	NSString *_title;
	NSString *_subtitle;
	NSString *_badge;
	UIImage *_image;
	BOOL _disabled;
	BOOL _hidden;
	BOOL _hiddenByDefault;
	BOOL _allowsHiding;
	UITabPlacement _placement;
	id _userInfo;
	__weak UITabGroup *_parent;
	__weak UITabBarController *_controller;
	UIViewController *(^_provider)(UITab *);
	UIViewController *_viewController;
	UITabBarItem *_item;
}

- (instancetype)initWithTitle:(NSString *)title image:(UIImage *)image identifier:(NSString *)identifier
       viewControllerProvider:(UIViewController *(^)(__kindof UITab *))provider
{
	if ((self = [super init])) {
		_title = [title copy];
		_image = image;
		_identifier = [identifier copy];
		_provider = [provider copy];
	}
	return self;
}

- (NSString *)identifier { return _identifier; }
- (BOOL)isEnabled { return !_disabled; }
- (void)setEnabled:(BOOL)enabled { _disabled = !enabled; [self _changed]; }
- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; [self _changed]; }
- (UIImage *)image { return _image; }
- (void)setImage:(UIImage *)image { _image = image; [self _changed]; }
- (NSString *)subtitle { return _subtitle; }
- (void)setSubtitle:(NSString *)subtitle { _subtitle = [subtitle copy]; }
- (NSString *)badgeValue { return _badge; }
- (void)setBadgeValue:(NSString *)value { _badge = [value copy]; [self _changed]; }
- (UITabPlacement)preferredPlacement { return _placement; }
- (void)setPreferredPlacement:(UITabPlacement)placement { _placement = placement; }
- (id)userInfo { return _userInfo; }
- (void)setUserInfo:(id)info { _userInfo = info; }
- (UITabGroup *)parent { return _parent; }
- (void)_setParent:(UITabGroup *)parent { _parent = parent; }
- (UITabBarController *)tabBarController { return _controller ?: [_parent tabBarController]; }
- (void)_setTabBarController:(UITabBarController *)controller { _controller = controller; }
- (UITabGroup *)managingTabGroup { return [_parent managingNavigationController] != nil ? _parent : [_parent managingTabGroup]; }
- (BOOL)isHidden { return _hidden; }
- (void)setHidden:(BOOL)hidden
{
	if (_hidden == hidden)
		return;
	_hidden = hidden;
	[self _changed];
	[[[self tabBarController] _sidebarView] reloadTabs];
}
- (BOOL)isHiddenByDefault { return _hiddenByDefault; }
- (void)setHiddenByDefault:(BOOL)hidden { _hiddenByDefault = hidden; }
- (BOOL)allowsHiding { return _allowsHiding; }
- (void)setAllowsHiding:(BOOL)allows { _allowsHiding = allows; }
- (BOOL)hasVisiblePlacement { return !_hidden && _placement != UITabPlacementSidebarOnly; }

/* Made by the provider on first use. */
- (UIViewController *)viewController
{
	if (_viewController == nil && _provider != nil) {
		_viewController = _provider(self);
		if (_viewController != nil)
			objc_setAssociatedObject(_viewController, tabKey, [NSValue valueWithNonretainedObject:self],
			                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return _viewController;
}

- (UIViewController *)_shownViewController { return [self viewController]; }

- (UITabBarItem *)_tabBarItem
{
	if (_item == nil)
		_item = [[UITabBarItem alloc] initWithTitle:_title image:_image tag:0];
	[_item setTitle:_title];
	[_item setImage:_image];
	[_item setBadgeValue:_badge];
	[_item setEnabled:!_disabled];
	return _item;
}

- (void)_changed
{
	if (_item != nil)
		[self _tabBarItem];
	[[[self tabBarController] _sidebarView] reconfigureTab:self];
}

@end

@implementation UITabGroup {
	NSArray<UITab *> *_children;
	__weak UITab *_selectedChild;
	NSString *_defaultChild;
	NSArray *_displayOrder;
	BOOL _allowsReordering;
	UINavigationController *_navigation;
	NSArray *_actions;
	UITabGroupSidebarAppearance _appearance;
	BOOL _destination;
}

- (instancetype)initWithTitle:(NSString *)title image:(UIImage *)image identifier:(NSString *)identifier
                     children:(NSArray<UITab *> *)children viewControllerProvider:(UIViewController *(^)(__kindof UITab *))provider
{
	if ((self = [super initWithTitle:title image:image identifier:identifier viewControllerProvider:provider]))
		[self setChildren:children];
	return self;
}

- (NSArray<UITab *> *)children { return _children; }

- (void)setChildren:(NSArray<UITab *> *)children
{
	for (UITab *old in _children)
		[old _setParent:nil];
	_children = [children copy];
	for (UITab *child in _children)
		[child _setParent:self];
	[[[self tabBarController] _sidebarView] reloadTabs];
}

- (UITab *)tabForIdentifier:(NSString *)identifier
{
	for (UITab *child in _children) {
		if ([[child identifier] isEqualToString:identifier])
			return child;
		if ([child isKindOfClass:[UITabGroup class]]) {
			UITab *found = [(UITabGroup *)child tabForIdentifier:identifier];
			if (found != nil)
				return found;
		}
	}
	return nil;
}

/* The selected child, else the default one, else the first. */
- (UITab *)selectedChild
{
	return _selectedChild ?: [self tabForIdentifier:_defaultChild] ?: [_children firstObject];
}

- (void)setSelectedChild:(UITab *)child { _selectedChild = child; }
- (UITab *)_explicitSelectedChild { return _selectedChild; }
- (NSString *)defaultChildIdentifier { return _defaultChild; }
- (void)setDefaultChildIdentifier:(NSString *)identifier { _defaultChild = [identifier copy]; }
- (NSArray *)displayOrderIdentifiers { return _displayOrder ?: @[]; }
- (void)setDisplayOrderIdentifiers:(NSArray *)identifiers { _displayOrder = [identifiers copy]; }

- (NSArray<UITab *> *)displayOrder
{
	NSMutableArray *order = [NSMutableArray array];
	for (NSString *identifier in _displayOrder) {
		UITab *tab = [self tabForIdentifier:identifier];
		if (tab != nil)
			[order addObject:tab];
	}
	for (UITab *child in _children)
		if (![order containsObject:child])
			[order addObject:child];
	return order;
}

- (BOOL)allowsReordering { return _allowsReordering; }
- (void)setAllowsReordering:(BOOL)allows { _allowsReordering = allows; }
- (UINavigationController *)managingNavigationController { return _navigation; }
- (void)setManagingNavigationController:(UINavigationController *)navigation { _navigation = navigation; }
- (NSArray *)sidebarActions { return _actions ?: @[]; }
- (void)setSidebarActions:(NSArray *)actions { _actions = [actions copy]; }
- (UITabGroupSidebarAppearance)sidebarAppearance { return _appearance; }
- (void)setSidebarAppearance:(UITabGroupSidebarAppearance)appearance { _appearance = appearance; }
- (BOOL)isSidebarDestination { return _destination; }
- (void)setIsSidebarDestination:(BOOL)destination { _destination = destination; }

/* A group shows its navigation controller, else its selected child. */
- (UIViewController *)_shownViewController
{
	return _navigation ?: [self viewController] ?: [[self selectedChild] _shownViewController];
}

@end

@implementation UISearchTab {
	BOOL _activates;
}

- (instancetype)initWithViewControllerProvider:(UIViewController *(^)(__kindof UITab *))provider
{
	if ((self = [super initWithTitle:@"Search" image:[UIImage systemImageNamed:@"magnifyingglass"]
	                      identifier:@"UISearchTab" viewControllerProvider:provider]))
		[self setPreferredPlacement:UITabPlacementPinned];
	return self;
}

- (BOOL)automaticallyActivatesSearch { return _activates; }
- (void)setAutomaticallyActivatesSearch:(BOOL)activates { _activates = activates; }

@end

@implementation UITabAccessory {
	UIView *_contentView;
}
- (instancetype)initWithContentView:(UIView *)view
{
	if ((self = [super init]))
		_contentView = view;
	return self;
}
- (UIView *)contentView { return _contentView; }
@end

@implementation UITraitTabAccessoryEnvironment
@end

@implementation UIViewController (UITab)
- (UITab *)tab
{
	for (UIViewController *controller = self; controller != nil; controller = [controller parentViewController]) {
		UITab *tab = [objc_getAssociatedObject(controller, tabKey) nonretainedObjectValue];
		if (tab != nil)
			return tab;
	}
	return nil;
}
@end

@implementation UITabSidebarScrollTarget {
	@public
	UITab *_tab;
}
+ (instancetype)targetForHeader { return [[self alloc] init]; }
+ (instancetype)targetForFooter { return [[self alloc] init]; }
+ (instancetype)targetForTab:(UITab *)tab
{
	UITabSidebarScrollTarget *target = [[self alloc] init];
	target->_tab = tab;
	return target;
}
@end

/* The change of the sidebar isn't animated: what the delegate adds runs at once. */
@interface UIKitTabSidebarAnimator : NSObject <UITabBarControllerSidebarAnimating>
- (void)_run;
@end

@implementation UIKitTabSidebarAnimator {
	NSMutableArray *_animations, *_completions;
}
- (instancetype)init
{
	if ((self = [super init])) {
		_animations = [NSMutableArray array];
		_completions = [NSMutableArray array];
	}
	return self;
}
- (void)addAnimations:(void (^)(void))animations
{
	if (animations != nil)
		[_animations addObject:[animations copy]];
}
- (void)addCompletion:(void (^)(void))completion
{
	if (completion != nil)
		[_completions addObject:[completion copy]];
}
- (void)_run
{
	for (void (^block)(void) in _animations)
		block();
	for (void (^block)(void) in _completions)
		block();
}
@end

@interface UITabGroup (UIKitCoreSidebar)
- (UITab *)_explicitSelectedChild;
@end

@implementation UITabBarControllerSidebar {
	__weak id<UITabBarControllerSidebarDelegate> _delegate;
	__weak UITabBarController *_controller;
	BOOL _hidden;
	UITabBarControllerSidebarLayout _layout;
	UIMenu *_overflow;
	id _header;
	id _footer;
	UIView *_bottomBar;
}
- (id<UITabBarControllerSidebarDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UITabBarControllerSidebarDelegate>)delegate { _delegate = delegate; }
- (void)_setController:(UITabBarController *)controller { _controller = controller; }
/* Not hidden by default, also while the mode shows no sidebar (as on macOS 26.7.3). */
- (BOOL)isHidden { return _hidden; }
- (void)setHidden:(BOOL)hidden
{
	if (_hidden == hidden)
		return;
	_hidden = hidden;
	UITabBarController *controller = _controller;
	id<UITabBarControllerSidebarDelegate> delegate = _delegate;
	UIKitTabSidebarAnimator *animator = [[UIKitTabSidebarAnimator alloc] init];
	if ([controller _showsSidebarWhenVisible]
	    && [delegate respondsToSelector:@selector(tabBarController:sidebarVisibilityWillChange:animator:)])
		[delegate tabBarController:controller sidebarVisibilityWillChange:self animator:animator];
	[controller _updateSidebar];
	[animator _run];
}
- (BOOL)_isVisible { return !_hidden; }
- (UITabBarControllerSidebarLayout)preferredLayout { return _layout; }
- (void)setPreferredLayout:(UITabBarControllerSidebarLayout)layout { _layout = layout; }
- (UIMenu *)navigationOverflowItems { return _overflow; }
- (void)setNavigationOverflowItems:(UIMenu *)menu { _overflow = [menu copy]; }
- (id)headerContentConfiguration { return _header; }
- (void)setHeaderContentConfiguration:(id)configuration { _header = [configuration copy]; }
- (id)footerContentConfiguration { return _footer; }
- (void)setFooterContentConfiguration:(id)configuration { _footer = [configuration copy]; }
- (UIView *)bottomBarView { return _bottomBar; }
- (void)setBottomBarView:(UIView *)view
{
	_bottomBar = view;
	[[_controller _sidebarView] setNeedsLayout];
}
- (void)scrollToTarget:(UITabSidebarScrollTarget *)target animated:(BOOL)animated
{
	if (target != nil && target->_tab != nil)
		[[_controller _sidebarView] scrollToTab:target->_tab];
}
- (void)reconfigureItemForTab:(UITab *)tab { [[_controller _sidebarView] reconfigureTab:tab]; }
@end

#define VALUE(getter, setter, type, policy) \
	- (type)getter { return objc_getAssociatedObject(self, sel_getName(@selector(getter))); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, sel_getName(@selector(getter)), value, policy); }
#define NUMBER(getter, setter, type) \
	- (type)getter { return (type)[objc_getAssociatedObject(self, sel_getName(@selector(getter))) integerValue]; } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, sel_getName(@selector(getter)), @((NSInteger)value), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }

@implementation UITabBarController (UITab)

- (instancetype)initWithTabs:(NSArray<UITab *> *)tabs
{
	if ((self = [self initWithNibName:nil bundle:nil]))
		[self setTabs:tabs];
	return self;
}

- (NSArray *)tabs { return objc_getAssociatedObject(self, sel_getName(@selector(tabs))) ?: @[]; }
- (void)setTabs:(NSArray *)tabs { [self setTabs:tabs animated:NO]; }

/* The visible top level tabs give the view controllers, in order.  The
 * providers are all called here. */
- (void)setTabs:(NSArray<UITab *> *)tabs animated:(BOOL)animated
{
	objc_setAssociatedObject(self, sel_getName(@selector(tabs)), tabs, OBJC_ASSOCIATION_COPY_NONATOMIC);
	NSMutableArray *controllers = [NSMutableArray array];
	for (UITab *tab in tabs) {
		[tab _setTabBarController:self];
		if ([tab isHidden])
			continue;
		UIViewController *controller = [tab _shownViewController];
		if (controller == nil)
			continue;
		[controller setTabBarItem:[tab _tabBarItem]];
		objc_setAssociatedObject(controller, tabKey, [NSValue valueWithNonretainedObject:tab],
		                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[controllers addObject:controller];
	}
	[self setViewControllers:controllers animated:animated];
	[self _updateSidebar];
	[[self _sidebarView] reloadTabs];
}

/* The sidebar takes the place of the tab bar where the width is regular.  Measured with the Mac idiom; GUESS: on iOS there is
 * none, although iPads have one. */
- (BOOL)_showsSidebarWhenVisible
{
	return [self mode] == UITabBarControllerModeTabSidebar && [[self tabs] count] > 0 && _UIKitHasMacIdiom()
	    && [[self traitCollection] horizontalSizeClass] != UIUserInterfaceSizeClassCompact;
}

- (UIKitTabSidebarView *)_sidebarView { return objc_getAssociatedObject(self, sidebarViewKey); }

- (void)_updateSidebar
{
	UIKitTabSidebarView *view = [self _sidebarView];
	BOOL shows = [self isViewLoaded] && [self _showsSidebarWhenVisible] && ![[self sidebar] isHidden];
	if (shows == (view != nil))
		return;
	if (shows) {
		view = [[UIKitTabSidebarView alloc] initWithController:self];
		[view setFrame:[view frameInBounds:[[self view] bounds]]];
		objc_setAssociatedObject(self, sidebarViewKey, view, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[[self tabBar] removeFromSuperview];
		[[self view] addSubview:view];
		[view reloadTabs];
	} else {
		[[self view] addSubview:[self tabBar]];
		[view removeFromSuperview];
		objc_setAssociatedObject(self, sidebarViewKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[[self view] setNeedsLayout];
}

// QUIRK: the delegate hears of every change of the selected tab, also of one the program
// makes, and of the first tab when the tabs are set. Not documented. Evidence: observed on
// macOS 26.7.3 (tier 2), probes mac-probes/uikit-tab-sidebar*.m. Test: uikit_tab_sidebar.
- (void)_noteSelectedTab
{
	UITab *previous = objc_getAssociatedObject(self, notedTabKey), *tab = [self selectedTab];
	if (previous == tab)
		return;
	objc_setAssociatedObject(self, notedTabKey, tab, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[[self _sidebarView] updateSelection];
	id<UITabBarControllerDelegate> delegate = [self delegate];
	if (tab != nil && [delegate respondsToSelector:@selector(tabBarController:didSelectTab:previousTab:)])
		[delegate tabBarController:self didSelectTab:tab previousTab:previous];
}

- (void)_userSelectedTab:(UITab *)tab
{
	id<UITabBarControllerDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(tabBarController:shouldSelectTab:)]
	    && ![delegate tabBarController:self shouldSelectTab:tab])
		return;
	[self setSelectedTab:tab];
}

/* In the sidebar a group is a title: selecting it selects one of its children. */
- (UITab *)selectedTab
{
	UITab *tab = [self _selectedRootTab];
	while ([tab isKindOfClass:[UITabGroup class]]) {
		UITab *child = [(UITabGroup *)tab _explicitSelectedChild];
		if (child == nil && [self _sidebarView] != nil)
			child = [(UITabGroup *)tab selectedChild];
		if (child == nil)
			break;
		tab = child;
	}
	return tab;
}

- (UITab *)_selectedRootTab
{
	UIViewController *selected = [self selectedViewController];
	for (UITab *tab in [self tabs])
		if ([objc_getAssociatedObject(selected, tabKey) nonretainedObjectValue] == tab)
			return tab;
	return nil;
}

/* Selecting a child selects the top level tab that holds it. */
- (void)setSelectedTab:(UITab *)tab
{
	UITab *top = tab;
	if ([tab isKindOfClass:[UITabGroup class]])
		[(UITabGroup *)tab setSelectedChild:nil];
	while ([top parent] != nil) {
		[[top parent] setSelectedChild:top];
		top = [top parent];
	}
	UIViewController *controller = [top _shownViewController];
	if (controller != nil && [[self viewControllers] containsObject:controller])
		[self setSelectedViewController:controller];
	[self _noteSelectedTab];
}

- (UITab *)tabForIdentifier:(NSString *)identifier
{
	for (UITab *tab in [self tabs]) {
		if ([[tab identifier] isEqualToString:identifier])
			return tab;
		if ([tab isKindOfClass:[UITabGroup class]]) {
			UITab *found = [(UITabGroup *)tab tabForIdentifier:identifier];
			if (found != nil)
				return found;
		}
	}
	return nil;
}

- (UITabBarControllerMode)mode { return [objc_getAssociatedObject(self, sel_getName(@selector(mode))) integerValue]; }
- (void)setMode:(UITabBarControllerMode)mode
{
	objc_setAssociatedObject(self, sel_getName(@selector(mode)), @((NSInteger)mode), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self _updateSidebar];
}
NUMBER(tabBarMinimizeBehavior, setTabBarMinimizeBehavior, UITabBarMinimizeBehavior)
VALUE(customizationIdentifier, setCustomizationIdentifier, NSString *, OBJC_ASSOCIATION_COPY_NONATOMIC)

- (UITabBarControllerSidebar *)sidebar
{
	UITabBarControllerSidebar *sidebar = objc_getAssociatedObject(self, sel_getName(@selector(sidebar)));
	if (sidebar == nil) {
		sidebar = [[UITabBarControllerSidebar alloc] init];
		[sidebar _setController:self];
		objc_setAssociatedObject(self, sel_getName(@selector(sidebar)), sidebar, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return sidebar;
}

- (NSArray *)compactTabIdentifiers { return objc_getAssociatedObject(self, sel_getName(@selector(compactTabIdentifiers))) ?: @[]; }
- (void)setCompactTabIdentifiers:(NSArray *)identifiers
{
	objc_setAssociatedObject(self, sel_getName(@selector(compactTabIdentifiers)), identifiers, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (BOOL)isTabBarHidden { return [[self tabBar] isHidden]; }
- (void)setTabBarHidden:(BOOL)hidden
{
	[[self tabBar] setHidden:hidden];
	if ([self isViewLoaded])
		[[self view] setNeedsLayout];
}
- (void)setTabBarHidden:(BOOL)hidden animated:(BOOL)animated { [self setTabBarHidden:hidden]; }

- (UITabAccessory *)bottomAccessory { return objc_getAssociatedObject(self, sel_getName(@selector(bottomAccessory))); }
- (void)setBottomAccessory:(UITabAccessory *)accessory
{
	[[[self bottomAccessory] contentView] removeFromSuperview];
	objc_setAssociatedObject(self, sel_getName(@selector(bottomAccessory)), accessory, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if ([self isViewLoaded]) {
		[[self view] addSubview:[accessory contentView]];
		[[self view] setNeedsLayout];
	}
}
- (void)setBottomAccessory:(UITabAccessory *)accessory animated:(BOOL)animated { [self setBottomAccessory:accessory]; }

/* A Mac window has room for every tab, so nothing moves into "More".  Different from
 * macOS 26.7.3, where this limits the number of items (measured up to 600 points wide).  On iOS the bar shows four items and
 * "More" for six or more controllers (documentation of UITabBarController), which is not implemented. */
- (void)_setMaximumNumberOfItems:(NSUInteger)count {}

- (UINavigationController *)moreNavigationController
{
	UINavigationController *more = objc_getAssociatedObject(self, sel_getName(@selector(moreNavigationController)));
	if (more == nil) {
		more = [[UINavigationController alloc] initWithNibName:nil bundle:nil];
		objc_setAssociatedObject(self, sel_getName(@selector(moreNavigationController)), more, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return more;
}

- (NSArray *)customizableViewControllers
{
	return objc_getAssociatedObject(self, sel_getName(@selector(customizableViewControllers))) ?: [self viewControllers];
}
- (void)setCustomizableViewControllers:(NSArray *)controllers
{
	objc_setAssociatedObject(self, sel_getName(@selector(customizableViewControllers)), controllers, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end
