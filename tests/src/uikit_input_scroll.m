// Copyright (C) 2026 Lubos Dolezel
//
// Scrolling and row selection with the mouse wheel, mouse and keyboard of the window system, run by
// tests/uikit_input.sh. The expected behaviour was observed in Mac Catalyst apps on macOS 26.7.3.
#import "uikit_input_common.h"

@interface Rows : NSObject <UITableViewDataSource, UITableViewDelegate> {
@public
	NSMutableString *trace;
}
@end
@implementation Rows
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return 100; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	UITableViewCell *cell = [table dequeueReusableCellWithIdentifier:@"row"]
		?: [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"row"];
	cell.textLabel.text = @(path.row).stringValue;
	return cell;
}
- (void)scrollViewWillBeginDragging:(UIScrollView *)view { [trace appendString:@"begin "]; }
- (void)scrollViewDidScroll:(UIScrollView *)view { [trace appendFormat:@"scroll%s ", view.dragging ? "+" : ""]; }
- (void)scrollViewDidEndDragging:(UIScrollView *)view willDecelerate:(BOOL)decelerate { [trace appendString:@"end "]; }
- (void)tableView:(UITableView *)table didHighlightRowAtIndexPath:(NSIndexPath *)path { [trace appendFormat:@"highlight%ld ", (long)path.row]; }
- (void)tableView:(UITableView *)table didUnhighlightRowAtIndexPath:(NSIndexPath *)path { [trace appendFormat:@"unhighlight%ld ", (long)path.row]; }
- (void)tableView:(UITableView *)table didSelectRowAtIndexPath:(NSIndexPath *)path { [trace appendFormat:@"select%ld ", (long)path.row]; }
@end

static void runTest(void)
{
	__block UITableView *table;
	__block Rows *rows;
	M(rows = [Rows new];
	  rows->trace = [NSMutableString string];
	  table = [[UITableView alloc] initWithFrame:CGRectMake(20, 40, 300, 300) style:UITableViewStylePlain];
	  table.rowHeight = 44;
	  table.dataSource = rows;
	  table.delegate = rows;
	  [testWindow.rootViewController.view addSubview:table];);
	pause_(0.5);
	CGPoint middle = windowPoint(table, 100, 100);

	/* A notch of the wheel is a drag that begins and ends around the scroll. */
	M([rows->trace setString:@""];);
	wheel(middle, 1);
	__block CGFloat notch;
	M(notch = table.contentOffset.y;);
	CHECK(notch > 0);
	EXPECT(rows->trace, @"begin scroll+ end ");
	wheel(middle, -1);
	M(CHECK(table.contentOffset.y == 0););

	/* A row highlights while the button is down, and is selected when it is released. */
	CGPoint third = windowPoint(table, 100, 44 * 2 + 20);
	M([rows->trace setString:@""];);
	click(third, 1, @"-");
	EXPECT(rows->trace, @"highlight2 unhighlight2 select2 ");
	M([rows->trace setString:@""];);
	drag(windowPoint(table, 100, 44 * 4 + 20), third);
	EXPECT(rows->trace, @"highlight4 unhighlight4 ");
	M(CHECK(table.contentOffset.y == 0); CHECK(table.indexPathForSelectedRow.row == 2););

	/* Page keys, End and Home scroll the table without it being first responder. */
	key(@"-", @"Next", 109);
	pause_(1);
	M(CHECK(fabs(table.contentOffset.y - 240) < 1););
	key(@"-", @"Prior", 104);
	pause_(1);
	M(CHECK(table.contentOffset.y == 0););
	key(@"-", @"End", 107);
	pause_(1);
	M(CHECK(table.contentOffset.y == table.contentSize.height - table.bounds.size.height););
	key(@"-", @"Home", 102);
	pause_(1);
	M(CHECK(table.contentOffset.y == 0); [table removeFromSuperview];);

	__block UIScrollView *scroll;
	M(scroll = [[UIScrollView alloc] initWithFrame:CGRectMake(20, 40, 300, 300)];
	  scroll.contentSize = CGSizeMake(300, 2000);
	  [testWindow.rootViewController.view addSubview:scroll];);
	pause_(0.3);
	key(@"-", @"Next", 109);
	pause_(1);
	M(CHECK(fabs(scroll.contentOffset.y - 240) < 1););
	key(@"-", @"End", 107);
	pause_(1);
	M(CHECK(scroll.contentOffset.y == 1700););
	key(@"-", @"Home", 102);
	pause_(1);
	M(CHECK(scroll.contentOffset.y == 0););
}
