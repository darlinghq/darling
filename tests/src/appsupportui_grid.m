// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Where the grid view of AppSupportUI puts its views, and its rows and columns.
#include "appsupportui_test.h"

static NSArray *secondRow(void)
{
	return [NSArray arrayWithObjects:box(10, 40), box(50, 15), box(30, 12), nil];
}

static void checkGrids(void)
{
	id grid = make("NUIContainerGridView", [NSArray array]);
	expect(GET(CGFloat, grid, "rowSpacing") == 6 && GET(CGFloat, grid, "columnSpacing") == 6, "the spacing of a grid is 6");
	expect(GET(long, grid, "horizontalAlignment") == 1 && GET(long, grid, "verticalAlignment") == 1, "the views of a grid begin at the top left");

	NSArray *first = boxes(), *second = secondRow(), *views = [first arrayByAddingObjectsFromArray:second];
	id row = CALL(id, grid, "addRowWithArrangedSubviews:", id, first);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, second);
	expect(!strcmp(object_getClassName(row), "NUIGridDimension"), "a row is a %s", object_getClassName(row));
	expect(GET(long, grid, "numberOfRows") == 2 && GET(long, grid, "numberOfColumns") == 3, "the grid has %ld rows and %ld columns",
		GET(long, grid, "numberOfRows"), GET(long, grid, "numberOfColumns"));
	const CGFloat frames[][4] = { { 0, 0, 40, 20 }, { 65 + THIRD, 0, 60, 30 }, { 150 + 2 * THIRD, 0, 20, 10 },
		{ 0, 58, 10, 40 }, { 65 + THIRD, 58, 50, 15 }, { 150 + 2 * THIRD, 58, 30, 12 } };
	checkLayout("grid", grid, views, 200, 120, CGSizeMake(142, 76), frames);
	checkLayout("narrow grid", grid, views, 100, 50, CGSizeMake(142, 76), (const CGFloat[][4]){ { 0, 0, 26, 17 }, { 32, 0, 46, 17 },
		{ 84, 0, 16, 10 }, { 0, 23, 10, 27 }, { 32, 23, 46, 15 }, { 84, 23, 16, 12 } });
	CALL(void, [first objectAtIndex:1], "setHidden:", BOOL, YES);
	checkLayout("grid with a hidden view", grid, views, 200, 120, CGSizeMake(142, 76), frames);

	first = boxes();
	second = [NSArray arrayWithObject:box(10, 40)];
	grid = make("NUIContainerGridView", [NSArray array]);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, first);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, second);
	checkLayout("grid with a short row", grid, [first arrayByAddingObjectsFromArray:second], 200, 120, CGSizeMake(132, 76),
		(const CGFloat[][4]){ { 0, 0, 40, 20 }, { 68 + 2 * THIRD, 0, 60, 30 }, { 157 + THIRD, 0, 20, 10 }, { 0, 58, 10, 40 } });
}

// A grid of two rows. VIEWS gets the first three views and then the other three.
static id twoRows(NSArray **views)
{
	NSArray *first = boxes(), *second = secondRow();
	id grid = make("NUIContainerGridView", [NSArray array]);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, first);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, second);
	*views = [first arrayByAddingObjectsFromArray:second];
	return grid;
}

#define X2 (65 + THIRD)
#define X3 (150 + 2 * THIRD)

static void checkAlignments(void)
{
	const struct { const char *setter; long alignment; CGFloat frames[6][4]; } rows[] = {
		{ "setHorizontalAlignment:", 0, { { 0, 0, 59 + THIRD, 20 }, { X2, 0, 79 + THIRD, 30 }, { X3, 0, 49 + THIRD, 10 },
			{ 0, 58, 59 + THIRD, 40 }, { X2, 58, 79 + THIRD, 15 }, { X3, 58, 49 + THIRD, 12 } } },
		{ "setHorizontalAlignment:", 3, { { 9 + 2 * THIRD, 0, 40, 20 }, { 75, 0, 60, 30 }, { 165 + THIRD, 0, 20, 10 },
			{ 24 + 2 * THIRD, 58, 10, 40 }, { 80, 58, 50, 15 }, { 160 + THIRD, 58, 30, 12 } } },
		{ "setHorizontalAlignment:", 4, { { 19 + THIRD, 0, 40, 20 }, { 84 + 2 * THIRD, 0, 60, 30 }, { 180, 0, 20, 10 },
			{ 49 + THIRD, 58, 10, 40 }, { 94 + 2 * THIRD, 58, 50, 15 }, { 170, 58, 30, 12 } } },
		{ "setVerticalAlignment:", 0, { { 0, 0, 40, 52 }, { X2, 0, 60, 52 }, { X3, 0, 20, 52 }, { 0, 58, 10, 62 }, { X2, 58, 50, 62 }, { X3, 58, 30, 62 } } },
		{ "setVerticalAlignment:", 3, { { 0, 16, 40, 20 }, { X2, 11, 60, 30 }, { X3, 21, 20, 10 }, { 0, 69, 10, 40 }, { X2, 81.5, 50, 15 }, { X3, 83, 30, 12 } } },
		{ "setVerticalAlignment:", 4, { { 0, 32, 40, 20 }, { X2, 22, 60, 30 }, { X3, 42, 20, 10 }, { 0, 80, 10, 40 }, { X2, 105, 50, 15 }, { X3, 108, 30, 12 } } },
	};
	NSArray *views;
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		char what[100];
		snprintf(what, sizeof(what), "grid %s %ld", rows[i].setter, rows[i].alignment);
		id grid = twoRows(&views);
		CALL(void, grid, rows[i].setter, long, rows[i].alignment);
		checkLayout(what, grid, views, 200, 120, CGSizeMake(142, 76), rows[i].frames);
	}

	// Row 0 at the bottom, column 1 at the right, and one view with its own alignment.
	id grid = twoRows(&views);
	CALL(void, CALL(id, grid, "rowAtIndex:", long, 0), "setAlignment:", long, 4);
	CALL(void, CALL(id, grid, "columnAtIndex:", long, 1), "setAlignment:", long, 4);
	checkLayout("aligned row and column", grid, views, 200, 120, CGSizeMake(142, 76), (const CGFloat[][4]){ { 0, 32, 40, 20 },
		{ 84 + 2 * THIRD, 22, 60, 30 }, { X3, 42, 20, 10 }, { 0, 58, 10, 40 }, { 94 + 2 * THIRD, 58, 50, 15 }, { X3, 58, 30, 12 } });
	grid = twoRows(&views);
	CALL(void, CALL(id, grid, "columnAtIndex:", long, 1), "setAlignment:", long, 4);
	setAlignment(grid, 3, [views objectAtIndex:1], 0);
	checkLayout("the alignment of a view comes before that of its column", grid, views, 200, 120, CGSizeMake(142, 76), (const CGFloat[][4]){
		{ 0, 0, 40, 20 }, { 75, 0, 60, 30 }, { X3, 0, 20, 10 }, { 0, 58, 10, 40 }, { 94 + 2 * THIRD, 58, 50, 15 }, { X3, 58, 30, 12 } });
}

static void expectHidden(const char *what, NSArray *views, const char *expected)
{
	char hidden[7] = "";
	for (int i = 0; i < 6; i++) hidden[i] = GET(BOOL, [views objectAtIndex:i], "isHidden") ? '1' : '0';
	expect(!strcmp(hidden, expected), "%s: hidden views %s, not %s", what, hidden, expected);
}

static void checkRowsAndColumns(void)
{
	NSArray *views;
	id grid = twoRows(&views), row = CALL(id, grid, "rowAtIndex:", long, 0), column = CALL(id, grid, "columnAtIndex:", long, 1);
	expect(GET(CGFloat, row, "length") == DBL_MAX && GET(long, row, "alignment") == -1 && !GET(BOOL, row, "isHidden"), "defaults of a row");
	expect([GET(id, row, "arrangedSubviews") count] == 3 && [GET(id, column, "arrangedSubviews") count] == 2, "views of a row and of a column");
	CALL(void, column, "setLength:", CGFloat, 25);
	checkLayout("short column", grid, views, 200, 120, CGSizeMake(107, 76),
		(const CGFloat[][4]){ { 0, 0, 40, 20 }, { 77, 0, 56, 30 }, { 139, 0, 20, 10 }, { 0, 58, 10, 40 }, { 77, 58, 50, 15 }, { 139, 58, 30, 12 } });

	grid = twoRows(&views);
	CALL(void, CALL(id, grid, "columnAtIndex:", long, 1), "setHidden:", BOOL, YES);
	expect(GET(BOOL, [views objectAtIndex:1], "isHidden"), "a hidden column hides its views");
	checkLayout("hidden column", grid, views, 200, 120, CGSizeMake(76, 66),
		(const CGFloat[][4]){ { 0, 0, 40, 20 }, { 0, 0, 0, 0 }, { 108, 0, 20, 10 }, { 0, 53, 10, 40 }, { 0, 0, 0, 0 }, { 108, 53, 30, 12 } });

	// Hidden rows and columns together: a view is hidden while its row or its column is.
	row = CALL(id, grid, "rowAtIndex:", long, 0);
	CALL(void, row, "setHidden:", BOOL, YES);
	expectHidden("row 0 and column 1 hidden", views, "111010");
	CALL(void, row, "setHidden:", BOOL, NO);
	expectHidden("row 0 shown", views, "010010");
	CALL(void, CALL(id, grid, "columnAtIndex:", long, 1), "setHidden:", BOOL, NO);
	expectHidden("column 1 shown", views, "000000");
	CALL(void, [views objectAtIndex:1], "setHidden:", BOOL, YES);
	CALL(void, row, "setHidden:", BOOL, YES);
	CALL(void, row, "setHidden:", BOOL, NO);
	expectHidden("row 0 shown after a view was hidden on its own", views, "000000");
	CALL(void, row, "setHidden:", BOOL, YES);
	CALL(void, grid, "removeRowAtIndex:", long, 0);
	expectHidden("hidden row removed", views, "111000");

	grid = twoRows(&views);
	CALL(void, CALL(id, grid, "rowAtIndex:", long, 0), "setHidden:", BOOL, YES);
	id late = box(5, 5);
	CALL(id, grid, "addColumnWithArrangedSubviews:", id, ([NSArray arrayWithObjects:late, box(7, 7), nil]));
	expect(!GET(BOOL, late, "isHidden"), "a view that comes into a hidden row stays visible");

	// A row that is too short is filled up.
	grid = make("NUIContainerGridView", [NSArray array]);
	CALL(id, grid, "addRowWithArrangedSubviews:", id, boxes());
	CALL(id, grid, "addRowWithArrangedSubviews:", id, [NSArray arrayWithObject:box(5, 5)]);
	NSArray *rows = GET(id, grid, "arrangedSubviewRows");
	expect([[rows objectAtIndex:1] count] == 3 && [[[rows objectAtIndex:1] objectAtIndex:2] isKindOfClass:objc_getClass(PLATFORM_VIEW)], "short row");
	CALL(void, grid, "setArrangedSubviewRows:", id, rows);
	expect(GET(long, grid, "numberOfRows") == 2 && GET(long, grid, "numberOfColumns") == 3, "size of the grid with its own rows");
	expect([GET(id, grid, "arrangedSubviews") count] == 4, "arranged views of the grid with its own rows");

	grid = twoRows(&views);
	BOOL thrown = NO;
	@try {
		((void (*)(id, SEL, long, long))objc_msgSend)(grid, sel_registerName("moveRowAtIndex:toIndex:"), 0, 3);
	} @catch (NSException *exception) {
		thrown = [[exception name] isEqualToString:NSRangeException];
	}
	expect(thrown && GET(long, grid, "numberOfRows") == 2, "a row moved too far");

	grid = twoRows(&views);
	((void (*)(id, SEL, long, long))objc_msgSend)(grid, sel_registerName("moveRowAtIndex:toIndex:"), 0, 1);
	checkLayout("moved row", grid, views, 200, 120, CGSizeMake(142, 76),
		(const CGFloat[][4]){ { 0, 68, 40, 20 }, { X2, 68, 60, 30 }, { X3, 68, 20, 10 }, { 0, 0, 10, 40 }, { X2, 0, 50, 15 }, { X3, 0, 30, 12 } });

	grid = twoRows(&views);
	CALL(void, grid, "removeRowAtIndex:", long, 0);
	expect(GET(long, grid, "numberOfRows") == 1 && [GET(id, grid, "arrangedSubviews") count] == 3, "a removed row takes its views from the arranged ones");
	expect(GET(id, [views objectAtIndex:0], "superview") == grid, "the views of a removed row stay subviews");
	CALL(void, grid, "removeColumnAtIndex:", long, 1);
	expect(GET(long, grid, "numberOfColumns") == 2 && CGSizeEqualToSize(GET(CGSize, grid, "intrinsicContentSize"), CGSizeMake(46, 40)), "size after removing a column");

	grid = twoRows(&views);
	NSArray *added = [NSArray arrayWithObjects:box(5, 5), box(7, 7), nil];
	((id (*)(id, SEL, long, id))objc_msgSend)(grid, sel_registerName("insertColumnAtIndex:withArrangedSubviews:"), 1, added);
	checkLayout("inserted column", grid, added, 200, 120, CGSizeMake(155, 76), (const CGFloat[][4]){ { 57.25, 0, 5, 5 }, { 57.25, 58, 7, 7 } });

	// A view keeps its cell when it is not arranged any more, and even when it leaves the grid.
	grid = twoRows(&views);
	CALL(void, grid, "removeArrangedSubview:", id, [views objectAtIndex:0]);
	GET(void, [views objectAtIndex:1], "removeFromSuperview");
	expect(CGSizeEqualToSize(GET(CGSize, grid, "intrinsicContentSize"), CGSizeMake(142, 76)), "size after removing views");

	CALL(void, grid, "setArrangedSubviewRows:", id, ([NSArray arrayWithObjects:[NSArray arrayWithObject:[added objectAtIndex:0]],
		[NSArray arrayWithObject:[added objectAtIndex:1]], nil]));
	expect(GET(long, grid, "numberOfRows") == 2 && GET(long, grid, "numberOfColumns") == 1, "size of the new grid");
	expect(!GET(id, [views objectAtIndex:3], "superview"), "the old views leave the grid");
	checkLayout("new rows", grid, added, 200, 120, CGSizeMake(7, 18), (const CGFloat[][4]){ { 0, 0, 5, 5 }, { 0, 62, 7, 7 } });

	id view = box(5, 5);
	CALL(void, grid, "addArrangedSubview:", id, view);
	checkLayout("view without a cell", grid, [NSArray arrayWithObject:view], 200, 120, CGSizeMake(7, 18), (const CGFloat[][4]){ { 0, 0, 0, 0 } });
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	if (!loadFramework()) return 1;
	checkGrids();
	checkAlignments();
	checkRowsAndColumns();
	puts(failures ? "FAILED" : "PASS");
	[pool release];
	return failures != 0;
}
