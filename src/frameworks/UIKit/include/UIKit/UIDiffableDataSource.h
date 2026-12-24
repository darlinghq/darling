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
#ifndef UIKIT_UIDIFFABLEDATASOURCE_H
#define UIKIT_UIDIFFABLEDATASOURCE_H

#import <UIKit/UICollectionView.h>
#import <UIKit/UITableView.h>
/* The snapshot class is shared with AppKit (CollectionViewCore on macOS). */
#import <AppKit/NSDiffableDataSourceSnapshot.h>

NS_ASSUME_NONNULL_BEGIN

typedef UICollectionViewCell * _Nullable (^UICollectionViewDiffableDataSourceCellProvider)(UICollectionView *collectionView, NSIndexPath *indexPath, id itemIdentifier);
typedef UICollectionReusableView * _Nullable (^UICollectionViewDiffableDataSourceSupplementaryViewProvider)(UICollectionView *collectionView, NSString *elementKind, NSIndexPath *indexPath);

@interface UICollectionViewDiffableDataSource : NSObject <UICollectionViewDataSource>
- (instancetype)initWithCollectionView:(UICollectionView *)collectionView cellProvider:(UICollectionViewDiffableDataSourceCellProvider)cellProvider;
- (instancetype)init NS_UNAVAILABLE;
@property (nullable, nonatomic, copy) UICollectionViewDiffableDataSourceSupplementaryViewProvider supplementaryViewProvider;
- (NSDiffableDataSourceSnapshot *)snapshot;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences completion:(void (^ __nullable)(void))completion;
- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot;
- (nullable id)itemIdentifierForIndexPath:(NSIndexPath *)indexPath;
- (nullable NSIndexPath *)indexPathForItemIdentifier:(id)identifier;
- (nullable id)sectionIdentifierForIndex:(NSInteger)index;
- (NSInteger)indexForSectionIdentifier:(id)identifier;
@end

typedef UITableViewCell * _Nullable (^UITableViewDiffableDataSourceCellProvider)(UITableView *tableView, NSIndexPath *indexPath, id itemIdentifier);

@interface UITableViewDiffableDataSource : NSObject <UITableViewDataSource>
- (instancetype)initWithTableView:(UITableView *)tableView cellProvider:(UITableViewDiffableDataSourceCellProvider)cellProvider;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic) UITableViewRowAnimation defaultRowAnimation;
- (NSDiffableDataSourceSnapshot *)snapshot;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences completion:(void (^ __nullable)(void))completion;
- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot;
- (nullable id)itemIdentifierForIndexPath:(NSIndexPath *)indexPath;
- (nullable NSIndexPath *)indexPathForItemIdentifier:(id)identifier;
- (nullable id)sectionIdentifierForIndex:(NSInteger)index;
- (NSInteger)indexForSectionIdentifier:(id)identifier;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDIFFABLEDATASOURCE_H */
