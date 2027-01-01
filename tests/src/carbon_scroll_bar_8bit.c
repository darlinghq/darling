// Copyright (C) 2026 Lubos Dolezel
//
// The body of a scroll bar has one colour on a screen of 256 colours: a gradient
// would be drawn as bands of whatever colours of the colour table are the nearest ones, which a program may have changed. i386 only (the
// classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP carbon_scroll_bar_8bit (the classic screen is 32-bit)\n");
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

		WaitNextEvent(everyEvent, &e, 2, NULL);
	}
}

// The number of pixels in the line across the bar that differ from the pixel in its middle, without the outline
static int bands(int left, int right, int v)
{
	RGBColor middle, c;
	int h, n = 0;

	GetCPixel((left + right) / 2, v, &middle);
	for (h = left + 2; h < right - 2; h++)
	{
		GetCPixel(h, v, &c);
		n += c.red != middle.red || c.green != middle.green || c.blue != middle.blue;
	}
	return n;
}

int main(void)
{
	Rect bounds = { 100, 100, 300, 400 }, barRect = { 20, 20, 180, 36 };
	WindowRef window = NULL;
	ControlRef bar = NULL;
	RGBColor top, c;
	int v, different = 0;

	SetDepth(GetMainDevice(), 8, 0, 0);
	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	check("the window has 8-bit pixels", (**GetPortPixMap(GetWindowPort(window))).pixelSize == 8);
	// nothing to scroll: the bar has no thumb and its whole body is seen
	bar = NewControl(window, &barRect, "\0", true, 0, 0, 0, kControlScrollBarProc, 0);
	check("the scroll bar is made", bar != NULL);
	ShowWindow(window);
	SetPortWindowPort(window);
	DrawControls(window);
	pump(0.5);
	GetCPixel(28, 40, &top);
	for (v = 26; v < 120; v++)
	{
		GetCPixel(28, v, &c);
		different += c.red != top.red || c.green != top.green || c.blue != top.blue;
	}
	printf("the body is %04x %04x %04x, %d of its lines have another colour\n", top.red, top.green, top.blue, different);
	check("the body has one colour from its top to its bottom", different == 0);
	check("and from side to side", bands(20, 36, 60) == 0);
	check("which is the lightest gray of the standard colour table", top.red == 0xEEEE && top.green == 0xEEEE && top.blue == 0xEEEE);
	DisposeWindow(window);
	printf("%s carbon_scroll_bar_8bit\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
#endif
