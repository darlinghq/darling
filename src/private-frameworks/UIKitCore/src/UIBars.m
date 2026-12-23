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
/* UINavigationBar, UIToolbar and UITabBar: rows of views made from items.
 * The views are rebuilt when the items change and placed by layoutSubviews. */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

/* A UIFoundation constant on macOS; Darling still defines it in AppKit. */
FOUNDATION_EXPORT NSString *const NSForegroundColorAttributeName;

static UIColor *defaultBarColor(void)
{
	return [UIColor colorWithWhite:0.96 alpha:1];
}

@implementation UINavigationBar {
	__weak id<UINavigationBarDelegate> _delegate;
	NSArray<UINavigationItem *> *_items;
	NSArray<UIView *> *_leftViews;
	NSArray<UIView *> *_rightViews;
	UIView *_titleView;
	BOOL _opaqueBar;
	BOOL _largeTitles;
	UIColor *_barTint;
	NSDictionary *_titleAttributes;
	UINavigationBarAppearance *_standard;
	UINavigationBarAppearance *_compact;
	UINavigationBarAppearance *_scrollEdge;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_items = @[];
		_standard = [[UINavigationBarAppearance alloc] init];
		[self setBackgroundColor:defaultBarColor()];
	}
	return self;
}

- (id<UINavigationBarDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UINavigationBarDelegate>)delegate { _delegate = delegate; }
- (NSArray *)items { return _items; }
- (UINavigationItem *)topItem { return [_items lastObject]; }
- (UINavigationItem *)backItem { return [_items count] > 1 ? _items[[_items count] - 2] : nil; }

- (void)setItems:(NSArray<UINavigationItem *> *)items
{
	_items = [items copy] ?: @[];
	for (UINavigationItem *item in _items) {
		[item _setOwner:(id<_UIBarItemOwner>)self];
		for (UIBarButtonItem *button in [item leftBarButtonItems])
			[button _setOwner:(id<_UIBarItemOwner>)self];
		for (UIBarButtonItem *button in [item rightBarButtonItems])
			[button _setOwner:(id<_UIBarItemOwner>)self];
	}
	[self _itemsChanged];
}

- (void)setItems:(NSArray *)items animated:(BOOL)animated { [self setItems:items]; }

- (void)pushNavigationItem:(UINavigationItem *)item animated:(BOOL)animated
{
	id<UINavigationBarDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(navigationBar:shouldPushItem:)]
	    && ![delegate navigationBar:self shouldPushItem:item])
		return;
	[self setItems:[_items arrayByAddingObject:item]];
	if ([delegate respondsToSelector:@selector(navigationBar:didPushItem:)])
		[delegate navigationBar:self didPushItem:item];
}

- (UINavigationItem *)popNavigationItemAnimated:(BOOL)animated
{
	UINavigationItem *item = [_items lastObject];
	id<UINavigationBarDelegate> delegate = _delegate;
	if (item == nil || ([delegate respondsToSelector:@selector(navigationBar:shouldPopItem:)]
	                    && ![delegate navigationBar:self shouldPopItem:item]))
		return nil;
	[self setItems:[_items subarrayWithRange:NSMakeRange(0, [_items count] - 1)]];
	if ([delegate respondsToSelector:@selector(navigationBar:didPopItem:)])
		[delegate navigationBar:self didPopItem:item];
	return item;
}

- (void)_back
{
	[self popNavigationItemAnimated:YES];
}

- (void)_itemsChanged
{
	for (UIView *view in _leftViews)
		[view removeFromSuperview];
	for (UIView *view in _rightViews)
		[view removeFromSuperview];
	[_titleView removeFromSuperview];
	UINavigationItem *top = [self topItem];
	NSMutableArray *left = [NSMutableArray array];
	NSMutableArray *right = [NSMutableArray array];
	UINavigationItem *back = [self backItem];
	if (back != nil && ![top hidesBackButton]
	    && ([top leftBarButtonItems] == nil || [top leftItemsSupplementBackButton])) {
		NSString *title = [[back backBarButtonItem] title] ?: [back backButtonTitle] ?: [back title] ?: @"Back";
		UIBarButtonItem *item = [[UIBarButtonItem alloc] initWithTitle:[@"\u2039 " stringByAppendingString:title]
		                                                         style:UIBarButtonItemStylePlain
		                                                        target:self action:@selector(_back)];
		UIView *view = [item _makeView];
		/* The button does not retain its item. */
		[self _retainItem:item];
		[left addObject:view];
	}
	for (UIBarButtonItem *item in [top leftBarButtonItems]) {
		UIView *view = [item _makeView];
		if (view != nil)
			[left addObject:view];
	}
	for (UIBarButtonItem *item in [top rightBarButtonItems]) {
		UIView *view = [item _makeView];
		if (view != nil)
			[right addObject:view];
	}
	_leftViews = left;
	_rightViews = right;
	_titleView = [top titleView];
	if (_titleView == nil && [[top title] length] > 0) {
		UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
		[label setText:[top title]];
		[label setFont:[UIFont boldSystemFontOfSize:17]];
		[label setTextAlignment:NSTextAlignmentCenter];
		NSDictionary *attributes = [[top standardAppearance] ?: _standard titleTextAttributes];
		UIColor *color = _titleAttributes[NSForegroundColorAttributeName] ?: attributes[NSForegroundColorAttributeName];
		if (color != nil)
			[label setTextColor:color];
		CGSize size = [label sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)];
		[label setFrame:CGRectMake(0, 0, ceil(size.width), ceil(size.height))];
		_titleView = label;
	}
	for (UIView *view in left)
		[self addSubview:view];
	for (UIView *view in right)
		[self addSubview:view];
	if (_titleView != nil)
		[self addSubview:_titleView];
	[self _applyColor];
	[self setNeedsLayout];
}

static const void *backItemKey = &backItemKey;

- (void)_retainItem:(UIBarButtonItem *)item
{
	objc_setAssociatedObject(self, backItemKey, item, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (void)_applyColor
{
	UINavigationBarAppearance *appearance = [[self topItem] standardAppearance] ?: _standard;
	[self setBackgroundColor:[appearance backgroundColor] ?: _barTint ?: defaultBarColor()];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGFloat left = 8, right = bounds.size.width - 8;
	for (UIView *view in _leftViews) {
		CGRect frame = [view frame];
		frame.origin = CGPointMake(left, floor((bounds.size.height - frame.size.height) / 2));
		[view setFrame:frame];
		left += frame.size.width + 8;
	}
	/* The first right item is the rightmost. */
	for (UIView *view in _rightViews) {
		CGRect frame = [view frame];
		right -= frame.size.width;
		frame.origin = CGPointMake(right, floor((bounds.size.height - frame.size.height) / 2));
		[view setFrame:frame];
		right -= 8;
	}
	if (_titleView != nil) {
		CGRect frame = [_titleView frame];
		CGFloat margin = MAX(left, bounds.size.width - right);
		frame.size.width = MIN(frame.size.width, MAX(bounds.size.width - 2 * margin, 0));
		frame.origin = CGPointMake(floor((bounds.size.width - frame.size.width) / 2),
		                           floor((bounds.size.height - frame.size.height) / 2));
		[_titleView setFrame:frame];
	}
}

- (BOOL)isTranslucent { return !_opaqueBar; }
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; }
- (BOOL)prefersLargeTitles { return _largeTitles; }
- (void)setPrefersLargeTitles:(BOOL)large { _largeTitles = large; }
- (UIColor *)barTintColor { return _barTint; }
- (void)setBarTintColor:(UIColor *)color { _barTint = color; [self _applyColor]; }
- (NSDictionary *)titleTextAttributes { return _titleAttributes; }
- (void)setTitleTextAttributes:(NSDictionary *)attributes { _titleAttributes = [attributes copy]; [self _itemsChanged]; }
- (UINavigationBarAppearance *)standardAppearance { return _standard; }
- (void)setStandardAppearance:(UINavigationBarAppearance *)appearance { _standard = [appearance copy]; [self _itemsChanged]; }
- (UINavigationBarAppearance *)compactAppearance { return _compact; }
- (void)setCompactAppearance:(UINavigationBarAppearance *)appearance { _compact = [appearance copy]; }
- (UINavigationBarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UINavigationBarAppearance *)appearance { _scrollEdge = [appearance copy]; }

@end

@implementation UIToolbar {
	NSArray<UIBarButtonItem *> *_items;
	NSMutableArray *_views;
	BOOL _opaqueBar;
	UIColor *_barTint;
	UIToolbarAppearance *_standard;
	UIToolbarAppearance *_scrollEdge;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_views = [[NSMutableArray alloc] init];
		_standard = [[UIToolbarAppearance alloc] init];
		[self setBackgroundColor:defaultBarColor()];
	}
	return self;
}

- (NSArray *)items { return _items; }

- (void)setItems:(NSArray<UIBarButtonItem *> *)items
{
	_items = [items copy];
	for (UIBarButtonItem *item in _items)
		[item _setOwner:(id<_UIBarItemOwner>)self];
	[self _itemsChanged];
}

- (void)setItems:(NSArray *)items animated:(BOOL)animated { [self setItems:items]; }

/* _views holds one entry per item, NSNull for spaces. */
- (void)_itemsChanged
{
	for (id view in _views)
		if (view != [NSNull null])
			[view removeFromSuperview];
	[_views removeAllObjects];
	for (UIBarButtonItem *item in _items) {
		UIView *view = [item _makeView];
		[_views addObject:view ?: (id)[NSNull null]];
		if (view != nil)
			[self addSubview:view];
	}
	[self setNeedsLayout];
}

/* Items run from the left; flexible spaces share what is left over. */
- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGFloat used = 16;
	NSUInteger flexible = 0;
	for (NSUInteger i = 0; i < [_items count]; i++) {
		if ([_items[i] _isFlexibleSpace])
			flexible++;
		else if (_views[i] != [NSNull null])
			used += [(UIView *)_views[i] frame].size.width + 8;
		else
			used += MAX([_items[i] _spaceWidth], 0);
	}
	CGFloat share = flexible > 0 ? MAX(bounds.size.width - used, 0) / flexible : 0;
	CGFloat x = 8;
	for (NSUInteger i = 0; i < [_items count]; i++) {
		if ([_items[i] _isFlexibleSpace]) {
			x += share;
		} else if (_views[i] != [NSNull null]) {
			UIView *view = _views[i];
			CGRect frame = [view frame];
			frame.origin = CGPointMake(x, floor((bounds.size.height - frame.size.height) / 2));
			[view setFrame:frame];
			x += frame.size.width + 8;
		} else {
			x += MAX([_items[i] _spaceWidth], 0);
		}
	}
}

- (BOOL)isTranslucent { return !_opaqueBar; }
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; }
- (UIColor *)barTintColor { return _barTint; }

- (void)setBarTintColor:(UIColor *)color
{
	_barTint = color;
	[self setBackgroundColor:[_standard backgroundColor] ?: _barTint ?: defaultBarColor()];
}

- (UIToolbarAppearance *)standardAppearance { return _standard; }

- (void)setStandardAppearance:(UIToolbarAppearance *)appearance
{
	_standard = [appearance copy];
	[self setBarTintColor:_barTint];
}

- (UIToolbarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UIToolbarAppearance *)appearance { _scrollEdge = [appearance copy]; }

@end

@implementation UITabBar {
	__weak id<UITabBarDelegate> _delegate;
	NSArray<UITabBarItem *> *_items;
	NSMutableArray<UIButton *> *_buttons;
	__weak UITabBarItem *_selected;
	BOOL _opaqueBar;
	UIColor *_barTint;
	UIColor *_unselectedTint;
	UITabBarAppearance *_standard;
	UITabBarAppearance *_scrollEdge;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_buttons = [[NSMutableArray alloc] init];
		_standard = [[UITabBarAppearance alloc] init];
		[self setBackgroundColor:defaultBarColor()];
	}
	return self;
}

- (id<UITabBarDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UITabBarDelegate>)delegate { _delegate = delegate; }
- (NSArray *)items { return _items; }

- (void)setItems:(NSArray<UITabBarItem *> *)items
{
	_items = [items copy];
	for (UITabBarItem *item in _items)
		[item _setOwner:(id<_UIBarItemOwner>)self];
	[self _itemsChanged];
}

- (void)setItems:(NSArray *)items animated:(BOOL)animated { [self setItems:items]; }
- (UITabBarItem *)selectedItem { return _selected; }

- (void)setSelectedItem:(UITabBarItem *)item
{
	_selected = item;
	[self _itemsChanged];
}

- (void)_itemsChanged
{
	for (UIButton *button in _buttons)
		[button removeFromSuperview];
	[_buttons removeAllObjects];
	for (NSUInteger i = 0; i < [_items count]; i++) {
		UITabBarItem *item = _items[i];
		BOOL selected = item == _selected;
		UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
		NSString *title = [item title] ?: @"";
		if ([[item badgeValue] length] > 0)
			title = [NSString stringWithFormat:@"%@ (%@)", title, [item badgeValue]];
		[button setTitle:title forState:UIControlStateNormal];
		[button setTitleColor:selected ? [self tintColor] : _unselectedTint ?: [UIColor grayColor]
		             forState:UIControlStateNormal];
		UIImage *image = selected && [item selectedImage] != nil ? [item selectedImage] : [item image];
		if (image != nil)
			[button setImage:image forState:UIControlStateNormal];
		[[button titleLabel] setFont:[UIFont systemFontOfSize:12]];
		[button setEnabled:[item isEnabled]];
		[button setTag:(NSInteger)i];
		[button addTarget:self action:@selector(_tapped:) forControlEvents:UIControlEventTouchUpInside];
		[self addSubview:button];
		[_buttons addObject:button];
	}
	[self setNeedsLayout];
}

- (void)_tapped:(UIButton *)button
{
	UITabBarItem *item = _items[(NSUInteger)[button tag]];
	id<UITabBarDelegate> delegate = _delegate;
	[self setSelectedItem:item];
	if ([delegate respondsToSelector:@selector(tabBar:didSelectItem:)])
		[delegate tabBar:self didSelectItem:item];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	if ([_buttons count] == 0)
		return;
	CGFloat width = floor(bounds.size.width / [_buttons count]);
	for (NSUInteger i = 0; i < [_buttons count]; i++)
		[_buttons[i] setFrame:CGRectMake(i * width, 0, width, bounds.size.height)];
}

- (BOOL)isTranslucent { return !_opaqueBar; }
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; }
- (UIColor *)barTintColor { return _barTint; }

- (void)setBarTintColor:(UIColor *)color
{
	_barTint = color;
	[self setBackgroundColor:[_standard backgroundColor] ?: _barTint ?: defaultBarColor()];
}

- (UIColor *)unselectedItemTintColor { return _unselectedTint; }
- (void)setUnselectedItemTintColor:(UIColor *)color { _unselectedTint = [color copy]; [self _itemsChanged]; }
- (UITabBarAppearance *)standardAppearance { return _standard; }

- (void)setStandardAppearance:(UITabBarAppearance *)appearance
{
	_standard = [appearance copy];
	[self setBarTintColor:_barTint];
}

- (UITabBarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UITabBarAppearance *)appearance { _scrollEdge = [appearance copy]; }

@end
