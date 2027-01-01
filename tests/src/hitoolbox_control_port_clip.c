// Copyright (C) 2026 Lubos Dolezel
//
// The clip region of a window's port limits what the Control Manager and TextEdit draw at once: Draw1Control, DrawControls,
// UpdateControls, TEUpdate, TEKey and TETextBox draw only inside it, and nothing at all when no part of the control or the text is there
// (Inside Macintosh volume I, QuickDraw, "GrafPorts": clipRgn limits all drawing in the port). The region has the coordinates of the
// port, which SetOrigin moves. macOS 10.14.4 (i386) stops at the same columns and rows; a button has a shadow there, which is outside
// its rectangle. i386 only (QuickDraw). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP hitoolbox_control_port_clip (QuickDraw is 32-bit)\n");
	return 77;
}
#else

enum { kWidth = 200, kHeight = 100, kShadow = 8 };

static WindowRef g_window;
static int g_failures;

static void check(const char* what, Boolean ok)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		g_failures++;
	}
}

// What is not magenta in the window, whatever the origin and the clip region of its port are
static Rect drawn(void)
{
	static GWorldPtr world;
	static UInt8* pixels;
	const Rect whole = { 0, 0, kHeight, kWidth };
	const RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
	CGrafPtr port = GetWindowPort(g_window);
	Rect local, found = { kHeight, kWidth, 0, 0 };
	GrafPtr saved;

	if (!world)
	{
		pixels = calloc(kWidth * kHeight, 4);
		NewGWorldFromPtr(&world, k32ARGBPixelFormat, &whole, NULL, NULL, 0, (Ptr) pixels, kWidth * 4);
	}
	GetPortBounds(port, &local);
	QDFlushPortBuffer(port, NULL);
	GetPort(&saved);
	SetPort(world);
	RGBForeColor(&black);
	RGBBackColor(&white);
	CopyBits(GetPortBitMapForCopyBits(port), GetPortBitMapForCopyBits(world), &local, &whole, srcCopy, NULL);
	SetPort(saved);
	for (short y = 0; y < kHeight; y++)
		for (short x = 0; x < kWidth; x++)
		{
			const UInt8* p = pixels + 4 * (y * kWidth + x);

			if (p[1] > 160 && p[2] < 96 && p[3] > 160)
				continue;
			found.left = x < found.left ? x : found.left;
			found.top = y < found.top ? y : found.top;
			found.right = x >= found.right ? x + 1 : found.right;
			found.bottom = y >= found.bottom ? y + 1 : found.bottom;
		}
	return found;
}

static void fill(void)
{
	const RGBColor magenta = { 0xffff, 0, 0xffff }, black = { 0, 0, 0 };
	RgnHandle clip = NewRgn();
	Rect bounds;

	GetPortBounds(GetWindowPort(g_window), &bounds);
	GetClip(clip);
	ClipRect(&bounds);
	RGBForeColor(&magenta);
	PaintRect(&bounds);
	RGBForeColor(&black);
	SetClip(clip);
	DisposeRgn(clip);
}

static Boolean about(Rect found, short left, short top, short right, short bottom, Boolean wholeRight)
{
	return abs(found.left - left) <= kShadow && abs(found.top - top) <= kShadow && abs(found.bottom - bottom) <= kShadow &&
		(wholeRight ? abs(found.right - right) <= kShadow : found.right == right);
}

// The calls that change a control and show the change: they draw inside the clip region too, and nothing when none of it is there
// (macOS 10.14.4, i386)
static void changes(ControlRef button, ControlRef bar)
{
	const Rect whole = { 0, 0, kHeight, kWidth }, left = { 0, 0, kHeight, 90 }, corner = { 0, 0, 5, 5 };

	for (int i = 0; i < 2; i++)
	{
		const Boolean some = i == 0;

		// the controls as they were, drawn whole
		ClipRect(&whole);
		MoveControl(button, 30, 30);
		ShowControl(button);
		HiliteControl(button, 0);
		SetControlValue(bar, 0);
		ClipRect(some ? &left : &corner);
#define CHECK_CHANGE(name, call) \
	do \
	{ \
		Rect found; \
		fill(); \
		call; \
		found = drawn(); \
		check(some ? name ", a part" : name ", nothing", some ? found.right > found.left && found.right <= 90 : found.right == 0); \
	} while (0)
		CHECK_CHANGE("HideControl", HideControl(button));
		CHECK_CHANGE("ShowControl", ShowControl(button));
		CHECK_CHANGE("HiliteControl", HiliteControl(button, 10));
		CHECK_CHANGE("SetControlValue", SetControlValue(bar, 50));
		CHECK_CHANGE("MoveControl", MoveControl(button, 40, 30));
	}
	ClipRect(&whole);
}

static void textEdit(void)
{
	static const char text[] = "Some text that is long enough for two lines of it";
	const Rect whole = { 0, 0, kHeight, kWidth }, left = { 0, 0, kHeight, 90 }, corner = { 0, 0, 5, 5 }, view = { 30, 30, 70, 170 };
	TEHandle record;

	ClipRect(&whole);
	record = TENew(&view, &view);
	TEActivate(record);
	TESetText(text, sizeof(text) - 1, record);
	for (int i = 0; i < 2; i++)
	{
		const Boolean some = i == 0;
		char what[64];

		ClipRect(some ? &left : &corner);
#define CHECK_CLIP(name) \
	do \
	{ \
		const Rect found = drawn(); \
		snprintf(what, sizeof(what), "%s, %s", name, some ? "a part" : "nothing"); \
		check(what, some ? found.left >= 30 && found.left < found.right && found.right <= 90 && found.top >= 30 && found.bottom <= 70 : found.right == 0); \
	} while (0)
		TESetSelect(0, 0, record);
		fill();
		TEUpdate(&view, record);
		CHECK_CLIP("TEUpdate");
		fill();
		TEKey('x', record);
		CHECK_CLIP("TEKey");
		fill();
		TETextBox(text, sizeof(text) - 1, &view, teJustLeft);
		CHECK_CLIP("TETextBox");
	}
	TEDispose(record);
	ClipRect(&whole);
}

int main(void)
{
	const Rect content = { 100, 100, 100 + kHeight, 100 + kWidth }, button = { 30, 30, 50, 170 }, bar = { 60, 30, 76, 170 };
	const Rect whole = { 0, 0, kHeight, kWidth }, left = { 0, 0, kHeight, 90 }, corner = { 0, 0, 5, 5 };
	RgnHandle region = NewRgn(), hole = NewRgn();
	ControlRef control, scrollBar;

	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &content, &g_window) != noErr)
	{
		printf("SKIP hitoolbox_control_port_clip (no window)\n");
		return 77;
	}
	control = NewControl(g_window, &button, "\pButton", true, 0, 0, 1, 0 /* pushButProc */, 0);
	scrollBar = NewControl(g_window, &bar, "\p", true, 0, 0, 100, 16 /* scrollBarProc */, 0);
	ShowWindow(g_window);
	for (int i = 0; i < 5; i++)
	{
		EventRecord event;
		WaitNextEvent(everyEvent, &event, 5, NULL);
	}
	SetPortWindowPort(g_window);

	ClipRect(&whole);
	fill();
	Draw1Control(control);
	check("Draw1Control draws the button", about(drawn(), 30, 30, 170, 50, true));
	fill();
	DrawControls(g_window);
	check("DrawControls draws both controls", about(drawn(), 30, 30, 170, 76, true));

	ClipRect(&left);
	fill();
	Draw1Control(control);
	check("Draw1Control stops at the clip's edge", about(drawn(), 30, 30, 90, 50, false));
	fill();
	DrawControls(g_window);
	check("DrawControls stops at the clip's edge", about(drawn(), 30, 30, 90, 76, false));
	fill();
	RectRgn(region, &whole);
	UpdateControls(g_window, region);
	check("UpdateControls stops at the clip's edge", about(drawn(), 30, 30, 90, 76, false));

	ClipRect(&corner);
	fill();
	Draw1Control(control);
	DrawControls(g_window);
	UpdateControls(g_window, region);
	check("nothing is drawn outside the clip", drawn().right == 0);

	// a region that is no rectangle: the left part without the button's rows
	RectRgn(region, &left);
	SetRectRgn(hole, 0, 0, kWidth, 58);
	DiffRgn(region, hole, region);
	SetRectRgn(hole, 0, 0, 40, 58);
	UnionRgn(region, hole, region);
	SetClip(region);
	fill();
	Draw1Control(control);
	check("a clip of two rectangles, the button", about(drawn(), 30, 30, 40, 50, false));
	fill();
	DrawControls(g_window);
	check("a clip of two rectangles, both controls", about(drawn(), 30, 30, 90, 76, false));

	// The port's coordinates: the control is 10 to the left and 20 up in the window, and so is the clip
	ClipRect(&whole);
	SetOrigin(10, 20);
	ClipRect(&(Rect){ 20, 10, 20 + kHeight, 100 });
	fill();
	Draw1Control(control);
	check("the clip has the coordinates of the port", about(drawn(), 20, 10, 90, 30, false));
	SetOrigin(0, 0);
	changes(control, scrollBar);
	textEdit();

	DisposeRgn(hole);
	DisposeRgn(region);
	DisposeWindow(g_window);
	printf(g_failures ? "FAIL hitoolbox_control_port_clip\n" : "PASS hitoolbox_control_port_clip\n");
	return g_failures != 0;
}
#endif
