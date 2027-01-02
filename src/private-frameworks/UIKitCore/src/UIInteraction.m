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

/*
 * View interactions: the registry, pointer (hover) regions and context menus.
 */

#import "UIInputPrivate.h"
#import "UIGestureRecognizerPrivate.h"
#import <objc/runtime.h>

static const void *const kInteractionsKey = &kInteractionsKey;

@implementation UIView (UIViewInteractions)

- (NSArray<id<UIInteraction>> *)interactions
{
	return [objc_getAssociatedObject(self, kInteractionsKey) copy] ?: @[];
}

- (void)setInteractions:(NSArray<id<UIInteraction>> *)interactions
{
	for (id<UIInteraction> each in [self interactions])
		[self removeInteraction:each];
	for (id<UIInteraction> each in interactions)
		[self addInteraction:each];
}

- (void)addInteraction:(id<UIInteraction>)interaction
{
	if (interaction == nil || [interaction view] == self)
		return;
	[[interaction view] removeInteraction:interaction];
	NSMutableArray *list = objc_getAssociatedObject(self, kInteractionsKey);
	if (list == nil) {
		list = [NSMutableArray array];
		objc_setAssociatedObject(self, kInteractionsKey, list, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[interaction willMoveToView:self];
	[list addObject:interaction];
	[interaction didMoveToView:self];
}

- (void)removeInteraction:(id<UIInteraction>)interaction
{
	NSMutableArray *list = objc_getAssociatedObject(self, kInteractionsKey);
	if (![list containsObject:interaction])
		return;
	id<UIInteraction> retained = interaction;
	[retained willMoveToView:nil];
	[list removeObjectIdenticalTo:retained];
	[retained didMoveToView:nil];
}

@end

#pragma mark - Pointer

@implementation UIPointerRegion {
	CGRect _rect;
	id<NSObject> _identifier;
}

+ (instancetype)regionWithRect:(CGRect)rect identifier:(id<NSObject>)identifier
{
	UIPointerRegion *region = [[self alloc] init];
	region->_rect = rect;
	region->_identifier = identifier;
	return region;
}

- (CGRect)rect { return _rect; }
- (id<NSObject>)identifier { return _identifier; }

- (id)copyWithZone:(NSZone *)zone
{
	UIPointerRegion *copy = [[self class] regionWithRect:_rect identifier:_identifier];
	[copy setLatchingAxes:[self latchingAxes]];
	return copy;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UIPointerRegion class]])
		return NO;
	UIPointerRegion *other = object;
	return CGRectEqualToRect(_rect, other->_rect) && (_identifier == other->_identifier || [_identifier isEqual:other->_identifier]);
}

- (NSUInteger)hash { return [_identifier hash]; }

@end

@implementation UIPointerRegionRequest {
@public
	CGPoint _location;
	UIKeyModifierFlags _modifiers;
}
- (CGPoint)location { return _location; }
- (UIKeyModifierFlags)modifiers { return _modifiers; }
@end

@implementation UIPointerStyle
+ (instancetype)hiddenPointerStyle { return [[self alloc] init]; }
+ (instancetype)systemPointerStyle { return [[self alloc] init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

/* Follows the pointer and asks the delegate for regions and styles.  On a Mac
 * the pointer keeps its native shape, so the style is only requested. */
@implementation UIPointerInteraction {
	__weak UIView *_view;
	__weak id<UIPointerInteractionDelegate> _delegate;
	UIHoverGestureRecognizer *_hover;
}

- (instancetype)initWithDelegate:(id<UIPointerInteractionDelegate>)delegate
{
	if ((self = [super init])) {
		_delegate = delegate;
		_hover = [[UIHoverGestureRecognizer alloc] initWithTarget:self action:@selector(_hovered:)];
	}
	return self;
}

- (instancetype)init { return [self initWithDelegate:nil]; }
- (id<UIPointerInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isEnabled { return [_hover isEnabled]; }
- (void)setEnabled:(BOOL)enabled { [_hover setEnabled:enabled]; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view { [_view removeGestureRecognizer:_hover]; }

- (void)didMoveToView:(UIView *)view
{
	_view = view;
	[view addGestureRecognizer:_hover];
}

- (void)invalidate {}

- (void)_hovered:(UIHoverGestureRecognizer *)hover
{
	UIView *view = _view;
	id<UIPointerInteractionDelegate> delegate = _delegate;
	if (view == nil || [hover state] == UIGestureRecognizerStateEnded)
		return;
	UIPointerRegion *region = [UIPointerRegion regionWithRect:[view bounds] identifier:nil];
	if ([delegate respondsToSelector:@selector(pointerInteraction:regionForRequest:defaultRegion:)]) {
		UIPointerRegionRequest *request = [[UIPointerRegionRequest alloc] init];
		request->_location = [hover locationInView:view];
		request->_modifiers = [hover modifierFlags];
		region = [delegate pointerInteraction:self regionForRequest:request defaultRegion:region];
	}
	if (region != nil && [delegate respondsToSelector:@selector(pointerInteraction:styleForRegion:)])
		(void)[delegate pointerInteraction:self styleForRegion:region];
}

@end

#pragma mark - Context menus

@implementation UIContextMenuConfiguration {
@public
	id<NSCopying> _identifier;
	UIContextMenuActionProvider _actionProvider;
}

+ (instancetype)configurationWithIdentifier:(id<NSCopying>)identifier
                            previewProvider:(UIContextMenuContentPreviewProvider)previewProvider
                             actionProvider:(UIContextMenuActionProvider)actionProvider
{
	UIContextMenuConfiguration *configuration = [[self alloc] init];
	configuration->_identifier = [identifier copyWithZone:NULL] ?: [NSUUID UUID];
	/* A Mac context menu shows no preview. */
	configuration->_actionProvider = [actionProvider copy];
	return configuration;
}

- (id<NSCopying>)identifier { return _identifier; }

@end

@implementation UIContextMenuInteraction {
@public
	__weak UIView *_view;
	__weak id<UIContextMenuInteractionDelegate> _delegate;
	CGPoint _windowLocation;
}

- (instancetype)initWithDelegate:(id<UIContextMenuInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UIContextMenuInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }
- (void)dismissMenu {}

- (CGPoint)locationInView:(UIView *)view
{
	return view != nil ? [view convertPoint:_windowLocation fromView:[_view window]] : _windowLocation;
}

@end

/* Shows the menu an interaction offers: at the location, or for a control where it attaches its menu. */
static BOOL presentMenu(UIContextMenuInteraction *interaction, UIView *view, UIMHHostWindow *host, CGPoint location,
                        UIControl *control)
{
	id<UIContextMenuInteractionDelegate> delegate = interaction->_delegate;
	interaction->_windowLocation = location;
	UIContextMenuConfiguration *configuration = [delegate contextMenuInteraction:interaction
		configurationForMenuAtLocation:[interaction locationInView:view]];
	if (configuration == nil || configuration->_actionProvider == nil)
		return NO;
	UIMenu *menu = configuration->_actionProvider(@[]);
	if (menu == nil)
		return NO;
	if (control != nil)
		location = [control convertPoint:[control menuAttachmentPointForConfiguration:configuration] toView:nil];
	if ([delegate respondsToSelector:@selector(contextMenuInteraction:willDisplayMenuForConfiguration:animator:)])
		[delegate contextMenuInteraction:interaction willDisplayMenuForConfiguration:configuration animator:nil];
	[host popUpMenuItems:_UIKitMenuItems([menu children], view) atLocation:location];
	if ([delegate respondsToSelector:@selector(contextMenuInteraction:willEndForConfiguration:animator:)])
		[delegate contextMenuInteraction:interaction willEndForConfiguration:configuration animator:nil];
	return YES;
}

BOOL _UIKitPresentContextMenu(UIView *hit, UIMHHostWindow *host, CGPoint location)
{
	for (UIView *view = hit; view != nil; view = [view superview]) {
		for (id<UIInteraction> each in [view interactions]) {
			if ([each isKindOfClass:[UIContextMenuInteraction class]]
			    && presentMenu((UIContextMenuInteraction *)each, view, host, location, nil))
				return YES;
		}
	}
	return NO;
}

BOOL _UIKitPresentControlMenu(UIControl *control, CGPoint location)
{
	UIContextMenuInteraction *interaction = [control contextMenuInteraction];
	return interaction != nil
		&& presentMenu(interaction, control, [[[control window] windowScene] _hostWindow], location, control);
}
