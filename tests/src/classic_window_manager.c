// Copyright (C) 2026 Lubos Dolezel
//
// The classic Window Manager (32-bit): NewWindow() and NewCWindow() with the window definition IDs, GetWindowKind(),
// GetWindowRegion(), FindWindow(), GetFrontWindowOfClass(), IsWindowUpdatePending(), window groups, the content color,
// PinRect() and GetGrayRgn(). Contract: Window Manager Reference (deprecated functions and constants); the values
// that the reference leaves open are those a window made by NewWindow() reports on Mojave 10.14.4 i386 (marked
// QUIRK in the sources). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void expectAttributes(short proc, Boolean goAway, WindowClass cls, WindowAttributes attributes, int line)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, proc, (WindowRef) -1, goAway, 0);
	WindowClass gotClass = 0;
	WindowAttributes gotAttributes = 0;

	if (!window) {
		printf("FAIL %d: NewWindow(%d) is NULL\n", line, proc);
		g_failures++;
		return;
	}
	GetWindowClass(window, &gotClass);
	GetWindowAttributes(window, &gotAttributes);
	if (gotClass != cls || gotAttributes != attributes) {
		printf("FAIL %d: proc %d go %d: class %d attributes %#x, expected %d %#x\n", line, proc, goAway, (int) gotClass, (unsigned) gotAttributes, (int) cls, (unsigned) attributes);
		g_failures++;
	}
	DisposeWindow(window);
}
#define EXPECT(proc, go, cls, attrs) expectAttributes(proc, go, cls, attrs, __LINE__)

static void test_classic_window_definitions(void)
{
	// The attributes are those of the window definition, plus the ones every window of the class has
	// (the window menu for a document, hiding when the application is in the background for a floating window)
	EXPECT(documentProc, false, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute);
	EXPECT(documentProc, true, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute | kWindowCloseBoxAttribute);
	EXPECT(noGrowDocProc, false, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute);
	EXPECT(zoomDocProc, true, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowResizableAttribute | kWindowFullZoomAttribute | kWindowCloseBoxAttribute);
	EXPECT(zoomNoGrow, false, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowFullZoomAttribute);
	EXPECT(dBoxProc, true, kModalWindowClass, 0);
	EXPECT(plainDBox, false, kPlainWindowClass, 0);
	EXPECT(altDBoxProc, false, kAltPlainWindowClass, 0);
	EXPECT(movableDBoxProc, true, kMovableModalWindowClass, 0);
	EXPECT(floatProc, false, kFloatingWindowClass, kWindowHideOnSuspendAttribute);
	EXPECT(floatProc, true, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowCloseBoxAttribute);
	EXPECT(floatGrowProc, false, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowResizableAttribute);
	EXPECT(floatZoomProc, false, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowFullZoomAttribute);
	EXPECT(floatSideProc, false, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowSideTitlebarAttribute);
	EXPECT(floatSideZoomGrowProc, true, kFloatingWindowClass, kWindowHideOnSuspendAttribute | kWindowSideTitlebarAttribute | kWindowFullZoomAttribute | kWindowResizableAttribute | kWindowCloseBoxAttribute);
	EXPECT(1024, true, kDocumentWindowClass, kWindowInWindowMenuAttribute | kWindowCollapseBoxAttribute | kWindowCloseBoxAttribute);
	EXPECT(1088, false, kSheetWindowClass, kWindowDoesNotCycleAttribute);

	// A definition that does not exist makes no window
	Rect bounds = { 100, 100, 300, 400 };
	CHECK(NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, rDocProc, (WindowRef) -1, false, 0) == NULL);
	CHECK(NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, 18, (WindowRef) -1, false, 0) == NULL);
}

static void test_classic_window_properties(void)
{
	Rect bounds = { 100, 100, 300, 400 }, got;
	WindowRef window = NewCWindow(NULL, &bounds, (ConstStr255Param) "\5Hello", false, zoomDocProc, (WindowRef) -1, true, (SRefCon) 77);
	CFStringRef title = NULL;

	CHECK(window != NULL);
	if (!window)
		return;
	CHECK(GetWRefCon(window) == 77);
	CHECK(!IsWindowVisible(window));
	CHECK(GetWindowKind(window) == userKind);
	SetWindowKind(window, 99);
	CHECK(GetWindowKind(window) == 99);
	CHECK(CopyWindowTitleAsCFString(window, &title) == noErr && title && CFStringCompare(title, CFSTR("Hello"), 0) == kCFCompareEqualTo);
	if (title)
		CFRelease(title);
	SetWTitle(window, (ConstStr255Param) "\2Hi");
	CHECK(CopyWindowTitleAsCFString(window, &title) == noErr && title && CFStringCompare(title, CFSTR("Hi"), 0) == kCFCompareEqualTo);
	if (title)
		CFRelease(title);

	// The content is the rectangle that was given, the title bar is above it
	CHECK(GetWindowBounds(window, kWindowContentRgn, &got) == noErr && EqualRect(&got, &bounds));
	CHECK(GetWindowBounds(window, kWindowStructureRgn, &got) == noErr && got.top == 78 && got.left == 100 && got.bottom == 300 && got.right == 400);

	// A window that is shown has to be drawn
	CHECK(!IsWindowUpdatePending(window));
	ShowWindow(window);
	CHECK(IsWindowUpdatePending(window));

	// The class lookup, with and without the visible ones only
	CHECK(GetFrontWindowOfClass(kDocumentWindowClass, true) == window);
	HideWindow(window);
	CHECK(GetFrontWindowOfClass(kDocumentWindowClass, true) == NULL);
	CHECK(GetFrontWindowOfClass(kDocumentWindowClass, false) == window);
	CHECK(GetFrontWindowOfClass(kFloatingWindowClass, false) == NULL);

	// The color of the content: white until it is set
	RGBColor color = { 1, 2, 3 }, set = { 0x1111, 0x2222, 0x3333 };
	CHECK(GetWindowContentColor(window, &color) == noErr && color.red == 0xFFFF && color.green == 0xFFFF && color.blue == 0xFFFF);
	CHECK(SetWindowContentColor(window, &set) == noErr);
	CHECK(GetWindowContentColor(window, &color) == noErr && color.red == 0x1111 && color.blue == 0x3333);
	CHECK(GetWindowContentColor(NULL, &color) == errInvalidWindowPtr);

	CHECK(HIWindowFlush(window) == noErr);
	CHECK(HIWindowFlush(NULL) == errInvalidWindowPtr);
	DisposeWindow(window);
}

static void rectOfRegion(WindowRef window, WindowRegionCode code, OSStatus expected, Rect* out, int line)
{
	RgnHandle region = NewRgn();
	OSStatus status = GetWindowRegion(window, code, region);

	if (status != expected) {
		printf("FAIL %d: region %d status %d, expected %d\n", line, code, (int) status, (int) expected);
		g_failures++;
	}
	GetRegionBounds(region, out);
	DisposeRgn(region);
}

static void test_classic_window_regions(void)
{
	Rect bounds = { 100, 100, 300, 400 }, r;
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, zoomDocProc, (WindowRef) -1, true, 0);

	CHECK(window != NULL);
	if (!window)
		return;
	rectOfRegion(window, kWindowTitleBarRgn, noErr, &r, __LINE__);
	CHECK(r.top == 78 && r.left == 100 && r.bottom == 100 && r.right == 400);
	rectOfRegion(window, kWindowDragRgn, noErr, &r, __LINE__);
	CHECK(r.top == 78 && r.bottom == 100);
	rectOfRegion(window, kWindowCloseBoxRgn, noErr, &r, __LINE__);
	CHECK(r.top == 82 && r.left == 107 && r.bottom == 98 && r.right == 121);
	rectOfRegion(window, kWindowCollapseBoxRgn, noErr, &r, __LINE__);
	CHECK(r.top == 82 && r.left == 127 && r.bottom == 98 && r.right == 141);
	rectOfRegion(window, kWindowZoomBoxRgn, noErr, &r, __LINE__);
	CHECK(r.top == 82 && r.left == 147 && r.bottom == 98 && r.right == 161);
	rectOfRegion(window, kWindowGrowRgn, noErr, &r, __LINE__);
	CHECK(r.top == 285 && r.left == 385 && r.bottom == 300 && r.right == 400);
	rectOfRegion(window, kWindowTitleProxyIconRgn, noErr, &r, __LINE__);
	CHECK(EmptyRect(&r));
	rectOfRegion(window, kWindowStructureRgn, noErr, &r, __LINE__);
	CHECK(r.top == 78 && r.bottom == 300);
	rectOfRegion(window, kWindowContentRgn, noErr, &r, __LINE__);
	CHECK(EqualRect(&r, &bounds));
	rectOfRegion(window, kWindowGlobalPortRgn, noErr, &r, __LINE__);
	CHECK(EqualRect(&r, &bounds));
	// A new window has all of its content to be drawn
	rectOfRegion(window, kWindowUpdateRgn, noErr, &r, __LINE__);
	CHECK(EqualRect(&r, &bounds));
	rectOfRegion(window, 4, errWindowRegionCodeInvalid, &r, __LINE__);
	rectOfRegion(window, 9, errWindowRegionCodeInvalid, &r, __LINE__);
	CHECK(GetWindowRegion(NULL, kWindowContentRgn, NewRgn()) == errInvalidWindowPtr);
	CHECK(GetWindowRegion(window, kWindowContentRgn, NULL) == paramErr);
	DisposeWindow(window);

	// A window that cannot be resized has no grow region; a modal dialog has no title bar
	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, noGrowDocProc, (WindowRef) -1, false, 0);
	rectOfRegion(window, kWindowGrowRgn, errWindowRegionCodeInvalid, &r, __LINE__);
	DisposeWindow(window);
	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, dBoxProc, (WindowRef) -1, false, 0);
	rectOfRegion(window, kWindowTitleBarRgn, noErr, &r, __LINE__);
	CHECK(EmptyRect(&r));
	rectOfRegion(window, kWindowStructureRgn, noErr, &r, __LINE__);
	CHECK(EqualRect(&r, &bounds));
	DisposeWindow(window);
}

static WindowPartCode part(WindowRef* found, short v, short h)
{
	Point where = { v, h };

	return FindWindow(where, found);
}

static void test_classic_find_window(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, zoomDocProc, (WindowRef) -1, true, 0), found = (WindowRef) 1;

	CHECK(window != NULL);
	if (!window)
		return;
	CHECK(part(&found, 200, 200) == inContent && found == window);
	CHECK(part(&found, 100, 100) == inContent && found == window);
	// The title bar: the boxes, then the drag region, with the corners rounded off
	CHECK(part(&found, 90, 110) == inGoAway && found == window);
	CHECK(part(&found, 90, 130) == inCollapseBox);
	CHECK(part(&found, 90, 150) == inZoomOut);
	CHECK(part(&found, 90, 124) == inDrag);
	CHECK(part(&found, 90, 300) == inDrag);
	CHECK(part(&found, 99, 100) == inDrag);
	CHECK(part(&found, 78, 150) == inDrag);
	CHECK(part(&found, 78, 100) == inDesk && found == NULL);
	CHECK(part(&found, 79, 100) == inDesk && found == NULL);
	// The grow box is the bottom right corner of the content
	CHECK(part(&found, 299, 399) == inGrow);
	CHECK(part(&found, 285, 385) == inGrow);
	CHECK(part(&found, 284, 385) == inContent);
	// Outside every window: no part, no window
	CHECK(part(&found, 10, 10) == inDesk && found == NULL);
	CHECK(part(&found, 300, 200) == inDesk && found == NULL);
	CHECK(FindWindow((Point) { 200, 200 }, NULL) == inContent);
	HideWindow(window);
	CHECK(part(&found, 200, 200) == inDesk && found == NULL);
	DisposeWindow(window);

	// A window without the zoom attribute has a zoom box that does nothing, and one without a close box likewise
	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, documentProc, (WindowRef) -1, false, 0);
	CHECK(part(&found, 90, 150) == inStructure && found == window);
	CHECK(part(&found, 90, 110) == inStructure);
	CHECK(part(&found, 90, 130) == inCollapseBox);
	DisposeWindow(window);

	// A modal dialog and a plain window are all content, the frame of a plain one included
	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, dBoxProc, (WindowRef) -1, false, 0);
	CHECK(part(&found, 100, 100) == inContent && found == window);
	DisposeWindow(window);
	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, plainDBox, (WindowRef) -1, false, 0);
	CHECK(part(&found, 99, 99) == inContent && found == window);
	CHECK(part(&found, 98, 99) == inDesk && found == NULL);
	DisposeWindow(window);

	// The window in front is the one that is found
	WindowRef back = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", true, noGrowDocProc, (WindowRef) -1, false, 0);
	WindowRef front = NewWindow(NULL, &(Rect) { 150, 150, 350, 450 }, (ConstStr255Param) "\1t", true, noGrowDocProc, (WindowRef) -1, false, 0);
	CHECK(part(&found, 200, 200) == inContent && found == front);
	SendBehind(front, back);
	CHECK(part(&found, 200, 200) == inContent && found == back);
	DisposeWindow(front);
	DisposeWindow(back);
}

// SendBehind of the active window: it is no longer active, and the window that comes to the front is (Inside Macintosh volume I and
// Macintosh Toolbox Essentials, Window Manager, SendBehind); sending a window that is not active behind another changes neither
static void test_classic_send_behind_activation(void)
{
	WindowRef back = NewWindow(NULL, &(Rect) { 100, 100, 300, 400 }, (ConstStr255Param) "\1b", true, documentProc, (WindowRef) -1, false, 0);
	WindowRef front = NewWindow(NULL, &(Rect) { 150, 150, 350, 450 }, (ConstStr255Param) "\1f", true, documentProc, (WindowRef) -1, false, 0);

	CHECK(back != NULL && front != NULL);
	if (!back || !front)
		return;
	SelectWindow(front);
	CHECK(IsWindowActive(front) && !IsWindowActive(back));
	SendBehind(front, back);
	CHECK(FrontWindow() == back);
	CHECK(IsWindowActive(back));
	CHECK(!IsWindowActive(front));
	SendBehind(front, NULL);
	CHECK(IsWindowActive(back) && !IsWindowActive(front));
	DisposeWindow(front);
	DisposeWindow(back);
}

static void test_classic_window_groups(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, documentProc, (WindowRef) -1, false, 0);
	WindowGroupRef group = NULL, classGroup = GetWindowGroupOfClass(kDocumentWindowClass);
	SInt32 level = 0;

	CHECK(classGroup != NULL);
	CHECK(GetWindowGroup(window) == classGroup);
	CHECK(GetWindowGroup(NULL) == NULL);
	CHECK(GetWindowGroupOfClass(kFloatingWindowClass) != classGroup);
	CHECK(CreateWindowGroup(0, &group) == noErr && group != NULL);
	CHECK(SetWindowGroup(window, group) == noErr);
	CHECK(GetWindowGroup(window) == group);
	CHECK(SetWindowGroupLevel(group, 5) == noErr);
	CHECK(GetWindowGroupLevel(group, &level) == noErr && level == 5);
	CHECK(GetWindowGroupLevel(NULL, &level) == windowGroupInvalidErr);
	CHECK(RetainWindowGroup(group) == noErr);
	CHECK(ReleaseWindowGroup(group) == noErr);
	// QUIRK (see SetWindowGroup): no group is an error, and the window stays where it is; the default group of the
	// class is the way back
	CHECK(SetWindowGroup(window, NULL) == windowGroupInvalidErr);
	CHECK(GetWindowGroup(window) == group);
	CHECK(SetWindowGroup(window, classGroup) == noErr);
	CHECK(GetWindowGroup(window) == classGroup);
	CHECK(SetWindowGroup(NULL, group) == errInvalidWindowPtr);

	WindowGroupRef outer = NULL;
	CHECK(CreateWindowGroup(0, &outer) == noErr);
	CHECK(GetWindowGroupParent(group) != NULL && GetWindowGroupParent(group) != outer);
	// the root group is nobody's to free
	WindowGroupRef root = GetWindowGroupParent(group);
	CHECK(RetainWindowGroup(root) == noErr && ReleaseWindowGroup(root) == noErr && ReleaseWindowGroup(root) == noErr);
	CHECK(GetWindowGroupLevel(root, &level) == noErr && GetWindowGroupParent(outer) == root);
	CHECK(SetWindowGroupParent(group, outer) == noErr);
	CHECK(GetWindowGroupParent(group) == outer);
	CHECK(SetWindowGroupParent(group, NULL) == windowGroupInvalidErr);
	CHECK(SetWindowGroupParent(NULL, outer) == windowGroupInvalidErr);
	CHECK(GetWindowGroupParent(NULL) == NULL);
	CHECK(SetWindowGroup(window, group) == noErr);
	CHECK(SetWindowGroupParent(group, outer) == windowGroupInvalidErr);
	CHECK(SetWindowGroup(window, classGroup) == noErr);
	// the inner group keeps its parent alive
	CHECK(ReleaseWindowGroup(outer) == noErr);
	CHECK(GetWindowGroupLevel(GetWindowGroupParent(group), &level) == noErr);
	CHECK(DisableScreenUpdates() == noErr && EnableScreenUpdates() == noErr);

	CHECK(ReleaseWindowGroup(group) == noErr);
	DisposeWindow(window);
}

static void test_classic_window_misc(void)
{
	Rect r = { 10, 20, 50, 80 };
	long pinned = PinRect(&r, (Point) { 0, 0 });

	CHECK((short) (pinned >> 16) == 10 && (short) pinned == 20);
	pinned = PinRect(&r, (Point) { 100, 100 });
	CHECK((short) (pinned >> 16) == 49 && (short) pinned == 79);
	pinned = PinRect(&r, (Point) { 30, 40 });
	CHECK((short) (pinned >> 16) == 30 && (short) pinned == 40);

	// CloseWindow takes the window away (its storage is the program's own)
	{
		Rect bounds = { 100, 100, 200, 300 };
		WindowRef w = NewWindow(NULL, &bounds, (ConstStr255Param) "\1t", false, 0, (WindowRef) -1, false, 0);

		CHECK(w != NULL && IsValidWindowPtr(w));
		CloseWindow(w);
		CHECK(!IsValidWindowPtr(w));
	}

	RgnHandle gray = GetGrayRgn();
	Rect box;
	CHECK(gray != NULL);
	GetRegionBounds(gray, &box);
	CHECK(!EmptyRect(&box));
	// The menu bar is not part of it
	CHECK(!PtInRgn((Point) { 0, 10 }, gray));
}

// SetWindowStandardState / GetWindowStandardState: the standard zoom rectangle the program gave is the one the window zooms to
// (the size of it: a window system that does not place windows keeps the origin). HideFloatingWindows / ShowFloatingWindows /
// AreFloatingWindowsVisible: floating windows go off the screen as a group but stay visible windows.
static void test_classic_standard_state_and_floating_windows(void)
{
	Rect bounds = { 100, 100, 300, 400 }, standard = { 60, 50, 260, 650 }, got = { 0, 0, 0, 0 }, content;
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1z", true, zoomDocProc, (WindowRef) -1, true, 0);
	WindowRef floater = NewWindow(NULL, &bounds, (ConstStr255Param) "\1f", true, floatProc, (WindowRef) -1, false, 0);

	CHECK(window != NULL && floater != NULL);
	if (!window || !floater)
		return;
	CHECK(GetWindowStandardState(window, &got) == &got);
	SetWindowStandardState(window, &standard);
	CHECK(GetWindowStandardState(window, &got) == &got && EqualRect(&got, &standard));
	ZoomWindow(window, inZoomOut, false);
	GetWindowBounds(window, kWindowContentRgn, &content);
	CHECK(content.right - content.left == standard.right - standard.left && content.bottom - content.top == standard.bottom - standard.top);

	CHECK(AreFloatingWindowsVisible());
	CHECK(HideFloatingWindows() == noErr);
	CHECK(!AreFloatingWindowsVisible());
	CHECK(IsWindowVisible(floater));
	CHECK(IsWindowVisible(window));
	CHECK(ShowFloatingWindows() == noErr);
	CHECK(AreFloatingWindowsVisible());
	DisposeWindow(floater);
	DisposeWindow(window);
}

// The close button of the window system sends kEventWindowClose. A program of the classic Window Manager without a
// Carbon handler for it gets what a click in the go-away box gives it; a window without that box gets nothing.
static void requestClose(WindowRef window)
{
	EventRef event;

	CHECK(CreateEvent(NULL, kEventClassWindow, kEventWindowClose, 0, kEventAttributeNone, &event) == noErr);
	SetEventParameter(event, kEventParamDirectObject, typeWindowRef, sizeof(window), &window);
	CHECK(PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard) == noErr);
	ReleaseEvent(event);
}

static Boolean nextMouseDown(EventRecord* event)
{
	for (int i = 0; i < 30; i++)
		if (WaitNextEvent(everyEvent, event, 2, NULL) && event->what == mouseDown)
			return true;
	return false;
}

static void test_close_request(void)
{
	Rect bounds = { 100, 100, 300, 400 };
	WindowRef window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1c", true, documentProc, (WindowRef) -1, true, 0);
	WindowRef found = NULL;
	EventRecord event;

	CHECK(window != NULL);
	requestClose(window);
	Boolean clicked = nextMouseDown(&event);
	CHECK(clicked);
	if (clicked) {
		CHECK(FindWindow(event.where, &found) == inGoAway);
		CHECK(found == window);
		CHECK(TrackGoAway(window, event.where));
	}
	DisposeWindow(window);

	window = NewWindow(NULL, &bounds, (ConstStr255Param) "\1n", true, documentProc, (WindowRef) -1, false, 0);
	requestClose(window);
	CHECK(!nextMouseDown(&event));
	DisposeWindow(window);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	test_classic_window_definitions();
	test_classic_window_properties();
	test_classic_window_regions();
	test_classic_find_window();
	test_classic_send_behind_activation();
	test_classic_window_groups();
	test_classic_window_misc();
	test_classic_standard_state_and_floating_windows();
	test_close_request();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
