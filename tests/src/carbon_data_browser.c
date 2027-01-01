// Copyright (C) 2026 Lubos Dolezel
//
// The list view of the Carbon Data Browser (Data Browser Reference; Data Browser Programming Guide), 32-bit only: a browser
// in a window, columns and items whose text the item data callback supplies, item counts, the selection and its
// notifications, sorting with the compare callback, clicks on rows and header buttons, and containers.
//
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures, g_checks;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); fflush(stdout); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long) (a), _b = (long long) (b); ++g_checks; if (_a != _b) { printf("FAIL line %d: %s = %lld, expected %lld\n", __LINE__, #a, _a, _b); fflush(stdout); g_failures++; } } while (0)

#ifndef __LP64__

enum { kName = 'name', kContainer = 4 };

// Items 1 to 4 are at the top, item 4 is a container of the items 41 and 42
static CFStringRef nameOf(DataBrowserItemID item)
{
	switch (item)
	{
		case 1: return CFSTR("pear");
		case 2: return CFSTR("apple");
		case 3: return CFSTR("fig");
		case 4: return CFSTR("kiwi");
		case 41: return CFSTR("yellow");
		case 42: return CFSTR("green");
		default: return CFSTR("?");
	}
}

static int g_textRequests, g_compares, g_selected, g_deselected, g_setChanged, g_doubleClicks, g_opened, g_closed;

static OSStatus itemData(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property, DataBrowserItemDataRef data, Boolean setValue)
{
	switch (property)
	{
		case kName:
			g_textRequests++;
			return SetDataBrowserItemDataText(data, nameOf(item));
		case kDataBrowserItemIsContainerProperty:
			return SetDataBrowserItemDataBooleanValue(data, item == kContainer);
		default:
			return errDataBrowserPropertyNotSupported;
	}
}

static Boolean compare(ControlRef browser, DataBrowserItemID one, DataBrowserItemID two, DataBrowserPropertyID property)
{
	g_compares++;
	return CFStringCompare(nameOf(one), nameOf(two), 0) == kCFCompareLessThan;
}

static void notification(ControlRef browser, DataBrowserItemID item, DataBrowserItemNotification message)
{
	switch (message)
	{
		case kDataBrowserItemSelected: g_selected++; break;
		case kDataBrowserItemDeselected: g_deselected++; break;
		case kDataBrowserSelectionSetChanged: g_setChanged++; break;
		case kDataBrowserItemDoubleClicked: g_doubleClicks++; break;
		case kDataBrowserContainerClosed: g_closed++; break;
		case kDataBrowserContainerOpened:
		{
			DataBrowserItemID children[] = { 41, 42 };

			g_opened++;
			CHECK_EQ(AddDataBrowserItems(browser, item, 2, children, kDataBrowserItemNoProperty), noErr);
			break;
		}
		default: break;
	}
}

static DataBrowserItemID rowItem(ControlRef browser, DataBrowserTableViewRowIndex row)
{
	DataBrowserItemID item = 0;

	GetDataBrowserTableViewItemID(browser, row, &item);
	return item;
}

static ItemCount count(ControlRef browser, DataBrowserItemID container, Boolean recurse, DataBrowserItemState state)
{
	ItemCount n = 999;

	CHECK_EQ(GetDataBrowserItemCount(browser, container, recurse, state, &n), noErr);
	return n;
}

static void click(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyPart part, EventModifiers modifiers)
{
	Rect r = { 0, 0, 0, 0 };

	CHECK_EQ(GetDataBrowserItemPartBounds(browser, item, kName, part, &r), noErr);

	Point p = { (r.top + r.bottom) / 2, (r.left + r.right) / 2 };

	HandleControlClick(browser, p, modifiers, NULL);
}

int main(void)
{
	Rect where = { 100, 100, 400, 500 }, bounds = { 10, 10, 260, 310 };
	WindowRef window = NULL;
	ControlRef browser = NULL;

	CHECK_EQ(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &where, &window), noErr);
	if (!window)
		return 1;
	ShowWindow(window);

	ControlRef root = NULL;

	// controls are only made in a window with a root control here
	CHECK_EQ(CreateRootControl(window, &root), noErr);
	CHECK_EQ(CreateDataBrowserControl(window, &bounds, kDataBrowserListView, &browser), noErr);
	if (!browser)
		return 1;

	DataBrowserViewStyle style = 0;
	ControlKind kind = { 0, 0 };

	CHECK_EQ(GetDataBrowserViewStyle(browser, &style), noErr);
	CHECK_EQ(style, kDataBrowserListView);
	CHECK_EQ(GetControlKind(browser, &kind), noErr);
	CHECK_EQ(kind.kind, kControlKindDataBrowser);

	DataBrowserCallbacks callbacks = { .version = kDataBrowserLatestCallbacks };

	CHECK_EQ(InitDataBrowserCallbacks(&callbacks), noErr);
	callbacks.u.v1.itemDataCallback = NewDataBrowserItemDataUPP(itemData);
	callbacks.u.v1.itemCompareCallback = NewDataBrowserItemCompareUPP(compare);
	callbacks.u.v1.itemNotificationCallback = NewDataBrowserItemNotificationUPP(notification);
	CHECK_EQ(SetDataBrowserCallbacks(browser, &callbacks), noErr);

	DataBrowserListViewColumnDesc column;

	memset(&column, 0, sizeof(column));
	column.propertyDesc.propertyID = kName;
	column.propertyDesc.propertyType = kDataBrowserTextType;
	column.propertyDesc.propertyFlags = kDataBrowserListViewDefaultColumnFlags;
	column.headerBtnDesc.version = kDataBrowserListViewLatestHeaderDesc;
	column.headerBtnDesc.minimumWidth = 50;
	column.headerBtnDesc.maximumWidth = 200;
	column.headerBtnDesc.titleString = CFSTR("Name");
	column.headerBtnDesc.initialOrder = kDataBrowserOrderIncreasing;
	CHECK_EQ(AddDataBrowserListViewColumn(browser, &column, kDataBrowserListViewAppendColumn), noErr);

	UInt32 columns = 0;

	CHECK_EQ(GetDataBrowserTableViewColumnCount(browser, &columns), noErr);
	CHECK_EQ(columns, 1);

	DataBrowserItemID items[] = { 1, 2, 3, 4 };

	CHECK_EQ(AddDataBrowserItems(browser, kDataBrowserNoItem, 4, items, kDataBrowserItemNoProperty), noErr);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemAnyState), 4);
	CHECK_EQ(AddDataBrowserItems(browser, kDataBrowserNoItem, 1, items, kDataBrowserItemNoProperty), errDataBrowserItemNotAdded);
	CHECK_EQ(rowItem(browser, 0), 1);
	HIViewRender(browser);
	Draw1Control(browser);
	CHECK(g_textRequests > 0);

	// selection
	DataBrowserItemID two = 2, three = 3, missing = 99;
	DataBrowserItemState state = 0;
	DataBrowserItemID first = 0, last = 0;

	CHECK_EQ(SetDataBrowserSelectedItems(browser, 1, &two, kDataBrowserItemsAssign), noErr);
	CHECK(IsDataBrowserItemSelected(browser, 2));
	CHECK_EQ(g_selected, 1);
	CHECK_EQ(g_setChanged, 1);
	CHECK_EQ(SetDataBrowserSelectedItems(browser, 1, &three, kDataBrowserItemsAdd), noErr);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemIsSelected), 2);
	CHECK_EQ(GetDataBrowserSelectionAnchor(browser, &first, &last), noErr);
	CHECK_EQ(first, 2);
	CHECK_EQ(last, 3);
	CHECK_EQ(SetDataBrowserSelectedItems(browser, 1, &two, kDataBrowserItemsToggle), noErr);
	CHECK_EQ(g_deselected, 1);
	CHECK_EQ(GetDataBrowserItemState(browser, 3, &state), noErr);
	CHECK_EQ(state, kDataBrowserItemIsSelected);
	CHECK_EQ(SetDataBrowserSelectedItems(browser, 1, &missing, kDataBrowserItemsAdd), errDataBrowserItemNotFound);
	CHECK_EQ(SetDataBrowserSelectedItems(browser, 1, &three, kDataBrowserItemsRemove), noErr);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemIsSelected), 0);

	// sorting: apple, fig, kiwi, pear
	CHECK_EQ(SetDataBrowserSortProperty(browser, kName), noErr);
	CHECK(g_compares > 0);
	CHECK_EQ(rowItem(browser, 0), 2);
	CHECK_EQ(rowItem(browser, 3), 1);
	CHECK_EQ(SetDataBrowserSortOrder(browser, kDataBrowserOrderDecreasing), noErr);
	CHECK_EQ(rowItem(browser, 0), 1);
	// a click on the header button of the sorting column turns the order around
	{
		Rect cell = { 0, 0, 0, 0 };

		CHECK_EQ(GetDataBrowserItemPartBounds(browser, 1, kName, kDataBrowserPropertyEnclosingPart, &cell), noErr);

		Point header = { cell.top - 8, cell.left + 10 };

		HandleControlClick(browser, header, 0, NULL);
	}
	CHECK_EQ(rowItem(browser, 0), 2);

	// clicks: a plain one selects, shift extends, command toggles, two in a row are a double click
	click(browser, 2, kDataBrowserPropertyContentPart, 0);
	CHECK(IsDataBrowserItemSelected(browser, 2));
	click(browser, 4, kDataBrowserPropertyContentPart, shiftKey);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemIsSelected), 3);
	click(browser, 3, kDataBrowserPropertyContentPart, cmdKey);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemIsSelected), 2);
	click(browser, 1, kDataBrowserPropertyContentPart, 0);
	click(browser, 1, kDataBrowserPropertyContentPart, 0);
	CHECK_EQ(g_doubleClicks, 1);
	CHECK_EQ(SetDataBrowserSelectionFlags(browser, kDataBrowserSelectOnlyOne), noErr);
	click(browser, 2, kDataBrowserPropertyContentPart, cmdKey);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemIsSelected), 1);

	// containers: the children are added when the container is opened, and go when it is closed
	CHECK_EQ(SetDataBrowserListViewDisclosureColumn(browser, kName, false), noErr);
	CHECK_EQ(OpenDataBrowserContainer(browser, kContainer), noErr);
	CHECK_EQ(g_opened, 1);
	CHECK_EQ(count(browser, kContainer, false, kDataBrowserItemAnyState), 2);
	CHECK_EQ(count(browser, kDataBrowserNoItem, true, kDataBrowserItemAnyState), 6);
	CHECK_EQ(GetDataBrowserItemState(browser, kContainer, &state), noErr);
	CHECK(state & kDataBrowserContainerIsOpen);
	// the children follow their container in the order of the sort: green before yellow
	{
		DataBrowserTableViewRowIndex parent = 0, child = 0;

		CHECK_EQ(GetDataBrowserTableViewItemRow(browser, kContainer, &parent), noErr);
		CHECK_EQ(GetDataBrowserTableViewItemRow(browser, 42, &child), noErr);
		CHECK_EQ(child, parent + 1);
	}
	CHECK_EQ(CloseDataBrowserContainer(browser, kContainer), noErr);
	CHECK_EQ(g_closed, 1);
	CHECK_EQ(count(browser, kDataBrowserNoItem, true, kDataBrowserItemAnyState), 4);
	// a click on the disclosure triangle opens the container
	click(browser, kContainer, kDataBrowserPropertyDisclosurePart, 0);
	CHECK_EQ(g_opened, 2);

	// scrolling and geometry
	UInt32 top = 0, left = 0;

	CHECK_EQ(SetDataBrowserTableViewRowHeight(browser, 100), noErr);
	CHECK_EQ(RevealDataBrowserItem(browser, 1, kName, kDataBrowserRevealWithoutSelecting), noErr);
	CHECK_EQ(GetDataBrowserScrollPosition(browser, &top, &left), noErr);
	CHECK(top > 0);
	CHECK_EQ(SetDataBrowserScrollPosition(browser, 0, 0), noErr);

	CHECK_EQ(RemoveDataBrowserItems(browser, kDataBrowserNoItem, 1, &two, kDataBrowserItemNoProperty), noErr);
	CHECK_EQ(count(browser, kDataBrowserNoItem, false, kDataBrowserItemAnyState), 3);
	CHECK_EQ(RemoveDataBrowserItems(browser, kDataBrowserNoItem, 0, NULL, kDataBrowserItemNoProperty), noErr);
	CHECK_EQ(count(browser, kDataBrowserNoItem, true, kDataBrowserItemAnyState), 0);

	CHECK_EQ(RemoveDataBrowserTableViewColumn(browser, kName), noErr);
	CHECK_EQ(GetDataBrowserTableViewColumnCount(browser, &columns), noErr);
	CHECK_EQ(columns, 0);

	DisposeControl(browser);
	DisposeWindow(window);

	printf("%s: %d checks, %d failures\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
	return g_failures != 0;
}

#else

int main(void)
{
	printf("PASSED: the Data Browser is 32-bit only\n");
	return 0;
}

#endif
