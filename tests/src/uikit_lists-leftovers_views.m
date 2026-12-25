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
/* Table and collection editing, nib registration, prefetching and interactive
 * movement, driven without input events. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Source : NSObject <UITableViewDataSource, UITableViewDelegate, UITableViewDataSourcePrefetching,
                              UICollectionViewDataSource, UICollectionViewDelegate>
@end

@implementation Source {
@public
	NSMutableArray *rows;
	int prefetched, moved;
}

- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return [rows count]; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	UITableViewCell *cell = [table dequeueReusableCellWithIdentifier:@"c" forIndexPath:path];
	cell.textLabel.text = rows[path.row];
	return cell;
}
- (NSArray *)sectionIndexTitlesForTableView:(UITableView *)table { return @[ @"A", @"B" ]; }
- (void)tableView:(UITableView *)table prefetchRowsAtIndexPaths:(NSArray *)paths { prefetched += (int)[paths count]; }

- (NSInteger)collectionView:(UICollectionView *)view numberOfItemsInSection:(NSInteger)section { return [rows count]; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)view cellForItemAtIndexPath:(NSIndexPath *)path
{
	return [view dequeueReusableCellWithReuseIdentifier:@"c" forIndexPath:path];
}
- (void)collectionView:(UICollectionView *)view moveItemAtIndexPath:(NSIndexPath *)from toIndexPath:(NSIndexPath *)to
{
	id item = rows[from.item];
	[rows removeObjectAtIndex:from.item];
	[rows insertObject:item atIndex:to.item];
	moved++;
}

@end

int main(void)
{
	@autoreleasepool {
		Source *source = [[Source alloc] init];
		source->rows = [NSMutableArray array];
		for (int i = 0; i < 100; i++)
			[source->rows addObject:[NSString stringWithFormat:@"row %d", i]];

		UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 320, 440) style:UITableViewStylePlain];
		[table registerClass:[UITableViewCell class] forCellReuseIdentifier:@"c"];
		table.dataSource = source;
		table.delegate = source;
		table.prefetchDataSource = source;
		[table layoutIfNeeded];
		/* the first layout prefetches nothing (see uikit_input_prefetch.m) */
		CHECK(source->prefetched == 0);
		NSIndexPath *first = [NSIndexPath indexPathForRow:0 inSection:0];
		UITableViewCell *cell = [table cellForRowAtIndexPath:first];
		CHECK(cell != nil);
		[table reconfigureRowsAtIndexPaths:@[ first ]];
		CHECK([table cellForRowAtIndexPath:first] == cell);
		[table setEditing:YES animated:NO];
		[table layoutIfNeeded];
		CHECK(cell.editing);
		CHECK(cell.editingStyle == UITableViewCellEditingStyleDelete);

		UICollectionViewFlowLayout *layout = [[UICollectionViewFlowLayout alloc] init];
		UICollectionView *view = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 320, 440)
		                                            collectionViewLayout:layout];
		[view registerClass:[UICollectionViewCell class] forCellWithReuseIdentifier:@"c"];
		view.dataSource = source;
		[view layoutIfNeeded];
		CHECK([view beginInteractiveMovementForItemAtIndexPath:first]);
		NSIndexPath *third = [NSIndexPath indexPathForItem:2 inSection:0];
		[view updateInteractiveMovementTargetPosition:[view layoutAttributesForItemAtIndexPath:third].center];
		[view endInteractiveMovement];
		CHECK(source->moved == 1 && [source->rows[2] isEqualToString:@"row 0"]);

		UICollectionViewFlowLayout *next = [[UICollectionViewFlowLayout alloc] init];
		next.itemSize = CGSizeMake(100, 100);
		__block BOOL finished = NO;
		UICollectionViewTransitionLayout *transition =
			[view startInteractiveTransitionToCollectionViewLayout:next completion:^(BOOL completed, BOOL done) {
				finished = completed;
			}];
		transition.transitionProgress = 0.5;
		[view layoutIfNeeded];
		CHECK(view.collectionViewLayout == transition);
		[view finishInteractiveTransition];
		CHECK(view.collectionViewLayout == next);

		printf("PASS\n");
	}
	return 0;
}
