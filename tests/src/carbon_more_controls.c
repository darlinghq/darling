// Copyright (C) 2026 Lubos Dolezel
//
// The tabs, little arrows, chasing arrows, placard, window header, clock, image well, edit unicode text, round button and
// list box controls (Control Manager Reference; Appearance Manager definition IDs and data tags): made with their Create
// functions and with NewControl, their values, data tags, kinds, part codes and best rectangles.
//
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (the Appearance controls made here are 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const unsigned char pEmpty[] = { 0 }, pAbc[] = { 3, 'a', 'b', 'c' };

static void checkKind(ControlRef c, OSType expected)
{
	ControlKind kind = { 0, 0 };

	CHECK(c != NULL && GetControlKind(c, &kind) == noErr && kind.signature == kControlKindSignatureApple && kind.kind == expected);
}

static void testTabs(WindowRef window)
{
	Rect bounds = { 10, 10, 110, 310 }, content;
	ControlTabEntry entries[3] = { { NULL, CFSTR("One"), true }, { NULL, CFSTR("Two"), true }, { NULL, CFSTR("Three"), false } };
	ControlRef tabs = NULL;
	ControlTabInfoRecV1 info = { kControlTabInfoVersionOne, 0, NULL };
	Boolean enabled = true;
	Size size = 0;

	CHECK(CreateTabsControl(window, &bounds, kControlTabSizeLarge, kThemeTabNorth, 3, entries, &tabs) == noErr);
	checkKind(tabs, kControlKindTabs);
	CHECK(GetControlValue(tabs) == 1);
	CHECK(GetControlMaximum(tabs) == 3);
	SetControlValue(tabs, 2);
	CHECK(GetControlValue(tabs) == 2);
	CHECK(GetControlData(tabs, 2, kControlTabInfoTag, sizeof(info), &info, &size) == noErr);
	CHECK(size == sizeof(info) && info.name != NULL && CFStringCompare(info.name, CFSTR("Two"), 0) == kCFCompareEqualTo);
	if (info.name)
		CFRelease(info.name);
	info.name = CFSTR("Second");
	CHECK(SetControlData(tabs, 2, kControlTabInfoTag, sizeof(info), &info) == noErr);

	ControlTabInfoRec old;

	memset(&old, 0, sizeof(old));
	CHECK(GetControlData(tabs, 2, kControlTabInfoTag, sizeof(old), &old, NULL) == noErr);
	CHECK(old.name[0] == 6 && memcmp(old.name + 1, "Second", 6) == 0);
	CHECK(GetControlData(tabs, 3, kControlTabEnabledFlagTag, sizeof(enabled), &enabled, NULL) == noErr && !enabled);
	CHECK(GetControlData(tabs, 4, kControlTabEnabledFlagTag, sizeof(enabled), &enabled, NULL) != noErr);
	CHECK(GetControlData(tabs, 0, kControlTabContentRectTag, sizeof(content), &content, NULL) == noErr);
	CHECK(content.top > bounds.top && content.left >= bounds.left && content.bottom <= bounds.bottom && content.right <= bounds.right);

	// the number of tabs follows the maximum
	SetControlMaximum(tabs, 4);
	CHECK(GetControlData(tabs, 4, kControlTabEnabledFlagTag, sizeof(enabled), &enabled, NULL) == noErr && enabled);
	DisposeControl(tabs);

	ControlRef made = NewControl(window, &bounds, pEmpty, true, 0, 0, 2, kControlTabSmallNorthProc, 0);

	checkKind(made, kControlKindTabs);
	CHECK(made != NULL && GetControlMaximum(made) == 2 && GetControlValue(made) == 1);
	if (made)
		DisposeControl(made);
}

static void testLittleArrows(WindowRef window)
{
	Rect bounds = { 120, 10, 142, 23 }, best;
	Point up = { 124, 16 }, down = { 138, 16 }, outside = { 200, 200 };
	ControlRef arrows = NULL;
	SInt32 increment = 0;
	SInt16 baseline = 99;

	CHECK(CreateLittleArrowsControl(window, &bounds, 5, 0, 10, 2, &arrows) == noErr);
	checkKind(arrows, kControlKindLittleArrows);
	CHECK(GetControlValue(arrows) == 5 && GetControlMinimum(arrows) == 0 && GetControlMaximum(arrows) == 10);
	CHECK(GetControlData(arrows, 0, kControlLittleArrowsIncrementValueTag, sizeof(increment), &increment, NULL) == noErr && increment == 2);
	increment = 3;
	CHECK(SetControlData(arrows, 0, kControlLittleArrowsIncrementValueTag, sizeof(increment), &increment) == noErr);
	increment = 0;
	CHECK(GetControlData(arrows, 0, kControlLittleArrowsIncrementValueTag, sizeof(increment), &increment, NULL) == noErr && increment == 3);
	CHECK(TestControl(arrows, up) == kControlUpButtonPart);
	CHECK(TestControl(arrows, down) == kControlDownButtonPart);
	CHECK(TestControl(arrows, outside) == kControlNoPart);
	CHECK(GetBestControlRect(arrows, &best, &baseline) == noErr);
	CHECK(best.top == bounds.top && best.left == bounds.left && best.right > best.left && best.bottom > best.top && baseline == 0);
	DisposeControl(arrows);

	ControlRef made = NewControl(window, &bounds, pEmpty, true, 4, 1, 9, kControlLittleArrowsProc, 0);

	checkKind(made, kControlKindLittleArrows);
	CHECK(made != NULL && GetControlValue(made) == 4 && GetControlMinimum(made) == 1 && GetControlMaximum(made) == 9);
	if (made)
		DisposeControl(made);
}

static void testPanes(WindowRef window)
{
	Rect arrowsBounds = { 10, 320, 26, 336 }, placardBounds = { 150, 10, 170, 200 }, headerBounds = { 175, 10, 195, 200 };
	ControlRef arrows = NULL, placard = NULL, header = NULL, child = NULL;
	Boolean animating = false;

	CHECK(CreateChasingArrowsControl(window, &arrowsBounds, &arrows) == noErr);
	checkKind(arrows, kControlKindChasingArrows);
	CHECK(GetControlData(arrows, 0, kControlChasingArrowsAnimatingTag, sizeof(animating), &animating, NULL) == noErr && animating);
	IdleControls(window);
	animating = false;
	CHECK(SetControlData(arrows, 0, kControlChasingArrowsAnimatingTag, sizeof(animating), &animating) == noErr);
	IdleControls(window);

	CHECK(CreatePlacardControl(window, &placardBounds, &placard) == noErr);
	checkKind(placard, kControlKindPlacard);
	CHECK(CreateWindowHeaderControl(window, &headerBounds, false, &header) == noErr);
	checkKind(header, kControlKindWindowHeader);
	CHECK(CreatePushButtonControl(window, &headerBounds, CFSTR("In"), &child) == noErr);
	CHECK(EmbedControl(child, header) == noErr);
	CHECK(SetUpControlBackground(child, 32, true) == noErr);
	DisposeControl(header);
	DisposeControl(placard);
	DisposeControl(arrows);

	ControlRef made = NewControl(window, &placardBounds, pEmpty, true, 0, 0, 0, kControlPlacardProc, 0);

	checkKind(made, kControlKindPlacard);
	if (made)
		DisposeControl(made);
	made = NewControl(window, &headerBounds, pEmpty, true, 0, 0, 0, kControlWindowHeaderProc, 0);
	checkKind(made, kControlKindWindowHeader);
	if (made)
		DisposeControl(made);
	made = NewControl(window, &arrowsBounds, pEmpty, true, 0, 0, 0, kControlChasingArrowsProc, 0);
	checkKind(made, kControlKindChasingArrows);
	if (made)
		DisposeControl(made);
}

static void testClock(WindowRef window)
{
	Rect bounds = { 200, 10, 222, 150 }, best;
	ControlRef clock = NULL;
	LongDateRec date, back;
	SInt16 baseline = 0;

	CHECK(CreateClockControl(window, &bounds, kControlClockTypeHourMinuteSecond, kControlClockNoFlags, &clock) == noErr);
	checkKind(clock, kControlKindClock);
	memset(&date, 0, sizeof(date));
	date.ld.year = 2001;
	date.ld.month = 2;
	date.ld.day = 3;
	date.ld.hour = 4;
	date.ld.minute = 5;
	date.ld.second = 6;
	CHECK(SetControlData(clock, 0, kControlClockLongDateTag, sizeof(date), &date) == noErr);
	memset(&back, 0, sizeof(back));
	CHECK(GetControlData(clock, 0, kControlClockLongDateTag, sizeof(back), &back, NULL) == noErr);
	CHECK(back.ld.year == 2001 && back.ld.month == 2 && back.ld.day == 3 && back.ld.hour == 4 && back.ld.minute == 5 && back.ld.second == 6);
	CHECK(GetBestControlRect(clock, &best, &baseline) == noErr);
	CHECK(best.right > best.left && baseline < 0);
	DisposeControl(clock);

	ControlRef made = NewControl(window, &bounds, pEmpty, true, kControlClockNoFlags, 0, 0, kControlClockDateProc, 0);

	checkKind(made, kControlKindClock);
	if (made)
		DisposeControl(made);
}

static void testContentAndText(WindowRef window)
{
	Rect wellBounds = { 230, 10, 280, 60 }, textBounds = { 230, 70, 252, 250 }, roundBounds = { 260, 70, 280, 90 };
	ControlRef well = NULL, text = NULL, button = NULL;
	ControlButtonContentInfo content = { kControlContentIconSuiteRes, { 128 } }, back = { 0, { 0 } };
	CFStringRef string = NULL;
	ControlFontStyleRec style, stored;

	CHECK(CreateImageWellControl(window, &wellBounds, &content, &well) == noErr);
	checkKind(well, kControlKindImageWell);
	CHECK(GetControlData(well, 0, kControlImageWellContentTag, sizeof(back), &back, NULL) == noErr);
	CHECK(back.contentType == kControlContentIconSuiteRes && back.u.resID == 128);

	CHECK(CreateEditUnicodeTextControl(window, &textBounds, CFSTR("caf\u00e9"), false, NULL, &text) == noErr);
	checkKind(text, kControlKindEditUnicodeText);
	CHECK(GetControlData(text, kControlEditTextPart, kControlEditTextCFStringTag, sizeof(string), &string, NULL) == noErr);
	CHECK(string != NULL && CFStringCompare(string, CFSTR("caf\u00e9"), 0) == kCFCompareEqualTo);
	if (string)
		CFRelease(string);

	memset(&style, 0, sizeof(style));
	style.flags = 1 << 1;
	style.size = 17;
	CHECK(SetControlFontStyle(text, &style) == noErr);
	CHECK(GetControlData(text, 0, kControlFontStyleTag, sizeof(stored), &stored, NULL) == noErr && stored.size == 17);

	CHECK(CreateRoundButtonControl(window, &roundBounds, kControlRoundButtonNormalSize, NULL, &button) == noErr);
	checkKind(button, kControlKindRoundButton);
	DisposeControl(button);
	DisposeControl(text);
	DisposeControl(well);

	ControlRef made = NewControl(window, &textBounds, pAbc, true, 0, 0, 0, kControlEditUnicodeTextProc, 0);

	checkKind(made, kControlKindEditUnicodeText);
	if (made)
		DisposeControl(made);
}

static void testListBox(WindowRef window)
{
	Rect bounds = { 10, 350, 110, 490 };
	ControlRef box = NULL;
	ListHandle list = NULL;
	ListBounds cells;

	CHECK(CreateListBoxControl(window, &bounds, false, 3, 1, false, true, 0, 0, false, NULL, &box) == noErr);
	checkKind(box, kControlKindListBox);
	CHECK(GetControlData(box, 0, kControlListBoxListHandleTag, sizeof(list), &list, NULL) == noErr && list != NULL);
	if (list)
	{
		GetListDataBounds(list, &cells);
		CHECK(cells.bottom - cells.top == 3 && cells.right - cells.left == 1);
		LSetCell("a", 1, (Cell) { 0, 0 }, list);
		// the scroll bar of the list is a view of the list box
		CHECK(GetListVerticalScrollBar(list) != NULL && HIViewGetSuperview(GetListVerticalScrollBar(list)) == box);
	}
	DrawControls(window);
	// disposes of the list and its scroll bar
	DisposeControl(box);

	ControlRef made = NewControl(window, &bounds, pEmpty, true, 0, 0, 0, kControlListBoxProc, 0);

	checkKind(made, kControlKindListBox);
}

int main(void)
{
	WindowRef window = NULL;
	Rect bounds = { 100, 100, 400, 600 };
	ControlRef root = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	CHECK(CreateRootControl(window, &root) == noErr);
	ShowWindow(window);

	testTabs(window);
	testLittleArrows(window);
	testPanes(window);
	testClock(window);
	testContentAndText(window);
	testListBox(window);

	// the list box that is left is disposed of with the window
	DisposeWindow(window);

	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
