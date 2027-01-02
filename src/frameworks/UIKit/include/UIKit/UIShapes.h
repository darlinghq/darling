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
#ifndef UIKIT_UISHAPES_H
#define UIKIT_UISHAPES_H

#import <UIKit/UIKitMemberAdditions.h>
#import <UIKit/UIView.h>
#import <UIKit/UIBezierPath.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UICornerCurve) {
	UICornerCurveAutomatic,
	UICornerCurveCircular,
	UICornerCurveContinuous,
};

@class UIShape, UIResolvedShape, UIShapeResolutionContext, UIPointerStyle;
@protocol UIHoverEffect;

@protocol UIShapeProvider <NSObject>
- (UIResolvedShape *)resolvedShapeInContext:(UIShapeResolutionContext *)context;
@end

@interface UIShape : NSObject <UIShapeProvider, NSCopying>
@property (class, nonatomic, readonly) UIShape *rectShape;
@property (class, nonatomic, readonly) UIShape *capsuleShape;
@property (class, nonatomic, readonly) UIShape *circleShape;
+ (instancetype)rectShapeWithCornerRadius:(CGFloat)cornerRadius;
+ (instancetype)rectShapeWithCornerRadius:(CGFloat)cornerRadius cornerCurve:(UICornerCurve)cornerCurve;
+ (instancetype)rectShapeWithCornerRadius:(CGFloat)cornerRadius cornerCurve:(UICornerCurve)cornerCurve maskedCorners:(UIRectCorner)maskedCorners;
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect;
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius;
+ (instancetype)fixedRectShapeWithRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius cornerCurve:(UICornerCurve)cornerCurve maskedCorners:(UIRectCorner)maskedCorners;
+ (instancetype)shapeWithBezierPath:(UIBezierPath *)path;
+ (instancetype)shapeWithProvider:(id<UIShapeProvider>)provider;
- (UIShape *)shapeByApplyingInsets:(UIEdgeInsets)insets;
- (UIShape *)shapeByApplyingInset:(CGFloat)inset;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface UIResolvedShape : NSObject <NSCopying>
@property (nonatomic, readonly) UIShape *shape;
@property (nonatomic, readonly) CGRect boundingRect;
@property (nonatomic, readonly) UIBezierPath *path;
- (UIResolvedShape *)shapeByApplyingInsets:(UIEdgeInsets)insets;
- (UIResolvedShape *)shapeByApplyingInset:(CGFloat)inset;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface UIShapeResolutionContext : NSObject
/* For UIShape.ResolutionContext in Swift, which can be given another shape. */
+ (instancetype)darlingContextWithContentShape:(UIResolvedShape *)shape;
@property (nonatomic, readonly) UIResolvedShape *contentShape;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface UICornerRadius : NSObject <NSCopying>
+ (instancetype)fixedRadius:(CGFloat)radius;
+ (instancetype)containerConcentricRadius;
+ (instancetype)containerConcentricRadiusWithMinimum:(CGFloat)minimum;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface UICornerConfiguration : NSObject <NSCopying>
+ (instancetype)configurationWithRadius:(UICornerRadius *)radius;
+ (instancetype)configurationWithTopLeftRadius:(nullable UICornerRadius *)topLeft topRightRadius:(nullable UICornerRadius *)topRight
                              bottomLeftRadius:(nullable UICornerRadius *)bottomLeft bottomRightRadius:(nullable UICornerRadius *)bottomRight;
+ (instancetype)capsuleConfiguration;
+ (instancetype)capsuleConfigurationWithMaximumRadius:(CGFloat)maximumRadius;
+ (instancetype)configurationWithUniformRadius:(UICornerRadius *)radius;
+ (instancetype)configurationWithUniformTopRadius:(UICornerRadius *)top uniformBottomRadius:(UICornerRadius *)bottom;
+ (instancetype)configurationWithUniformLeftRadius:(UICornerRadius *)left uniformRightRadius:(UICornerRadius *)right;
+ (instancetype)configurationWithUniformTopRadius:(UICornerRadius *)top bottomLeftRadius:(nullable UICornerRadius *)bottomLeft
                                bottomRightRadius:(nullable UICornerRadius *)bottomRight;
+ (instancetype)configurationWithUniformBottomRadius:(UICornerRadius *)bottom topLeftRadius:(nullable UICornerRadius *)topLeft
                                      topRightRadius:(nullable UICornerRadius *)topRight;
+ (instancetype)configurationWithUniformLeftRadius:(UICornerRadius *)left topRightRadius:(nullable UICornerRadius *)topRight
                                 bottomRightRadius:(nullable UICornerRadius *)bottomRight;
+ (instancetype)configurationWithUniformRightRadius:(UICornerRadius *)right topLeftRadius:(nullable UICornerRadius *)topLeft
                                   bottomLeftRadius:(nullable UICornerRadius *)bottomLeft;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

@interface UIShadowProperties : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, strong) UIColor *color;
@property (nonatomic, assign) CGFloat opacity;
@property (nonatomic, assign) CGFloat radius;
@property (nonatomic, assign) CGSize offset;
@property (nonatomic, copy, nullable) UIBezierPath *path;
@end

@interface UIView (UICornerConfiguration)
@property (nonatomic, copy) UICornerConfiguration *cornerConfiguration NS_REFINED_FOR_SWIFT;
- (CGFloat)effectiveRadiusForCorner:(UIRectCorner)corner;
@property (nonatomic, copy, nullable) UIHoverStyle *hoverStyle;
@end

NS_ASSUME_NONNULL_END

#endif
