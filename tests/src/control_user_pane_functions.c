// Copyright (C) 2026 Lubos Dolezel
//
// The functions of a user pane (Control Manager Reference, "User Pane Functions"): SetControlData with the
// kControlUserPane...ProcTag tags sets them and GetControlData gives them back; the Control Manager calls the draw function
// when the pane is drawn (the window's port current, the whole pane asked for), the hit test function for the part under a point,
// the tracking function from TrackControl, the activate function when the pane is activated or deactivated, the focus function
// when the focus is set or taken, and the idle function from IdleControls when the pane wants idle time.
//
// Needs a window system (X11 or Wayland). Build for i386 and run with `darling shell`.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (user pane functions are 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static WindowRef g_window;
static ControlRef g_pane;
static int g_draws, g_hitTests, g_tracks, g_idles, g_activates, g_focuses;
static SInt16 g_drawPart = -1;
static GrafPtr g_drawPort;
static Point g_hitPoint, g_trackPoint;
static Boolean g_activating;
static ControlFocusPart g_focusAsked;

static void paneDraw(ControlRef control, SInt16 part)
{
	if (control == g_pane)
	{
		g_draws++;
		g_drawPart = part;
		GetPort(&g_drawPort);
	}
}

static ControlPartCode paneHitTest(ControlRef control, Point where)
{
	if (control != g_pane)
		return kControlNoPart;
	g_hitTests++;
	g_hitPoint = where;
	return 5;
}

static ControlPartCode paneTracking(ControlRef control, Point startPt, ControlActionUPP actionProc)
{
	(void) actionProc;
	if (control != g_pane)
		return kControlNoPart;
	g_tracks++;
	g_trackPoint = startPt;
	return 7;
}

static void paneIdle(ControlRef control)
{
	if (control == g_pane)
		g_idles++;
}

static void paneActivate(ControlRef control, Boolean activating)
{
	if (control == g_pane)
	{
		g_activates++;
		g_activating = activating;
	}
}

static ControlPartCode paneFocus(ControlRef control, ControlFocusPart action)
{
	if (control != g_pane)
		return kControlFocusNoPart;
	g_focuses++;
	g_focusAsked = action;
	return action == kControlFocusNoPart ? kControlFocusNoPart : 3;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, paneBounds = { 20, 30, 120, 230 };
	ControlRef root = NULL, focused = NULL;
	ControlUserPaneDrawUPP draw = NewControlUserPaneDrawUPP(paneDraw);
	ControlUserPaneHitTestUPP hitTest = NewControlUserPaneHitTestUPP(paneHitTest);
	ControlUserPaneTrackingUPP tracking = NewControlUserPaneTrackingUPP(paneTracking);
	ControlUserPaneIdleUPP idle = NewControlUserPaneIdleUPP(paneIdle);
	ControlUserPaneActivateUPP activate = NewControlUserPaneActivateUPP(paneActivate);
	ControlUserPaneFocusUPP focus = NewControlUserPaneFocusUPP(paneFocus);
	ControlUserPaneDrawUPP back = NULL;
	Size size = 0;

	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &g_window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	CHECK(CreateRootControl(g_window, &root) == noErr);
	CHECK(CreateUserPaneControl(g_window, &paneBounds, kControlSupportsFocus | kControlWantsIdle | kControlWantsActivate, &g_pane) == noErr);
	ShowWindow(g_window);
	SetPortWindowPort(g_window);

	// the functions are the pane's data
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof draw, &draw) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneHitTestProcTag, sizeof hitTest, &hitTest) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneTrackingProcTag, sizeof tracking, &tracking) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneIdleProcTag, sizeof idle, &idle) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneActivateProcTag, sizeof activate, &activate) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneFocusProcTag, sizeof focus, &focus) == noErr);
	CHECK(SetControlData(g_pane, kControlEntireControl, kControlUserPaneDrawProcTag, 2, &draw) == errDataSizeMismatch);
	CHECK(GetControlData(g_pane, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof back, &back, &size) == noErr);
	CHECK(back == draw && size == sizeof draw);
	CHECK(GetControlDataSize(g_pane, kControlEntireControl, kControlUserPaneHitTestProcTag, &size) == noErr && size == sizeof hitTest);

	// drawing: the draw function draws the whole pane, into the window's port
	g_draws = 0;
	Draw1Control(g_pane);
	CHECK(g_draws >= 1);
	CHECK(g_drawPart == kControlEntireControl);
	CHECK(g_drawPort == (GrafPtr) GetWindowPort(g_window));

	// hit testing: the point is in the window's local coordinates
	Point inside = { 50, 100 };
	ControlPartCode part = kControlNoPart;
	g_hitTests = 0;
	part = TestControl(g_pane, inside);
	CHECK(part == 5);
	CHECK(g_hitTests >= 1 && g_hitPoint.v == 50 && g_hitPoint.h == 100);

	// tracking: TrackControl's answer is the tracking function's
	g_tracks = 0;
	CHECK(TrackControl(g_pane, inside, NULL) == 7);
	CHECK(g_tracks == 1 && g_trackPoint.v == 50 && g_trackPoint.h == 100);

	// activation
	g_activates = 0;
	CHECK(DeactivateControl(g_pane) == noErr);
	CHECK(g_activates == 1 && !g_activating);
	CHECK(ActivateControl(g_pane) == noErr);
	CHECK(g_activates == 2 && g_activating);

	// focus: the function's answer is the part that has the focus
	g_focuses = 0;
	CHECK(SetKeyboardFocus(g_window, g_pane, kControlFocusNextPart) == noErr);
	CHECK(g_focuses == 1 && g_focusAsked == kControlFocusNextPart);
	focused = NULL;
	CHECK(GetKeyboardFocus(g_window, &focused) == noErr && focused == g_pane);
	CHECK(ClearKeyboardFocus(g_window) == noErr);
	CHECK(g_focuses == 2 && g_focusAsked == kControlFocusNoPart);

	// idle time for a pane that wants it
	g_idles = 0;
	IdleControls(g_window);
	CHECK(g_idles == 1);

	DisposeWindow(g_window);
	DisposeControlUserPaneDrawUPP(draw);
	DisposeControlUserPaneHitTestUPP(hitTest);
	DisposeControlUserPaneTrackingUPP(tracking);
	DisposeControlUserPaneIdleUPP(idle);
	DisposeControlUserPaneActivateUPP(activate);
	DisposeControlUserPaneFocusUPP(focus);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
