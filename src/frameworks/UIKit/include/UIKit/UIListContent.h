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
#ifndef UIKIT_UILISTCONTENT_H
#define UIKIT_UILISTCONTENT_H

#import <UIKit/UICollectionView.h>
#import <UIKit/UITableView.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIImageSymbolConfiguration.h>
#import <UIKit/UILayoutGuide.h>
#import <UIKit/UIVisualEffectView.h>
#import <UIKit/UIConfigurationState.h>
#import <UIKit/UIBezierPath.h>
#import <UIKit/UIConfigurationColorTransformer.h>
#import <UIKit/UICellAccessory.h>
#import <UIKit/UIViewConfigurationState.h>

NS_ASSUME_NONNULL_BEGIN

@class UICellConfigurationState, UIViewConfigurationState;

typedef void (^UICollectionViewCellConfigurationUpdateHandler)(__kindof UICollectionViewCell *cell, UICellConfigurationState *state);
typedef void (^UITableViewCellConfigurationUpdateHandler)(__kindof UITableViewCell *cell, UICellConfigurationState *state);

@class UIColor, UIFont;
@protocol UIContentView;

@protocol UIContentConfiguration <NSObject, NSCopying>
- (__kindof UIView<UIContentView> *)makeContentView;
- (instancetype)updatedConfigurationForState:(id<UIConfigurationState>)state;
@end

@protocol UIContentView <NSObject>
@property (nonatomic, copy) id<UIContentConfiguration> configuration;
@optional
- (BOOL)supportsConfiguration:(id<UIContentConfiguration>)configuration;
@end

typedef NS_ENUM(NSInteger, UIListContentTextAlignment) {
	UIListContentTextAlignmentNatural,
	UIListContentTextAlignmentCenter,
	UIListContentTextAlignmentJustified,
};

typedef NS_ENUM(NSInteger, UIListContentTextTransform) {
	UIListContentTextTransformNone,
	UIListContentTextTransformUppercase,
	UIListContentTextTransformLowercase,
	UIListContentTextTransformCapitalized,
};

UIKIT_EXTERN const CGFloat UIListContentImageStandardDimension;

@interface UIListContentTextProperties : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, strong) UIFont *font;
@property (nonatomic, strong) UIColor *color;
@property (nonatomic, copy, nullable) UIConfigurationColorTransformer colorTransformer;
- (UIColor *)resolvedColor;
@property (nonatomic) NSInteger numberOfLines;
@property (nonatomic) UIListContentTextAlignment alignment;
@property (nonatomic) NSLineBreakMode lineBreakMode;
@property (nonatomic) BOOL adjustsFontSizeToFitWidth;
@property (nonatomic) CGFloat minimumScaleFactor;
@property (nonatomic) BOOL allowsDefaultTighteningForTruncation;
@property (nonatomic) BOOL adjustsFontForContentSizeCategory;
@property (nonatomic) BOOL showsExpansionTextWhenTruncated;
@property (nonatomic) UIListContentTextTransform transform;
@end

@interface UIListContentImageProperties : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, copy, nullable) UIImageSymbolConfiguration *preferredSymbolConfiguration;
@property (nullable, nonatomic, strong) UIColor *tintColor;
@property (nonatomic, copy, nullable) UIConfigurationColorTransformer tintColorTransformer;
- (UIColor *)resolvedTintColorForTintColor:(UIColor *)tintColor;
@property (nonatomic) CGFloat cornerRadius;
@property (nonatomic) CGSize maximumSize;
@property (nonatomic) CGSize reservedLayoutSize;
@property (nonatomic) BOOL accessibilityIgnoresInvertColors;
@property (nonatomic) CGFloat strokeWidth;
@property (nullable, nonatomic, strong) UIColor *strokeColor;
@property (nonatomic, copy, nullable) UIConfigurationColorTransformer strokeColorTransformer;
- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor;
@end

@interface UIListContentConfiguration : NSObject <UIContentConfiguration, NSSecureCoding>
+ (instancetype)cellConfiguration;
+ (instancetype)subtitleCellConfiguration;
+ (instancetype)valueCellConfiguration;
+ (instancetype)headerConfiguration;
+ (instancetype)footerConfiguration;
+ (instancetype)plainHeaderConfiguration;
+ (instancetype)plainFooterConfiguration;
+ (instancetype)groupedHeaderConfiguration;
+ (instancetype)groupedFooterConfiguration;
+ (instancetype)prominentInsetGroupedHeaderConfiguration;
+ (instancetype)extraProminentInsetGroupedHeaderConfiguration;
+ (instancetype)sidebarCellConfiguration;
+ (instancetype)sidebarSubtitleCellConfiguration;
+ (instancetype)accompaniedSidebarCellConfiguration;
+ (instancetype)accompaniedSidebarSubtitleCellConfiguration;
+ (instancetype)sidebarHeaderConfiguration;
@property (nullable, nonatomic, copy) NSString *text;
@property (nullable, nonatomic, copy) NSAttributedString *attributedText;
@property (nullable, nonatomic, copy) NSString *secondaryText;
@property (nullable, nonatomic, copy) NSAttributedString *secondaryAttributedText;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic, readonly) UIListContentTextProperties *textProperties;
@property (nonatomic, readonly) UIListContentTextProperties *secondaryTextProperties;
@property (nonatomic, readonly) UIListContentImageProperties *imageProperties;
@property (nonatomic) NSUInteger axesPreservingSuperviewLayoutMargins; /* UIAxis */
@property (nonatomic) NSDirectionalEdgeInsets directionalLayoutMargins;
@property (nonatomic) BOOL prefersSideBySideTextAndSecondaryText;
@property (nonatomic) CGFloat imageToTextPadding;
@property (nonatomic) CGFloat textToSecondaryTextHorizontalPadding;
@property (nonatomic) CGFloat textToSecondaryTextVerticalPadding;
@property (nonatomic) CGFloat alpha;
@end

@interface UIListContentView : UIView <UIContentView>
- (instancetype)initWithConfiguration:(UIListContentConfiguration *)configuration;
@property (nonatomic, strong, readonly, nullable) UILayoutGuide *textLayoutGuide;
@property (nonatomic, strong, readonly, nullable) UILayoutGuide *secondaryTextLayoutGuide;
@property (nonatomic, strong, readonly, nullable) UILayoutGuide *imageLayoutGuide;
@end

@interface UIShadowProperties : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, strong) UIColor *color;
@property (nonatomic) CGFloat opacity;
@property (nonatomic) CGFloat radius;
@property (nonatomic) CGSize offset;
@property (nullable, nonatomic, strong) UIBezierPath *path;
@end

@interface UIBackgroundConfiguration : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly) UIShadowProperties *shadowProperties;
+ (instancetype)clearConfiguration;
+ (instancetype)listCellConfiguration;
+ (instancetype)listHeaderConfiguration;
+ (instancetype)listFooterConfiguration;
+ (instancetype)listPlainCellConfiguration;
+ (instancetype)listGroupedCellConfiguration;
+ (instancetype)listSidebarCellConfiguration;
+ (instancetype)listAccompaniedSidebarCellConfiguration;
+ (instancetype)listPlainHeaderFooterConfiguration;
+ (instancetype)listGroupedHeaderFooterConfiguration;
+ (instancetype)listSidebarHeaderConfiguration;
- (instancetype)updatedConfigurationForState:(id<UIConfigurationState>)state;
@property (nullable, nonatomic, strong) UIView *customView;
@property (nonatomic) CGFloat cornerRadius;
@property (nonatomic) NSDirectionalEdgeInsets backgroundInsets;
@property (nonatomic) NSUInteger edgesAddingLayoutMarginsToBackgroundInsets; /* NSDirectionalRectEdge */
@property (nullable, nonatomic, strong) UIColor *backgroundColor;
@property (nonatomic, copy, nullable) UIConfigurationColorTransformer backgroundColorTransformer;
- (UIColor *)resolvedBackgroundColorForTintColor:(UIColor *)tintColor;
@property (nonatomic, copy, nullable) UIVisualEffect *visualEffect;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic) UIViewContentMode imageContentMode;
@property (nullable, nonatomic, strong) UIColor *strokeColor;
@property (nonatomic, copy, nullable) UIConfigurationColorTransformer strokeColorTransformer;
- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor;
@property (nonatomic) CGFloat strokeWidth;
@property (nonatomic) CGFloat strokeOutset;
@end

@interface UICollectionViewListCell : UICollectionViewCell
@property (nonatomic, copy) NSArray<UICellAccessory *> *accessories;
@property (nonatomic) NSInteger indentationLevel;
@property (nonatomic) CGFloat indentationWidth;
@property (nonatomic) BOOL indentsAccessories;
- (UIListContentConfiguration *)defaultContentConfiguration;
@property (nonatomic, readonly) UILayoutGuide *separatorLayoutGuide;
@end

@interface UICollectionViewCell (UIContentConfiguration)
@property (nullable, nonatomic, copy) id<UIContentConfiguration> contentConfiguration;
@property (nullable, nonatomic, copy) UIBackgroundConfiguration *backgroundConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesContentConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesBackgroundConfiguration;
@property (nonatomic, readonly) UICellConfigurationState *configurationState;
@property (nullable, nonatomic, copy) UICollectionViewCellConfigurationUpdateHandler configurationUpdateHandler;
- (void)setNeedsUpdateConfiguration;
- (void)updateConfigurationUsingState:(UICellConfigurationState *)state;
- (UIBackgroundConfiguration *)defaultBackgroundConfiguration;
@end

@interface UITableViewCell (UIContentConfiguration)
@property (nullable, nonatomic, copy) id<UIContentConfiguration> contentConfiguration;
@property (nullable, nonatomic, copy) UIBackgroundConfiguration *backgroundConfiguration;
- (UIListContentConfiguration *)defaultContentConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesContentConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesBackgroundConfiguration;
@property (nonatomic, readonly) UICellConfigurationState *configurationState;
@property (nullable, nonatomic, copy) UITableViewCellConfigurationUpdateHandler configurationUpdateHandler;
- (void)setNeedsUpdateConfiguration;
- (void)updateConfigurationUsingState:(UICellConfigurationState *)state;
- (UIBackgroundConfiguration *)defaultBackgroundConfiguration;
@end

@interface UITableViewHeaderFooterView (UIContentConfiguration)
@property (nullable, nonatomic, copy) id<UIContentConfiguration> contentConfiguration;
@property (nullable, nonatomic, copy) UIBackgroundConfiguration *backgroundConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesContentConfiguration;
@property (nonatomic) BOOL automaticallyUpdatesBackgroundConfiguration;
@property (nonatomic, readonly) UIViewConfigurationState *configurationState;
@property (nullable, nonatomic, copy) void (^configurationUpdateHandler)(__kindof UITableViewHeaderFooterView *view, UIViewConfigurationState *state);
- (void)setNeedsUpdateConfiguration;
- (void)updateConfigurationUsingState:(UIViewConfigurationState *)state;
- (UIListContentConfiguration *)defaultContentConfiguration;
- (UIBackgroundConfiguration *)defaultBackgroundConfiguration;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILISTCONTENT_H */
