/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The heights of headers and footers in grouped tables, the margins of the rows of inset grouped ones, and when the
 * delegate is asked for a height.  All numbers are those of macOS 27.3 (Mac Catalyst, Mac and iPad idiom).
 */
#import <UIKit/UIKit.h>
#include <stdio.h>

static int failures;

@interface Source : NSObject <UITableViewDataSource>
@property int titled; /* a bit for each section with a header title */
@end
@implementation Source
- (NSInteger)numberOfSectionsInTableView:(UITableView *)table { return 3; }
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return 2; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}
- (NSString *)tableView:(UITableView *)table titleForHeaderInSection:(NSInteger)section
{
	return self.titled & 1 << section ? @"Head" : nil;
}
@end

@interface Heights : Source <UITableViewDelegate>
@end
@implementation Heights
- (CGFloat)tableView:(UITableView *)table heightForHeaderInSection:(NSInteger)section { return 20; }
- (CGFloat)tableView:(UITableView *)table heightForFooterInSection:(NSInteger)section { return 6; }
@end

@interface Views : Source <UITableViewDelegate>
@end
@implementation Views
- (UIView *)tableView:(UITableView *)table viewForHeaderInSection:(NSInteger)section { return nil; }
@end

@interface ViewsAndHeights : Views
@end
@implementation ViewsAndHeights
- (CGFloat)tableView:(UITableView *)table heightForHeaderInSection:(NSInteger)section { return 20; }
@end

@interface FootersAndHeights : Heights
@end
@implementation FootersAndHeights
- (UIView *)tableView:(UITableView *)table viewForFooterInSection:(NSInteger)section { return nil; }
@end

/* Estimates of 0: headers and footers that the delegate has heights and views for, but doesn't want */
static int heightsAsked;
@interface NoneEstimated : Source <UITableViewDelegate>
@end
@implementation NoneEstimated
- (CGFloat)tableView:(UITableView *)table estimatedHeightForHeaderInSection:(NSInteger)section { return 0; }
- (CGFloat)tableView:(UITableView *)table estimatedHeightForFooterInSection:(NSInteger)section { return 0; }
- (CGFloat)tableView:(UITableView *)table heightForHeaderInSection:(NSInteger)section { heightsAsked++; return 20; }
- (CGFloat)tableView:(UITableView *)table heightForFooterInSection:(NSInteger)section { heightsAsked++; return 6; }
- (UIView *)tableView:(UITableView *)table viewForHeaderInSection:(NSInteger)section { return nil; }
- (UIView *)tableView:(UITableView *)table viewForFooterInSection:(NSInteger)section { return nil; }
@end

@interface SomeEstimated : ViewsAndHeights
@end
@implementation SomeEstimated
- (CGFloat)tableView:(UITableView *)table estimatedHeightForHeaderInSection:(NSInteger)section { return 50; }
@end

/* On a display with one pixel a point 17.5 is 18. */
static CGFloat Pixels(CGFloat height)
{
	CGFloat scale = MAX(UIScreen.mainScreen.traitCollection.displayScale, 1);
	return ceil(height * scale) / scale;
}

static UITableView *Table(UIView *parent, Class cls, int titled, UITableViewStyle style)
{
	static NSMutableArray *kept;
	kept = kept ?: [NSMutableArray array];
	UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(20, 20, 480, 600) style:style];
	Source *source = [[cls alloc] init];
	[kept addObject:source];
	source.titled = titled;
	table.rowHeight = 42;
	table.dataSource = source;
	if ([source conformsToProtocol:@protocol(UITableViewDelegate)])
		table.delegate = (id<UITableViewDelegate>)source;
	[parent addSubview:table];
	return table;
}

/* first: the top of section 0's rows; header and footer: the heights in section 1 */
static void Check(const char *what, UITableView *table, CGFloat first, CGFloat header, CGFloat footer, CGFloat content)
{
	[table layoutIfNeeded];
	CGFloat top = CGRectGetMinY([table rectForRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:0]]);
	CGFloat h = [table rectForHeaderInSection:1].size.height, f = [table rectForFooterInSection:1].size.height;
	CGFloat size = table.contentSize.height;
	if (top != first || h != header || f != footer || size != content) {
		printf("FAIL %s: rows from %g (%g), header %g (%g), footer %g (%g), content %g (%g)\n", what,
		       top, first, h, header, f, footer, size, content);
		failures++;
	}
	[table removeFromSuperview];
}

int main(void)
{
	@autoreleasepool {
		UIViewController *controller = [[UIViewController alloc] init];
		UIWindow *window = nil;
		UIView *parent = controller.view;
		parent.frame = CGRectMake(0, 0, 640, 700);
		/* An automatic header without a title */
		CGFloat foot = Pixels(17.5);
		CGFloat head = UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomMac ? 24 : foot;
		UITableViewStyle grouped = UITableViewStyleGrouped;

		Check("nothing", Table(parent, Source.class, 0, grouped), 35, head, foot, 35 + 3 * (84 + foot) + 2 * head + 20);
		Check("heights only", Table(parent, Heights.class, 0, grouped), 35, head, foot, 35 + 3 * (84 + foot) + 2 * head + 20);
		Check("header views", Table(parent, Views.class, 0, grouped), head, head, foot, 3 * (84 + foot + head) + 20);
		Check("header views and heights", Table(parent, ViewsAndHeights.class, 0, grouped), 20, 20, foot, 3 * (104 + foot) + 20);
		Check("footer views and heights", Table(parent, FootersAndHeights.class, 0, grouped), 35, head, 6, 35 + 270 + 2 * head + 20);
		Check("title and heights", Table(parent, Heights.class, 2, grouped), 35, 20, foot, 35 + 3 * (84 + foot) + 20 + head + 20);

		UITableView *table = Table(parent, Source.class, 0, grouped);
		table.sectionHeaderHeight = 11;
		table.sectionFooterHeight = 7;
		Check("the table's heights", table, 35, 11, 7, 350);
		table = Table(parent, Heights.class, 0, grouped);
		table.sectionHeaderHeight = 11;
		table.sectionFooterHeight = 7;
		Check("heights and the table's heights", table, 20, 20, 6, 350);
		table = Table(parent, Heights.class, 0, grouped);
		table.estimatedSectionHeaderHeight = table.estimatedSectionFooterHeight = 0;
		Check("heights without estimates", table, 20, 20, 6, 350);
		table = Table(parent, Views.class, 0, grouped);
		table.estimatedSectionHeaderHeight = table.estimatedSectionFooterHeight = 0;
		Check("no header view and no estimate", table, 35, head, foot, 35 + 3 * (84 + foot) + 2 * head + 20);
		table = Table(parent, Source.class, 0, grouped);
		table.tableHeaderView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 480, 30)];
		Check("a table header", table, 30, head, foot, 30 + 3 * (84 + foot) + 2 * head + 20);

		/* A quirk: an estimate of exactly 0 does away with the delegate's other answers. */
		Check("estimates of 0", Table(parent, NoneEstimated.class, 0, grouped), 35, head, foot, 35 + 3 * (84 + foot) + 2 * head + 20);
		table = Table(parent, NoneEstimated.class, 0, grouped);
		table.tableHeaderView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 480, 1)];
		Check("estimates of 0 and a table header", table, 1, head, foot, 1 + 3 * (84 + foot) + 2 * head + 20);
		if (heightsAsked != 0) {
			printf("FAIL estimates of 0: asked for %d heights\n", heightsAsked);
			failures++;
		}
		Check("estimates of 50", Table(parent, SomeEstimated.class, 0, grouped), 20, 20, foot, 3 * (104 + foot) + 20);

		/* Rows keep clear of the margins, and those are at least the view controller's. */
		table = Table(parent, Source.class, 0, UITableViewStyleInsetGrouped);
		table.layoutMargins = UIEdgeInsetsMake(0, 40, 0, 30);
		NSIndexPath *row = [NSIndexPath indexPathForRow:0 inSection:0];
		CGRect rect = [table rectForRowAtIndexPath:row];
		if (rect.origin.x != 40 || rect.size.width != 410 || table.separatorInset.left != 20) {
			printf("FAIL own margins: x %g width %g\n", rect.origin.x, rect.size.width);
			failures++;
		}
		[table removeFromSuperview];

		/* A window needs an application on macOS, where this ran from a bundle; there the rest was read in one. */
		if ([NSBundle mainBundle].bundleIdentifier != nil)
			goto searchBars;
		window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 640, 700)];
		window.rootViewController = controller;
		window.hidden = NO;
		[parent addSubview:table];
		[table layoutIfNeeded];
		if (!CGRectEqualToRect([table cellForRowAtIndexPath:row].frame, rect)) {
			printf("FAIL the cell isn't at its row's place\n");
			failures++;
		}
		table.layoutMargins = UIEdgeInsetsZero;
		for (int i = 0; i < 2; i++) {
			table.frame = i ? CGRectMake(5, 0, 300, 400) : CGRectMake(0, 0, parent.bounds.size.width, 400);
			UIEdgeInsets margins = table.layoutMargins;
			if (margins.left != (i ? 15 : 20) || margins.right != (i ? 0 : 20)) {
				printf("FAIL margins %d: %g, %g\n", i, margins.left, margins.right);
				failures++;
			}
		}
		[table removeFromSuperview];

	searchBars:
		if (![[[UISearchController alloc] initWithSearchResultsController:nil].searchBar.placeholder isEqual:@"Search"]
		    || [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 300, 56)].placeholder != nil) {
			printf("FAIL search bar placeholders\n");
			failures++;
		}
	}
	printf(failures ? "%d failures\n" : "PASS\n", failures);
	return failures != 0;
}
