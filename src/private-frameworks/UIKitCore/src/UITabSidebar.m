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
/* The sidebar of a tab bar controller: a list of the tabs, the groups as
 * sections after the single tabs, and the application's view at the bottom.
 * Row sizes, places, fonts and colors are those of macOS 26.7.3 for an
 * application with the Mac idiom (measured, mac-probes/uikit-tab-sidebar*.m). */
#import "UITabSidebarPrivate.h"

static const CGFloat minimumRowHeight = 24, contentInset = 6, rowInset = 10, sectionGap = 10, badgeInset = 6, topInset = 9, symbolColumn = 28;
static const CGFloat edgeInset = 8, bottomInset = 10, width = 212;

@implementation UITabSidebarItemRequest {
	UITab *_tab;
	UIAction *_action;
}
- (instancetype)_initWithTab:(UITab *)tab action:(UIAction *)action
{
	if ((self = [super init])) {
		_tab = tab;
		_action = action;
	}
	return self;
}
- (UITab *)tab { return _tab; }
- (UIAction *)action { return _action; }
@end

@implementation UITabSidebarItem {
	UITab *_tab;
	UIAction *_action;
	UICellConfigurationState *_state;
	id _content;
	id _background;
	NSArray *_accessories;
}

+ (instancetype)itemFromRequest:(UITabSidebarItemRequest *)request
{
	UITabSidebarItem *item = [[self alloc] init];
	item->_tab = [request tab];
	item->_action = [request action];
	item->_state = [[UICellConfigurationState alloc] initWithTraitCollection:[UITraitCollection currentTraitCollection]];
	item->_content = [item defaultContentConfiguration];
	item->_background = [item defaultBackgroundConfiguration];
	return item;
}

- (id)copyWithZone:(NSZone *)zone
{
	UITabSidebarItem *copy = [[[self class] allocWithZone:zone] init];
	copy->_tab = _tab;
	copy->_action = _action;
	copy->_state = [_state copy];
	copy->_content = [_content copy];
	copy->_background = [_background copy];
	copy->_accessories = [_accessories copy];
	return copy;
}

- (UIListContentConfiguration *)defaultContentConfiguration
{
	UIListContentConfiguration *content = [UIListContentConfiguration sidebarCellConfiguration];
	BOOL header = [_tab isKindOfClass:[UITabGroup class]];
	content.text = _action != nil ? [_action title] : [_tab title];
	content.image = _action != nil ? [_action image] : [_tab image];
	content.textProperties.font = [UIFont systemFontOfSize:13];
	content.textProperties.color = header ? [UIColor secondaryLabelColor] : [UIColor labelColor];
	content.imageProperties.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:12
	                                                                                                     weight:UIImageSymbolWeightRegular];
	content.imageToTextPadding = 4;
	content.directionalLayoutMargins = NSDirectionalEdgeInsetsMake(1, 4, 1, 4);
	return content;
}

- (UIBackgroundConfiguration *)defaultBackgroundConfiguration
{
	UIBackgroundConfiguration *background = [UIBackgroundConfiguration listSidebarCellConfiguration];
	background.cornerRadius = 8;
	return background;
}

- (UITab *)tab { return _tab; }
- (UIAction *)action { return _action; }
- (UICellConfigurationState *)configurationState { return _state; }
- (id)contentConfiguration { return _content; }
- (void)setContentConfiguration:(id)configuration { _content = [configuration copy]; }
- (id)backgroundConfiguration { return _background; }
- (void)setBackgroundConfiguration:(id)configuration { _background = [configuration copy]; }
- (NSArray *)accessories { return _accessories ?: @[]; }
- (void)setAccessories:(NSArray *)accessories { _accessories = [accessories copy]; }
@end

/* A row: a tab, a group's title or an action. */
@interface UIKitTabSidebarRow : UIControl
@property (nonatomic, strong) UITab *tab;
@property (nonatomic, strong) UIAction *action;
@end

@implementation UIKitTabSidebarRow {
	UIView *_fill;
	UIView<UIContentView> *_content;
	UILabel *_badge;
	UILabel *_disclosure;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_fill = [[UIView alloc] initWithFrame:[self bounds]];
		[_fill setUserInteractionEnabled:NO];
		[self addSubview:_fill];
	}
	return self;
}

/* The configuration as it is laid out in a row: its horizontal margins are at least the row's, and a symbol image
 * without a reserved size gets the column of the symbols of a sidebar. */
static id<UIContentConfiguration> contentInRow(id<UIContentConfiguration> content)
{
	if (![(id)content isKindOfClass:[UIListContentConfiguration class]])
		return content;
	UIListContentConfiguration *list = [(UIListContentConfiguration *)content copy];
	NSDirectionalEdgeInsets margins = list.directionalLayoutMargins;
	if (list.axesPreservingSuperviewLayoutMargins & UIAxisHorizontal) {
		margins.leading = MAX(margins.leading, contentInset);
		margins.trailing = MAX(margins.trailing, contentInset);
		list.directionalLayoutMargins = margins;
	}
	CGSize reserved = list.imageProperties.reservedLayoutSize;
	if ([list.image isSymbolImage] && (reserved.width == 0 || reserved.width == UIListContentImageStandardDimension)) {
		reserved.width = symbolColumn;
		list.imageProperties.reservedLayoutSize = reserved;
	}
	return list;
}

/* The height the content asks for, and at least that of a plain row. */
- (CGFloat)_heightForWidth:(CGFloat)rowWidth
{
	if (_content == nil)
		return minimumRowHeight;
	CGFloat height;
	if ([_content isKindOfClass:[UIListContentView class]])
		height = [(UIListContentView *)_content _naturalHeightForWidth:rowWidth];
	else
		height = [_content systemLayoutSizeFittingSize:CGSizeMake(rowWidth, 0)
		                 withHorizontalFittingPriority:UILayoutPriorityRequired
		                       verticalFittingPriority:UILayoutPriorityFittingSizeLevel].height;
	return MAX(minimumRowHeight, ceil(height));
}

- (void)_showItem:(UITabSidebarItem *)item expanded:(BOOL)expanded
{
	id<UIContentConfiguration> content = contentInRow([item contentConfiguration]);
	if (_content != nil && [_content respondsToSelector:@selector(supportsConfiguration:)] && [_content supportsConfiguration:content]) {
		[_content setConfiguration:content];
	} else {
		[_content removeFromSuperview];
		_content = [content makeContentView];
		[_content setUserInteractionEnabled:NO];
		if (_content != nil)
			[self insertSubview:_content aboveSubview:_fill];
	}
	[[_fill layer] setCornerRadius:[[item backgroundConfiguration] cornerRadius]];
	NSString *badge = [_tab badgeValue];
	if ([badge length] > 0 && _badge == nil) {
		_badge = [[UILabel alloc] initWithFrame:CGRectZero];
		[_badge setFont:[UIFont systemFontOfSize:13]];
		[_badge setTextColor:[UIColor secondaryLabelColor]];
		[self addSubview:_badge];
	}
	[_badge setText:badge];
	[_badge setHidden:[badge length] == 0];
	if ([_tab isKindOfClass:[UITabGroup class]]) {
		if (_disclosure == nil) {
			_disclosure = [[UILabel alloc] initWithFrame:CGRectZero];
			[_disclosure setFont:[UIFont systemFontOfSize:13]];
			[_disclosure setTextColor:[UIColor secondaryLabelColor]];
			[_disclosure setTextAlignment:NSTextAlignmentCenter];
			[self addSubview:_disclosure];
		}
		[_disclosure setText:expanded ? @"\u2304" : @"\u203a"];
	}
	[self setEnabled:_tab == nil || [_tab isEnabled]];
	[self setAlpha:[self isEnabled] ? 1 : 0.5];
	[self setAccessibilityLabel:_tab != nil ? [_tab title] : [_action title]];
	[self setNeedsLayout];
}

- (void)setSelected:(BOOL)selected
{
	[super setSelected:selected];
	[_fill setBackgroundColor:selected ? [[UIColor labelColor] colorWithAlphaComponent:0.047] : [UIColor clearColor]];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	[_fill setFrame:bounds];
	CGFloat right = bounds.size.width;
	if (_disclosure != nil) {
		right -= 19;
		[_disclosure setFrame:CGRectMake(right, floor((bounds.size.height - 13) / 2), 13, 13)];
	} else if (_badge != nil && ![_badge isHidden]) {
		CGSize size = [_badge sizeThatFits:CGSizeMake(bounds.size.width / 2, 0)];
		right -= size.width + badgeInset;
		[_badge setFrame:CGRectMake(right, (bounds.size.height - size.height) / 2, size.width, size.height)];
	}
	[_content setFrame:CGRectMake(0, 0, right, bounds.size.height)];
}
@end

@implementation UIKitTabSidebarView {
	__weak UITabBarController *_controller;
	UIScrollView *_list;
	UIView *_bottomBar;
	NSMutableArray<UIKitTabSidebarRow *> *_rows;
	NSMutableSet<NSString *> *_collapsed;
	NSArray<UITab *> *_shownTabs;
}

+ (CGFloat)occupiedWidth { return edgeInset + width; }

- (instancetype)initWithController:(UITabBarController *)controller
{
	if ((self = [super initWithFrame:CGRectZero])) {
		_controller = controller;
		_rows = [NSMutableArray array];
		_collapsed = [NSMutableSet set];
		_list = [[UIScrollView alloc] initWithFrame:CGRectZero];
		[_list setAlwaysBounceVertical:NO];
		[self addSubview:_list];
		[self setBackgroundColor:[UIColor secondarySystemBackgroundColor]];
		[[self layer] setCornerRadius:12];
		[[self layer] setMasksToBounds:YES];
	}
	return self;
}

- (CGRect)frameInBounds:(CGRect)bounds
{
	return CGRectMake(edgeInset, edgeInset, width, MAX(bounds.size.height - edgeInset - bottomInset, 0));
}

- (UIKitTabSidebarRow *)_rowForTab:(UITab *)tab action:(UIAction *)action previous:(NSArray *)previous
{
	for (UIKitTabSidebarRow *row in previous)
		if (row.tab == tab && row.action == action)
			return row;
	UIKitTabSidebarRow *row = [[UIKitTabSidebarRow alloc] initWithFrame:CGRectMake(rowInset, 0, width - 2 * rowInset, minimumRowHeight)];
	row.tab = tab;
	row.action = action;
	[row addTarget:self action:@selector(_rowChosen:) forControlEvents:UIControlEventTouchUpInside];
	return row;
}

- (void)_configure:(UIKitTabSidebarRow *)row
{
	UITabBarController *controller = _controller;
	UITabBarControllerSidebar *sidebar = [controller sidebar];
	id<UITabBarControllerSidebarDelegate> delegate = [sidebar delegate];
	UITabSidebarItemRequest *request = [[UITabSidebarItemRequest alloc] _initWithTab:row.tab action:row.action];
	UITabSidebarItem *item = nil;
	if ([delegate respondsToSelector:@selector(tabBarController:sidebar:itemForRequest:)])
		item = [delegate tabBarController:controller sidebar:sidebar itemForRequest:request];
	item = item ?: [UITabSidebarItem itemFromRequest:request];
	if ([delegate respondsToSelector:@selector(tabBarController:sidebar:updateItem:)])
		[delegate tabBarController:controller sidebar:sidebar updateItem:item];
	[row _showItem:item expanded:![_collapsed containsObject:[row.tab identifier] ?: @""]];
	[self setNeedsLayout];
}

- (void)reloadTabs
{
	UITabBarController *controller = _controller;
	NSArray *previous = _rows;
	NSMutableArray *rows = [NSMutableArray array], *tabs = [NSMutableArray array], *groups = [NSMutableArray array];
	for (UITab *tab in [controller tabs]) {
		if ([tab isHidden])
			continue;
		if ([tab isKindOfClass:[UITabGroup class]])
			[groups addObject:tab];
		else
			[rows addObject:[self _rowForTab:tab action:nil previous:previous]];
	}
	for (UITabGroup *group in groups) {
		[rows addObject:[self _rowForTab:group action:nil previous:previous]];
		if ([_collapsed containsObject:[group identifier]])
			continue;
		for (UITab *child in [group displayOrder])
			if (![child isHidden])
				[rows addObject:[self _rowForTab:child action:nil previous:previous]];
		for (UIAction *action in [group sidebarActions])
			[rows addObject:[self _rowForTab:nil action:action previous:previous]];
	}
	for (UIKitTabSidebarRow *row in previous)
		if (![rows containsObject:row])
			[row removeFromSuperview];
	_rows = rows;
	for (UIKitTabSidebarRow *row in rows) {
		if ([row superview] != _list)
			[_list addSubview:row];
		[self _configure:row];
		if (row.tab != nil)
			[tabs addObject:row.tab];
	}
	[self updateSelection];
	[self setNeedsLayout];

	NSArray *old = _shownTabs;
	_shownTabs = tabs;
	UITabBarControllerSidebar *sidebar = [controller sidebar];
	id<UITabBarControllerSidebarDelegate> delegate = [sidebar delegate];
	if ([delegate respondsToSelector:@selector(tabBarController:sidebar:willBeginDisplayingTab:)])
		for (UITab *tab in tabs)
			if (![old containsObject:tab])
				[delegate tabBarController:controller sidebar:sidebar willBeginDisplayingTab:tab];
	if ([delegate respondsToSelector:@selector(tabBarController:sidebar:didEndDisplayingTab:)])
		for (UITab *tab in old)
			if (![tabs containsObject:tab])
				[delegate tabBarController:controller sidebar:sidebar didEndDisplayingTab:tab];
}

- (void)reconfigureTab:(UITab *)tab
{
	for (UIKitTabSidebarRow *row in _rows)
		if (row.tab == tab)
			[self _configure:row];
}

- (void)updateSelection
{
	UITab *selected = [_controller selectedTab];
	for (UIKitTabSidebarRow *row in _rows) {
		BOOL is = row.tab != nil && row.tab == selected;
		if ([row isSelected] != is)
			[row setSelected:is];
	}
}

- (void)scrollToTab:(UITab *)tab
{
	for (UIKitTabSidebarRow *row in _rows)
		if (row.tab == tab)
			[_list scrollRectToVisible:[row frame] animated:NO];
}

- (void)_rowChosen:(UIKitTabSidebarRow *)row
{
	if (row.action != nil) {
		[row.action performWithSender:row target:nil];
	} else if ([row.tab isKindOfClass:[UITabGroup class]]) {
		NSString *identifier = [row.tab identifier] ?: @"";
		if ([_collapsed containsObject:identifier])
			[_collapsed removeObject:identifier];
		else
			[_collapsed addObject:identifier];
		[self reloadTabs];
	} else {
		[_controller _userSelectedTab:row.tab];
	}
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize bounds = [self bounds].size;
	UIView *bottomBar = [[_controller sidebar] bottomBarView];
	if (bottomBar != _bottomBar) {
		if ([_bottomBar superview] == self)
			[_bottomBar removeFromSuperview];
		_bottomBar = bottomBar;
		if (bottomBar != nil)
			[self addSubview:bottomBar];
	}
	CGFloat bottom = 0;
	if (bottomBar != nil) {
		bottom = [bottomBar systemLayoutSizeFittingSize:CGSizeMake(bounds.width, 0)
		                  withHorizontalFittingPriority:UILayoutPriorityRequired
		                        verticalFittingPriority:UILayoutPriorityFittingSizeLevel].height;
		[bottomBar setTranslatesAutoresizingMaskIntoConstraints:YES];
		[bottomBar setFrame:CGRectMake(0, bounds.height - bottom, bounds.width, bottom)];
	}
	[_list setFrame:CGRectMake(0, 0, bounds.width, MAX(bounds.height - bottom, 0))];
	CGFloat y = topInset;
	for (UIKitTabSidebarRow *row in _rows) {
		if ([row.tab isKindOfClass:[UITabGroup class]] && y > topInset)
			y += sectionGap;
		CGFloat height = [row _heightForWidth:bounds.width - 2 * rowInset];
		[row setFrame:CGRectMake(rowInset, y, bounds.width - 2 * rowInset, height)];
		y += height;
	}
	[_list setContentSize:CGSizeMake(bounds.width, y)];
}
@end
