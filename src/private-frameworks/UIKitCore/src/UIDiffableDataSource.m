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
#import "UIKitDiffablePrivate.h"

/* Diffable data sources hold a copy of a snapshot and answer the view from it.
 * Applying one reloads the view, keeping the selection by identifier. */

static NSArray *itemsOfSection(NSDiffableDataSourceSnapshot *snapshot, NSInteger section)
{
	return [snapshot itemIdentifiersInSectionWithIdentifier:[snapshot sectionIdentifiers][section]];
}

static id identifierAt(NSDiffableDataSourceSnapshot *snapshot, NSIndexPath *path)
{
	if (path == nil || [path section] >= [snapshot numberOfSections])
		return nil;
	NSArray *items = itemsOfSection(snapshot, [path section]);
	return [path row] < (NSInteger)[items count] ? items[[path row]] : nil;
}

static NSIndexPath *pathOf(NSDiffableDataSourceSnapshot *snapshot, id identifier)
{
	id section = [snapshot sectionIdentifierForSectionContainingItemIdentifier:identifier];
	if (section == nil)
		return nil;
	NSInteger index = [snapshot indexOfSectionIdentifier:section];
	NSInteger item = [[snapshot itemIdentifiersInSectionWithIdentifier:section] indexOfObject:identifier];
	return [NSIndexPath indexPathForItem:item inSection:index];
}

@implementation UICollectionViewDiffableDataSource {
	__weak UICollectionView *_view;
	UICollectionViewDiffableDataSourceCellProvider _cellProvider;
	UICollectionViewDiffableDataSourceSupplementaryViewProvider _supplementaryViewProvider;
	NSDiffableDataSourceSnapshot *_snapshot;
	NSMapTable *_outlines;   /* section identifier -> section snapshot */
	UICollectionViewDiffableDataSourceReorderingHandlers *_reorderingHandlers;
	UICollectionViewDiffableDataSourceSectionSnapshotHandlers *_sectionSnapshotHandlers;
}

@synthesize supplementaryViewProvider = _supplementaryViewProvider;

- (instancetype)initWithCollectionView:(UICollectionView *)view cellProvider:(UICollectionViewDiffableDataSourceCellProvider)provider
{
	if ((self = [super init])) {
		_view = view;
		_cellProvider = [provider copy];
		_snapshot = [[NSDiffableDataSourceSnapshot alloc] init];
		_outlines = [NSMapTable strongToStrongObjectsMapTable];
		_reorderingHandlers = [[UICollectionViewDiffableDataSourceReorderingHandlers alloc] init];
		_sectionSnapshotHandlers = [[UICollectionViewDiffableDataSourceSectionSnapshotHandlers alloc] init];
		[view setDataSource:self];
	}
	return self;
}

- (UICollectionViewDiffableDataSourceReorderingHandlers *)reorderingHandlers { return _reorderingHandlers; }
- (void)setReorderingHandlers:(UICollectionViewDiffableDataSourceReorderingHandlers *)handlers
{
	_reorderingHandlers = [handlers copy];
}

- (UICollectionViewDiffableDataSourceSectionSnapshotHandlers *)sectionSnapshotHandlers { return _sectionSnapshotHandlers; }
- (void)setSectionSnapshotHandlers:(UICollectionViewDiffableDataSourceSectionSnapshotHandlers *)handlers
{
	_sectionSnapshotHandlers = [handlers copy];
}

- (NSDiffableDataSourceSnapshot *)snapshot
{
	return [_snapshot copy];
}

- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animating
{
	[self applySnapshot:snapshot animatingDifferences:animating completion:nil];
}

- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animating completion:(void (^)(void))completion
{
	[_outlines removeAllObjects];
	[self _apply:snapshot completion:completion];
}

- (void)_apply:(NSDiffableDataSourceSnapshot *)snapshot completion:(void (^)(void))completion
{
	NSMutableArray *selected = [NSMutableArray array];
	for (NSIndexPath *path in [_view indexPathsForSelectedItems]) {
		id identifier = identifierAt(_snapshot, path);
		if (identifier != nil)
			[selected addObject:identifier];
	}
	_snapshot = [snapshot copy];
	[_view reloadData];
	for (id identifier in selected) {
		NSIndexPath *path = pathOf(_snapshot, identifier);
		if (path != nil)
			[_view selectItemAtIndexPath:path animated:NO scrollPosition:UICollectionViewScrollPositionNone];
	}
	[_view layoutIfNeeded];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), completion);
}

- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot
{
	[self applySnapshotUsingReloadData:snapshot completion:nil];
}

- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot completion:(void (^)(void))completion
{
	[_outlines removeAllObjects];
	_snapshot = [snapshot copy];
	[_view reloadData];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), completion);
}

#pragma mark Section snapshots

- (NSDiffableDataSourceSectionSnapshot *)snapshotForSection:(id)section
{
	NSDiffableDataSourceSectionSnapshot *outline = [_outlines objectForKey:section];
	if (outline != nil)
		return [outline copy];
	outline = [[NSDiffableDataSourceSectionSnapshot alloc] init];
	if ([_snapshot indexOfSectionIdentifier:section] != NSNotFound)
		[outline appendItems:[_snapshot itemIdentifiersInSectionWithIdentifier:section]];
	return outline;
}

- (void)applySnapshot:(NSDiffableDataSourceSectionSnapshot *)outline toSection:(id)section
    animatingDifferences:(BOOL)animating
{
	[self applySnapshot:outline toSection:section animatingDifferences:animating completion:nil];
}

/* The section's items in the data source are the outline's visible items. */
- (void)applySnapshot:(NSDiffableDataSourceSectionSnapshot *)outline toSection:(id)section
    animatingDifferences:(BOOL)animating completion:(void (^)(void))completion
{
	NSDiffableDataSourceSnapshot *next = [_snapshot copy];
	if ([next indexOfSectionIdentifier:section] == NSNotFound)
		[next appendSectionsWithIdentifiers:@[section]];
	[next deleteItemsWithIdentifiers:[next itemIdentifiersInSectionWithIdentifier:section]];
	[next appendItemsWithIdentifiers:[outline visibleItems] intoSectionWithIdentifier:section];
	[_outlines setObject:[outline copy] forKey:section];
	[self _apply:next completion:completion];
}

- (NSDiffableDataSourceSectionSnapshot *)_outlineContaining:(id)item section:(id *)sectionOut
{
	id section = [_snapshot sectionIdentifierForSectionContainingItemIdentifier:item];
	if (sectionOut != NULL)
		*sectionOut = section;
	return section != nil ? [_outlines objectForKey:section] : nil;
}

/* The default action of an outline disclosure accessory. */
- (void)_toggleItemAtIndexPath:(NSIndexPath *)path
{
	id item = identifierAt(_snapshot, path), section = nil;
	NSDiffableDataSourceSectionSnapshot *outline = item != nil ? [self _outlineContaining:item section:&section] : nil;
	if (outline == nil)
		return;
	UICollectionViewDiffableDataSourceSectionSnapshotHandlers *handlers = _sectionSnapshotHandlers;
	NSDiffableDataSourceSectionSnapshot *next = [outline copy];
	if ([next isExpanded:item]) {
		if (handlers.shouldCollapseItemHandler != nil && !handlers.shouldCollapseItemHandler(item))
			return;
		if (handlers.willCollapseItemHandler != nil)
			handlers.willCollapseItemHandler(item);
		[next collapseItems:@[item]];
	} else {
		if (handlers.shouldExpandItemHandler != nil && !handlers.shouldExpandItemHandler(item))
			return;
		if (handlers.willExpandItemHandler != nil)
			handlers.willExpandItemHandler(item);
		if (handlers.snapshotForExpandingParentItemHandler != nil) {
			NSDiffableDataSourceSectionSnapshot *children =
				handlers.snapshotForExpandingParentItemHandler(item, [next snapshotOfParentItem:item]);
			[next replaceChildrenOfParentItem:item withSnapshot:children];
		}
		[next expandItems:@[item]];
	}
	[self applySnapshot:next toSection:section animatingDifferences:YES completion:nil];
}

#pragma mark Reordering

- (BOOL)collectionView:(UICollectionView *)view canMoveItemAtIndexPath:(NSIndexPath *)path
{
	id item = identifierAt(_snapshot, path);
	return item != nil && _reorderingHandlers.canReorderItemHandler != nil && _reorderingHandlers.canReorderItemHandler(item);
}

- (void)collectionView:(UICollectionView *)view moveItemAtIndexPath:(NSIndexPath *)from toIndexPath:(NSIndexPath *)to
{
	id item = identifierAt(_snapshot, from);
	if (item == nil || [to section] >= [_snapshot numberOfSections])
		return;
	NSDiffableDataSourceSnapshot *next = [_snapshot copy];
	id section = [next sectionIdentifiers][[to section]];
	[next deleteItemsWithIdentifiers:@[item]];
	NSArray *items = [next itemIdentifiersInSectionWithIdentifier:section];
	if ([to item] < (NSInteger)[items count])
		[next insertItemsWithIdentifiers:@[item] beforeItemWithIdentifier:items[[to item]]];
	else
		[next appendItemsWithIdentifiers:@[item] intoSectionWithIdentifier:section];
	NSDiffableDataSourceTransaction *transaction = [[NSDiffableDataSourceTransaction alloc] _initWithInitial:[_snapshot copy]
	                                                                                                  final:[next copy]];
	if (_reorderingHandlers.willReorderHandler != nil)
		_reorderingHandlers.willReorderHandler(transaction);
	_snapshot = next;
	[_outlines removeAllObjects];
	if (_reorderingHandlers.didReorderHandler != nil)
		_reorderingHandlers.didReorderHandler(transaction);
}

- (id)itemIdentifierForIndexPath:(NSIndexPath *)path { return identifierAt(_snapshot, path); }
- (NSIndexPath *)indexPathForItemIdentifier:(id)identifier { return pathOf(_snapshot, identifier); }

- (id)sectionIdentifierForIndex:(NSInteger)index
{
	return index >= 0 && index < [_snapshot numberOfSections] ? [_snapshot sectionIdentifiers][index] : nil;
}

- (NSInteger)indexForSectionIdentifier:(id)identifier
{
	return [_snapshot indexOfSectionIdentifier:identifier];
}

- (NSInteger)numberOfSectionsInCollectionView:(UICollectionView *)view { return [_snapshot numberOfSections]; }

- (NSInteger)collectionView:(UICollectionView *)view numberOfItemsInSection:(NSInteger)section
{
	return [itemsOfSection(_snapshot, section) count];
}

- (UICollectionViewCell *)collectionView:(UICollectionView *)view cellForItemAtIndexPath:(NSIndexPath *)path
{
	id item = identifierAt(_snapshot, path);
	UICollectionViewCell *cell = _cellProvider(view, path, item);
	NSDiffableDataSourceSectionSnapshot *outline = [self _outlineContaining:item section:NULL];
	if (outline != nil && cell != nil) {
		_UIKitSetCellExpanded(cell, [outline isExpanded:item]);
		if ([cell isKindOfClass:[UICollectionViewListCell class]]) {
			[(UICollectionViewListCell *)cell setIndentationLevel:[outline levelOfItem:item]];
			[(UICollectionViewListCell *)cell _updateAccessories];
		}
	}
	return cell;
}

- (UICollectionReusableView *)collectionView:(UICollectionView *)view viewForSupplementaryElementOfKind:(NSString *)kind
                                 atIndexPath:(NSIndexPath *)path
{
	return _supplementaryViewProvider != nil ? _supplementaryViewProvider(view, kind, path) : nil;
}

@end

@implementation UITableViewDiffableDataSource {
	__weak UITableView *_view;
	UITableViewDiffableDataSourceCellProvider _cellProvider;
	NSDiffableDataSourceSnapshot *_snapshot;
}

@synthesize defaultRowAnimation = _defaultRowAnimation;

- (instancetype)initWithTableView:(UITableView *)view cellProvider:(UITableViewDiffableDataSourceCellProvider)provider
{
	if ((self = [super init])) {
		_view = view;
		_cellProvider = [provider copy];
		_snapshot = [[NSDiffableDataSourceSnapshot alloc] init];
		_defaultRowAnimation = UITableViewRowAnimationAutomatic;
		[view setDataSource:self];
	}
	return self;
}

- (NSDiffableDataSourceSnapshot *)snapshot
{
	return [_snapshot copy];
}

- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animating
{
	[self applySnapshot:snapshot animatingDifferences:animating completion:nil];
}

- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animating completion:(void (^)(void))completion
{
	NSMutableArray *selected = [NSMutableArray array];
	for (NSIndexPath *path in [_view indexPathsForSelectedRows]) {
		id identifier = identifierAt(_snapshot, path);
		if (identifier != nil)
			[selected addObject:identifier];
	}
	_snapshot = [snapshot copy];
	[_view reloadData];
	for (id identifier in selected) {
		NSIndexPath *path = pathOf(_snapshot, identifier);
		if (path != nil)
			[_view selectRowAtIndexPath:[NSIndexPath indexPathForRow:[path item] inSection:[path section]]
			                   animated:NO scrollPosition:UITableViewScrollPositionNone];
	}
	[_view layoutIfNeeded];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), completion);
}

- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot
{
	[self applySnapshotUsingReloadData:snapshot completion:nil];
}

- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot completion:(void (^)(void))completion
{
	_snapshot = [snapshot copy];
	[_view reloadData];
	if (completion != nil)
		dispatch_async(dispatch_get_main_queue(), completion);
}

- (id)itemIdentifierForIndexPath:(NSIndexPath *)path { return identifierAt(_snapshot, path); }
- (NSIndexPath *)indexPathForItemIdentifier:(id)identifier { return pathOf(_snapshot, identifier); }

- (id)sectionIdentifierForIndex:(NSInteger)index
{
	return index >= 0 && index < [_snapshot numberOfSections] ? [_snapshot sectionIdentifiers][index] : nil;
}

- (NSInteger)indexForSectionIdentifier:(id)identifier
{
	return [_snapshot indexOfSectionIdentifier:identifier];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)view { return [_snapshot numberOfSections]; }

- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section
{
	return [itemsOfSection(_snapshot, section) count];
}

- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path
{
	return _cellProvider(view, path, identifierAt(_snapshot, path));
}

@end
