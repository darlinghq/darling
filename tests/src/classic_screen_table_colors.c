// Copyright (C) 2026 Lubos Dolezel
//
// The classic screen when the program gives it a color table (SetEntries) that has white and black at other entries than the standard
// tables, which have them first and last (Imaging With QuickDraw, "Color Tables"): the menu bar, the line under it and the content of a new
// window have the pixel values of white and black in that table. i386 only (the classic screen is 32-bit). Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_table_colors (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures;

static unsigned pixel(PixMapHandle map, int h, int v)
{
	const PixMap* pm = *map;
	int depth = pm->pixelSize, x = h - pm->bounds.left;
	const unsigned char* row = (const unsigned char*) GetPixBaseAddr(map) + (long) (v - pm->bounds.top) * (pm->rowBytes & 0x3FFF);

	return (row[x * depth / 8] >> (8 - depth - x * depth % 8)) & ((1u << depth) - 1);
}

static void check(int depth, const char* what, unsigned value, unsigned want)
{
	if (value != want)
	{
		printf("FAIL: at %d bits %s has the value %u, not %u\n", depth, what, value, want);
		failures++;
	}
}

// How many pixels in the top 40 rows of a column of the menu bar are black
static int blackBelowBar(PixMapHandle map, int h, unsigned black)
{
	int n = 0;

	for (int v = 0; v < 40; v++)
		n += pixel(map, h, v) == black;
	return n;
}

static void run(int depth, int white, int black)
{
	int count = 1 << depth;
	ColorSpec colors[256];
	WindowRef window = NULL;
	Rect bounds = { 80, 40, 160, 240 };

	if (SetDepth(GetMainDevice(), (short) depth, 1, 1) != noErr)
	{
		printf("FAIL: SetDepth %d\n", depth);
		failures++;
		return;
	}
	for (int i = 0; i < count; i++)
	{
		// colors that are neither black nor white
		colors[i].value = (short) i;
		colors[i].rgb.red = (unsigned short) (0x3000 + i * 0x80);
		colors[i].rgb.green = 0x9000;
		colors[i].rgb.blue = (unsigned short) (0xC000 - i * 0x80);
	}
	colors[white].rgb.red = colors[white].rgb.green = colors[white].rgb.blue = 0xFFFF;
	colors[black].rgb.red = colors[black].rgb.green = colors[black].rgb.blue = 0;
	SetEntries(0, (short) (count - 1), colors);
	if (CreateNewWindow(kDocumentWindowClass, kWindowNoAttributes, &bounds, &window) != noErr)
	{
		printf("FAIL: no window\n");
		failures++;
		return;
	}
	ShowWindow(window);
	DrawMenuBar();
	QDFlushPortBuffer(GetWindowPort(window), NULL);

	PixMapHandle screen = (*GetMainDevice())->gdPMap;
	check(depth, "the menu bar", pixel(screen, 300, 5), (unsigned) white);
	if (!blackBelowBar(screen, 300, (unsigned) black))
	{
		printf("FAIL: at %d bits there is no black line under the menu bar\n", depth);
		failures++;
	}
	check(depth, "the content of a new window", pixel(screen, 100, 120), (unsigned) white);
	DisposeWindow(window);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");

	if (!begin || begin(640, 480, 1, "classic_screen_table_colors", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	run(2, 0, 3);       // where the standard tables have them
	run(4, 0, 15);
	run(8, 0, 255);
	run(2, 3, 0);
	run(2, 2, 1);
	run(4, 15, 0);
	run(4, 5, 9);
	run(8, 200, 17);
	if (!failures)
		printf("PASS classic_screen_table_colors\n");
	return failures ? 1 : 0;
}
#endif
