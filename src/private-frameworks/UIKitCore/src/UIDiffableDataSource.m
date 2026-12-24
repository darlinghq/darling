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
}

@synthesize supplementaryViewProvider = _supplementaryViewProvider;

- (instancetype)initWithCollectionView:(UICollectionView *)view cellProvider:(UICollectionViewDiffableDataSourceCellProvider)provider
{
	if ((self = [super init])) {
		_view = view;
		_cellProvider = [provider copy];
		_snapshot = [[NSDiffableDataSourceSnapshot alloc] init];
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
	_snapshot = [snapshot copy];
	[_view reloadData];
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
	return _cellProvider(view, path, identifierAt(_snapshot, path));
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
	_snapshot = [snapshot copy];
	[_view reloadData];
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
