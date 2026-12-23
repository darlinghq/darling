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
/* UICollectionView's list appearance, nib registration, reconfiguration,
 * editing, swipe actions, prefetching, drag and drop, interactive movement and
 * interactive layout transitions. */
#import "UICollectionViewListsPrivate.h"
#import "UIKitListDragDrop.h"
#import <objc/runtime.h>

@protocol _UIKitListNib
- (NSArray *)instantiateWithOwner:(nullable id)owner options:(nullable NSDictionary *)options;
@end

@interface _UICollectionExtras : NSObject {
@public
	NSMutableDictionary<NSString *, id> *cellNibs;
	NSMutableDictionary<NSArray *, id> *supplementaryNibs;
	UICollectionViewCell *reconfiguring;
	NSIndexPath *reconfiguringPath;
	_UIKitSwipeController *swipe;
	__weak id<UICollectionViewDataSourcePrefetching> prefetchDataSource;
	NSSet<NSIndexPath *> *prefetched;
	_UIKitListDragDrop *dragDrop;
	UICollectionViewCell *movingCell;
	NSIndexPath *movingFrom;
	UICollectionViewTransitionLayout *transition;
	UICollectionViewLayoutInteractiveTransitionCompletion transitionCompletion;
	BOOL editing, prefetchingDisabled;
}
@end

@implementation _UICollectionExtras
@end

static char extrasKey, nibKey;

@implementation UICollectionViewCellRegistration (UIKitNib)

+ (instancetype)registrationWithCellNib:(id)nib configurationHandler:(UICollectionViewCellRegistrationConfigurationHandler)handler
{
	UICollectionViewCellRegistration *registration = [self registrationWithCellClass:[UICollectionViewCell class]
	                                                            configurationHandler:handler];
	objc_setAssociatedObject(registration, &nibKey, nib, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return registration;
}

- (id)cellNib { return objc_getAssociatedObject(self, &nibKey); }

@end

@implementation UICollectionViewSupplementaryRegistration (UIKitNib)

+ (instancetype)registrationWithSupplementaryNib:(id)nib elementKind:(NSString *)kind
                            configurationHandler:(UICollectionViewSupplementaryRegistrationConfigurationHandler)handler
{
	UICollectionViewSupplementaryRegistration *registration =
		[self registrationWithSupplementaryClass:[UICollectionReusableView class] elementKind:kind configurationHandler:handler];
	objc_setAssociatedObject(registration, &nibKey, nib, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	return registration;
}

- (id)supplementaryNib { return objc_getAssociatedObject(self, &nibKey); }

@end

@implementation UICollectionView (Lists)

- (_UICollectionExtras *)_extras
{
	_UICollectionExtras *extras = objc_getAssociatedObject(self, &extrasKey);
	if (extras == nil) {
		extras = [[_UICollectionExtras alloc] init];
		extras->cellNibs = [NSMutableDictionary dictionary];
		extras->supplementaryNibs = [NSMutableDictionary dictionary];
		objc_setAssociatedObject(self, &extrasKey, extras, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return extras;
}

#define UIKIT_COLLECTION_PROPERTY(type, getter, setter, fallback, unbox) \
	static char getter##Key; \
	- (type)getter { id value = objc_getAssociatedObject(self, &getter##Key); return value != nil ? [value unbox] : fallback; } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, &getter##Key, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }

UIKIT_COLLECTION_PROPERTY(BOOL, allowsSelectionDuringEditing, setAllowsSelectionDuringEditing, NO, boolValue)
UIKIT_COLLECTION_PROPERTY(BOOL, allowsMultipleSelectionDuringEditing, setAllowsMultipleSelectionDuringEditing, NO, boolValue)
UIKIT_COLLECTION_PROPERTY(BOOL, remembersLastFocusedIndexPath, setRemembersLastFocusedIndexPath, NO, boolValue)
UIKIT_COLLECTION_PROPERTY(BOOL, selectionFollowsFocus, setSelectionFollowsFocus, NO, boolValue)
UIKIT_COLLECTION_PROPERTY(BOOL, allowsFocus, setAllowsFocus, YES, boolValue)
UIKIT_COLLECTION_PROPERTY(BOOL, allowsFocusDuringEditing, setAllowsFocusDuringEditing, NO, boolValue)
UIKIT_COLLECTION_PROPERTY(UICollectionViewReorderingCadence, reorderingCadence, setReorderingCadence, UICollectionViewReorderingCadenceImmediate, integerValue)
UIKIT_COLLECTION_PROPERTY(UICollectionViewSelfSizingInvalidation, selfSizingInvalidation, setSelfSizingInvalidation, UICollectionViewSelfSizingInvalidationEnabled, integerValue)

- (BOOL)hasUncommittedUpdates { return NO; }
- (UIContextMenuInteraction *)contextMenuInteraction { return nil; }

#pragma mark Registration

- (void)registerNib:(id)nib forCellWithReuseIdentifier:(NSString *)identifier
{
	[self _extras]->cellNibs[identifier] = nib;
}

- (void)registerNib:(id)nib forSupplementaryViewOfKind:(NSString *)kind withReuseIdentifier:(NSString *)identifier
{
	[self _extras]->supplementaryNibs[@[ kind, identifier ]] = nib;
}

- (id)_nibForCellIdentifier:(NSString *)identifier { return [self _extras]->cellNibs[identifier]; }

- (id)_nibForSupplementaryKind:(NSString *)kind identifier:(NSString *)identifier
{
	return [self _extras]->supplementaryNibs[@[ kind, identifier ]];
}

- (UICollectionReusableView *)_viewFromNib:(id)nib class:(Class)wanted identifier:(NSString *)identifier
{
	for (id object in [(id<_UIKitListNib>)nib instantiateWithOwner:nil options:nil]) {
		if (![object isKindOfClass:wanted])
			continue;
		[object setValue:identifier forKey:@"_reuseIdentifier"];
		return object;
	}
	[NSException raise:NSInternalInconsistencyException format:@"the nib registered for %@ has no %@", identifier, wanted];
	return nil;
}

#pragma mark Reconfiguring

- (UICollectionViewCell *)_reconfiguringCellFor:(NSString *)identifier indexPath:(NSIndexPath *)path
{
	_UICollectionExtras *extras = [self _extras];
	if (extras->reconfiguring != nil && [extras->reconfiguringPath isEqual:path]
	    && [[extras->reconfiguring reuseIdentifier] isEqualToString:identifier])
		return extras->reconfiguring;
	return nil;
}

- (void)reconfigureItemsAtIndexPaths:(NSArray<NSIndexPath *> *)paths
{
	_UICollectionExtras *extras = [self _extras];
	for (NSIndexPath *path in paths) {
		UICollectionViewCell *cell = [self cellForItemAtIndexPath:path];
		if (cell == nil)
			continue;
		extras->reconfiguring = cell;
		extras->reconfiguringPath = path;
		UICollectionViewCell *again = [[self dataSource] collectionView:self cellForItemAtIndexPath:path];
		extras->reconfiguring = nil;
		extras->reconfiguringPath = nil;
		if (again != cell)
			[NSException raise:NSInternalInconsistencyException
			            format:@"reconfiguring %@ must dequeue the existing cell", path];
	}
	[self setNeedsLayout];
}

#pragma mark Supplementary views

- (NSArray<NSArray *> *)_keysOfKind:(NSString *)kind
{
	NSMutableArray *keys = [NSMutableArray array];
	for (NSArray *key in [self _shownViews])
		if ([key[0] unsignedIntegerValue] == UICollectionElementCategorySupplementaryView && [key[1] isEqualToString:kind])
			[keys addObject:key];
	[keys sortUsingComparator:^NSComparisonResult(NSArray *a, NSArray *b) {
		return [a[2] compare:b[2]];
	}];
	return keys;
}

- (NSIndexPath *)indexPathForSupplementaryView:(UICollectionReusableView *)view
{
	for (NSArray *key in [self _shownViews])
		if ([self _shownViews][key] == view && [key[0] unsignedIntegerValue] == UICollectionElementCategorySupplementaryView)
			return key[2];
	return nil;
}

- (NSArray<UICollectionReusableView *> *)visibleSupplementaryViewsOfKind:(NSString *)kind
{
	NSMutableArray *views = [NSMutableArray array];
	for (NSArray *key in [self _keysOfKind:kind])
		[views addObject:[self _shownViews][key]];
	return views;
}

- (NSArray<NSIndexPath *> *)indexPathsForVisibleSupplementaryElementsOfKind:(NSString *)kind
{
	NSMutableArray *paths = [NSMutableArray array];
	for (NSArray *key in [self _keysOfKind:kind])
		[paths addObject:key[2]];
	return paths;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryElementOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)path
{
	[self layoutIfNeeded];
	return [[self collectionViewLayout] layoutAttributesForSupplementaryViewOfKind:kind atIndexPath:path];
}

#pragma mark Editing and configuration

- (BOOL)isEditing { return [self _extras]->editing; }

- (void)setEditing:(BOOL)editing
{
	_UICollectionExtras *extras = [self _extras];
	if (extras->editing == editing)
		return;
	extras->editing = editing;
	[extras->swipe close];
	for (NSIndexPath *path in [self indexPathsForSelectedItems])
		[self deselectItemAtIndexPath:path animated:NO];
	for (NSIndexPath *path in [self indexPathsForVisibleItems])
		[self _configureCell:[self cellForItemAtIndexPath:path] atIndexPath:path];
}

- (void)_configureCell:(UICollectionViewCell *)cell atIndexPath:(NSIndexPath *)path
{
	[cell _setNeedsUpdateConfiguration];
	if ([cell isKindOfClass:[UICollectionViewListCell class]])
		[(UICollectionViewListCell *)cell _updateAccessories];
	[cell setNeedsLayout];
}

- (UIView *)_movingCell { return [self _extras]->movingCell; }

#pragma mark Swipe actions, separators and prefetching

- (UISwipeActionsConfiguration *)_swipeConfigurationAt:(NSIndexPath *)path leading:(BOOL)leading
{
	UICollectionLayoutListConfiguration *list = [[self collectionViewLayout] _listConfigurationForSection:[path section]];
	UICollectionLayoutListSwipeActionsConfigurationProvider provider =
		leading ? [list leadingSwipeActionsConfigurationProvider] : [list trailingSwipeActionsConfigurationProvider];
	return provider != nil ? provider(path) : nil;
}

- (_UIKitSwipeController *)_swipeController
{
	_UICollectionExtras *extras = [self _extras];
	if (extras->swipe == nil) {
		__weak UICollectionView *view = self;
		extras->swipe = [[_UIKitSwipeController alloc] initWithView:self
			provider:^UISwipeActionsConfiguration *(NSIndexPath *path, BOOL leading) {
				return [view isEditing] ? nil : [view _swipeConfigurationAt:path leading:leading];
			}];
	}
	return extras->swipe;
}

- (void)_prefetch
{
	_UICollectionExtras *extras = [self _extras];
	id<UICollectionViewDataSourcePrefetching> source = extras->prefetchDataSource;
	if (source == nil || extras->prefetchingDisabled)
		return;
	CGRect bounds = [self bounds];
	/* One screen ahead on each side along either axis. */
	CGRect around = CGRectInset(bounds, -bounds.size.width, -bounds.size.height);
	NSMutableSet *wanted = [NSMutableSet set];
	for (UICollectionViewLayoutAttributes *attributes in [[self collectionViewLayout] layoutAttributesForElementsInRect:around])
		if ([attributes representedElementCategory] == UICollectionElementCategoryCell
		    && !CGRectIntersectsRect([attributes frame], bounds))
			[wanted addObject:[attributes indexPath]];
	NSMutableSet *added = [wanted mutableCopy];
	[added minusSet:extras->prefetched ?: [NSSet set]];
	NSMutableSet *gone = [extras->prefetched mutableCopy] ?: [NSMutableSet set];
	[gone minusSet:wanted];
	for (NSIndexPath *path in [self indexPathsForVisibleItems])
		[gone removeObject:path];
	extras->prefetched = wanted;
	if ([added count] > 0)
		[source collectionView:self prefetchItemsAtIndexPaths:[[added allObjects] sortedArrayUsingSelector:@selector(compare:)]];
	if ([gone count] > 0 && [source respondsToSelector:@selector(collectionView:cancelPrefetchingForItemsAtIndexPaths:)])
		[source collectionView:self cancelPrefetchingForItemsAtIndexPaths:[gone allObjects]];
}

- (void)_layoutLists
{
	/* Separators of list cells, and the swipe gesture when a list asks. */
	for (NSIndexPath *path in [self indexPathsForVisibleItems]) {
		UICollectionLayoutListConfiguration *list = [[self collectionViewLayout] _listConfigurationForSection:[path section]];
		if (list == nil)
			continue;
		UICollectionViewCell *cell = [self cellForItemAtIndexPath:path];
		if ([cell isKindOfClass:[UICollectionViewListCell class]])
			_UIKitApplyListSeparators(cell, list, path, [self numberOfItemsInSection:[path section]]);
		if ([list leadingSwipeActionsConfigurationProvider] != nil || [list trailingSwipeActionsConfigurationProvider] != nil)
			[self _swipeController];
	}
	[self _prefetch];
}

- (id<UICollectionViewDataSourcePrefetching>)prefetchDataSource { return [self _extras]->prefetchDataSource; }

- (void)setPrefetchDataSource:(id<UICollectionViewDataSourcePrefetching>)source
{
	[self _extras]->prefetchDataSource = source;
	[self setNeedsLayout];
}

- (BOOL)isPrefetchingEnabled { return ![self _extras]->prefetchingDisabled; }
- (void)setPrefetchingEnabled:(BOOL)enabled { [self _extras]->prefetchingDisabled = !enabled; }

#pragma mark Drag and drop

- (_UIKitListDragDrop *)_dragDrop
{
	_UICollectionExtras *extras = [self _extras];
	if (extras->dragDrop == nil)
		extras->dragDrop = [[_UIKitListDragDrop alloc] initWithView:self];
	return extras->dragDrop;
}

- (id<UICollectionViewDragDelegate>)dragDelegate { return (id)[[self _extras]->dragDrop dragDelegate]; }
- (void)setDragDelegate:(id<UICollectionViewDragDelegate>)delegate { [[self _dragDrop] setDragDelegate:delegate]; }
- (id<UICollectionViewDropDelegate>)dropDelegate { return (id)[[self _extras]->dragDrop dropDelegate]; }
- (void)setDropDelegate:(id<UICollectionViewDropDelegate>)delegate { [[self _dragDrop] setDropDelegate:delegate]; }
- (BOOL)dragInteractionEnabled { return [[self _dragDrop] dragInteractionEnabled]; }
- (void)setDragInteractionEnabled:(BOOL)enabled { [[self _dragDrop] setDragInteractionEnabled:enabled]; }
- (BOOL)hasActiveDrag { return [[self _extras]->dragDrop hasActiveDrag]; }
- (BOOL)hasActiveDrop { return [[self _extras]->dragDrop hasActiveDrop]; }

#pragma mark Interactive movement

- (BOOL)beginInteractiveMovementForItemAtIndexPath:(NSIndexPath *)path
{
	id<UICollectionViewDataSource> source = [self dataSource];
	UICollectionViewCell *cell = [self cellForItemAtIndexPath:path];
	if (cell == nil || ![source respondsToSelector:@selector(collectionView:moveItemAtIndexPath:toIndexPath:)]
	    || ([source respondsToSelector:@selector(collectionView:canMoveItemAtIndexPath:)]
	        && ![source collectionView:self canMoveItemAtIndexPath:path]))
		return NO;
	_UICollectionExtras *extras = [self _extras];
	extras->movingCell = cell;
	extras->movingFrom = path;
	[self bringSubviewToFront:cell];
	_UIKitSetCellFlags(cell, NO, YES);
	return YES;
}

- (void)updateInteractiveMovementTargetPosition:(CGPoint)position
{
	[[self _extras]->movingCell setCenter:position];
}

- (void)_finishMovement:(BOOL)commit
{
	_UICollectionExtras *extras = [self _extras];
	UICollectionViewCell *cell = extras->movingCell;
	NSIndexPath *from = extras->movingFrom;
	if (cell == nil)
		return;
	CGPoint position = [cell center];
	extras->movingCell = nil;
	extras->movingFrom = nil;
	_UIKitSetCellFlags(cell, NO, NO);
	NSIndexPath *to = commit ? [[self collectionViewLayout] targetIndexPathForInteractivelyMovingItem:from withPosition:position] : nil;
	id<UICollectionViewDelegate> delegate = [self delegate];
	if (to != nil && [delegate respondsToSelector:@selector(collectionView:targetIndexPathForMoveOfItemFromOriginalIndexPath:atCurrentIndexPath:toProposedIndexPath:)])
		to = [delegate collectionView:self targetIndexPathForMoveOfItemFromOriginalIndexPath:from atCurrentIndexPath:from
		          toProposedIndexPath:to];
	else if (to != nil && [delegate respondsToSelector:@selector(collectionView:targetIndexPathForMoveFromItemAtIndexPath:toProposedIndexPath:)])
		to = [delegate collectionView:self targetIndexPathForMoveFromItemAtIndexPath:from toProposedIndexPath:to];
	if (to != nil && ![to isEqual:from]) {
		[[self dataSource] collectionView:self moveItemAtIndexPath:from toIndexPath:to];
		[self moveItemAtIndexPath:from toIndexPath:to];
	} else {
		[cell setFrame:[[self layoutAttributesForItemAtIndexPath:from] frame]];
	}
}

- (void)endInteractiveMovement { [self _finishMovement:YES]; }
- (void)cancelInteractiveMovement { [self _finishMovement:NO]; }

#pragma mark Interactive transitions

- (UICollectionViewTransitionLayout *)startInteractiveTransitionToCollectionViewLayout:(UICollectionViewLayout *)layout
                                                                           completion:(UICollectionViewLayoutInteractiveTransitionCompletion)completion
{
	_UICollectionExtras *extras = [self _extras];
	if (extras->transition != nil)
		[NSException raise:NSInternalInconsistencyException format:@"an interactive transition is already in progress"];
	UICollectionViewLayout *old = [self collectionViewLayout];
	id<UICollectionViewDelegate> delegate = [self delegate];
	UICollectionViewTransitionLayout *transition = nil;
	if ([delegate respondsToSelector:@selector(collectionView:transitionLayoutForOldLayout:newLayout:)])
		transition = [delegate collectionView:self transitionLayoutForOldLayout:old newLayout:layout];
	if (transition == nil)
		transition = [[UICollectionViewTransitionLayout alloc] initWithCurrentLayout:old nextLayout:layout];
	extras->transition = transition;
	extras->transitionCompletion = [completion copy];
	[self setCollectionViewLayout:transition animated:NO];
	return transition;
}

- (void)_endTransition:(BOOL)completed
{
	_UICollectionExtras *extras = [self _extras];
	UICollectionViewTransitionLayout *transition = extras->transition;
	if (transition == nil)
		return;
	UICollectionViewLayoutInteractiveTransitionCompletion completion = extras->transitionCompletion;
	extras->transition = nil;
	extras->transitionCompletion = nil;
	[self setCollectionViewLayout:completed ? [transition nextLayout] : [transition currentLayout] animated:NO];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), ^{ completion(completed, YES); });
}

- (void)finishInteractiveTransition { [self _endTransition:YES]; }
- (void)cancelInteractiveTransition { [self _endTransition:NO]; }

@end

#pragma mark - UICollectionViewTransitionLayout

@implementation UICollectionViewTransitionLayout {
	UICollectionViewLayout *_current, *_next;
	NSMutableDictionary<NSString *, NSNumber *> *_values;
	NSArray<UICollectionViewLayoutAttributes *> *_from, *_to;
	CGFloat _progress;
	CGSize _fromSize, _toSize;
}

- (instancetype)initWithCurrentLayout:(UICollectionViewLayout *)current nextLayout:(UICollectionViewLayout *)next
{
	if ((self = [super init])) {
		_current = current;
		_next = next;
		_values = [NSMutableDictionary dictionary];
	}
	return self;
}

- (UICollectionViewLayout *)currentLayout { return _current; }
- (UICollectionViewLayout *)nextLayout { return _next; }
- (CGFloat)transitionProgress { return _progress; }

- (void)setTransitionProgress:(CGFloat)progress
{
	_progress = progress;
	[self invalidateLayout];
}

- (void)updateValue:(CGFloat)value forAnimatedKey:(NSString *)key { _values[key] = @(value); }
- (CGFloat)valueForAnimatedKey:(NSString *)key { return [_values[key] doubleValue]; }

/* Both layouts are prepared for the collection view once, then blended. */
- (void)prepareLayout
{
	if (_from != nil)
		return;
	UICollectionView *view = [self collectionView];
	CGRect everything = CGRectMake(-1e7, -1e7, 2e7, 2e7);
	for (UICollectionViewLayout *layout in @[ _current, _next ]) {
		[layout _setCollectionView:view];
		[layout prepareLayout];
		NSArray *attributes = [layout layoutAttributesForElementsInRect:everything] ?: @[];
		if (layout == _current) {
			_from = attributes;
			_fromSize = [layout collectionViewContentSize];
		} else {
			_to = attributes;
			_toSize = [layout collectionViewContentSize];
		}
		[layout _setCollectionView:nil];
	}
}

- (CGSize)collectionViewContentSize
{
	return CGSizeMake(_fromSize.width + (_toSize.width - _fromSize.width) * _progress,
	                  _fromSize.height + (_toSize.height - _fromSize.height) * _progress);
}

- (UICollectionViewLayoutAttributes *)_blend:(UICollectionViewLayoutAttributes *)from
{
	for (UICollectionViewLayoutAttributes *to in _to) {
		if (![[to indexPath] isEqual:[from indexPath]]
		    || [to representedElementCategory] != [from representedElementCategory]
		    || ([to representedElementKind] != nil && ![[to representedElementKind] isEqualToString:[from representedElementKind]]))
			continue;
		UICollectionViewLayoutAttributes *mixed = [from copy];
		CGRect a = [from frame], b = [to frame];
		[mixed setFrame:CGRectMake(a.origin.x + (b.origin.x - a.origin.x) * _progress,
		                           a.origin.y + (b.origin.y - a.origin.y) * _progress,
		                           a.size.width + (b.size.width - a.size.width) * _progress,
		                           a.size.height + (b.size.height - a.size.height) * _progress)];
		[mixed setAlpha:[from alpha] + ([to alpha] - [from alpha]) * _progress];
		return mixed;
	}
	return from;
}

- (NSArray<UICollectionViewLayoutAttributes *> *)layoutAttributesForElementsInRect:(CGRect)rect
{
	NSMutableArray *result = [NSMutableArray array];
	for (UICollectionViewLayoutAttributes *each in _from) {
		UICollectionViewLayoutAttributes *mixed = [self _blend:each];
		if (CGRectIntersectsRect([mixed frame], rect))
			[result addObject:mixed];
	}
	return result;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForItemAtIndexPath:(NSIndexPath *)path
{
	for (UICollectionViewLayoutAttributes *each in _from)
		if ([each representedElementCategory] == UICollectionElementCategoryCell && [[each indexPath] isEqual:path])
			return [self _blend:each];
	return nil;
}

@end

#pragma mark - UICollectionViewController

static char transitionsKey, gestureKey;

@implementation UICollectionViewController (Lists)

- (BOOL)useLayoutToLayoutNavigationTransitions { return [objc_getAssociatedObject(self, &transitionsKey) boolValue]; }

- (void)setUseLayoutToLayoutNavigationTransitions:(BOOL)use
{
	objc_setAssociatedObject(self, &transitionsKey, @(use), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (BOOL)installsStandardGestureForInteractiveMovement
{
	NSNumber *value = objc_getAssociatedObject(self, &gestureKey);
	return value != nil ? [value boolValue] : YES;
}

- (void)setInstallsStandardGestureForInteractiveMovement:(BOOL)installs
{
	objc_setAssociatedObject(self, &gestureKey, @(installs), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

/* The standard gesture is a long press that drags an item. */
- (void)_installMovementGesture
{
	if (![self installsStandardGestureForInteractiveMovement]
	    || ![self respondsToSelector:@selector(collectionView:moveItemAtIndexPath:toIndexPath:)])
		return;
	[[self collectionView] addGestureRecognizer:
		[[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(_movementPressed:)]];
}

- (void)_movementPressed:(UILongPressGestureRecognizer *)press
{
	UICollectionView *view = [self collectionView];
	CGPoint point = [press locationInView:view];
	switch ([press state]) {
	case UIGestureRecognizerStateBegan: {
		NSIndexPath *path = [view indexPathForItemAtPoint:point];
		if (path != nil)
			[view beginInteractiveMovementForItemAtIndexPath:path];
		break;
	}
	case UIGestureRecognizerStateChanged:
		[view updateInteractiveMovementTargetPosition:point];
		break;
	case UIGestureRecognizerStateEnded:
		[view endInteractiveMovement];
		break;
	case UIGestureRecognizerStateCancelled:
		[view cancelInteractiveMovement];
		break;
	default:
		break;
	}
}

@end
