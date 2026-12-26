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
#ifndef UIKIT_UIIMAGEEXTRAS_H
#define UIKIT_UIIMAGEEXTRAS_H

#import <UIKit/UIImage.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIImageSymbolConfiguration.h>
#import <UIKit/UIGraphicsImageRenderer.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIImageResizingMode) {
	UIImageResizingModeTile,
	UIImageResizingModeStretch,
};

@class CIImage;

@interface UIImage (UIKitCoreExtras)
+ (nullable UIImage *)systemImageNamed:(NSString *)name variableValue:(double)value
                     withConfiguration:(nullable UIImageConfiguration *)configuration
    NS_SWIFT_NAME(init(systemName:variableValue:configuration:));
+ (nullable UIImage *)imageNamed:(NSString *)name inBundle:(nullable NSBundle *)bundle
               withConfiguration:(nullable UIImageConfiguration *)configuration;
+ (nullable UIImage *)imageNamed:(NSString *)name inBundle:(nullable NSBundle *)bundle
   compatibleWithTraitCollection:(nullable UITraitCollection *)traitCollection;
+ (nullable UIImage *)imageNamed:(NSString *)name inBundle:(nullable NSBundle *)bundle variableValue:(double)value
               withConfiguration:(nullable UIImageConfiguration *)configuration;
+ (nullable UIImage *)imageWithCIImage:(CIImage *)ciImage;
+ (nullable UIImage *)imageWithCIImage:(CIImage *)ciImage scale:(CGFloat)scale orientation:(UIImageOrientation)orientation;
- (nullable instancetype)initWithContentsOfFile:(NSString *)path;
- (nullable instancetype)initWithData:(NSData *)data;
- (nullable instancetype)initWithData:(NSData *)data scale:(CGFloat)scale;
- (nullable instancetype)initWithCIImage:(CIImage *)ciImage;
- (nullable instancetype)initWithCIImage:(CIImage *)ciImage scale:(CGFloat)scale orientation:(UIImageOrientation)orientation;

+ (nullable UIImage *)animatedImageNamed:(NSString *)name duration:(NSTimeInterval)duration;
+ (nullable UIImage *)animatedResizableImageNamed:(NSString *)name capInsets:(UIEdgeInsets)capInsets duration:(NSTimeInterval)duration;
+ (nullable UIImage *)animatedResizableImageNamed:(NSString *)name capInsets:(UIEdgeInsets)capInsets
                                     resizingMode:(UIImageResizingMode)resizingMode duration:(NSTimeInterval)duration;
+ (nullable UIImage *)animatedImageWithImages:(NSArray<UIImage *> *)images duration:(NSTimeInterval)duration;

- (void)drawAtPoint:(CGPoint)point blendMode:(CGBlendMode)blendMode alpha:(CGFloat)alpha;
- (void)drawInRect:(CGRect)rect blendMode:(CGBlendMode)blendMode alpha:(CGFloat)alpha;
- (void)drawAsPatternInRect:(CGRect)rect;

- (UIImage *)resizableImageWithCapInsets:(UIEdgeInsets)capInsets;
- (UIImage *)resizableImageWithCapInsets:(UIEdgeInsets)capInsets resizingMode:(UIImageResizingMode)resizingMode;
- (UIImage *)stretchableImageWithLeftCapWidth:(NSInteger)leftCapWidth topCapHeight:(NSInteger)topCapHeight;
- (UIImage *)imageWithAlignmentRectInsets:(UIEdgeInsets)alignmentInsets;
- (UIImage *)imageFlippedForRightToLeftLayoutDirection;
- (UIImage *)imageWithHorizontallyFlippedOrientation;
- (UIImage *)imageWithBaselineOffsetFromBottom:(CGFloat)baselineOffset;
- (UIImage *)imageWithoutBaseline;
- (nullable UIImage *)imageByPreparingForDisplay;
- (void)prepareForDisplayWithCompletionHandler:(void (^)(UIImage *_Nullable))completionHandler;
- (nullable UIImage *)imageByPreparingThumbnailOfSize:(CGSize)size;
- (void)prepareThumbnailOfSize:(CGSize)size completionHandler:(void (^)(UIImage *_Nullable))completionHandler;
- (UIImage *)imageRestrictedToStandardDynamicRange;

@property (nullable, nonatomic, readonly) CIImage *CIImage;
@property (nullable, nonatomic, readonly) NSArray<UIImage *> *images;
@property (nonatomic, readonly) NSTimeInterval duration;
@property (nonatomic, readonly) UIEdgeInsets capInsets;
@property (nonatomic, readonly) UIImageResizingMode resizingMode;
@property (nonatomic, readonly) NSInteger leftCapWidth;
@property (nonatomic, readonly) NSInteger topCapHeight;
@property (nonatomic, readonly) UIEdgeInsets alignmentRectInsets;
@property (nonatomic, readonly) UIGraphicsImageRendererFormat *imageRendererFormat;
@property (nonatomic, readonly) UITraitCollection *traitCollection;
@property (nullable, nonatomic, readonly) UIImageAsset *imageAsset;
@property (nonatomic, readonly) BOOL flipsForRightToLeftLayoutDirection;
@property (nonatomic, readonly) CGFloat baselineOffsetFromBottom;
@property (nonatomic, readonly) BOOL hasBaseline;
@property (nonatomic, readonly) BOOL isHighDynamicRange;

@property (class, nonatomic, readonly) UIImage *actionsImage;
@property (class, nonatomic, readonly) UIImage *addImage;
@property (class, nonatomic, readonly) UIImage *removeImage;
@property (class, nonatomic, readonly) UIImage *checkmarkImage;
@property (class, nonatomic, readonly) UIImage *strokedCheckmarkImage;
@end

FOUNDATION_EXPORT NSData * _Nullable UIImageHEICRepresentation(UIImage * _Nullable image);

NS_ASSUME_NONNULL_END

#endif
