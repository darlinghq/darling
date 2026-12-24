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
/* The parts of UICollectionViewLayout a subclass may override for
 * animations, self-sizing, interactive movement and transitions.  The defaults
 * ask for nothing. */
#import "UIKitListsPrivate.h"
#import <objc/runtime.h>

/* A marker for "the layout chooses"; its value is Darling's own. */
const CGFloat UICollectionViewLayoutAutomaticDimension = CGFLOAT_MAX;

@protocol _UIKitListNib
- (NSArray *)instantiateWithOwner:(nullable id)owner options:(nullable NSDictionary *)options;
@end

@implementation UICollectionViewLayout (Lists)

+ (Class)layoutAttributesClass { return [UICollectionViewLayoutAttributes class]; }
- (BOOL)flipsHorizontallyInOppositeLayoutDirection { return NO; }
/* Right-to-left development regions are not detected. */
- (UIUserInterfaceLayoutDirection)developmentLayoutDirection { return UIUserInterfaceLayoutDirectionLeftToRight; }

- (void)registerNib:(id)nib forDecorationViewOfKind:(NSString *)kind
{
	/* The first object of the nib gives the class of the view. */
	id object = [[(id<_UIKitListNib>)nib instantiateWithOwner:nil options:nil] firstObject];
	[self registerClass:[object class] forDecorationViewOfKind:kind];
}

- (BOOL)shouldInvalidateLayoutForPreferredLayoutAttributes:(UICollectionViewLayoutAttributes *)preferred
                                    withOriginalAttributes:(UICollectionViewLayoutAttributes *)original
{
	return NO;
}

- (UICollectionViewLayoutInvalidationContext *)invalidationContextForPreferredLayoutAttributes:(UICollectionViewLayoutAttributes *)preferred
                                                                        withOriginalAttributes:(UICollectionViewLayoutAttributes *)original
{
	return [[[[self class] invalidationContextClass] alloc] init];
}

- (void)prepareForAnimatedBoundsChange:(CGRect)oldBounds {}
- (void)finalizeAnimatedBoundsChange {}
- (void)prepareForTransitionToLayout:(UICollectionViewLayout *)layout {}
- (void)prepareForTransitionFromLayout:(UICollectionViewLayout *)layout {}
- (void)finalizeLayoutTransition {}

- (UICollectionViewLayoutAttributes *)initialLayoutAttributesForAppearingItemAtIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForItemAtIndexPath:path];
}

- (UICollectionViewLayoutAttributes *)finalLayoutAttributesForDisappearingItemAtIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForItemAtIndexPath:path];
}

- (UICollectionViewLayoutAttributes *)initialLayoutAttributesForAppearingSupplementaryElementOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForSupplementaryViewOfKind:kind atIndexPath:path];
}

- (UICollectionViewLayoutAttributes *)finalLayoutAttributesForDisappearingSupplementaryElementOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForSupplementaryViewOfKind:kind atIndexPath:path];
}

- (UICollectionViewLayoutAttributes *)initialLayoutAttributesForAppearingDecorationElementOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForDecorationViewOfKind:kind atIndexPath:path];
}

- (UICollectionViewLayoutAttributes *)finalLayoutAttributesForDisappearingDecorationElementOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	return [self layoutAttributesForDecorationViewOfKind:kind atIndexPath:path];
}

- (NSArray<NSIndexPath *> *)indexPathsToDeleteForSupplementaryViewOfKind:(NSString *)kind { return @[]; }
- (NSArray<NSIndexPath *> *)indexPathsToDeleteForDecorationViewOfKind:(NSString *)kind { return @[]; }
- (NSArray<NSIndexPath *> *)indexPathsToInsertForSupplementaryViewOfKind:(NSString *)kind { return @[]; }
- (NSArray<NSIndexPath *> *)indexPathsToInsertForDecorationViewOfKind:(NSString *)kind { return @[]; }

/* The item under the position, or the one being moved. */
- (NSIndexPath *)targetIndexPathForInteractivelyMovingItem:(NSIndexPath *)previous withPosition:(CGPoint)position
{
	return [[self collectionView] indexPathForItemAtPoint:position] ?: previous;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForInteractivelyMovingItemAtIndexPath:(NSIndexPath *)path
                                                                         withTargetPosition:(CGPoint)position
{
	UICollectionViewLayoutAttributes *attributes = [[self layoutAttributesForItemAtIndexPath:path] copy];
	[attributes setCenter:position];
	return attributes;
}

- (UICollectionViewLayoutInvalidationContext *)invalidationContextForInteractivelyMovingItems:(NSArray<NSIndexPath *> *)targets
	withTargetPosition:(CGPoint)position previousIndexPaths:(NSArray<NSIndexPath *> *)previous previousPosition:(CGPoint)previousPosition
{
	UICollectionViewLayoutInvalidationContext *context = [[[[self class] invalidationContextClass] alloc] init];
	[context _setMovementFrom:previous to:targets position:position];
	return context;
}

- (UICollectionViewLayoutInvalidationContext *)invalidationContextForEndingInteractiveMovementOfItemsToFinalIndexPaths:(NSArray<NSIndexPath *> *)paths
	previousIndexPaths:(NSArray<NSIndexPath *> *)previous movementCancelled:(BOOL)cancelled
{
	UICollectionViewLayoutInvalidationContext *context = [[[[self class] invalidationContextClass] alloc] init];
	[context _setMovementFrom:previous to:paths position:CGPointZero];
	return context;
}

@end
