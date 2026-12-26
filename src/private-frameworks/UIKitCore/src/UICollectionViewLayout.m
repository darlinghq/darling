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
#import "UIKitScrolling.h"
#import "UIKitNibCoding.h"
#import "UIKitListsPrivate.h"

NSString *const UICollectionElementKindSectionHeader = @"UICollectionElementKindSectionHeader";
NSString *const UICollectionElementKindSectionFooter = @"UICollectionElementKindSectionFooter";
/* Observed on macOS (Mac Catalyst): the automatic size is a sentinel. */
const CGSize UICollectionViewFlowLayoutAutomaticSize = { CGFLOAT_MAX, CGFLOAT_MAX };

#pragma mark - UICollectionViewLayoutAttributes

@implementation UICollectionViewLayoutAttributes {
	UICollectionElementCategory _category;
	NSString *_kind;
}

@synthesize center = _center;
@synthesize size = _size;
@synthesize transform = _transform;
@synthesize alpha = _alpha;
@synthesize zIndex = _zIndex;
@synthesize hidden = _hidden;
@synthesize indexPath = _indexPath;

- (CATransform3D)transform3D { return CATransform3DMakeAffineTransform(_transform); }
- (void)setTransform3D:(CATransform3D)transform { _transform = CATransform3DGetAffineTransform(transform); }

- (instancetype)init
{
	if ((self = [super init])) {
		_alpha = 1;
		_transform = CGAffineTransformIdentity;
	}
	return self;
}

- (instancetype)_initWithCategory:(UICollectionElementCategory)category kind:(NSString *)kind indexPath:(NSIndexPath *)indexPath
{
	if ((self = [self init])) {
		_category = category;
		_kind = [kind copy];
		_indexPath = indexPath;
	}
	return self;
}

+ (instancetype)layoutAttributesForCellWithIndexPath:(NSIndexPath *)indexPath
{
	return [[self alloc] _initWithCategory:UICollectionElementCategoryCell kind:nil indexPath:indexPath];
}

+ (instancetype)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind withIndexPath:(NSIndexPath *)indexPath
{
	return [[self alloc] _initWithCategory:UICollectionElementCategorySupplementaryView kind:kind indexPath:indexPath];
}

+ (instancetype)layoutAttributesForDecorationViewOfKind:(NSString *)kind withIndexPath:(NSIndexPath *)indexPath
{
	return [[self alloc] _initWithCategory:UICollectionElementCategoryDecorationView kind:kind indexPath:indexPath];
}

- (UICollectionElementCategory)representedElementCategory { return _category; }
- (NSString *)representedElementKind { return _kind; }

- (CGRect)frame
{
	return CGRectMake(_center.x - _size.width / 2, _center.y - _size.height / 2, _size.width, _size.height);
}

- (void)setFrame:(CGRect)frame
{
	_size = frame.size;
	_center = CGPointMake(CGRectGetMidX(frame), CGRectGetMidY(frame));
}

- (CGRect)bounds { return CGRectMake(0, 0, _size.width, _size.height); }
- (void)setBounds:(CGRect)bounds { _size = bounds.size; }

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionViewLayoutAttributes *copy = [[[self class] allocWithZone:zone] _initWithCategory:_category kind:_kind indexPath:_indexPath];
	copy->_center = _center;
	copy->_size = _size;
	copy->_transform = _transform;
	copy->_alpha = _alpha;
	copy->_zIndex = _zIndex;
	copy->_hidden = _hidden;
	return copy;
}

@end

#pragma mark - Invalidation and update descriptions

@implementation UICollectionViewLayoutInvalidationContext {
	NSMutableArray<NSIndexPath *> *_items;
	NSMutableDictionary<NSString *, NSArray<NSIndexPath *> *> *_supplementary, *_decorations;
	NSArray<NSIndexPath *> *_previousMoving, *_targetMoving;
	CGPoint _movementTarget;
}

static void addElements(NSMutableDictionary *__strong *into, NSString *kind, NSArray *paths)
{
	if (*into == nil)
		*into = [NSMutableDictionary dictionary];
	(*into)[kind] = [(*into)[kind] ?: @[] arrayByAddingObjectsFromArray:paths];
}

- (void)invalidateSupplementaryElementsOfKind:(NSString *)kind atIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	addElements(&_supplementary, kind, paths);
}

- (void)invalidateDecorationElementsOfKind:(NSString *)kind atIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	addElements(&_decorations, kind, paths);
}

- (NSDictionary *)invalidatedSupplementaryIndexPaths { return [_supplementary copy]; }
- (NSDictionary *)invalidatedDecorationIndexPaths { return [_decorations copy]; }
- (NSArray<NSIndexPath *> *)previousIndexPathsForInteractivelyMovingItems { return _previousMoving; }
- (NSArray<NSIndexPath *> *)targetIndexPathsForInteractivelyMovingItems { return _targetMoving; }
- (CGPoint)interactiveMovementTarget { return _movementTarget; }

- (void)_setMovementFrom:(NSArray<NSIndexPath *> *)previous to:(NSArray<NSIndexPath *> *)targets position:(CGPoint)position
{
	_previousMoving = [previous copy];
	_targetMoving = [targets copy];
	_movementTarget = position;
}

@synthesize contentOffsetAdjustment = _contentOffsetAdjustment;
@synthesize contentSizeAdjustment = _contentSizeAdjustment;

/* A context from invalidateLayout asks for everything. */
- (BOOL)invalidateEverything { return _items == nil; }
- (BOOL)invalidateDataSourceCounts { return NO; }
- (NSArray<NSIndexPath *> *)invalidatedItemIndexPaths { return [_items copy]; }

- (void)invalidateItemsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	if (_items == nil)
		_items = [NSMutableArray array];
	[_items addObjectsFromArray:paths];
}

@end

@implementation UICollectionViewFlowLayoutInvalidationContext
@synthesize invalidateFlowLayoutDelegateMetrics = _invalidateFlowLayoutDelegateMetrics;
@synthesize invalidateFlowLayoutAttributes = _invalidateFlowLayoutAttributes;

- (instancetype)init
{
	if ((self = [super init]))
		_invalidateFlowLayoutDelegateMetrics = _invalidateFlowLayoutAttributes = YES;
	return self;
}

@end

@implementation UICollectionViewUpdateItem {
	NSIndexPath *_before, *_after;
	UICollectionUpdateAction _action;
}

- (instancetype)_initWithBefore:(NSIndexPath *)before after:(NSIndexPath *)after action:(UICollectionUpdateAction)action
{
	if ((self = [super init])) {
		_before = before;
		_after = after;
		_action = action;
	}
	return self;
}

- (NSIndexPath *)indexPathBeforeUpdate { return _before; }
- (NSIndexPath *)indexPathAfterUpdate { return _after; }
- (UICollectionUpdateAction)updateAction { return _action; }

@end

#pragma mark - UICollectionViewLayout

@implementation UICollectionViewLayout {
	__weak UICollectionView *_collectionView;
	NSMutableDictionary<NSString *, Class> *_decorationClasses;
}

- (instancetype)init
{
	return [super init];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [super init];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (UICollectionView *)collectionView { return _collectionView; }
- (void)_setCollectionView:(UICollectionView *)collectionView { _collectionView = collectionView; }
- (void)prepareLayout {}

+ (Class)invalidationContextClass
{
	return [UICollectionViewLayoutInvalidationContext class];
}

- (void)invalidateLayout
{
	[self invalidateLayoutWithContext:[[[[self class] invalidationContextClass] alloc] init]];
}

/* The whole layout is prepared again whatever the context names. */
- (void)invalidateLayoutWithContext:(UICollectionViewLayoutInvalidationContext *)context
{
	[_collectionView _layoutInvalidated];
}

- (UICollectionViewLayoutInvalidationContext *)invalidationContextForBoundsChange:(CGRect)bounds
{
	return [[[[self class] invalidationContextClass] alloc] init];
}

- (void)prepareForCollectionViewUpdates:(NSArray<UICollectionViewUpdateItem *> *)items {}
- (void)finalizeCollectionViewUpdates {}

- (NSArray<UICollectionViewLayoutAttributes *> *)layoutAttributesForElementsInRect:(CGRect)rect { return nil; }
- (UICollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)indexPath { return nil; }
- (UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath { return nil; }
- (UICollectionViewLayoutAttributes *)layoutAttributesForDecorationViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath { return nil; }
- (CGPoint)targetContentOffsetForProposedContentOffset:(CGPoint)offset { return offset; }
- (CGPoint)targetContentOffsetForProposedContentOffset:(CGPoint)offset withScrollingVelocity:(CGPoint)velocity { return offset; }
- (CGSize)collectionViewContentSize { return CGSizeZero; }
- (BOOL)shouldInvalidateLayoutForBoundsChange:(CGRect)bounds { return NO; }

- (void)registerClass:(Class)viewClass forDecorationViewOfKind:(NSString *)kind
{
	if (_decorationClasses == nil)
		_decorationClasses = [NSMutableDictionary dictionary];
	_decorationClasses[kind] = viewClass;
}

- (Class)_decorationClassForKind:(NSString *)kind { return _decorationClasses[kind]; }
- (UICollectionLayoutListConfiguration *)_listConfigurationForSection:(NSInteger)section { return nil; }
- (BOOL)_usesEstimatedSizeAtIndexPath:(NSIndexPath *)indexPath { return NO; }
- (BOOL)_setPreferredSize:(CGSize)size forIndexPath:(NSIndexPath *)indexPath { return NO; }
- (NSArray<NSIndexPath *> *)_indexPathsToMeasure { return @[]; }
- (void)_forgetPreferredSizes {}
- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point { return delta; }

@end

#pragma mark - UICollectionViewFlowLayout

@implementation UICollectionViewFlowLayout {
	NSMutableArray<NSMutableArray<UICollectionViewLayoutAttributes *> *> *_items;
	NSMutableArray *_headers, *_footers;                  /* attributes or NSNull */
	NSMutableArray<NSValue *> *_extents;                  /* main axis start and end of a section */
	NSMutableDictionary<NSIndexPath *, NSValue *> *_preferred;
	CGSize _contentSize;
	CGFloat _preparedCross;
}

@synthesize minimumLineSpacing = _minimumLineSpacing;
@synthesize minimumInteritemSpacing = _minimumInteritemSpacing;
@synthesize itemSize = _itemSize;
@synthesize estimatedItemSize = _estimatedItemSize;
@synthesize scrollDirection = _scrollDirection;
@synthesize headerReferenceSize = _headerReferenceSize;
@synthesize footerReferenceSize = _footerReferenceSize;
@synthesize sectionInset = _sectionInset;
@synthesize sectionHeadersPinToVisibleBounds = _sectionHeadersPinToVisibleBounds;
@synthesize sectionFootersPinToVisibleBounds = _sectionFootersPinToVisibleBounds;
@synthesize sectionInsetReference = _sectionInsetReference;

+ (Class)invalidationContextClass
{
	return [UICollectionViewFlowLayoutInvalidationContext class];
}

- (void)_flowInit
{
	/* The documented defaults. */
	_itemSize = CGSizeMake(50, 50);
	_minimumLineSpacing = _minimumInteritemSpacing = 10;
}

- (instancetype)init
{
	if ((self = [super init]))
		[self _flowInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _flowInit];
	if (self != nil)
		UINibDecodeFlowLayout(self, coder);
	return self;
}

- (void)setItemSize:(CGSize)size { _itemSize = size; [self invalidateLayout]; }
- (void)setSectionInset:(UIEdgeInsets)inset { _sectionInset = inset; [self invalidateLayout]; }
- (void)setMinimumLineSpacing:(CGFloat)spacing { _minimumLineSpacing = spacing; [self invalidateLayout]; }
- (void)setMinimumInteritemSpacing:(CGFloat)spacing { _minimumInteritemSpacing = spacing; [self invalidateLayout]; }
- (void)setScrollDirection:(UICollectionViewScrollDirection)direction { _scrollDirection = direction; [self invalidateLayout]; }
- (void)setHeaderReferenceSize:(CGSize)size { _headerReferenceSize = size; [self invalidateLayout]; }
- (void)setFooterReferenceSize:(CGSize)size { _footerReferenceSize = size; [self invalidateLayout]; }

- (BOOL)_usesEstimatedSizeAtIndexPath:(NSIndexPath *)indexPath
{
	return !CGSizeEqualToSize(_estimatedItemSize, CGSizeZero);
}

- (BOOL)_setPreferredSize:(CGSize)size forIndexPath:(NSIndexPath *)indexPath
{
	NSValue *value = [NSValue valueWithSize:NSSizeFromCGSize(size)];
	if ([_preferred[indexPath] isEqual:value])
		return NO;
	if (_preferred == nil)
		_preferred = [NSMutableDictionary dictionary];
	_preferred[indexPath] = value;
	return YES;
}

- (void)_forgetPreferredSizes
{
	[_preferred removeAllObjects];
}

/* A rectangle from main and cross axis coordinates. */
- (CGRect)_rectMain:(CGFloat)main cross:(CGFloat)cross mainLength:(CGFloat)mainLength crossLength:(CGFloat)crossLength
{
	if (_scrollDirection == UICollectionViewScrollDirectionVertical)
		return CGRectMake(cross, main, crossLength, mainLength);
	return CGRectMake(main, cross, mainLength, crossLength);
}

- (CGSize)_sizeForItem:(NSIndexPath *)path
{
	NSValue *preferred = _preferred[path];
	if (preferred != nil)
		return NSSizeToCGSize([preferred sizeValue]);
	UICollectionView *view = [self collectionView];
	id<UICollectionViewDelegateFlowLayout> delegate = (id)[view delegate];
	if ([delegate respondsToSelector:@selector(collectionView:layout:sizeForItemAtIndexPath:)])
		return [delegate collectionView:view layout:self sizeForItemAtIndexPath:path];
	if (!CGSizeEqualToSize(_estimatedItemSize, CGSizeZero)
	    && !CGSizeEqualToSize(_estimatedItemSize, UICollectionViewFlowLayoutAutomaticSize))
		return _estimatedItemSize;
	return _itemSize;
}

- (void)prepareLayout
{
	UICollectionView *view = [self collectionView];
	id<UICollectionViewDelegateFlowLayout> delegate = (id)[view delegate];
	BOOL vertical = _scrollDirection == UICollectionViewScrollDirectionVertical;
	UIEdgeInsets content = [view adjustedContentInset];
	CGFloat cross = vertical ? [view bounds].size.width - content.left - content.right
	                         : [view bounds].size.height - content.top - content.bottom;
	_preparedCross = vertical ? [view bounds].size.width : [view bounds].size.height;
	_items = [NSMutableArray array];
	_headers = [NSMutableArray array];
	_footers = [NSMutableArray array];
	_extents = [NSMutableArray array];
	CGFloat main = 0;
	NSInteger sections = [view numberOfSections];
	for (NSInteger s = 0; s < sections; s++) {
		CGFloat start = main;
		UIEdgeInsets inset = _sectionInset;
		CGFloat lineSpacing = _minimumLineSpacing, spacing = _minimumInteritemSpacing;
		CGSize header = _headerReferenceSize, footer = _footerReferenceSize;
		if ([delegate respondsToSelector:@selector(collectionView:layout:insetForSectionAtIndex:)])
			inset = [delegate collectionView:view layout:self insetForSectionAtIndex:s];
		if ([delegate respondsToSelector:@selector(collectionView:layout:minimumLineSpacingForSectionAtIndex:)])
			lineSpacing = [delegate collectionView:view layout:self minimumLineSpacingForSectionAtIndex:s];
		if ([delegate respondsToSelector:@selector(collectionView:layout:minimumInteritemSpacingForSectionAtIndex:)])
			spacing = [delegate collectionView:view layout:self minimumInteritemSpacingForSectionAtIndex:s];
		if ([delegate respondsToSelector:@selector(collectionView:layout:referenceSizeForHeaderInSection:)])
			header = [delegate collectionView:view layout:self referenceSizeForHeaderInSection:s];
		if ([delegate respondsToSelector:@selector(collectionView:layout:referenceSizeForFooterInSection:)])
			footer = [delegate collectionView:view layout:self referenceSizeForFooterInSection:s];
		NSIndexPath *first = [NSIndexPath indexPathForItem:0 inSection:s];
		CGFloat headerLength = vertical ? header.height : header.width;
		if (headerLength > 0) {
			UICollectionViewLayoutAttributes *attributes = [UICollectionViewLayoutAttributes
				layoutAttributesForSupplementaryViewOfKind:UICollectionElementKindSectionHeader withIndexPath:first];
			[attributes setFrame:[self _rectMain:main cross:0 mainLength:headerLength crossLength:cross]];
			[attributes setZIndex:10];
			[_headers addObject:attributes];
			main += headerLength;
		} else {
			[_headers addObject:[NSNull null]];
		}
		CGFloat crossStart = vertical ? inset.left : inset.top;
		CGFloat available = cross - crossStart - (vertical ? inset.right : inset.bottom);
		main += vertical ? inset.top : inset.left;

		NSInteger count = [view numberOfItemsInSection:s];
		NSMutableArray<UICollectionViewLayoutAttributes *> *items = [NSMutableArray arrayWithCapacity:count];
		NSMutableArray<NSValue *> *sizes = [NSMutableArray arrayWithCapacity:count];
		BOOL uniform = YES;
		for (NSInteger i = 0; i < count; i++) {
			CGSize size = [self _sizeForItem:[NSIndexPath indexPathForItem:i inSection:s]];
			[sizes addObject:[NSValue valueWithSize:NSSizeFromCGSize(size)]];
			uniform = uniform && [sizes[i] isEqual:sizes[0]];
		}
		NSInteger i = 0;
		BOOL firstLine = YES;
		NSInteger previousCount = 0;
		CGFloat fullLineSpacing = spacing;
		while (i < count) {
			NSInteger end = i;
			CGFloat used = 0, thickness = 0;
			while (end < count) {
				NSSize size = [sizes[end] sizeValue];
				CGFloat length = vertical ? size.width : size.height;
				CGFloat next = used + length + (end > i ? spacing : 0);
				/* A line holds at least one item. */
				if (end > i && next > available + 0.001)
					break;
				used = next;
				thickness = MAX(thickness, vertical ? size.height : size.width);
				end++;
			}
			NSInteger n = end - i;
			CGFloat sum = used - spacing * (n - 1);
			/* Full lines are justified; the last one keeps the spacing of
			 * the others when all items have one size. */
			CGFloat gap = spacing;
			if (n > 1) {
				if (end < count)
					gap = (available - sum) / (n - 1);
				else if (uniform && !firstLine)
					gap = fullLineSpacing;
				else if (uniform && firstLine) {
					NSSize size = [sizes[i] sizeValue];
					CGFloat length = vertical ? size.width : size.height;
					NSInteger fits = MAX(1, (NSInteger)floor((available + spacing) / (length + spacing)));
					if (fits > 1)
						gap = (available - fits * length) / (fits - 1);
				}
				if (end < count)
					fullLineSpacing = gap;
			}
			CGFloat position = crossStart;
			// QUIRK: a line with one item centres it, but not where the item has a
			// place in a grid: with one size for all items and room for more than one
			// per line, or as the last line after a line of several.  Not documented.
			// Evidence: black-box observation of a Mac Catalyst process on macOS 27.3
			// (tier 2).  Test: tests/src/uikit_scrolling_collectionview.m
			if (n == 1) {
				NSSize size = [sizes[i] sizeValue];
				CGFloat length = vertical ? size.width : size.height;
				BOOL inGrid = uniform ? 2 * length + spacing <= available : end == count && previousCount > 1;
				if (!inGrid)
					position = crossStart + (available - length) / 2;
			}
			previousCount = n;
			for (NSInteger each = i; each < end; each++) {
				NSSize size = [sizes[each] sizeValue];
				CGFloat crossLength = vertical ? size.width : size.height;
				CGFloat mainLength = vertical ? size.height : size.width;
				UICollectionViewLayoutAttributes *attributes = [UICollectionViewLayoutAttributes
					layoutAttributesForCellWithIndexPath:[NSIndexPath indexPathForItem:each inSection:s]];
				[attributes setFrame:[self _rectMain:main + (thickness - mainLength) / 2 cross:position
				                         mainLength:mainLength crossLength:crossLength]];
				[items addObject:attributes];
				position += crossLength + gap;
			}
			main += thickness;
			i = end;
			firstLine = NO;
			if (i < count)
				main += lineSpacing;
		}
		[_items addObject:items];
		main += vertical ? inset.bottom : inset.right;
		CGFloat footerLength = vertical ? footer.height : footer.width;
		if (footerLength > 0) {
			UICollectionViewLayoutAttributes *attributes = [UICollectionViewLayoutAttributes
				layoutAttributesForSupplementaryViewOfKind:UICollectionElementKindSectionFooter withIndexPath:first];
			[attributes setFrame:[self _rectMain:main cross:0 mainLength:footerLength crossLength:cross]];
			[attributes setZIndex:10];
			[_footers addObject:attributes];
			main += footerLength;
		} else {
			[_footers addObject:[NSNull null]];
		}
		[_extents addObject:[NSValue valueWithRange:NSMakeRange((NSUInteger)MAX(start, 0), (NSUInteger)ceil(main - start))]];
	}
	_contentSize = vertical ? CGSizeMake(cross, main) : CGSizeMake(main, cross);
}

- (CGSize)collectionViewContentSize { return _contentSize; }

- (BOOL)shouldInvalidateLayoutForBoundsChange:(CGRect)bounds
{
	CGFloat cross = _scrollDirection == UICollectionViewScrollDirectionVertical ? bounds.size.width : bounds.size.height;
	return cross != _preparedCross;
}

/* A header or footer, moved to the visible edge while its section shows. */
- (UICollectionViewLayoutAttributes *)_pinned:(UICollectionViewLayoutAttributes *)attributes section:(NSInteger)s header:(BOOL)header
{
	if (header ? !_sectionHeadersPinToVisibleBounds : !_sectionFootersPinToVisibleBounds)
		return attributes;
	UICollectionView *view = [self collectionView];
	BOOL vertical = _scrollDirection == UICollectionViewScrollDirectionVertical;
	NSRange extent = [_extents[s] rangeValue];
	CGRect bounds = [view bounds];
	UIEdgeInsets inset = [view adjustedContentInset];
	CGRect frame = [attributes frame];
	CGFloat origin = vertical ? frame.origin.y : frame.origin.x;
	CGFloat length = vertical ? frame.size.height : frame.size.width;
	if (header) {
		CGFloat edge = vertical ? bounds.origin.y + inset.top : bounds.origin.x + inset.left;
		origin = MAX(origin, MIN(edge, NSMaxRange(extent) - length));
	} else {
		CGFloat edge = vertical ? CGRectGetMaxY(bounds) - inset.bottom : CGRectGetMaxX(bounds) - inset.right;
		origin = MIN(origin, MAX(edge - length, extent.location));
	}
	if (vertical)
		frame.origin.y = origin;
	else
		frame.origin.x = origin;
	UICollectionViewLayoutAttributes *moved = [attributes copy];
	[moved setFrame:frame];
	return moved;
}

- (NSArray<UICollectionViewLayoutAttributes *> *)layoutAttributesForElementsInRect:(CGRect)rect
{
	NSMutableArray *result = [NSMutableArray array];
	BOOL vertical = _scrollDirection == UICollectionViewScrollDirectionVertical;
	CGFloat low = vertical ? CGRectGetMinY(rect) : CGRectGetMinX(rect);
	CGFloat high = vertical ? CGRectGetMaxY(rect) : CGRectGetMaxX(rect);
	for (NSUInteger s = 0; s < [_items count]; s++) {
		NSRange extent = [_extents[s] rangeValue];
		if (NSMaxRange(extent) <= low || extent.location >= high)
			continue;
		if (_headers[s] != (id)[NSNull null]) {
			UICollectionViewLayoutAttributes *header = [self _pinned:_headers[s] section:s header:YES];
			if (CGRectIntersectsRect([header frame], rect))
				[result addObject:header];
		}
		for (UICollectionViewLayoutAttributes *attributes in _items[s])
			if (CGRectIntersectsRect([attributes frame], rect))
				[result addObject:attributes];
		if (_footers[s] != (id)[NSNull null]) {
			UICollectionViewLayoutAttributes *footer = [self _pinned:_footers[s] section:s header:NO];
			if (CGRectIntersectsRect([footer frame], rect))
				[result addObject:footer];
		}
	}
	return result;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)path
{
	if ([path section] >= (NSInteger)[_items count] || [path item] >= (NSInteger)[_items[[path section]] count])
		return nil;
	return _items[[path section]][[path item]];
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	NSArray *list = [kind isEqualToString:UICollectionElementKindSectionHeader] ? _headers
		: [kind isEqualToString:UICollectionElementKindSectionFooter] ? _footers : nil;
	if ([path section] >= (NSInteger)[list count] || list[[path section]] == [NSNull null])
		return nil;
	return list[[path section]];
}

@end
