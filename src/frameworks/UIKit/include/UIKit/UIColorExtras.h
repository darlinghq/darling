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
#ifndef UIKIT_UICOLOREXTRAS_H
#define UIKIT_UICOLOREXTRAS_H

#import <UIKit/UIColorSystem.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIFont.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIColorProminence) {
	UIColorProminencePrimary,
	UIColorProminenceSecondary,
	UIColorProminenceTertiary,
	UIColorProminenceQuaternary,
};

@class CIColor;

@interface UIColor (UIKitCoreExtras)
+ (UIColor *)colorWithHue:(CGFloat)hue saturation:(CGFloat)saturation brightness:(CGFloat)brightness alpha:(CGFloat)alpha;
- (UIColor *)initWithHue:(CGFloat)hue saturation:(CGFloat)saturation brightness:(CGFloat)brightness alpha:(CGFloat)alpha;
+ (UIColor *)colorWithDisplayP3Red:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
- (UIColor *)initWithDisplayP3Red:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha;
+ (UIColor *)colorWithPatternImage:(UIImage *)image;
- (UIColor *)initWithPatternImage:(UIImage *)image;
+ (UIColor *)colorWithCIColor:(CIColor *)ciColor;
- (UIColor *)initWithCIColor:(CIColor *)ciColor;
+ (UIColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha exposure:(CGFloat)exposure;
- (UIColor *)initWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha exposure:(CGFloat)exposure;
+ (UIColor *)colorWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha linearExposure:(CGFloat)linearExposure;
- (UIColor *)initWithRed:(CGFloat)red green:(CGFloat)green blue:(CGFloat)blue alpha:(CGFloat)alpha linearExposure:(CGFloat)linearExposure;
- (UIColor *)colorByApplyingContentHeadroom:(CGFloat)contentHeadroom;
- (BOOL)getHue:(nullable CGFloat *)hue saturation:(nullable CGFloat *)saturation brightness:(nullable CGFloat *)brightness
         alpha:(nullable CGFloat *)alpha;
@property (nonatomic, readonly) CIColor *CIColor;
@property (nonatomic, readonly) CGFloat linearExposure;
@property (nonatomic, readonly) UIColor *standardDynamicRangeColor;
+ (nullable UIColor *)colorNamed:(NSString *)name;
+ (nullable UIColor *)colorNamed:(NSString *)name inBundle:(nullable NSBundle *)bundle
    compatibleWithTraitCollection:(nullable UITraitCollection *)traitCollection;
- (UIColor *)colorWithProminence:(UIColorProminence)prominence;
@property (nonatomic, readonly) UIColorProminence prominence;

@end

NS_ASSUME_NONNULL_END

#endif
