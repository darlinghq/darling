/* Copyright (C) 2026 Lubos Dolezel
 *
 * The protocol methods UIKit's controllers and views implement, so that a
 * subclass can call super.  The expectations hold on macOS 26.7.3 (Mac
 * Catalyst).  No display needed. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

@interface Table : UITableViewController
@end
@implementation Table
- (CGFloat)tableView:(UITableView *)table heightForHeaderInSection:(NSInteger)section
{
	return [super tableView:table heightForHeaderInSection:section];
}
- (UIView *)tableView:(UITableView *)table viewForHeaderInSection:(NSInteger)section
{
	return [super tableView:table viewForHeaderInSection:section];
}
@end

int main(void)
{
	@autoreleasepool {
		UITableViewController *plain = [[UITableViewController alloc] initWithStyle:UITableViewStylePlain];
		UITableView *table = plain.tableView;
		SEL hidden[] = {
			@selector(tableView:heightForRowAtIndexPath:), @selector(tableView:heightForHeaderInSection:),
			@selector(tableView:heightForFooterInSection:), @selector(tableView:viewForHeaderInSection:),
			@selector(tableView:viewForFooterInSection:), @selector(tableView:titleForHeaderInSection:),
			@selector(tableView:titleForFooterInSection:), @selector(tableView:indentationLevelForRowAtIndexPath:),
		};
		for (int i = 0; i < 8; i++)
			CHECK(![plain respondsToSelector:hidden[i]] && [UITableViewController instancesRespondToSelector:hidden[i]]);
		CHECK([plain respondsToSelector:@selector(tableView:willBeginEditingRowAtIndexPath:)]);
		table.sectionHeaderHeight = 33;
		CHECK([plain tableView:table heightForHeaderInSection:0] == 0);
		CHECK([plain tableView:table heightForFooterInSection:0] == 0);
		CHECK([plain tableView:table viewForHeaderInSection:0] == nil);
		CHECK([plain tableView:table viewForFooterInSection:0] == nil);
		CHECK([plain tableView:table titleForHeaderInSection:0] == nil);
		CHECK([plain tableView:table indentationLevelForRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0]] == 0);

		Table *sub = [[Table alloc] initWithStyle:UITableViewStylePlain];
		CHECK([sub respondsToSelector:@selector(tableView:viewForHeaderInSection:)]);
		CHECK(![sub respondsToSelector:@selector(tableView:viewForFooterInSection:)]);
		sub.tableView.frame = CGRectMake(0, 0, 300, 400);
		[sub.tableView reloadData];
		[sub.tableView layoutIfNeeded];
		CHECK(CGRectGetHeight([sub.tableView rectForHeaderInSection:0]) == 0);

		UICollectionViewController *grid = [[UICollectionViewController alloc]
			initWithCollectionViewLayout:[[UICollectionViewFlowLayout alloc] init]];
		UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] init];
		id<UIGestureRecognizerDelegate> delegate = (id)grid;
		CHECK([delegate gestureRecognizerShouldBegin:tap]);
		CHECK(![delegate gestureRecognizer:tap shouldRequireFailureOfGestureRecognizer:tap]);

		UINavigationController *navigation = [[UINavigationController alloc] init];
		CHECK([(id<UINavigationBarDelegate>)navigation navigationBar:navigation.navigationBar
							shouldPushItem:[[UINavigationItem alloc] init]]);

		UITableViewCell *cell = [[UITableViewCell alloc] init];
		CHECK([cell respondsToSelector:@selector(copy:)]);
		CHECK(![cell canPerformAction:@selector(copy:) withSender:nil]);

		for (id text in @[ [[UITextField alloc] init], [[UITextView alloc] init] ]) {
			UITextRange *range = [text textRangeFromPosition:[text beginningOfDocument]
							      toPosition:[text endOfDocument]];
			CHECK([text editMenuForTextRange:range suggestedActions:@[]] == nil);
			CHECK([text pasteDelegate] == nil && [text textDragOptions] == 0);
		}
	}
	puts("PASS");
	return 0;
}
