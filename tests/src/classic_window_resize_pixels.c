// Copyright (C) 2026 Lubos Dolezel
//
// SizeWindow keeps what the window shows (Inside Macintosh volume I, Window Manager, "SizeWindow": only the area that is added has to be
// drawn, and the program may draw nothing when the window gets smaller). On the classic screen, where a window has the depth of the
// screen, at every depth.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void check(int depth, const char* what, WindowRef window, int width, int height)
{
	int wrong = 0;

	QDFlushPortBuffer(GetWindowPort(window), NULL);
	for (int v = 0; v < height; v++)
		for (int h = 0; h < width; h++)
		{
			CGrafPtr old;
			RGBColor color;

			GetPort(&old);
			SetPortWindowPort(window);
			GetCPixel((short) h, (short) v, &color);
			SetPort(old);
			// diagonal stripes, three pixels wide, in the first 90 by 50 pixels
			bool want = h < 90 && v < 50 && (h + v) % 7 < 3;
			wrong += (color.red < 0x4000) != want;
		}
	if (wrong)
	{
		printf("FAIL: at %d bits %d pixels are wrong %s\n", depth, wrong, what);
		failures++;
	}
}

static void run(int depth)
{
	WindowRef window = NULL;
	Rect bounds = { 80, 41, 140, 141 };

	if (SetDepth(GetMainDevice(), (short) depth, 1, 1) != noErr
		|| CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window at %d bits\n", depth);
		failures++;
		return;
	}
	ShowWindow(window);
	SetPortWindowPort(window);
	for (int v = 0; v < 50; v++)
		for (int h = 0; h < 90; h++)
			if ((h + v) % 7 < 3)
			{
				Rect one = { (short) v, (short) h, (short) (v + 1), (short) (h + 1) };

				PaintRect(&one);
			}
	check(depth, "before a change", window, 100, 60);
	SizeWindow(window, 153, 97, true);
	check(depth, "in the larger window", window, 153, 97);
	MoveWindow(window, 62, 91, false);
	SizeWindow(window, 71, 33, true);
	check(depth, "in the smaller window", window, 71, 33);
	DisposeWindow(window);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");
	static const int depths[] = { 1, 2, 4, 8, 16, 32 };

	if (!begin || begin(640, 480, 1, "classic_window_resize_pixels", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	for (size_t i = 0; i < sizeof(depths) / sizeof(depths[0]); i++)
		run(depths[i]);
	if (!failures)
		printf("PASS classic_window_resize_pixels\n");
	return failures ? 1 : 0;
}
