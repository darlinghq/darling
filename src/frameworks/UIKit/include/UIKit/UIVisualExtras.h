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
#ifndef UIKIT_UIVISUALEXTRAS_H
#define UIKIT_UIVISUALEXTRAS_H

#import <UIKit/UIView.h>
#import <UIKit/UIVisualEffectView.h>
#import <UIKit/UIVibrancyEffect.h>
#import <UIKit/UIBezierPath.h>
#import <UIKit/UIContentSizeCategory.h>
#import <QuartzCore/QuartzCore.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIVibrancyEffect (UIKitCoreStyle)
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect style:(UIVibrancyEffectStyle)style;
@end

/* The content covers the whole view; Darling draws nothing beyond it. */
@interface UIBackgroundExtensionView : UIView
@property (nullable, nonatomic, strong) UIView *contentView;
@property (nonatomic) BOOL automaticallyPlacesContentView;
@end

@interface UIFocusEffect : NSObject <NSCopying>
+ (instancetype)effect;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef NS_ENUM(NSInteger, UIFocusHaloEffectPosition) {
	UIFocusHaloEffectPositionAutomatic,
	UIFocusHaloEffectPositionOutside,
	UIFocusHaloEffectPositionInside,
};

@interface UIFocusHaloEffect : UIFocusEffect
+ (instancetype)effectWithRect:(CGRect)rect;
+ (instancetype)effectWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius curve:(CALayerCornerCurve)curve;
+ (instancetype)effectWithPath:(UIBezierPath *)path;
@property (nullable, nonatomic, weak) UIView *containerView;
@property (nullable, nonatomic, weak) UIView *referenceView;
@property (nonatomic) UIFocusHaloEffectPosition position;
@end

typedef NSInteger UIFocusGroupPriority NS_TYPED_EXTENSIBLE_ENUM;

/* Kept for the application; Darling has no keyboard focus engine. */
@interface UIView (UIKitCoreFocus)
@property (nullable, nonatomic, copy) UIFocusEffect *focusEffect;
@property (nullable, nonatomic, copy) NSString *focusGroupIdentifier;
@property (nonatomic) UIFocusGroupPriority focusGroupPriority;
@end

FOUNDATION_EXPORT BOOL UIContentSizeCategoryIsAccessibilityCategory(UIContentSizeCategory category);
FOUNDATION_EXPORT NSComparisonResult UIContentSizeCategoryCompareToCategory(UIContentSizeCategory lhs,
                                                                           UIContentSizeCategory rhs);

NS_ASSUME_NONNULL_END

#endif
