// Copyright (C) 2026 Lubos Dolezel
//
// Table and collection prefetching, run by tests/uikit_input.sh: nothing at the first layout or when
// the application sets the offset (observed in Mac Catalyst apps on macOS 26.7.3), the rows one screen
// ahead while the user scrolls, and cancellation of those left behind when the direction turns.
#import "uikit_input_common.h"

@interface Rows : NSObject <UITableViewDataSource, UITableViewDataSourcePrefetching> {
@public
	NSMutableIndexSet *asked, *cancelled;
}
@end
@implementation Rows
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return 100; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [table dequeueReusableCellWithIdentifier:@"row"]
		?: [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"row"];
}
- (void)tableView:(UITableView *)table prefetchRowsAtIndexPaths:(NSArray *)paths
{
	for (NSIndexPath *path in paths)
		[asked addIndex:path.row];
}
- (void)tableView:(UITableView *)table cancelPrefetchingForRowsAtIndexPaths:(NSArray *)paths
{
	for (NSIndexPath *path in paths)
		[cancelled addIndex:path.row];
}
@end

static void runTest(void)
{
	__block UITableView *table;
	__block Rows *rows;
	M(rows = [Rows new];
	  rows->asked = [NSMutableIndexSet indexSet];
	  rows->cancelled = [NSMutableIndexSet indexSet];
	  table = [[UITableView alloc] initWithFrame:CGRectMake(20, 40, 300, 300) style:UITableViewStylePlain];
	  table.rowHeight = 50;
	  table.estimatedRowHeight = 0;
	  table.dataSource = rows;
	  table.prefetchDataSource = rows;
	  [testWindow.rootViewController.view addSubview:table];);
	pause_(0.5);
	M(CHECK(rows->asked.count == 0););
	/* The point in the window, taken before the table is scrolled. */
	CGPoint middle = windowPoint(table, 100, 100);
	M(table.contentOffset = CGPointMake(0, 1000););
	pause_(0.5);
	M(CHECK(rows->asked.count == 0 && rows->cancelled.count == 0););

	wheel(middle, 1);
	pause_(0.3);
	__block NSUInteger top, bottom;
	M(top = table.contentOffset.y / 50; bottom = (table.contentOffset.y + 299) / 50;);
	M(CHECK(rows->asked.count > 0 && rows->asked.firstIndex > top && rows->asked.lastIndex > bottom);
	  CHECK(rows->asked.lastIndex <= bottom + 7); CHECK(rows->cancelled.count == 0););

	/* Turning back cancels what lay ahead and asks for the rows above. */
	__block NSUInteger ahead;
	M(ahead = rows->asked.lastIndex; [rows->asked removeAllIndexes];);
	wheel(middle, -3);
	pause_(0.3);
	M(top = table.contentOffset.y / 50;);
	M(CHECK([rows->cancelled containsIndex:ahead]); CHECK(rows->asked.count > 0 && rows->asked.firstIndex < top););

	/* The application's own offset asks for nothing again. */
	M([rows->asked removeAllIndexes]; table.contentOffset = CGPointMake(0, 2500););
	pause_(0.5);
	M(CHECK(rows->asked.count == 0););
}
