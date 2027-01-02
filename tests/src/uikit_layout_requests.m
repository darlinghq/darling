// SPDX-License-Identifier: MIT
// Copyright (C) 2026 Lubos Dolezel
//
// Which calls on a table ask for a layout pass: none does that leaves things as they are, and a pass of the table does not
// lay out its cells again. Checked on macOS 26.7.3 (Mac Catalyst, black-box).

#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures, tablePasses, cellPasses;

@interface Table : UITableView
@end
@implementation Table
- (void)layoutSubviews
{
	[super layoutSubviews];
	tablePasses++;
}
@end

@interface Cell : UITableViewCell
@end
@implementation Cell
- (void)layoutSubviews
{
	[super layoutSubviews];
	cellPasses++;
}
@end

@interface Source : NSObject <UITableViewDataSource>
@end
@implementation Source
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section
{
	return 4;
}
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [[Cell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"cell"];
}
@end

static void settle(UIView *root)
{
	for (int i = 0; i < 3; i++)
		[root layoutIfNeeded];
}

static void check(int line, UIView *root, int table, int cells, void (^call)(void))
{
	settle(root);
	tablePasses = cellPasses = 0;
	call();
	settle(root);
	if (tablePasses != table || cellPasses != cells) {
		printf("FAIL line %d: %d table passes and %d cell passes, expected %d and %d\n", line, tablePasses, cellPasses,
		       table, cells);
		failures++;
	}
}
#define CHECK(table, cells, ...) check(__LINE__, root, table, cells, ^{ __VA_ARGS__; })

int main(void)
{
	@autoreleasepool {
		UIView *root = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 400)];
		Table *table = [[Table alloc] initWithFrame:[root bounds] style:UITableViewStylePlain];
		Source *source = [[Source alloc] init];
		[table setDataSource:source];
		[root addSubview:table];
		UIView *background = [[UIView alloc] init];

		CHECK(0, 0, (void)0);
		CHECK(1, 0, [table setNeedsLayout]);
		CHECK(1, 0, [table setBackgroundView:background]);
		CHECK(0, 0, [table setBackgroundView:background]);
		CHECK(1, 0, [table setBackgroundView:nil]);
		CHECK(0, 0, [table setBackgroundView:nil]);
		CHECK(0, 0, [table setSeparatorColor:[table separatorColor]]);
		CHECK(0, 0, [table setSeparatorStyle:[table separatorStyle]]);
		CHECK(0, 0, [table setContentInset:[table contentInset]]);
		CHECK(0, 0, [table setFrame:[table frame]]);

		Cell *cell = (Cell *)[table cellForRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0]];
		CHECK(0, 1, [cell setNeedsLayout]);
		CHECK(0, 1, [cell setBackgroundView:[[UIView alloc] init]]);
		CHECK(0, 0, [cell setBackgroundView:[cell backgroundView]]);
		CHECK(0, 0, [cell setSelectedBackgroundView:[[UIView alloc] init]]);
		CHECK(0, 0, [cell setSelectedBackgroundView:[cell selectedBackgroundView]]);

		CHECK(0, 0, [table bringSubviewToFront:[[table subviews] lastObject]]);
		CHECK(0, 0, [table sendSubviewToBack:[[table subviews] firstObject]]);
		CHECK(0, 0, [table insertSubview:[[table subviews] firstObject] atIndex:0]);
	}
	if (!failures)
		printf("PASS\n");
	return failures;
}
