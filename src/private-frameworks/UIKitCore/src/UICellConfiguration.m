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
/* Content and background configurations, configuration state and the update
 * cycle of table and collection cells and table headers. */
#import "UIKitListsPrivate.h"
#import <objc/runtime.h>
#import <objc/message.h>

static char manualContentKey, manualBackgroundKey, handlerKey, dirtyKey, swipedKey, expandedKey, reorderingKey;

static BOOL flag(id object, const void *key)
{
	return [objc_getAssociatedObject(object, key) boolValue];
}

static void setFlag(id object, const void *key, BOOL value)
{
	objc_setAssociatedObject(object, key, value ? @YES : nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

void _UIKitSetCellFlags(UIView *cell, BOOL swiped, BOOL reordering)
{
	setFlag(cell, &swipedKey, swiped);
	setFlag(cell, &reorderingKey, reordering);
	[cell _setNeedsUpdateConfiguration];
}

void _UIKitSetCellExpanded(UIView *cell, BOOL expanded)
{
	setFlag(cell, &expandedKey, expanded);
	[cell _setNeedsUpdateConfiguration];
}

static void fill(UIViewConfigurationState *state, UIView *view)
{
	state.disabled = ![view isUserInteractionEnabled];
	if ([view respondsToSelector:@selector(isHighlighted)])
		state.highlighted = [(id)view isHighlighted];
	if ([view respondsToSelector:@selector(isSelected)])
		state.selected = [(id)view isSelected];
	if ([state isKindOfClass:[UICellConfigurationState class]]) {
		UICellConfigurationState *cell = (UICellConfigurationState *)state;
		cell.editing = [view _isEditing];
		cell.swiped = flag(view, &swipedKey);
		cell.expanded = flag(view, &expandedKey);
		cell.reordering = flag(view, &reorderingKey);
	}
}

/* Calls the view's update method and handler, and the update method and
 * handler of the Swift API, which takes the state as a Swift value. */
static void update(UIView *view, UIViewConfigurationState *state)
{
	[(id)view updateConfigurationUsingState:(id)state];
	SEL swiftUpdate = NSSelectorFromString(@"darlingUpdateConfigurationUsingState:");
	if ([view respondsToSelector:swiftUpdate])
		((void (*)(id, SEL, id))objc_msgSend)(view, swiftUpdate, state);
	void (^handler)(UIView *, UIViewConfigurationState *) = objc_getAssociatedObject(view, &handlerKey);
	if (handler != nil)
		handler(view, state);
}

/* The default update: the configurations' variants for the state are applied
 * without replacing what the client set. */
static void applyState(UIView *view, UIViewConfigurationState *state, BOOL content, BOOL background)
{
	id<UIContentConfiguration> set = _UIKitContentConfiguration(view);
	UIView<UIContentView> *contentView = (UIView<UIContentView> *)_UIKitContentView(view);
	if (content && set != nil && contentView != nil)
		[contentView setConfiguration:[set updatedConfigurationForState:state]];
	UIBackgroundConfiguration *stored = _UIKitBackgroundConfiguration(view);
	if (background && stored != nil)
		_UIKitRenderBackground(view, [stored updatedConfigurationForState:state]);
}

@implementation UIView (UIKitListCells)

- (BOOL)_isEditing { return NO; }
- (void)_accessoryAction:(UICellAccessory *)accessory {}
- (void)_setNeedsUpdateConfiguration {}
- (void)_updateConfigurationIfNeeded {}

@end

#define UIKIT_CONFIGURATION_ACCESSORS(StateClass, HandlerType) \
	- (id<UIContentConfiguration>)contentConfiguration { return _UIKitContentConfiguration(self); } \
	- (UIBackgroundConfiguration *)backgroundConfiguration { return _UIKitBackgroundConfiguration(self); } \
	- (BOOL)automaticallyUpdatesContentConfiguration { return !flag(self, &manualContentKey); } \
	- (void)setAutomaticallyUpdatesContentConfiguration:(BOOL)value { setFlag(self, &manualContentKey, !value); } \
	- (BOOL)automaticallyUpdatesBackgroundConfiguration { return !flag(self, &manualBackgroundKey); } \
	- (void)setAutomaticallyUpdatesBackgroundConfiguration:(BOOL)value { setFlag(self, &manualBackgroundKey, !value); } \
	- (HandlerType)configurationUpdateHandler { return objc_getAssociatedObject(self, &handlerKey); } \
	- (void)setConfigurationUpdateHandler:(HandlerType)handler \
	{ \
		objc_setAssociatedObject(self, &handlerKey, handler, OBJC_ASSOCIATION_COPY_NONATOMIC); \
		[self setNeedsUpdateConfiguration]; \
	} \
	- (StateClass *)configurationState \
	{ \
		StateClass *state = [[StateClass alloc] initWithTraitCollection:[self traitCollection]]; \
		fill(state, self); \
		return state; \
	} \
	- (void)setNeedsUpdateConfiguration \
	{ \
		setFlag(self, &dirtyKey, YES); \
		[self setNeedsLayout]; \
	} \
	- (void)_setNeedsUpdateConfiguration { [self setNeedsUpdateConfiguration]; } \
	- (void)updateConfigurationUsingState:(StateClass *)state \
	{ \
		applyState(self, state, [self automaticallyUpdatesContentConfiguration], \
		           [self automaticallyUpdatesBackgroundConfiguration]); \
	} \
	- (void)_updateConfigurationIfNeeded \
	{ \
		if (!flag(self, &dirtyKey)) \
			return; \
		setFlag(self, &dirtyKey, NO); \
		update(self, [self configurationState]); \
	}

typedef void (^TableCellHandler)(__kindof UITableViewCell *, UICellConfigurationState *);
typedef void (^CollectionCellHandler)(__kindof UICollectionViewCell *, UICellConfigurationState *);
typedef void (^HeaderHandler)(__kindof UITableViewHeaderFooterView *, UIViewConfigurationState *);

@implementation UICollectionViewCell (UIContentConfiguration)

UIKIT_CONFIGURATION_ACCESSORS(UICellConfigurationState, CollectionCellHandler)

- (void)setContentConfiguration:(id<UIContentConfiguration>)configuration
{
	_UIKitSetContentConfiguration(self, [self contentView], configuration);
	[self setNeedsUpdateConfiguration];
}

- (void)setBackgroundConfiguration:(UIBackgroundConfiguration *)configuration
{
	_UIKitSetBackgroundConfiguration(self, configuration);
	[self setNeedsUpdateConfiguration];
}

- (UIBackgroundConfiguration *)defaultBackgroundConfiguration { return [UIBackgroundConfiguration listCellConfiguration]; }

- (BOOL)_isEditing
{
	for (UIView *view = [self superview]; view != nil; view = [view superview])
		if ([view isKindOfClass:[UICollectionView class]])
			return [view respondsToSelector:@selector(isEditing)] && [[view valueForKey:@"editing"] boolValue];
	return NO;
}

@end

@implementation UITableViewCell (UIContentConfiguration)

UIKIT_CONFIGURATION_ACCESSORS(UICellConfigurationState, TableCellHandler)

- (void)setContentConfiguration:(id<UIContentConfiguration>)configuration
{
	_UIKitSetContentConfiguration(self, [self contentView], configuration);
	[self setNeedsUpdateConfiguration];
}

- (void)setBackgroundConfiguration:(UIBackgroundConfiguration *)configuration
{
	_UIKitSetBackgroundConfiguration(self, configuration);
	[self setNeedsUpdateConfiguration];
}

- (UIListContentConfiguration *)defaultContentConfiguration
{
	switch ([self _cellStyle]) {
	case UITableViewCellStyleSubtitle: return [UIListContentConfiguration subtitleCellConfiguration];
	case UITableViewCellStyleValue1:
	case UITableViewCellStyleValue2: return [UIListContentConfiguration valueCellConfiguration];
	default: return [UIListContentConfiguration cellConfiguration];
	}
}

- (UIBackgroundConfiguration *)defaultBackgroundConfiguration { return [UIBackgroundConfiguration listPlainCellConfiguration]; }
- (BOOL)_isEditing { return [self isEditing]; }

@end

@implementation UITableViewHeaderFooterView (UIContentConfiguration)

UIKIT_CONFIGURATION_ACCESSORS(UIViewConfigurationState, HeaderHandler)

- (void)setContentConfiguration:(id<UIContentConfiguration>)configuration
{
	_UIKitSetContentConfiguration(self, [self contentView], configuration);
	[self setNeedsUpdateConfiguration];
}

- (void)setBackgroundConfiguration:(UIBackgroundConfiguration *)configuration
{
	_UIKitSetBackgroundConfiguration(self, configuration);
	[self setNeedsUpdateConfiguration];
}

- (UIListContentConfiguration *)defaultContentConfiguration { return [UIListContentConfiguration plainHeaderConfiguration]; }
- (UIBackgroundConfiguration *)defaultBackgroundConfiguration { return [UIBackgroundConfiguration listPlainHeaderFooterConfiguration]; }

@end
