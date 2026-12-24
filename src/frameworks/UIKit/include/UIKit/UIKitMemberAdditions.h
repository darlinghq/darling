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

#pragma once

/* Members of existing classes, kept apart from the classes' own headers. */

#import <UIKit/UIKit.h>

@class UIDeferredMenuElement, UIEvent, UIGestureRecognizer, UIInputViewController, UIMenuDisplayPreferences, UIPointerLockState,
    UIScrollEdgeEffect, UIScrollEdgeEffectStyle, UIGraphicsImageRendererContext, UIImage, UIColor;

NS_ASSUME_NONNULL_BEGIN

@interface UIScrollEdgeEffectStyle : NSObject
@property (class, nonatomic, readonly) UIScrollEdgeEffectStyle *automaticStyle;
@property (class, nonatomic, readonly) UIScrollEdgeEffectStyle *softStyle;
@property (class, nonatomic, readonly) UIScrollEdgeEffectStyle *hardStyle;
@end

@interface UIScrollEdgeEffect : NSObject
@property (nonatomic, strong) UIScrollEdgeEffectStyle *style;
@property (nonatomic, getter=isHidden) BOOL hidden;
@end

@interface UIScrollEdgeElementContainerInteraction : NSObject <UIInteraction>
@property (nullable, nonatomic, weak) UIScrollView *scrollView;
@property (nonatomic) UIRectEdge edge;
@end

@protocol UIHoverEffect <NSObject>
@end
@interface UIHoverHighlightEffect : NSObject <UIHoverEffect>
+ (instancetype)effect;
@end
@interface UIHoverLiftEffect : NSObject <UIHoverEffect>
+ (instancetype)effect;
@end
@interface UIHoverAutomaticEffect : NSObject <UIHoverEffect>
+ (instancetype)effect;
@end

/* The shape is a UIShape. */
@interface UIHoverStyle : NSObject <NSCopying>
+ (instancetype)styleWithEffect:(id<UIHoverEffect>)effect shape:(nullable id)shape;
+ (instancetype)styleWithShape:(nullable id)shape;
+ (instancetype)automaticStyle;
@property (nonatomic, strong) id<UIHoverEffect> effect;
@property (nullable, nonatomic, strong) id shape;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@end

@interface UIControl (UIKitHandlers)
- (NSArray<NSString *> *)actionsForTarget:(nullable id)target forControlEvent:(UIControlEvents)controlEvent;
- (void)enumerateEventHandlers:(NS_NOESCAPE void (^)(id _Nullable actionHandler, id _Nullable target, SEL _Nullable action, UIControlEvents controlEvents, BOOL *stop))iterator;
@end

@interface UIControl (UIKitToolTip)
@property (nullable, nonatomic, copy) NSString *toolTip;
@property (nullable, nonatomic, readonly, strong) UIToolTipInteraction *toolTipInteraction;
@end

@interface UIImageView (UIKitAnimation)
- (instancetype)initWithImage:(nullable UIImage *)image highlightedImage:(nullable UIImage *)highlightedImage;
@property (nullable, nonatomic, copy) NSArray<UIImage *> *animationImages;
@property (nullable, nonatomic, copy) NSArray<UIImage *> *highlightedAnimationImages;
@property (nonatomic) NSTimeInterval animationDuration;
@property (nonatomic) NSInteger animationRepeatCount;
@property (nonatomic, readonly, getter=isAnimating) BOOL animating;
- (void)startAnimating;
- (void)stopAnimating;
@end

@interface UIWindowScene (UIKitScreenshots)
@property (nullable, nonatomic, readonly) UIScreenshotService *screenshotService;
@end

@interface UIResponder (UIKitAdditions)
- (void)motionBegan:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event;
- (void)motionEnded:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event;
- (void)motionCancelled:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event;
- (void)remoteControlReceivedWithEvent:(nullable UIEvent *)event;
- (void)touchesEstimatedPropertiesUpdated:(NSSet<UITouch *> *)touches;
- (void)reloadInputViews;
+ (void)clearTextInputContextIdentifier:(NSString *)identifier;
- (void)captureTextFromCamera:(nullable id)sender;
- (nullable id)providerForDeferredMenuElement:(UIDeferredMenuElement *)deferredElement;
@property (nonatomic, readonly) UIEditingInteractionConfiguration editingInteractionConfiguration;
@property (nullable, nonatomic, readonly) UIView *inputView;
@property (nullable, nonatomic, readonly) UIView *inputAccessoryView;
@property (nullable, nonatomic, readonly) UIInputViewController *inputViewController;
@property (nullable, nonatomic, readonly) UIInputViewController *inputAccessoryViewController;
@property (nullable, nonatomic, readonly) NSString *textInputContextIdentifier;
@property (nullable, nonatomic, readonly) id textInputMode;
@end

@interface UIEvent (UIKitAdditions)
- (nullable NSSet<UITouch *> *)touchesForGestureRecognizer:(UIGestureRecognizer *)gesture;
- (nullable NSArray<UITouch *> *)coalescedTouchesForTouch:(UITouch *)touch;
- (nullable NSArray<UITouch *> *)predictedTouchesForTouch:(UITouch *)touch;
@end

@interface UITouch (UIKitAdditions)
- (CGPoint)preciseLocationInView:(nullable UIView *)view;
- (CGPoint)precisePreviousLocationInView:(nullable UIView *)view;
- (CGFloat)azimuthAngleInView:(nullable UIView *)view;
- (CGVector)azimuthUnitVectorInView:(nullable UIView *)view;
@property (nonatomic, readonly) CGFloat altitudeAngle;
@property (nonatomic, readonly) CGFloat rollAngle;
@property (nonatomic, readonly) CGFloat majorRadiusTolerance;
@property (nullable, nonatomic, readonly) NSNumber *estimationUpdateIndex;
@property (nonatomic, readonly) UITouchProperties estimatedProperties;
@property (nonatomic, readonly) UITouchProperties estimatedPropertiesExpectingUpdates;
@property (nullable, nonatomic, readonly, copy) NSArray<UIGestureRecognizer *> *gestureRecognizers;
@end

@interface UIPress (UIKitAdditions)
@property (nullable, nonatomic, readonly) NSArray<UIGestureRecognizer *> *gestureRecognizers;
@end

@interface UIPressesEvent (UIKitAdditions)
- (NSSet<UIPress *> *)pressesForGestureRecognizer:(UIGestureRecognizer *)gesture;
@end

@interface UIGestureRecognizer (UIKitAdditions)
- (void)touchesEstimatedPropertiesUpdated:(NSSet<UITouch *> *)touches;
- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event;
- (void)pressesChanged:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event;
- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event;
- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event;
@end

@interface UIHoverGestureRecognizer (UIKitAdditions)
- (CGFloat)azimuthAngleInView:(nullable UIView *)view;
- (CGVector)azimuthUnitVectorInView:(nullable UIView *)view;
@property (nonatomic, readonly) CGFloat altitudeAngle;
@property (nonatomic, readonly) CGFloat rollAngle;
@end

@interface UIWindow (UIKitAdditions)
- (CGRect)convertRect:(CGRect)rect toWindow:(nullable UIWindow *)window;
- (CGRect)convertRect:(CGRect)rect fromWindow:(nullable UIWindow *)window;
@end

@interface UIScreen (UIKitAdditions)
@property (nonatomic) UIScreenOverscanCompensation overscanCompensation;
@property (nonatomic, readonly) UIEdgeInsets overscanCompensationInsets;
@property (nonatomic, readonly) UIScreenReferenceDisplayModeStatus referenceDisplayModeStatus;
@property (nullable, nonatomic, readonly) UIView *focusedView;
@property (nonatomic, readonly) BOOL supportsFocus;
@end

@interface UIScene (UIKitAdditions)
@property (nullable, nonatomic, readonly) UIPointerLockState *pointerLockState;
@end

@interface UIGraphicsRendererFormat (UIKitAdditions)
+ (instancetype)preferredFormat;
@end

@interface UIGraphicsImageRendererFormat (UIKitAdditions)
+ (instancetype)formatForTraitCollection:(UITraitCollection *)traitCollection;
@property (nonatomic) BOOL prefersExtendedRange;
@property (nonatomic, readonly) BOOL supportsHighDynamicRange;
@property (nonatomic) UIGraphicsImageRendererFormatRange preferredRange;
@end

@interface UIGraphicsRendererContext (UIKitAdditions)
- (void)fillRect:(CGRect)rect blendMode:(CGBlendMode)blendMode;
- (void)strokeRect:(CGRect)rect blendMode:(CGBlendMode)blendMode;
@end

@interface UIGraphicsImageRenderer (UIKitAdditions)
- (NSData *)JPEGDataWithCompressionQuality:(CGFloat)compressionQuality actions:(NS_NOESCAPE void (^)(UIGraphicsImageRendererContext *rendererContext))actions;
@end

@interface UIControl (UIKitAdditions)
@property (nonatomic) UIControlContentHorizontalAlignment contentHorizontalAlignment;
@property (nonatomic) UIControlContentVerticalAlignment contentVerticalAlignment;
- (void)performPrimaryAction;
@property (nonatomic, readonly) UIControlContentHorizontalAlignment effectiveContentHorizontalAlignment;
@property (nonatomic, getter=isSymbolAnimationEnabled) BOOL symbolAnimationEnabled;
@end

@interface UIDatePicker (UIKitAdditions)
@property (nonatomic) BOOL roundsToMinuteInterval;
@end

@interface UISlider (UIKitAdditions)
- (void)setMinimumTrackImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)minimumTrackImageForState:(UIControlState)state;
@property (nonatomic, readonly) UIImage *currentMinimumTrackImage;
- (void)setMaximumTrackImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)maximumTrackImageForState:(UIControlState)state;
@property (nonatomic, readonly) UIImage *currentMaximumTrackImage;
@property (nonatomic, readonly) UIImage *currentThumbImage;
- (CGRect)minimumValueImageRectForBounds:(CGRect)bounds;
- (CGRect)maximumValueImageRectForBounds:(CGRect)bounds;
@property (nonatomic) UISliderStyle sliderStyle;
@property (nonatomic) UIBehavioralStyle preferredBehavioralStyle;
@property (nonatomic, readonly) UIBehavioralStyle behavioralStyle;
@end

@interface UIStepper (UIKitAdditions)
- (void)setBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)backgroundImageForState:(UIControlState)state;
- (void)setIncrementImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)incrementImageForState:(UIControlState)state;
- (void)setDecrementImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)decrementImageForState:(UIControlState)state;
- (void)setDividerImage:(nullable UIImage *)image forLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right;
- (nullable UIImage *)dividerImageForLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right;
@end

@interface UILabel (UIKitAdditions)
@property (nullable, nonatomic, strong) UIColor *shadowColor;
@property (nonatomic) UILabelVibrancy preferredVibrancy;
@property (nonatomic) BOOL adjustsFontSizeToFitWidth;
@property (nonatomic) BOOL allowsDefaultTighteningForTruncation;
@property (nonatomic) NSInteger lineBreakStrategy;
@property (nonatomic) BOOL showsExpansionTextWhenTruncated;
@property (nonatomic) CGFloat minimumFontSize;
@property (nonatomic) BOOL adjustsLetterSpacingToFitWidth;
@property (nullable, nonatomic, copy) NSAttributedString *attributedText;
@end

@interface UIScrollView (UIKitAdditions)
- (void)adjustedContentInsetDidChange;
- (void)withScrollIndicatorsShownForContentOffsetChanges:(NS_NOESCAPE void (^)(void))changes;
- (BOOL)touchesShouldBegin:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event inContentView:(UIView *)view;
- (BOOL)touchesShouldCancelInContentView:(UIView *)view;
- (void)stopScrollingAndZooming;
@property (nonatomic) CGPoint contentAlignmentPoint;
@property (nonatomic) BOOL automaticallyAdjustsScrollIndicatorInsets;
@property (nonatomic) BOOL bouncesHorizontally;
@property (nonatomic) BOOL bouncesVertically;
@property (nonatomic) BOOL transfersHorizontalScrollingToParent;
@property (nonatomic) BOOL transfersVerticalScrollingToParent;
@property (nonatomic) BOOL allowsKeyboardScrolling;
@property (nonatomic) UIScrollViewIndexDisplayMode indexDisplayMode;
@property (nonatomic, readonly, getter=isScrollAnimating) BOOL scrollAnimating;
@property (nonatomic, readonly, getter=isZoomBouncing) BOOL zoomBouncing;
@property (nonatomic, readonly, getter=isZoomAnimating) BOOL zoomAnimating;
@property (nullable, nonatomic, readonly) UIPinchGestureRecognizer *pinchGestureRecognizer;
@property (nonatomic, readonly) UIPanGestureRecognizer *panGestureRecognizer;
@property (nonatomic, readonly) UIGestureRecognizer *directionalPressGestureRecognizer;
@property (nonatomic, readonly) UIScrollEdgeEffect *topEdgeEffect;
@property (nonatomic, readonly) UIScrollEdgeEffect *leftEdgeEffect;
@property (nonatomic, readonly) UIScrollEdgeEffect *bottomEdgeEffect;
@property (nonatomic, readonly) UIScrollEdgeEffect *rightEdgeEffect;
@end

@interface UIImageView (UIKitAdditions)
- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition;
- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition options:(id)options;
- (void)addSymbolEffect:(id)effect;
- (void)addSymbolEffect:(id)effect options:(id)options;
- (void)addSymbolEffect:(id)effect options:(id)options animated:(BOOL)animated;
- (void)removeSymbolEffectOfType:(id)effect;
- (void)removeSymbolEffectOfType:(id)effect options:(id)options;
- (void)removeSymbolEffectOfType:(id)effect options:(id)options animated:(BOOL)animated;
- (void)removeAllSymbolEffects;
- (void)removeAllSymbolEffectsWithOptions:(id)options;
- (void)removeAllSymbolEffectsWithOptions:(id)options animated:(BOOL)animated;
@property (nonatomic) UIImageDynamicRange preferredImageDynamicRange;
@property (nonatomic, readonly) UIImageDynamicRange imageDynamicRange;
@end

@interface UIMenu (UIKitAdditions)
@property (nonatomic) UIMenuElementSize preferredElementSize;
@property (nullable, nonatomic, copy) UIMenuDisplayPreferences *displayPreferences;
@end

@interface UIMenuController (UIKitAdditions)
@property (nonatomic) UIMenuControllerArrowDirection arrowDirection;
@end

@interface UIContextMenuConfiguration (UIKitAdditions)
@property (nullable, nonatomic, copy) NSSet *secondaryItemIdentifiers;
@property (nonatomic) NSInteger badgeCount;
@property (nonatomic) UIContextMenuConfigurationElementOrder preferredMenuElementOrder;
@end

@interface UIContextMenuInteraction (UIKitAdditions)
@property (nonatomic, readonly) UIContextMenuInteractionAppearance menuAppearance;
@end

@interface UIEditMenuConfiguration (UIKitAdditions)
@property (nonatomic) UIEditMenuArrowDirection preferredArrowDirection;
@end

@interface UIDropInteraction (UIKitAdditions)
@property (nonatomic) BOOL allowsSimultaneousDropSessions;
@end

@interface UIDropProposal (UIKitAdditions)
@property (nonatomic, getter=isPrecise) BOOL precise;
@end

@interface UIDragInteraction (UIKitAdditions)
@property (nonatomic) BOOL allowsSimultaneousRecognitionDuringLift;
@end

@interface UIDragItem (UIKitAdditions)
@property (nullable, nonatomic, copy) id previewProvider;
- (void)setNeedsDropPreviewUpdate;
@end

@interface UIPointerRegion (UIKitAdditions)
@property (nonatomic) UIAxis latchingAxes;
@end

@interface UIPreviewParameters (UIKitAdditions)
- (instancetype)initWithTextLineRects:(NSArray<NSValue *> *)textLineRects;
@end

NS_ASSUME_NONNULL_END
