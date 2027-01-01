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
#import <UIKit/NSDiffableDataSourceSectionSnapshot.h>

NS_ASSUME_NONNULL_BEGIN

typedef UICollectionViewCell * _Nullable (^UICollectionViewDiffableDataSourceCellProvider)(UICollectionView *collectionView, NSIndexPath *indexPath, id itemIdentifier);
typedef UICollectionReusableView * _Nullable (^UICollectionViewDiffableDataSourceSupplementaryViewProvider)(UICollectionView *collectionView, NSString *elementKind, NSIndexPath *indexPath);

@interface NSDiffableDataSourceSnapshot (UIKitReconfigure)
- (void)reconfigureItemsWithIdentifiers:(NSArray *)identifiers;
@property (nonatomic, readonly, copy) NSArray *reconfiguredItemIdentifiers;
@end

@interface NSDiffableDataSourceSectionTransaction<SectionIdentifierType, ItemIdentifierType> : NSObject
@property (nonatomic, readonly) SectionIdentifierType sectionIdentifier;
@property (nonatomic, readonly) NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *initialSnapshot;
@property (nonatomic, readonly) NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *finalSnapshot;
@property (nonatomic, readonly) NSOrderedCollectionDifference<ItemIdentifierType> *difference;
@end

@interface NSDiffableDataSourceTransaction<SectionIdentifierType, ItemIdentifierType> : NSObject
@property (nonatomic, readonly) NSDiffableDataSourceSnapshot *initialSnapshot;
@property (nonatomic, readonly) NSDiffableDataSourceSnapshot *finalSnapshot;
@property (nonatomic, readonly) NSOrderedCollectionDifference<ItemIdentifierType> *difference;
@property (nonatomic, readonly) NSArray<NSDiffableDataSourceSectionTransaction<SectionIdentifierType, ItemIdentifierType> *> *sectionTransactions;
@end

@interface UICollectionViewDiffableDataSourceReorderingHandlers<SectionType, ItemType> : NSObject <NSCopying>
@property (nonatomic, copy, nullable) BOOL (^canReorderItemHandler)(ItemType item);
@property (nonatomic, copy, nullable) void (^willReorderHandler)(NSDiffableDataSourceTransaction<SectionType, ItemType> *transaction);
@property (nonatomic, copy, nullable) void (^didReorderHandler)(NSDiffableDataSourceTransaction<SectionType, ItemType> *transaction);
@end

@interface UICollectionViewDiffableDataSourceSectionSnapshotHandlers<ItemType> : NSObject <NSCopying>
@property (nonatomic, copy, nullable) BOOL (^shouldExpandItemHandler)(ItemType item);
@property (nonatomic, copy, nullable) void (^willExpandItemHandler)(ItemType item);
@property (nonatomic, copy, nullable) BOOL (^shouldCollapseItemHandler)(ItemType item);
@property (nonatomic, copy, nullable) void (^willCollapseItemHandler)(ItemType item);
@property (nonatomic, copy, nullable) NSDiffableDataSourceSectionSnapshot<ItemType> * (^snapshotForExpandingParentItemHandler)(ItemType item, NSDiffableDataSourceSectionSnapshot<ItemType> *current);
@end

@interface UICollectionViewDiffableDataSource : NSObject <UICollectionViewDataSource>
@property (nonatomic, copy) UICollectionViewDiffableDataSourceReorderingHandlers *reorderingHandlers;
@property (nonatomic, copy) UICollectionViewDiffableDataSourceSectionSnapshotHandlers *sectionSnapshotHandlers;
- (void)applySnapshot:(NSDiffableDataSourceSectionSnapshot *)snapshot toSection:(id)sectionIdentifier animatingDifferences:(BOOL)animatingDifferences;
- (void)applySnapshot:(NSDiffableDataSourceSectionSnapshot *)snapshot toSection:(id)sectionIdentifier animatingDifferences:(BOOL)animatingDifferences completion:(void (^ __nullable)(void))completion;
- (NSDiffableDataSourceSectionSnapshot *)snapshotForSection:(id)sectionIdentifier;
- (instancetype)initWithCollectionView:(UICollectionView *)collectionView cellProvider:(UICollectionViewDiffableDataSourceCellProvider)cellProvider;
- (instancetype)init NS_UNAVAILABLE;
@property (nullable, nonatomic, copy) UICollectionViewDiffableDataSourceSupplementaryViewProvider supplementaryViewProvider;
- (NSDiffableDataSourceSnapshot *)snapshot;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences;
- (void)applySnapshot:(NSDiffableDataSourceSnapshot *)snapshot animatingDifferences:(BOOL)animatingDifferences completion:(void (^ __nullable)(void))completion;
- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot;
- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot completion:(void (^ __nullable)(void))completion;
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
- (void)applySnapshotUsingReloadData:(NSDiffableDataSourceSnapshot *)snapshot completion:(void (^ __nullable)(void))completion;
- (nullable id)itemIdentifierForIndexPath:(NSIndexPath *)indexPath;
- (nullable NSIndexPath *)indexPathForItemIdentifier:(id)identifier;
- (nullable id)sectionIdentifierForIndex:(NSInteger)index;
- (NSInteger)indexForSectionIdentifier:(id)identifier;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIDIFFABLEDATASOURCE_H */
