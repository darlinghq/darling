#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static NSIndexPath *Item(NSInteger item) { return [NSIndexPath indexPathForItem:item inSection:0]; }

@interface Source : NSObject <UICollectionViewDataSource>
@end

@implementation Source
- (NSInteger)collectionView:(UICollectionView *)c numberOfItemsInSection:(NSInteger)s { return 10; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)c cellForItemAtIndexPath:(NSIndexPath *)p
{
    return [c dequeueReusableCellWithReuseIdentifier:@"c" forIndexPath:p];
}
@end

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL)) { fprintf(stderr, "dlopen: %s\n", dlerror()); return 2; }
        // Flow layout: three 30 point items fill a 100 point line with the space between them.
        UICollectionViewFlowLayout *flow = [[UICollectionViewFlowLayout alloc] init];
        CHECK(flow.itemSize.width == 50 && flow.minimumLineSpacing == 10);
        flow.itemSize = CGSizeMake(30, 30);
        flow.minimumInteritemSpacing = 5;
        flow.minimumLineSpacing = 4;
        UICollectionView *view = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 100, 100) collectionViewLayout:flow];
        Source *source = [[Source alloc] init];
        [view registerClass:[UICollectionViewCell class] forCellWithReuseIdentifier:@"c"];
        view.dataSource = source;
        [view layoutIfNeeded];
        CHECK([view numberOfItemsInSection:0] == 10);
        CHECK(CGRectEqualToRect([view layoutAttributesForItemAtIndexPath:Item(1)].frame, CGRectMake(35, 0, 30, 30)));
        CHECK(CGRectEqualToRect([view layoutAttributesForItemAtIndexPath:Item(3)].frame, CGRectMake(0, 34, 30, 30)));
        // QUIRK: the last line keeps the columns of the full ones, also with a single item.
        CHECK([view layoutAttributesForItemAtIndexPath:Item(9)].frame.origin.x == 0);
        // QUIRK: an item that only fits alone on its line is centred.
        UICollectionViewFlowLayout *wide = [[UICollectionViewFlowLayout alloc] init];
        wide.itemSize = CGSizeMake(80, 30);
        UICollectionView *column = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 100, 100) collectionViewLayout:wide];
        [column registerClass:[UICollectionViewCell class] forCellWithReuseIdentifier:@"c"];
        column.dataSource = source;
        [column layoutIfNeeded];
        CHECK([column layoutAttributesForItemAtIndexPath:Item(1)].frame.origin.x == 10);
        CHECK(view.contentSize.height == 4 * 30 + 3 * 4);
        CHECK([view cellForItemAtIndexPath:Item(0)] != nil && [view cellForItemAtIndexPath:Item(9)] == nil);
        CHECK([[view indexPathForItemAtPoint:CGPointMake(40, 40)] item] == 4);

        // Compositional layout with a diffable data source: two items across, rows of 40 points.
        NSCollectionLayoutSize *itemSize = [NSCollectionLayoutSize
            sizeWithWidthDimension:[NSCollectionLayoutDimension fractionalWidthDimension:0.5]
                   heightDimension:[NSCollectionLayoutDimension fractionalHeightDimension:1]];
        NSCollectionLayoutSize *groupSize = [NSCollectionLayoutSize
            sizeWithWidthDimension:[NSCollectionLayoutDimension fractionalWidthDimension:1]
                   heightDimension:[NSCollectionLayoutDimension absoluteDimension:40]];
        NSCollectionLayoutGroup *group = [NSCollectionLayoutGroup horizontalGroupWithLayoutSize:groupSize
            subitems:@[ [NSCollectionLayoutItem itemWithLayoutSize:itemSize] ]];
        NSCollectionLayoutSection *section = [NSCollectionLayoutSection sectionWithGroup:group];
        section.interGroupSpacing = 8;
        UICollectionViewCompositionalLayout *compositional = [[UICollectionViewCompositionalLayout alloc] initWithSection:section];
        UICollectionView *grid = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 200, 200)
                                                    collectionViewLayout:compositional];
        UICollectionViewCellRegistration *registration = [UICollectionViewCellRegistration
            registrationWithCellClass:[UICollectionViewCell class]
                 configurationHandler:^(UICollectionViewCell *cell, NSIndexPath *path, id item) { cell.tag = [item integerValue]; }];
        UICollectionViewDiffableDataSource *diffable = [[UICollectionViewDiffableDataSource alloc]
            initWithCollectionView:grid cellProvider:^UICollectionViewCell *(UICollectionView *c, NSIndexPath *p, id item) {
                return [c dequeueConfiguredReusableCellWithRegistration:registration forIndexPath:p item:item];
            }];
        NSDiffableDataSourceSnapshot *snapshot = [[NSDiffableDataSourceSnapshot alloc] init];
        [snapshot appendSectionsWithIdentifiers:@[ @"main" ]];
        [snapshot appendItemsWithIdentifiers:@[ @1, @2, @3 ]];
        [diffable applySnapshot:snapshot animatingDifferences:NO];
        [grid layoutIfNeeded];
        CHECK([grid numberOfItemsInSection:0] == 3);
        CHECK(CGRectEqualToRect([grid layoutAttributesForItemAtIndexPath:Item(1)].frame, CGRectMake(100, 0, 100, 40)));
        CHECK(CGRectEqualToRect([grid layoutAttributesForItemAtIndexPath:Item(2)].frame, CGRectMake(0, 48, 100, 40)));
        CHECK([grid cellForItemAtIndexPath:Item(2)].tag == 3);
        CHECK([[diffable itemIdentifierForIndexPath:Item(1)] isEqual:@2]);
        CHECK([diffable indexPathForItemIdentifier:@3].item == 2);

        // The selection follows its identifier through a new snapshot.
        [grid selectItemAtIndexPath:Item(2) animated:NO scrollPosition:UICollectionViewScrollPositionNone];
        NSDiffableDataSourceSnapshot *next = diffable.snapshot;
        [next deleteItemsWithIdentifiers:@[ @1 ]];
        [diffable applySnapshot:next animatingDifferences:YES];
        CHECK([grid numberOfItemsInSection:0] == 2);
        CHECK(grid.indexPathsForSelectedItems.count == 1 && grid.indexPathsForSelectedItems[0].item == 1);
        // A list cell shows its content configuration and takes the height it needs.
        UICollectionViewListCell *cell = [[UICollectionViewListCell alloc] initWithFrame:CGRectMake(0, 0, 200, 44)];
        UIListContentConfiguration *content = [cell defaultContentConfiguration];
        content.text = @"title";
        content.secondaryText = @"detail";
        cell.contentConfiguration = content;
        CHECK([[(UIListContentConfiguration *)cell.contentConfiguration text] isEqualToString:@"title"]);
        CHECK(cell.contentView.subviews.count == 1);
        CHECK([cell sizeThatFits:CGSizeMake(200, 0)].height >= 44);
        puts("PASS UICollectionView");
    }
    return 0;
}
