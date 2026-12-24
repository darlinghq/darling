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

#import <UIKit/UIConfigurationColorTransformer.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIVisualEffectView.h>
#import <UIKit/UICollectionView.h>
#import <UIKit/UITableView.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor, UIFont;
@protocol UIContentView;

@protocol UIContentConfiguration <NSObject, NSCopying>
- (__kindof UIView<UIContentView> *)makeContentView;
- (instancetype)updatedConfigurationForState:(id)state;
@end

@protocol UIContentView <NSObject>
@property (nonatomic, copy) id<UIContentConfiguration> configuration;
@end

@interface UIListContentTextProperties : NSObject <NSCopying>
@property (nonatomic, strong) UIFont *font;
@property (nonatomic, strong) UIColor *color;
@property (nonatomic) NSInteger numberOfLines;
@property (nonatomic) NSTextAlignment alignment;
@end

@interface UIListContentImageProperties : NSObject <NSCopying>
@property (nonatomic) CGSize maximumSize;
@property (nonatomic) CGFloat cornerRadius;
@property (nullable, nonatomic, strong) UIColor *tintColor;
@end

@interface UIListContentConfiguration : NSObject <UIContentConfiguration>
+ (instancetype)cellConfiguration;
+ (instancetype)subtitleCellConfiguration;
+ (instancetype)valueCellConfiguration;
+ (instancetype)plainHeaderConfiguration;
+ (instancetype)groupedHeaderConfiguration;
+ (instancetype)sidebarCellConfiguration;
@property (nullable, nonatomic, copy) NSString *text;
@property (nullable, nonatomic, copy) NSAttributedString *attributedText;
@property (nullable, nonatomic, copy) NSString *secondaryText;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic, readonly) UIListContentTextProperties *textProperties;
@property (nonatomic, readonly) UIListContentTextProperties *secondaryTextProperties;
@property (nonatomic, readonly) UIListContentImageProperties *imageProperties;
@property (nonatomic) UIEdgeInsets layoutMargins;
@property (nonatomic) CGFloat imageToTextPadding;
@property (nonatomic) CGFloat textToSecondaryTextVerticalPadding;
@property (nonatomic) BOOL prefersSideBySideTextAndSecondaryText;
@end

@interface UIListContentView : UIView <UIContentView>
- (instancetype)initWithConfiguration:(UIListContentConfiguration *)configuration;
@end

@class UIShadowProperties;

@interface UIBackgroundConfiguration : NSObject <NSCopying>
+ (instancetype)clearConfiguration;
+ (instancetype)listPlainCellConfiguration;
+ (instancetype)listGroupedCellConfiguration;
+ (instancetype)listSidebarCellConfiguration;
+ (instancetype)listPlainHeaderFooterConfiguration;
+ (instancetype)listGroupedHeaderFooterConfiguration;
@property (nullable, nonatomic, strong) UIColor *backgroundColor;
@property (nullable, nonatomic, strong) UIColor *strokeColor;
@property (nonatomic) CGFloat strokeWidth;
@property (nonatomic) CGFloat cornerRadius;
@property (nonatomic) UIEdgeInsets backgroundInsets;
@property (nullable, nonatomic, strong) UIView *customView;
+ (instancetype)listCellConfiguration;
+ (instancetype)listHeaderConfiguration;
+ (instancetype)listFooterConfiguration;
+ (instancetype)listSidebarHeaderConfiguration;
+ (instancetype)listAccompaniedSidebarCellConfiguration;
- (instancetype)updatedConfigurationForState:(id)state;
@property (nonatomic) NSDirectionalRectEdge edgesAddingLayoutMarginsToBackgroundInsets;
@property (nullable, nonatomic, copy) UIConfigurationColorTransformer backgroundColorTransformer;
@property (nullable, nonatomic, copy) UIConfigurationColorTransformer strokeColorTransformer;
- (UIColor *)resolvedBackgroundColorForTintColor:(UIColor *)tintColor;
- (UIColor *)resolvedStrokeColorForTintColor:(UIColor *)tintColor;
/* The effect, image, outset and shadow are kept but not drawn. */
@property (nullable, nonatomic, copy) UIVisualEffect *visualEffect;
@property (nullable, nonatomic, strong) UIImage *image;
@property (nonatomic) UIViewContentMode imageContentMode;
@property (nonatomic) CGFloat strokeOutset;
@property (nonatomic, readonly) UIShadowProperties *shadowProperties;
@end

#pragma mark Accessories

typedef NS_ENUM(NSInteger, UICellAccessoryPlacement) {
	UICellAccessoryPlacementLeading,
	UICellAccessoryPlacementTrailing,
};

@interface UICellAccessory : NSObject <NSCopying>
@property (nonatomic, getter=isHidden) BOOL hidden;
@property (nonatomic) CGFloat reservedLayoutWidth;
@property (nullable, nonatomic, strong) UIColor *tintColor;
@end

@interface UICellAccessoryCustomView : UICellAccessory
- (instancetype)initWithCustomView:(UIView *)customView placement:(UICellAccessoryPlacement)placement;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) UIView *customView;
@property (nonatomic, readonly) UICellAccessoryPlacement placement;
@end

@interface UICellAccessoryDisclosureIndicator : UICellAccessory
@end

@interface UICellAccessoryCheckmark : UICellAccessory
@end

#pragma mark Cells

@interface UICollectionViewListCell : UICollectionViewCell
@property (nonatomic, copy) NSArray<UICellAccessory *> *accessories;
@property (nonatomic) NSInteger indentationLevel;
@property (nonatomic) CGFloat indentationWidth;
@property (nonatomic) BOOL indentsAccessories;
- (UIListContentConfiguration *)defaultContentConfiguration;
@end

@interface UICollectionViewCell (UIContentConfiguration)
@property (nullable, nonatomic, copy) id<UIContentConfiguration> contentConfiguration;
@property (nullable, nonatomic, copy) UIBackgroundConfiguration *backgroundConfiguration;
@end

@interface UITableViewCell (UIContentConfiguration)
@property (nullable, nonatomic, copy) id<UIContentConfiguration> contentConfiguration;
@property (nullable, nonatomic, copy) UIBackgroundConfiguration *backgroundConfiguration;
- (UIListContentConfiguration *)defaultContentConfiguration;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILISTCONTENT_H */
