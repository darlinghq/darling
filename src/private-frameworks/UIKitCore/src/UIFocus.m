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

/* The strings were read from a Mac Catalyst process on macOS 27.3. */
NSNotificationName const UIFocusDidUpdateNotification = @"UIFocusDidUpdateNotification";
NSNotificationName const UIFocusMovementDidFailNotification = @"UIFocusMovementDidFailNotification";
NSString *const UIFocusUpdateContextKey = @"UIFocusUpdateContextKey";
NSString *const UIFocusUpdateAnimationCoordinatorKey = @"UIFocusUpdateAnimationCoordinatorKey";
UIFocusSoundIdentifier const UIFocusSoundIdentifierNone = @"UIFocusSoundIdentifierNone";
UIFocusSoundIdentifier const UIFocusSoundIdentifierDefault = @"UIFocusSoundIdentifierDefault";

@implementation UIFocusUpdateContext
@end

@implementation UIFocusAnimationCoordinator
- (void)addCoordinatedAnimations:(void (^)(void))animations completion:(void (^)(void))completion
{
	if (animations != nil)
		animations();
	if (completion != nil)
		completion();
}
@end

@implementation UIFocusSystem

+ (UIFocusSystem *)focusSystemForEnvironment:(id<UIFocusEnvironment>)environment
{
	static UIFocusSystem *system;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ system = [[UIFocusSystem alloc] init]; });
	return system;
}

- (id<UIFocusItem>)focusedItem { return nil; }
- (void)requestFocusUpdateToEnvironment:(id<UIFocusEnvironment>)environment { }
- (void)updateFocusIfNeeded { }

+ (BOOL)environment:(id<UIFocusEnvironment>)environment containsEnvironment:(id<UIFocusEnvironment>)other
{
	for (id<UIFocusEnvironment> each = other; each != nil; each = [each parentFocusEnvironment])
		if (each == environment)
			return YES;
	return NO;
}

@end

@interface UIFocusEffect ()
- (instancetype)_initEffect;
@end

@implementation UIFocusEffect
- (instancetype)_initEffect { return [super init]; }
+ (instancetype)effect { return [[self alloc] _initEffect]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UIFocusHaloEffect
+ (instancetype)effectWithRect:(CGRect)rect { return [[self alloc] _initEffect]; }
+ (instancetype)effectWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius curve:(NSString *)curve
{
	return [[self alloc] _initEffect];
}
+ (instancetype)effectWithPath:(UIBezierPath *)path { return [[self alloc] _initEffect]; }
- (id)copyWithZone:(NSZone *)zone
{
	UIFocusHaloEffect *copy = [[[self class] alloc] _initEffect];
	copy.containerView = _containerView;
	copy.referenceView = _referenceView;
	copy.position = _position;
	return copy;
}
@end

static const void *const effectKey = &effectKey;
static const void *const groupKey = &groupKey;
static const void *const priorityKey = &priorityKey;

static id<UIFocusEnvironment> environmentOfResponder(UIResponder *responder)
{
	for (UIResponder *each = [responder nextResponder]; each != nil; each = [each nextResponder])
		if ([each conformsToProtocol:@protocol(UIFocusEnvironment)])
			return (id<UIFocusEnvironment>)each;
	return nil;
}

@implementation UIView (UIFocus)

- (BOOL)canBecomeFocused { return NO; }
- (BOOL)isFocused { return NO; }
- (NSArray<id<UIFocusEnvironment>> *)preferredFocusEnvironments
{
	return [self canBecomeFocused] ? @[self] : [self subviews];
}
- (id<UIFocusEnvironment>)parentFocusEnvironment { return environmentOfResponder(self); }
- (id<UIFocusItemContainer>)focusItemContainer { return nil; }
- (void)setNeedsFocusUpdate { }
- (void)updateFocusIfNeeded { }
- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext *)context { return YES; }
- (void)didUpdateFocusInContext:(UIFocusUpdateContext *)context withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator { }

- (UIFocusEffect *)focusEffect { return objc_getAssociatedObject(self, effectKey); }
- (void)setFocusEffect:(UIFocusEffect *)effect
{
	objc_setAssociatedObject(self, effectKey, effect, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (NSString *)focusGroupIdentifier { return objc_getAssociatedObject(self, groupKey); }
- (void)setFocusGroupIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, groupKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (UIFocusGroupPriority)focusGroupPriority { return [objc_getAssociatedObject(self, priorityKey) integerValue]; }
- (void)setFocusGroupPriority:(UIFocusGroupPriority)priority
{
	objc_setAssociatedObject(self, priorityKey, @(priority), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIViewController (UIFocus)

- (NSArray<id<UIFocusEnvironment>> *)preferredFocusEnvironments
{
	UIView *view = [self viewIfLoaded];
	return view != nil ? @[view] : @[];
}
- (id<UIFocusEnvironment>)parentFocusEnvironment { return environmentOfResponder(self); }
- (id<UIFocusItemContainer>)focusItemContainer { return nil; }
- (void)setNeedsFocusUpdate { }
- (void)updateFocusIfNeeded { }
- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext *)context { return YES; }
- (void)didUpdateFocusInContext:(UIFocusUpdateContext *)context withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator { }
- (NSString *)focusGroupIdentifier { return objc_getAssociatedObject(self, groupKey); }
- (void)setFocusGroupIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, groupKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end
