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
/* Interfaces shared by UIKitCore's scrolling classes.  Nothing here is public
 * UIKit API. */

#import <UIKit/UIKit.h>
#import <UIKitMacHelper/UIKitMacHelper.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIScrollView (UIKitScrolling)
- (CGPoint)_userScrollDirection;
- (CGPoint)_clampOffset:(CGPoint)offset;
- (CGPoint)_minimumOffset;
- (CGPoint)_maximumOffset;
- (void)_shiftContentOffsetBy:(CGFloat)distance;
/* The axes on which the safe area is added to the content inset. */
- (UIAxis)_safeAreaAxes;
- (BOOL)_wantsScrollDelta:(CGPoint)delta;
- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point;
- (void)_handleScroll:(UIMHScrollEvent *)event delta:(CGPoint)delta;
- (void)_refreshStateChanged;
@end

@interface UICollectionViewLayout (UIKitScrolling)
- (void)_setCollectionView:(nullable UICollectionView *)collectionView;
/* Self-sizing: whether the item's size is an estimate, and the size its cell
 * asked for. */
- (BOOL)_usesEstimatedSizeAtIndexPath:(NSIndexPath *)indexPath;
- (BOOL)_setPreferredSize:(CGSize)size forIndexPath:(NSIndexPath *)indexPath;
- (void)_forgetPreferredSizes;
/* Items whose size the others of their group depend on, not yet asked for. */
- (NSArray<NSIndexPath *> *)_indexPathsToMeasure;
/* Sideways scrolling inside a section; returns what is left of delta. */
- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point;
/* The class registered for a decoration view kind. */
- (nullable Class)_decorationClassForKind:(NSString *)kind;
@end

@interface UICollectionViewUpdateItem (UIKitScrolling)
- (instancetype)_initWithBefore:(nullable NSIndexPath *)before after:(nullable NSIndexPath *)after
                         action:(UICollectionUpdateAction)action;
@end

@interface UICollectionView (UIKitScrolling)
- (void)_layoutInvalidated;
@end
/* The scroll view shows another part of its content, or another size of it. */
void UICollectionViewContainerBoundsChanged(UIScrollView *container);

NS_ASSUME_NONNULL_END
