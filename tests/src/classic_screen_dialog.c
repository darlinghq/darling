// Copyright (C) 2026 Lubos Dolezel
//
// A window that comes in front on the classic screen has its own background, not the picture behind it, and takes none of
// what the program wrote into the screen's memory before it came: a program writes a picture straight into the screen
// over its window (qd.screenBits, Inside Macintosh volume I, QuickDraw), then shows a dialog box over it, draws, moves the
// dialog and closes it. The dialog stays white and the picture comes back whole. At 8 bits and at 1 bit. i386 only (the
// classic screen is 32-bit); linked against an SDK before 10.6, which gives the screen a base address. Needs a window system.
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP classic_screen_dialog (the classic screen is 32-bit)\n");
	return 77;
}
#else

static int failures = 0;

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

// Whether the picture has black at a point of the screen
static int picture(int x, int y) { return ((x / 8) + (y / 8)) % 2; }

static int depth;

static uint8_t* screenByte(int x, int y)
{
	PixMapHandle map = (*GetMainDevice())->gdPMap;

	return (uint8_t*) GetPixBaseAddr(map) + (long) y * GetPixRowBytes(map) + (depth == 8 ? x : x / 8);
}

static int screenBlack(int x, int y)
{
	return depth == 8 ? *screenByte(x, y) == 255 : (*screenByte(x, y) >> (7 - x % 8)) & 1;
}

static void writePicture(const Rect* r)
{
	for (int y = r->top; y < r->bottom; y++)
		for (int x = r->left; x < r->right; x++)
		{
			if (depth == 8)
				*screenByte(x, y) = picture(x, y) ? 255 : 0;
			else if (picture(x, y))
				*screenByte(x, y) |= 0x80 >> (x % 8);
			else
				*screenByte(x, y) &= ~(0x80 >> (x % 8));
		}
}

// The pixels of area, less those of except, that differ from the picture
static int pictureErrors(const Rect* area, const Rect* except)
{
	int errors = 0;

	for (int y = area->top; y < area->bottom; y++)
		for (int x = area->left; x < area->right; x++)
		{
			Point p = { (short) y, (short) x };

			if (!except || !PtInRect(p, except))
				errors += screenBlack(x, y) != picture(x, y);
		}
	return errors;
}

static int blackPixels(const Rect* area)
{
	int black = 0;

	for (int y = area->top; y < area->bottom; y++)
		for (int x = area->left; x < area->right; x++)
			black += screenBlack(x, y);
	return black;
}

static void expectNone(const char* what, int errors)
{
	if (errors)
	{
		printf("FAIL: depth %d, %s: %d pixels\n", depth, what, errors);
		failures++;
	}
}

static void run(int bits)
{
	depth = bits;
	if (SetDepth(GetMainDevice(), bits, 0, 0) != noErr)
	{
		printf("FAIL: SetDepth %d\n", bits);
		failures++;
		return;
	}

	Rect place = { 60, 40, 360, 440 }, inner = { 80, 60, 340, 420 };
	WindowPtr canvas = NewCWindow(NULL, &place, "\pcanvas", true, plainDBox, (WindowPtr) -1, false, 0);

	pump(0.5);
	// written, and the dialog shown before the program does anything else
	writePicture(&inner);

	Rect box = { 140, 120, 240, 300 }, content = { 142, 122, 238, 298 };
	// the box with its frame, and where it goes
	Rect frame = { 132, 112, 248, 308 }, moved = { 232, 212, 348, 408 };
	WindowPtr dialog = NewCWindow(NULL, &box, "\pbox", true, dBoxProc, (WindowPtr) -1, false, 0);

	expectNone("the new dialog box has its background", blackPixels(&content));

	// drawing with QuickDraw while the box is up
	SetPortWindowPort(dialog);
	ForeColor(blackColor);
	MoveTo(0, 0);
	LineTo(0, 0);
	pump(0.3);
	expectNone("the dialog box keeps its background after drawing", blackPixels(&(Rect) { 160, 140, 220, 280 }));
	expectNone("the picture around the box is whole", pictureErrors(&inner, &frame));

	MoveWindow(dialog, 220, 240, false);
	pump(0.3);
	expectNone("the moved box has its background", blackPixels(&(Rect) { 260, 260, 320, 360 }));
	expectNone("the picture is whole where the box was", pictureErrors(&inner, &moved));

	DisposeWindow(dialog);
	SetPortWindowPort(canvas);
	pump(0.3);
	expectNone("the picture is whole after the box closed", pictureErrors(&inner, NULL));
	DisposeWindow(canvas);
	pump(0.2);
}

int main(void)
{
	OSStatus (*begin)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)
		= (OSStatus (*)(SInt16, SInt16, SInt16, const char*, const Pattern*, Boolean)) dlsym(RTLD_DEFAULT, "_HIClassicScreenBegin");

	if (!begin || begin(640, 480, 1, "classic_screen_dialog", NULL, false) != noErr)
	{
		printf("FAIL: no classic screen\n");
		return 1;
	}
	run(8);
	run(1);
	printf(failures ? "FAIL classic_screen_dialog\n" : "PASS classic_screen_dialog\n");
	return failures != 0;
}
#endif
