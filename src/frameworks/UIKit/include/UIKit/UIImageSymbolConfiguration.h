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
#ifndef UIKIT_UIIMAGESYMBOLCONFIGURATION_H
#define UIKIT_UIIMAGESYMBOLCONFIGURATION_H

#import <UIKit/UIImage.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIFont.h>
#import <UIKit/UITraitCollection.h>
#import <UIKit/UIImageView.h>
#import <UIKit/UIFontTextStyle.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIImageRenderingMode) {
	UIImageRenderingModeAutomatic,
	UIImageRenderingModeAlwaysOriginal,
	UIImageRenderingModeAlwaysTemplate,
};

typedef NS_ENUM(NSInteger, UIImageSymbolScale) {
	UIImageSymbolScaleDefault = -1,
	UIImageSymbolScaleUnspecified = 0,
	UIImageSymbolScaleSmall = 1,
	UIImageSymbolScaleMedium,
	UIImageSymbolScaleLarge,
};

typedef NS_ENUM(NSInteger, UIImageSymbolWeight) {
	UIImageSymbolWeightUnspecified = 0,
	UIImageSymbolWeightUltraLight = 1,
	UIImageSymbolWeightThin,
	UIImageSymbolWeightLight,
	UIImageSymbolWeightRegular,
	UIImageSymbolWeightMedium,
	UIImageSymbolWeightSemibold,
	UIImageSymbolWeightBold,
	UIImageSymbolWeightHeavy,
	UIImageSymbolWeightBlack,
};

typedef NS_ENUM(NSInteger, UIImageSymbolVariableValueMode) {
	UIImageSymbolVariableValueModeAutomatic,
	UIImageSymbolVariableValueModeColor,
	UIImageSymbolVariableValueModeDraw,
};

typedef NS_ENUM(NSInteger, UIImageSymbolColorRenderingMode) {
	UIImageSymbolColorRenderingModeAutomatic,
	UIImageSymbolColorRenderingModeFlat,
	UIImageSymbolColorRenderingModeGradient,
};

UIKIT_EXTERN UIImageSymbolWeight UIImageSymbolWeightForFontWeight(CGFloat fontWeight);
UIKIT_EXTERN CGFloat UIFontWeightForImageSymbolWeight(UIImageSymbolWeight symbolWeight);

@interface UIImageConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (nullable, nonatomic, readonly) UITraitCollection *traitCollection;
- (instancetype)configurationByApplyingConfiguration:(nullable UIImageConfiguration *)otherConfiguration;
@end

@interface UIImageConfiguration (UIKitCoreTraitsAndLocale)
- (instancetype)configurationWithTraitCollection:(nullable UITraitCollection *)traitCollection;
+ (instancetype)configurationWithTraitCollection:(nullable UITraitCollection *)traitCollection;
@property (nullable, nonatomic, readonly) NSLocale *locale;
- (instancetype)configurationWithLocale:(nullable NSLocale *)locale;
+ (instancetype)configurationWithLocale:(nullable NSLocale *)locale;
@end

@interface UIImageSymbolConfiguration : UIImageConfiguration
+ (instancetype)unspecifiedConfiguration;
+ (instancetype)configurationWithScale:(UIImageSymbolScale)scale;
+ (instancetype)configurationWithPointSize:(CGFloat)pointSize;
+ (instancetype)configurationWithWeight:(UIImageSymbolWeight)weight;
+ (instancetype)configurationWithPointSize:(CGFloat)pointSize weight:(UIImageSymbolWeight)weight;
+ (instancetype)configurationWithPointSize:(CGFloat)pointSize weight:(UIImageSymbolWeight)weight scale:(UIImageSymbolScale)scale;
+ (instancetype)configurationWithFont:(UIFont *)font;
+ (instancetype)configurationWithFont:(UIFont *)font scale:(UIImageSymbolScale)scale;
+ (instancetype)configurationWithHierarchicalColor:(UIColor *)hierarchicalColor;
+ (instancetype)configurationWithPaletteColors:(NSArray<UIColor *> *)paletteColors;
+ (instancetype)configurationPreferringMulticolor;
+ (instancetype)configurationPreferringMonochrome;
+ (instancetype)configurationWithVariableValueMode:(UIImageSymbolVariableValueMode)variableValueMode;
+ (instancetype)configurationWithColorRenderingMode:(UIImageSymbolColorRenderingMode)mode;
+ (instancetype)configurationWithTextStyle:(UIFontTextStyle)textStyle;
+ (instancetype)configurationWithTextStyle:(UIFontTextStyle)textStyle scale:(UIImageSymbolScale)scale;
- (instancetype)configurationWithoutTextStyle;
- (instancetype)configurationWithoutScale;
- (instancetype)configurationWithoutWeight;
- (instancetype)configurationWithoutPointSizeAndWeight;
- (BOOL)isEqualToConfiguration:(nullable UIImageSymbolConfiguration *)otherConfiguration;
@end

/* System symbols are drawn with Darling's replacement glyphs. */
@interface UIImage (UISymbolImages)
+ (nullable UIImage *)systemImageNamed:(NSString *)name NS_SWIFT_NAME(init(systemName:));
+ (nullable UIImage *)systemImageNamed:(NSString *)name withConfiguration:(nullable UIImageConfiguration *)configuration
    NS_SWIFT_NAME(init(systemName:withConfiguration:));
+ (nullable UIImage *)systemImageNamed:(NSString *)name compatibleWithTraitCollection:(nullable UITraitCollection *)traitCollection
    NS_SWIFT_NAME(init(systemName:compatibleWith:));
@property (nonatomic, readonly, getter=isSymbolImage) BOOL symbolImage;
@property (nonatomic, readonly) UIImageRenderingMode renderingMode;
@property (nullable, nonatomic, readonly, copy) UIImageConfiguration *configuration;
@property (nullable, nonatomic, readonly, copy) UIImageSymbolConfiguration *symbolConfiguration;
- (UIImage *)imageWithRenderingMode:(UIImageRenderingMode)renderingMode;
- (UIImage *)imageWithTintColor:(UIColor *)color;
- (UIImage *)imageWithTintColor:(UIColor *)color renderingMode:(UIImageRenderingMode)renderingMode;
- (UIImage *)imageWithConfiguration:(UIImageConfiguration *)configuration;
- (nullable UIImage *)imageByApplyingSymbolConfiguration:(UIImageSymbolConfiguration *)configuration;
@end

/* Variants of one image for different traits. */
@interface UIImageAsset : NSObject <NSSecureCoding>
- (instancetype)init;
- (nullable instancetype)initWithCoder:(NSCoder *)coder;
- (UIImage *)imageWithConfiguration:(UIImageConfiguration *)configuration;
- (void)registerImage:(UIImage *)image withConfiguration:(UIImageConfiguration *)configuration;
- (void)unregisterImageWithConfiguration:(UIImageConfiguration *)configuration;
- (UIImage *)imageWithTraitCollection:(UITraitCollection *)traitCollection;
- (void)registerImage:(UIImage *)image withTraitCollection:(UITraitCollection *)traitCollection;
- (void)unregisterImageWithTraitCollection:(UITraitCollection *)traitCollection;
@end

@interface UIImageView (UISymbolConfiguration)
@property (nullable, nonatomic, strong) UIImageSymbolConfiguration *preferredSymbolConfiguration;
@end

NS_ASSUME_NONNULL_END

#endif
