/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * When a table asks its delegate for row heights.  Documented (estimatedRowHeight): with estimates the table asks for a height
 * when the row is about to be shown, and an estimated height of 0 turns them off.  Not documented, and pinned here as
 * observed with this program on macOS 26.7.3 (Mac Catalyst): the rows on screen stay in place when a row above them turns
 * out higher or lower than its estimate, also over an update and a reload; scrolling to a row asks for the heights near
 * it and makes no cells.
 */
#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: %s: ", __LINE__, #c); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static int asked, cells, lowest, highest;
static void start(void) { asked = cells = 0; lowest = 1000; highest = -1; }

@interface Rows : NSObject <UITableViewDataSource, UITableViewDelegate> { @public NSInteger count; } @end
@implementation Rows
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return count; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	cells++;
	return [table dequeueReusableCellWithIdentifier:@"c"] ?: [[NSClassFromString(@"UITableViewCell") alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"c"];
}
- (CGFloat)tableView:(UITableView *)table heightForRowAtIndexPath:(NSIndexPath *)path
{
	asked++;
	lowest = MIN(lowest, (int)[path row]);
	highest = MAX(highest, (int)[path row]);
	return 40 + [path row] % 5 * 10;
}
@end

static NSIndexPath *row(NSInteger index) { return [NSIndexPath indexPathForRow:index inSection:0]; }

static UITableView *newTable(Rows *rows, CGFloat estimate)
{
	start();
	UITableView *table = [[NSClassFromString(@"UITableView") alloc] initWithFrame:CGRectMake(0, 0, 300, 400) style:UITableViewStylePlain];
	[table setEstimatedRowHeight:estimate];
	[table setDataSource:rows];
	[table setDelegate:rows];
	[table reloadData];
	return table;
}

static CGFloat place(UITableView *table, NSInteger index)
{
	return [[table cellForRowAtIndexPath:row(index)] frame].origin.y - [table contentOffset].y;
}

static BOOL tiled(UITableView *table)
{
	/* every visible row has a cell of its own height, without gaps */
	NSArray *paths = [[table indexPathsForVisibleRows] sortedArrayUsingSelector:@selector(compare:)];
	CGFloat y = [[table cellForRowAtIndexPath:[paths firstObject]] frame].origin.y;
	if (y > [table contentOffset].y)
		return NO;
	for (NSIndexPath *path in paths) {
		CGRect frame = [[table cellForRowAtIndexPath:path] frame];
		if (frame.origin.y != y || frame.size.height != 40 + [path row] % 5 * 10)
			return NO;
		y += frame.size.height;
	}
	return y >= [table contentOffset].y + 400;
}

int main(void)
{
	@autoreleasepool {
		dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW | RTLD_GLOBAL);
		Rows *rows = [[Rows alloc] init];
		rows->count = 200;

		/* estimates */
		UITableView *table = newTable(rows, 30);
		CHECK([table numberOfSections] == 1 && [table numberOfRowsInSection:0] == 200, "count");
		CHECK(asked == 0, "asked %d", asked);
		CGRect rect = [table rectForRowAtIndexPath:row(152)];
		CHECK(rect.origin.y == 152 * 30 && rect.size.height == 60, "%g %g", rect.origin.y, rect.size.height);
		CHECK(asked == 1, "asked %d", asked);
		start();
		[table layoutIfNeeded];
		CHECK(asked > 0 && asked < 40 && highest < 20, "asked %d, up to %d", asked, highest);
		CHECK(tiled(table), "gaps");
		CHECK([table contentSize].height > 6000 && [table contentSize].height < 6400, "%g", [table contentSize].height);

		/* to the last row: heights near it, no cells */
		start();
		[table scrollToRowAtIndexPath:row(199) atScrollPosition:UITableViewScrollPositionBottom animated:NO];
		CHECK(cells == 0, "cells %d", cells);
		CHECK(asked > 0 && asked < 40 && lowest > 170, "asked %d from %d", asked, lowest);
		[table layoutIfNeeded];
		CHECK([table cellForRowAtIndexPath:row(199)] != nil && tiled(table), "last row");

		/* upwards: what was visible moves by the distance asked for, whatever the height of the row that appears */
		for (int i = 0; i < 6; i++) {
			NSIndexPath *first = [[table indexPathsForVisibleRows] firstObject];
			CGFloat before = place(table, [first row]);
			CGPoint offset = [table contentOffset];
			offset.y -= 63;
			[table setContentOffset:offset];
			[table layoutIfNeeded];
			CHECK(place(table, [first row]) == before + 63, "step %d: row %d from %g to %g", i, (int)[first row], before, place(table, [first row]));
			CHECK(tiled(table), "gaps in step %d", i);
		}

		/* an update and a reload keep the place, and ask only near the visible part */
		NSIndexPath *first = [[table indexPathsForVisibleRows] firstObject];
		CGFloat before = place(table, [first row]);
		start();
		[table beginUpdates];
		CHECK(asked == 0, "asked %d", asked);
		[table endUpdates];
		[table layoutIfNeeded];
		CHECK(asked > 0 && asked < 40, "asked %d", asked);
		CHECK(place(table, [first row]) == before && tiled(table), "update: %g, before %g", place(table, [first row]), before);
		start();
		[table reloadData];
		[table layoutIfNeeded];
		CHECK(asked > 0 && asked < 40, "asked %d", asked);
		CHECK(place(table, [first row]) == before && tiled(table), "reload: %g, before %g", place(table, [first row]), before);

		/* to the middle of the table */
		[table scrollToRowAtIndexPath:row(50) atScrollPosition:UITableViewScrollPositionTop animated:NO];
		[table layoutIfNeeded];
		CHECK(place(table, 50) == 0 && tiled(table), "top %g", place(table, 50));
		[table scrollToRowAtIndexPath:row(120) atScrollPosition:UITableViewScrollPositionMiddle animated:NO];
		[table layoutIfNeeded];
		CHECK(place(table, 120) == 180 && tiled(table), "middle %g", place(table, 120));

		/* rows inserted at the end */
		rows->count = 202;
		[table beginUpdates];
		[table insertRowsAtIndexPaths:@[ row(200), row(201) ] withRowAnimation:UITableViewRowAnimationNone];
		[table endUpdates];
		[table layoutIfNeeded];
		CHECK(place(table, 120) == 180 && tiled(table), "insert %g", place(table, 120));
		rows->count = 200;

		/* no estimates: every height at once, and exact places */
		table = newTable(rows, 0);
		rect = [table rectForRowAtIndexPath:row(150)];
		CHECK(rect.origin.y == 9000 && rect.size.height == 40, "%g %g", rect.origin.y, rect.size.height);
		CHECK(asked >= 200, "asked %d", asked);
		CHECK([table contentSize].height == 12000, "%g", [table contentSize].height);
		[table layoutIfNeeded];
		start();
		[table scrollToRowAtIndexPath:row(199) atScrollPosition:UITableViewScrollPositionBottom animated:NO];
		CHECK([table contentOffset].y == 11600, "%g", [table contentOffset].y);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
