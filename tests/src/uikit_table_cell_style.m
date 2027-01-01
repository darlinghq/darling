// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test: a table view cell answers the key "tableViewStyle" with the style of the table that last showed it as a row,
// and plain before that and as an ordinary subview of a table. For "currentStateMask" it gives the state it is in, which is the
// old one until the transition is done. Observed on macOS 26.7.3 (Mac Catalyst).
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;
static void expect(const char *what, UITableViewCell *cell, NSInteger style)
{
	id value = nil;
	@try {
		value = [cell valueForKey:@"tableViewStyle"];
	} @catch (NSException *exception) {
	}
	if (cell == nil || ![value isEqual:@(style)]) {
		printf("FAIL %s: %s, expected %d\n", what, [[value description] UTF8String], (int)style);
		failures++;
	}
}

@interface StateCell : UITableViewCell
@end
@implementation StateCell
- (void)willTransitionToState:(UITableViewCellStateMask)state
{
	if ([[self valueForKey:@"currentStateMask"] unsignedIntegerValue] == state)
		failures++, printf("FAIL state before the transition to %d\n", (int)state);
	[super willTransitionToState:state];
}
- (void)didTransitionToState:(UITableViewCellStateMask)state
{
	if ([[self valueForKey:@"currentStateMask"] unsignedIntegerValue] != state)
		failures++, printf("FAIL state after the transition to %d\n", (int)state);
	[super didTransitionToState:state];
}
@end

@interface Rows : NSObject <UITableViewDataSource>
@property (nonatomic, strong) UITableViewCell *cell;
@end
@implementation Rows
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section
{
	return 1;
}
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	self.cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
	return self.cell;
}
@end

int main(void)
{
	@autoreleasepool {
		for (NSInteger style = 0; style < 3; style++) {
			UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 200, 200) style:(UITableViewStyle)style];
			UITableViewCell *other = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
			Rows *rows = [Rows new];
			expect("no table", other, 0);
			table.dataSource = rows;
			[table reloadData];
			[table layoutIfNeeded];
			expect("row", rows.cell, style);
			[table addSubview:other];
			expect("subview", other, 0);
			[rows.cell removeFromSuperview];
			expect("removed row", rows.cell, style);
		}
		UITableViewCell *cell = [[StateCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
		for (int editing = 1; editing >= 0; editing--) {
			[cell setEditing:editing animated:NO];
			if (![[cell valueForKey:@"currentStateMask"] isEqual:@(editing)])
				failures++, printf("FAIL state while editing is %d\n", editing);
		}
		if (!failures)
			printf("PASS\n");
	}
	return failures;
}
