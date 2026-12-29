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
#ifndef UIKIT_UIVIEW_H
#define UIKIT_UIVIEW_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <QuartzCore/CALayer.h>
#import <UIKit/UIResponder.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor, UIWindow, UIEvent;

typedef NS_OPTIONS(NSUInteger, UIViewAutoresizing) {
	UIViewAutoresizingNone                 = 0,
	UIViewAutoresizingFlexibleLeftMargin   = 1 << 0,
	UIViewAutoresizingFlexibleWidth        = 1 << 1,
	UIViewAutoresizingFlexibleRightMargin  = 1 << 2,
	UIViewAutoresizingFlexibleTopMargin    = 1 << 3,
	UIViewAutoresizingFlexibleHeight       = 1 << 4,
	UIViewAutoresizingFlexibleBottomMargin = 1 << 5,
};

typedef NS_ENUM(NSInteger, UIViewContentMode) {
	UIViewContentModeScaleToFill,
	UIViewContentModeScaleAspectFit,
	UIViewContentModeScaleAspectFill,
	UIViewContentModeRedraw,
	UIViewContentModeCenter,
	UIViewContentModeTop,
	UIViewContentModeBottom,
	UIViewContentModeLeft,
	UIViewContentModeRight,
	UIViewContentModeTopLeft,
	UIViewContentModeTopRight,
	UIViewContentModeBottomLeft,
	UIViewContentModeBottomRight,
};

typedef NS_OPTIONS(NSUInteger, UIViewAnimationOptions) {
	UIViewAnimationOptionLayoutSubviews     = 1 << 0,
	UIViewAnimationOptionAllowUserInteraction = 1 << 1,
	UIViewAnimationOptionBeginFromCurrentState = 1 << 2,
	UIViewAnimationOptionRepeat             = 1 << 3,
	UIViewAnimationOptionAutoreverse        = 1 << 4,
	UIViewAnimationOptionOverrideInheritedDuration = 1 << 5,
	UIViewAnimationOptionOverrideInheritedCurve = 1 << 6,
	UIViewAnimationOptionAllowAnimatedContent = 1 << 7,
	UIViewAnimationOptionShowHideTransitionViews = 1 << 8,
	UIViewAnimationOptionOverrideInheritedOptions = 1 << 9,
	UIViewAnimationOptionCurveEaseInOut     = 0 << 16,
	UIViewAnimationOptionCurveEaseIn        = 1 << 16,
	UIViewAnimationOptionCurveEaseOut       = 2 << 16,
	UIViewAnimationOptionCurveLinear        = 3 << 16,
	UIViewAnimationOptionPreferredFramesPerSecondDefault = 0 << 24,
	UIViewAnimationOptionPreferredFramesPerSecond60 = 3 << 24,
	UIViewAnimationOptionPreferredFramesPerSecond30 = 7 << 24,
	UIViewAnimationOptionFlushUpdates       = 1 << 28,
	UIViewAnimationOptionTransitionNone     = 0 << 20,
	UIViewAnimationOptionTransitionFlipFromLeft = 1 << 20,
	UIViewAnimationOptionTransitionFlipFromRight = 2 << 20,
	UIViewAnimationOptionTransitionCurlUp   = 3 << 20,
	UIViewAnimationOptionTransitionCurlDown = 4 << 20,
	UIViewAnimationOptionTransitionCrossDissolve = 5 << 20,
	UIViewAnimationOptionTransitionFlipFromTop = 6 << 20,
	UIViewAnimationOptionTransitionFlipFromBottom = 7 << 20,
};

typedef NS_ENUM(NSInteger, UIViewAnimationCurve) {
	UIViewAnimationCurveEaseInOut,
	UIViewAnimationCurveEaseIn,
	UIViewAnimationCurveEaseOut,
	UIViewAnimationCurveLinear,
};

/* UIView is a responder whose content and geometry live in its CALayer: the
 * view is the layer's delegate, frame/bounds/center/transform are the layer's
 * geometry, and drawRect: fills the layer's contents. */
@interface UIView : UIResponder <NSCoding, CALayerDelegate>

@property (class, nonatomic, readonly) Class layerClass;

- (instancetype)initWithFrame:(CGRect)frame NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;

@property (nonatomic, readonly, strong) CALayer *layer;

@property (nonatomic) CGRect frame;
@property (nonatomic) CGRect bounds;
@property (nonatomic) CGPoint center;
@property (nonatomic) CGAffineTransform transform;
@property (nonatomic) CGFloat contentScaleFactor;

@property (nonatomic, getter=isUserInteractionEnabled) BOOL userInteractionEnabled;
@property (nonatomic, getter=isMultipleTouchEnabled) BOOL multipleTouchEnabled;
@property (nonatomic) NSInteger tag;

@property (nullable, nonatomic, readonly) UIView *superview;
@property (nonatomic, readonly, copy) NSArray<__kindof UIView *> *subviews;
@property (nullable, nonatomic, readonly) UIWindow *window;

- (void)removeFromSuperview;
- (void)insertSubview:(UIView *)view atIndex:(NSInteger)index;
- (void)exchangeSubviewAtIndex:(NSInteger)index1 withSubviewAtIndex:(NSInteger)index2;
- (void)addSubview:(UIView *)view;
- (void)insertSubview:(UIView *)view belowSubview:(UIView *)siblingSubview;
- (void)insertSubview:(UIView *)view aboveSubview:(UIView *)siblingSubview;
- (void)bringSubviewToFront:(UIView *)view;
- (void)sendSubviewToBack:(UIView *)view;

- (void)didAddSubview:(UIView *)subview;
- (void)willRemoveSubview:(UIView *)subview;
- (void)willMoveToSuperview:(nullable UIView *)newSuperview;
- (void)didMoveToSuperview;
- (void)willMoveToWindow:(nullable UIWindow *)newWindow NS_SWIFT_NAME(willMove(toWindow:));
- (UIView *)forBaselineLayout;
- (void)didMoveToWindow;

- (BOOL)isDescendantOfView:(UIView *)view;
- (nullable __kindof UIView *)viewWithTag:(NSInteger)tag;

- (void)setNeedsLayout;
- (void)layoutIfNeeded;
- (void)layoutSubviews;

@property (nonatomic) BOOL autoresizesSubviews;
@property (nonatomic) UIViewAutoresizing autoresizingMask;
- (CGSize)sizeThatFits:(CGSize)size;
- (void)sizeToFit;
@property (nonatomic, readonly) CGSize intrinsicContentSize;
- (void)invalidateIntrinsicContentSize;

@property (nonatomic) UIEdgeInsets layoutMargins;
@property (nonatomic, readonly) UIEdgeInsets safeAreaInsets;

- (nullable UIView *)hitTest:(CGPoint)point withEvent:(nullable UIEvent *)event;
- (BOOL)pointInside:(CGPoint)point withEvent:(nullable UIEvent *)event;

- (CGPoint)convertPoint:(CGPoint)point toView:(nullable UIView *)view;
- (CGPoint)convertPoint:(CGPoint)point fromView:(nullable UIView *)view;
- (CGRect)convertRect:(CGRect)rect toView:(nullable UIView *)view;
- (CGRect)convertRect:(CGRect)rect fromView:(nullable UIView *)view;

@property (nonatomic) BOOL clipsToBounds;
@property (nullable, nonatomic, copy) UIColor *backgroundColor;
@property (nonatomic) CGFloat alpha;
@property (nonatomic, getter=isOpaque) BOOL opaque;
@property (nonatomic) BOOL clearsContextBeforeDrawing;
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) UIViewContentMode contentMode;
@property (null_resettable, nonatomic, strong) UIColor *tintColor;
- (void)tintColorDidChange;

- (void)drawRect:(CGRect)rect;
- (void)setNeedsDisplay;
- (void)setNeedsDisplayInRect:(CGRect)rect;

@end

/* Animation blocks.  Changes of the layer's position, bounds, opacity,
 * transform, background colour, corner radius and border made in the block are
 * animated with Core Animation; the completion handler runs when those
 * animations end, with NO if one was replaced or removed. */
typedef NS_ENUM(NSUInteger, UISystemAnimation) {
	UISystemAnimationDelete,
};

typedef NS_OPTIONS(NSUInteger, UIViewKeyframeAnimationOptions) {
	UIViewKeyframeAnimationOptionLayoutSubviews     = 1 << 0,
	UIViewKeyframeAnimationOptionAllowUserInteraction = 1 << 1,
	UIViewKeyframeAnimationOptionBeginFromCurrentState = 1 << 2,
	UIViewKeyframeAnimationOptionRepeat             = 1 << 3,
	UIViewKeyframeAnimationOptionAutoreverse        = 1 << 4,
	UIViewKeyframeAnimationOptionOverrideInheritedDuration = 1 << 5,
	UIViewKeyframeAnimationOptionOverrideInheritedOptions = 1 << 9,
	UIViewKeyframeAnimationOptionCalculationModeLinear = 0 << 10,
	UIViewKeyframeAnimationOptionCalculationModeDiscrete = 1 << 10,
	UIViewKeyframeAnimationOptionCalculationModePaced = 2 << 10,
	UIViewKeyframeAnimationOptionCalculationModeCubic = 3 << 10,
	UIViewKeyframeAnimationOptionCalculationModeCubicPaced = 4 << 10,
};

@interface UIView (UIViewAnimationWithBlocks)
+ (void)animateWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay options:(UIViewAnimationOptions)options animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)animateWithDuration:(NSTimeInterval)duration animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)animateWithDuration:(NSTimeInterval)duration animations:(void (^)(void))animations;
+ (void)animateWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay usingSpringWithDamping:(CGFloat)dampingRatio initialSpringVelocity:(CGFloat)velocity options:(UIViewAnimationOptions)options animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)transitionWithView:(UIView *)view duration:(NSTimeInterval)duration options:(UIViewAnimationOptions)options animations:(void (^ __nullable)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)transitionFromView:(UIView *)fromView toView:(UIView *)toView duration:(NSTimeInterval)duration options:(UIViewAnimationOptions)options completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)performWithoutAnimation:(void (NS_NOESCAPE ^)(void))actionsWithoutAnimation;
+ (void)performSystemAnimation:(UISystemAnimation)animation onViews:(NSArray<__kindof UIView *> *)views options:(UIViewAnimationOptions)options animations:(void (^ __nullable)(void))parallelAnimations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)animateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce initialSpringVelocity:(CGFloat)velocity delay:(NSTimeInterval)delay options:(UIViewAnimationOptions)options animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)animateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
/* For Swift, whose method takes a block that may not be kept. */
+ (void)darlingAnimateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce initialSpringVelocity:(CGFloat)velocity delay:(NSTimeInterval)delay options:(UIViewAnimationOptions)options animations:(void (NS_NOESCAPE ^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)modifyAnimationsWithRepeatCount:(CGFloat)count autoreverses:(BOOL)autoreverses animations:(void (NS_NOESCAPE ^)(void))animations;
@property (class, nonatomic, readonly) BOOL areAnimationsEnabled;
+ (void)setAnimationsEnabled:(BOOL)enabled;
@property (class, nonatomic, readonly) NSTimeInterval inheritedAnimationDuration;
@end

/* The older begin/commit form. */
@interface UIView (UIViewKeyframeAnimations)
+ (void)animateKeyframesWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay options:(UIViewKeyframeAnimationOptions)options animations:(void (^)(void))animations completion:(void (^ __nullable)(BOOL finished))completion;
+ (void)addKeyframeWithRelativeStartTime:(double)frameStartTime relativeDuration:(double)frameDuration animations:(void (^)(void))animations;
@end

@interface UIView (UIViewAnimation)
+ (void)beginAnimations:(nullable NSString *)animationID context:(nullable void *)context;
+ (void)commitAnimations;
+ (void)setAnimationDelegate:(nullable id)delegate;
+ (void)setAnimationDidStopSelector:(nullable SEL)selector;
+ (void)setAnimationDuration:(NSTimeInterval)duration;
+ (void)setAnimationDelay:(NSTimeInterval)delay;
+ (void)setAnimationCurve:(UIViewAnimationCurve)curve;
@end

/* Values observed on macOS 27.3 (Mac Catalyst). */
UIKIT_EXTERN const CGFloat UIViewNoIntrinsicMetric;
UIKIT_EXTERN const CGSize UILayoutFittingCompressedSize;
UIKIT_EXTERN const CGSize UILayoutFittingExpandedSize;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIVIEW_H */
