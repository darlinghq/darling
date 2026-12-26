// Copyright (C) 2026 Lubos Dolezel
//
// Window Manager calls of 32-bit Carbon: alpha and modified state, ideal zooming, ConstrainWindowToScreen, proxy icons,
// sheets (with their events), drawers and IsUserCancelEventRef. The expectations follow the Window Manager Reference.
// Needs a window system (X11 or Wayland).
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long) (a), _b = (long long) (b); if (_a != _b) { printf("FAIL line %d: %s = %lld, expected %lld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

#ifndef __LP64__

static WindowRef makeWindow(WindowClass cls, WindowAttributes attributes, short top, short left)
{
	Rect bounds = { top, left, (short) (top + 150), (short) (left + 300) };
	WindowRef window = NULL;

	CHECK_EQ(CreateNewWindow(cls, attributes, &bounds, &window), noErr);
	return window;
}

static void test_alpha_and_modified(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100, 100);
	CGFloat alpha = 0;

	CHECK_EQ(GetWindowAlpha(window, &alpha), noErr);
	CHECK(alpha == 1);
	CHECK_EQ(SetWindowAlpha(window, 0.5), noErr);
	CHECK_EQ(GetWindowAlpha(window, &alpha), noErr);
	CHECK(alpha == 0.5);

	CHECK(!IsWindowModified(window));
	CHECK_EQ(SetWindowModified(window, true), noErr);
	CHECK(IsWindowModified(window));
	CHECK_EQ(SetWindowModified(window, false), noErr);
	CHECK(!IsWindowModified(window));
	DisposeWindow(window);
}

static void test_zoom_and_constrain(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100, 100);
	Point ideal = { 200, 400 };
	Point size = ideal;
	Rect standard, bounds, screen = (**GetMainDevice()).gdRect;

	ShowWindow(window);
	CHECK(!IsWindowInStandardState(window, &ideal, &standard));
	CHECK_EQ(standard.right - standard.left, 400);
	CHECK_EQ(standard.bottom - standard.top, 200);
	CHECK_EQ(ZoomWindowIdeal(window, inZoomOut, &size), noErr);
	CHECK_EQ(size.h, 400);
	CHECK_EQ(size.v, 200);
	CHECK(IsWindowInStandardState(window, &ideal, NULL));
	CHECK_EQ(ZoomWindowIdeal(window, inZoomIn, &size), noErr);
	CHECK_EQ(size.h, 300);
	CHECK(!IsWindowInStandardState(window, &ideal, NULL));

	// A window that is off the screen is moved back onto it
	MoveWindow(window, (short) (screen.right + 200), (short) (screen.bottom + 200), false);
	CHECK_EQ(ConstrainWindowToScreen(window, kWindowStructureRgn, kWindowConstrainStandardOptions, NULL, &bounds), noErr);
	CHECK(bounds.left >= screen.left && bounds.right <= screen.right);
	CHECK(bounds.top >= screen.top && bounds.bottom <= screen.bottom);
	DisposeWindow(window);
}

static void test_proxy(void)
{
	WindowRef window = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 100, 100);
	FSRef ref, got;

	CHECK_EQ(HIWindowGetProxyFSRef(window, &got), errWindowDoesNotHaveProxy);
	CHECK_EQ(FSPathMakeRef((const UInt8*) "/", &ref, NULL), noErr);
	CHECK_EQ(HIWindowSetProxyFSRef(window, &ref), noErr);
	CHECK_EQ(HIWindowGetProxyFSRef(window, &got), noErr);
	CHECK_EQ(FSCompareFSRefs(&ref, &got), noErr);
#ifndef __LP64__
	Point start = { 0, 0 }; // error paths only: a drag needs the mouse
	CHECK_EQ(TrackWindowProxyDrag(NULL, start), errInvalidWindowPtr);
	CHECK_EQ(SetWindowModified(window, true), noErr);
	CHECK_EQ(TrackWindowProxyDrag(window, start), errUserWantsToDragWindow);
#endif
	CHECK_EQ(RemoveWindowProxy(window), noErr);
	CHECK_EQ(HIWindowGetProxyFSRef(window, &got), errWindowDoesNotHaveProxy);
#ifndef __LP64__
	CHECK_EQ(TrackWindowProxyDrag(window, (Point) { 0, 0 }), errWindowDoesNotHaveProxy);
#endif
	CHECK_EQ(SetWindowProxyCreatorAndType(window, 'ttxt', 'TEXT', kOnSystemDisk), noErr);
	CHECK_EQ(RemoveWindowProxy(window), noErr);
	DisposeWindow(window);
}

static UInt32 g_events[16];
static int g_eventCount;

static OSStatus record(EventHandlerCallRef call, EventRef event, void* userData)
{
	if (g_eventCount < 16)
		g_events[g_eventCount++] = GetEventKind(event);
	return eventNotHandledErr;
}

static void test_sheet_and_drawer(void)
{
	static const EventTypeSpec kKinds[] = {
		{ kEventClassWindow, kEventWindowSheetOpening }, { kEventClassWindow, kEventWindowSheetOpened },
		{ kEventClassWindow, kEventWindowSheetClosing }, { kEventClassWindow, kEventWindowSheetClosed },
		{ kEventClassWindow, kEventWindowDrawerOpening }, { kEventClassWindow, kEventWindowDrawerOpened },
		{ kEventClassWindow, kEventWindowDrawerClosing }, { kEventClassWindow, kEventWindowDrawerClosed },
	};
	WindowRef parent = makeWindow(kDocumentWindowClass, kWindowStandardDocumentAttributes, 200, 400);
	WindowRef sheet = makeWindow(kSheetWindowClass, 0, 0, 0);
	WindowRef drawer = makeWindow(kDrawerWindowClass, kWindowCompositingAttribute, 0, 0);
	WindowRef got = NULL;

	ShowWindow(parent);
	InstallEventHandler(GetWindowEventTarget(parent), NewEventHandlerUPP(record), 8, kKinds, NULL, NULL);

	CHECK_EQ(GetSheetWindowParent(sheet, &got), paramErr);
	CHECK_EQ(ShowSheetWindow(parent, sheet), paramErr);   // not a sheet
	CHECK_EQ(ShowSheetWindow(sheet, parent), noErr);
	CHECK(IsWindowVisible(sheet));
	CHECK_EQ(GetSheetWindowParent(sheet, &got), noErr);
	CHECK(got == parent);
	CHECK_EQ(HideSheetWindow(sheet), noErr);
	CHECK(!IsWindowVisible(sheet));
	CHECK_EQ(g_eventCount, 4);
	CHECK(g_events[0] == kEventWindowSheetOpening && g_events[1] == kEventWindowSheetOpened &&
		g_events[2] == kEventWindowSheetClosing && g_events[3] == kEventWindowSheetClosed);

	g_eventCount = 0;
	CHECK_EQ(SetDrawerParent(drawer, parent), noErr);
	CHECK(GetDrawerParent(drawer) == parent);
	CHECK_EQ(GetDrawerState(drawer), kWindowDrawerClosed);
	CHECK_EQ(OpenDrawer(drawer, kWindowEdgeRight, false), noErr);
	CHECK_EQ(GetDrawerState(drawer), kWindowDrawerOpen);
	CHECK(IsWindowVisible(drawer));
	CHECK_EQ(CloseDrawer(drawer, false), noErr);
	CHECK_EQ(GetDrawerState(drawer), kWindowDrawerClosed);
	CHECK(!IsWindowVisible(drawer));
	CHECK_EQ(g_eventCount, 4);
	CHECK(g_events[0] == kEventWindowDrawerOpening && g_events[3] == kEventWindowDrawerClosed);

	DisposeWindow(drawer);
	DisposeWindow(sheet);
	DisposeWindow(parent);
}

static void test_user_cancel(void)
{
	EventRef event = NULL;
	char character = 27;
	UInt32 modifiers = 0;

	CHECK_EQ(CreateEvent(NULL, kEventClassKeyboard, kEventRawKeyDown, 0, kEventAttributeNone, &event), noErr);
	SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(character), &character);
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	CHECK(IsUserCancelEventRef(event));
	character = '.';
	SetEventParameter(event, kEventParamKeyMacCharCodes, typeChar, sizeof(character), &character);
	CHECK(!IsUserCancelEventRef(event));
	modifiers = cmdKey;
	SetEventParameter(event, kEventParamKeyModifiers, typeUInt32, sizeof(modifiers), &modifiers);
	CHECK(IsUserCancelEventRef(event));
	ReleaseEvent(event);
}

int main(void)
{
	test_alpha_and_modified();
	test_zoom_and_constrain();
	test_proxy();
	test_sheet_and_drawer();
	test_user_cancel();
	printf(g_failures ? "%d failures\n" : "PASS\n", g_failures);
	return g_failures != 0;
}

#else

int main(void)
{
	printf("SKIP: 32-bit Carbon only\n");
	return 0;
}

#endif
