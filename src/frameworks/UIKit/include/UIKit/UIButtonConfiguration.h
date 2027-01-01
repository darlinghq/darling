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
#ifndef UIKIT_UIBUTTONCONFIGURATION_H
#define UIKIT_UIBUTTONCONFIGURATION_H

#import <UIKit/UIButton.h>
#import <UIKit/UIControlExtras.h>
#import <UIKit/UIConfigurationColorTransformer.h>
#import <UIKit/UIContextMenuConfiguration.h>
#import <UIKit/UIGeometryAdditions.h>
#import <UIKit/UIListContent.h>
#import <UIKit/UIImageSymbolConfiguration.h>
#import <UIKit/UIMenu.h>
#import <UIKit/UIPointerInteraction.h>
#import <UIKit/NSStringDrawing.h>
#import <UIKit/UIMenuElement.h>

NS_ASSUME_NONNULL_BEGIN

@class UIButton, UISymbolContentTransition, UIButtonConfiguration;

typedef NSDictionary<NSAttributedStringKey, id> * _Nonnull (^UIConfigurationTextAttributesTransformer)(NSDictionary<NSAttributedStringKey, id> *textAttributes);
typedef void (^UIButtonConfigurationUpdateHandler)(__kindof UIButton *button);
/* The proposed effect and shape are UIPointerEffect and UIPointerShape. */
typedef UIPointerStyle * _Nullable (^UIButtonPointerStyleProvider)(UIButton *button, id proposedEffect, id proposedShape);


typedef NS_ENUM(NSInteger, UIButtonRole) {
	UIButtonRoleNormal,
	UIButtonRolePrimary,
	UIButtonRoleCancel,
	UIButtonRoleDestructive,
};

typedef NS_ENUM(NSInteger, UIButtonConfigurationSize) {
	UIButtonConfigurationSizeMedium,
	UIButtonConfigurationSizeSmall,
	UIButtonConfigurationSizeMini,
	UIButtonConfigurationSizeLarge,
};

typedef NS_ENUM(NSInteger, UIButtonConfigurationTitleAlignment) {
	UIButtonConfigurationTitleAlignmentAutomatic,
	UIButtonConfigurationTitleAlignmentLeading,
	UIButtonConfigurationTitleAlignmentCenter,
	UIButtonConfigurationTitleAlignmentTrailing,
};

typedef NS_ENUM(NSInteger, UIButtonConfigurationCornerStyle) {
	UIButtonConfigurationCornerStyleFixed = -1,
	UIButtonConfigurationCornerStyleDynamic,
	UIButtonConfigurationCornerStyleSmall,
	UIButtonConfigurationCornerStyleMedium,
	UIButtonConfigurationCornerStyleLarge,
	UIButtonConfigurationCornerStyleCapsule,
};

typedef NS_ENUM(NSInteger, UIButtonConfigurationMacIdiomStyle) {
	UIButtonConfigurationMacIdiomStyleAutomatic,
	UIButtonConfigurationMacIdiomStyleBordered,
	UIButtonConfigurationMacIdiomStyleBorderless,
	UIButtonConfigurationMacIdiomStyleBorderlessTinted,
};

typedef NS_ENUM(NSInteger, UIButtonConfigurationIndicator) {
	UIButtonConfigurationIndicatorAutomatic,
	UIButtonConfigurationIndicatorNone,
	UIButtonConfigurationIndicatorPopup,
};

__attribute__((visibility("default")))
@interface UIButtonConfiguration : NSObject <NSCopying, NSSecureCoding>
/* The Swift UIButton.Configuration value an instance was bridged from. */
@property (nullable, nonatomic, strong) id darlingValue;
/* 0 plain, 1 gray, 2 tinted, 3 filled, 4 glass, 5 prominent glass, 6 clear glass. */
@property (nonatomic, readonly) NSInteger darlingStyle;
+ (instancetype)plainButtonConfiguration;
+ (instancetype)tintedButtonConfiguration;
+ (instancetype)grayButtonConfiguration;
+ (instancetype)filledButtonConfiguration;
+ (instancetype)borderlessButtonConfiguration;
+ (instancetype)borderedButtonConfiguration;
+ (instancetype)borderedTintedButtonConfiguration;
+ (instancetype)borderedProminentButtonConfiguration;
+ (instancetype)glassButtonConfiguration;
+ (instancetype)prominentGlassButtonConfiguration;
+ (instancetype)clearGlassButtonConfiguration;
+ (instancetype)prominentClearGlassButtonConfiguration;
- (instancetype)updatedConfigurationForButton:(UIButton *)button;
@property (nonatomic, strong) UIBackgroundConfiguration *background;
@property (nonatomic) UIButtonConfigurationCornerStyle cornerStyle;
@property (nonatomic) UIButtonConfigurationSize buttonSize;
@property (nonatomic) UIButtonConfigurationMacIdiomStyle macIdiomStyle;
@property (nullable, nonatomic, strong) UIColor *baseForegroundColor;
@property (nullable, nonatomic, strong) UIColor *baseBackgroundColor;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nullable, nonatomic, copy) UIConfigurationColorTransformer imageColorTransformer;
@property (nullable, nonatomic, copy) UIImageSymbolConfiguration *preferredSymbolConfigurationForImage;
@property (nullable, nonatomic, strong) UISymbolContentTransition *symbolContentTransition;
@property (nonatomic) BOOL showsActivityIndicator;
@property (nullable, nonatomic, copy) UIConfigurationColorTransformer activityIndicatorColorTransformer;
@property (nullable, nonatomic, copy) NSString *title;
@property (nullable, nonatomic, copy) NSAttributedString *attributedTitle;
@property (nullable, nonatomic, copy) UIConfigurationTextAttributesTransformer titleTextAttributesTransformer;
@property (nonatomic) NSLineBreakMode titleLineBreakMode;
@property (nullable, nonatomic, copy) NSString *subtitle;
@property (nullable, nonatomic, copy) NSAttributedString *attributedSubtitle;
@property (nullable, nonatomic, copy) UIConfigurationTextAttributesTransformer subtitleTextAttributesTransformer;
@property (nonatomic) NSLineBreakMode subtitleLineBreakMode;
@property (nonatomic) UIButtonConfigurationIndicator indicator;
@property (nullable, nonatomic, copy) UIConfigurationColorTransformer indicatorColorTransformer;
@property (nonatomic) NSDirectionalEdgeInsets contentInsets;
- (void)setDefaultContentInsets;
@property (nonatomic) NSDirectionalRectEdge imagePlacement;
@property (nonatomic) CGFloat imagePadding;
@property (nonatomic) CGFloat titlePadding;
@property (nonatomic) UIButtonConfigurationTitleAlignment titleAlignment;
@property (nonatomic) BOOL automaticallyUpdateForSelection;
@end

@interface UIButton (UIKitCoreExtras)
+ (instancetype)systemButtonWithImage:(UIImage *)image target:(nullable id)target action:(nullable SEL)action;
+ (instancetype)systemButtonWithPrimaryAction:(nullable UIAction *)primaryAction;
+ (instancetype)buttonWithType:(UIButtonType)buttonType primaryAction:(nullable UIAction *)primaryAction NS_REFINED_FOR_SWIFT;
+ (instancetype)buttonWithConfiguration:(UIButtonConfiguration *)configuration primaryAction:(nullable UIAction *)primaryAction NS_REFINED_FOR_SWIFT;

@property (nullable, nonatomic, copy) UIButtonConfiguration *configuration NS_REFINED_FOR_SWIFT;
@property (nullable, nonatomic, copy) UIButtonConfigurationUpdateHandler configurationUpdateHandler;
@property (nonatomic) BOOL automaticallyUpdatesConfiguration;
- (void)setNeedsUpdateConfiguration;
- (void)updateConfiguration;

- (void)setTitleShadowColor:(nullable UIColor *)color forState:(UIControlState)state;
- (void)setBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state;
- (void)setPreferredSymbolConfiguration:(nullable UIImageSymbolConfiguration *)configuration forImageInState:(UIControlState)state;
- (void)setAttributedTitle:(nullable NSAttributedString *)title forState:(UIControlState)state;
- (nullable UIColor *)titleShadowColorForState:(UIControlState)state;
- (nullable UIImage *)backgroundImageForState:(UIControlState)state;
- (nullable UIImageSymbolConfiguration *)preferredSymbolConfigurationForImageInState:(UIControlState)state;
- (nullable NSAttributedString *)attributedTitleForState:(UIControlState)state;
@property (nullable, nonatomic, readonly) UIColor *currentTitleShadowColor;
@property (nullable, nonatomic, readonly) UIImage *currentBackgroundImage;
@property (nullable, nonatomic, readonly) UIImageSymbolConfiguration *currentPreferredSymbolConfiguration;
@property (nullable, nonatomic, readonly) NSAttributedString *currentAttributedTitle;
@property (nullable, nonatomic, readonly, strong) UILabel *subtitleLabel;

@property (nonatomic, readonly, getter=isHovered) BOOL hovered;
@property (nonatomic, readonly, getter=isHeld) BOOL held;
@property (nonatomic) UIButtonRole role;
@property (nonatomic, getter=isPointerInteractionEnabled) BOOL pointerInteractionEnabled;
@property (nullable, nonatomic, copy) UIButtonPointerStyleProvider pointerStyleProvider;
@property (nullable, nonatomic, copy) UIMenu *menu;
@property (nonatomic) UIContextMenuConfigurationElementOrder preferredMenuElementOrder;
@property (nonatomic) BOOL changesSelectionAsPrimaryAction;

- (CGRect)backgroundRectForBounds:(CGRect)bounds;
- (CGRect)contentRectForBounds:(CGRect)bounds;
- (CGRect)titleRectForContentRect:(CGRect)contentRect;
- (CGRect)imageRectForContentRect:(CGRect)contentRect;

/* Deprecated by UIKit, still honoured for buttons without a configuration. */
@property (nullable, nonatomic, strong) UIFont *font;
@property (nonatomic) NSLineBreakMode lineBreakMode;
@property (nonatomic) CGSize titleShadowOffset;
@property (nonatomic) UIEdgeInsets contentEdgeInsets;
@property (nonatomic) UIEdgeInsets titleEdgeInsets;
@property (nonatomic) UIEdgeInsets imageEdgeInsets;
@property (nonatomic) BOOL reversesTitleShadowWhenHighlighted;
@property (nonatomic) BOOL adjustsImageWhenHighlighted;
@property (nonatomic) BOOL adjustsImageWhenDisabled;
@property (nonatomic) BOOL showsTouchWhenHighlighted;
@end

NS_ASSUME_NONNULL_END

#endif
