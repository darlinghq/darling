// Copyright (C) 2026 Lubos Dolezel
//
// DrawGrowIcon on the classic screen: the lines that mark off the scroll bar areas are 15 pixels in from the right and the bottom of the port,
// where a standard scroll bar has its own border: it is 16 pixels wide and overlaps the window's frame by one (Inside Macintosh volume I,
// DrawGrowIcon; Macintosh Toolbox Essentials, "Creating Scroll Bars": the rectangle -1, right - 15, bottom - 14, right + 1). So the line is one
// pixel wide, with the scroll bars and without them, in an active window and in an inactive one, whose size box is empty. The icon
// of macOS 10.14.4 (i386) has its border in the same row and column. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_grow_icon_lines (the classic screen is 32-bit)\n");
	return 77;
}
#else

enum { kWidth = 260, kHeight = 200, kScrollBar = 16 };	// (scrollBarProc)

static int g_failures;

static Boolean isWhite(short x, short y)
{
	RGBColor color;

	GetCPixel(x, y, &color);
	return color.red == 0xffff && color.green == 0xffff && color.blue == 0xffff;
}

static void check(const char* what, const char* where, short x, short y, Boolean white)
{
	if (isWhite(x, y) != white)
	{
		printf("FAIL: %s, %s: the pixel (%d, %d) is %s\n", what, where, x, y, white ? "not white" : "white");
		g_failures++;
	}
}

static void checkWindow(Boolean scrollBars, Boolean active)
{
	const Rect bounds = { 60, 60, 60 + kHeight, 60 + kWidth };
	const Rect right = { -1, kWidth - 15, kHeight - 14, kWidth + 1 }, bottom = { kHeight - 15, -1, kHeight + 1, kWidth - 14 };
	WindowRef window = NewCWindow(NULL, &bounds, "\pLines", true, documentProc, (WindowRef) -1, false, 0);
	char what[64];
	Rect port;
	int inked = 0;

	snprintf(what, sizeof(what), "%s window %s scroll bars", active ? "active" : "inactive", scrollBars ? "with" : "without");
	SetPortWindowPort(window);
	GetPortBounds(GetWindowPort(window), &port);
	HiliteWindow(window, active);
	EraseRect(&port);
	if (scrollBars)
	{
		NewControl(window, &right, "\p", true, 0, 0, active ? 100 : 0, kScrollBar, 0);
		NewControl(window, &bottom, "\p", true, 0, 0, active ? 100 : 0, kScrollBar, 0);
		DrawControls(window);
	}
	DrawGrowIcon(window);

	check(what, "left of the right line", kWidth - 16, 60, true);
	check(what, "the right line", kWidth - 15, 60, false);
	check(what, "above the bottom line", 60, kHeight - 16, true);
	check(what, "the bottom line", 60, kHeight - 15, false);
	if (!scrollBars)
	{
		check(what, "right of the right line", kWidth - 14, 60, true);
		check(what, "below the bottom line", 60, kHeight - 14, true);
	}
	// the border of the size box, and the box
	check(what, "the left border of the size box", kWidth - 15, kHeight - 8, false);
	check(what, "the top border of the size box", kWidth - 8, kHeight - 15, false);
	for (short y = kHeight - 14; y < kHeight; y++)
		for (short x = kWidth - 14; x < kWidth; x++)
			inked += !isWhite(x, y);
	if ((inked != 0) != active)
	{
		printf("FAIL: %s: %d pixels in the size box\n", what, inked);
		g_failures++;
	}
	DisposeWindow(window);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean) =
		(OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");

	alarm(60);
	if (!begin || begin(640, 480, 1, "grow icon lines", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	checkWindow(false, true);
	checkWindow(false, false);
	checkWindow(true, true);
	checkWindow(true, false);
	printf("%s classic_screen_grow_icon_lines\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
#endif
