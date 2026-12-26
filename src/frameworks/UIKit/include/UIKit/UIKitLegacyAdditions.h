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

/* Older and smaller API kept apart from the classes' own headers. */

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

@protocol UIPointerInteractionAnimating <NSObject>
- (void)addAnimations:(void (^)(void))animations;
- (void)addCompletion:(void (^)(BOOL finished))completion;
@end

@protocol UIContextMenuInteractionAnimating <NSObject>
@property (nonatomic, nullable, readonly) UIViewController *previewViewController;
- (void)addAnimations:(void (^)(void))animations;
- (void)addCompletion:(void (^)(void))completion;
@end

@protocol UIContextMenuInteractionCommitAnimating <UIContextMenuInteractionAnimating>
@property (nonatomic) UIContextMenuInteractionCommitStyle preferredCommitStyle;
@end

@protocol UIEditMenuInteractionAnimating <NSObject>
- (void)addAnimations:(void (^)(void))animations;
- (void)addCompletion:(void (^)(void))completion;
@end

@interface UIContextMenuSystem : UIMenuSystem
@property (class, nonatomic, readonly) UIContextMenuSystem *sharedSystem;
@end

@interface UIColorEffect : UIVisualEffect
+ (instancetype)effectWithColor:(UIColor *)color;
@end

@interface UISliderTick : NSObject <NSCopying>
+ (instancetype)tickWithPosition:(float)position title:(nullable NSString *)title image:(nullable UIImage *)image
    NS_SWIFT_NAME(tick(position:title:image:));
@property (nonatomic, readonly) float position;
@property (nullable, nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) UIImage *image;
@end

@interface UISliderTrackConfiguration : NSObject <NSCopying>
+ (instancetype)configurationWithTicks:(NSArray<UISliderTick *> *)ticks NS_SWIFT_NAME(configuration(ticks:));
+ (instancetype)configurationWithNumberOfTicks:(NSInteger)ticks NS_SWIFT_NAME(configuration(numberOfTicks:));
@property (nonatomic) BOOL allowsTickValuesOnly; /* YES unless changed */
@property (nonatomic) float neutralValue;
@property (nonatomic) float minimumEnabledValue;
@property (nonatomic) float maximumEnabledValue;
@property (nonatomic, readonly, copy) NSArray<UISliderTick *> *ticks;
@end

@interface UISlider (UIKitTicks)
@property (nullable, nonatomic, copy) UISliderTrackConfiguration *trackConfiguration;
@end

@interface UIStackView (UIKitCustomSpacing)
- (void)setCustomSpacing:(CGFloat)spacing afterView:(UIView *)arrangedSubview;
- (CGFloat)customSpacingAfterView:(UIView *)arrangedSubview;
@end

@interface UISegmentedControl (UIKitActions)
- (instancetype)initWithFrame:(CGRect)frame actions:(NSArray<UIAction *> *)actions;
- (void)insertSegmentWithAction:(UIAction *)action atIndex:(NSUInteger)segment animated:(BOOL)animated;
- (void)setAction:(UIAction *)action forSegmentAtIndex:(NSUInteger)segment;
- (nullable UIAction *)actionForSegmentAtIndex:(NSUInteger)segment;
- (NSInteger)segmentIndexForActionIdentifier:(UIActionIdentifier)actionIdentifier;
- (void)setContentOffset:(CGSize)offset forSegmentAtIndex:(NSUInteger)segment;
- (CGSize)contentOffsetForSegmentAtIndex:(NSUInteger)segment;
- (void)setBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)backgroundImageForState:(UIControlState)state barMetrics:(UIBarMetrics)barMetrics;
- (void)setDividerImage:(nullable UIImage *)image forLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right barMetrics:(UIBarMetrics)barMetrics;
- (nullable UIImage *)dividerImageForLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right barMetrics:(UIBarMetrics)barMetrics;
- (void)setContentPositionAdjustment:(UIOffset)adjustment forSegmentType:(UISegmentedControlSegment)type barMetrics:(UIBarMetrics)barMetrics;
- (UIOffset)contentPositionAdjustmentForSegmentType:(UISegmentedControlSegment)type barMetrics:(UIBarMetrics)barMetrics;
@property (nonatomic) UISegmentedControlStyle segmentedControlStyle;
@end

@interface NSString (UIKitDeprecatedDrawing)
- (CGSize)sizeWithFont:(UIFont *)font;
- (CGSize)sizeWithFont:(UIFont *)font forWidth:(CGFloat)width lineBreakMode:(NSLineBreakMode)lineBreakMode;
- (CGSize)sizeWithFont:(UIFont *)font constrainedToSize:(CGSize)size;
- (CGSize)sizeWithFont:(UIFont *)font constrainedToSize:(CGSize)size lineBreakMode:(NSLineBreakMode)lineBreakMode;
- (CGSize)sizeWithFont:(UIFont *)font minFontSize:(CGFloat)minFontSize actualFontSize:(nullable CGFloat *)actualFontSize forWidth:(CGFloat)width lineBreakMode:(NSLineBreakMode)lineBreakMode;
- (CGSize)drawAtPoint:(CGPoint)point withFont:(UIFont *)font;
- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)lineBreakMode;
- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font;
- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)lineBreakMode;
- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)lineBreakMode alignment:(NSTextAlignment)alignment;
- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font fontSize:(CGFloat)fontSize lineBreakMode:(NSLineBreakMode)lineBreakMode baselineAdjustment:(NSInteger)baselineAdjustment;
- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font minFontSize:(CGFloat)minFontSize actualFontSize:(nullable CGFloat *)actualFontSize lineBreakMode:(NSLineBreakMode)lineBreakMode baselineAdjustment:(NSInteger)baselineAdjustment;
@end

@interface UIColor (UIKitDeprecatedColors)
@property (class, nonatomic, readonly) UIColor *groupTableViewBackgroundColor;
@property (class, nonatomic, readonly) UIColor *viewFlipsideBackgroundColor;
@property (class, nonatomic, readonly) UIColor *scrollViewTexturedBackgroundColor;
@property (class, nonatomic, readonly) UIColor *underPageBackgroundColor;
@end

@interface UIFont (UIKitSystemSizes)
@property (class, nonatomic, readonly) CGFloat systemFontSize;
@property (class, nonatomic, readonly) CGFloat labelFontSize;
@property (class, nonatomic, readonly) CGFloat buttonFontSize;
@property (class, nonatomic, readonly) CGFloat smallSystemFontSize;
@end

NS_ASSUME_NONNULL_END
