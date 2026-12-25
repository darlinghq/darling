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
#import "UIKitPrivate.h"
#import <objc/runtime.h>

@implementation UIMotionEffect
- (instancetype)initWithCoder:(NSCoder *)coder { return [self init]; }
- (void)encodeWithCoder:(NSCoder *)coder {}
- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone:zone] init]; }
- (NSDictionary *)keyPathsAndRelativeValuesForViewerOffset:(UIOffset)viewerOffset { return nil; }
@end

@implementation UIInterpolatingMotionEffect

- (instancetype)initWithKeyPath:(NSString *)keyPath type:(UIInterpolatingMotionEffectType)type
{
	if ((self = [super init])) {
		_keyPath = [keyPath copy];
		_type = type;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithKeyPath:[coder decodeObjectForKey:@"keyPath"] ?: @""
	                        type:[coder decodeIntegerForKey:@"type"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_keyPath forKey:@"keyPath"];
	[coder encodeInteger:_type forKey:@"type"];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIInterpolatingMotionEffect *copy = [[[self class] allocWithZone:zone] initWithKeyPath:_keyPath type:_type];
	copy.minimumRelativeValue = _minimumRelativeValue;
	copy.maximumRelativeValue = _maximumRelativeValue;
	return copy;
}

/* Interpolates numbers; offset runs from -1 to 1. */
- (NSDictionary *)keyPathsAndRelativeValuesForViewerOffset:(UIOffset)offset
{
	if (![_minimumRelativeValue isKindOfClass:[NSNumber class]]
	    || ![_maximumRelativeValue isKindOfClass:[NSNumber class]])
		return nil;
	CGFloat axis = _type == UIInterpolatingMotionEffectTypeTiltAlongHorizontalAxis ? offset.horizontal : offset.vertical;
	CGFloat low = [_minimumRelativeValue doubleValue], high = [_maximumRelativeValue doubleValue];
	return @{ _keyPath : @(low + (high - low) * (MIN(MAX(axis, -1), 1) + 1) / 2) };
}

@end

@implementation UIMotionEffectGroup

- (id)copyWithZone:(NSZone *)zone
{
	UIMotionEffectGroup *copy = [[[self class] allocWithZone:zone] init];
	copy.motionEffects = _motionEffects;
	return copy;
}

- (NSDictionary *)keyPathsAndRelativeValuesForViewerOffset:(UIOffset)offset
{
	NSMutableDictionary *values = [NSMutableDictionary dictionary];
	for (UIMotionEffect *effect in _motionEffects)
		[values addEntriesFromDictionary:[effect keyPathsAndRelativeValuesForViewerOffset:offset] ?: @{}];
	return values;
}

@end

@implementation UIView (UIViewMotionEffects)

static char motionEffectsKey;

- (NSArray *)motionEffects
{
	return objc_getAssociatedObject(self, &motionEffectsKey) ?: @[];
}

- (void)setMotionEffects:(NSArray *)effects
{
	objc_setAssociatedObject(self, &motionEffectsKey, effects, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (void)addMotionEffect:(UIMotionEffect *)effect
{
	[self setMotionEffects:[[self motionEffects] arrayByAddingObject:effect]];
}

- (void)removeMotionEffect:(UIMotionEffect *)effect
{
	NSMutableArray *effects = [[self motionEffects] mutableCopy];
	[effects removeObjectIdenticalTo:effect];
	[self setMotionEffects:effects];
}

@end
