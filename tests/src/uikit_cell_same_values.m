/*
 * Setting a property of a view or a table cell to the value it already has asks for no new layout, neither outside nor
 * inside the view's own layoutSubviews, and -layoutMarginsDidChange isn't called; a new value asks for one. The same
 * results on macOS 26.7.3 (Catalyst). Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <UIKit/UIKit.h>

static int passes, marginCalls, failures;
static void (^inside)(id);

@interface TestCell : UITableViewCell
@end
@implementation TestCell
- (void)layoutSubviews
{
	[super layoutSubviews];
	if (++passes < 20 && inside)
		inside(self);
}
- (void)layoutMarginsDidChange
{
	[super layoutMarginsDidChange];
	marginCalls++;
}
@end

@interface Source : NSObject <UITableViewDataSource>
@end
@implementation Source
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section
{
	return 3;
}
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	TestCell *cell = [[TestCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
	cell.textLabel.text = @"x";
	return cell;
}
@end

static UITableView *table;
static TestCell *cell;

static void settle(void)
{
	for (int i = 0; i < 3; i++)
	{
		[table layoutIfNeeded];
		[table.layer layoutIfNeeded];
	}
}

static void check(int got, int want, const char *name, const char *what)
{
	if (got != want)
	{
		failures++;
		printf("FAIL: %s: %s %d, want %d\n", name, what, got, want);
	}
}

static void same(const char *name, void (^set)(TestCell *))
{
	inside = nil;
	set(cell);
	settle();
	passes = marginCalls = 0;
	set(cell);
	check(marginCalls, 0, name, "layoutMarginsDidChange calls");
	settle();
	check(passes, 0, name, "layouts for the same value");
	inside = set;
	passes = 0;
	[cell setNeedsLayout];
	settle();
	inside = nil;
	check(passes, 1, name, "layouts with the setter inside");
	settle();
}

static void changed(const char *name, void (^set)(TestCell *))
{
	inside = nil;
	settle();
	passes = 0;
	set(cell);
	check(cell.layer.needsLayout, 1, name, "marked for the new value");
	settle();
	check(passes > 0, 1, name, "laid out for the new value");
}

int main(void)
{
	@autoreleasepool
	{
		Source *source = [Source new];
		table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 320, 400) style:UITableViewStylePlain];
		table.dataSource = source;
		[table reloadData];
		settle();
		cell = (TestCell *) [table cellForRowAtIndexPath:[NSIndexPath indexPathForRow:1 inSection:0]];
		if (cell == nil)
		{
			printf("FAIL: no cell\n");
			return 1;
		}
		same("separatorInset", ^(TestCell *c) { c.separatorInset = UIEdgeInsetsMake(0, 20, 0, 5); });
		same("preservesSuperviewLayoutMargins", ^(TestCell *c) { c.preservesSuperviewLayoutMargins = NO; });
		same("layoutMargins", ^(TestCell *c) { c.layoutMargins = UIEdgeInsetsMake(1, 2, 3, 4); });
		same("directionalLayoutMargins", ^(TestCell *c) { c.directionalLayoutMargins = NSDirectionalEdgeInsetsMake(1, 2, 3, 4); });
		same("selectionStyle", ^(TestCell *c) { c.selectionStyle = UITableViewCellSelectionStyleNone; });
		same("accessoryType", ^(TestCell *c) { c.accessoryType = UITableViewCellAccessoryDisclosureIndicator; });
		same("accessoryView nil", ^(TestCell *c) { c.accessoryView = nil; });
		same("editing", ^(TestCell *c) { c.editing = NO; });
		same("indentationLevel", ^(TestCell *c) { c.indentationLevel = 1; });
		same("indentationWidth", ^(TestCell *c) { c.indentationWidth = 12; });
		changed("separatorInset", ^(TestCell *c) { c.separatorInset = UIEdgeInsetsMake(0, 33, 0, 0); });
		changed("layoutMargins", ^(TestCell *c) { c.layoutMargins = UIEdgeInsetsMake(5, 6, 7, 8); });
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
