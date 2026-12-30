// Copyright (C) 2026 Lubos Dolezel
//
// A control that its application draws with QuickDraw (here a user pane with a draw function; a 'CDEF' control is the same) keeps
// its drawing when the window's controls are drawn again on a screen of 256 colours: hiding a control over it erases that area and
// has the pane draw it again. Control Manager Reference: HideControl erases the control's rectangle and the controls under it are
// updated. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP carbon_control_draw_8bit (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures = 0;

static void check(const char* what, int ok)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		failures++;
}

static void pump(double seconds)
{
	CFAbsoluteTime end = CFAbsoluteTimeGetCurrent() + seconds;

	while (CFAbsoluteTimeGetCurrent() < end)
	{
		EventRecord e;

		if (WaitNextEvent(everyEvent, &e, 2, NULL) && e.what == updateEvt)
		{
			BeginUpdate((WindowPtr) e.message);
			EndUpdate((WindowPtr) e.message);
		}
	}
}

static void drawPane(ControlRef pane, SInt16 part)
{
	Rect r;

	GetControlBounds(pane, &r);
	PaintRect(&r);
}

static int black(int h, int v)
{
	RGBColor c;

	GetCPixel(h, v, &c);
	return c.red < 0x4000 && c.green < 0x4000 && c.blue < 0x4000;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, paneRect = { 20, 20, 140, 220 }, buttonRect = { 60, 60, 80, 160 };
	WindowRef window = NULL;
	ControlRef root = NULL, pane = NULL, button = NULL;
	ControlUserPaneDrawUPP draw = NewControlUserPaneDrawUPP(drawPane);

	SetDepth(GetMainDevice(), 8, 0, 0);
	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	check("the window has 8-bit pixels", (**GetPortPixMap(GetWindowPort(window))).pixelSize == 8);
	CreateRootControl(window, &root);
	CreateUserPaneControl(window, &paneRect, 0, &pane);
	SetControlData(pane, kControlEntireControl, kControlUserPaneDrawProcTag, sizeof(draw), &draw);
	CreatePushButtonControl(window, &buttonRect, CFSTR("Button"), &button);
	ShowWindow(window);
	SetPortWindowPort(window);
	DrawControls(window);
	pump(0.5);
	check("the pane is drawn", black(30, 30));

	HideControl(button);
	check("the pane is drawn where the hidden control was", black(110, 70));
	check("and stays drawn beside it", black(30, 30));
	pump(0.3);
	check("and after the events", black(110, 70));

	DisposeWindow(window);
	SetDepth(GetMainDevice(), 32, 0, 0);
	if (failures)
		return 1;
	printf("PASS carbon_control_draw_8bit\n");
	return 0;
}
#endif
