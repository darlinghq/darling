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
#ifndef UIKIT_UIVISUALEFFECTVIEW_H
#define UIKIT_UIVISUALEFFECTVIEW_H

#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIBlurEffectStyle) {
	UIBlurEffectStyleExtraLight,
	UIBlurEffectStyleLight,
	UIBlurEffectStyleDark,
	UIBlurEffectStyleRegular = 4,
	UIBlurEffectStyleProminent,
	UIBlurEffectStyleSystemUltraThinMaterial,
	UIBlurEffectStyleSystemThinMaterial,
	UIBlurEffectStyleSystemMaterial,
	UIBlurEffectStyleSystemThickMaterial,
	UIBlurEffectStyleSystemChromeMaterial,
	UIBlurEffectStyleSystemUltraThinMaterialLight,
	UIBlurEffectStyleSystemThinMaterialLight,
	UIBlurEffectStyleSystemMaterialLight,
	UIBlurEffectStyleSystemThickMaterialLight,
	UIBlurEffectStyleSystemChromeMaterialLight,
	UIBlurEffectStyleSystemUltraThinMaterialDark,
	UIBlurEffectStyleSystemThinMaterialDark,
	UIBlurEffectStyleSystemMaterialDark,
	UIBlurEffectStyleSystemThickMaterialDark,
	UIBlurEffectStyleSystemChromeMaterialDark,
} NS_SWIFT_NAME(UIBlurEffect.Style);

@interface UIVisualEffect : NSObject <NSCopying>
@end

@interface UIBlurEffect : UIVisualEffect
+ (UIBlurEffect *)effectWithStyle:(UIBlurEffectStyle)style;
@end

@interface UIVibrancyEffect : UIVisualEffect
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect;
@end

typedef NS_ENUM(NSInteger, UIGlassEffectStyle) {
	UIGlassEffectStyleRegular,
	UIGlassEffectStyleClear,
};

@interface UIGlassEffect : UIVisualEffect
+ (UIGlassEffect *)effectWithStyle:(UIGlassEffectStyle)style;
@property (nonatomic, getter=isInteractive) BOOL interactive;
@property (nullable, nonatomic, copy) UIColor *tintColor;
@end

@interface UIGlassContainerEffect : UIVisualEffect
@property (nonatomic) CGFloat spacing;
@end

/* Darling does not blur: a blur effect is a translucent tint behind the
 * content view. */
@interface UIVisualEffectView : UIView
- (instancetype)initWithEffect:(nullable UIVisualEffect *)effect;
@property (nonatomic, strong, readonly) UIView *contentView;
@property (nullable, nonatomic, copy) UIVisualEffect *effect;
@end

NS_ASSUME_NONNULL_END

#endif
