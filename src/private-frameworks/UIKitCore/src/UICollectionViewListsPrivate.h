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
#import "UIKitSwipeActions.h"

NS_ASSUME_NONNULL_BEGIN

/* The parts of UICollectionView that UICollectionView.m hooks into. */
@interface UICollectionView (ListsHooks)
- (nullable UICollectionViewCell *)_reconfiguringCellFor:(NSString *)identifier indexPath:(NSIndexPath *)path;
- (nullable id)_nibForCellIdentifier:(NSString *)identifier;
- (nullable id)_nibForSupplementaryKind:(NSString *)kind identifier:(NSString *)identifier;
- (__kindof UICollectionReusableView *)_viewFromNib:(id)nib class:(Class)wanted identifier:(NSString *)identifier;
- (nullable UIView *)_movingCell;
- (void)_configureCell:(UICollectionViewCell *)cell atIndexPath:(NSIndexPath *)path;
- (void)_layoutLists;
- (NSDictionary<NSArray *, UICollectionReusableView *> *)_shownViews;
@end

@interface UICollectionViewController (ListsHooks)
- (void)_installMovementGesture;
@end

@interface UICollectionViewCellRegistration (ListsPrivate)
- (void)_setCellNib:(id)nib;
@end

NS_ASSUME_NONNULL_END
