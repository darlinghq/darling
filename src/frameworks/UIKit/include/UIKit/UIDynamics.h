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
/* UIKit Dynamics.  The physics is Darling's own: items move as boxes (or
 * circles for elliptical collision bounds), at the documented scales of the
 * gravity and push behaviours. */
#ifndef UIKIT_UIDYNAMICS_H
#define UIKIT_UIDYNAMICS_H

#import <UIKit/UIView.h>
#import <UIKit/UIGeometry.h>

@class UIBezierPath, UIDynamicAnimator, UIDynamicBehavior, UIFieldBehavior, UIRegion, UICollectionViewLayout, UICollectionViewLayoutAttributes;

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, UIDynamicItemCollisionBoundsType) {
	UIDynamicItemCollisionBoundsTypeRectangle,
	UIDynamicItemCollisionBoundsTypeEllipse,
	UIDynamicItemCollisionBoundsTypePath,
};

@protocol UIDynamicItem <NSObject>
@property (nonatomic, readwrite) CGPoint center;
@property (nonatomic, readonly) CGRect bounds;
@property (nonatomic, readwrite) CGAffineTransform transform;
@optional
@property (nonatomic, readonly) UIDynamicItemCollisionBoundsType collisionBoundsType;
@property (nonatomic, readonly) UIBezierPath *collisionBoundingPath;
@end

@interface UIView (UIDynamicItem) <UIDynamicItem>
@end

@interface UIDynamicItemGroup : NSObject <UIDynamicItem>
- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@end

@interface UIDynamicBehavior : NSObject
- (void)addChildBehavior:(UIDynamicBehavior *)behavior;
- (void)removeChildBehavior:(UIDynamicBehavior *)behavior;
@property (nonatomic, readonly, copy) NSArray<__kindof UIDynamicBehavior *> *childBehaviors;
@property (nullable, nonatomic, copy) void (^action)(void);
- (void)willMoveToAnimator:(nullable UIDynamicAnimator *)dynamicAnimator;
@property (nullable, nonatomic, readonly) UIDynamicAnimator *dynamicAnimator;
@end

@protocol UIDynamicAnimatorDelegate <NSObject>
@optional
- (void)dynamicAnimatorWillResume:(UIDynamicAnimator *)animator;
- (void)dynamicAnimatorDidPause:(UIDynamicAnimator *)animator;
@end

@interface UIDynamicAnimator : NSObject
- (instancetype)init;
- (instancetype)initWithReferenceView:(UIView *)view;
- (instancetype)initWithCollectionViewLayout:(UICollectionViewLayout *)layout;
- (void)addBehavior:(UIDynamicBehavior *)behavior;
- (void)removeBehavior:(UIDynamicBehavior *)behavior;
- (void)removeAllBehaviors;
@property (nullable, nonatomic, readonly) UIView *referenceView;
@property (nonatomic, readonly, copy) NSArray<__kindof UIDynamicBehavior *> *behaviors;
- (NSArray<id<UIDynamicItem>> *)itemsInRect:(CGRect)rect;
- (void)updateItemUsingCurrentState:(id<UIDynamicItem>)item;
- (nullable UICollectionViewLayoutAttributes *)layoutAttributesForCellAtIndexPath:(NSIndexPath *)indexPath;
- (nullable UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath;
- (nullable UICollectionViewLayoutAttributes *)layoutAttributesForDecorationViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath;
@property (nonatomic, readonly, getter=isRunning) BOOL running;
@property (nonatomic, readonly) NSTimeInterval elapsedTime;
@property (nullable, nonatomic, weak) id<UIDynamicAnimatorDelegate> delegate;
@end

@interface UIGravityBehavior : UIDynamicBehavior
- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items;
- (void)addItem:(id<UIDynamicItem>)item;
- (void)removeItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@property (nonatomic) CGVector gravityDirection;
@property (nonatomic) CGFloat angle;
@property (nonatomic) CGFloat magnitude;
- (void)setAngle:(CGFloat)angle magnitude:(CGFloat)magnitude;
@end

typedef NS_OPTIONS(NSUInteger, UICollisionBehaviorMode) {
	UICollisionBehaviorModeItems      = 1 << 0,
	UICollisionBehaviorModeBoundaries = 1 << 1,
	UICollisionBehaviorModeEverything = NSUIntegerMax,
};

@protocol UICollisionBehaviorDelegate;

@interface UICollisionBehavior : UIDynamicBehavior
- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items;
- (void)addItem:(id<UIDynamicItem>)item;
- (void)removeItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@property (nonatomic) UICollisionBehaviorMode collisionMode;
@property (nonatomic) BOOL translatesReferenceBoundsIntoBoundary;
- (void)setTranslatesReferenceBoundsIntoBoundaryWithInsets:(UIEdgeInsets)insets;
- (void)addBoundaryWithIdentifier:(id<NSCopying>)identifier forPath:(UIBezierPath *)bezierPath;
- (void)addBoundaryWithIdentifier:(id<NSCopying>)identifier fromPoint:(CGPoint)p1 toPoint:(CGPoint)p2;
- (nullable UIBezierPath *)boundaryWithIdentifier:(id<NSCopying>)identifier;
- (void)removeBoundaryWithIdentifier:(id<NSCopying>)identifier;
@property (nullable, nonatomic, readonly, copy) NSArray<id<NSCopying>> *boundaryIdentifiers;
- (void)removeAllBoundaries;
@property (nullable, nonatomic, weak) id<UICollisionBehaviorDelegate> collisionDelegate;
@end

@protocol UICollisionBehaviorDelegate <NSObject>
@optional
- (void)collisionBehavior:(UICollisionBehavior *)behavior beganContactForItem:(id<UIDynamicItem>)item1 withItem:(id<UIDynamicItem>)item2 atPoint:(CGPoint)p;
- (void)collisionBehavior:(UICollisionBehavior *)behavior endedContactForItem:(id<UIDynamicItem>)item1 withItem:(id<UIDynamicItem>)item2;
- (void)collisionBehavior:(UICollisionBehavior *)behavior beganContactForItem:(id<UIDynamicItem>)item withBoundaryIdentifier:(nullable id<NSCopying>)identifier atPoint:(CGPoint)p;
- (void)collisionBehavior:(UICollisionBehavior *)behavior endedContactForItem:(id<UIDynamicItem>)item withBoundaryIdentifier:(nullable id<NSCopying>)identifier;
@end

typedef NS_ENUM(NSInteger, UIAttachmentBehaviorType) {
	UIAttachmentBehaviorTypeItems,
	UIAttachmentBehaviorTypeAnchor,
};

typedef struct {
	CGFloat minimum;
	CGFloat maximum;
} UIFloatRange;

UIKIT_EXTERN const UIFloatRange UIFloatRangeZero;
UIKIT_EXTERN const UIFloatRange UIFloatRangeInfinite;
UIKIT_EXTERN BOOL UIFloatRangeIsInfinite(UIFloatRange range);

UIKIT_STATIC_INLINE UIFloatRange UIFloatRangeMake(CGFloat minimum, CGFloat maximum) {
	UIFloatRange range = {minimum, maximum};
	return range;
}

UIKIT_STATIC_INLINE BOOL UIFloatRangeIsEqualToRange(UIFloatRange range, UIFloatRange otherRange) {
	return range.minimum == otherRange.minimum && range.maximum == otherRange.maximum;
}

@interface UIAttachmentBehavior : UIDynamicBehavior
+ (instancetype)slidingAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2 attachmentAnchor:(CGPoint)point axisOfTranslation:(CGVector)axis;
+ (instancetype)slidingAttachmentWithItem:(id<UIDynamicItem>)item attachmentAnchor:(CGPoint)point axisOfTranslation:(CGVector)axis;
+ (instancetype)limitAttachmentWithItem:(id<UIDynamicItem>)item1 offsetFromCenter:(UIOffset)offset1 attachedToItem:(id<UIDynamicItem>)item2 offsetFromCenter:(UIOffset)offset2;
+ (instancetype)fixedAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2 attachmentAnchor:(CGPoint)point;
+ (instancetype)pinAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2 attachmentAnchor:(CGPoint)point;
@property (nonatomic) UIFloatRange attachmentRange;
- (instancetype)initWithItem:(id<UIDynamicItem>)item attachedToAnchor:(CGPoint)point;
- (instancetype)initWithItem:(id<UIDynamicItem>)item offsetFromCenter:(UIOffset)offset attachedToAnchor:(CGPoint)point;
- (instancetype)initWithItem:(id<UIDynamicItem>)item attachedToItem:(id<UIDynamicItem>)other;
- (instancetype)initWithItem:(id<UIDynamicItem>)item1 offsetFromCenter:(UIOffset)offset1 attachedToItem:(id<UIDynamicItem>)item2 offsetFromCenter:(UIOffset)offset2;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@property (nonatomic, readonly) UIAttachmentBehaviorType attachedBehaviorType;
@property (nonatomic) CGPoint anchorPoint;
@property (nonatomic) CGFloat length;
@property (nonatomic) CGFloat damping;
@property (nonatomic) CGFloat frequency;
@property (nonatomic) CGFloat frictionTorque;
@end

@interface UISnapBehavior : UIDynamicBehavior
- (instancetype)initWithItem:(id<UIDynamicItem>)item snapToPoint:(CGPoint)point;
@property (nonatomic) CGPoint snapPoint;
@property (nonatomic) CGFloat damping;
@end

typedef NS_ENUM(NSInteger, UIPushBehaviorMode) {
	UIPushBehaviorModeContinuous,
	UIPushBehaviorModeInstantaneous,
};

@interface UIPushBehavior : UIDynamicBehavior
- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items mode:(UIPushBehaviorMode)mode;
- (void)addItem:(id<UIDynamicItem>)item;
- (void)removeItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
- (UIOffset)targetOffsetFromCenterForItem:(id<UIDynamicItem>)item;
- (void)setTargetOffsetFromCenter:(UIOffset)offset forItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly) UIPushBehaviorMode mode;
@property (nonatomic) BOOL active;
@property (nonatomic) CGFloat angle;
@property (nonatomic) CGFloat magnitude;
@property (nonatomic) CGVector pushDirection;
- (void)setAngle:(CGFloat)angle magnitude:(CGFloat)magnitude;
@end

@interface UIDynamicItemBehavior : UIDynamicBehavior
- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items;
- (void)addItem:(id<UIDynamicItem>)item;
- (void)removeItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@property (nonatomic) CGFloat elasticity;
@property (nonatomic) CGFloat friction;
@property (nonatomic) CGFloat density;
@property (nonatomic) CGFloat resistance;
@property (nonatomic) CGFloat angularResistance;
@property (nonatomic) CGFloat charge;
@property (nonatomic, getter=isAnchored) BOOL anchored;
@property (nonatomic) BOOL allowsRotation;
- (void)addLinearVelocity:(CGPoint)velocity forItem:(id<UIDynamicItem>)item;
- (CGPoint)linearVelocityForItem:(id<UIDynamicItem>)item;
- (void)addAngularVelocity:(CGFloat)velocity forItem:(id<UIDynamicItem>)item;
- (CGFloat)angularVelocityForItem:(id<UIDynamicItem>)item;
@end

@interface UIRegion : NSObject <NSCopying>
@property (class, nonatomic, readonly) UIRegion *infiniteRegion;
- (instancetype)initWithRadius:(CGFloat)radius;
- (instancetype)initWithSize:(CGSize)size;
- (instancetype)inverseRegion;
- (instancetype)regionByUnionWithRegion:(UIRegion *)region;
- (instancetype)regionByDifferenceFromRegion:(UIRegion *)region;
- (instancetype)regionByIntersectionWithRegion:(UIRegion *)region;
- (BOOL)containsPoint:(CGPoint)point;
@end

@interface UIFieldBehavior : UIDynamicBehavior
- (instancetype)init NS_UNAVAILABLE;
- (void)addItem:(id<UIDynamicItem>)item;
- (void)removeItem:(id<UIDynamicItem>)item;
@property (nonatomic, readonly, copy) NSArray<id<UIDynamicItem>> *items;
@property (nonatomic) CGPoint position;
@property (nonatomic, strong) UIRegion *region;
@property (nonatomic) CGFloat strength;
@property (nonatomic) CGFloat falloff;
@property (nonatomic) CGFloat minimumRadius;
@property (nonatomic) CGVector direction;
@property (nonatomic) CGFloat smoothness;
@property (nonatomic) CGFloat animationSpeed;
+ (instancetype)dragField;
+ (instancetype)vortexField;
+ (instancetype)radialGravityFieldWithPosition:(CGPoint)position;
+ (instancetype)linearGravityFieldWithVector:(CGVector)direction;
+ (instancetype)velocityFieldWithVector:(CGVector)direction;
+ (instancetype)noiseFieldWithSmoothness:(CGFloat)smoothness animationSpeed:(CGFloat)speed;
+ (instancetype)turbulenceFieldWithSmoothness:(CGFloat)smoothness animationSpeed:(CGFloat)speed;
+ (instancetype)springField;
+ (instancetype)electricField;
+ (instancetype)magneticField;
+ (instancetype)fieldWithEvaluationBlock:(CGVector (^)(UIFieldBehavior *field, CGPoint position, CGVector velocity, CGFloat mass, CGFloat charge, NSTimeInterval deltaTime))block;
@end

NS_ASSUME_NONNULL_END

#endif
