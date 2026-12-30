// Copyright (C) 2026 Lubos Dolezel

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(test) do { if (!(test)) { printf("FAIL line %d: %s\n", __LINE__, #test); failures++; } } while (0)

// Rows of the control's picture that have something darker than the white of a text box, scroll bar left aside
static size_t inkedRows(ControlRef control)
{
	CGImageRef image = NULL;
	HIRect frame;
	if (HIViewCreateOffscreenImage(control, 0, &frame, &image) != noErr || !image)
		return 0;
	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image), rows = 0;
	uint8_t* pixels = calloc(height, width);
	CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
	CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width, gray, kCGImageAlphaNone);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	for (size_t y = 0; y < height; y++)
		for (size_t x = 0; x + 20 < width; x++)
			if (pixels[y * width + x] < 128)
			{
				rows++;
				break;
			}
	CGContextRelease(context);
	CGColorSpaceRelease(gray);
	CGImageRelease(image);
	free(pixels);
	return rows;
}

static void test_bevel(WindowRef window, const Rect* box)
{
	ControlRef button = NULL;
	MenuRef menu = NULL, readMenu = NULL;
	IconTransformType transform;
	ControlButtonGraphicAlignment graphic;
	ControlButtonTextAlignment text;
	ControlButtonTextPlacement placement;
	Point offset;
	SInt16 textOffset;
	Size size;

	CHECK(CreateNewMenu(321, 0, &menu) == noErr);
	if (!menu)
		return;
	InsertMenu(menu, -1);
	CHECK(CreateBevelButtonControl(window, box, CFSTR("Button"), kControlBevelButtonNormalBevel, 0, NULL,
		321, 0, kControlBevelButtonMenuOnRight, &button) == noErr);
	if (button)
	{
		CHECK(GetBevelButtonMenuHandle(button, &readMenu) == noErr && readMenu == menu);
		CHECK(SetBevelButtonTransform(button, kTransformSelected) == noErr);
		CHECK(GetControlDataSize(button, 0, kControlBevelButtonTransformTag, &size) == noErr && size == sizeof(transform));
		CHECK(GetControlData(button, 0, kControlBevelButtonTransformTag, sizeof(transform) - 1, &transform, &size) == errDataSizeMismatch);
		CHECK(GetControlData(button, 0, kControlBevelButtonTransformTag, sizeof(transform), &transform, &size) == noErr);
		CHECK(transform == kTransformSelected);

		CHECK(SetBevelButtonGraphicAlignment(button, kControlBevelButtonAlignRight, -2, 4) == noErr);
		CHECK(GetControlData(button, 0, kControlBevelButtonGraphicAlignTag, sizeof(graphic), &graphic, NULL) == noErr);
		CHECK(graphic == kControlBevelButtonAlignRight);
		CHECK(GetControlData(button, 0, kControlBevelButtonGraphicOffsetTag, sizeof(offset), &offset, NULL) == noErr);
		CHECK(offset.h == -2 && offset.v == 4);

		CHECK(SetBevelButtonTextAlignment(button, kControlBevelButtonAlignTextFlushRight, 5) == noErr);
		CHECK(GetControlData(button, 0, kControlBevelButtonTextAlignTag, sizeof(text), &text, NULL) == noErr);
		CHECK(text == kControlBevelButtonAlignTextFlushRight);
		CHECK(GetControlData(button, 0, kControlBevelButtonTextOffsetTag, sizeof(textOffset), &textOffset, NULL) == noErr);
		CHECK(textOffset == 5);

		CHECK(SetBevelButtonTextPlacement(button, kControlBevelButtonPlaceAboveGraphic) == noErr);
		CHECK(GetControlData(button, 0, kControlBevelButtonTextPlaceTag, sizeof(placement), &placement, NULL) == noErr);
		CHECK(placement == kControlBevelButtonPlaceAboveGraphic);
		CHECK(SetBevelButtonTextPlacement(NULL, placement) != noErr);
		DisposeControl(button);
	}
	DeleteMenu(321);
	ReleaseMenu(menu);
}

static void test_browser(WindowRef window, const Rect* box)
{
	ControlRef browser = NULL;
	DataBrowserListViewColumnDesc column = { 0 };
	DataBrowserPropertyFlags flags = 0;
	DataBrowserTableViewColumnIndex position = 1;
	DataBrowserListViewHeaderDesc header = { 0 };
	Rect inset = { 2, 1, 4, 3 }, actual;
	Boolean state;
	DataBrowserItemID item = 11, target = 0;

	CHECK(CreateDataBrowserControl(window, box, kDataBrowserListView, &browser) == noErr);
	if (!browser)
		return;
	column.propertyDesc.propertyID = 'col1';
	column.propertyDesc.propertyType = kDataBrowserTextType;
	CHECK(AddDataBrowserListViewColumn(browser, &column, kDataBrowserListViewAppendColumn) == noErr);
	column.propertyDesc.propertyID = 'col2';
	CHECK(AddDataBrowserListViewColumn(browser, &column, kDataBrowserListViewAppendColumn) == noErr);
	CHECK(SetDataBrowserTableViewColumnPosition(browser, 'col2', 0) == noErr);
	CHECK(GetDataBrowserTableViewColumnPosition(browser, 'col2', &position) == noErr && position == 0);
	CHECK(GetDataBrowserTableViewColumnPosition(browser, 'miss', &position) != noErr);

	CHECK(SetDataBrowserPropertyFlags(browser, 'col1', kDataBrowserListViewSortableColumn) == noErr);
	CHECK(GetDataBrowserPropertyFlags(browser, 'col1', &flags) == noErr && flags == kDataBrowserListViewSortableColumn);
	header.titleString = CFSTR("Name");
	header.minimumWidth = 12;
	CHECK(SetDataBrowserListViewHeaderDesc(browser, 'col1', &header) == noErr);
	header.titleString = NULL;
	CHECK(GetDataBrowserListViewHeaderDesc(browser, 'col1', &header) == noErr);
	CHECK(header.minimumWidth == 12 && header.titleString && CFEqual(header.titleString, CFSTR("Name")));

	CHECK(SetDataBrowserListViewUsePlainBackground(browser, false) == noErr);
	CHECK(GetDataBrowserListViewUsePlainBackground(browser, &state) == noErr && !state);
	CHECK(SetDataBrowserActiveItems(browser, false) == noErr);
	CHECK(GetDataBrowserActiveItems(browser, &state) == noErr && !state);
	CHECK(SetDataBrowserScrollBarInset(browser, &inset) == noErr);
	CHECK(GetDataBrowserScrollBarInset(browser, &actual) == noErr && EqualRect(&actual, &inset));
	CHECK(AddDataBrowserItems(browser, kDataBrowserNoItem, 1, &item, kDataBrowserItemNoProperty) == noErr);
	CHECK(SetDataBrowserTarget(browser, item) == noErr);
	CHECK(GetDataBrowserTarget(browser, &target) == noErr && target == item);
	CHECK(SetDataBrowserTarget(browser, item + 1) != noErr);
	Boolean columns, rows;
	UInt16 height;
	UInt32 pathLength;
	DataBrowserPropertyType displayType;
	Handle path = NewHandle(0);

	CHECK(SetDataBrowserTableViewGeometry(browser, true, true) == noErr);
	CHECK(GetDataBrowserTableViewGeometry(browser, &columns, &rows) == noErr && columns && rows);
	CHECK(SetDataBrowserTableViewItemRowHeight(browser, item, 31) == noErr);
	CHECK(GetDataBrowserTableViewItemRowHeight(browser, item, &height) == noErr && height == 31);
	CHECK(SetDataBrowserTableViewItemRowHeight(browser, item, 0) != noErr);
	if (path)
	{
		CHECK(GetDataBrowserColumnViewPath(browser, path) != noErr);
		DisposeHandle(path);
	}
	CHECK(GetDataBrowserColumnViewPathLength(browser, &pathLength) == errDataNotSupported);
	CHECK(SetDataBrowserColumnViewPath(browser, 1, &item) != noErr);
	CHECK(SetDataBrowserColumnViewDisplayType(browser, kDataBrowserTextType) != noErr);
	CHECK(GetDataBrowserColumnViewDisplayType(browser, &displayType) != noErr);

	CHECK(GetDataBrowserItemDataMinimum(NULL, NULL) != noErr && SetDataBrowserItemDataMinimum(NULL, 0) != noErr);
	CHECK(GetDataBrowserItemDataMaximum(NULL, NULL) != noErr && SetDataBrowserItemDataMaximum(NULL, 0) != noErr);
	CHECK(GetDataBrowserItemDataMenuRef(NULL, NULL) != noErr && SetDataBrowserItemDataMenuRef(NULL, NULL) != noErr);
	CHECK(GetDataBrowserItemDataRGBColor(NULL, NULL) != noErr && SetDataBrowserItemDataRGBColor(NULL, NULL) != noErr);
	CHECK(GetDataBrowserItemDataDrawState(NULL, NULL) != noErr && SetDataBrowserItemDataDrawState(NULL, 0) != noErr);
	CHECK(GetDataBrowserItemDataIconTransform(NULL, NULL) != noErr && SetDataBrowserItemDataIconTransform(NULL, 0) != noErr);
	CHECK(GetDataBrowserItemDataLongDateTime(NULL, NULL) != noErr && SetDataBrowserItemDataLongDateTime(NULL, NULL) != noErr);
}

static OSStatus cellText(ControlRef browser, DataBrowserItemID item, DataBrowserPropertyID property,
	DataBrowserItemDataRef data, Boolean set)
{
	if (property == kDataBrowserItemIsEditableProperty)
		return SetDataBrowserItemDataBooleanValue(data, true);
	if (property == 'txt1')
	{
		if (!set)
			return SetDataBrowserItemDataText(data, CFSTR("Editable cell"));
		CFStringRef text;
		OSStatus status = GetDataBrowserItemDataText(data, &text);
		if (status == noErr && text)
			CFRelease(text);
		return status;
	}
	return errDataBrowserPropertyNotSupported;
}

static void test_browser_state(WindowRef window, const Rect* bounds)
{
	ControlRef browser = NULL;
	CHECK(CreateDataBrowserControl(window, bounds, kDataBrowserListView, &browser) == noErr);
	if (!browser)
		return;
	DataBrowserCallbacks callbacks;
	InitializeDataBrowserCallbacks(&callbacks, kDataBrowserLatestCallbacks);
	callbacks.u.v1.itemDataCallback = NewDataBrowserItemDataUPP(cellText);
	CHECK(SetDataBrowserCallbacks(browser, &callbacks) == noErr);
	DataBrowserListViewColumnDesc column = { 0 };
	column.propertyDesc.propertyID = 'txt1';
	column.propertyDesc.propertyType = kDataBrowserTextType;
	column.propertyDesc.propertyFlags = kDataBrowserPropertyIsEditable;
	column.headerBtnDesc.titleString = CFSTR("Text");
	column.headerBtnDesc.maximumWidth = 500;
	CHECK(AddDataBrowserListViewColumn(browser, &column, kDataBrowserListViewAppendColumn) == noErr);
	DataBrowserItemID items[] = { 21, 22 };
	CHECK(AddDataBrowserItems(browser, kDataBrowserNoItem, 2, items, kDataBrowserItemNoProperty) == noErr);
	CHECK(AutoSizeDataBrowserListViewColumns(browser) == noErr);
	CHECK(SetDataBrowserTableViewItemRow(browser, items[1], 0) == noErr);
	DataBrowserItemID item;
	CHECK(GetDataBrowserTableViewItemID(browser, 0, &item) == noErr && item == items[1]);
	CHECK(SetDataBrowserTableViewItemRow(browser, 999, 0) != noErr);
	CHECK(MoveDataBrowserSelectionAnchor(browser, kDataBrowserSelectionAnchorDown, false) == noErr);

	Boolean useDefault;
	float value;
	CHECK(DataBrowserGetMetric(browser, kDataBrowserMetricCellContentInset, &useDefault, &value) == noErr && useDefault && value == 12);
	CHECK(DataBrowserSetMetric(browser, kDataBrowserMetricCellContentInset, false, 8) == noErr);
	CHECK(DataBrowserGetMetric(browser, kDataBrowserMetricCellContentInset, &useDefault, &value) == noErr);
	CHECK(!useDefault && value == 8);
	CHECK(DataBrowserSetMetric(browser, kDataBrowserMetricCellContentInset, true, 0) == noErr);
	CHECK(DataBrowserGetMetric(browser, kDataBrowserMetricCellContentInset, &useDefault, &value) == noErr && useDefault);

	DataBrowserCustomCallbacks custom = { .version = kDataBrowserLatestCustomCallbacks };
	CHECK(InitDataBrowserCustomCallbacks(&custom) == noErr);
	CHECK(SetDataBrowserCustomCallbacks(browser, &custom) == noErr);
	CHECK(GetDataBrowserCustomCallbacks(browser, &custom) == noErr && custom.u.v1.drawItemCallback == NULL);
	DataBrowserTableViewHiliteStyle hilite;
	CHECK(GetDataBrowserTableViewHiliteStyle(browser, &hilite) == noErr && hilite == kDataBrowserTableViewMinimalHilite);
	CHECK(SetDataBrowserTableViewHiliteStyle(browser, kDataBrowserTableViewFillHilite) == noErr);
	CHECK(GetDataBrowserTableViewHiliteStyle(browser, &hilite) == noErr && hilite == kDataBrowserTableViewFillHilite);

	CFDictionaryRef saved = NULL;
	CHECK(SetDataBrowserTableViewNamedColumnWidth(browser, 'txt1', 140) == noErr);
	CHECK(GetDataBrowserUserState(browser, &saved) == noErr && saved);
	if (saved)
	{
		UInt16 width;
		CHECK(CFDictionaryContainsKey(saved, CFSTR("SORTCOL")) && CFDictionaryContainsKey(saved, CFSTR("COLUMNS")) &&
			CFDictionaryContainsKey(saved, CFSTR("SORTDIR")) && CFDictionaryContainsKey(saved, CFSTR("COLWIDS")));
		CHECK(SetDataBrowserUserState(browser, NULL) == paramErr);
		CHECK(SetDataBrowserTableViewNamedColumnWidth(browser, 'txt1', 160) == noErr);
		CHECK(SetDataBrowserUserState(browser, saved) == noErr);
		CHECK(GetDataBrowserTableViewNamedColumnWidth(browser, 'txt1', &width) == noErr && width == 140);
		CFRelease(saved);
	}

	DataBrowserPropertyID property;
	CFStringRef none = NULL;
	CHECK(GetDataBrowserEditItem(browser, &item, &property) == noErr && item == 0 && property == 0);
	CHECK(CopyDataBrowserEditText(browser, &none) == errDataNotSupported && none == NULL);
	CHECK(SetDataBrowserEditItem(browser, items[1], 'txt1') == noErr);
	CHECK(GetDataBrowserEditItem(browser, &item, &property) == noErr && item == items[1] && property == 'txt1');
	CHECK(SetDataBrowserEditText(browser, CFSTR("Changed")) == noErr);
	CFStringRef copy = NULL;
	CHECK(CopyDataBrowserEditText(browser, &copy) == noErr && copy && CFEqual(copy, CFSTR("Changed")));
	if (copy)
		CFRelease(copy);
	CFMutableStringRef text = CFStringCreateMutable(NULL, 0);
	if (text)
	{
		CHECK(GetDataBrowserEditText(browser, text) == noErr && CFEqual(text, CFSTR("Changed")));
		CFRelease(text);
	}
	CHECK(EnableDataBrowserEditCommand(browser, kDataBrowserEditMsgSelectAll));
	CHECK(ExecuteDataBrowserEditCommand(browser, kDataBrowserEditMsgSelectAll) == noErr);
	CHECK(SetDataBrowserEditItem(browser, kDataBrowserNoItem, kDataBrowserItemNoProperty) == noErr);

	DataBrowserAccessibilityItemInfo info = { .version = 0,
		.u.v0 = { kDataBrowserNoItem, items[1], 'txt1', kDataBrowserPropertyEnclosingPart } };
	AXUIElementRef element = AXUIElementCreateWithDataBrowserAndItemInfo(browser, &info);
	CHECK(element);
	if (element)
	{
		DataBrowserAccessibilityItemInfo result;
		CHECK(AXUIElementGetDataBrowserItemInfo(element, browser, 0, &result) == noErr);
		CHECK(result.version == 0 && result.u.v0.item == info.u.v0.item && result.u.v0.columnProperty == 'txt1');
		CFRelease(element);
	}
	CHECK(AXUIElementCreateWithDataBrowserAndItemInfo(browser, NULL) == NULL);
	CHECK(AXUIElementGetDataBrowserItemInfo(NULL, browser, 0, &info) != noErr);
	DisposeControl(browser);
	DisposeDataBrowserItemDataUPP(callbacks.u.v1.itemDataCallback);
}

static void test_scrolling_resource(WindowRef window, const Rect* bounds)
{
	char path[] = "/tmp/carbon-scroll-XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	if (fd < 0)
		return;
	close(fd);
	FSRef ref;
	FSSpec spec;
	OSStatus status = FSPathMakeRef((const UInt8*) path, &ref, NULL);
	if (status == noErr)
		status = FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, &spec, NULL);
	CHECK(status == noErr);
	if (status == noErr)
	{
		ResFileRefNum previous = CurResFile();
		FSpCreateResFile(&spec, 'test', 'rsrc', smSystemScript);
		ResFileRefNum file = FSpOpenResFile(&spec, fsRdWrPerm);
		CHECK(file != -1);
		if (file != -1)
		{
			UseResFile(file);
			const char sample[] = "A first paragraph that is much longer than the box of this test is wide, so that it has to be "
				"wrapped and run over several lines of the box.";
			Handle text = NewHandle(sizeof(sample) - 1);
			CHECK(text);
			if (text)
			{
				memcpy(*text, sample, sizeof(sample) - 1);
				AddResource(text, 'TEXT', 32123, (ConstStr255Param) "\0");
				CHECK(ResError() == noErr);
				if (ResError() == noErr)
				{
					ControlRef scroller = NULL;
					CHECK(CreateScrollingTextBoxControl(window, bounds, 32123, false, 60, 10, 2, &scroller) == noErr);
					if (scroller)
					{
						ControlKind kind;
						UInt32 delay = 0;
						CHECK(GetControlKind(scroller, &kind) == noErr && kind.kind == kControlKindScrollingTextBox);
						CHECK(GetControlData(scroller, kControlEntireControl, kControlScrollTextBoxDelayBeforeAutoScrollTag,
							sizeof(delay), &delay, NULL) == noErr && delay == 60);
						// a long line is wrapped: there is ink below the first line of the box
						CHECK(inkedRows(scroller) > 20);
						DisposeControl(scroller);
					}
				}
				else
					DisposeHandle(text);
			}
			CloseResFile(file);
			UseResFile(previous);
		}
	}
	unlink(path);
}

static void test_constructors(WindowRef window, const Rect* bounds)
{
	ControlRef group = NULL, popup = NULL, arrow = NULL, push = NULL, radio = NULL, scroller = NULL;
	ControlButtonContentInfo icon = { .contentType = kControlContentIconSuiteRes, .u.resID = 128 };
	ControlKind kind;
	CHECK(CreateCheckGroupBoxControl(window, bounds, CFSTR("Checked"), 1, true, true, &group) == noErr);
	if (group)
	{
		Rect title;
		Size actual;
		CHECK(GetControlKind(group, &kind) == noErr && kind.kind == kControlKindCheckGroupBox);
		CHECK(GetControl32BitValue(group) == 1);
		CHECK(GetControl32BitMinimum(group) == 0 && GetControl32BitMaximum(group) == 2);
		CHECK(GetControlData(group, kControlEntireControl, kControlGroupBoxTitleRectTag, sizeof(title), &title, &actual) == noErr);
		CHECK(actual == sizeof(title) && !EmptyRect(&title));
		CHECK(GetControlData(group, kControlEntireControl, kControlGroupBoxTitleRectTag, 1, &title, NULL) != noErr);
	}
	CHECK(CreatePopupGroupBoxControl(window, bounds, CFSTR("Open"), false, 32124, false, 30, 0, 0, &popup) == resNotFound);
	CHECK(CreatePopupGroupBoxControl(window, bounds, CFSTR("Open"), false, -12345, false, 30, 0, 0, &popup) == noErr);
	if (popup)
		CHECK(GetControlKind(popup, &kind) == noErr && kind.kind == kControlKindPopupGroupBox);
	CHECK(CreatePopupArrowControl(window, bounds, kControlPopupArrowOrientationNorth, kControlPopupArrowSizeSmall, &arrow) == noErr);
	if (arrow)
		CHECK(GetControlKind(arrow, &kind) == noErr && kind.kind == kControlKindPopupArrow);
	CHECK(CreatePushButtonWithIconControl(window, bounds, CFSTR("Go"), &icon, kControlPushButtonIconOnRight, &push) == noErr);
	if (push)
		CHECK(GetControlKind(push, &kind) == noErr && kind.kind == kControlKindPushIconButton);
	CHECK(CreateRadioGroupControl(window, bounds, &radio) == noErr);
	if (radio)
	{
		CHECK(GetControlKind(radio, &kind) == noErr && kind.kind == kControlKindRadioGroup);
		CHECK(GetControl32BitMinimum(radio) == -1 && GetControl32BitMaximum(radio) == 0);
	}
	CHECK(CreateScrollingTextBoxControl(window, NULL, 0, false, 0, 1, 1, &scroller) != noErr);
}

int main(void)
{
	const Rect bounds = { 60, 60, 360, 460 }, box = { 8, 8, 160, 260 };
	WindowRef window = NULL;
	ControlRef root = NULL, tabs = NULL, disclosure = NULL, relevance = NULL;
	ControlTabEntry entries[] = { { NULL, CFSTR("One"), true }, { NULL, CFSTR("Two"), true } };

	CHECK(CreateNewWindow(kDocumentWindowClass, 0, &bounds, &window) == noErr);
	if (!window)
		return 1;
	CreateRootControl(window, &root);
	test_bevel(window, &box);
	test_browser(window, &box);
	test_browser_state(window, &box);
	test_constructors(window, &box);
	test_scrolling_resource(window, &box);
	CHECK(CreateRelevanceBarControl(window, &box, 42, 0, 100, &relevance) == noErr);
	if (relevance)
		CHECK(GetControl32BitValue(relevance) == 42 && GetControl32BitMaximum(relevance) == 100);

	CHECK(CreateDisclosureButtonControl(window, &box, 1, true, &disclosure) == noErr);
	if (disclosure)
	{
		SInt16 last = 9;

		CHECK(SetDisclosureTriangleLastValue(disclosure, 0) == noErr);
		CHECK(GetControlData(disclosure, 0, kControlTriangleLastValueTag, sizeof(last), &last, NULL) == noErr && last == 0);
	}

	CHECK(CreateTabsControl(window, &box, kControlTabSizeLarge, kThemeTabNorth, 2, entries, &tabs) == noErr);
	if (tabs)
	{
		Rect content;
		Boolean enabled = true;

		CHECK(GetTabContentRect(tabs, &content) == noErr && content.top > box.top);
		CHECK(SetTabEnabled(tabs, 2, false) == noErr);
		CHECK(GetControlData(tabs, 2, kControlTabEnabledFlagTag, sizeof(enabled), &enabled, NULL) == noErr && !enabled);
		CHECK(SetTabEnabled(tabs, 3, true) != noErr);
	}
	DisposeWindow(window);
	if (!failures)
		puts("PASS carbon_cb_control_definitions");
	return failures != 0;
}
