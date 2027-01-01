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
/* Interfaces shared by UIKitCore's table and collection classes.  Nothing here
 * is public UIKit API. */

#import "UIKitScrolling.h"

NS_ASSUME_NONNULL_BEGIN

#define UIKitReorderHandleTag 0x52454f52

#define UIKIT_HIDDEN __attribute__((visibility("hidden")))

FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitSetContentConfiguration(UIView *cell, UIView *container, id<UIContentConfiguration> _Nullable configuration);
FOUNDATION_EXPORT UIKIT_HIDDEN id<UIContentConfiguration> _Nullable _UIKitContentConfiguration(UIView *cell);
FOUNDATION_EXPORT UIKIT_HIDDEN UIView * _Nullable _UIKitContentView(UIView *cell);
FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitSetBackgroundConfiguration(UIView *cell, UIBackgroundConfiguration * _Nullable configuration);
FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitRenderBackground(UIView *cell, UIBackgroundConfiguration * _Nullable configuration);
FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitLayoutBackground(UIView *cell);
FOUNDATION_EXPORT UIKIT_HIDDEN UIBackgroundConfiguration * _Nullable _UIKitBackgroundConfiguration(UIView *cell);
/* The indexes of the accessories in the order they are laid out from their
 * edge inwards. */
FOUNDATION_EXPORT UIKIT_HIDDEN NSArray<NSNumber *> *_UIKitAccessoryOrder(NSArray<UICellAccessory *> *accessories);

@interface UICellAccessory (UIKitLists)
- (nullable UIView *)_viewForCell:(UIView *)cell;
- (UICellAccessoryPlacement)placement;
- (BOOL)_isDisplayedWhenEditing:(BOOL)editing;
@end

@interface UICellAccessory (UIKitListsCopy)
- (void)_copyFrom:(UICellAccessory *)other;
@end

@interface UIView (UIKitListCells)
- (BOOL)_isEditing;
/* Accessory actions the container handles when the accessory has no handler. */
- (void)_accessoryAction:(UICellAccessory *)accessory;
/* Brings the configurations up to date with the cell's state if asked to. */
- (void)_updateConfigurationIfNeeded;
- (void)_setNeedsUpdateConfiguration;
@end

FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitSetCellFlags(UIView *cell, BOOL swiped, BOOL reordering);
FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitSetCellExpanded(UIView *cell, BOOL expanded);

@interface UITableViewCell (UIKitListsStyle)
- (UITableViewCellStyle)_cellStyle;
@end

@interface UICollectionViewListCell (UIKitLists)
- (void)_updateAccessories;
@end

FOUNDATION_EXPORT UIKIT_HIDDEN UICollectionLayoutListConfiguration * _Nullable _UIKitListConfigurationOfSection(NSCollectionLayoutSection *section);
FOUNDATION_EXPORT UIKIT_HIDDEN void _UIKitApplyListSeparators(UIView *cell, UICollectionLayoutListConfiguration * _Nullable list,
                                                             NSIndexPath *path, NSInteger itemsInSection);

@interface UIListContentView (UIKitLists)
/* The height of the content with its margins, for the given width. */
- (CGFloat)_naturalHeightForWidth:(CGFloat)width;
@end

@interface UICollectionViewLayout (UIKitListConfiguration)
/* The list configuration of a section built from one. */
- (nullable UICollectionLayoutListConfiguration *)_listConfigurationForSection:(NSInteger)section;
@end

@interface UITableViewPlaceholder (UIKitLists)
- (NSIndexPath *)_insertionIndexPath;
@end

@interface UICollectionViewPlaceholder (UIKitLists)
- (NSIndexPath *)_insertionIndexPath;
@end

@interface UICollectionViewLayoutInvalidationContext (UIKitLists)
- (void)_setMovementFrom:(NSArray<NSIndexPath *> *)previous to:(NSArray<NSIndexPath *> *)targets position:(CGPoint)position;
@end

@interface UICollectionViewLayout (UIKitListsCollectionView)
- (void)_setCollectionView:(nullable UICollectionView *)collectionView;
@end

NS_ASSUME_NONNULL_END
