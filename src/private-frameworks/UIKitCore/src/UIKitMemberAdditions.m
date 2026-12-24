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


#import <UIKit/UIKit.h>
#import <objc/runtime.h>

/* Values with no behaviour behind them yet are only stored (or are the fixed
 * answer for a Mac: no Pencil, no overscan, no focus engine, no HDR). */

static char UISlider_minimumTrackImage, UISlider_maximumTrackImage, UIStepper_backgroundImage, UIStepper_incrementImage, UIStepper_decrementImage, UIStepper_dividerImage;

static void setStateImage(id object, const void *key, UIImage *image, NSUInteger state)
{
	NSMutableDictionary *map = objc_getAssociatedObject(object, key);
	if (map == nil) {
		map = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(object, key, map, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	if (image != nil)
		map[@(state)] = image;
	else
		[map removeObjectForKey:@(state)];
}

/* A state without its own image uses the normal one. */
static UIImage *stateImage(id object, const void *key, NSUInteger state)
{
	NSDictionary *map = objc_getAssociatedObject(object, key);
	return map[@(state)] ?: map[@(UIControlStateNormal)];
}

static UIScrollEdgeEffect *edgeEffect(UIScrollView *view, const void *key)
{
	UIScrollEdgeEffect *effect = objc_getAssociatedObject(view, key);
	if (effect == nil) {
		effect = [[UIScrollEdgeEffect alloc] init];
		objc_setAssociatedObject(view, key, effect, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return effect;
}

@implementation UIResponder (UIKitAdditions)

- (void)motionBegan:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event
{
	[self.nextResponder motionBegan:motion withEvent:event];
}

- (void)motionEnded:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event
{
	[self.nextResponder motionEnded:motion withEvent:event];
}

- (void)motionCancelled:(UIEventSubtype)motion withEvent:(nullable UIEvent *)event
{
	[self.nextResponder motionCancelled:motion withEvent:event];
}

- (void)remoteControlReceivedWithEvent:(nullable UIEvent *)event
{
	[self.nextResponder remoteControlReceivedWithEvent:event];
}

- (void)touchesEstimatedPropertiesUpdated:(NSSet<UITouch *> *)touches
{
	[self.nextResponder touchesEstimatedPropertiesUpdated:touches];
}

- (void)reloadInputViews
{
}

+ (void)clearTextInputContextIdentifier:(NSString *)identifier
{
}

- (void)captureTextFromCamera:(nullable id)sender
{
}

- (nullable id)providerForDeferredMenuElement:(UIDeferredMenuElement *)deferredElement
{
	return nil;
}

- (UIEditingInteractionConfiguration)editingInteractionConfiguration { return UIEditingInteractionConfigurationDefault; }

- (UIView *)inputView { return nil; }

- (UIView *)inputAccessoryView { return nil; }

- (UIInputViewController *)inputViewController { return nil; }

- (UIInputViewController *)inputAccessoryViewController { return nil; }

- (NSString *)textInputContextIdentifier { return nil; }

- (id)textInputMode { return nil; }

@end

@implementation UIEvent (UIKitAdditions)

- (nullable NSSet<UITouch *> *)touchesForGestureRecognizer:(UIGestureRecognizer *)gesture
{
	NSMutableSet *touches = [NSMutableSet set];
	for (UITouch *touch in self.allTouches) {
		if ([touch.gestureRecognizers containsObject:gesture])
			[touches addObject:touch];
	}
	return touches;
}

- (nullable NSArray<UITouch *> *)coalescedTouchesForTouch:(UITouch *)touch
{
	return @[touch];
}

- (nullable NSArray<UITouch *> *)predictedTouchesForTouch:(UITouch *)touch
{
	return @[];
}

@end

@implementation UITouch (UIKitAdditions)

- (CGPoint)preciseLocationInView:(nullable UIView *)view
{
	return [self locationInView:view];
}

- (CGPoint)precisePreviousLocationInView:(nullable UIView *)view
{
	return [self previousLocationInView:view];
}

- (CGFloat)azimuthAngleInView:(nullable UIView *)view
{
	return 0;
}

- (CGVector)azimuthUnitVectorInView:(nullable UIView *)view
{
	return (CGVector){1, 0};
}

- (CGFloat)altitudeAngle { return M_PI_2; }

- (CGFloat)rollAngle { return 0; }

- (CGFloat)majorRadiusTolerance { return 0; }

- (NSNumber *)estimationUpdateIndex { return nil; }

- (UITouchProperties)estimatedProperties { return 0; }

- (UITouchProperties)estimatedPropertiesExpectingUpdates { return 0; }

/* The recognizers of the touched view and of its ancestors. */
- (NSArray<UIGestureRecognizer *> *)gestureRecognizers
{
	NSMutableArray *recognizers = [NSMutableArray array];
	for (UIView *view = self.view; view != nil; view = view.superview)
		[recognizers addObjectsFromArray:view.gestureRecognizers ?: @[]];
	return recognizers;
}

@end

@implementation UIPress (UIKitAdditions)

- (NSArray<UIGestureRecognizer *> *)gestureRecognizers { return nil; }

@end

@implementation UIPressesEvent (UIKitAdditions)

- (NSSet<UIPress *> *)pressesForGestureRecognizer:(UIGestureRecognizer *)gesture
{
	return [NSSet set];
}

@end

@implementation UIGestureRecognizer (UIKitAdditions)

- (void)touchesEstimatedPropertiesUpdated:(NSSet<UITouch *> *)touches
{
}

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
}

- (void)pressesChanged:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
}

- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
}

- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(UIPressesEvent *)event
{
}

@end

@implementation UIHoverGestureRecognizer (UIKitAdditions)

- (CGFloat)azimuthAngleInView:(nullable UIView *)view
{
	return 0;
}

- (CGVector)azimuthUnitVectorInView:(nullable UIView *)view
{
	return (CGVector){1, 0};
}

- (CGFloat)altitudeAngle { return M_PI_2; }

- (CGFloat)rollAngle { return 0; }

@end

@implementation UIWindow (UIKitAdditions)

- (CGRect)convertRect:(CGRect)rect toWindow:(nullable UIWindow *)window
{
	return [self convertRect:rect toView:window];
}

- (CGRect)convertRect:(CGRect)rect fromWindow:(nullable UIWindow *)window
{
	return [self convertRect:rect fromView:window];
}

@end

@implementation UIScreen (UIKitAdditions)

static char UIScreen_overscanCompensation_key;
- (UIScreenOverscanCompensation)overscanCompensation
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScreen_overscanCompensation_key);
	return value != nil ? (UIScreenOverscanCompensation)value.integerValue : UIScreenOverscanCompensationScale;
}
- (void)setOverscanCompensation:(UIScreenOverscanCompensation)value
{
	objc_setAssociatedObject(self, &UIScreen_overscanCompensation_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIEdgeInsets)overscanCompensationInsets { return UIEdgeInsetsZero; }

- (UIScreenReferenceDisplayModeStatus)referenceDisplayModeStatus { return UIScreenReferenceDisplayModeStatusNotSupported; }

- (UIView *)focusedView { return nil; }

- (BOOL)supportsFocus { return NO; }

@end

@implementation UIScene (UIKitAdditions)

- (UIPointerLockState *)pointerLockState { return nil; }

@end

@implementation UIGraphicsRendererFormat (UIKitAdditions)

+ (instancetype)preferredFormat
{
	return [self defaultFormat];
}

@end

@implementation UIGraphicsImageRendererFormat (UIKitAdditions)

+ (instancetype)formatForTraitCollection:(UITraitCollection *)traitCollection
{
	UIGraphicsImageRendererFormat *format = [self preferredFormat];
	if (traitCollection.displayScale > 0)
		format.scale = traitCollection.displayScale;
	return format;
}

static char UIGraphicsImageRendererFormat_prefersExtendedRange_key;
- (BOOL)prefersExtendedRange
{
	NSNumber *value = objc_getAssociatedObject(self, &UIGraphicsImageRendererFormat_prefersExtendedRange_key);
	return value != nil ? (BOOL)value.boolValue : 0;
}
- (void)setPrefersExtendedRange:(BOOL)value
{
	objc_setAssociatedObject(self, &UIGraphicsImageRendererFormat_prefersExtendedRange_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (BOOL)supportsHighDynamicRange { return NO; }

static char UIGraphicsImageRendererFormat_preferredRange_key;
- (UIGraphicsImageRendererFormatRange)preferredRange
{
	NSNumber *value = objc_getAssociatedObject(self, &UIGraphicsImageRendererFormat_preferredRange_key);
	return value != nil ? (UIGraphicsImageRendererFormatRange)value.integerValue : 0;
}
- (void)setPreferredRange:(UIGraphicsImageRendererFormatRange)value
{
	objc_setAssociatedObject(self, &UIGraphicsImageRendererFormat_preferredRange_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIGraphicsRendererContext (UIKitAdditions)

- (void)fillRect:(CGRect)rect blendMode:(CGBlendMode)blendMode
{
	CGContextRef context = self.CGContext;
	CGContextSaveGState(context);
	CGContextSetBlendMode(context, blendMode);
	CGContextFillRect(context, rect);
	CGContextRestoreGState(context);
}

- (void)strokeRect:(CGRect)rect blendMode:(CGBlendMode)blendMode
{
	CGContextRef context = self.CGContext;
	CGContextSaveGState(context);
	CGContextSetBlendMode(context, blendMode);
	CGContextStrokeRect(context, rect);
	CGContextRestoreGState(context);
}

@end

@implementation UIGraphicsImageRenderer (UIKitAdditions)

- (NSData *)JPEGDataWithCompressionQuality:(CGFloat)compressionQuality actions:(NS_NOESCAPE void (^)(UIGraphicsImageRendererContext *rendererContext))actions
{
	return UIImageJPEGRepresentation([self imageWithActions:actions], compressionQuality);
}

@end

@implementation UIControl (UIKitAdditions)

- (void)performPrimaryAction
{
	if (self.enabled)
		[self sendActionsForControlEvents:UIControlEventPrimaryActionTriggered];
}

static char UIControl_contentHorizontalAlignment_key;
- (UIControlContentHorizontalAlignment)contentHorizontalAlignment { return [objc_getAssociatedObject(self, &UIControl_contentHorizontalAlignment_key) integerValue]; }
- (void)setContentHorizontalAlignment:(UIControlContentHorizontalAlignment)value
{
	objc_setAssociatedObject(self, &UIControl_contentHorizontalAlignment_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIControl_contentVerticalAlignment_key;
- (UIControlContentVerticalAlignment)contentVerticalAlignment { return [objc_getAssociatedObject(self, &UIControl_contentVerticalAlignment_key) integerValue]; }
- (void)setContentVerticalAlignment:(UIControlContentVerticalAlignment)value
{
	objc_setAssociatedObject(self, &UIControl_contentVerticalAlignment_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

/* Left-to-right: leading is left and trailing is right. */
- (UIControlContentHorizontalAlignment)effectiveContentHorizontalAlignment
{
	UIControlContentHorizontalAlignment alignment = self.contentHorizontalAlignment;
	if (alignment == UIControlContentHorizontalAlignmentLeading)
		return UIControlContentHorizontalAlignmentLeft;
	if (alignment == UIControlContentHorizontalAlignmentTrailing)
		return UIControlContentHorizontalAlignmentRight;
	return alignment;
}

static char UIControl_symbolAnimationEnabled_key;
- (BOOL)isSymbolAnimationEnabled
{
	NSNumber *value = objc_getAssociatedObject(self, &UIControl_symbolAnimationEnabled_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setSymbolAnimationEnabled:(BOOL)value
{
	objc_setAssociatedObject(self, &UIControl_symbolAnimationEnabled_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIDatePicker (UIKitAdditions)

static char UIDatePicker_roundsToMinuteInterval_key;
- (BOOL)roundsToMinuteInterval
{
	NSNumber *value = objc_getAssociatedObject(self, &UIDatePicker_roundsToMinuteInterval_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setRoundsToMinuteInterval:(BOOL)value
{
	objc_setAssociatedObject(self, &UIDatePicker_roundsToMinuteInterval_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UISlider (UIKitAdditions)

- (void)setMinimumTrackImage:(nullable UIImage *)image forState:(UIControlState)state
{
	setStateImage(self, &UISlider_minimumTrackImage, image, state);
}

- (nullable UIImage *)minimumTrackImageForState:(UIControlState)state
{
	return stateImage(self, &UISlider_minimumTrackImage, state);
}

- (UIImage *)currentMinimumTrackImage { return stateImage(self, &UISlider_minimumTrackImage, self.state); }

- (void)setMaximumTrackImage:(nullable UIImage *)image forState:(UIControlState)state
{
	setStateImage(self, &UISlider_maximumTrackImage, image, state);
}

- (nullable UIImage *)maximumTrackImageForState:(UIControlState)state
{
	return stateImage(self, &UISlider_maximumTrackImage, state);
}

- (UIImage *)currentMaximumTrackImage { return stateImage(self, &UISlider_maximumTrackImage, self.state); }

- (UIImage *)currentThumbImage { return [self thumbImageForState:self.state]; }

- (CGRect)minimumValueImageRectForBounds:(CGRect)bounds
{
	CGSize size = self.minimumValueImage.size;
	return CGRectMake(CGRectGetMinX(bounds), CGRectGetMidY(bounds) - size.height / 2, size.width, size.height);
}

- (CGRect)maximumValueImageRectForBounds:(CGRect)bounds
{
	CGSize size = self.maximumValueImage.size;
	return CGRectMake(CGRectGetMaxX(bounds) - size.width, CGRectGetMidY(bounds) - size.height / 2, size.width, size.height);
}

static char UISlider_sliderStyle_key;
- (UISliderStyle)sliderStyle
{
	NSNumber *value = objc_getAssociatedObject(self, &UISlider_sliderStyle_key);
	return value != nil ? (UISliderStyle)value.integerValue : 0;
}
- (void)setSliderStyle:(UISliderStyle)value
{
	objc_setAssociatedObject(self, &UISlider_sliderStyle_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UISlider_preferredBehavioralStyle_key;
- (UIBehavioralStyle)preferredBehavioralStyle
{
	NSNumber *value = objc_getAssociatedObject(self, &UISlider_preferredBehavioralStyle_key);
	return value != nil ? (UIBehavioralStyle)value.integerValue : 0;
}
- (void)setPreferredBehavioralStyle:(UIBehavioralStyle)value
{
	objc_setAssociatedObject(self, &UISlider_preferredBehavioralStyle_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIBehavioralStyle)behavioralStyle { return UIBehavioralStyleMac; }

@end

@implementation UIStepper (UIKitAdditions)

- (void)setBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state
{
	setStateImage(self, &UIStepper_backgroundImage, image, state);
}

- (nullable UIImage *)backgroundImageForState:(UIControlState)state
{
	return stateImage(self, &UIStepper_backgroundImage, state);
}

- (void)setIncrementImage:(nullable UIImage *)image forState:(UIControlState)state
{
	setStateImage(self, &UIStepper_incrementImage, image, state);
}

- (nullable UIImage *)incrementImageForState:(UIControlState)state
{
	return stateImage(self, &UIStepper_incrementImage, state);
}

- (void)setDecrementImage:(nullable UIImage *)image forState:(UIControlState)state
{
	setStateImage(self, &UIStepper_decrementImage, image, state);
}

- (nullable UIImage *)decrementImageForState:(UIControlState)state
{
	return stateImage(self, &UIStepper_decrementImage, state);
}

- (void)setDividerImage:(nullable UIImage *)image forLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right
{
	setStateImage(self, &UIStepper_dividerImage, image, left | (right << 16));
}

- (nullable UIImage *)dividerImageForLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right
{
	return stateImage(self, &UIStepper_dividerImage, left | (right << 16));
}

@end

@implementation UILabel (UIKitAdditions)

static char UILabel_shadowColor_key;
- (UIColor *)shadowColor { return objc_getAssociatedObject(self, &UILabel_shadowColor_key); }
- (void)setShadowColor:(UIColor *)value
{
	objc_setAssociatedObject(self, &UILabel_shadowColor_key, value, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_preferredVibrancy_key;
- (UILabelVibrancy)preferredVibrancy
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_preferredVibrancy_key);
	return value != nil ? (UILabelVibrancy)value.integerValue : 0;
}
- (void)setPreferredVibrancy:(UILabelVibrancy)value
{
	objc_setAssociatedObject(self, &UILabel_preferredVibrancy_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_adjustsFontSizeToFitWidth_key;
- (BOOL)adjustsFontSizeToFitWidth
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_adjustsFontSizeToFitWidth_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setAdjustsFontSizeToFitWidth:(BOOL)value
{
	objc_setAssociatedObject(self, &UILabel_adjustsFontSizeToFitWidth_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_allowsDefaultTighteningForTruncation_key;
- (BOOL)allowsDefaultTighteningForTruncation
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_allowsDefaultTighteningForTruncation_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setAllowsDefaultTighteningForTruncation:(BOOL)value
{
	objc_setAssociatedObject(self, &UILabel_allowsDefaultTighteningForTruncation_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_lineBreakStrategy_key;
- (NSInteger)lineBreakStrategy
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_lineBreakStrategy_key);
	return value != nil ? (NSInteger)value.integerValue : 0;
}
- (void)setLineBreakStrategy:(NSInteger)value
{
	objc_setAssociatedObject(self, &UILabel_lineBreakStrategy_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_showsExpansionTextWhenTruncated_key;
- (BOOL)showsExpansionTextWhenTruncated
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_showsExpansionTextWhenTruncated_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setShowsExpansionTextWhenTruncated:(BOOL)value
{
	objc_setAssociatedObject(self, &UILabel_showsExpansionTextWhenTruncated_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_minimumFontSize_key;
- (CGFloat)minimumFontSize
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_minimumFontSize_key);
	return value != nil ? (CGFloat)value.doubleValue : 0;
}
- (void)setMinimumFontSize:(CGFloat)value
{
	objc_setAssociatedObject(self, &UILabel_minimumFontSize_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UILabel_adjustsLetterSpacingToFitWidth_key;
- (BOOL)adjustsLetterSpacingToFitWidth
{
	NSNumber *value = objc_getAssociatedObject(self, &UILabel_adjustsLetterSpacingToFitWidth_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setAdjustsLetterSpacingToFitWidth:(BOOL)value
{
	objc_setAssociatedObject(self, &UILabel_adjustsLetterSpacingToFitWidth_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

/* The string is drawn with the label's own attributes; the run attributes are
 * kept and returned as long as the text is unchanged. */
static char attributedTextKey;
- (NSAttributedString *)attributedText
{
	NSAttributedString *stored = objc_getAssociatedObject(self, &attributedTextKey);
	if (stored != nil && [stored.string isEqualToString:self.text ?: @""])
		return stored;
	return self.text != nil ? [[NSAttributedString alloc] initWithString:self.text] : nil;
}
- (void)setAttributedText:(NSAttributedString *)text
{
	objc_setAssociatedObject(self, &attributedTextKey, text, OBJC_ASSOCIATION_COPY_NONATOMIC);
	self.text = text.string;
}

@end

@implementation UIScrollView (UIKitAdditions)

- (void)adjustedContentInsetDidChange
{
}

- (void)withScrollIndicatorsShownForContentOffsetChanges:(NS_NOESCAPE void (^)(void))changes
{
	changes();
}

- (BOOL)touchesShouldBegin:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event inContentView:(UIView *)view
{
	return YES;
}

- (BOOL)touchesShouldCancelInContentView:(UIView *)view
{
	return ![view isKindOfClass:[UIControl class]];
}

- (void)stopScrollingAndZooming
{
	[self setContentOffset:self.contentOffset animated:NO];
}

static char UIScrollView_contentAlignmentPoint_key;
- (CGPoint)contentAlignmentPoint { return [objc_getAssociatedObject(self, &UIScrollView_contentAlignmentPoint_key) CGPointValue]; }
- (void)setContentAlignmentPoint:(CGPoint)value
{
	objc_setAssociatedObject(self, &UIScrollView_contentAlignmentPoint_key, [NSValue valueWithCGPoint:value], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_automaticallyAdjustsScrollIndicatorInsets_key;
- (BOOL)automaticallyAdjustsScrollIndicatorInsets
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_automaticallyAdjustsScrollIndicatorInsets_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setAutomaticallyAdjustsScrollIndicatorInsets:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_automaticallyAdjustsScrollIndicatorInsets_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_bouncesHorizontally_key;
- (BOOL)bouncesHorizontally
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_bouncesHorizontally_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setBouncesHorizontally:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_bouncesHorizontally_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_bouncesVertically_key;
- (BOOL)bouncesVertically
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_bouncesVertically_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setBouncesVertically:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_bouncesVertically_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_transfersHorizontalScrollingToParent_key;
- (BOOL)transfersHorizontalScrollingToParent
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_transfersHorizontalScrollingToParent_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setTransfersHorizontalScrollingToParent:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_transfersHorizontalScrollingToParent_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_transfersVerticalScrollingToParent_key;
- (BOOL)transfersVerticalScrollingToParent
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_transfersVerticalScrollingToParent_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setTransfersVerticalScrollingToParent:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_transfersVerticalScrollingToParent_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_allowsKeyboardScrolling_key;
- (BOOL)allowsKeyboardScrolling
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_allowsKeyboardScrolling_key);
	return value != nil ? (BOOL)value.boolValue : YES;
}
- (void)setAllowsKeyboardScrolling:(BOOL)value
{
	objc_setAssociatedObject(self, &UIScrollView_allowsKeyboardScrolling_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIScrollView_indexDisplayMode_key;
- (UIScrollViewIndexDisplayMode)indexDisplayMode
{
	NSNumber *value = objc_getAssociatedObject(self, &UIScrollView_indexDisplayMode_key);
	return value != nil ? (UIScrollViewIndexDisplayMode)value.integerValue : 0;
}
- (void)setIndexDisplayMode:(UIScrollViewIndexDisplayMode)value
{
	objc_setAssociatedObject(self, &UIScrollView_indexDisplayMode_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (BOOL)isScrollAnimating { return NO; }

- (BOOL)isZoomBouncing { return NO; }

- (BOOL)isZoomAnimating { return NO; }

- (UIPinchGestureRecognizer *)pinchGestureRecognizer { return nil; }

/* Darling scrolls without recognizers; this one exists for callers that relate
 * their own recognizers to it, and is not attached to the view. */
static char panGestureRecognizerKey;
- (UIPanGestureRecognizer *)panGestureRecognizer
{
	UIPanGestureRecognizer *recognizer = objc_getAssociatedObject(self, &panGestureRecognizerKey);
	if (recognizer == nil) {
		recognizer = [[UIPanGestureRecognizer alloc] init];
		objc_setAssociatedObject(self, &panGestureRecognizerKey, recognizer, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return recognizer;
}

/* Darling scrolls without recognizers; this one exists for callers that relate
 * their own recognizers to it, and is not attached to the view. */
static char directionalPressGestureRecognizerKey;
- (UIGestureRecognizer *)directionalPressGestureRecognizer
{
	UIGestureRecognizer *recognizer = objc_getAssociatedObject(self, &directionalPressGestureRecognizerKey);
	if (recognizer == nil) {
		recognizer = [[UIPanGestureRecognizer alloc] init];
		objc_setAssociatedObject(self, &directionalPressGestureRecognizerKey, recognizer, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return recognizer;
}

- (UIScrollEdgeEffect *)topEdgeEffect { static char key; return edgeEffect(self, &key); }

- (UIScrollEdgeEffect *)leftEdgeEffect { static char key; return edgeEffect(self, &key); }

- (UIScrollEdgeEffect *)bottomEdgeEffect { static char key; return edgeEffect(self, &key); }

- (UIScrollEdgeEffect *)rightEdgeEffect { static char key; return edgeEffect(self, &key); }

@end

@implementation UIImageView (UIKitAdditions)

- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition
{
	self.image = symbolImage;
}

- (void)setSymbolImage:(UIImage *)symbolImage withContentTransition:(id)transition options:(id)options
{
	self.image = symbolImage;
}

- (void)addSymbolEffect:(id)effect
{
}

- (void)addSymbolEffect:(id)effect options:(id)options
{
}

- (void)addSymbolEffect:(id)effect options:(id)options animated:(BOOL)animated
{
}

- (void)removeSymbolEffectOfType:(id)effect
{
}

- (void)removeSymbolEffectOfType:(id)effect options:(id)options
{
}

- (void)removeSymbolEffectOfType:(id)effect options:(id)options animated:(BOOL)animated
{
}

- (void)removeAllSymbolEffects
{
}

- (void)removeAllSymbolEffectsWithOptions:(id)options
{
}

- (void)removeAllSymbolEffectsWithOptions:(id)options animated:(BOOL)animated
{
}

static char UIImageView_preferredImageDynamicRange_key;
- (UIImageDynamicRange)preferredImageDynamicRange
{
	NSNumber *value = objc_getAssociatedObject(self, &UIImageView_preferredImageDynamicRange_key);
	return value != nil ? (UIImageDynamicRange)value.integerValue : UIImageDynamicRangeUnspecified;
}
- (void)setPreferredImageDynamicRange:(UIImageDynamicRange)value
{
	objc_setAssociatedObject(self, &UIImageView_preferredImageDynamicRange_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UIImageDynamicRange)imageDynamicRange { return UIImageDynamicRangeStandard; }

@end

@implementation UIMenu (UIKitAdditions)

static char UIMenu_preferredElementSize_key;
- (UIMenuElementSize)preferredElementSize
{
	NSNumber *value = objc_getAssociatedObject(self, &UIMenu_preferredElementSize_key);
	return value != nil ? (UIMenuElementSize)value.integerValue : UIMenuElementSizeAutomatic;
}
- (void)setPreferredElementSize:(UIMenuElementSize)value
{
	objc_setAssociatedObject(self, &UIMenu_preferredElementSize_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIMenu_displayPreferences_key;
- (UIMenuDisplayPreferences *)displayPreferences { return objc_getAssociatedObject(self, &UIMenu_displayPreferences_key); }
- (void)setDisplayPreferences:(UIMenuDisplayPreferences *)value
{
	objc_setAssociatedObject(self, &UIMenu_displayPreferences_key, value, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

@end

@implementation UIMenuController (UIKitAdditions)

static char UIMenuController_arrowDirection_key;
- (UIMenuControllerArrowDirection)arrowDirection
{
	NSNumber *value = objc_getAssociatedObject(self, &UIMenuController_arrowDirection_key);
	return value != nil ? (UIMenuControllerArrowDirection)value.integerValue : 0;
}
- (void)setArrowDirection:(UIMenuControllerArrowDirection)value
{
	objc_setAssociatedObject(self, &UIMenuController_arrowDirection_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIContextMenuConfiguration (UIKitAdditions)

static char UIContextMenuConfiguration_secondaryItemIdentifiers_key;
- (NSSet *)secondaryItemIdentifiers { return objc_getAssociatedObject(self, &UIContextMenuConfiguration_secondaryItemIdentifiers_key); }
- (void)setSecondaryItemIdentifiers:(NSSet *)value
{
	objc_setAssociatedObject(self, &UIContextMenuConfiguration_secondaryItemIdentifiers_key, value, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

static char UIContextMenuConfiguration_badgeCount_key;
- (NSInteger)badgeCount
{
	NSNumber *value = objc_getAssociatedObject(self, &UIContextMenuConfiguration_badgeCount_key);
	return value != nil ? (NSInteger)value.integerValue : 0;
}
- (void)setBadgeCount:(NSInteger)value
{
	objc_setAssociatedObject(self, &UIContextMenuConfiguration_badgeCount_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static char UIContextMenuConfiguration_preferredMenuElementOrder_key;
- (UIContextMenuConfigurationElementOrder)preferredMenuElementOrder
{
	NSNumber *value = objc_getAssociatedObject(self, &UIContextMenuConfiguration_preferredMenuElementOrder_key);
	return value != nil ? (UIContextMenuConfigurationElementOrder)value.integerValue : UIContextMenuConfigurationElementOrderPriority;
}
- (void)setPreferredMenuElementOrder:(UIContextMenuConfigurationElementOrder)value
{
	objc_setAssociatedObject(self, &UIContextMenuConfiguration_preferredMenuElementOrder_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIContextMenuInteraction (UIKitAdditions)

- (UIContextMenuInteractionAppearance)menuAppearance { return UIContextMenuInteractionAppearanceCompact; }

@end

@implementation UIEditMenuConfiguration (UIKitAdditions)

static char UIEditMenuConfiguration_preferredArrowDirection_key;
- (UIEditMenuArrowDirection)preferredArrowDirection
{
	NSNumber *value = objc_getAssociatedObject(self, &UIEditMenuConfiguration_preferredArrowDirection_key);
	return value != nil ? (UIEditMenuArrowDirection)value.integerValue : 0;
}
- (void)setPreferredArrowDirection:(UIEditMenuArrowDirection)value
{
	objc_setAssociatedObject(self, &UIEditMenuConfiguration_preferredArrowDirection_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIDropInteraction (UIKitAdditions)

static char UIDropInteraction_allowsSimultaneousDropSessions_key;
- (BOOL)allowsSimultaneousDropSessions
{
	NSNumber *value = objc_getAssociatedObject(self, &UIDropInteraction_allowsSimultaneousDropSessions_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setAllowsSimultaneousDropSessions:(BOOL)value
{
	objc_setAssociatedObject(self, &UIDropInteraction_allowsSimultaneousDropSessions_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIDropProposal (UIKitAdditions)

static char UIDropProposal_precise_key;
- (BOOL)isPrecise
{
	NSNumber *value = objc_getAssociatedObject(self, &UIDropProposal_precise_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setPrecise:(BOOL)value
{
	objc_setAssociatedObject(self, &UIDropProposal_precise_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIDragInteraction (UIKitAdditions)

static char UIDragInteraction_allowsSimultaneousRecognitionDuringLift_key;
- (BOOL)allowsSimultaneousRecognitionDuringLift
{
	NSNumber *value = objc_getAssociatedObject(self, &UIDragInteraction_allowsSimultaneousRecognitionDuringLift_key);
	return value != nil ? (BOOL)value.boolValue : NO;
}
- (void)setAllowsSimultaneousRecognitionDuringLift:(BOOL)value
{
	objc_setAssociatedObject(self, &UIDragInteraction_allowsSimultaneousRecognitionDuringLift_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIDragItem (UIKitAdditions)

static char UIDragItem_previewProvider_key;
- (id)previewProvider { return objc_getAssociatedObject(self, &UIDragItem_previewProvider_key); }
- (void)setPreviewProvider:(id)value
{
	objc_setAssociatedObject(self, &UIDragItem_previewProvider_key, value, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (void)setNeedsDropPreviewUpdate
{
}

@end

@implementation UIPointerRegion (UIKitAdditions)

static char UIPointerRegion_latchingAxes_key;
- (UIAxis)latchingAxes
{
	NSNumber *value = objc_getAssociatedObject(self, &UIPointerRegion_latchingAxes_key);
	return value != nil ? (UIAxis)value.integerValue : 0;
}
- (void)setLatchingAxes:(UIAxis)value
{
	objc_setAssociatedObject(self, &UIPointerRegion_latchingAxes_key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end

@implementation UIPreviewParameters (UIKitAdditions)

- (instancetype)initWithTextLineRects:(NSArray<NSValue *> *)textLineRects
{
	if ((self = [self init])) {
		UIBezierPath *path = [UIBezierPath bezierPath];
		for (NSValue *rect in textLineRects)
			[path appendPath:[UIBezierPath bezierPathWithRect:rect.CGRectValue]];
		self.visiblePath = path;
	}
	return self;
}

@end

