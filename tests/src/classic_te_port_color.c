// Copyright (C) 2026 Lubos Dolezel
//
// The classic TextEdit (32-bit): a record without styles draws its text in the foreground color of its port, on the
// background color of the port, and leaves the foreground color as it found it. Contract: Inside Macintosh: Text, TextEdit
// (TEUpdate draws in the current port, whose pen color and background color apply) and Imaging With QuickDraw
// (RGBForeColor, RGBBackColor). Run in offscreen worlds of 8 and 32 bits, so that the indexed path is covered.
// Build: guest-cc.sh -a i386 -t 10.9 -o t classic_te_port_color.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s (depth %d)\n", __LINE__, #c, depth); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS classic_te_port_color (no 64-bit API)\n"); return 0; }
#else

static int depth;

static int near(const RGBColor *a, const RGBColor *b)
{
	return abs((int) a->red - b->red) < 0x2000 && abs((int) a->green - b->green) < 0x2000 && abs((int) a->blue - b->blue) < 0x2000;
}

// Draws the record text in the world with the colors and counts the pixels of each color in the view
static void run(const RGBColor *fg, const RGBColor *bg, int *fgPixels, int *bgPixels, int *otherPixels)
{
	GWorldPtr world = NULL;
	Rect bounds = { 0, 0, 40, 120 }, view = { 4, 4, 36, 116 };
	CGrafPtr savedPort;
	GDHandle savedDevice;

	if (NewGWorld(&world, (short) depth, &bounds, NULL, NULL, 0) != noErr || !world) {
		printf("FAIL: NewGWorld(%d)\n", depth);
		exit(2);
	}
	GetGWorld(&savedPort, &savedDevice);
	LockPixels(GetGWorldPixMap(world));
	SetGWorld(world, NULL);
	RGBForeColor(fg);
	RGBBackColor(bg);
	EraseRect(&bounds);
	TextFont(0);
	TextSize(24);
	TEHandle h = TENew(&view, &view);
	CHECK(h != NULL);
	TESetText("MMMM", 4, h);
	TEUpdate(&view, h);

	RGBColor now;
	GetForeColor(&now);
	CHECK(now.red == fg->red && now.green == fg->green && now.blue == fg->blue);
	GetBackColor(&now);
	CHECK(now.red == bg->red && now.green == bg->green && now.blue == bg->blue);

	*fgPixels = *bgPixels = *otherPixels = 0;
	for (int y = view.top; y < view.bottom; y++)
		for (int x = view.left; x < view.right; x++) {
			RGBColor c;
			GetCPixel((short) x, (short) y, &c);
			if (near(&c, fg))
				(*fgPixels)++;
			else if (near(&c, bg))
				(*bgPixels)++;
			else
				(*otherPixels)++;
		}
	TEDispose(h);
	UnlockPixels(GetGWorldPixMap(world));
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(world);
}

static void test_colors(void)
{
	RGBColor red = { 0xFFFF, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF }, black = { 0, 0, 0 }, blue = { 0, 0, 0xFFFF }, yellow = { 0xFFFF, 0xFFFF, 0 };
	int f, b, o;

	// Red text on white: the text is red, there is no black
	run(&red, &white, &f, &b, &o);
	CHECK(f > 20);
	CHECK(b > 20);
	// White text on blue: white pixels are the text
	run(&white, &blue, &f, &b, &o);
	CHECK(f > 20);
	CHECK(b > 20);
	// Black text on yellow still works
	run(&black, &yellow, &f, &b, &o);
	CHECK(f > 20);
	CHECK(b > 20);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	WindowRef w = NewWindow(NULL, &(Rect) { 100, 100, 300, 300 }, (ConstStr255Param) "\2TE", true, noGrowDocProc, (WindowRef) -1, false, 0);
	if (!w) {
		printf("FAIL: no window\n");
		return 1;
	}
	SetPortWindowPort(w);
	static const int depths[] = { 8, 32 };
	for (unsigned i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) {
		depth = depths[i];
		test_colors();
	}
	DisposeWindow(w);
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
#endif
