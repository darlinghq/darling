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
#ifndef UIKIT_UIFOCUS_H
#define UIKIT_UIFOCUS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/CATransform3D.h>
#import <UIKit/UIWindowScene.h>
#import <UIKit/UIScreen.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIView.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

@class UITableView, UICollectionView, UIFocusUpdateContext, UIFocusAnimationCoordinator, UIFocusSystem, UIBezierPath;
@protocol UIFocusItem, UIFocusItemContainer, UICoordinateSpace;

typedef NS_OPTIONS(NSUInteger, UIFocusHeading) {
	UIFocusHeadingNone     = 0,
	UIFocusHeadingUp       = 1 << 0,
	UIFocusHeadingDown     = 1 << 1,
	UIFocusHeadingLeft     = 1 << 2,
	UIFocusHeadingRight    = 1 << 3,
	UIFocusHeadingNext     = 1 << 4,
	UIFocusHeadingPrevious = 1 << 5,
	UIFocusHeadingFirst    = 1 << 8,
	UIFocusHeadingLast     = 1 << 9,
};

typedef NSString *UIFocusSoundIdentifier NS_TYPED_EXTENSIBLE_ENUM;
typedef NSInteger UIFocusGroupPriority NS_TYPED_EXTENSIBLE_ENUM;
static const UIFocusGroupPriority UIFocusGroupPriorityIgnored = 0;
static const UIFocusGroupPriority UIFocusGroupPriorityPreviouslyFocused = 1000;
static const UIFocusGroupPriority UIFocusGroupPriorityPrioritized = 2000;
static const UIFocusGroupPriority UIFocusGroupPriorityCurrentlyFocused = NSIntegerMax;

UIKIT_EXTERN NSNotificationName const UIFocusDidUpdateNotification;
UIKIT_EXTERN NSNotificationName const UIFocusMovementDidFailNotification;
UIKIT_EXTERN NSString *const UIFocusUpdateContextKey;
UIKIT_EXTERN NSString *const UIFocusUpdateAnimationCoordinatorKey;
UIKIT_EXTERN UIFocusSoundIdentifier const UIFocusSoundIdentifierNone;
UIKIT_EXTERN UIFocusSoundIdentifier const UIFocusSoundIdentifierDefault;

@protocol UIFocusEnvironment <NSObject>
@property (nonatomic, readonly, copy) NSArray<id<UIFocusEnvironment>> *preferredFocusEnvironments;
@property (nullable, nonatomic, readonly, weak) id<UIFocusEnvironment> parentFocusEnvironment NS_SWIFT_NAME(parentFocusEnvironment);
@property (nullable, nonatomic, readonly, strong) id<UIFocusItemContainer> focusItemContainer;
- (void)setNeedsFocusUpdate;
- (void)updateFocusIfNeeded;
- (BOOL)shouldUpdateFocusInContext:(UIFocusUpdateContext *)context;
- (void)didUpdateFocusInContext:(UIFocusUpdateContext *)context withAnimationCoordinator:(UIFocusAnimationCoordinator *)coordinator;
@optional
- (nullable UIFocusSoundIdentifier)soundIdentifierForFocusUpdateInContext:(UIFocusUpdateContext *)context;
@property (nullable, nonatomic, readonly, weak) UIView *preferredFocusedView;
@property (nullable, nonatomic, readonly, copy) NSString *focusGroupIdentifier;
@end

@protocol UIFocusItem <UIFocusEnvironment>
@property (nonatomic, readonly) BOOL canBecomeFocused;
@property (nonatomic, readonly) CGRect frame;
@end

@protocol UIFocusItemContainer <NSObject>
@property (nonatomic, readonly, strong) id<UICoordinateSpace> coordinateSpace;
- (NSArray<id<UIFocusItem>> *)focusItemsInRect:(CGRect)rect;
@end

@protocol UIFocusItemScrollableContainer <UIFocusItemContainer>
@property (nonatomic) CGPoint contentOffset;
@property (nonatomic, readonly) CGSize contentSize;
@property (nonatomic, readonly) CGSize visibleSize;
@end

@interface UIFocusUpdateContext : NSObject
@property (nullable, nonatomic, readonly, weak) id<UIFocusItem> previouslyFocusedItem;
@property (nullable, nonatomic, readonly, weak) id<UIFocusItem> nextFocusedItem;
@property (nonatomic, readonly) UIFocusHeading focusHeading;
@end

@interface UIFocusUpdateContext (UIKitAdditions)
@property (nullable, nonatomic, readonly, weak) UIView *previouslyFocusedView;
@property (nullable, nonatomic, readonly, weak) UIView *nextFocusedView;
@end

@protocol UIFocusDebuggerOutput <NSObject>
@end

/* Descriptions of the focus state, for use in a debugger. */
@interface UIFocusDebugger : NSObject
+ (id<UIFocusDebuggerOutput>)help;
+ (id<UIFocusDebuggerOutput>)status;
+ (id<UIFocusDebuggerOutput>)checkFocusabilityForItem:(id<UIFocusItem>)item;
+ (id<UIFocusDebuggerOutput>)simulateFocusUpdateRequestFromEnvironment:(id<UIFocusEnvironment>)environment;
+ (id<UIFocusDebuggerOutput>)focusGroupsForEnvironment:(id<UIFocusEnvironment>)environment;
+ (id<UIFocusDebuggerOutput>)preferredFocusEnvironmentsForEnvironment:(id<UIFocusEnvironment>)environment;
@end

/* How far a focused item leans toward a movement; only the direction is
 * reported, as there is no indirect pointing device. */
@interface UIFocusMovementHint : NSObject <NSCopying>
@property (nonatomic, readonly) CGVector movementDirection;
@property (nonatomic, readonly) CATransform3D perspectiveTransform;
@property (nonatomic, readonly) CGVector rotation;
@property (nonatomic, readonly) CGVector translation;
@property (nonatomic, readonly) CATransform3D interactionTransform;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, UIFocusItemDeferralMode) {
	UIFocusItemDeferralModeAutomatic,
	UIFocusItemDeferralModeAlways,
	UIFocusItemDeferralModeNever,
};

@protocol UIFocusAnimationContext <NSObject>
@property (nonatomic, readonly) NSTimeInterval duration;
@end

@interface UIFocusAnimationCoordinator : NSObject
- (void)addCoordinatedAnimations:(void (^ _Nullable)(void))animations completion:(void (^ _Nullable)(void))completion;
- (void)addCoordinatedFocusingAnimations:(void (^ _Nullable)(id<UIFocusAnimationContext> animationContext))animations
                              completion:(void (^ _Nullable)(void))completion;
- (void)addCoordinatedUnfocusingAnimations:(void (^ _Nullable)(id<UIFocusAnimationContext> animationContext))animations
                                completion:(void (^ _Nullable)(void))completion;
@end

/* No focus engine runs: nothing is ever focused. */
@interface UIFocusSystem : NSObject
@property (nullable, nonatomic, readonly, weak) id<UIFocusItem> focusedItem;
+ (nullable UIFocusSystem *)focusSystemForEnvironment:(id<UIFocusEnvironment>)environment;
- (void)requestFocusUpdateToEnvironment:(id<UIFocusEnvironment>)environment;
- (void)updateFocusIfNeeded;
+ (BOOL)environment:(id<UIFocusEnvironment>)environment containsEnvironment:(id<UIFocusEnvironment>)otherEnvironment;
@end

@interface UIFocusEffect : NSObject <NSCopying>
+ (instancetype)effect;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, UIFocusHaloEffectPosition) {
	UIFocusHaloEffectPositionAutomatic = 0,
	UIFocusHaloEffectPositionOutside,
	UIFocusHaloEffectPositionInside,
};

@interface UIFocusHaloEffect : UIFocusEffect
+ (instancetype)effectWithRect:(CGRect)rect;
+ (instancetype)effectWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius curve:(NSString *)curve;
+ (instancetype)effectWithPath:(UIBezierPath *)bezierPath;
@property (nullable, nonatomic, weak) UIView *containerView;
@property (nullable, nonatomic, weak) UIView *referenceView;
@property (nonatomic) UIFocusHaloEffectPosition position;
@end

@interface UIView (UIFocus) <UIFocusItem>
@property (nonatomic, readonly) BOOL canBecomeFocused;
@property (nonatomic, readonly, getter=isFocused) BOOL focused;
@property (nullable, nonatomic, copy) UIFocusEffect *focusEffect;
@property (nullable, nonatomic, copy) NSString *focusGroupIdentifier;
@property (nonatomic) UIFocusGroupPriority focusGroupPriority;
@end

@interface UIViewController (UIFocus) <UIFocusEnvironment>
@property (nullable, nonatomic, copy) NSString *focusGroupIdentifier;
@end

@interface UIWindowScene (UIFocusSystem)
@property (nullable, nonatomic, readonly) UIFocusSystem *focusSystem;
@end

@interface UIScreen (UIFocus)
@property (nullable, nonatomic, readonly, weak) id<UIFocusItem> focusedItem;
@end

@interface UITableView (UIFocus)
/* Whether focusing a row selects it; NO unless set. */
@property (nonatomic) BOOL selectionFollowsFocus;
@end

@interface UICollectionView (UIFocus)
@property (nonatomic) BOOL selectionFollowsFocus;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIFOCUS_H */
