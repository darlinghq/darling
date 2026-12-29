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
#import "UIKitListsPrivate.h"

/* A section's group and a group's direction and repeat count have no public
 * accessors.  Darling's CollectionViewCore keeps them in instance variables,
 * which key-value coding reads. */

#pragma mark - Configuration and environment

@implementation UICollectionViewCompositionalLayoutConfiguration

@synthesize scrollDirection = _scrollDirection;
@synthesize interSectionSpacing = _interSectionSpacing;
@synthesize contentInsetsReference = _contentInsetsReference;
@synthesize boundarySupplementaryItems = _boundarySupplementaryItems;

- (instancetype)init
{
	if ((self = [super init]))
		_boundarySupplementaryItems = @[];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionViewCompositionalLayoutConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.scrollDirection = _scrollDirection;
	copy.interSectionSpacing = _interSectionSpacing;
	copy.contentInsetsReference = _contentInsetsReference;
	copy.boundarySupplementaryItems = _boundarySupplementaryItems;
	return copy;
}

@end

@interface _UILayoutEnvironment : NSObject <NSCollectionLayoutEnvironment, NSCollectionLayoutContainer> {
@public
	CGSize _size;
}
@end

@implementation _UILayoutEnvironment
- (id<NSCollectionLayoutContainer>)container { return self; }
- (NSSize)contentSize { return NSSizeFromCGSize(_size); }
- (NSSize)effectiveContentSize { return NSSizeFromCGSize(_size); }
- (NSDirectionalEdgeInsets)contentInsets { return NSDirectionalEdgeInsetsZero; }
- (NSDirectionalEdgeInsets)effectiveContentInsets { return NSDirectionalEdgeInsetsZero; }
@end

#pragma mark - Layout

@interface _UILayoutSectionState : NSObject {
@public
	NSMutableArray<UICollectionViewLayoutAttributes *> *items;
	NSMutableArray<UICollectionViewLayoutAttributes *> *extras;   /* supplementary and decoration */
	NSMutableArray<UICollectionViewLayoutAttributes *> *pinned;
	CGRect frame;
	BOOL orthogonal;
	UICollectionLayoutListConfiguration *list;
	CGFloat orthogonalWidth, orthogonalExtent;
}
@end

@implementation _UILayoutSectionState
@end

@implementation UICollectionViewCompositionalLayout {
	NSCollectionLayoutSection *_fixedSection;
	UICollectionViewCompositionalLayoutSectionProvider _provider;
	UICollectionViewCompositionalLayoutConfiguration *_configuration;
	NSMutableArray<_UILayoutSectionState *> *_states;
	NSMutableDictionary<NSIndexPath *, NSValue *> *_preferred;
	NSMutableSet<NSIndexPath *> *_estimated;
	NSMutableSet<NSIndexPath *> *_uniform;
	NSMutableDictionary<NSNumber *, NSNumber *> *_orthogonalOffsets;
	CGSize _contentSize;
	CGSize _preparedSize;
}

- (instancetype)_initWithSection:(NSCollectionLayoutSection *)section provider:(UICollectionViewCompositionalLayoutSectionProvider)provider
                   configuration:(UICollectionViewCompositionalLayoutConfiguration *)configuration
{
	if ((self = [super init])) {
		_fixedSection = [section copy];
		_provider = [provider copy];
		_configuration = [configuration copy] ?: [[UICollectionViewCompositionalLayoutConfiguration alloc] init];
		_preferred = [NSMutableDictionary dictionary];
		_estimated = [NSMutableSet set];
		_uniform = [NSMutableSet set];
		_orthogonalOffsets = [NSMutableDictionary dictionary];
	}
	return self;
}

- (instancetype)initWithSection:(NSCollectionLayoutSection *)section
{
	return [self _initWithSection:section provider:nil configuration:nil];
}

- (instancetype)initWithSection:(NSCollectionLayoutSection *)section configuration:(UICollectionViewCompositionalLayoutConfiguration *)configuration
{
	return [self _initWithSection:section provider:nil configuration:configuration];
}

- (instancetype)initWithSectionProvider:(UICollectionViewCompositionalLayoutSectionProvider)provider
{
	return [self _initWithSection:nil provider:provider configuration:nil];
}

- (instancetype)initWithSectionProvider:(UICollectionViewCompositionalLayoutSectionProvider)provider
                          configuration:(UICollectionViewCompositionalLayoutConfiguration *)configuration
{
	return [self _initWithSection:nil provider:provider configuration:configuration];
}

- (UICollectionViewCompositionalLayoutConfiguration *)configuration { return [_configuration copy]; }

- (void)setConfiguration:(UICollectionViewCompositionalLayoutConfiguration *)configuration
{
	_configuration = [configuration copy];
	[self invalidateLayout];
}

- (BOOL)_usesEstimatedSizeAtIndexPath:(NSIndexPath *)path { return [_estimated containsObject:path]; }

- (UICollectionLayoutListConfiguration *)_listConfigurationForSection:(NSInteger)section
{
	return section < (NSInteger)[_states count] ? _states[section]->list : nil;
}

- (BOOL)_setPreferredSize:(CGSize)size forIndexPath:(NSIndexPath *)path
{
	NSValue *value = [NSValue valueWithSize:NSSizeFromCGSize(size)];
	if ([_preferred[path] isEqual:value])
		return NO;
	_preferred[path] = value;
	return YES;
}

- (void)_forgetPreferredSizes { [_preferred removeAllObjects]; }

- (NSArray<NSIndexPath *> *)_indexPathsToMeasure
{
	NSMutableArray *paths = [NSMutableArray array];
	for (NSIndexPath *path in _uniform)
		if (_preferred[path] == nil)
			[paths addObject:path];
	return paths;
}

static CGFloat resolve(NSCollectionLayoutDimension *dimension, CGSize container)
{
	if ([dimension isFractionalWidth])
		return container.width * [dimension dimension];
	if ([dimension isFractionalHeight])
		return container.height * [dimension dimension];
	return [dimension dimension];
}

static CGRect inset(CGRect rect, NSDirectionalEdgeInsets insets)
{
	return CGRectMake(rect.origin.x + insets.leading, rect.origin.y + insets.top,
	                  MAX(0, rect.size.width - insets.leading - insets.trailing),
	                  MAX(0, rect.size.height - insets.top - insets.bottom));
}

/* The size of an item in a container, using what its cell asked for where the
 * dimension is an estimate. */
- (CGSize)_sizeOfItem:(NSCollectionLayoutItem *)item container:(CGSize)container index:(NSIndexPath *)path
{
	NSCollectionLayoutDimension *width = [[item layoutSize] widthDimension], *height = [[item layoutSize] heightDimension];
	CGSize size = CGSizeMake(resolve(width, container), resolve(height, container));
	NSValue *preferred = path != nil ? _preferred[path] : nil;
	if (preferred != nil) {
		if ([width isEstimated])
			size.width = [preferred sizeValue].width + [item contentInsets].leading + [item contentInsets].trailing;
		if ([height isEstimated])
			size.height = [preferred sizeValue].height + [item contentInsets].top + [item contentInsets].bottom;
	}
	return size;
}

/* Lays one group at origin, taking items from *next.  Returns the size used. */
- (CGSize)_placeGroup:(NSCollectionLayoutGroup *)group at:(CGPoint)origin size:(CGSize)size section:(NSInteger)section
                 next:(NSInteger *)next count:(NSInteger)count into:(NSMutableArray *)attributes
{
	BOOL vertical = [[group valueForKey:@"vertical"] boolValue];
	NSInteger repeat = [[group valueForKey:@"count"] integerValue];
	/* count instances of one subitem keeping its own size (iOS 16), where
	 * the older repeating groups share the space among them. */
	BOOL ownSize = [[group valueForKey:@"repeating"] boolValue];
	NSArray<NSCollectionLayoutItem *> *subitems = [group subitems];
	CGSize used = size;
	if ([subitems count] == 0)
		return used;
	BOOL estimatedAlong = [vertical ? [[group layoutSize] heightDimension] : [[group layoutSize] widthDimension] isEstimated];
	BOOL estimatedCross = [vertical ? [[group layoutSize] widthDimension] : [[group layoutSize] heightDimension] isEstimated];
	CGFloat along = vertical ? size.height : size.width;
	NSCollectionLayoutSpacing *spacing = [group interItemSpacing];
	CGFloat gap = [spacing spacing];

	/* Which subitems fill the group. */
	NSMutableArray<NSCollectionLayoutItem *> *slots = [NSMutableArray array];
	NSMutableArray<NSValue *> *sizes = [NSMutableArray array];
	CGFloat filled = 0;
	CGSize container = size;
	// QUIRK: fractional dimensions of a repeated subitem are of the group's
	// size less the spacing between the instances.  Evidence: black box on
	// macOS 26.7.3 (Mac Catalyst), tier 2.  Test:
	// tests/src/uikit_compositional_repeating.m
	if (ownSize && repeat > 1) {
		if (vertical)
			container.height = MAX(0, container.height - gap * (repeat - 1));
		else
			container.width = MAX(0, container.width - gap * (repeat - 1));
	}
	for (NSUInteger i = 0; ; i++) {
		if (repeat > 0 ? i >= (NSUInteger)repeat : (estimatedAlong && i >= [subitems count]))
			break;
		if (*next + (NSInteger)[slots count] >= count)
			break;
		NSCollectionLayoutItem *item = subitems[i % [subitems count]];
		NSIndexPath *path = [item isKindOfClass:[NSCollectionLayoutGroup class]] ? nil
			: [NSIndexPath indexPathForItem:*next + (NSInteger)[slots count] inSection:section];
		CGSize itemSize = [self _sizeOfItem:item container:container index:path];
		if (repeat > 0 && !ownSize) {
			CGFloat share = (along - gap * (repeat - 1)) / repeat;
			if (vertical)
				itemSize.height = share;
			else
				itemSize.width = share;
		}
		CGFloat length = vertical ? itemSize.height : itemSize.width;
		CGFloat total = filled + length + ([slots count] > 0 ? gap : 0);
		if (repeat == 0 && !estimatedAlong && [slots count] > 0 && total > along + 0.001)
			break;
		filled = total;
		[slots addObject:item];
		[sizes addObject:[NSValue valueWithSize:NSSizeFromCGSize(itemSize)]];
		if (length <= 0)
			break;
	}
	/* Uniform dimensions: all siblings get the largest size among them. */
	CGFloat uniformWidth = 0, uniformHeight = 0;
	for (NSUInteger i = 0; i < [slots count]; i++) {
		NSCollectionLayoutSize *layoutSize = [slots[i] layoutSize];
		CGSize itemSize = NSSizeToCGSize([sizes[i] sizeValue]);
		if ([[layoutSize widthDimension] isUniformAcrossSiblings])
			uniformWidth = MAX(uniformWidth, itemSize.width);
		if ([[layoutSize heightDimension] isUniformAcrossSiblings])
			uniformHeight = MAX(uniformHeight, itemSize.height);
	}
	for (NSUInteger i = 0; i < [slots count]; i++) {
		NSCollectionLayoutSize *layoutSize = [slots[i] layoutSize];
		CGSize itemSize = NSSizeToCGSize([sizes[i] sizeValue]);
		if ([[layoutSize widthDimension] isUniformAcrossSiblings])
			itemSize.width = uniformWidth;
		if ([[layoutSize heightDimension] isUniformAcrossSiblings])
			itemSize.height = uniformHeight;
		sizes[i] = [NSValue valueWithSize:NSSizeFromCGSize(itemSize)];
	}
	if ([spacing isFlexibleSpacing] && [slots count] > 1)
		gap = MAX(gap, gap + (along - filled) / ([slots count] - 1));

	CGFloat position = 0, cross = 0;
	for (NSUInteger i = 0; i < [slots count] && *next < count; i++) {
		NSCollectionLayoutItem *item = slots[i];
		CGSize itemSize = NSSizeToCGSize([sizes[i] sizeValue]);
		CGPoint at = vertical ? CGPointMake(origin.x, origin.y + position) : CGPointMake(origin.x + position, origin.y);
		if ([item isKindOfClass:[NSCollectionLayoutGroup class]]) {
			CGRect frame = inset((CGRect){at, itemSize}, [item contentInsets]);
			CGSize nested = [self _placeGroup:(NSCollectionLayoutGroup *)item at:frame.origin size:frame.size
			                          section:section next:next count:count into:attributes];
			itemSize.width = nested.width + [item contentInsets].leading + [item contentInsets].trailing;
			itemSize.height = nested.height + [item contentInsets].top + [item contentInsets].bottom;
		} else {
			NSIndexPath *path = [NSIndexPath indexPathForItem:*next inSection:section];
			if ([[[item layoutSize] widthDimension] isEstimated] || [[[item layoutSize] heightDimension] isEstimated])
				[_estimated addObject:path];
			if ([[[item layoutSize] widthDimension] isUniformAcrossSiblings]
			    || [[[item layoutSize] heightDimension] isUniformAcrossSiblings])
				[_uniform addObject:path];
			UICollectionViewLayoutAttributes *each = [UICollectionViewLayoutAttributes layoutAttributesForCellWithIndexPath:path];
			[each setFrame:inset((CGRect){at, itemSize}, [item contentInsets])];
			[attributes addObject:each];
			(*next)++;
		}
		position += (vertical ? itemSize.height : itemSize.width) + gap;
		cross = MAX(cross, vertical ? itemSize.width : itemSize.height);
	}
	if (estimatedAlong) {
		CGFloat length = MAX(0, position - gap);
		if (vertical)
			used.height = length;
		else
			used.width = length;
	}
	if (estimatedCross) {
		if (vertical)
			used.width = cross;
		else
			used.height = cross;
	}
	return used;
}

static BOOL isLeadingBoundary(NSRectAlignment alignment, BOOL vertical)
{
	if (vertical)
		return alignment == NSRectAlignmentTop || alignment == NSRectAlignmentTopLeading || alignment == NSRectAlignmentTopTrailing;
	return alignment == NSRectAlignmentLeading || alignment == NSRectAlignmentTopLeading || alignment == NSRectAlignmentBottomLeading;
}

- (void)prepareLayout
{
	UICollectionView *view = [self collectionView];
	UIEdgeInsets content = [view adjustedContentInset];
	CGSize container = CGSizeMake([view bounds].size.width - content.left - content.right,
	                              [view bounds].size.height - content.top - content.bottom);
	_preparedSize = [view bounds].size;
	BOOL vertical = [_configuration scrollDirection] == UICollectionViewScrollDirectionVertical;
	_states = [NSMutableArray array];
	[_estimated removeAllObjects];
	[_uniform removeAllObjects];
	CGFloat main = 0;
	NSInteger sections = [view numberOfSections];
	for (NSInteger s = 0; s < sections; s++) {
		_UILayoutEnvironment *environment = [[_UILayoutEnvironment alloc] init];
		environment->_size = container;
		NSCollectionLayoutSection *section = _provider != nil ? _provider(s, environment) : _fixedSection;
		if (section == nil)
			[NSException raise:NSInternalInconsistencyException format:@"no layout section for section %ld", (long)s];
		if (s > 0)
			main += [_configuration interSectionSpacing];
		_UILayoutSectionState *state = [[_UILayoutSectionState alloc] init];
		state->items = [NSMutableArray array];
		state->extras = [NSMutableArray array];
		state->pinned = [NSMutableArray array];
		state->list = _UIKitListConfigurationOfSection(section);
		[_states addObject:state];
		NSDirectionalEdgeInsets margins = [section contentInsets];
		UIContentInsetsReference reference = [section contentInsetsReference];
		if (reference == UIContentInsetsReferenceAutomatic)
			reference = [_configuration contentInsetsReference];
		/* The referenced edges of the view add to the section's insets across the scrolling axis. */
		UIEdgeInsets referenced = UIEdgeInsetsZero;
		if (reference == UIContentInsetsReferenceSafeArea)
			referenced = [[self collectionView] safeAreaInsets];
		else if (reference == UIContentInsetsReferenceLayoutMargins)
			referenced = [[self collectionView] layoutMargins];
		if (vertical) {
			margins.leading += referenced.left;
			margins.trailing += referenced.right;
		} else {
			margins.top += referenced.top;
			margins.bottom += referenced.bottom;
		}
		CGSize inner = CGSizeMake(container.width - (vertical ? margins.leading + margins.trailing : 0),
		                          container.height - (vertical ? 0 : margins.top + margins.bottom));
		CGFloat start = main;
		NSIndexPath *first = [NSIndexPath indexPathForItem:0 inSection:s];
		NSMutableArray<NSCollectionLayoutBoundarySupplementaryItem *> *trailing = [NSMutableArray array];
		void (^addBoundary)(NSCollectionLayoutBoundarySupplementaryItem *, CGFloat *) =
			^(NSCollectionLayoutBoundarySupplementaryItem *item, CGFloat *cursor) {
			CGSize size = [self _sizeOfItem:item container:vertical ? CGSizeMake(inner.width, container.height)
			                                                        : CGSizeMake(container.width, inner.height) index:nil];
			UICollectionViewLayoutAttributes *attributes = [UICollectionViewLayoutAttributes
				layoutAttributesForSupplementaryViewOfKind:[item elementKind] withIndexPath:first];
			CGRect frame = vertical ? CGRectMake(margins.leading, *cursor, size.width, size.height)
			                        : CGRectMake(*cursor, margins.top, size.width, size.height);
			[attributes setFrame:inset(frame, [item contentInsets])];
			[attributes setZIndex:[item zIndex] != 0 ? [item zIndex] : 10];
			[state->extras addObject:attributes];
			if ([item pinToVisibleBounds])
				[state->pinned addObject:attributes];
			*cursor += vertical ? size.height : size.width;
		};
		for (NSCollectionLayoutBoundarySupplementaryItem *item in [section boundarySupplementaryItems]) {
			if (isLeadingBoundary([item alignment], vertical))
				addBoundary(item, &main);
			else
				[trailing addObject:item];
		}
		main += vertical ? margins.top : margins.leading;

		NSCollectionLayoutGroup *group = [section valueForKey:@"group"];
		state->orthogonal = vertical && [section orthogonalScrollingBehavior] != NSCollectionLayoutSectionOrthogonalScrollingBehaviorNone;
		NSInteger count = [view numberOfItemsInSection:s], next = 0;
		CGFloat sideways = margins.leading, thickness = 0;
		CGFloat offset = state->orthogonal ? [_orthogonalOffsets[@(s)] doubleValue] : 0;
		BOOL firstGroup = YES;
		while (next < count) {
			CGSize size = [self _sizeOfItem:group container:vertical ? CGSizeMake(inner.width, container.height)
			                                                         : CGSizeMake(container.width, inner.height) index:nil];
			CGPoint origin;
			if (!firstGroup) {
				if (state->orthogonal)
					sideways += [section interGroupSpacing];
				else
					main += [section interGroupSpacing];
			}
			firstGroup = NO;
			if (state->orthogonal)
				origin = CGPointMake(sideways - offset, main);
			else
				origin = vertical ? CGPointMake(margins.leading, main) : CGPointMake(main, margins.top);
			CGRect frame = inset((CGRect){origin, size}, [group contentInsets]);
			NSInteger before = next;
			CGSize used = [self _placeGroup:group at:frame.origin size:frame.size section:s next:&next count:count into:state->items];
			used.width += [group contentInsets].leading + [group contentInsets].trailing;
			used.height += [group contentInsets].top + [group contentInsets].bottom;
			if (next == before)
				break;
			if (state->orthogonal) {
				sideways += used.width;
				thickness = MAX(thickness, used.height);
			} else {
				main += vertical ? used.height : used.width;
			}
		}
		if (state->orthogonal) {
			main += thickness;
			state->orthogonalWidth = sideways + margins.trailing;
			state->orthogonalExtent = container.width;
		}
		main += vertical ? margins.bottom : margins.trailing;
		for (NSCollectionLayoutBoundarySupplementaryItem *item in trailing)
			addBoundary(item, &main);
		state->frame = vertical ? CGRectMake(0, start, container.width, main - start)
		                        : CGRectMake(start, 0, main - start, container.height);
		for (NSCollectionLayoutDecorationItem *decoration in [section decorationItems]) {
			UICollectionViewLayoutAttributes *attributes = [UICollectionViewLayoutAttributes
				layoutAttributesForDecorationViewOfKind:[decoration elementKind] withIndexPath:first];
			[attributes setFrame:inset(state->frame, [decoration contentInsets])];
			[attributes setZIndex:-1];
			[state->extras addObject:attributes];
		}
	}
	_contentSize = vertical ? CGSizeMake(container.width, main) : CGSizeMake(main, container.height);
}

- (CGSize)collectionViewContentSize { return _contentSize; }

- (BOOL)shouldInvalidateLayoutForBoundsChange:(CGRect)bounds
{
	/* Scrolling alone changes only the origin. */
	return !CGSizeEqualToSize(bounds.size, _preparedSize);
}

- (UICollectionViewLayoutAttributes *)_pinned:(UICollectionViewLayoutAttributes *)attributes state:(_UILayoutSectionState *)state
{
	UICollectionView *view = [self collectionView];
	BOOL vertical = [_configuration scrollDirection] == UICollectionViewScrollDirectionVertical;
	UIEdgeInsets content = [view adjustedContentInset];
	CGRect frame = [attributes frame];
	if (vertical)
		frame.origin.y = MAX(frame.origin.y, MIN([view bounds].origin.y + content.top,
		                                         CGRectGetMaxY(state->frame) - frame.size.height));
	else
		frame.origin.x = MAX(frame.origin.x, MIN([view bounds].origin.x + content.left,
		                                         CGRectGetMaxX(state->frame) - frame.size.width));
	UICollectionViewLayoutAttributes *moved = [attributes copy];
	[moved setFrame:frame];
	return moved;
}

- (NSArray<UICollectionViewLayoutAttributes *> *)layoutAttributesForElementsInRect:(CGRect)rect
{
	NSMutableArray *result = [NSMutableArray array];
	for (_UILayoutSectionState *state in _states) {
		if (!CGRectIntersectsRect(state->frame, rect))
			continue;
		for (UICollectionViewLayoutAttributes *attributes in state->extras) {
			UICollectionViewLayoutAttributes *shown = [state->pinned containsObject:attributes]
				? [self _pinned:attributes state:state] : attributes;
			if (CGRectIntersectsRect([shown frame], rect))
				[result addObject:shown];
		}
		for (UICollectionViewLayoutAttributes *attributes in state->items)
			if (CGRectIntersectsRect([attributes frame], rect))
				[result addObject:attributes];
	}
	return result;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)path
{
	if ([path section] >= (NSInteger)[_states count])
		return nil;
	_UILayoutSectionState *state = _states[[path section]];
	return [path item] < (NSInteger)[state->items count] ? state->items[[path item]] : nil;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	if ([path section] >= (NSInteger)[_states count])
		return nil;
	for (UICollectionViewLayoutAttributes *attributes in _states[[path section]]->extras)
		if ([attributes representedElementCategory] == UICollectionElementCategorySupplementaryView
		    && [[attributes representedElementKind] isEqualToString:kind])
			return attributes;
	return nil;
}

- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point
{
	if (fabs(delta.x) <= fabs(delta.y))
		return delta;
	for (NSUInteger s = 0; s < [_states count]; s++) {
		_UILayoutSectionState *state = _states[s];
		if (!state->orthogonal || point.y < CGRectGetMinY(state->frame) || point.y >= CGRectGetMaxY(state->frame))
			continue;
		CGFloat maximum = MAX(0, state->orthogonalWidth - state->orthogonalExtent);
		CGFloat offset = MIN(MAX([_orthogonalOffsets[@(s)] doubleValue] - delta.x, 0), maximum);
		if (offset != [_orthogonalOffsets[@(s)] doubleValue]) {
			_orthogonalOffsets[@(s)] = @(offset);
			[self invalidateLayout];
		}
		return CGPointZero;
	}
	return delta;
}

@end
