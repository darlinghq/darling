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
#ifndef UIKIT_UICOLLECTIONLAYOUTLIST_H
#define UIKIT_UICOLLECTIONLAYOUTLIST_H

#import <UIKit/UICollectionViewCompositionalLayout.h>
#import <UIKit/UITableView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UICollectionLayoutListAppearance) {
	UICollectionLayoutListAppearancePlain,
	UICollectionLayoutListAppearanceGrouped,
	UICollectionLayoutListAppearanceInsetGrouped,
	UICollectionLayoutListAppearanceSidebar,
	UICollectionLayoutListAppearanceSidebarPlain,
};

typedef NS_ENUM(NSInteger, UICollectionLayoutListHeaderMode) {
	UICollectionLayoutListHeaderModeNone,
	UICollectionLayoutListHeaderModeSupplementary,
	UICollectionLayoutListHeaderModeFirstItemInSection,
};

typedef NS_ENUM(NSInteger, UICollectionLayoutListFooterMode) {
	UICollectionLayoutListFooterModeNone,
	UICollectionLayoutListFooterModeSupplementary,
};

typedef NS_OPTIONS(NSUInteger, UICollectionLayoutListContentHuggingElements) {
	UICollectionLayoutListContentHuggingElementsNone = 0,
	UICollectionLayoutListContentHuggingElementsSupplementaryHeader = 1 << 0,
};

@class UIColor, UISwipeActionsConfiguration, UIListSeparatorConfiguration;
typedef UISwipeActionsConfiguration *_Nullable (^UICollectionLayoutListSwipeActionsConfigurationProvider)(NSIndexPath *indexPath);
typedef UIListSeparatorConfiguration *_Nonnull (^UICollectionLayoutListItemSeparatorHandler)(NSIndexPath *indexPath, UIListSeparatorConfiguration *sectionSeparatorConfiguration);

@interface UICollectionLayoutListConfiguration : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithAppearance:(UICollectionLayoutListAppearance)appearance NS_DESIGNATED_INITIALIZER;
@property (nonatomic, readonly) UICollectionLayoutListAppearance appearance;
@property (nonatomic) BOOL showsSeparators;
@property (nonatomic, copy) UIListSeparatorConfiguration *separatorConfiguration;
@property (nonatomic, copy, nullable) UICollectionLayoutListItemSeparatorHandler itemSeparatorHandler;
@property (nonatomic, nullable, strong) UIColor *backgroundColor;
@property (nonatomic, copy, nullable) UICollectionLayoutListSwipeActionsConfigurationProvider leadingSwipeActionsConfigurationProvider;
@property (nonatomic, copy, nullable) UICollectionLayoutListSwipeActionsConfigurationProvider trailingSwipeActionsConfigurationProvider;
@property (nonatomic) UICollectionLayoutListHeaderMode headerMode;
@property (nonatomic) UICollectionLayoutListFooterMode footerMode;
@property (nonatomic) CGFloat headerTopPadding;
@property (nonatomic) UICollectionLayoutListContentHuggingElements contentHuggingElements;
@end

@interface NSCollectionLayoutSection (UICollectionLayoutListSection)
+ (instancetype)sectionWithListConfiguration:(UICollectionLayoutListConfiguration *)configuration layoutEnvironment:(id<NSCollectionLayoutEnvironment>)layoutEnvironment;
@end

@interface UICollectionViewCompositionalLayout (UICollectionLayoutListSection)
+ (instancetype)layoutWithListConfiguration:(UICollectionLayoutListConfiguration *)configuration;
@end

NS_ASSUME_NONNULL_END

#endif
