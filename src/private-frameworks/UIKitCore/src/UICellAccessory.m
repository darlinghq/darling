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
#import "UIKitListsPrivate.h"
#import "UIInputPrivate.h"
#import "UIKitPrivate.h"
#import <QuartzCore/QuartzCore.h>

const CGFloat UICellAccessoryStandardDimension = 24;

/* A tappable accessory: a glyph or view that runs a block. */
@interface _UICellAccessoryControl : UIControl {
@public
	void (^action)(_UICellAccessoryControl *control);
}
@end

@implementation _UICellAccessoryControl

- (void)_run
{
	if (action != nil)
		action(self);
}

@end

static _UICellAccessoryControl *control(UIView *content, void (^action)(_UICellAccessoryControl *))
{
	_UICellAccessoryControl *result = [[_UICellAccessoryControl alloc] initWithFrame:[content bounds]];
	result->action = [action copy];
	[content setUserInteractionEnabled:NO];
	[result addSubview:content];
	[result addTarget:result action:@selector(_run) forControlEvents:UIControlEventTouchUpInside];
	return result;
}

static UILabel *glyph(NSString *text, UIColor *color)
{
	UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(0, 0, 22, 22)];
	[label setText:text];
	[label setTextColor:color];
	[label setTextAlignment:NSTextAlignmentCenter];
	return label;
}

static UILabel *badge(NSString *text, UIColor *color)
{
	UILabel *label = glyph(text, [UIColor whiteColor]);
	[label setBackgroundColor:color];
	[[label layer] setCornerRadius:11];
	[[label layer] setMasksToBounds:YES];
	return label;
}

@implementation UICellAccessory

@synthesize displayedState = _displayedState, hidden = _hidden, reservedLayoutWidth = _reservedLayoutWidth;
@synthesize tintColor = _tintColor;

- (instancetype)init
{
	return [super init];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_displayedState = [coder decodeIntegerForKey:@"displayedState"];
		_hidden = [coder decodeBoolForKey:@"hidden"];
		_reservedLayoutWidth = [coder decodeDoubleForKey:@"reservedLayoutWidth"];
	}
	return self;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_displayedState forKey:@"displayedState"];
	[coder encodeBool:_hidden forKey:@"hidden"];
	[coder encodeDouble:_reservedLayoutWidth forKey:@"reservedLayoutWidth"];
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessory *copy = [[[self class] allocWithZone:zone] init];
	[copy _copyFrom:self];
	return copy;
}

- (void)_copyFrom:(UICellAccessory *)other
{
	_displayedState = other->_displayedState;
	_hidden = other->_hidden;
	_reservedLayoutWidth = other->_reservedLayoutWidth;
	_tintColor = other->_tintColor;
}

- (BOOL)_isDisplayedWhenEditing:(BOOL)editing
{
	if (_hidden)
		return NO;
	return _displayedState == UICellAccessoryDisplayedAlways
		|| (_displayedState == UICellAccessoryDisplayedWhenEditing) == editing;
}

- (UIView *)_viewForCell:(UIView *)cell { return nil; }
- (UICellAccessoryPlacement)placement { return UICellAccessoryPlacementTrailing; }

@end

@implementation UICellAccessoryDisclosureIndicator
- (UIView *)_viewForCell:(UIView *)cell { return glyph(@"\u203a", [self tintColor] ?: [UIColor grayColor]); }
@end

@implementation UICellAccessoryCheckmark
- (UIView *)_viewForCell:(UIView *)cell { return glyph(@"\u2713", [self tintColor] ?: [UIColor blueColor]); }
@end

/* Accessories that run a handler, or the container's default action. */
#define UIKIT_ACTION_ACCESSORY_VIEW(content) \
	__weak UIView *target = cell; \
	__weak typeof(self) weakSelf = self; \
	return control(content, ^(_UICellAccessoryControl *sender) { \
		typeof(self) strong = weakSelf; \
		if ([strong actionHandler] != nil) \
			[strong actionHandler](); \
		else \
			[target _accessoryAction:strong]; \
	});

#define UIKIT_ACTION_COPY \
	- (id)copyWithZone:(NSZone *)zone \
	{ \
		typeof(self) copy = [super copyWithZone:zone]; \
		copy.actionHandler = self.actionHandler; \
		return copy; \
	}

@implementation UICellAccessoryDetail
@synthesize actionHandler = _actionHandler;
UIKIT_ACTION_COPY
- (UIView *)_viewForCell:(UIView *)cell
{
	UIKIT_ACTION_ACCESSORY_VIEW(glyph(@"\u24d8", [self tintColor] ?: [UIColor blueColor]))
}
@end

@implementation UICellAccessoryDelete
@synthesize actionHandler = _actionHandler, backgroundColor = _backgroundColor;

- (instancetype)init
{
	if ((self = [super init]))
		self.displayedState = UICellAccessoryDisplayedWhenEditing;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryDelete *copy = [super copyWithZone:zone];
	copy.actionHandler = _actionHandler;
	copy.backgroundColor = _backgroundColor;
	return copy;
}

- (UICellAccessoryPlacement)placement { return UICellAccessoryPlacementLeading; }

- (UIView *)_viewForCell:(UIView *)cell
{
	UIKIT_ACTION_ACCESSORY_VIEW(badge(@"\u2212", _backgroundColor ?: [UIColor redColor]))
}
@end

@implementation UICellAccessoryInsert
@synthesize actionHandler = _actionHandler, backgroundColor = _backgroundColor;

- (instancetype)init
{
	if ((self = [super init]))
		self.displayedState = UICellAccessoryDisplayedWhenEditing;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryInsert *copy = [super copyWithZone:zone];
	copy.actionHandler = _actionHandler;
	copy.backgroundColor = _backgroundColor;
	return copy;
}

- (UICellAccessoryPlacement)placement { return UICellAccessoryPlacementLeading; }

- (UIView *)_viewForCell:(UIView *)cell
{
	UIKIT_ACTION_ACCESSORY_VIEW(badge(@"+", _backgroundColor ?: [UIColor greenColor]))
}
@end

@implementation UICellAccessoryReorder
@synthesize showsVerticalSeparator = _showsVerticalSeparator;

- (instancetype)init
{
	if ((self = [super init]))
		self.displayedState = UICellAccessoryDisplayedWhenEditing;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryReorder *copy = [super copyWithZone:zone];
	copy.showsVerticalSeparator = _showsVerticalSeparator;
	return copy;
}

/* The drag itself is followed by the collection view (see
 * UICollectionView+Lists.m). */
- (UIView *)_viewForCell:(UIView *)cell
{
	_UICellAccessoryControl *handle = control(glyph(@"\u2261", [self tintColor] ?: [UIColor grayColor]), nil);
	[handle setTag:UIKitReorderHandleTag];
	return handle;
}
@end

@implementation UICellAccessoryMultiselect
@synthesize backgroundColor = _backgroundColor;

- (instancetype)init
{
	if ((self = [super init]))
		self.displayedState = UICellAccessoryDisplayedWhenEditing;
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryMultiselect *copy = [super copyWithZone:zone];
	copy.backgroundColor = _backgroundColor;
	return copy;
}

- (UICellAccessoryPlacement)placement { return UICellAccessoryPlacementLeading; }

- (UIView *)_viewForCell:(UIView *)cell
{
	BOOL selected = [cell respondsToSelector:@selector(isSelected)] && [(id)cell isSelected];
	if (selected)
		return badge(@"\u2713", _backgroundColor ?: [UIColor blueColor]);
	UILabel *circle = glyph(@"", [UIColor grayColor]);
	[[circle layer] setCornerRadius:11];
	[[circle layer] setBorderWidth:1.5];
	[[circle layer] setBorderColor:[[UIColor grayColor] CGColor]];
	return circle;
}
@end

@implementation UICellAccessoryOutlineDisclosure
@synthesize actionHandler = _actionHandler, style = _style;

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryOutlineDisclosure *copy = [super copyWithZone:zone];
	copy.actionHandler = _actionHandler;
	copy.style = _style;
	return copy;
}

- (UIView *)_viewForCell:(UIView *)cell
{
	BOOL expanded = [cell respondsToSelector:@selector(configurationState)]
		&& [[(id)cell configurationState] isExpanded];
	UIKIT_ACTION_ACCESSORY_VIEW(glyph(expanded ? @"\u2304" : @"\u203a", [self tintColor] ?: [UIColor blueColor]))
}
@end

@implementation UICellAccessoryPopUpMenu {
	UIMenu *_menu;
}
@synthesize selectedElementDidChangeHandler = _selectedElementDidChangeHandler;

- (instancetype)initWithMenu:(UIMenu *)menu
{
	if ((self = [super init]))
		_menu = [menu copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_menu = [coder decodeObjectOfClass:[UIMenu class] forKey:@"menu"];
	return self;
}

- (UIMenu *)menu { return _menu; }

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryPopUpMenu *copy = [[[self class] allocWithZone:zone] initWithMenu:_menu];
	[copy _copyFrom:self];
	copy.selectedElementDidChangeHandler = _selectedElementDidChangeHandler;
	return copy;
}

/* The menu is shown as a native pop-up; the title is the selected element's. */
- (UIView *)_viewForCell:(UIView *)cell
{
	NSString *title = [_menu title];
	for (UIMenuElement *each in [_menu children])
		if ([each respondsToSelector:@selector(state)] && [(UIAction *)each state] == UIMenuElementStateOn)
			title = [each title];
	UILabel *label = glyph([(title ?: @"") stringByAppendingString:@" \u25be"], [self tintColor] ?: [UIColor grayColor]);
	CGSize size = [label sizeThatFits:CGSizeZero];
	[label setFrame:CGRectMake(0, 0, size.width, MAX(22, size.height))];
	UIMenu *menu = _menu;
	return control(label, ^(_UICellAccessoryControl *sender) {
		[[[[sender window] windowScene] _hostWindow] popUpMenuItems:_UIKitMenuItems([menu children], sender)
		                          atLocation:[sender convertPoint:CGPointMake(0, [sender bounds].size.height) toView:nil]];
	});
}
@end

@implementation UICellAccessoryLabel {
	NSString *_text;
}
@synthesize font = _font, adjustsFontForContentSizeCategory = _adjustsFontForContentSizeCategory;

- (instancetype)initWithText:(NSString *)text
{
	if ((self = [super init])) {
		_text = [text copy];
		_font = [UIFont systemFontOfSize:17];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_text = [[coder decodeObjectOfClass:[NSString class] forKey:@"text"] copy];
		_font = [UIFont systemFontOfSize:17];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[super encodeWithCoder:coder];
	[coder encodeObject:_text forKey:@"text"];
}

- (NSString *)text { return _text; }

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryLabel *copy = [[[self class] allocWithZone:zone] initWithText:_text];
	[copy _copyFrom:self];
	copy.font = _font;
	copy.adjustsFontForContentSizeCategory = _adjustsFontForContentSizeCategory;
	return copy;
}

- (UIView *)_viewForCell:(UIView *)cell
{
	UILabel *label = glyph(_text, [self tintColor] ?: [UIColor grayColor]);
	[label setFont:_font];
	CGSize size = [label sizeThatFits:CGSizeZero];
	[label setFrame:CGRectMake(0, 0, size.width, MAX(22, size.height))];
	return label;
}
@end

@implementation UICellAccessoryCustomView {
	UIView *_customView;
	UICellAccessoryPlacement _placement;
	UICellAccessoryPosition _position;
}
@synthesize maintainsFixedSize = _maintainsFixedSize;

- (instancetype)initWithCustomView:(UIView *)view placement:(UICellAccessoryPlacement)placement
{
	if ((self = [super init])) {
		_customView = view;
		_placement = placement;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_customView = [coder decodeObjectForKey:@"customView"];
	return self;
}

- (UIView *)customView { return _customView; }
- (UICellAccessoryPlacement)placement { return _placement; }
- (UIView *)_viewForCell:(UIView *)cell { return _customView; }

- (UICellAccessoryPosition)position
{
	if (_position == nil)
		return ^NSUInteger (NSArray *accessories) { return [accessories count]; };
	return _position;
}

- (void)setPosition:(UICellAccessoryPosition)position
{
	_position = [position copy];
}

- (id)copyWithZone:(NSZone *)zone
{
	UICellAccessoryCustomView *copy = [[[self class] allocWithZone:zone] initWithCustomView:_customView placement:_placement];
	[copy _copyFrom:self];
	copy.maintainsFixedSize = _maintainsFixedSize;
	copy.position = _position;
	return copy;
}
@end

static UICellAccessoryPosition positionRelative(Class accessoryClass, NSUInteger after)
{
	return ^NSUInteger (NSArray *accessories) {
		for (NSUInteger i = 0; i < [accessories count]; i++)
			if ([accessories[i] isKindOfClass:accessoryClass])
				return i + after;
		return [accessories count];
	};
}

UICellAccessoryPosition UICellAccessoryPositionBeforeAccessoryOfClass(Class accessoryClass)
{
	return positionRelative(accessoryClass, 0);
}

UICellAccessoryPosition UICellAccessoryPositionAfterAccessoryOfClass(Class accessoryClass)
{
	return positionRelative(accessoryClass, 1);
}

/* Custom views go where their position block says among the system
 * accessories of their edge; layout runs from the outer edge inwards, so the
 * trailing ones are reversed. */
NSArray<NSNumber *> *_UIKitAccessoryOrder(NSArray<UICellAccessory *> *accessories)
{
	NSMutableArray<NSNumber *> *result = [NSMutableArray array];
	for (NSInteger placement = 0; placement < 2; placement++) {
		NSMutableArray<UICellAccessory *> *system = [NSMutableArray array];
		NSMutableArray<UICellAccessoryCustomView *> *custom = [NSMutableArray array];
		for (UICellAccessory *each in accessories) {
			if ([each placement] != placement)
				continue;
			if ([each isKindOfClass:[UICellAccessoryCustomView class]])
				[custom addObject:(UICellAccessoryCustomView *)each];
			else
				[system addObject:each];
		}
		NSMutableArray<UICellAccessory *> *ordered = [system mutableCopy];
		for (UICellAccessoryCustomView *each in custom) {
			NSUInteger index = MIN(each.position(system), [ordered count]);
			[ordered insertObject:each atIndex:index];
		}
		NSEnumerator *walk = placement == UICellAccessoryPlacementLeading ? [ordered objectEnumerator]
		                                                                : [ordered reverseObjectEnumerator];
		for (UICellAccessory *each in walk)
			[result addObject:@([accessories indexOfObjectIdenticalTo:each])];
	}
	return result;
}
