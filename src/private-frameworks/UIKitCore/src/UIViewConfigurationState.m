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

@implementation UIViewConfigurationState {
	NSMutableDictionary *_custom;
}

@synthesize traitCollection = _traitCollection, disabled = _disabled, highlighted = _highlighted;
@synthesize selected = _selected, focused = _focused, pinned = _pinned;

- (instancetype)initWithTraitCollection:(UITraitCollection *)traitCollection
{
	if ((self = [super init])) {
		_traitCollection = traitCollection;
		_custom = [NSMutableDictionary dictionary];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self initWithTraitCollection:[coder decodeObjectForKey:@"traitCollection"]])) {
		_disabled = [coder decodeBoolForKey:@"disabled"];
		_highlighted = [coder decodeBoolForKey:@"highlighted"];
		_selected = [coder decodeBoolForKey:@"selected"];
		_focused = [coder decodeBoolForKey:@"focused"];
		_pinned = [coder decodeBoolForKey:@"pinned"];
	}
	return self;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_traitCollection forKey:@"traitCollection"];
	[coder encodeBool:_disabled forKey:@"disabled"];
	[coder encodeBool:_highlighted forKey:@"highlighted"];
	[coder encodeBool:_selected forKey:@"selected"];
	[coder encodeBool:_focused forKey:@"focused"];
	[coder encodeBool:_pinned forKey:@"pinned"];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIViewConfigurationState *copy = [[[self class] allocWithZone:zone] initWithTraitCollection:_traitCollection];
	copy->_custom = [_custom mutableCopy];
	copy.disabled = _disabled;
	copy.highlighted = _highlighted;
	copy.selected = _selected;
	copy.focused = _focused;
	copy.pinned = _pinned;
	return copy;
}

- (BOOL)isEqual:(id)object
{
	if (![object isMemberOfClass:[self class]])
		return NO;
	UIViewConfigurationState *other = object;
	return other->_disabled == _disabled && other->_highlighted == _highlighted && other->_selected == _selected
		&& other->_focused == _focused && other->_pinned == _pinned && [other->_custom isEqual:_custom]
		&& (other->_traitCollection == _traitCollection || [other->_traitCollection isEqual:_traitCollection]);
}

- (NSUInteger)hash
{
	return _disabled | _highlighted << 1 | _selected << 2 | _focused << 3 | _pinned << 4;
}

- (id)customStateForKey:(UIConfigurationStateCustomKey)key { return _custom[key]; }

- (void)setCustomState:(id)state forKey:(UIConfigurationStateCustomKey)key
{
	if (state == nil)
		[_custom removeObjectForKey:key];
	else
		_custom[key] = state;
}

- (id)objectForKeyedSubscript:(UIConfigurationStateCustomKey)key { return [self customStateForKey:key]; }

- (void)setObject:(id)object forKeyedSubscript:(UIConfigurationStateCustomKey)key
{
	[self setCustomState:object forKey:key];
}

@end

@implementation UICellConfigurationState

@synthesize editing = _editing, expanded = _expanded, swiped = _swiped, reordering = _reordering;
@synthesize cellDragState = _cellDragState, cellDropState = _cellDropState;

- (id)copyWithZone:(NSZone *)zone
{
	UICellConfigurationState *copy = [super copyWithZone:zone];
	copy.editing = _editing;
	copy.expanded = _expanded;
	copy.swiped = _swiped;
	copy.reordering = _reordering;
	copy.cellDragState = _cellDragState;
	copy.cellDropState = _cellDropState;
	return copy;
}

- (BOOL)isEqual:(id)object
{
	if (![super isEqual:object])
		return NO;
	UICellConfigurationState *other = object;
	return other->_editing == _editing && other->_expanded == _expanded && other->_swiped == _swiped
		&& other->_reordering == _reordering && other->_cellDragState == _cellDragState
		&& other->_cellDropState == _cellDropState;
}

- (NSUInteger)hash
{
	return [super hash] | _editing << 5 | _expanded << 6 | _swiped << 7 | _reordering << 8;
}

@end
