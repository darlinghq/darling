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
#import "UIKitBarsPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import <objc/runtime.h>
#import <AppKit/NSAttributedString.h>

/* A UIFoundation constant on macOS; Darling still defines it in AppKit. */

#include <crt_externs.h>
#include <mach-o/loader.h>
/* Not dyld_get_program_sdk_version(), which names an old macOS for every Mac Catalyst program. */
extern uint32_t dyld_get_sdk_version(const struct mach_header *header);

static UIColor *defaultBarColor(void)
{
	return [UIColor colorWithWhite:0.96 alpha:1];
}

/* Whether bar buttons stand on glass: in a program built with the SDK of macOS 26 or later that doesn't ask for the
 * design before it with UIDesignRequiresCompatibility. */
BOOL _UIKitBarsHaveGlass(void)
{
	static BOOL glass;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		glass = dyld_get_sdk_version((const struct mach_header *)_NSGetMachExecuteHeader()) >= 0x1a0000
			&& ![[[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIDesignRequiresCompatibility"] boolValue];
	});
	return glass;
}

/* What holds the views of a bar's row: a touch that hits none of them is the bar's. */
@interface UIKitBarRow : UIView
@end

@implementation UIKitBarRow

- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event
{
	UIView *hit = [super hitTest:point withEvent:event];
	return hit == self ? nil : hit;
}

@end

/* Holds an application's own view in a bar, as high as the row. Such a view finds the row, not the bar's surroundings, when
 * it looks at the views around it to place itself. */
@interface UIKitBarItemHost : UIKitBarRow
- (instancetype)initWithView:(UIView *)view;
- (CGFloat)naturalWidth;
@end

@implementation UIKitBarItemHost {
	UIView *_view;
}

- (instancetype)initWithView:(UIView *)view
{
	if ((self = [super initWithFrame:CGRectMake(0, 0, [view frame].size.width, 44)])) {
		_view = view;
		[self addSubview:view];
		if (![view translatesAutoresizingMaskIntoConstraints]) {
			NSLayoutConstraint *middle = [[view centerYAnchor] constraintEqualToAnchor:[self centerYAnchor]];
			[middle setPriority:999];
			[NSLayoutConstraint activateConstraints:@[
				[[view leadingAnchor] constraintEqualToAnchor:[self leadingAnchor]],
				[[view widthAnchor] constraintLessThanOrEqualToAnchor:[self widthAnchor]], middle]];
		}
	}
	return self;
}

- (CGFloat)naturalWidth
{
	if ([_view superview] != self)
		return 0;
	CGFloat width = [_view translatesAutoresizingMaskIntoConstraints]
		? 0 : [_view systemLayoutSizeFittingSize:UILayoutFittingCompressedSize].width;
	return width > 0 ? width : [_view frame].size.width;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if ([_view superview] != self || ![_view translatesAutoresizingMaskIntoConstraints])
		return;
	CGSize size = [_view frame].size, room = [self bounds].size;
	[_view setFrame:CGRectMake(0, floor((room.height - size.height) / 2), MIN(size.width, room.width), size.height)];
}

@end

@interface UIKitBarGlassView : UIView
- (void)_setMaterialTint:(UIColor *)tint;
@end

@implementation UIKitBarGlassView {
	CALayer *_backdrop;
	UIColor *_materialTint;
}

- (void)_setMaterialTint:(UIColor *)tint
{
	_materialTint = tint;
	UIColor *fallback = _UIKitConfigureBackdrop(&_backdrop, UIKitBackdropBarGlass, [self traitCollection], tint);
	[self setBackgroundColor:fallback];
	if (_backdrop != nil && [_backdrop superlayer] == nil) {
		[_backdrop setDarlingFillsSuperlayerBounds:YES];
		[_backdrop setFrame:[self bounds]];
		[[self layer] insertSublayer:_backdrop atIndex:0];
	}
}

- (void)setBounds:(CGRect)bounds
{
	[super setBounds:bounds];
	[_backdrop setFrame:[self bounds]];
}

- (void)traitCollectionDidChange:(UITraitCollection *)previous
{
	[super traitCollectionDidChange:previous];
	[self _setMaterialTint:_materialTint];
}

@end

/* Puts backgrounds behind a bar's buttons, given in the order they stand in: neighbours share one, while a prominent
 * button has its own, filled with its tint, and so has one that doesn't share.
 * GUESS: the size and the plain look are taken from pictures of macOS 26, not measured. */
NSArray<UIView *> *_UIKitBarGlass(UIView *bar, NSArray<UIBarButtonItem *> *items)
{
	NSMutableArray<UIView *> *made = [NSMutableArray array];
	if (!_UIKitBarsHaveGlass())
		return made;
	UIBarButtonItem *before = nil;
	for (UIBarButtonItem *item in items) {
		UIView *view = [item _view];
		if (view == nil || ![view isDescendantOfView:bar] || [item hidesSharedBackground]
		    || CGRectIsEmpty([view frame])) {
			before = nil;
			continue;
		}
		BOOL alone = [item style] == UIBarButtonItemStyleDone || ![item sharesBackground];
		if ([[view superview] isKindOfClass:[UIKitBarItemHost class]])
			view = [view superview];
		CGRect frame = [bar convertRect:[view bounds] fromView:view];
		frame = CGRectMake(frame.origin.x, floor(CGRectGetMidY(frame) - 18), MAX(frame.size.width, 36), 36);
		if (before != nil && !alone) {
			[[made lastObject] setFrame:CGRectUnion([[made lastObject] frame], frame)];
			continue;
		}
		UIKitBarGlassView *glass = [[UIKitBarGlassView alloc] initWithFrame:frame];
		[glass setUserInteractionEnabled:NO];
		[glass _setMaterialTint:[item style] == UIBarButtonItemStyleDone ? [item tintColor] ?: [bar tintColor] : nil];
		[[glass layer] setCornerRadius:18];
		[bar insertSubview:glass atIndex:0];
		[made addObject:glass];
		before = alone ? nil : item;
	}
	return made;
}

@implementation UINavigationBar {
	NSArray<UIView *> *_glass;
	__weak id<UINavigationBarDelegate> _delegate;
	NSArray<UINavigationItem *> *_items;
	NSArray<UIView *> *_leftViews;
	NSArray<UIView *> *_rightViews;
	NSArray<UIView *> *_centerViews;
	UIView *_titleView;
	UIView *_row;
	UILabel *_promptLabel;
	UILabel *_largeLabel;
	UIView *_searchBar;
	NSMutableArray<UIBarButtonItem *> *_madeItems;
	BOOL _opaqueBar;
	BOOL _largeTitles;
	BOOL _atScrollEdge;
	BOOL _hidesShadow;
	UIColor *_barTint;
	NSDictionary *_titleAttributes;
	UINavigationBarAppearance *_standard;
	UINavigationBarAppearance *_compact;
	UINavigationBarAppearance *_scrollEdge;
	NSArray<UIVisualEffect *> *_backgroundEffects;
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

/* The navigation item's search controller is the search controller code's
 * property; the bar only shows its search bar. */
static id searchControllerOf(UINavigationItem *item)
{
	return [item respondsToSelector:NSSelectorFromString(@"searchController")] ? [item valueForKey:@"searchController"] : nil;
}

/* Large titles follow the mode of the item, or of those below it. */
- (BOOL)_showsLargeTitle
{
	if (!_largeTitles)
		return NO;
	for (UINavigationItem *item in [_items reverseObjectEnumerator]) {
		NSInteger mode = [item largeTitleDisplayMode];
		if (mode != UINavigationItemLargeTitleDisplayModeAutomatic)
			return mode == UINavigationItemLargeTitleDisplayModeAlways;
	}
	return [_items count] > 0;
}

- (CGFloat)_contentHeight
{
	UINavigationItem *top = [self topItem];
	CGFloat height = 44;
	if ([[top prompt] length] > 0)
		height += 30;
	if ([self _showsLargeTitle])
		height += 52;
	if ([searchControllerOf(top) respondsToSelector:@selector(searchBar)])
		height += _UIKitIsIOS() ? 52 : 54;
	return height;
}

/* The view of a bar item, styled as the appearance says. */
- (void)_addItem:(UIBarButtonItem *)item appearance:(UIBarButtonItemAppearance *)appearance to:(NSMutableArray *)views
{
	[item _setOwner:(id<_UIBarItemOwner>)self];
	_UIKitApplyBarItemAppearance(item, self);
	UIView *view = [item _makeView];
	if (view == nil)
		return;
	[item _styleView:view appearance:appearance];
	/* The button does not retain its item. */
	[_madeItems addObject:item];
	[views addObject:[item customView] == view ? [[UIKitBarItemHost alloc] initWithView:view] : view];
}

- (NSArray<UIBarButtonItem *> *)_itemsOfGroups:(NSArray<UIBarButtonItemGroup *> *)groups
{
	NSMutableArray *items = [NSMutableArray array];
	for (UIBarButtonItemGroup *group in groups)
		if (![group isHidden])
			[items addObjectsFromArray:[group barButtonItems]];
	return items;
}

- (UIBarButtonItem *)_backItemFor:(UINavigationItem *)top appearance:(UINavigationBarAppearance *)appearance
{
	UIAction *action = [top backAction];
	UINavigationItem *back = [self backItem];
	NSString *title = [[back backBarButtonItem] title] ?: [back backButtonTitle] ?: [back title] ?: @"Back";
	if ([top backButtonDisplayMode] == UINavigationItemBackButtonDisplayModeGeneric)
		title = @"Back";
	else if ([top backButtonDisplayMode] == UINavigationItemBackButtonDisplayModeMinimal)
		title = @"";
	if (action != nil) {
		if ([[action title] length] > 0)
			title = [action title];
	}
	UIBarButtonItem *item = [[UIBarButtonItem alloc] initWithTitle:[@"\u2039 " stringByAppendingString:title]
	                                                         style:UIBarButtonItemStylePlain
	                                                        target:self action:@selector(_back)];
	if (action != nil)
		[item setPrimaryAction:action];
	return item;
}

- (UILabel *)_labelWithString:(NSString *)string attributed:(NSAttributedString *)attributed font:(UIFont *)font
                   attributes:(NSDictionary *)attributes
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
	[label setText:string];
	[label setFont:attributes[NSFontAttributeName] ?: font];
	[label setTextAlignment:NSTextAlignmentCenter];
	UIColor *color = attributes[NSForegroundColorAttributeName];
	if (color != nil)
		[label setTextColor:color];
	/* Labels draw plain text: an attributed title keeps its first run's
	 * colour and font. */
	if ([attributed length] > 0) {
		[label setText:[attributed string]];
		NSDictionary *first = [attributed attributesAtIndex:0 effectiveRange:NULL];
		if (first[NSForegroundColorAttributeName] != nil)
			[label setTextColor:first[NSForegroundColorAttributeName]];
		if (first[NSFontAttributeName] != nil)
			[label setFont:first[NSFontAttributeName]];
	}
	CGSize size = [label sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)];
	[label setFrame:CGRectMake(0, 0, ceil(size.width), ceil(size.height))];
	return label;
}

/* The menu behind a title: the app's items, and renaming. */
- (UIMenu *)_titleMenu
{
	UINavigationItem *item = [self topItem];
	NSMutableArray<UIMenuElement *> *suggested = [NSMutableArray array];
	id<UINavigationItemRenameDelegate> rename = [item renameDelegate];
	if (rename != nil && (![rename respondsToSelector:@selector(navigationItemShouldBeginRenaming:)]
	                      || [rename navigationItemShouldBeginRenaming:item]))
		[suggested addObject:[UIAction actionWithTitle:@"Rename" image:nil identifier:nil
		                                       handler:^(UIAction *action) { [self _rename:item]; }]];
	if ([item titleMenuProvider] != nil)
		return [item titleMenuProvider](suggested);
	return [suggested count] > 0 ? [UIMenu menuWithTitle:@"" children:suggested] : nil;
}

- (void)_showTitleMenu:(UIButton *)button
{
	UIMenu *menu = [self _titleMenu];
	if (menu != nil)
		_UIKitShowBarMenu(menu, button);
}

/* The new name is typed into an alert. */
- (void)_rename:(UINavigationItem *)item
{
	id<UINavigationItemRenameDelegate> delegate = [item renameDelegate];
	NSString *title = [item title] ?: @"";
	if ([delegate respondsToSelector:@selector(navigationItem:willBeginRenamingWithSuggestedTitle:selectedRange:)]) {
		NSRange selected = NSMakeRange(0, [title length]);
		title = [delegate navigationItem:item willBeginRenamingWithSuggestedTitle:title selectedRange:&selected];
	}
	UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"Rename" message:nil
	                                                        preferredStyle:UIAlertControllerStyleAlert];
	[alert addTextFieldWithConfigurationHandler:^(UITextField *field) { [field setText:title]; }];
	[alert addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
	__weak UIAlertController *weak = alert;
	[alert addAction:[UIAlertAction actionWithTitle:@"Rename" style:UIAlertActionStyleDefault handler:^(UIAlertAction *action) {
		NSString *name = [[[weak textFields] firstObject] text] ?: @"";
		if ([delegate respondsToSelector:@selector(navigationItem:shouldEndRenamingWithTitle:)]
		    && ![delegate navigationItem:item shouldEndRenamingWithTitle:name])
			return;
		[item setTitle:name];
		[delegate navigationItem:item didEndRenamingWithTitle:name];
	}]];
	UIViewController *presenter = [[self window] rootViewController];
	while ([presenter presentedViewController] != nil)
		presenter = [presenter presentedViewController];
	[presenter presentViewController:alert animated:YES completion:nil];
}

- (UIView *)_titleViewFor:(UINavigationItem *)top appearance:(UINavigationBarAppearance *)appearance
{
	if ([top titleView] != nil)
		return [[UIKitBarItemHost alloc] initWithView:[top titleView]];
	if ([self _showsLargeTitle] || ([[top title] length] == 0 && [top attributedTitle] == nil))
		return nil;
	NSDictionary *attributes = _titleAttributes ?: [appearance titleTextAttributes];
	UILabel *title = [self _labelWithString:[top title] attributed:[top attributedTitle]
	                                   font:[UIFont boldSystemFontOfSize:_UIKitHasMacIdiom() ? 13 : 17] attributes:attributes];
	UIView *subtitle = [top subtitleView];
	if (subtitle == nil && ([[top subtitle] length] > 0 || [top attributedSubtitle] != nil))
		subtitle = [self _labelWithString:[top subtitle] attributed:[top attributedSubtitle]
		                             font:[UIFont systemFontOfSize:12] attributes:[appearance subtitleTextAttributes]];
	UIView *view = title;
	if (subtitle != nil) {
		CGSize first = [title frame].size, second = [subtitle frame].size;
		CGFloat width = MAX(first.width, second.width);
		view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, width, first.height + second.height)];
		[title setFrame:CGRectMake(0, 0, width, first.height)];
		[subtitle setFrame:CGRectMake(0, first.height, width, second.height)];
		[view addSubview:title];
		[view addSubview:subtitle];
	}
	if ([top titleMenuProvider] != nil || [top renameDelegate] != nil) {
		UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
		[button setFrame:[view frame]];
		[view setUserInteractionEnabled:NO];
		[button addSubview:view];
		[button addTarget:self action:@selector(_showTitleMenu:) forControlEvents:UIControlEventTouchUpInside];
		view = button;
	}
	return view;
}

/* An application's view leaves the bar with its item, not with what held it. */
static void takeOut(UIView *view)
{
	if ([view isKindOfClass:[UIKitBarItemHost class]])
		[[view subviews] makeObjectsPerformSelector:@selector(removeFromSuperview)];
	[view removeFromSuperview];
}

- (void)_itemsChanged
{
	if (_row == nil) {
		_row = [[UIKitBarRow alloc] initWithFrame:CGRectMake(0, 0, [self bounds].size.width, 44)];
		[self addSubview:_row];
	}
	for (NSArray *views in @[_leftViews ?: @[], _rightViews ?: @[], _centerViews ?: @[]])
		for (UIView *view in views)
			takeOut(view);
	takeOut(_titleView);
	[_promptLabel removeFromSuperview];
	[_largeLabel removeFromSuperview];
	[_searchBar removeFromSuperview];
	_madeItems = [[NSMutableArray alloc] init];
	UINavigationItem *top = [self topItem];
	UINavigationBarAppearance *appearance = [top standardAppearance] ?: _standard;
	NSMutableArray *left = [NSMutableArray array];
	NSMutableArray *right = [NSMutableArray array];
	NSMutableArray *center = [NSMutableArray array];
	UINavigationItem *back = [self backItem];
	if ([top backAction] != nil
	    || (back != nil && ![top hidesBackButton]
	        && ([top leftBarButtonItems] == nil || [top leftItemsSupplementBackButton])))
		[self _addItem:[self _backItemFor:top appearance:appearance] appearance:[appearance backButtonAppearance] to:left];
	for (UIBarButtonItem *item in [[top leftBarButtonItems] ?: @[] arrayByAddingObjectsFromArray:[self _itemsOfGroups:[top leadingItemGroups]]])
		[self _addItem:item appearance:[appearance buttonAppearance] to:left];
	/* Right items run from the right edge: the pinned group first. */
	NSMutableArray<UIBarButtonItem *> *trailing = [NSMutableArray array];
	if ([top additionalOverflowItems] != nil)
		[trailing addObject:[[UIBarButtonItem alloc] initWithImage:[UIImage systemImageNamed:@"ellipsis"]
		                                                      menu:[UIMenu menuWithTitle:@"" children:@[[top additionalOverflowItems]]]]];
	if ([top pinnedTrailingGroup] != nil && ![[top pinnedTrailingGroup] isHidden])
		[trailing addObjectsFromArray:[[[[top pinnedTrailingGroup] barButtonItems] reverseObjectEnumerator] allObjects]];
	[trailing addObjectsFromArray:[[[self _itemsOfGroups:[top trailingItemGroups]] reverseObjectEnumerator] allObjects]];
	[trailing addObjectsFromArray:[top rightBarButtonItems] ?: @[]];
	for (UIBarButtonItem *item in trailing)
		[self _addItem:item appearance:[item style] == UIBarButtonItemStyleDone ? [appearance doneButtonAppearance]
		                                                                        : [appearance buttonAppearance] to:right];
	for (UIBarButtonItem *item in [self _itemsOfGroups:[top centerItemGroups]])
		[self _addItem:item appearance:[appearance buttonAppearance] to:center];
	_leftViews = left;
	_rightViews = right;
	_centerViews = center;
	_titleView = [center count] > 0 ? nil : [self _titleViewFor:top appearance:appearance];
	_promptLabel = [[top prompt] length] > 0 ? [self _labelWithString:[top prompt] attributed:nil
	                                                             font:[UIFont systemFontOfSize:13] attributes:nil] : nil;
	_largeLabel = nil;
	if ([self _showsLargeTitle]) {
		NSDictionary *attributes = [self largeTitleTextAttributes] ?: [appearance largeTitleTextAttributes];
		_largeLabel = [self _labelWithString:[top largeTitle] ?: [top title] attributed:nil
		                                font:[UIFont boldSystemFontOfSize:_UIKitHasMacIdiom() ? 26 : 34] attributes:attributes];
		[_largeLabel setTextAlignment:NSTextAlignmentLeft];
	}
	id search = searchControllerOf(top);
	_searchBar = [search respondsToSelector:@selector(searchBar)] ? [search performSelector:@selector(searchBar)] : nil;
	for (NSArray *views in @[left, right, center])
		for (UIView *view in views)
			[_row addSubview:view];
	if (_titleView != nil)
		[_row addSubview:_titleView];
	for (UIView *view in @[_promptLabel ?: (id)[NSNull null],
	                       _largeLabel ?: (id)[NSNull null], _searchBar ?: (id)[NSNull null]])
		if (view != (id)[NSNull null])
			[self addSubview:view];
	[self _applyColor];
	[self setNeedsLayout];
	[[self superview] setNeedsLayout];
}

- (void)_applyColor
{
	UINavigationBarAppearance *appearance = [[self topItem] standardAppearance] ?: _standard;
	if (_atScrollEdge) {
		appearance = [[self topItem] scrollEdgeAppearance] ?: _scrollEdge;
		if (appearance == nil) {
			[self setBackgroundColor:[UIColor clearColor]];
			return;
		}
	}
	[self setBackgroundColor:[appearance backgroundColor] ?: _barTint ?: defaultBarColor()];
}

/* Without a scroll edge appearance the standard one is used with a
 * transparent background, as the header documents. */
- (void)_setAtScrollEdge:(BOOL)atEdge
{
	if (atEdge == _atScrollEdge)
		return;
	_atScrollEdge = atEdge;
	[self _applyColor];
}

static CGFloat minX(UIView *bar, UIView *view)
{
	return CGRectGetMinX([bar convertRect:[view bounds] fromView:view]);
}

static CGFloat naturalWidth(UIView *view)
{
	return [view isKindOfClass:[UIKitBarItemHost class]] ? [(UIKitBarItemHost *)view naturalWidth] : [view frame].size.width;
}

/* From the top: the prompt, the row of buttons with the title, the large
 * title and the search bar. */
- (void)layoutSubviews
{
	[super layoutSubviews];
	CGRect bounds = [self bounds];
	CGFloat row = 0;
	if (_promptLabel != nil) {
		[_promptLabel setFrame:CGRectMake(0, 8, bounds.size.width, [_promptLabel frame].size.height)];
		row = 30;
	}
	[_row setFrame:CGRectMake(0, row, bounds.size.width, 44)];
	CGFloat left = 8, right = bounds.size.width - 8;
	/* The first right item is the rightmost. */
	for (UIView *view in _rightViews) {
		CGRect frame = [view frame];
		frame.size.width = MIN(naturalWidth(view), MAX(right - left, 0));
		right -= frame.size.width;
		frame.origin = CGPointMake(right, floor((44 - frame.size.height) / 2));
		[view setFrame:frame];
		right -= 8;
	}
	/* A left view that wants more room than there is ends before the right ones. */
	for (UIView *view in _leftViews) {
		CGRect frame = [view frame];
		frame.size.width = MIN(naturalWidth(view), MAX(right - left, 0));
		frame.origin = CGPointMake(left, floor((44 - frame.size.height) / 2));
		[view setFrame:frame];
		left += frame.size.width + 8;
	}
	CGFloat centerWidth = -8;
	for (UIView *view in _centerViews)
		centerWidth += naturalWidth(view) + 8;
	CGFloat x = floor((bounds.size.width - centerWidth) / 2);
	for (UIView *view in _centerViews) {
		CGRect frame = [view frame];
		frame.size.width = naturalWidth(view);
		frame.origin = CGPointMake(x, floor((44 - frame.size.height) / 2));
		[view setFrame:frame];
		x += frame.size.width + 8;
	}
	if (_titleView != nil) {
		CGRect frame = [_titleView frame];
		/* In the middle of the bar if it fits there, else in the room between the buttons, 16 from them; without a button 20
		 * from the edge.  Measured with Mac Catalyst on macOS 27.3; iOS was not measured. */
		CGFloat first = [_leftViews count] > 0 ? left + 8 : 20;
		CGFloat last = [_rightViews count] > 0 ? right - 8 : bounds.size.width - 20;
		CGFloat adjustment = [self titleVerticalPositionAdjustmentForBarMetrics:UIBarMetricsDefault];
		frame.size.width = MIN(naturalWidth(_titleView), MAX(last - first, 0));
		CGFloat middle = floor((bounds.size.width - frame.size.width) / 2);
		frame.origin = CGPointMake(MAX(first, MIN(middle, last - frame.size.width)),
		                           floor((44 - frame.size.height) / 2) + adjustment);
		[_titleView setFrame:frame];
	}
	CGFloat y = row + 44;
	if (_largeLabel != nil) {
		[_largeLabel setFrame:CGRectMake(16, y, MAX(bounds.size.width - 32, 0), 52)];
		y += 52;
	}
	/* On macOS the search bar is as wide as this one, and has its margins inside. */
	if (_UIKitIsIOS())
		[_searchBar setFrame:CGRectMake(8, y, MAX(bounds.size.width - 16, 0), 52)];
	else
		[_searchBar setFrame:CGRectMake(0, y, bounds.size.width, 54)];
	[_glass makeObjectsPerformSelector:@selector(removeFromSuperview)];
	_glass = _UIKitBarGlass(self, [_madeItems sortedArrayUsingComparator:^(UIBarButtonItem *a, UIBarButtonItem *b) {
		CGFloat first = minX(self, [a _view]), second = minX(self, [b _view]);
		/* The title parts the left items from the right ones. */
		return first < second ? NSOrderedAscending : first > second ? NSOrderedDescending : NSOrderedSame;
	}]);
}

- (BOOL)isTranslucent { return !_opaqueBar; }
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; [[self superview] setNeedsLayout]; }
- (BOOL)prefersLargeTitles { return _largeTitles; }
- (void)setPrefersLargeTitles:(BOOL)large { _largeTitles = large; [self _itemsChanged]; }
- (UIColor *)barTintColor { return _barTint; }
- (void)setBarTintColor:(UIColor *)color { _barTint = color; [self _applyColor]; }
- (NSDictionary *)titleTextAttributes { return _titleAttributes; }
- (void)setTitleTextAttributes:(NSDictionary *)attributes { _titleAttributes = [attributes copy]; [self _itemsChanged]; }
- (UINavigationBarAppearance *)standardAppearance { return _standard; }
- (void)setStandardAppearance:(UINavigationBarAppearance *)appearance { _standard = [appearance copy]; [self _itemsChanged]; }
- (UINavigationBarAppearance *)compactAppearance { return _compact; }
- (void)setCompactAppearance:(UINavigationBarAppearance *)appearance { _compact = [appearance copy]; }
- (UINavigationBarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UINavigationBarAppearance *)appearance { _scrollEdge = [appearance copy]; [self _applyColor]; }
/* Private background effects array; stores a copy for round-trip compatibility,
 * backdrop visual effect rendering is not yet modeled. */
- (NSArray<UIVisualEffect *> *)backgroundEffects { return _backgroundEffects; }
- (void)setBackgroundEffects:(NSArray<UIVisualEffect *> *)effects { _backgroundEffects = [effects copy]; }

/* Private shadow-hiding flag queried/set by navigation bar callers;
 * stored for round-trip compatibility, bar shadow rendering is not yet modeled. */
- (BOOL)_hidesShadow { return _hidesShadow; }
- (void)_setHidesShadow:(BOOL)hidesShadow { _hidesShadow = hidesShadow ? YES : NO; }

@end

@implementation UIToolbar {
	NSArray<UIBarButtonItem *> *_items;
	NSMutableArray *_views;
	BOOL _opaqueBar;
	UIColor *_barTint;
	UIToolbarAppearance *_standard;
	UIToolbarAppearance *_scrollEdge;
	BOOL _atScrollEdge;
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
		_UIKitApplyBarItemAppearance(item, self);
		UIView *view = [item _makeView];
		if (view != nil)
			[item _styleView:view appearance:[item style] == UIBarButtonItemStyleDone
			                                  ? [_standard doneButtonAppearance] : [_standard buttonAppearance]];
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
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; [[self superview] setNeedsLayout]; }
- (UIColor *)barTintColor { return _barTint; }

- (void)setBarTintColor:(UIColor *)color
{
	_barTint = color;
	[self _applyColor];
}

- (UIToolbarAppearance *)standardAppearance { return _standard; }

- (void)setStandardAppearance:(UIToolbarAppearance *)appearance
{
	_standard = [appearance copy];
	[self setBarTintColor:_barTint];
}

- (UIToolbarAppearance *)scrollEdgeAppearance { return _scrollEdge; }
- (void)setScrollEdgeAppearance:(UIToolbarAppearance *)appearance { _scrollEdge = [appearance copy]; [self _applyColor]; }

- (void)_applyColor
{
	UIToolbarAppearance *appearance = _standard;
	if (_atScrollEdge) {
		appearance = _scrollEdge;
		if (appearance == nil) {
			[self setBackgroundColor:[UIColor clearColor]];
			return;
		}
	}
	[self setBackgroundColor:[appearance backgroundColor] ?: _barTint ?: defaultBarColor()];
}

- (void)_setAtScrollEdge:(BOOL)atEdge
{
	if (atEdge == _atScrollEdge)
		return;
	_atScrollEdge = atEdge;
	[self _applyColor];
}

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
	BOOL _atScrollEdge;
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
	for (UITabBarItem *item in _items) {
		[item _setOwner:(id<_UIBarItemOwner>)self];
		_UIKitApplyBarItemAppearance(item, self);
	}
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
		UITabBarItemAppearance *appearance = [[item standardAppearance] ?: _standard stackedLayoutAppearance];
		UITabBarItemStateAppearance *state = ![item isEnabled] ? [appearance disabled]
		                                     : selected ? [appearance selected] : [appearance normal];
		UIButton *button = [UIButton buttonWithType:UIButtonTypeCustom];
		[button setTitle:[item title] ?: @"" forState:UIControlStateNormal];
		NSDictionary *own = [item titleTextAttributesForState:selected ? UIControlStateSelected : UIControlStateNormal];
		UIColor *tint = selected ? [self selectedImageTintColor] ?: [self tintColor] : _unselectedTint ?: [UIColor grayColor];
		UIColor *color = own[NSForegroundColorAttributeName] ?: [state titleTextAttributes][NSForegroundColorAttributeName] ?: tint;
		[button setTitleColor:color forState:UIControlStateNormal];
		[button setTintColor:[state iconColor] ?: tint];
		UIImage *image = selected && [item selectedImage] != nil ? [item selectedImage] : [item image];
		if (image != nil)
			[button setImage:image forState:UIControlStateNormal];
		[[button titleLabel] setFont:own[NSFontAttributeName]
		                             ?: [state titleTextAttributes][NSFontAttributeName] ?: [UIFont systemFontOfSize:12]];
		[button setEnabled:[item isEnabled]];
		[button setTag:(NSInteger)i];
		[button addTarget:self action:@selector(_tapped:) forControlEvents:UIControlEventTouchUpInside];
		if ([[item badgeValue] length] > 0) {
			UILabel *badge = [[UILabel alloc] initWithFrame:CGRectZero];
			[badge setText:[item badgeValue]];
			[badge setFont:[UIFont boldSystemFontOfSize:11]];
			[badge setTextAlignment:NSTextAlignmentCenter];
			[badge setTextColor:[state badgeTextAttributes][NSForegroundColorAttributeName] ?: [UIColor whiteColor]];
			[badge setBackgroundColor:[item badgeColor] ?: [state badgeBackgroundColor] ?: [UIColor redColor]];
			CGFloat width = MAX(ceil([badge sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)].width) + 8, 16);
			[badge setFrame:CGRectMake(0, 2, width, 16)];
			[[badge layer] setCornerRadius:8];
			[badge setClipsToBounds:YES];
			[button addSubview:badge];
			/* Placed at the right of the button once it has a width. */
			[badge setTag:-1];
		}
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
	/* The items share the bar, or keep their width and are centered. */
	CGFloat width = floor(bounds.size.width / [_buttons count]);
	CGFloat spacing = 0;
	if ([self itemPositioning] == UITabBarItemPositioningCentered) {
		width = [self itemWidth] > 0 ? [self itemWidth] : MIN(width, 100);
		spacing = [self itemSpacing];
	}
	CGFloat x = floor((bounds.size.width - [_buttons count] * width - ([_buttons count] - 1) * spacing) / 2);
	for (UIButton *button in _buttons) {
		[button setFrame:CGRectMake(x, 0, width, bounds.size.height)];
		for (UIView *badge in [button subviews])
			if ([badge isKindOfClass:[UILabel class]] && [badge tag] == -1)
				[badge setFrame:CGRectMake(width - [badge frame].size.width - 4, 2, [badge frame].size.width, 16)];
		x += width + spacing;
	}
}

- (BOOL)isTranslucent { return !_opaqueBar; }
- (void)setTranslucent:(BOOL)translucent { _opaqueBar = !translucent; [[self superview] setNeedsLayout]; }
- (UIColor *)barTintColor { return _barTint; }

- (void)setBarTintColor:(UIColor *)color
{
	_barTint = color;
	[self _applyColor];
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
- (void)setScrollEdgeAppearance:(UITabBarAppearance *)appearance { _scrollEdge = [appearance copy]; [self _applyColor]; }

- (void)_applyColor
{
	UITabBarAppearance *appearance = _standard;
	if (_atScrollEdge) {
		appearance = _scrollEdge;
		if (appearance == nil) {
			[self setBackgroundColor:[UIColor clearColor]];
			return;
		}
	}
	[self setBackgroundColor:[appearance backgroundColor] ?: _barTint ?: defaultBarColor()];
}

- (void)_setAtScrollEdge:(BOOL)atEdge
{
	if (atEdge == _atScrollEdge)
		return;
	_atScrollEdge = atEdge;
	[self _applyColor];
}

@end
