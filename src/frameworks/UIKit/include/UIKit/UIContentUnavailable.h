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
#ifndef UIKIT_UICONTENTUNAVAILABLE_H
#define UIKIT_UICONTENTUNAVAILABLE_H

#import <UIKit/UIButtonConfiguration.h>
#import <UIKit/UIListContent.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIConfigurationState.h>
#import <UIKit/UIPointerStyle.h>

NS_ASSUME_NONNULL_BEGIN


@protocol UIConfigurationState <NSObject, NSCopying, NSSecureCoding>
- (instancetype)initWithTraitCollection:(UITraitCollection *)traitCollection;
@property (nonatomic, strong) UITraitCollection *traitCollection;
- (nullable id)customStateForKey:(UIConfigurationStateCustomKey)key;
- (void)setCustomState:(nullable id)customState forKey:(UIConfigurationStateCustomKey)key;
- (nullable id)objectForKeyedSubscript:(UIConfigurationStateCustomKey)key;
- (void)setObject:(nullable id)obj forKeyedSubscript:(UIConfigurationStateCustomKey)key;
@end

@interface UIContentUnavailableConfigurationState : NSObject <UIConfigurationState>
- (instancetype)initWithTraitCollection:(UITraitCollection *)traitCollection NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@property (nonatomic, strong) UITraitCollection *traitCollection;
@property (nonatomic, strong, nullable) NSString *searchText;
@end

typedef NS_ENUM(NSInteger, UIContentUnavailableAlignment) {
	UIContentUnavailableAlignmentCenter,
	UIContentUnavailableAlignmentNatural,
};


@interface UIContentUnavailableImageProperties : NSObject <NSCopying, NSSecureCoding>
@property (nullable, nonatomic, copy) UIImageSymbolConfiguration *preferredSymbolConfiguration;
@property (nullable, nonatomic, strong) UIColor *tintColor;
@property (nonatomic) CGFloat cornerRadius;
@property (nonatomic) CGSize maximumSize;
@property (nonatomic) BOOL accessibilityIgnoresInvertColors;
@end

@interface UIContentUnavailableTextProperties : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, strong) UIFont *font;
@property (nonatomic, strong) UIColor *color;
@property (nonatomic) NSLineBreakMode lineBreakMode;
@property (nonatomic) NSInteger numberOfLines;
@property (nonatomic) BOOL adjustsFontSizeToFitWidth;
@property (nonatomic) CGFloat minimumScaleFactor;
@property (nonatomic) BOOL allowsDefaultTighteningForTruncation;
@end

@interface UIContentUnavailableButtonProperties : NSObject <NSCopying, NSSecureCoding>
@property (nullable, nonatomic, copy) UIAction *primaryAction;
@property (nullable, nonatomic, copy) UIMenu *menu;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic) UIButtonRole role;
@end

@interface UIContentUnavailableConfiguration : NSObject <UIContentConfiguration, NSSecureCoding>
+ (instancetype)emptyConfiguration;
+ (instancetype)loadingConfiguration;
+ (instancetype)searchConfiguration;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic, readonly) UIContentUnavailableImageProperties *imageProperties;
@property (nullable, nonatomic, copy) NSString *text;
@property (nullable, nonatomic, copy) NSAttributedString *attributedText;
@property (nonatomic, readonly) UIContentUnavailableTextProperties *textProperties;
@property (nullable, nonatomic, copy) NSString *secondaryText;
@property (nullable, nonatomic, copy) NSAttributedString *secondaryAttributedText;
@property (nonatomic, readonly) UIContentUnavailableTextProperties *secondaryTextProperties;
@property (nonatomic, strong) UIButtonConfiguration *button;
@property (nonatomic, readonly) UIContentUnavailableButtonProperties *buttonProperties;
@property (nonatomic, strong) UIButtonConfiguration *secondaryButton;
@property (nonatomic, readonly) UIContentUnavailableButtonProperties *secondaryButtonProperties;
@property (nonatomic) UIContentUnavailableAlignment alignment;
@property (nonatomic) UIAxis axesPreservingSuperviewLayoutMargins;
@property (nonatomic) NSDirectionalEdgeInsets directionalLayoutMargins;
@property (nonatomic) CGFloat imageToTextPadding;
@property (nonatomic) CGFloat textToSecondaryTextPadding;
@property (nonatomic) CGFloat textToButtonPadding;
@property (nonatomic) CGFloat buttonToSecondaryButtonPadding;
@property (nonatomic, strong) UIBackgroundConfiguration *background;
@end

@interface UIContentUnavailableView : UIView <UIContentView>
- (instancetype)initWithConfiguration:(UIContentUnavailableConfiguration *)configuration NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithFrame:(CGRect)frame NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@property (nonatomic, copy) UIContentUnavailableConfiguration *configuration;
@property (nonatomic, getter=isScrollEnabled) BOOL scrollEnabled;
@end

NS_ASSUME_NONNULL_END

#endif
