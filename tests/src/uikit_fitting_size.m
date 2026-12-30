/* Copyright (C) 2026 Lubos Dolezel
 *
 * -systemLayoutSizeFittingSize: of views with and without constraints.  The
 * expectations hold on macOS 26.7.3 (Mac Catalyst).  No display needed. */
#import <UIKit/UIKit.h>
#include <stdio.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static CGSize fit(UIView *view)
{
	return [view systemLayoutSizeFittingSize:CGSizeMake(400, 0)
	           withHorizontalFittingPriority:UILayoutPriorityRequired
	                 verticalFittingPriority:UILayoutPriorityFittingSizeLevel];
}

int main(void)
{
	@autoreleasepool {
		/* With no constraints a view keeps its size. */
		UIView *view = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 300, 70)];
		CHECK(CGSizeEqualToSize(fit(view), CGSizeMake(300, 70)));
		[view addSubview:[[UILabel alloc] initWithFrame:CGRectMake(0, 0, 20, 20)]];
		CHECK(CGSizeEqualToSize(fit(view), CGSizeMake(300, 70)));
		CHECK(CGSizeEqualToSize([view systemLayoutSizeFittingSize:UILayoutFittingCompressedSize],
					CGSizeMake(300, 70)));

		UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault
							       reuseIdentifier:nil];
		cell.frame = CGRectMake(0, 0, 400, 90);
		[cell layoutIfNeeded];
		CHECK(fit(cell.contentView).height == 90);

		/* One constraint and the constraints alone decide. */
		[view.heightAnchor constraintEqualToConstant:20].active = YES;
		CHECK(fit(view).height == 20);

		/* A cell takes its height from the constraints in its content view, and
		 * adds its separator; frame and row height do not count. */
		CHECK(fit(cell).height == 44);
		UIView *box = [UIView new];
		box.translatesAutoresizingMaskIntoConstraints = NO;
		[cell.contentView addSubview:box];
		[NSLayoutConstraint activateConstraints:@[
			[box.topAnchor constraintEqualToAnchor:cell.contentView.topAnchor],
			[box.bottomAnchor constraintEqualToAnchor:cell.contentView.bottomAnchor],
			[box.leadingAnchor constraintEqualToAnchor:cell.contentView.leadingAnchor],
			[box.heightAnchor constraintEqualToConstant:70],
		]];
		CGFloat scale = UIScreen.mainScreen.scale;
		CHECK(fit(cell).height == 70 + 1 / scale);

		UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 400, 600)];
		[table addSubview:cell];
		CHECK(fit(cell).height == 70 + 1 / scale);
	}
	puts("PASS");
	return 0;
}
