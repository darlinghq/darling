// Copyright (C) 2026 Lubos Dolezel
//
// Selection and highlighting in collection and table views with the mouse and the keyboard of the window system,
// run by tests/uikit_input.sh. The expected call orders were observed with a Mac Catalyst app on macOS 26.7.3.
#import "uikit_input_common.h"

static NSMutableString *trace;
static void note(NSString *format, NSInteger item) { [trace appendFormat:format, (long)item]; [trace appendString:@" "]; }

@interface Cell : UICollectionViewCell
@end
@implementation Cell
- (void)setHighlighted:(BOOL)highlighted
{
	if (highlighted != self.highlighted)
		note(highlighted ? @"hl%ld" : @"unhl%ld", self.tag);
	[super setHighlighted:highlighted];
}
@end

@interface Source : NSObject <UICollectionViewDataSource, UICollectionViewDelegate, UITableViewDataSource, UITableViewDelegate>
@end
@implementation Source
- (NSInteger)collectionView:(UICollectionView *)view numberOfItemsInSection:(NSInteger)section { return 40; }
- (UICollectionViewCell *)collectionView:(UICollectionView *)view cellForItemAtIndexPath:(NSIndexPath *)path
{
	Cell *cell = [view dequeueReusableCellWithReuseIdentifier:@"c" forIndexPath:path];
	cell.tag = path.item;
	cell.backgroundColor = UIColor.lightGrayColor;
	return cell;
}
- (BOOL)collectionView:(UICollectionView *)view shouldSelectItemAtIndexPath:(NSIndexPath *)path { note(@"should%ld", path.item); return YES; }
- (BOOL)collectionView:(UICollectionView *)view shouldDeselectItemAtIndexPath:(NSIndexPath *)path { note(@"shouldDe%ld", path.item); return YES; }
- (void)collectionView:(UICollectionView *)view didSelectItemAtIndexPath:(NSIndexPath *)path { note(@"did%ld", path.item); }
- (void)collectionView:(UICollectionView *)view didDeselectItemAtIndexPath:(NSIndexPath *)path { note(@"didDe%ld", path.item); }
- (void)collectionView:(UICollectionView *)view performPrimaryActionForItemAtIndexPath:(NSIndexPath *)path { note(@"primary%ld", path.item); }
- (NSInteger)tableView:(UITableView *)view numberOfRowsInSection:(NSInteger)section { return 20; }
- (UITableViewCell *)tableView:(UITableView *)view cellForRowAtIndexPath:(NSIndexPath *)path
{
	return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
}
- (void)tableView:(UITableView *)view didSelectRowAtIndexPath:(NSIndexPath *)path { note(@"did%ld", path.row); }
- (void)tableView:(UITableView *)view didDeselectRowAtIndexPath:(NSIndexPath *)path { note(@"didDe%ld", path.row); }
- (void)tableView:(UITableView *)view performPrimaryActionForRowAtIndexPath:(NSIndexPath *)path { note(@"primary%ld", path.row); }
@end

static UICollectionView *collection;
static UITableView *table;

static NSString *taken(void)
{
	NSString *result = [trace stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
	[trace setString:@""];
	return result;
}

static NSString *selected(NSArray<NSIndexPath *> *paths)
{
	return [[[paths valueForKey:@"item"] sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@","];
}

#define SELECTED selected(collection.indexPathsForSelectedItems)
#define ROWS [[[table.indexPathsForSelectedRows valueForKey:@"row"] sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:@","]
#define FOCUSED [NSString stringWithFormat:@"%ld", (long)[(UIView *)[UIFocusSystem focusSystemForEnvironment:testWindow].focusedItem tag]]
#define SPACE(m) key(m, @"space", 57)
#define RETURN(m) key(m, @"Return", 28)

static CGPoint item(NSInteger index)
{
	__block CGRect frame;
	M(frame = [collection layoutAttributesForItemAtIndexPath:[NSIndexPath indexPathForItem:index inSection:0]].frame;);
	return windowPoint(collection, CGRectGetMidX(frame), CGRectGetMidY(frame));
}

static CGPoint row(NSInteger index)
{
	__block CGRect frame;
	M(frame = [table rectForRowAtIndexPath:[NSIndexPath indexPathForRow:index inSection:0]];);
	return windowPoint(table, 100, CGRectGetMidY(frame));
}

static void show(Source *source, BOOL multiple, BOOL follows)
{
	M([collection removeFromSuperview];
	  UICollectionViewFlowLayout *layout = [UICollectionViewFlowLayout new];
	  layout.itemSize = CGSizeMake(60, 60);
	  collection = [[UICollectionView alloc] initWithFrame:CGRectMake(20, 40, 270, 270) collectionViewLayout:layout];
	  [collection registerClass:Cell.class forCellWithReuseIdentifier:@"c"];
	  collection.dataSource = source;
	  collection.delegate = source;
	  collection.allowsMultipleSelection = multiple;
	  collection.selectionFollowsFocus = follows;
	  [testWindow.rootViewController.view addSubview:collection];
	  [collection layoutIfNeeded];);
	pause_(0.5);
	M([trace setString:@""];);
}

static void runTest(void)
{
	__block Source *source;
	M(trace = [NSMutableString string]; source = [Source new];);

	show(source, NO, NO);
	click(item(1), 1, @"-");
	EXPECT(taken(), @"hl1 unhl1 should1 did1 primary1");
	EXPECT(SELECTED, @"1");
	click(item(2), 1, @"-");
	EXPECT(taken(), @"hl2 unhl2 should2 didDe1 did2 primary2");
	/* The selected item is deselected and selected again. */
	click(item(2), 1, @"-");
	EXPECT(taken(), @"hl2 unhl2 should2 didDe2 did2 primary2");
	click(item(5), 1, @"super");
	EXPECT(SELECTED, @"5");
	M([trace setString:@""];);
	drag(item(1), item(9));
	EXPECT(taken(), @"hl1 unhl1");
	EXPECT(SELECTED, @"5");

	show(source, YES, NO);
	click(item(1), 1, @"-");
	click(item(5), 1, @"super");
	click(item(6), 1, @"super");
	EXPECT(SELECTED, @"1,5,6");
	M([trace setString:@""];);
	click(item(5), 1, @"super");
	EXPECT(taken(), @"shouldDe5 didDe5");
	/* A plain click replaces the selection on a Mac; on iOS a tap would add to it. */
	click(item(6), 1, @"-");
	EXPECT(SELECTED, @"6");
	click(item(2), 1, @"shift");
	EXPECT(SELECTED, @"2,3,4,5,6");
	click(item(9), 1, @"shift");
	EXPECT(SELECTED, @"6,7,8,9");

	/* Arrows move the focus; Shift and an arrow extend the selection and leave the focus. */
	show(source, YES, NO);
	click(item(5), 1, @"-");
	RIGHT(@"-");
	RIGHT(@"-");
	EXPECT(FOCUSED, @"1");
	EXPECT(SELECTED, @"5");
	RIGHT(@"shift");
	EXPECT(SELECTED, @"5,6");
	DOWN(@"shift");
	EXPECT(SELECTED, @"5,6,7,8,9,10");
	EXPECT(FOCUSED, @"1");
	M([trace setString:@""];);
	RETURN(@"-");
	EXPECT(taken(), @"");
	SPACE(@"-");
	EXPECT(SELECTED, @"1");

	show(source, NO, YES);
	click(item(1), 1, @"-");
	EXPECT(FOCUSED, @"1");
	M([trace setString:@""];);
	RIGHT(@"-");
	EXPECT(taken(), @"should2 didDe1 did2");
	EXPECT(FOCUSED, @"2");

	show(source, NO, NO);
	M(collection.allowsSelection = NO;);
	click(item(1), 1, @"-");
	EXPECT(taken(), @"hl1 unhl1 should1 primary1");
	EXPECT(SELECTED, @"");

	M([collection removeFromSuperview];
	  table = [[UITableView alloc] initWithFrame:CGRectMake(20, 40, 270, 270)];
	  table.dataSource = source;
	  table.delegate = source;
	  table.allowsMultipleSelection = YES;
	  [testWindow.rootViewController.view addSubview:table];);
	pause_(0.5);
	click(row(1), 1, @"-");
	click(row(4), 1, @"-");
	EXPECT(ROWS, @"4");
	click(row(2), 1, @"super");
	EXPECT(ROWS, @"2,4");
	M([trace setString:@""];);
	click(row(1), 1, @"shift");
	EXPECT(ROWS, @"1,2,4");
	EXPECT(taken(), @"did1");
}
