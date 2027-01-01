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
/* Bar items, the navigation item and the bar appearance objects. */
#import "UIKitBarsPrivate.h"

@implementation UIBarItem {
	BOOL _disabled;
	NSString *_title;
	UIImage *_image;
	NSInteger _tag;
	NSMutableDictionary *_attributes;
	__weak id<_UIBarItemOwner> _owner;
}

- (void)_setOwner:(id<_UIBarItemOwner>)owner { _owner = owner; }
- (void)_changed { [_owner _itemsChanged]; }
- (BOOL)isEnabled { return !_disabled; }
- (void)setEnabled:(BOOL)enabled { _disabled = !enabled; [self _changed]; }
- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; [self _changed]; }
- (UIImage *)image { return _image; }
- (void)setImage:(UIImage *)image { _image = image; [self _changed]; }
- (NSInteger)tag { return _tag; }
- (void)setTag:(NSInteger)tag { _tag = tag; }

- (void)setTitleTextAttributes:(NSDictionary *)attributes forState:(NSUInteger)state
{
	if (_attributes == nil)
		_attributes = [[NSMutableDictionary alloc] init];
	[_attributes setValue:[attributes copy] forKey:[@(state) stringValue]];
	[self _changed];
}

- (NSDictionary *)titleTextAttributesForState:(NSUInteger)state
{
	return _attributes[[@(state) stringValue]];
}

@end

@interface UIBarButtonItem ()
- (void)_setButtonGroup:(UIBarButtonItemGroup *)group;
@end

@implementation UIBarButtonItem {
	UIBarButtonItemStyle _style;
	CGFloat _width;
	UIView *_customView;
	SEL _action;
	__weak id _target;
	UIColor *_tintColor;
	NSInteger _systemItem;
	__weak UIView *_shownView;
	__weak UIBarButtonItemGroup *_buttonGroup;
}

- (instancetype)init
{
	if ((self = [super init]))
		_systemItem = -1;
	return self;
}

- (instancetype)initWithImage:(UIImage *)image style:(UIBarButtonItemStyle)style target:(id)target action:(SEL)action
{
	if ((self = [self init])) {
		[self setImage:image];
		_style = style;
		_target = target;
		_action = action;
	}
	return self;
}

- (instancetype)initWithTitle:(NSString *)title style:(UIBarButtonItemStyle)style target:(id)target action:(SEL)action
{
	if ((self = [self init])) {
		[self setTitle:title];
		_style = style;
		_target = target;
		_action = action;
	}
	return self;
}

/* The titles stand in where there is no symbol for a system item. */
- (instancetype)initWithBarButtonSystemItem:(UIBarButtonSystemItem)item target:(id)target action:(SEL)action
{
	static NSString *const titles[] = {
		@"Done", @"Cancel", @"Edit", @"Save", @"+", nil, nil, @"Compose", @"Reply", @"Share",
		@"Organize", @"Bookmarks", @"Search", @"Refresh", @"Stop", @"Camera", @"Delete", @"Play",
		@"Pause", @"Rewind", @"Forward", @"Undo", @"Redo", nil, @"Close", @"Writing Tools",
	};
	if ((self = [self init])) {
		_systemItem = item;
		if (item >= 0 && item <= UIBarButtonSystemItemWritingTools)
			[self setTitle:titles[item]];
		if (item == UIBarButtonSystemItemDone || item == UIBarButtonSystemItemSave)
			_style = UIBarButtonItemStyleDone;
		_target = target;
		_action = action;
	}
	return self;
}

- (instancetype)initWithCustomView:(UIView *)view
{
	if ((self = [self init]))
		_customView = view;
	return self;
}

+ (instancetype)flexibleSpaceItem
{
	return [[self alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemFlexibleSpace target:nil action:NULL];
}

+ (instancetype)fixedSpaceItemOfWidth:(CGFloat)width
{
	UIBarButtonItem *item = [[self alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemFixedSpace
	                                                           target:nil action:NULL];
	[item setWidth:width];
	return item;
}

- (UIBarButtonItemStyle)style { return _style; }
- (void)setStyle:(UIBarButtonItemStyle)style { _style = style; [self _changed]; }
- (CGFloat)width { return _width; }
- (void)setWidth:(CGFloat)width { _width = width; [self _changed]; }
- (UIView *)customView { return _customView; }
- (void)setCustomView:(UIView *)view { _customView = view; [self _changed]; }
- (SEL)action { return _action; }
- (void)setAction:(SEL)action { _action = action; }
- (id)target { return _target; }
- (void)setTarget:(id)target { _target = target; }
- (UIColor *)tintColor { return _tintColor; }
- (void)setTintColor:(UIColor *)color { _tintColor = color; [self _changed]; }

- (BOOL)_isFlexibleSpace { return _systemItem == UIBarButtonSystemItemFlexibleSpace; }
- (CGFloat)_spaceWidth { return _systemItem == UIBarButtonSystemItemFixedSpace ? _width : -1; }
- (UIView *)_view { return _shownView; }
- (NSInteger)_systemItem { return _systemItem; }
- (void)_setSystemItem:(NSInteger)item { _systemItem = item; }

- (void)_fire
{
	[self _activateFromView:_shownView];
}

- (void)_addBadgeTo:(UIView *)view
{
	UIBarButtonItemBadge *badge = [self badge];
	if (badge == nil)
		return;
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	[label setText:[badge stringValue]];
	[label setFont:[badge font] ?: [UIFont boldSystemFontOfSize:11]];
	[label setTextColor:[badge foregroundColor]];
	[label setTextAlignment:NSTextAlignmentCenter];
	[label setBackgroundColor:[badge backgroundColor]];
	/* An indicator badge is a dot. */
	CGFloat height = [[badge stringValue] length] > 0 ? 16 : 8;
	CGFloat width = [[badge stringValue] length] > 0
	                ? MAX(ceil([label sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)].width) + 8, height) : height;
	[label setFrame:CGRectMake([view bounds].size.width - width, 0, width, height)];
	[[label layer] setCornerRadius:height / 2];
	[label setClipsToBounds:YES];
	[view addSubview:label];
}

- (UIView *)_makeView
{
	if ([self _isFlexibleSpace] || _systemItem == UIBarButtonSystemItemFixedSpace || [self isHidden])
		return nil;
	UIView *view = _customView;
	if (view == nil) {
		UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
		CGFloat width = 0;
		UIImage *image = [self image] ?: [self _systemImage];
		if (image != nil) {
			[button setImage:image forState:UIControlStateNormal];
			width = [image size].width + 16;
		} else {
			[button setTitle:[self title] forState:UIControlStateNormal];
			CGFloat size = _UIKitHasMacIdiom() ? 13 : 17;
			if (_style == UIBarButtonItemStyleDone)
				[[button titleLabel] setFont:[UIFont boldSystemFontOfSize:size]];
			else
				[[button titleLabel] setFont:[UIFont systemFontOfSize:size]];
			UILabel *measure = [[UILabel alloc] initWithFrame:CGRectZero];
			[measure setFont:[[button titleLabel] font]];
			[measure setText:[self title]];
			width = ceil([measure sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)].width) + 16;
		}
		/* On glass a button has the color of text, on its tint a prominent one is white. */
		UIColor *color = !_UIKitBarsHaveGlass() ? _tintColor
			: _style == UIBarButtonItemStyleDone ? [UIColor whiteColor] : _tintColor ?: [UIColor labelColor];
		if (color != nil) {
			[button setTintColor:color];
			[button setTitleColor:color forState:UIControlStateNormal];
		}
		[button setEnabled:[self isEnabled]];
		[button addTarget:self action:@selector(_fire) forControlEvents:UIControlEventTouchUpInside];
		[button setSelected:[self isSelected]];
		width = _width > 0 ? _width : MAX(width, 32);
		/* Room for the widest title the item may take. */
		for (NSString *title in [self possibleTitles]) {
			UILabel *measure = [[UILabel alloc] initWithFrame:CGRectZero];
			[measure setFont:[[button titleLabel] font]];
			[measure setText:title];
			width = MAX(width, ceil([measure sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)].width) + 16);
		}
		[button setFrame:CGRectMake(0, 0, width, 32)];
		[self _addBadgeTo:button];
		view = button;
	}
	_shownView = view;
	return view;
}

- (UIBarButtonItemGroup *)buttonGroup { return _buttonGroup; }
- (void)_setButtonGroup:(UIBarButtonItemGroup *)group { _buttonGroup = group; }

@end

@implementation UIBarButtonItemGroup {
	NSArray *_barButtonItems;
	UIBarButtonItem *_representativeItem;
}

- (instancetype)initWithBarButtonItems:(NSArray *)items representativeItem:(UIBarButtonItem *)representative
{
	if ((self = [super init])) {
		_representativeItem = representative;
		[self setBarButtonItems:items];
	}
	return self;
}

- (NSArray *)barButtonItems { return _barButtonItems; }
- (void)setBarButtonItems:(NSArray *)items
{
	for (UIBarButtonItem *item in _barButtonItems)
		if ([item buttonGroup] == self)
			[item _setButtonGroup:nil];
	_barButtonItems = [items copy];
	for (UIBarButtonItem *item in _barButtonItems)
		[item _setButtonGroup:self];
}
- (UIBarButtonItem *)representativeItem { return _representativeItem; }
- (void)setRepresentativeItem:(UIBarButtonItem *)item { _representativeItem = item; }
- (BOOL)isDisplayingRepresentativeItem { return NO; }

@end

@implementation UITabBarItem {
	UIImage *_selectedImage;
	NSString *_badgeValue;
	UIColor *_badgeColor;
}

- (instancetype)initWithTitle:(NSString *)title image:(UIImage *)image tag:(NSInteger)tag
{
	if ((self = [super init])) {
		[self setTitle:title];
		[self setImage:image];
		[self setTag:tag];
	}
	return self;
}

- (instancetype)initWithTitle:(NSString *)title image:(UIImage *)image selectedImage:(UIImage *)selected
{
	if ((self = [self initWithTitle:title image:image tag:0]))
		_selectedImage = selected;
	return self;
}

- (instancetype)initWithTabBarSystemItem:(UITabBarSystemItem)item tag:(NSInteger)tag
{
	static NSString *const titles[] = {
		@"More", @"Favorites", @"Featured", @"Top Rated", @"Recents", @"Contacts", @"History",
		@"Bookmarks", @"Search", @"Downloads", @"Most Recent", @"Most Viewed",
	};
	NSString *title = item >= 0 && item <= UITabBarSystemItemMostViewed ? titles[item] : nil;
	return [self initWithTitle:title image:nil tag:tag];
}

- (UIImage *)selectedImage { return _selectedImage; }
- (void)setSelectedImage:(UIImage *)image { _selectedImage = image; [self _changed]; }
- (NSString *)badgeValue { return _badgeValue; }
- (void)setBadgeValue:(NSString *)value { _badgeValue = [value copy]; [self _changed]; }
- (UIColor *)badgeColor { return _badgeColor; }
- (void)setBadgeColor:(UIColor *)color { _badgeColor = [color copy]; [self _changed]; }

@end

@implementation UINavigationItem {
	NSString *_title;
	NSString *_prompt;
	NSString *_backTitle;
	UIView *_titleView;
	BOOL _hidesBack;
	BOOL _supplements;
	UIBarButtonItem *_back;
	NSArray *_left;
	NSArray *_right;
	UINavigationItemLargeTitleDisplayMode _largeMode;
	UINavigationBarAppearance *_standard;
	UINavigationBarAppearance *_compact;
	UINavigationBarAppearance *_scrollEdge;
	__weak id<_UIBarItemOwner> _owner;
}

- (instancetype)initWithTitle:(NSString *)title
{
	if ((self = [super init]))
		_title = [title copy];
	return self;
}

- (void)_setOwner:(id<_UIBarItemOwner>)owner { _owner = owner; }
- (void)_changed { [_owner _itemsChanged]; }
- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; [self _changed]; }
- (NSString *)prompt { return _prompt; }
- (void)setPrompt:(NSString *)prompt { _prompt = [prompt copy]; [self _changed]; }
- (UIView *)titleView { return _titleView; }
- (void)setTitleView:(UIView *)view { _titleView = view; [self _changed]; }
- (BOOL)hidesBackButton { return _hidesBack; }
- (void)setHidesBackButton:(BOOL)hides { _hidesBack = hides; [self _changed]; }
- (void)setHidesBackButton:(BOOL)hides animated:(BOOL)animated { [self setHidesBackButton:hides]; }
- (BOOL)leftItemsSupplementBackButton { return _supplements; }
- (void)setLeftItemsSupplementBackButton:(BOOL)supplements { _supplements = supplements; [self _changed]; }
- (UIBarButtonItem *)backBarButtonItem { return _back; }
- (void)setBackBarButtonItem:(UIBarButtonItem *)item { _back = item; [self _changed]; }
- (NSString *)backButtonTitle { return _backTitle; }
- (void)setBackButtonTitle:(NSString *)title { _backTitle = [title copy]; [self _changed]; }
- (NSArray *)leftBarButtonItems { return _left; }
- (NSArray *)rightBarButtonItems { return _right; }

- (NSArray *)_adopt:(NSArray<UIBarButtonItem *> *)items
{
	for (UIBarButtonItem *item in items)
		[item _setOwner:_owner];
	return [items copy];
}

- (void)setLeftBarButtonItems:(NSArray *)items { _left = [self _adopt:items]; [self _changed]; }
- (void)setRightBarButtonItems:(NSArray *)items { _right = [self _adopt:items]; [self _changed]; }
- (void)setLeftBarButtonItems:(NSArray *)items animated:(BOOL)animated { [self setLeftBarButtonItems:items]; }
- (void)setRightBarButtonItems:(NSArray *)items animated:(BOOL)animated { [self setRightBarButtonItems:items]; }
- (UIBarButtonItem *)leftBarButtonItem { return [_left firstObject]; }
- (UIBarButtonItem *)rightBarButtonItem { return [_right firstObject]; }
- (void)setLeftBarButtonItem:(UIBarButtonItem *)item { [self setLeftBarButtonItems:item != nil ? @[item] : nil]; }
- (void)setRightBarButtonItem:(UIBarButtonItem *)item { [self setRightBarButtonItems:item != nil ? @[item] : nil]; }
- (void)setLeftBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated { [self setLeftBarButtonItem:item]; }
- (void)setRightBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated { [self setRightBarButtonItem:item]; }
- (UINavigationItemLargeTitleDisplayMode)largeTitleDisplayMode { return _largeMode; }
- (void)setLargeTitleDisplayMode:(UINavigationItemLargeTitleDisplayMode)mode { _largeMode = mode; }
- (UINavigationBarAppearance *)standardAppearance { return _standard; }
- (void)setStandardAppearance:(UINavigationBarAppearance *)appearance { _standard = [appearance copy]; [self _changed]; }
- (UINavigationBarAppearance *)compactAppearance { return _compact; }
- (void)setCompactAppearance:(UINavigationBarAppearance *)appearance { _compact = [appearance copy]; }
- (UINavigationBarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UINavigationBarAppearance *)appearance { _scrollEdge = [appearance copy]; }

@end
