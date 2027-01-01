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
#ifndef UIKIT_NSDIFFABLEDATASOURCESECTIONSNAPSHOT_H
#define UIKIT_NSDIFFABLEDATASOURCESECTIONSNAPSHOT_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> : NSObject <NSCopying>
- (instancetype)init;
- (void)appendItems:(NSArray<ItemIdentifierType> *)items;
- (void)appendItems:(NSArray<ItemIdentifierType> *)items intoParentItem:(nullable ItemIdentifierType)parentItem;
- (void)insertItems:(NSArray<ItemIdentifierType> *)items beforeItem:(ItemIdentifierType)beforeIdentifier;
- (void)insertItems:(NSArray<ItemIdentifierType> *)items afterItem:(ItemIdentifierType)afterIdentifier;
- (void)deleteItems:(NSArray<ItemIdentifierType> *)items;
- (void)deleteAllItems;
- (void)expandItems:(NSArray<ItemIdentifierType> *)items;
- (void)collapseItems:(NSArray<ItemIdentifierType> *)items;
- (void)replaceChildrenOfParentItem:(ItemIdentifierType)parentItem withSnapshot:(NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *)snapshot;
- (void)insertSnapshot:(NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *)snapshot beforeItem:(ItemIdentifierType)item;
- (nullable ItemIdentifierType)insertSnapshot:(NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *)snapshot afterItem:(ItemIdentifierType)item;
- (BOOL)isExpanded:(ItemIdentifierType)item;
- (BOOL)isVisible:(ItemIdentifierType)item;
- (BOOL)containsItem:(ItemIdentifierType)item;
- (NSInteger)levelOfItem:(ItemIdentifierType)item;
- (NSInteger)indexOfItem:(ItemIdentifierType)item;
- (NSArray<ItemIdentifierType> *)expandedItems;
- (nullable ItemIdentifierType)parentOfChildItem:(ItemIdentifierType)childItem;
- (NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *)snapshotOfParentItem:(ItemIdentifierType)parentItem;
- (NSDiffableDataSourceSectionSnapshot<ItemIdentifierType> *)snapshotOfParentItem:(ItemIdentifierType)parentItem includingParentItem:(BOOL)includingParentItem;
@property (nonatomic, readonly, strong) NSArray<ItemIdentifierType> *items;
@property (nonatomic, readonly, strong) NSArray<ItemIdentifierType> *rootItems;
@property (nonatomic, readonly, strong) NSArray<ItemIdentifierType> *visibleItems;
- (NSString *)visualDescription;
@end

NS_ASSUME_NONNULL_END

#endif
