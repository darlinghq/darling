/*
 * The index at the right edge of a table, headings that are as high as their content, and the cancel button of a search bar.
 * The same results on macOS 26.7.3 (Catalyst, Pad idiom). Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#import <UIKit/UIKit.h>

static int failures;

#define CHECK(condition) \
	do { if (!(condition)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #condition); } } while (0)

@interface Source : NSObject <UITableViewDataSource, UITableViewDelegate> {
@public
	NSInteger titles;
	BOOL empty;
	CGFloat margin;
}
@end

@implementation Source
- (NSInteger)numberOfSectionsInTableView:(UITableView *)table { return 3; }
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return 2; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}
- (NSArray *)sectionIndexTitlesForTableView:(UITableView *)table
{
	NSMutableArray *all = [NSMutableArray array];
	for (int i = 0; i < titles; i++)
		[all addObject:[NSString stringWithFormat:@"%c", 'A' + i]];
	return all;
}
- (UIView *)tableView:(UITableView *)table viewForHeaderInSection:(NSInteger)section
{
	UITableViewHeaderFooterView *header = [[UITableViewHeaderFooterView alloc] initWithReuseIdentifier:nil];
	if (empty)
		return header;
	UIView *box = [[UIView alloc] init], *content = header.contentView;
	box.translatesAutoresizingMaskIntoConstraints = NO;
	[content addSubview:box];
	[NSLayoutConstraint activateConstraints:@[
		[box.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
		[box.heightAnchor constraintEqualToConstant:section == 1 ? 35 : 16],
		[box.topAnchor constraintEqualToAnchor:content.topAnchor constant:margin],
		[box.bottomAnchor constraintEqualToAnchor:content.bottomAnchor constant:-margin],
	]];
	return header;
}
@end

static UITableView *table(Source *source, CGFloat height, UIEdgeInsets insets)
{
	UITableView *view = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 480, height)];
	view.contentInset = insets;
	view.dataSource = source;
	view.delegate = source;
	[view reloadData];
	[view layoutIfNeeded];
	return view;
}

static UIView *indexOf(UITableView *view)
{
	for (UIView *each in view.subviews)
		if ([NSStringFromClass([each class]) containsString:@"Index"])
			return each;
	return nil;
}

/* The number of separate marks from top to bottom in what the index draws. */
static int marks(UIView *view, CGFloat *first, CGFloat *last)
{
	[view layoutIfNeeded];
	int width = view.bounds.size.width, height = view.bounds.size.height, count = 0;
	NSMutableData *pixels = [NSMutableData dataWithLength:width * height * 4];
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels.mutableBytes, width, height, 8, width * 4, space,
	                                             kCGImageAlphaPremultipliedLast);
	CGContextTranslateCTM(context, 0, height);
	CGContextScaleCTM(context, 1, -1);
	[view.layer renderInContext:context];
	const uint8_t *bytes = pixels.bytes;
	BOOL inside = NO;
	*first = *last = -1;
	for (int y = 0; y < height; y++) {
		BOOL any = NO;
		for (int x = 0; x < width; x++)
			any |= bytes[(y * width + x) * 4 + 3] > 40;
		if (any && *first < 0)
			*first = y;
		if (any)
			*last = y;
		count += any && !inside;
		inside = any;
	}
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return count;
}

int main(void)
{
	@autoreleasepool {
		/* titles, height of the table, marks on macOS and where they begin and end there */
		static const struct { int titles, height, marks, first, last; } cases[] = {
			{ 26, 1000, 26, 196, 805 }, { 26, 640, 26, 16, 625 }, { 26, 620, 25, 30, 590 }, { 26, 560, 23, 23, 538 },
			{ 26, 500, 21, 16, 484 }, { 26, 400, 15, 35, 365 }, { 26, 300, 11, 31, 269 }, { 26, 200, 7, 27, 173 },
			{ 26, 100, 3, 23, 77 }, { 10, 240, 10, 8, 232 }, { 10, 230, 9, 19, 211 }, { 10, 120, 5, 10, 110 },
			{ 5, 120, 5, 8, 112 }, { 5, 110, 3, 28, 82 },
		};
		Source *source = [[Source alloc] init];
		source->margin = 8;
		for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
			source->titles = cases[i].titles;
			UITableView *view = table(source, cases[i].height, UIEdgeInsetsZero);
			UIView *index = indexOf(view);
			CGFloat first, last;
			int count = marks(index, &first, &last);
			if (count != cases[i].marks || fabs(first - cases[i].first) > 3 || fabs(last + 1 - cases[i].last) > 3
			    || !CGRectEqualToRect(index.frame, CGRectMake(465, 0, 15, cases[i].height))) {
				failures++;
				printf("FAIL: %d titles at %d: %d marks from %g to %g in %s\n", cases[i].titles, cases[i].height, count,
				       first, last + 1, NSStringFromCGRect(index.frame).UTF8String);
			}
		}
		source->titles = 26;
		CHECK(indexOf(table(source, 640, UIEdgeInsetsMake(100, 0, 50, 0))).bounds.size.height == 490);

		UITableView *view = table(source, 640, UIEdgeInsetsZero);
		CHECK([view rectForHeaderInSection:0].size.height == 32);
		CHECK([view rectForHeaderInSection:1].size.height == 51);
		CHECK([view rectForHeaderInSection:2].size.height == 32);
		CHECK([view headerViewForSection:1].bounds.size.height == 51);
		CGFloat top = [view rectForRowAtIndexPath:[NSIndexPath indexPathForRow:0 inSection:1]].origin.y;
		CHECK(top == CGRectGetMaxY([view rectForHeaderInSection:1]));
		[view reloadData];
		[view layoutIfNeeded];
		CHECK([view rectForHeaderInSection:1].size.height == 51);
		source->margin = 0;
		CHECK([table(source, 640, UIEdgeInsetsZero) rectForHeaderInSection:1].size.height == 35);
		source->empty = YES;
		CHECK([table(source, 640, UIEdgeInsetsZero) rectForHeaderInSection:1].size.height == 28);

		UISearchBar *bar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, 480, 44)];
		bar.showsCancelButton = YES;
		[bar layoutIfNeeded];
		UITextField *field = bar.searchTextField;
		CHECK(bar.showsCancelButton);
		CHECK(CGRectEqualToRect([field convertRect:field.bounds toView:bar], CGRectMake(8, 0, 464, 36)));
	}
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
