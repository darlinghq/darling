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
/* The outline of one section of a diffable data source, the transactions a
 * reorder reports and the data source handlers. */
#import "UIKitListsPrivate.h"
#import "UIKitDiffablePrivate.h"
#import <objc/runtime.h>

@implementation NSDiffableDataSourceSectionSnapshot {
	NSMutableArray *_roots;
	NSMapTable *_children;   /* item -> NSMutableArray of its children */
	NSMapTable *_parents;    /* child -> parent */
	NSMutableSet *_expanded;
	NSMutableSet *_all;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_roots = [NSMutableArray array];
		_children = [NSMapTable strongToStrongObjectsMapTable];
		_parents = [NSMapTable strongToStrongObjectsMapTable];
		_expanded = [NSMutableSet set];
		_all = [NSMutableSet set];
	}
	return self;
}

- (NSMutableArray *)_childrenOf:(id)item create:(BOOL)create
{
	if (item == nil)
		return _roots;
	NSMutableArray *children = [_children objectForKey:item];
	if (children == nil && create) {
		children = [NSMutableArray array];
		[_children setObject:children forKey:item];
	}
	return children;
}

- (void)_require:(id)item
{
	if (![_all containsObject:item])
		[NSException raise:NSInvalidArgumentException format:@"the item %@ is not in the section snapshot", item];
}

- (void)_add:(NSArray *)items to:(id)parent at:(NSUInteger)index
{
	NSMutableArray *list = [self _childrenOf:parent create:YES];
	for (id item in items) {
		if ([_all containsObject:item])
			[NSException raise:NSInvalidArgumentException format:@"duplicate item %@ in a section snapshot", item];
		[_all addObject:item];
		[list insertObject:item atIndex:index++];
		if (parent != nil)
			[_parents setObject:parent forKey:item];
	}
}

- (void)appendItems:(NSArray *)items { [self appendItems:items intoParentItem:nil]; }

- (void)appendItems:(NSArray *)items intoParentItem:(id)parent
{
	if (parent != nil)
		[self _require:parent];
	[self _add:items to:parent at:[[self _childrenOf:parent create:YES] count]];
}

- (void)insertItems:(NSArray *)items beforeItem:(id)anchor
{
	[self _require:anchor];
	id parent = [_parents objectForKey:anchor];
	[self _add:items to:parent at:[[self _childrenOf:parent create:NO] indexOfObject:anchor]];
}

- (void)insertItems:(NSArray *)items afterItem:(id)anchor
{
	[self _require:anchor];
	id parent = [_parents objectForKey:anchor];
	[self _add:items to:parent at:[[self _childrenOf:parent create:NO] indexOfObject:anchor] + 1];
}

/* The items of a subtree, parents first. */
- (void)_collect:(id)item into:(NSMutableArray *)into visibleOnly:(BOOL)visibleOnly
{
	[into addObject:item];
	if (visibleOnly && ![_expanded containsObject:item])
		return;
	for (id child in [_children objectForKey:item])
		[self _collect:child into:into visibleOnly:visibleOnly];
}

- (NSArray *)_walk:(BOOL)visibleOnly
{
	NSMutableArray *result = [NSMutableArray array];
	for (id root in _roots)
		[self _collect:root into:result visibleOnly:visibleOnly];
	return result;
}

- (NSArray *)items { return [self _walk:NO]; }
- (NSArray *)visibleItems { return [self _walk:YES]; }
- (NSArray *)rootItems { return [_roots copy]; }

- (void)deleteItems:(NSArray *)items
{
	for (id item in items) {
		if (![_all containsObject:item])
			continue;
		NSMutableArray *gone = [NSMutableArray array];
		[self _collect:item into:gone visibleOnly:NO];
		[[self _childrenOf:[_parents objectForKey:item] create:NO] removeObject:item];
		for (id each in gone) {
			[_all removeObject:each];
			[_expanded removeObject:each];
			[_parents removeObjectForKey:each];
			[_children removeObjectForKey:each];
		}
	}
}

- (void)deleteAllItems
{
	[_roots removeAllObjects];
	[_children removeAllObjects];
	[_parents removeAllObjects];
	[_expanded removeAllObjects];
	[_all removeAllObjects];
}

- (void)expandItems:(NSArray *)items
{
	for (id item in items)
		if ([_all containsObject:item])
			[_expanded addObject:item];
}

- (void)collapseItems:(NSArray *)items
{
	for (id item in items)
		[_expanded removeObject:item];
}

/* Copies the subtrees of source under parent at index, with their expansion. */
- (void)_graft:(NSDiffableDataSourceSectionSnapshot *)source items:(NSArray *)items to:(id)parent at:(NSUInteger)index
{
	[self _add:items to:parent at:index];
	for (id item in items) {
		if ([source isExpanded:item])
			[_expanded addObject:item];
		NSArray *below = [source _childrenOf:item create:NO];
		if ([below count] > 0)
			[self _graft:source items:below to:item at:0];
	}
}

- (void)replaceChildrenOfParentItem:(id)parent withSnapshot:(NSDiffableDataSourceSectionSnapshot *)snapshot
{
	[self _require:parent];
	[self deleteItems:[[self _childrenOf:parent create:NO] copy] ?: @[]];
	[self _graft:snapshot items:[snapshot rootItems] to:parent at:0];
}

- (void)insertSnapshot:(NSDiffableDataSourceSectionSnapshot *)snapshot beforeItem:(id)anchor
{
	[self _require:anchor];
	id parent = [_parents objectForKey:anchor];
	[self _graft:snapshot items:[snapshot rootItems] to:parent at:[[self _childrenOf:parent create:NO] indexOfObject:anchor]];
}

/* The value returned is not described by the documentation; the first root
 * inserted is returned (a guess). */
- (id)insertSnapshot:(NSDiffableDataSourceSectionSnapshot *)snapshot afterItem:(id)anchor
{
	[self _require:anchor];
	id parent = [_parents objectForKey:anchor];
	[self _graft:snapshot items:[snapshot rootItems] to:parent at:[[self _childrenOf:parent create:NO] indexOfObject:anchor] + 1];
	return [[snapshot rootItems] firstObject];
}

- (BOOL)isExpanded:(id)item { return [_expanded containsObject:item]; }
- (BOOL)containsItem:(id)item { return [_all containsObject:item]; }

- (BOOL)isVisible:(id)item
{
	if (![_all containsObject:item])
		return NO;
	for (id parent = [_parents objectForKey:item]; parent != nil; parent = [_parents objectForKey:parent])
		if (![_expanded containsObject:parent])
			return NO;
	return YES;
}

- (NSInteger)levelOfItem:(id)item
{
	if (![_all containsObject:item])
		return NSNotFound;
	NSInteger level = 0;
	for (id parent = [_parents objectForKey:item]; parent != nil; parent = [_parents objectForKey:parent])
		level++;
	return level;
}

- (NSInteger)indexOfItem:(id)item
{
	return [_all containsObject:item] ? (NSInteger)[[self items] indexOfObject:item] : NSNotFound;
}

- (NSArray *)expandedItems
{
	NSMutableArray *result = [NSMutableArray array];
	for (id item in [self items])
		if ([_expanded containsObject:item])
			[result addObject:item];
	return result;
}

- (id)parentOfChildItem:(id)item
{
	[self _require:item];
	return [_parents objectForKey:item];
}

- (NSDiffableDataSourceSectionSnapshot *)snapshotOfParentItem:(id)parent
{
	return [self snapshotOfParentItem:parent includingParentItem:NO];
}

- (NSDiffableDataSourceSectionSnapshot *)snapshotOfParentItem:(id)parent includingParentItem:(BOOL)including
{
	[self _require:parent];
	NSDiffableDataSourceSectionSnapshot *result = [[[self class] alloc] init];
	NSArray *roots = including ? @[parent] : [self _childrenOf:parent create:NO] ?: @[];
	[result _graft:self items:roots to:nil at:0];
	return result;
}

- (id)copyWithZone:(NSZone *)zone
{
	NSDiffableDataSourceSectionSnapshot *copy = [[[self class] allocWithZone:zone] init];
	[copy _graft:self items:_roots to:nil at:0];
	return copy;
}

- (NSString *)visualDescription
{
	NSMutableString *result = [NSMutableString string];
	for (id item in [self items])
		[result appendFormat:@"%*s%@ %@\n", (int)(2 * [self levelOfItem:item]), "",
		 [[self _childrenOf:item create:NO] count] == 0 ? @"-" : [_expanded containsObject:item] ? @"v" : @">", item];
	return result;
}

@end

@implementation NSDiffableDataSourceSectionTransaction {
	id _sectionIdentifier;
	NSDiffableDataSourceSectionSnapshot *_initial, *_final;
}

- (instancetype)_initWithSection:(id)identifier initial:(NSDiffableDataSourceSectionSnapshot *)initial
                           final:(NSDiffableDataSourceSectionSnapshot *)final
{
	if ((self = [super init])) {
		_sectionIdentifier = identifier;
		_initial = initial;
		_final = final;
	}
	return self;
}

- (id)sectionIdentifier { return _sectionIdentifier; }
- (NSDiffableDataSourceSectionSnapshot *)initialSnapshot { return _initial; }
- (NSDiffableDataSourceSectionSnapshot *)finalSnapshot { return _final; }
- (NSOrderedCollectionDifference *)difference { return [[_final items] differenceFromArray:[_initial items]]; }

@end

@implementation NSDiffableDataSourceTransaction {
	NSDiffableDataSourceSnapshot *_initial, *_final;
}

- (instancetype)_initWithInitial:(NSDiffableDataSourceSnapshot *)initial final:(NSDiffableDataSourceSnapshot *)final
{
	if ((self = [super init])) {
		_initial = initial;
		_final = final;
	}
	return self;
}

- (NSDiffableDataSourceSnapshot *)initialSnapshot { return _initial; }
- (NSDiffableDataSourceSnapshot *)finalSnapshot { return _final; }

- (NSOrderedCollectionDifference *)difference
{
	return [[_final itemIdentifiers] differenceFromArray:[_initial itemIdentifiers]];
}

static NSDiffableDataSourceSectionSnapshot *flat(NSDiffableDataSourceSnapshot *snapshot, id section)
{
	NSDiffableDataSourceSectionSnapshot *result = [[NSDiffableDataSourceSectionSnapshot alloc] init];
	[result appendItems:[snapshot itemIdentifiersInSectionWithIdentifier:section]];
	return result;
}

- (NSArray *)sectionTransactions
{
	NSMutableArray *result = [NSMutableArray array];
	for (id section in [_final sectionIdentifiers]) {
		if ([_initial indexOfSectionIdentifier:section] == NSNotFound
		    || [[_initial itemIdentifiersInSectionWithIdentifier:section]
		         isEqual:[_final itemIdentifiersInSectionWithIdentifier:section]])
			continue;
		[result addObject:[[NSDiffableDataSourceSectionTransaction alloc] _initWithSection:section
			initial:flat(_initial, section) final:flat(_final, section)]];
	}
	return result;
}

@end

@implementation UICollectionViewDiffableDataSourceReorderingHandlers
@synthesize canReorderItemHandler = _canReorderItemHandler, willReorderHandler = _willReorderHandler;
@synthesize didReorderHandler = _didReorderHandler;

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionViewDiffableDataSourceReorderingHandlers *copy = [[[self class] allocWithZone:zone] init];
	copy.canReorderItemHandler = _canReorderItemHandler;
	copy.willReorderHandler = _willReorderHandler;
	copy.didReorderHandler = _didReorderHandler;
	return copy;
}

@end

@implementation UICollectionViewDiffableDataSourceSectionSnapshotHandlers
@synthesize shouldExpandItemHandler = _shouldExpandItemHandler, willExpandItemHandler = _willExpandItemHandler;
@synthesize shouldCollapseItemHandler = _shouldCollapseItemHandler, willCollapseItemHandler = _willCollapseItemHandler;
@synthesize snapshotForExpandingParentItemHandler = _snapshotForExpandingParentItemHandler;

- (id)copyWithZone:(NSZone *)zone
{
	UICollectionViewDiffableDataSourceSectionSnapshotHandlers *copy = [[[self class] allocWithZone:zone] init];
	copy.shouldExpandItemHandler = _shouldExpandItemHandler;
	copy.willExpandItemHandler = _willExpandItemHandler;
	copy.shouldCollapseItemHandler = _shouldCollapseItemHandler;
	copy.willCollapseItemHandler = _willCollapseItemHandler;
	copy.snapshotForExpandingParentItemHandler = _snapshotForExpandingParentItemHandler;
	return copy;
}

@end

static char reconfiguredKey;

/* The snapshot class is CollectionViewCore's; reconfiguring is UIKit's.  A
 * data source here rebuilds every visible cell when applying a snapshot, so
 * the marks only need to be recorded and reported. */
@implementation NSDiffableDataSourceSnapshot (UIKitReconfigure)

- (void)reconfigureItemsWithIdentifiers:(NSArray *)identifiers
{
	for (id identifier in identifiers)
		if ([self indexOfItemIdentifier:identifier] == NSNotFound)
			[NSException raise:NSInvalidArgumentException format:@"the item %@ is not in the snapshot", identifier];
	NSArray *old = [self reconfiguredItemIdentifiers];
	NSMutableOrderedSet *all = [NSMutableOrderedSet orderedSetWithArray:old];
	[all addObjectsFromArray:identifiers];
	objc_setAssociatedObject(self, &reconfiguredKey, [all array], OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (NSArray *)reconfiguredItemIdentifiers
{
	return objc_getAssociatedObject(self, &reconfiguredKey) ?: @[];
}

@end
