/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/* The contents of table cells, collection cells and header views have a layout
 * pass of their own (a quirk): what macOS 26.7.3 (Mac Catalyst) measures again
 * after a change, and what stays in place.  Passes there too. */
#import <UIKit/UIKit.h>

static int measured[32], failures, rows;

#define CHECK(what, ok) do { BOOL good_ = (ok); printf("%s %s\n", good_ ? "ok  " : "FAIL", what); failures += !good_; } while (0)

@interface CountingLabel : UILabel
@end
@implementation CountingLabel
- (CGSize)intrinsicContentSize
{
	measured[self.tag]++;
	return [super intrinsicContentSize];
}
@end

typedef NS_ENUM(int, Change) { ChangeNothing, ChangeSize, ChangeConstant, ChangeCell };

/* Changes what its constraints read while it is laid out. */
@interface ChangingCell : UITableViewCell {
@public
	Change change;
	int laidOut;
	NSLayoutConstraint *leading;
	UILabel *label;
}
@end
@implementation ChangingCell
- (void)layoutSubviews
{
	laidOut++;
	[super layoutSubviews];
	if (change == ChangeSize)
		[label invalidateIntrinsicContentSize];
	else if (change == ChangeConstant)
		leading.constant += 1;
	else if (change == ChangeCell)
		[self setNeedsUpdateConstraints];
}
@end

static CountingLabel *addLabel(int tag, UIView *view, CGFloat top)
{
	CountingLabel *label = [[CountingLabel alloc] init];
	label.tag = tag;
	label.numberOfLines = 0;
	label.text = @"some words that wrap over more than one line in this width";
	label.translatesAutoresizingMaskIntoConstraints = NO;
	[view addSubview:label];
	[NSLayoutConstraint activateConstraints:@[
		[label.leadingAnchor constraintEqualToAnchor:view.leadingAnchor constant:10],
		[label.trailingAnchor constraintEqualToAnchor:view.trailingAnchor constant:-10],
		[label.topAnchor constraintEqualToAnchor:view.topAnchor constant:top],
		[label.bottomAnchor constraintLessThanOrEqualToAnchor:view.bottomAnchor],
	]];
	return label;
}

static void layOut(UIView *view)
{
	[view layoutIfNeeded];
	[view.layer layoutIfNeeded];
}

static void forget(void)
{
	memset(measured, 0, sizeof(measured));
}

/* Lays out and tells whether only the labels in the mask were measured. */
static BOOL measuresOnly(UIView *root, unsigned mask)
{
	forget();
	layOut(root);
	BOOL right = YES;
	for (int i = 1; i < 32; i++)
		if ((measured[i] > 0) != ((mask >> i) & 1)) {
			printf("     label %d measured %d times\n", i, measured[i]);
			right = NO;
		}
	return right;
}

@interface Source : NSObject <UITableViewDataSource, UICollectionViewDataSource>
@end
@implementation Source
- (NSInteger)tableView:(UITableView *)table numberOfRowsInSection:(NSInteger)section { return rows; }
- (UITableViewCell *)tableView:(UITableView *)table cellForRowAtIndexPath:(NSIndexPath *)path
{
	UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
	addLabel((int)path.row + 1, cell.contentView, 4);
	return cell;
}
- (NSInteger)collectionView:(UICollectionView *)view numberOfItemsInSection:(NSInteger)section { return rows; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)view cellForItemAtIndexPath:(NSIndexPath *)path
{
	UICollectionViewCell *cell = [view dequeueReusableCellWithReuseIdentifier:@"cell" forIndexPath:path];
	if (cell.contentView.subviews.count == 0)
		addLabel((int)path.item + 1, cell.contentView, 4);
	return cell;
}
@end

static UIView *newRoot(void)
{
	return [[UIView alloc] initWithFrame:CGRectMake(0, 0, 200, 1000)];
}

static UITableView *newTable(Source *source, int count)
{
	rows = count;
	UITableView *table = [[UITableView alloc] initWithFrame:CGRectMake(0, 0, 200, 800)];
	table.dataSource = source;
	table.estimatedRowHeight = 40;
	table.rowHeight = UITableViewAutomaticDimension;
	return table;
}

static CountingLabel *labelInRow(UITableView *table, NSInteger row)
{
	return [table cellForRowAtIndexPath:[NSIndexPath indexPathForRow:row inSection:0]].contentView.subviews.firstObject;
}

int main(void)
{
	@autoreleasepool {
		Source *source = [[Source alloc] init];

		/* A row costs the same however many there are. */
		UITableView *two = newTable(source, 2);
		forget();
		layOut(two);
		int first = measured[1];
		UITableView *eight = newTable(source, 8);
		forget();
		layOut(eight);
		BOOL same = first > 0;
		for (int i = 1; i <= 8; i++)
			same = same && measured[i] == first;
		if (!same)
			for (int i = 1; i <= 8; i++)
				printf("     row %d of 8 measured %d times, of 2: %d\n", i, measured[i], first);
		CHECK("the rows of a longer table are measured as often", same);

		UIView *root = newRoot();
		UITableView *table = newTable(source, 4);
		[root addSubview:table];
		addLabel(20, root, 810);
		layOut(root);
		CHECK("nothing changed", measuresOnly(root, 0));
		addLabel(21, root, 860);
		CHECK("a label added outside of the table", measuresOnly(root, 1u << 20 | 1u << 21));
		CountingLabel *label = labelInRow(table, 1);
		CGFloat before = label.frame.size.height;
		label.text = @"word";
		CHECK("another text in one row", measuresOnly(root, 1u << 2));
		CHECK("the label has the height of the new text", label.frame.size.height < before);
		((UILabel *)labelInRow(table, 1)).text = @"some words that wrap over more than one line in this width";
		layOut(root);
		addLabel(9, label.superview, 60);
		layOut(root);
		CHECK("a label added to a row is placed", [label.superview viewWithTag:9].frame.origin.y == 60 &&
		                                          [label.superview viewWithTag:9].frame.size.width == 180);
		((NSLayoutConstraint *)label.superview.constraints[2]).constant = 7;
		layOut(root);
		CHECK("a constant changed in a row", label.frame.origin.y == 7);
		[label.superview setLayoutMargins:UIEdgeInsetsMake(0, 30, 0, 0)];
		UIView *box = [[UIView alloc] init];
		box.translatesAutoresizingMaskIntoConstraints = NO;
		[label.superview addSubview:box];
		[NSLayoutConstraint activateConstraints:@[
			[box.leadingAnchor constraintEqualToAnchor:label.superview.layoutMarginsGuide.leadingAnchor],
			[box.topAnchor constraintEqualToAnchor:label.superview.topAnchor],
			[box.widthAnchor constraintEqualToConstant:5], [box.heightAnchor constraintEqualToConstant:5]]];
		layOut(root);
		CHECK("a view at the margin of a row", box.frame.origin.x == 30);
		[label.superview setLayoutMargins:UIEdgeInsetsMake(0, 50, 0, 0)];
		layOut(root);
		CHECK("and at its new margin", box.frame.origin.x == 50);
		table.frame = CGRectMake(0, 0, 150, 800);
		layOut(root);
		CHECK("a narrower table has narrower rows", label.frame.size.width == 130 && labelInRow(table, 3).frame.size.width == 130);

		/* A cell is not laid out for what its constraints read, neither from its -layoutSubviews nor from outside. */
		for (Change change = ChangeNothing; change <= ChangeCell; change++) {
			root = newRoot();
			ChangingCell *cell = [[ChangingCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
			cell->change = change;
			cell.frame = CGRectMake(0, 0, 200, 60);
			cell->label = [[UILabel alloc] init];
			cell->label.translatesAutoresizingMaskIntoConstraints = NO;
			[cell.contentView addSubview:cell->label];
			cell->leading = [cell->label.leadingAnchor constraintEqualToAnchor:cell.contentView.leadingAnchor constant:3];
			[NSLayoutConstraint activateConstraints:@[cell->leading, [cell->label.topAnchor constraintEqualToAnchor:cell.contentView.topAnchor]]];
			[root addSubview:cell];
			layOut(root);
			BOOL clean = cell->laidOut > 0 && ![cell.layer needsLayout] && ![root.layer needsLayout];
			cell->laidOut = 0;
			layOut(root);
			if (!clean || cell->laidOut != 0)
				printf("     change %d: %d more times\n", change, cell->laidOut);
			CHECK("a cell that changes its constraints is not laid out again for them", clean && cell->laidOut == 0);
			cell->leading.constant = 20;
			layOut(root);
			[cell->label invalidateIntrinsicContentSize];
			layOut(root);
			CHECK("a change from outside moves the label only", cell->laidOut == 0 && cell->label.frame.origin.x == 20);
			[cell setNeedsUpdateConstraints];
			layOut(root);
			CHECK("the cell's own constraints lay it out", cell->laidOut == 1);
			[cell setNeedsLayout];
			layOut(root);
			CHECK("and so does -setNeedsLayout", cell->laidOut == 2);
		}

		/* A constraint from outside. */
		root = newRoot();
		table = newTable(source, 3);
		[root addSubview:table];
		layOut(root);
		label = labelInRow(table, 1);
		UIView *mark = [[UIView alloc] init];
		mark.translatesAutoresizingMaskIntoConstraints = NO;
		[root addSubview:mark];
		NSArray *ties = @[[mark.topAnchor constraintEqualToAnchor:label.bottomAnchor],
		                  [mark.leadingAnchor constraintEqualToAnchor:label.leadingAnchor],
		                  [mark.widthAnchor constraintEqualToAnchor:label.widthAnchor],
		                  [mark.heightAnchor constraintEqualToConstant:5]];
		[NSLayoutConstraint activateConstraints:ties];
		CHECK("a view outside tied to a label in a row", measuresOnly(root, 1u << 2));
		CGRect inRoot = [label convertRect:label.bounds toView:root];
		CHECK("it is where the label ends", CGRectEqualToRect(mark.frame,
			CGRectMake(inRoot.origin.x, CGRectGetMaxY(inRoot), inRoot.size.width, 5)));
		addLabel(22, root, 900);
		CHECK("the tied row is measured with what is outside", measuresOnly(root, 1u << 2 | 1u << 22));
		/* Header views, cells without a table, and collection cells. */
		root = newRoot();
		UITableViewHeaderFooterView *header = [[UITableViewHeaderFooterView alloc] initWithReuseIdentifier:nil];
		header.frame = CGRectMake(0, 0, 200, 60);
		addLabel(5, header.contentView, 4);
		[root addSubview:header];
		UITableViewCell *loose = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
		loose.frame = CGRectMake(0, 100, 200, 60);
		addLabel(6, loose.contentView, 4);
		[root addSubview:loose];
		UIView *plain = [[UIView alloc] initWithFrame:CGRectMake(0, 200, 200, 60)];
		addLabel(7, plain, 4);
		[root addSubview:plain];
		layOut(root);
		addLabel(24, root, 300);
		CHECK("a header view and a cell are left alone, another view is not", measuresOnly(root, 1u << 7 | 1u << 24));

		rows = 4;
		UICollectionViewFlowLayout *flow = [[UICollectionViewFlowLayout alloc] init];
		flow.itemSize = CGSizeMake(180, 60);
		UICollectionView *collection = [[UICollectionView alloc] initWithFrame:CGRectMake(0, 0, 200, 800) collectionViewLayout:flow];
		[collection registerClass:[UICollectionViewCell class] forCellWithReuseIdentifier:@"cell"];
		collection.dataSource = source;
		root = newRoot();
		[root addSubview:collection];
		layOut(root);
		addLabel(25, root, 850);
		CHECK("collection cells are left alone", measuresOnly(root, 1u << 25));
		label = [collection cellForItemAtIndexPath:[NSIndexPath indexPathForItem:1 inSection:0]].contentView.subviews.firstObject;
		label.text = @"word";
		CHECK("another text in one item", measuresOnly(root, 1u << 2));
		CHECK("the labels of the items are placed", label.frame.origin.x == 10 && label.frame.size.width == 160);
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
