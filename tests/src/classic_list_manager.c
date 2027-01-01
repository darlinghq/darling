// Copyright (C) 2026 Lubos Dolezel
//
// The List Manager (32-bit): creating and disposing of lists, the data of cells, rows and columns, selection, scrolling,
// searching, clicks, custom list definitions and the accessors. Contract: List Manager Reference (Not Recommended).
// Needs a window system (the list is in a window and has scroll bars).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static WindowRef g_window;

static void setText(ListHandle list, short row, short col, const char* text)
{
	LSetCell(text, (short) strlen(text), (Cell) { row, col }, list);
}

static bool cellIs(ListHandle list, short row, short col, const char* text)
{
	char buffer[64];
	short length = sizeof(buffer);

	LGetCell(buffer, &length, (Cell) { row, col }, list);
	return length == (short) strlen(text) && memcmp(buffer, text, length) == 0;
}

static ListHandle makeList(short rows, short columns, Boolean vertical, Boolean horizontal)
{
	Rect view = { 10, 10, 90, 160 }, bounds = { 0, 0, rows, columns };

	return LNew(&view, &bounds, (Point) { 20, 150 / columns }, 0, g_window, true, false, horizontal, vertical);
}

static void test_create(void)
{
	Rect view = { 10, 10, 90, 160 }, bounds = { 0, 0, 10, 1 };
	ListHandle list = LNew(&view, &bounds, (Point) { 0, 0 }, 0, g_window, true, false, false, true);

	CHECK(list != NULL);
	if (!list)
		return;
	ListRec* l = *list;

	CHECK(EqualRect(&l->rView, &view));
	CHECK(EqualRect(&l->dataBounds, &bounds));
	CHECK(l->port == GetWindowPort(g_window));
	// The default cell: as high as a line of text, as wide as the view for a single column
	CHECK(l->cellSize.v > 0 && l->cellSize.h == 150);
	CHECK(l->lActive);
	CHECK(l->vScroll != NULL && l->hScroll == NULL);
	CHECK(GetListVerticalScrollBar(list) == l->vScroll && GetListHorizontalScrollBar(list) == NULL);
	// The first cells are visible, as many as fit in the view (and a part of the next one)
	// QUIRK (see setVisible): the visible rectangle is not cut off at the data
	CHECK(l->visible.top == 0 && l->visible.left == 0 && l->visible.right == 1 && l->visible.bottom == (80 + l->cellSize.v - 1) / l->cellSize.v);
	// The scroll bar covers the cells that are not shown (its maximum is only brought up to date by the first
	// update on macOS, not by the creation)
	LUpdate(NULL, list);
	CHECK(GetControlMaximum(l->vScroll) == 10 - 80 / l->cellSize.v);
	CHECK(l->selFlags == 0 && l->clikTime == 0);
	LDispose(list);

	// Two scroll bars
	list = makeList(10, 3, true, true);
	CHECK(list != NULL && (*list)->vScroll != NULL && (*list)->hScroll != NULL);
	LDispose(list);
}

static void test_cell_data(void)
{
	ListHandle list = makeList(4, 2, false, false);
	char buffer[16];
	short length, offset, size;

	CHECK(list != NULL);
	if (!list)
		return;
	setText(list, 0, 0, "alpha");
	setText(list, 0, 1, "beta");
	setText(list, 3, 1, "gamma");
	CHECK(cellIs(list, 0, 0, "alpha") && cellIs(list, 0, 1, "beta") && cellIs(list, 3, 1, "gamma"));
	CHECK(cellIs(list, 1, 0, ""));

	// The data is laid out in row order in the data handle
	LGetCellDataLocation(&offset, &size, (Cell) { 0, 1 }, list);
	CHECK(offset == 5 && size == 4);
	CHECK(memcmp(*(*list)->cells, "alphabeta", 9) == 0);

	// A cell that is replaced keeps the others in place
	setText(list, 0, 0, "a");
	CHECK(cellIs(list, 0, 0, "a") && cellIs(list, 0, 1, "beta") && cellIs(list, 3, 1, "gamma"));
	LAddToCell("bc", 2, (Cell) { 0, 0 }, list);
	CHECK(cellIs(list, 0, 0, "abc") && cellIs(list, 0, 1, "beta"));
	LClrCell((Cell) { 0, 1 }, list);
	CHECK(cellIs(list, 0, 1, "") && cellIs(list, 3, 1, "gamma"));

	// The buffer limits how much is copied, and the length is what was
	length = 2;
	memset(buffer, 0, sizeof(buffer));
	LGetCell(buffer, &length, (Cell) { 3, 1 }, list);
	CHECK(length == 2 && memcmp(buffer, "ga", 2) == 0 && buffer[2] == 0);

	// A cell outside the list has no data and takes none
	length = 8;
	LGetCell(buffer, &length, (Cell) { 4, 0 }, list);
	CHECK(length == 0);
	LSetCell("x", 1, (Cell) { 0, 2 }, list);
	LGetCellDataLocation(&offset, &size, (Cell) { -1, 0 }, list);
	CHECK(offset == -1 && size == -1);
	LDispose(list);
}

static void test_rows_and_columns(void)
{
	ListHandle list = makeList(3, 2, false, false);

	CHECK(list != NULL);
	if (!list)
		return;
	setText(list, 0, 0, "a0");
	setText(list, 0, 1, "b0");
	setText(list, 1, 0, "a1");
	setText(list, 2, 1, "b2");
	LSetSelect(true, (Cell) { 1, 0 }, list);

	// Two rows after the first: the rows below move down, the data and the selection with them
	CHECK(LAddRow(2, 1, list) == 1);
	CHECK((*list)->dataBounds.bottom == 5);
	CHECK(cellIs(list, 0, 0, "a0") && cellIs(list, 0, 1, "b0") && cellIs(list, 1, 0, "") && cellIs(list, 2, 0, "") && cellIs(list, 3, 0, "a1") && cellIs(list, 4, 1, "b2"));
	{
		Cell cell = { 0, 0 };
		CHECK(LGetSelect(true, &cell, list) && cell.v == 3 && cell.h == 0);
	}
	LDelRow(2, 1, list);
	CHECK((*list)->dataBounds.bottom == 3);
	CHECK(cellIs(list, 0, 0, "a0") && cellIs(list, 1, 0, "a1") && cellIs(list, 2, 1, "b2"));

	LDispose(list);

	// A column at the end, then one in the middle (on a list without row changes: macOS keeps cell data in the
	// wrong place for a column delete after row inserts and deletes, which is not something to compare with)
	list = makeList(3, 2, false, false);
	CHECK(list != NULL);
	if (!list)
		return;
	setText(list, 0, 0, "a0");
	setText(list, 0, 1, "b0");
	setText(list, 1, 0, "a1");
	setText(list, 2, 1, "b2");
	CHECK(LAddColumn(1, 2, list) == 2);
	CHECK((*list)->dataBounds.right == 3);
	CHECK(cellIs(list, 0, 1, "b0") && cellIs(list, 0, 2, "") && cellIs(list, 2, 1, "b2"));
	setText(list, 0, 2, "c0");
	CHECK(LAddColumn(1, 1, list) == 1);
	// The new column is before the one given
	CHECK(cellIs(list, 0, 0, "a0") && cellIs(list, 0, 1, "") && cellIs(list, 0, 2, "b0") && cellIs(list, 0, 3, "c0"));
	LDelColumn(1, 2, list);
	CHECK((*list)->dataBounds.right == 3);
	CHECK(cellIs(list, 0, 0, "a0") && cellIs(list, 0, 1, "") && cellIs(list, 0, 2, "c0") && cellIs(list, 1, 0, "a1"));

	// 0 deletes all the rows
	LDelRow(0, 0, list);
	CHECK((*list)->dataBounds.bottom == (*list)->dataBounds.top);
	LDispose(list);
}

static void test_selection_and_scrolling(void)
{
	ListHandle list = makeList(20, 1, true, false);
	Cell cell = { 0, 0 };
	char name[8];

	CHECK(list != NULL);
	if (!list)
		return;
	for (short row = 0; row < 20; row++) {
		snprintf(name, sizeof(name), "row%d", row);
		setText(list, row, 0, name);
	}
	CHECK(!LGetSelect(true, &cell, list));
	LSetSelect(true, (Cell) { 5, 0 }, list);
	LSetSelect(true, (Cell) { 9, 0 }, list);
	CHECK(LGetSelect(false, &(Cell) { 5, 0 }, list) && !LGetSelect(false, &(Cell) { 6, 0 }, list));
	cell = (Cell) { 0, 0 };
	CHECK(LGetSelect(true, &cell, list) && cell.v == 5);
	cell.v++;
	CHECK(LGetSelect(true, &cell, list) && cell.v == 9);
	cell.v++;
	CHECK(!LGetSelect(true, &cell, list));
	LSetSelect(false, (Cell) { 5, 0 }, list);
	cell = (Cell) { 0, 0 };
	CHECK(LGetSelect(true, &cell, list) && cell.v == 9);
	// The selection is kept in the cell array: the data is not touched by it
	CHECK(cellIs(list, 9, 0, "row9"));

	// The rectangle of a cell: relative to the view, cell by cell
	Rect rect, view = (*list)->rView;
	short height = (*list)->cellSize.v;
	LRect(&rect, (Cell) { 0, 0 }, list);
	CHECK(rect.left == view.left && rect.top == view.top && rect.right == view.right && rect.bottom == view.top + height);
	LRect(&rect, (Cell) { 2, 0 }, list);
	CHECK(rect.top == view.top + 2 * height);
	LRect(&rect, (Cell) { 20, 0 }, list);
	CHECK(rect.top == view.top + 20 * height && rect.bottom == rect.top + height && rect.left == view.left);

	// Scrolling moves the visible cells, never beyond the data, and the scroll bar follows
	short rowsShown = (view.bottom - view.top) / height;
	LScroll(0, 3, list);
	CHECK((*list)->visible.top == 3);
	CHECK(GetControlValue((*list)->vScroll) == 3);
	LRect(&rect, (Cell) { 3, 0 }, list);
	CHECK(rect.top == view.top);
	LScroll(0, 100, list);
	CHECK((*list)->visible.top == 20 - rowsShown);
	LScroll(0, -100, list);
	CHECK((*list)->visible.top == 0);
	LScroll(5, 0, list);
	CHECK((*list)->visible.left == 0);

	// LAutoScroll puts the first selected cell at the top
	LAutoScroll(list);
	CHECK((*list)->visible.top == 9);

	// A list with no room to scroll does not
	LScroll(0, -9, list);
	LCellSize((Point) { 1, 150 }, list);
	CHECK((*list)->cellSize.v == 1);
	LDispose(list);
}

static void test_navigation_and_search(void)
{
	ListHandle list = makeList(3, 2, false, false);
	Cell cell;

	CHECK(list != NULL);
	if (!list)
		return;
	setText(list, 0, 0, "one");
	setText(list, 0, 1, "two");
	setText(list, 1, 0, "three");
	setText(list, 1, 1, "four");
	setText(list, 2, 0, "FIVE");

	// The next cell of a row, a column or the whole list
	cell = (Cell) { 0, 0 };
	CHECK(LNextCell(true, false, &cell, list) && cell.v == 0 && cell.h == 1);
	CHECK(!LNextCell(true, false, &cell, list));
	cell = (Cell) { 0, 0 };
	CHECK(LNextCell(false, true, &cell, list) && cell.v == 1 && cell.h == 0);
	cell = (Cell) { 0, 1 };
	CHECK(LNextCell(true, true, &cell, list) && cell.v == 1 && cell.h == 0);
	cell = (Cell) { 2, 1 };
	CHECK(!LNextCell(true, true, &cell, list));

	// The search finds the first cell at or after the one given whose data matches
	cell = (Cell) { 0, 0 };
	CHECK(LSearch("three", 5, NULL, &cell, list) && cell.v == 1 && cell.h == 0);
	cell = (Cell) { 0, 0 };
	CHECK(LSearch("five", 4, NULL, &cell, list) && cell.v == 2 && cell.h == 0);
	cell = (Cell) { 1, 1 };
	CHECK(!LSearch("one", 3, NULL, &cell, list));
	LDispose(list);
}

static int g_messages[4];
static Cell g_lastCell;
static short g_lastLength;
static Boolean g_lastSelected;

static void definition(short message, Boolean selected, Rect* cellRect, Cell cell, short offset, short length, ListHandle list)
{
	if (message >= 0 && message < 4)
		g_messages[message]++;
	if (message == lDrawMsg) {
		g_lastCell = cell;
		g_lastLength = length;
		g_lastSelected = selected;
	}
}

static void test_custom_definition(void)
{
	Rect view = { 10, 10, 90, 160 }, bounds = { 0, 0, 3, 1 };
	ListDefSpec spec = { kListDefUserProcType, { NewListDefUPP(definition) } };
	ListHandle list = NULL;

	CHECK(CreateCustomList(&view, &bounds, (Point) { 20, 150 }, &spec, g_window, true, false, false, false, &list) == noErr && list);
	if (!list)
		return;
	CHECK(g_messages[lInitMsg] == 1);
	setText(list, 1, 0, "abc");
	CHECK(g_messages[lDrawMsg] >= 1 && g_lastCell.v == 1 && g_lastLength == 3 && !g_lastSelected);
	LSetSelect(true, (Cell) { 1, 0 }, list);
	CHECK(g_messages[lHiliteMsg] == 1);
	LDraw((Cell) { 1, 0 }, list);
	CHECK(g_lastSelected);

	// With the drawing off nothing is drawn by the changes
	int draws = g_messages[lDrawMsg];
	LSetDrawingMode(false, list);
	setText(list, 2, 0, "x");
	LSetSelect(true, (Cell) { 2, 0 }, list);
	CHECK(g_messages[lDrawMsg] == draws && g_messages[lHiliteMsg] == 1);
	// QUIRK (see LSetDrawingMode): turning the drawing on does not draw
	LSetDrawingMode(true, list);
	CHECK(g_messages[lDrawMsg] == draws);
	CHECK(((*list)->listFlags & lDrawingModeOff) == 0);

	// A cell that is not visible is not drawn
	draws = g_messages[lDrawMsg];
	LDraw((Cell) { 7, 0 }, list);
	CHECK(g_messages[lDrawMsg] == draws);
	LDispose(list);
	CHECK(g_messages[lCloseMsg] == 1);

	spec.defType = kListDefStandardTextType;
	CHECK(CreateCustomList(&view, &bounds, (Point) { 20, 150 }, &spec, g_window, true, false, false, false, &list) == noErr && list);
	LDispose(list);
	DisposeListDefUPP(spec.u.userProc);
}

// Darling's hook for a classic environment (HIToolboxPrivate.h): the definitions of a program's 'LDEF' resources
typedef ListDefUPP (*ClassicListDefLoader)(SInt16 resourceID);
extern void _HISetClassicListDefinitions(ClassicListDefLoader loader);

static SInt16 g_askedFor;

static ListDefUPP ldefLoader(SInt16 resourceID)
{
	g_askedFor = resourceID;
	return resourceID == 128 ? definition : NULL;
}

// LNew with a theProc other than 0 makes a list whose definition is the 'LDEF' resource of that ID (List Manager
// Reference, LNew; Macintosh Toolbox Essentials, "Defining Your Own List"). A native process has no such code, so there
// is no list; in a classic environment the loader gives the definition of the resource, and an ID with no resource
// gives no list.
static void test_ldef_resource(void)
{
	Rect view = { 10, 10, 90, 160 }, bounds = { 0, 0, 2, 1 };
	ListHandle list;

	CHECK(LNew(&view, &bounds, (Point) { 20, 150 }, 128, g_window, true, false, false, false) == NULL);
	_HISetClassicListDefinitions(ldefLoader);
	memset(g_messages, 0, sizeof(g_messages));
	list = LNew(&view, &bounds, (Point) { 20, 150 }, 128, g_window, true, false, false, false);
	CHECK(list != NULL && g_askedFor == 128);
	CHECK(g_messages[lInitMsg] == 1);
	if (list) {
		setText(list, 0, 0, "abc");
		CHECK(g_messages[lDrawMsg] >= 1 && g_lastCell.v == 0 && g_lastLength == 3);
		LDispose(list);
		CHECK(g_messages[lCloseMsg] == 1);
	}
	CHECK(LNew(&view, &bounds, (Point) { 20, 150 }, 129, g_window, true, false, false, false) == NULL && g_askedFor == 129);
	// the standard definition does not ask the loader
	g_askedFor = 0;
	list = LNew(&view, &bounds, (Point) { 20, 150 }, 0, g_window, true, false, false, false);
	CHECK(list != NULL && g_askedFor == 0);
	if (list)
		LDispose(list);
	_HISetClassicListDefinitions(NULL);
}

// The click is a tracking loop: it ends when the mouse button comes up. No button is pressed in a test, so the
// mouse-up event is in the queue before the click (on macOS the click would otherwise wait for one)
static Boolean click(Point where, EventModifiers modifiers, ListHandle list)
{
	FlushEvents(mUpMask, 0);
	PostEvent(mouseUp, 0);
	return LClick(where, modifiers, list);
}

static void test_clicks(void)
{
	ListHandle list = makeList(6, 1, false, false);
	Cell cell;
	short height;

	CHECK(list != NULL);
	if (!list)
		return;
	height = (*list)->cellSize.v;
	for (short row = 0; row < 6; row++)
		setText(list, row, 0, "x");
	// The view shows four of the cells
	Point first = { 10 + height / 2, 20 }, third = { 10 + 2 * height + height / 2, 20 }, fourth = { 10 + 3 * height + height / 2, 20 };

	// A click selects the cell and clears the selection; a second click on it soon after is a double click
	CHECK(!click(first, 0, list));
	cell = (Cell) { 0, 0 };
	CHECK(LGetSelect(true, &cell, list) && cell.v == 0);
	CHECK((*list)->lastClick.v == 0 && (*list)->lastClick.h == 0);
	CHECK(click(first, 0, list));
	CHECK(!click(third, 0, list));
	cell = (Cell) { 0, 0 };
	CHECK(LGetSelect(true, &cell, list) && cell.v == 2);
	cell.v++;
	CHECK(!LGetSelect(true, &cell, list));
	CHECK((*list)->clikTime != 0 && (*list)->clikLoc.v == third.v);
	// LLastClick gives the cell itself
	Cell last = LLastClick(list);
	CHECK(last.v == 2 && last.h == 0);

	// Command toggles a cell without touching the others, Shift extends from the cell clicked before
	click(fourth, cmdKey, list);
	CHECK(LGetSelect(false, &(Cell) { 2, 0 }, list) && LGetSelect(false, &(Cell) { 3, 0 }, list));
	click(fourth, cmdKey, list);
	CHECK(LGetSelect(false, &(Cell) { 2, 0 }, list) && !LGetSelect(false, &(Cell) { 3, 0 }, list));
	click(first, 0, list);
	click(fourth, shiftKey, list);
	CHECK(LGetSelect(false, &(Cell) { 0, 0 }, list) && LGetSelect(false, &(Cell) { 1, 0 }, list) && LGetSelect(false, &(Cell) { 2, 0 }, list) && LGetSelect(false, &(Cell) { 3, 0 }, list));
	CHECK(!LGetSelect(false, &(Cell) { 4, 0 }, list));

	// A list that allows one cell, Shift and Command do not add cells
	SetListSelectionFlags(list, lOnlyOne);
	CHECK((GetListSelectionFlags(list) & 0xFF) == 0x80);
	click(first, 0, list);
	click(fourth, shiftKey, list);
	cell = (Cell) { 0, 0 };
	CHECK(LGetSelect(true, &cell, list) && cell.v == 3);
	cell.v++;
	CHECK(!LGetSelect(true, &cell, list));
	LDispose(list);

	// A click in the view below the last cell clears the selection
	list = makeList(2, 1, false, false);
	height = (*list)->cellSize.v;
	LSetSelect(true, (Cell) { 1, 0 }, list);
	click((Point) { 10 + 3 * height, 20 }, 0, list);
	cell = (Cell) { 0, 0 };
	CHECK(!LGetSelect(true, &cell, list));
	LDispose(list);
}

static void test_accessors(void)
{
	ListHandle list = makeList(3, 1, true, false);
	Rect rect;
	Point point;

	CHECK(list != NULL);
	if (!list)
		return;
	SetListRefCon(list, 1234);
	CHECK(GetListRefCon(list) == 1234 && (*list)->refCon == 1234);
	SetListFlags(list, lDoVAutoscroll);
	CHECK(GetListFlags(list) == lDoVAutoscroll);
	CHECK(GetListViewBounds(list, &rect) == &rect && EqualRect(&rect, &(*list)->rView));
	GetListDataBounds(list, &rect);
	CHECK(rect.bottom == 3 && rect.right == 1);
	GetListVisibleCells(list, &rect);
	CHECK(rect.top == 0 && rect.bottom == (80 + (*list)->cellSize.v - 1) / (*list)->cellSize.v);
	CHECK(GetListCellSize(list, &point) == &point && point.h == 150 && point.v == (*list)->cellSize.v);
	CHECK(GetListPort(list) == GetWindowPort(g_window));
	CHECK(GetListActive(list));
	LActivate(false, list);
	CHECK(!GetListActive(list) && !(*list)->lActive);
	LActivate(true, list);
	CHECK(GetListActive(list));
	CHECK(GetListDataHandle(list) == (*list)->cells);
	Handle user = NewHandle(4);
	SetListUserHandle(list, user);
	CHECK(GetListUserHandle(list) == user);
	DisposeHandle(user);
	SetListUserHandle(list, NULL);
	LSize(100, 40, list);
	GetListViewBounds(list, &rect);
	CHECK(rect.right - rect.left == 100 && rect.bottom - rect.top == 40);
	CHECK((*list)->visible.bottom < 3 || 40 / (*list)->cellSize.v >= 3);
	// The scroll bar follows the new size
	GetControlBounds((*list)->vScroll, &rect);
	CHECK(rect.left == (*list)->rView.right && rect.top == (*list)->rView.top - 1 && rect.bottom == (*list)->rView.bottom + 1);
	LDispose(list);

	// The click loop is a procedure pointer the program owns
	CHECK(GetListClickLoop(makeList(1, 1, false, false)) == NULL);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	g_window = NewWindow(NULL, &(Rect) { 100, 100, 300, 400 }, (ConstStr255Param) "\4List", true, noGrowDocProc, (WindowRef) -1, false, 0);
	if (!g_window) {
		printf("FAIL: no window\n");
		return 1;
	}
	SetPortWindowPort(g_window);
	TextFont(0);
	TextSize(12);
	test_create();
	test_cell_data();
	test_rows_and_columns();
	test_selection_and_scrolling();
	test_navigation_and_search();
	test_custom_definition();
	test_ldef_resource();
	test_clicks();
	test_accessors();
	DisposeWindow(g_window);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
