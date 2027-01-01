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
#import "UIKitPrivate.h"
#import "UIKitScrolling.h"
#import "UIKitNibCoding.h"
#import "UIKitListsPrivate.h"
#import "UICollectionViewListsPrivate.h"

#pragma mark - Views

@interface UICollectionReusableView ()
@property (nonatomic, copy) NSString *_reuseIdentifier;
@end

@implementation UICollectionReusableView

@synthesize _reuseIdentifier = __reuseIdentifier;

- (NSString *)reuseIdentifier { return __reuseIdentifier; }
- (void)prepareForReuse {}

- (void)applyLayoutAttributes:(UICollectionViewLayoutAttributes *)attributes
{
}

- (void)willTransitionFromLayout:(UICollectionViewLayout *)oldLayout toLayout:(UICollectionViewLayout *)newLayout {}
- (void)didTransitionFromLayout:(UICollectionViewLayout *)oldLayout toLayout:(UICollectionViewLayout *)newLayout {}

- (UICollectionViewLayoutAttributes *)preferredLayoutAttributesFittingAttributes:(UICollectionViewLayoutAttributes *)attributes
{
	CGSize size = [self sizeThatFits:[attributes size]];
	UICollectionViewLayoutAttributes *preferred = [attributes copy];
	[preferred setSize:size];
	return preferred;
}

@end

@interface UICollectionView (CellTouches)
- (BOOL)_cellShouldHighlight:(UICollectionViewCell *)cell;
- (void)_cell:(UICollectionViewCell *)cell highlighted:(BOOL)highlighted;
- (BOOL)_extendsSelectionWithModifiers:(UIKeyModifierFlags)flags;
- (void)_cellClicked:(UICollectionViewCell *)cell modifiers:(UIKeyModifierFlags)flags;
@end

static UICollectionView *collectionOf(UIView *view)
{
	for (UIView *each = [view superview]; each != nil; each = [each superview])
		if ([each isKindOfClass:[UICollectionView class]])
			return (UICollectionView *)each;
	return nil;
}

@implementation UICollectionViewCell {
	UIView *_contentView;
	UIView *_backgroundView;
	UIView *_selectedBackgroundView;
	BOOL _selected;
	BOOL _highlighted;
	BOOL _tracking;
	BOOL _inside;                 /* a Command or Shift click, not highlighted */
}

- (BOOL)_mayBeLaidOutAlone { return YES; }

- (void)_cellInit
{
	_contentView = [[UIView alloc] initWithFrame:[self bounds]];
	[_contentView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[self addSubview:_contentView];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _cellInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _cellInit];
	if (self != nil)
		UINibDecodeCollectionViewCell(self, coder);
	return self;
}

- (void)dragStateDidChange:(UICollectionViewCellDragState)state {}

- (UIView *)contentView { return _contentView; }
- (BOOL)isSelected { return _selected; }
- (BOOL)isHighlighted { return _highlighted; }
- (UIView *)backgroundView { return _backgroundView; }
- (UIView *)selectedBackgroundView { return _selectedBackgroundView; }

- (void)_updateBackgrounds
{
	[_selectedBackgroundView setHidden:!(_selected || _highlighted)];
	[self _setNeedsUpdateConfiguration];
}

- (void)setSelected:(BOOL)selected
{
	_selected = selected;
	[self _updateBackgrounds];
}

- (void)setHighlighted:(BOOL)highlighted
{
	_highlighted = highlighted;
	[self _updateBackgrounds];
}

- (void)setBackgroundView:(UIView *)view
{
	[_backgroundView removeFromSuperview];
	_backgroundView = view;
	if (view != nil) {
		[view setFrame:[self bounds]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[self insertSubview:view atIndex:0];
	}
}

- (void)setSelectedBackgroundView:(UIView *)view
{
	[_selectedBackgroundView removeFromSuperview];
	_selectedBackgroundView = view;
	if (view != nil) {
		[view setFrame:[self bounds]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[self insertSubview:view belowSubview:_contentView];
		[self _updateBackgrounds];
	}
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	[self _updateConfigurationIfNeeded];
	_UIKitLayoutBackground(self);
}

/* A cell that sizes itself measures its content view. */
- (CGSize)sizeThatFits:(CGSize)size
{
	CGSize fitting = [_contentView sizeThatFits:size];
	return CGSizeEqualToSize(fitting, [_contentView bounds].size) ? size : fitting;
}

- (void)prepareForReuse
{
	[super prepareForReuse];
	[self setSelected:NO];
	[self setHighlighted:NO];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UICollectionView *collection = collectionOf(self);
	_inside = [collection _extendsSelectionWithModifiers:[event modifierFlags]];
	_tracking = !_inside && [collection _cellShouldHighlight:self];
	if (_tracking)
		[collection _cell:self highlighted:YES];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	BOOL inside = CGRectContainsPoint([self bounds], [[touches anyObject] locationInView:self]);
	if (_tracking && inside != _highlighted)
		[collectionOf(self) _cell:self highlighted:inside];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UICollectionView *collection = collectionOf(self);
	BOOL tapped = _inside && CGRectContainsPoint([self bounds], [[touches anyObject] locationInView:self]);
	_inside = NO;
	if (_tracking) {
		_tracking = NO;
		tapped = _highlighted;
		[collection _cell:self highlighted:NO];
	}
	if (tapped)
		[collection _cellClicked:self modifiers:[event modifierFlags]];
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	_tracking = _inside = NO;
	[collectionOf(self) _cell:self highlighted:NO];
}

@end

#pragma mark - Registrations

@implementation UICollectionViewCellRegistration {
	Class _cellClass;
	UICollectionViewCellRegistrationConfigurationHandler _configurationHandler;
}

@synthesize cellClass = _cellClass;
@synthesize configurationHandler = _configurationHandler;

+ (instancetype)registrationWithCellClass:(Class)cellClass configurationHandler:(UICollectionViewCellRegistrationConfigurationHandler)handler
{
	UICollectionViewCellRegistration *registration = [[self alloc] init];
	registration->_cellClass = cellClass;
	registration->_configurationHandler = [handler copy];
	return registration;
}

@end

@implementation UICollectionViewSupplementaryRegistration {
	Class _supplementaryClass;
	NSString *_elementKind;
	UICollectionViewSupplementaryRegistrationConfigurationHandler _configurationHandler;
}

@synthesize supplementaryClass = _supplementaryClass;
@synthesize elementKind = _elementKind;
@synthesize configurationHandler = _configurationHandler;

+ (instancetype)registrationWithSupplementaryClass:(Class)viewClass elementKind:(NSString *)kind
                              configurationHandler:(UICollectionViewSupplementaryRegistrationConfigurationHandler)handler
{
	UICollectionViewSupplementaryRegistration *registration = [[self alloc] init];
	registration->_supplementaryClass = viewClass;
	registration->_elementKind = [kind copy];
	registration->_configurationHandler = [handler copy];
	return registration;
}

@end

#pragma mark - UICollectionView

/* What identifies a shown view: cell, supplementary or decoration kind and
 * index path. */
static NSArray *viewKey(UICollectionElementCategory category, NSString *kind, NSIndexPath *path)
{
	return @[ @(category), kind ?: @"", path ];
}

@implementation UICollectionView {
	UICollectionViewLayout *_layout;
	__weak id<UICollectionViewDataSource> _dataSource;
	UIView *_backgroundView;
	NSMutableArray<NSNumber *> *_counts;
	NSMutableDictionary<NSArray *, UICollectionReusableView *> *_shown;
	NSMutableDictionary<NSArray *, NSMutableArray *> *_reuse;
	NSMutableDictionary<NSString *, Class> *_cellClasses;
	NSMutableDictionary<NSArray *, Class> *_supplementaryClasses;
	NSMutableArray<NSIndexPath *> *_selected;
	/* The ends of the range that Shift extends. */
	NSIndexPath *_anchor, *_rangeEnd;
	BOOL _needsReload;
	BOOL _needsPrepare;
	BOOL _tiling;
	BOOL _derivesVisibleBounds;

	NSInteger _batch;
	NSMutableArray<NSIndexPath *> *_deletedItems, *_insertedItems, *_movedFrom, *_movedTo;
	NSMutableIndexSet *_deletedSections, *_insertedSections;
}

@dynamic delegate;
@synthesize allowsSelection = _allowsSelection;
@synthesize allowsMultipleSelection = _allowsMultipleSelection;

#pragma mark Visible part

/* The collection views that show only what their containing scroll view shows. */
static NSHashTable<UICollectionView *> *derivingViews;

void UICollectionViewContainerBoundsChanged(UIScrollView *container)
{
	for (UICollectionView *view in [derivingViews allObjects])
		if ([view _containingScrollView] == container)
			[view setNeedsLayout];
}

- (UIScrollView *)_containingScrollView
{
	UIView *view = [self superview];
	while (view != nil && ![view isKindOfClass:[UIScrollView class]])
		view = [view superview];
	return (UIScrollView *)view;
}

- (BOOL)_shouldDeriveVisibleBoundsFromContainingScrollView { return _derivesVisibleBounds; }

- (void)_setShouldDeriveVisibleBoundsFromContainingScrollView:(BOOL)derives
{
	if (derives == _derivesVisibleBounds)
		return;
	_derivesVisibleBounds = derives;
	if (derivingViews == nil)
		derivingViews = [NSHashTable weakObjectsHashTable];
	if (derives)
		[derivingViews addObject:self];
	else
		[derivingViews removeObject:self];
	[self setNeedsLayout];
}

- (void)setScrollEnabled:(BOOL)enabled
{
	[super setScrollEnabled:enabled];
	if (_derivesVisibleBounds)
		[self setNeedsLayout];
}

- (BOOL)_canDeriveVisibleBoundsFromContainingScrollView
{
	return _derivesVisibleBounds && ![self isScrollEnabled] && [self _containingScrollView] != nil;
}

/* The part of the bounds whose elements are loaded. */
- (CGRect)_visibleBounds
{
	CGRect bounds = [self bounds];
	if (![self _canDeriveVisibleBoundsFromContainingScrollView])
		return bounds;
	UIScrollView *container = [self _containingScrollView];
	CGRect visible = CGRectIntersection(bounds, [self convertRect:[container bounds] fromView:container]);
	/* Out of sight, a corner stays loaded, as in UIKit. */
	return CGRectIsEmpty(visible) ? (CGRect){ bounds.origin, { 44, 44 } } : visible;
}

- (void)_collectionInit
{
	_shown = [NSMutableDictionary dictionary];
	_reuse = [NSMutableDictionary dictionary];
	_cellClasses = [NSMutableDictionary dictionary];
	_supplementaryClasses = [NSMutableDictionary dictionary];
	_selected = [NSMutableArray array];
	_allowsSelection = YES;
	_needsReload = _needsPrepare = YES;
}

- (instancetype)initWithFrame:(CGRect)frame collectionViewLayout:(UICollectionViewLayout *)layout
{
	if (layout == nil)
		[NSException raise:NSInvalidArgumentException format:@"UICollectionView must be initialized with a non-nil layout parameter"];
	if ((self = [super initWithFrame:frame])) {
		[self _collectionInit];
		_layout = layout;
		[layout _setCollectionView:self];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	return [self initWithFrame:frame collectionViewLayout:[[UICollectionViewFlowLayout alloc] init]];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		[self _collectionInit];
		_layout = [[UICollectionViewFlowLayout alloc] init];
		[_layout _setCollectionView:self];
	}
	if (self != nil)
		UINibDecodeCollectionView(self, coder);
	return self;
}

- (UICollectionViewLayout *)collectionViewLayout { return _layout; }
- (void)setCollectionViewLayout:(UICollectionViewLayout *)layout { [self setCollectionViewLayout:layout animated:NO]; }

- (void)setCollectionViewLayout:(UICollectionViewLayout *)layout animated:(BOOL)animated
{
	if (layout == _layout || layout == nil)
		return;
	UICollectionViewLayout *old = _layout;
	NSArray *views = [_shown allValues];
	for (UICollectionReusableView *view in views)
		[view willTransitionFromLayout:old toLayout:layout];
	[old prepareForTransitionToLayout:layout];
	[layout prepareForTransitionFromLayout:old];
	[old _setCollectionView:nil];
	_layout = layout;
	[layout _setCollectionView:self];
	[self _recycleAll];
	[self _layoutInvalidated];
	[layout finalizeLayoutTransition];
	for (UICollectionReusableView *view in views)
		[view didTransitionFromLayout:old toLayout:layout];
}

- (void)setCollectionViewLayout:(UICollectionViewLayout *)layout animated:(BOOL)animated completion:(void (^)(BOOL))completion
{
	[self setCollectionViewLayout:layout animated:animated];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), ^{ completion(YES); });
}

- (id<UICollectionViewDataSource>)dataSource { return _dataSource; }

- (void)setDataSource:(id<UICollectionViewDataSource>)dataSource
{
	_dataSource = dataSource;
	[self reloadData];
}

- (UIView *)backgroundView { return _backgroundView; }

- (void)setBackgroundView:(UIView *)view
{
	[_backgroundView removeFromSuperview];
	_backgroundView = view;
	if (view != nil)
		[self insertSubview:view atIndex:0];
	[self setNeedsLayout];
}

- (void)_layoutInvalidated
{
	_needsPrepare = YES;
	[self setNeedsLayout];
}

- (void)setBounds:(CGRect)bounds
{
	if (!_needsPrepare && [_layout shouldInvalidateLayoutForBoundsChange:bounds])
		_needsPrepare = YES;
	[super setBounds:bounds];
}

#pragma mark Registration and reuse

- (void)registerClass:(Class)cellClass forCellWithReuseIdentifier:(NSString *)identifier
{
	_cellClasses[identifier] = cellClass;
}

- (void)registerClass:(Class)viewClass forSupplementaryViewOfKind:(NSString *)kind withReuseIdentifier:(NSString *)identifier
{
	_supplementaryClasses[@[ kind, identifier ]] = viewClass;
}

/* A nib takes the place of a class registered for the identifier, and the
 * other way round; the registrations share one table. */
- (void)registerNib:(UINib *)nib forCellWithReuseIdentifier:(NSString *)identifier
{
	_cellClasses[identifier] = (id)nib;
}

- (void)registerNib:(UINib *)nib forSupplementaryViewOfKind:(NSString *)kind withReuseIdentifier:(NSString *)identifier
{
	_supplementaryClasses[@[ kind, identifier ]] = (id)nib;
}

- (UICollectionReusableView *)_viewWithQueue:(NSArray *)queue class:(Class)viewClass identifier:(NSString *)identifier
                                  attributes:(UICollectionViewLayoutAttributes *)attributes
{
	UICollectionReusableView *view = [_reuse[queue] lastObject];
	if (view != nil) {
		[_reuse[queue] removeLastObject];
		[view prepareForReuse];
	} else {
		if ([(id)viewClass isKindOfClass:[UINib class]])
			view = UINibInstantiateReusableView((UINib *)viewClass, [UICollectionReusableView class]);
		else
			view = [[viewClass alloc] initWithFrame:attributes != nil ? [attributes frame] : CGRectZero];
		[view set_reuseIdentifier:identifier];
	}
	if (attributes != nil) {
		[view setFrame:[attributes frame]];
		[view applyLayoutAttributes:attributes];
	}
	return view;
}

- (UICollectionViewCell *)dequeueReusableCellWithReuseIdentifier:(NSString *)identifier forIndexPath:(NSIndexPath *)path
{
	UICollectionViewCell *again = [self _reconfiguringCellFor:identifier indexPath:path];
	if (again != nil)
		return again;
	Class cellClass = _cellClasses[identifier];
	if (cellClass == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"could not dequeue a cell with identifier %@: register a class for the identifier", identifier];
	return (UICollectionViewCell *)[self _viewWithQueue:@[ @"", identifier ] class:cellClass identifier:identifier
	                                         attributes:[_layout layoutAttributesForItemAtIndexPath:path]];
}

- (UICollectionReusableView *)dequeueReusableSupplementaryViewOfKind:(NSString *)kind withReuseIdentifier:(NSString *)identifier
                                                        forIndexPath:(NSIndexPath *)path
{
	Class viewClass = _supplementaryClasses[@[ kind, identifier ]];
	if (viewClass == nil)
		[NSException raise:NSInternalInconsistencyException
		            format:@"could not dequeue a %@ view with identifier %@: register a class for it", kind, identifier];
	return [self _viewWithQueue:@[ kind, identifier ] class:viewClass identifier:identifier
	                 attributes:[_layout layoutAttributesForSupplementaryViewOfKind:kind atIndexPath:path]];
}

- (UICollectionViewCell *)dequeueConfiguredReusableCellWithRegistration:(UICollectionViewCellRegistration *)registration
                                                           forIndexPath:(NSIndexPath *)path item:(id)item
{
	NSString *identifier = [NSString stringWithFormat:@"registration-%p", registration];
	if ([registration cellNib] != nil)
		[self registerNib:[registration cellNib] forCellWithReuseIdentifier:identifier];
	else
		_cellClasses[identifier] = [registration cellClass];
	UICollectionViewCell *cell = [self dequeueReusableCellWithReuseIdentifier:identifier forIndexPath:path];
	[registration configurationHandler](cell, path, item);
	return cell;
}

- (UICollectionReusableView *)dequeueConfiguredReusableSupplementaryViewWithRegistration:(UICollectionViewSupplementaryRegistration *)registration
                                                                            forIndexPath:(NSIndexPath *)path
{
	NSString *identifier = [NSString stringWithFormat:@"registration-%p", registration];
	if ([registration supplementaryNib] != nil)
		[self registerNib:[registration supplementaryNib] forSupplementaryViewOfKind:[registration elementKind]
		      withReuseIdentifier:identifier];
	else
		_supplementaryClasses[@[ [registration elementKind], identifier ]] = [registration supplementaryClass];
	UICollectionReusableView *view = [self dequeueReusableSupplementaryViewOfKind:[registration elementKind]
	                                                          withReuseIdentifier:identifier forIndexPath:path];
	[registration configurationHandler](view, [registration elementKind], path);
	return view;
}

- (void)_recycle:(NSArray *)key
{
	UICollectionReusableView *view = _shown[key];
	[_shown removeObjectForKey:key];
	[view removeFromSuperview];
	BOOL cell = [key[0] unsignedIntegerValue] == UICollectionElementCategoryCell;
	NSString *identifier = [view reuseIdentifier];
	if (identifier != nil) {
		NSArray *queue = @[ cell ? @"" : key[1], identifier ];
		if (_reuse[queue] == nil)
			_reuse[queue] = [NSMutableArray array];
		[_reuse[queue] addObject:view];
	}
	if (cell && [[self delegate] respondsToSelector:@selector(collectionView:didEndDisplayingCell:forItemAtIndexPath:)])
		[[self delegate] collectionView:self didEndDisplayingCell:(UICollectionViewCell *)view forItemAtIndexPath:key[2]];
	if ([key[0] unsignedIntegerValue] == UICollectionElementCategorySupplementaryView
	    && [[self delegate] respondsToSelector:@selector(collectionView:didEndDisplayingSupplementaryView:forElementOfKind:atIndexPath:)])
		[[self delegate] collectionView:self didEndDisplayingSupplementaryView:view forElementOfKind:key[1] atIndexPath:key[2]];
}

- (void)_recycleAll
{
	for (NSArray *key in [_shown allKeys])
		[self _recycle:key];
}

#pragma mark Model

- (NSInteger)_dataSectionCount
{
	if (_dataSource == nil)
		return 0;
	if ([_dataSource respondsToSelector:@selector(numberOfSectionsInCollectionView:)])
		return [_dataSource numberOfSectionsInCollectionView:self];
	return 1;
}

- (void)_readCounts
{
	_needsReload = NO;
	_counts = [NSMutableArray array];
	NSInteger sections = [self _dataSectionCount];
	for (NSInteger s = 0; s < sections; s++)
		[_counts addObject:@([_dataSource collectionView:self numberOfItemsInSection:s])];
	for (NSIndexPath *path in [_selected copy])
		if ([path section] >= sections || [path item] >= [_counts[[path section]] integerValue])
			[_selected removeObject:path];
}

- (void)_ensureCounts
{
	if (_needsReload) {
		[self _recycleAll];
		[_layout _forgetPreferredSizes];
		[self _readCounts];
		_needsPrepare = YES;
	}
}

- (void)_ensureLayout
{
	[self _ensureCounts];
	if (_needsPrepare) {
		_needsPrepare = NO;
		[_layout prepareLayout];
		[self setContentSize:[_layout collectionViewContentSize]];
	}
}

- (void)reloadData
{
	_needsReload = YES;
	_anchor = _rangeEnd = nil;
	[_selected removeAllObjects];
	[self setNeedsLayout];
}

- (NSInteger)numberOfSections
{
	[self _ensureCounts];
	return [_counts count];
}

- (NSInteger)numberOfItemsInSection:(NSInteger)section
{
	[self _ensureCounts];
	return section >= 0 && section < (NSInteger)[_counts count] ? [_counts[section] integerValue] : 0;
}

#pragma mark Tiling

- (UICollectionReusableView *)_newViewForAttributes:(UICollectionViewLayoutAttributes *)attributes
{
	NSIndexPath *path = [attributes indexPath];
	NSString *kind = [attributes representedElementKind];
	switch ([attributes representedElementCategory]) {
	case UICollectionElementCategoryCell: {
		UICollectionViewCell *cell = [_dataSource collectionView:self cellForItemAtIndexPath:path];
		if (cell == nil)
			[NSException raise:NSInternalInconsistencyException format:@"the data source returned no cell for %@", path];
		return cell;
	}
	case UICollectionElementCategorySupplementaryView:
		if (![_dataSource respondsToSelector:@selector(collectionView:viewForSupplementaryElementOfKind:atIndexPath:)])
			return nil;
		return [_dataSource collectionView:self viewForSupplementaryElementOfKind:kind atIndexPath:path];
	default: {
		Class viewClass = [_layout _decorationClassForKind:kind];
		return viewClass != nil ? [[viewClass alloc] initWithFrame:[attributes frame]] : nil;
	}
	}
}

/* A dimension uniform across siblings needs the size of every sibling, also of
 * those that are not visible. */
- (BOOL)_measureSiblings
{
	BOOL resized = NO;
	for (NSIndexPath *path in [_layout _indexPathsToMeasure]) {
		NSArray *key = viewKey(UICollectionElementCategoryCell, nil, path);
		UICollectionViewLayoutAttributes *attributes = [_layout layoutAttributesForItemAtIndexPath:path];
		if (_shown[key] != nil || attributes == nil)
			continue;
		UICollectionViewCell *cell = (UICollectionViewCell *)[self _newViewForAttributes:attributes];
		[self _configureCell:cell atIndexPath:path];
		CGSize size = [[cell preferredLayoutAttributesFittingAttributes:attributes] size];
		if ([_layout _setPreferredSize:size forIndexPath:path])
			resized = YES;
		_shown[key] = cell;
		[self _recycle:key];
	}
	return resized;
}

/* One pass over the visible elements; YES when a cell asked for another size. */
- (BOOL)_tile
{
	BOOL resized = NO;
	NSArray<UICollectionViewLayoutAttributes *> *all = [_layout layoutAttributesForElementsInRect:[self _visibleBounds]];
	NSMutableSet *keep = [NSMutableSet set];
	id<UICollectionViewDelegate> delegate = [self delegate];
	for (UICollectionViewLayoutAttributes *attributes in all) {
		UICollectionElementCategory category = [attributes representedElementCategory];
		NSIndexPath *path = [attributes indexPath];
		NSArray *key = viewKey(category, [attributes representedElementKind], path);
		UICollectionReusableView *view = _shown[key];
		BOOL created = view == nil;
		if (created) {
			view = [self _newViewForAttributes:attributes];
			if (view == nil)
				continue;
			_shown[key] = view;
			if (category == UICollectionElementCategoryDecorationView)
				[self insertSubview:view atIndex:_backgroundView != nil ? 1 : 0];
			else
				[self addSubview:view];
		}
		[keep addObject:key];
		/* The item being moved follows the pointer. */
		if (view != [self _movingCell])
			[view setFrame:[attributes frame]];
		[view setAlpha:[attributes alpha]];
		[view setHidden:[attributes isHidden]];
		if (!CGAffineTransformIsIdentity([attributes transform]))
			[view setTransform:[attributes transform]];
		[[view layer] setZPosition:[attributes zIndex]];
		[view applyLayoutAttributes:attributes];
		if (!created)
			continue;
		if (category == UICollectionElementCategoryCell) {
			UICollectionViewCell *cell = (UICollectionViewCell *)view;
			[self _configureCell:cell atIndexPath:path];
			[cell setSelected:[_selected containsObject:path]];
			[cell setHighlighted:NO];
			if ([_layout _usesEstimatedSizeAtIndexPath:path]) {
				CGSize size = [[cell preferredLayoutAttributesFittingAttributes:attributes] size];
				if (!CGSizeEqualToSize(size, [attributes size]) && [_layout _setPreferredSize:size forIndexPath:path])
					resized = YES;
			}
			if ([delegate respondsToSelector:@selector(collectionView:willDisplayCell:forItemAtIndexPath:)])
				[delegate collectionView:self willDisplayCell:cell forItemAtIndexPath:path];
		} else if (category == UICollectionElementCategorySupplementaryView
		           && [delegate respondsToSelector:@selector(collectionView:willDisplaySupplementaryView:forElementKind:atIndexPath:)]) {
			[delegate collectionView:self willDisplaySupplementaryView:view
			          forElementKind:[attributes representedElementKind] atIndexPath:path];
		}
	}
	for (NSArray *key in [_shown allKeys])
		if (![keep containsObject:key])
			[self _recycle:key];
	return resized;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if (_tiling)
		return;
	_tiling = YES;
	[_backgroundView setFrame:[self bounds]];
	[self _ensureLayout];
	/* Self-sizing settles in a few passes. */
	for (int pass = 0; pass < 3 && ([self _tile] | [self _measureSiblings]); pass++) {
		_needsPrepare = YES;
		[self _ensureLayout];
	}
	[self _layoutLists];
	_tiling = NO;
}

#pragma mark Queries

- (NSArray<NSIndexPath *> *)indexPathsForVisibleItems
{
	NSMutableArray *paths = [NSMutableArray array];
	for (NSArray *key in _shown)
		if ([key[0] unsignedIntegerValue] == UICollectionElementCategoryCell)
			[paths addObject:key[2]];
	return [paths sortedArrayUsingSelector:@selector(compare:)];
}

- (NSArray<UICollectionViewCell *> *)visibleCells
{
	NSMutableArray *cells = [NSMutableArray array];
	for (NSIndexPath *path in [self indexPathsForVisibleItems])
		[cells addObject:[self cellForItemAtIndexPath:path]];
	return cells;
}

- (UICollectionViewCell *)cellForItemAtIndexPath:(NSIndexPath *)path
{
	return (UICollectionViewCell *)_shown[viewKey(UICollectionElementCategoryCell, nil, path)];
}

- (UICollectionReusableView *)supplementaryViewForElementKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	return _shown[viewKey(UICollectionElementCategorySupplementaryView, kind, path)];
}

- (NSIndexPath *)indexPathForCell:(UICollectionViewCell *)cell
{
	for (NSArray *key in _shown)
		if (_shown[key] == cell)
			return key[2];
	return nil;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)path
{
	[self _ensureLayout];
	return [_layout layoutAttributesForItemAtIndexPath:path];
}

- (NSIndexPath *)indexPathForItemAtPoint:(CGPoint)point
{
	[self _ensureLayout];
	for (UICollectionViewLayoutAttributes *attributes in [_layout layoutAttributesForElementsInRect:CGRectMake(point.x, point.y, 1, 1)])
		if ([attributes representedElementCategory] == UICollectionElementCategoryCell
		    && CGRectContainsPoint([attributes frame], point))
			return [attributes indexPath];
	return nil;
}

- (void)scrollToItemAtIndexPath:(NSIndexPath *)path atScrollPosition:(UICollectionViewScrollPosition)position animated:(BOOL)animated
{
	[self layoutIfNeeded];
	UICollectionViewLayoutAttributes *attributes = [self layoutAttributesForItemAtIndexPath:path];
	if (attributes == nil)
		return;
	CGRect frame = [attributes frame];
	CGSize size = [self bounds].size;
	UIEdgeInsets inset = [self adjustedContentInset];
	CGPoint offset = [self contentOffset];
	if (position & UICollectionViewScrollPositionTop)
		offset.y = frame.origin.y - inset.top;
	else if (position & UICollectionViewScrollPositionCenteredVertically)
		offset.y = CGRectGetMidY(frame) - (size.height + inset.top - inset.bottom) / 2;
	else if (position & UICollectionViewScrollPositionBottom)
		offset.y = CGRectGetMaxY(frame) - size.height + inset.bottom;
	if (position & UICollectionViewScrollPositionLeft)
		offset.x = frame.origin.x - inset.left;
	else if (position & UICollectionViewScrollPositionCenteredHorizontally)
		offset.x = CGRectGetMidX(frame) - (size.width + inset.left - inset.right) / 2;
	else if (position & UICollectionViewScrollPositionRight)
		offset.x = CGRectGetMaxX(frame) - size.width + inset.right;
	[self setContentOffset:[self _clampOffset:offset] animated:animated];
}

- (CGPoint)_consumeScrollDelta:(CGPoint)delta atPoint:(CGPoint)point
{
	return [_layout _consumeScrollDelta:delta atPoint:point];
}

- (NSDictionary<NSArray *, UICollectionReusableView *> *)_shownViews { return _shown; }

#pragma mark Selection

- (NSArray<NSIndexPath *> *)indexPathsForSelectedItems
{
	return [_selected copy];
}

- (void)_setItem:(NSIndexPath *)path selected:(BOOL)selected
{
	if (selected) {
		if (![_selected containsObject:path])
			[_selected addObject:path];
	} else {
		[_selected removeObject:path];
	}
	[[self cellForItemAtIndexPath:path] setSelected:selected];
}

/* Programmatic selection does not call the delegate. */
- (void)selectItemAtIndexPath:(NSIndexPath *)path animated:(BOOL)animated scrollPosition:(UICollectionViewScrollPosition)position
{
	[self _ensureCounts];
	if (path == nil || !_allowsMultipleSelection)
		for (NSIndexPath *each in [_selected copy])
			if (![each isEqual:path])
				[self _setItem:each selected:NO];
	if (path == nil)
		return;
	[self _setItem:path selected:YES];
	if (position != UICollectionViewScrollPositionNone)
		[self scrollToItemAtIndexPath:path atScrollPosition:position animated:animated];
}

- (void)deselectItemAtIndexPath:(NSIndexPath *)path animated:(BOOL)animated
{
	if (path != nil)
		[self _setItem:path selected:NO];
}

- (BOOL)_cellShouldHighlight:(UICollectionViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil)
		return NO;
	if ([[self delegate] respondsToSelector:@selector(collectionView:shouldHighlightItemAtIndexPath:)])
		return [[self delegate] collectionView:self shouldHighlightItemAtIndexPath:path];
	return YES;
}

- (void)_cell:(UICollectionViewCell *)cell highlighted:(BOOL)highlighted
{
	NSIndexPath *path = [self indexPathForCell:cell];
	[cell setHighlighted:highlighted];
	id<UICollectionViewDelegate> delegate = [self delegate];
	if (highlighted && [delegate respondsToSelector:@selector(collectionView:didHighlightItemAtIndexPath:)])
		[delegate collectionView:self didHighlightItemAtIndexPath:path];
	else if (!highlighted && [delegate respondsToSelector:@selector(collectionView:didUnhighlightItemAtIndexPath:)])
		[delegate collectionView:self didUnhighlightItemAtIndexPath:path];
}

- (void)_userDeselect:(NSIndexPath *)path
{
	id<UICollectionViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(collectionView:shouldDeselectItemAtIndexPath:)]
	    && ![delegate collectionView:self shouldDeselectItemAtIndexPath:path])
		return;
	[self _setItem:path selected:NO];
	if ([delegate respondsToSelector:@selector(collectionView:didDeselectItemAtIndexPath:)])
		[delegate collectionView:self didDeselectItemAtIndexPath:path];
}

/* QUIRK: in a list that selects several items, a click with Command or Shift adds to
 * the selection (Command toggles an item, Shift takes a range) and is not
 * highlighted.  Not documented.  Evidence: black-box observation of Mac Catalyst
 * on macOS 26.7.3 (tier 2).  Test: tests/src/uikit_input_collection.m */
- (BOOL)_extendsSelectionWithModifiers:(UIKeyModifierFlags)flags
{
	return _allowsSelection && _allowsMultipleSelection && ![self isEditing]
		&& (flags & (UIKeyModifierCommand | UIKeyModifierShift)) != 0;
}

/* Asks the delegate, then selects.  Returns whether the item was selected. */
- (BOOL)_userSelect:(NSIndexPath *)path
{
	id<UICollectionViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)]
	    && ![delegate collectionView:self shouldSelectItemAtIndexPath:path])
		return NO;
	[self _setItem:path selected:YES];
	return YES;
}

- (void)_didSelect:(NSIndexPath *)path
{
	id<UICollectionViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(collectionView:didSelectItemAtIndexPath:)])
		[delegate collectionView:self didSelectItemAtIndexPath:path];
}

- (void)_primaryAction:(NSIndexPath *)path
{
	id<UICollectionViewDelegate> delegate = [self delegate];
	if (![delegate respondsToSelector:@selector(collectionView:performPrimaryActionForItemAtIndexPath:)])
		return;
	/* An item can perform it unless the delegate says otherwise. */
	if (![delegate respondsToSelector:@selector(collectionView:canPerformPrimaryActionForItemAtIndexPath:)]
	    || [delegate collectionView:self canPerformPrimaryActionForItemAtIndexPath:path])
		[delegate collectionView:self performPrimaryActionForItemAtIndexPath:path];
}

/* The selection becomes this item alone.
 * QUIRK: what was selected, the item itself included, is deselected without
 * asking shouldDeselectItemAtIndexPath.  Not documented.  Evidence: black-box
 * observation of Mac Catalyst on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_input_collection.m */
- (BOOL)_replaceSelection:(NSIndexPath *)path
{
	id<UICollectionViewDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)]
	    && ![delegate collectionView:self shouldSelectItemAtIndexPath:path])
		return NO;
	for (NSIndexPath *each in [_selected copy]) {
		[self _setItem:each selected:NO];
		if ([delegate respondsToSelector:@selector(collectionView:didDeselectItemAtIndexPath:)])
			[delegate collectionView:self didDeselectItemAtIndexPath:each];
	}
	[self _setItem:path selected:YES];
	_anchor = _rangeEnd = path;
	return YES;
}

- (NSArray<NSIndexPath *> *)_itemsFrom:(NSIndexPath *)from to:(NSIndexPath *)to
{
	NSIndexPath *first = [from compare:to] == NSOrderedDescending ? to : from;
	NSIndexPath *last = first == from ? to : from;
	NSMutableArray *paths = [NSMutableArray array];
	for (NSInteger section = [first section]; section <= [last section]; section++) {
		NSInteger item = section == [first section] ? [first item] : 0;
		NSInteger end = section == [last section] ? [last item] : [self numberOfItemsInSection:section] - 1;
		for (; item <= end; item++)
			[paths addObject:[NSIndexPath indexPathForItem:item inSection:section]];
	}
	return paths;
}

/* Shift selects from the anchor to path, in place of the range before. */
- (void)_extendSelectionTo:(NSIndexPath *)path
{
	if (_anchor == nil)
		_anchor = _rangeEnd = [_selected firstObject] ?: path;
	NSArray *range = [self _itemsFrom:_anchor to:path];
	NSArray *before = [self _itemsFrom:_anchor to:_rangeEnd ?: _anchor];
	_rangeEnd = path;
	for (NSIndexPath *each in range)
		if (![_selected containsObject:each] && [self _userSelect:each])
			[self _didSelect:each];
	for (NSIndexPath *each in before)
		if (![range containsObject:each] && [_selected containsObject:each])
			[self _userDeselect:each];
}

- (void)_cellClicked:(UICollectionViewCell *)cell modifiers:(UIKeyModifierFlags)flags
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil)
		return;
	if ([self isEditing]) {
		/* While editing, a tap toggles the item. */
		BOOL multiple = [self allowsMultipleSelectionDuringEditing];
		if (!multiple && ![self allowsSelectionDuringEditing])
			return;
		if (multiple && [_selected containsObject:path]) {
			[self _userDeselect:path];
			return;
		}
		if (!multiple)
			for (NSIndexPath *each in [_selected copy])
				if (![each isEqual:path])
					[self _userDeselect:each];
		if ([self _userSelect:path]) {
			[self _didSelect:path];
			UINibPerformSelectionSegue(cell);
		}
		return;
	}
	if (!_allowsSelection) {
		/* Nothing is selected, but the primary action still runs. */
		id<UICollectionViewDelegate> delegate = [self delegate];
		if (![delegate respondsToSelector:@selector(collectionView:shouldSelectItemAtIndexPath:)]
		    || [delegate collectionView:self shouldSelectItemAtIndexPath:path])
			[self _primaryAction:path];
		return;
	}
	if ([self _extendsSelectionWithModifiers:flags]) {
		if (flags & UIKeyModifierShift) {
			[self _extendSelectionTo:path];
			return;
		}
		if ([_selected containsObject:path])
			[self _userDeselect:path];
		else if ([self _userSelect:path])
			[self _didSelect:path];
		_anchor = _rangeEnd = path;
		return;
	}
	if (_UIKitIsIOS() && _allowsMultipleSelection) {
		/* On iOS a tap adds the item to the selection or takes it away (documentation of allowsMultipleSelection). */
		_anchor = _rangeEnd = path;
		if ([_selected containsObject:path]) {
			[self _userDeselect:path];
			return;
		}
		if (![self _userSelect:path])
			return;
	} else if (![self _replaceSelection:path])
		return;
	if ([self selectionFollowsFocus])
		[[UIFocusSystem focusSystemForEnvironment:self] requestFocusUpdateToEnvironment:cell];
	[self _didSelect:path];
	/* Extending a selection is no primary action. */
	if (!_UIKitIsIOS() || [_selected count] == 1)
		[self _primaryAction:path];
	UINibPerformSelectionSegue(cell);
}

/* The focus moved to the cell of a view whose selection follows it. */
- (void)_cellFocused:(UICollectionViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil || !_allowsSelection || [_selected isEqualToArray:@[ path ]])
		return;
	if ([self _replaceSelection:path])
		[self _didSelect:path];
}

/* The cell that Shift and an arrow key move from. */
- (UICollectionViewCell *)_rangeEndCell
{
	return _rangeEnd != nil ? [self cellForItemAtIndexPath:_rangeEnd] : nil;
}

- (void)_extendSelectionToCell:(UICollectionViewCell *)cell
{
	NSIndexPath *path = [self indexPathForCell:cell];
	if (path == nil)
		return;
	[self _extendSelectionTo:path];
	[self scrollToItemAtIndexPath:path atScrollPosition:UICollectionViewScrollPositionNone animated:NO];
	[self scrollRectToVisible:[cell frame] animated:NO];
}

#pragma mark Updates

/* The index in the new list of what was at old, given what was deleted (old
 * indexes) and inserted (new indexes). */
static NSInteger shiftedIndex(NSInteger old, NSIndexSet *deleted, NSIndexSet *inserted)
{
	__block NSInteger index = old - (NSInteger)[deleted countOfIndexesInRange:NSMakeRange(0, old)];
	[inserted enumerateIndexesUsingBlock:^(NSUInteger at, BOOL *stop) {
		if ((NSInteger)at <= index)
			index++;
		else
			*stop = YES;
	}];
	return index;
}

static NSIndexSet *itemsOfSection(NSArray<NSIndexPath *> *paths, NSInteger section)
{
	NSMutableIndexSet *items = [NSMutableIndexSet indexSet];
	for (NSIndexPath *path in paths)
		if ([path section] == section)
			[items addIndex:[path item]];
	return items;
}

- (void)_beginBatch
{
	if (_batch++ > 0)
		return;
	[self _ensureCounts];
	_deletedItems = [NSMutableArray array];
	_insertedItems = [NSMutableArray array];
	_movedFrom = [NSMutableArray array];
	_movedTo = [NSMutableArray array];
	_deletedSections = [NSMutableIndexSet indexSet];
	_insertedSections = [NSMutableIndexSet indexSet];
}

- (void)_endBatch
{
	if (--_batch > 0)
		return;
	NSArray<NSNumber *> *old = _counts;
	NSInteger sections = [self _dataSectionCount];
	NSInteger expected = (NSInteger)[old count] - (NSInteger)[_deletedSections count] + (NSInteger)[_insertedSections count];
	if (sections != expected)
		[NSException raise:NSInternalInconsistencyException
		            format:@"invalid update: %ld sections after the update, %ld expected", (long)sections, (long)expected];
	for (NSInteger i = 0; i < (NSInteger)[old count]; i++) {
		if ([_deletedSections containsIndex:i])
			continue;
		NSInteger now = shiftedIndex(i, _deletedSections, _insertedSections);
		NSInteger items = [old[i] integerValue]
			- (NSInteger)[itemsOfSection(_deletedItems, i) count] - (NSInteger)[itemsOfSection(_movedFrom, i) count]
			+ (NSInteger)[itemsOfSection(_insertedItems, now) count] + (NSInteger)[itemsOfSection(_movedTo, now) count];
		NSInteger actual = [_dataSource collectionView:self numberOfItemsInSection:now];
		if (items != actual)
			[NSException raise:NSInternalInconsistencyException
			            format:@"invalid update: %ld items in section %ld after the update, %ld expected",
			                   (long)actual, (long)now, (long)items];
	}
	NSMutableArray *selected = [NSMutableArray array];
	for (NSIndexPath *path in _selected) {
		NSUInteger moved = [_movedFrom indexOfObject:path];
		if (moved != NSNotFound) {
			[selected addObject:_movedTo[moved]];
			continue;
		}
		if ([_deletedSections containsIndex:[path section]] || [_deletedItems containsObject:path])
			continue;
		NSInteger section = shiftedIndex([path section], _deletedSections, _insertedSections);
		NSMutableIndexSet *removed = [itemsOfSection(_deletedItems, [path section]) mutableCopy];
		[removed addIndexes:itemsOfSection(_movedFrom, [path section])];
		NSMutableIndexSet *added = [itemsOfSection(_insertedItems, section) mutableCopy];
		[added addIndexes:itemsOfSection(_movedTo, section)];
		[selected addObject:[NSIndexPath indexPathForItem:shiftedIndex([path item], removed, added) inSection:section]];
	}
	_selected = selected;
	_anchor = _rangeEnd = nil;
	NSMutableArray<UICollectionViewUpdateItem *> *updates = [NSMutableArray array];
	for (NSIndexPath *path in _deletedItems)
		[updates addObject:[[UICollectionViewUpdateItem alloc] _initWithBefore:path after:nil action:UICollectionUpdateActionDelete]];
	for (NSIndexPath *path in _insertedItems)
		[updates addObject:[[UICollectionViewUpdateItem alloc] _initWithBefore:nil after:path action:UICollectionUpdateActionInsert]];
	for (NSUInteger i = 0; i < [_movedFrom count]; i++)
		[updates addObject:[[UICollectionViewUpdateItem alloc] _initWithBefore:_movedFrom[i] after:_movedTo[i]
		                                                               action:UICollectionUpdateActionMove]];
	[self _recycleAll];
	[_layout _forgetPreferredSizes];
	[self _readCounts];
	_needsPrepare = YES;
	[_layout prepareForCollectionViewUpdates:updates];
	[self setNeedsLayout];
	[self layoutIfNeeded];
	[_layout finalizeCollectionViewUpdates];
}

- (void)performBatchUpdates:(void (NS_NOESCAPE ^)(void))updates completion:(void (^)(BOOL))completion
{
	[self _beginBatch];
	if (updates != nil)
		updates();
	[self _endBatch];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), ^{ completion(YES); });
}

- (void)insertSections:(NSIndexSet *)sections
{
	[self _beginBatch];
	[_insertedSections addIndexes:sections];
	[self _endBatch];
}

- (void)deleteSections:(NSIndexSet *)sections
{
	[self _beginBatch];
	[_deletedSections addIndexes:sections];
	[self _endBatch];
}

- (void)reloadSections:(NSIndexSet *)sections
{
	[self _beginBatch];
	[_deletedSections addIndexes:sections];
	[_insertedSections addIndexes:sections];
	[self _endBatch];
}

- (void)moveSection:(NSInteger)section toSection:(NSInteger)newSection
{
	[self _beginBatch];
	[_deletedSections addIndex:section];
	[_insertedSections addIndex:newSection];
	[self _endBatch];
}

- (void)insertItemsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	[self _beginBatch];
	[_insertedItems addObjectsFromArray:paths];
	[self _endBatch];
}

- (void)deleteItemsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	[self _beginBatch];
	[_deletedItems addObjectsFromArray:paths];
	[self _endBatch];
}

/* A reload changes no counts: the cells are asked for again. */
- (void)reloadItemsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	[self _ensureCounts];
	for (NSIndexPath *path in paths) {
		NSArray *key = viewKey(UICollectionElementCategoryCell, nil, path);
		if (_shown[key] != nil)
			[self _recycle:key];
	}
	[_layout _forgetPreferredSizes];
	if (_batch == 0) {
		_needsPrepare = YES;
		[self setNeedsLayout];
		[self layoutIfNeeded];
	}
}

- (void)moveItemAtIndexPath:(NSIndexPath *)path toIndexPath:(NSIndexPath *)newPath
{
	[self _beginBatch];
	[_movedFrom addObject:path];
	[_movedTo addObject:newPath];
	[self _endBatch];
}

@end

#pragma mark - UICollectionViewController

@implementation UICollectionViewController {
	UICollectionViewLayout *_initialLayout;
	BOOL _clearsSelection;
}

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super _initControllerWithNibName:nibName bundle:bundle]))
		_clearsSelection = YES;
	return self;
}

- (instancetype)initWithCollectionViewLayout:(UICollectionViewLayout *)layout
{
	if ((self = [self _initControllerWithNibName:nil bundle:nil]))
		_initialLayout = layout;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_clearsSelection = YES;
	if (self != nil)
		UINibDecodeCollectionViewController(self, coder);
	return self;
}

/* A controller with a nib (a storyboard scene's view nib included) loads its
 * collection view from it; otherwise it makes one with its layout. */
- (void)loadView
{
	if ([self nibName] != nil) {
		[super loadView];
		return;
	}
	UICollectionViewLayout *layout = _initialLayout ?: [[UICollectionViewFlowLayout alloc] init];
	UICollectionView *view = [[UICollectionView alloc] initWithFrame:[[UIScreen mainScreen] bounds] collectionViewLayout:layout];
	[view setDelegate:self];
	[view setDataSource:self];
	[self setView:view];
	[self _installMovementGesture];
}

- (UICollectionView *)collectionView { return (UICollectionView *)[self view]; }
- (void)setCollectionView:(UICollectionView *)view { [self setView:view]; }
- (UICollectionViewLayout *)collectionViewLayout { return [self isViewLoaded] ? [[self collectionView] collectionViewLayout] : _initialLayout; }
- (BOOL)clearsSelectionOnViewWillAppear { return _clearsSelection; }
- (void)setClearsSelectionOnViewWillAppear:(BOOL)clears { _clearsSelection = clears; }

- (void)viewWillAppear:(BOOL)animated
{
	[super viewWillAppear:animated];
	if (_clearsSelection)
		for (NSIndexPath *path in [[self collectionView] indexPathsForSelectedItems])
			[[self collectionView] deselectItemAtIndexPath:path animated:animated];
}

- (NSInteger)collectionView:(UICollectionView *)collectionView numberOfItemsInSection:(NSInteger)section
{
	return 0;
}

- (UICollectionViewCell *)collectionView:(UICollectionView *)collectionView cellForItemAtIndexPath:(NSIndexPath *)indexPath
{
	[NSException raise:NSInternalInconsistencyException format:@"a UICollectionViewController subclass must provide cells"];
	return nil;
}


/* For a subclass to call super. */
- (void)collectionView:(UICollectionView *)collectionView didBeginMultipleSelectionInteractionAtIndexPath:(NSIndexPath *)indexPath {}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer { return YES; }
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)recognizer shouldReceiveTouch:(UITouch *)touch { return YES; }
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)recognizer
	shouldRequireFailureOfGestureRecognizer:(UIGestureRecognizer *)other { return NO; }

@end
