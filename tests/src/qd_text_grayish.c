// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw text in the grayishTextOr mode (32-bit only). Inside Macintosh: Text, "The grayishTextOr Transfer Mode": dimmed text, in color
// with a blend of the foreground and background colors, in black and white dithered. In a 32-bit world the blend is the mean of the two
// colors, rounded down, and the background is not painted (observed on Mac OS X 10.14.4, i386). The checkerboard of the black and white
// case is Darling's choice of dither.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_text_grayish (no 64-bit API)\n");
	return 77;
}
#else

enum { kWidth = 60, kHeight = 30 };
static const Rect kBounds = { 0, 0, kHeight, kWidth };
static int failures;

static void check(const char* what, Boolean ok)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

// The text drawn with the mode over a world painted with the paint color, into pixels: 0xRRGGBB in a 32-bit world, 0 or 1 in a 1-bit one
static void draw(int depth, const RGBColor* fg, const RGBColor* bg, const RGBColor* paint, short mode, short font, short size,
	UInt32 into[kHeight][kWidth])
{
	GWorldPtr world;
	PixMapHandle map;

	if (NewGWorld(&world, (short) depth, &kBounds, NULL, NULL, 0) != noErr)
	{
		check("NewGWorld", false);
		return;
	}
	map = GetGWorldPixMap(world);
	LockPixels(map);
	SetGWorld(world, NULL);
	RGBForeColor(paint);
	PaintRect(&kBounds);
	RGBForeColor(fg);
	RGBBackColor(bg);
	TextFont(font);
	TextSize(size);
	TextMode(mode);
	MoveTo(3, 22);
	DrawString("\pHIm");
	check("the port keeps the mode", GetPortTextMode(world) == mode);
	for (int y = 0; y < kHeight; y++)
	{
		const UInt8* row = (const UInt8*) GetPixBaseAddr(map) + y * (GetPixRowBytes(map) & 0x3fff);

		for (int x = 0; x < kWidth; x++)
		{
			if (depth == 32)
				into[y][x] = (UInt32) row[4 * x + 1] << 16 | (UInt32) row[4 * x + 2] << 8 | row[4 * x + 3];
			else
				into[y][x] = (row[x / 8] >> (7 - x % 8)) & 1;
		}
	}
	SetGWorld((CGrafPtr) NULL, NULL);
	DisposeGWorld(world);
}

// Each component within one step: Quartz fills round a component of the port's color either way
static Boolean near(UInt32 a, UInt32 b)
{
	for (int shift = 0; shift < 24; shift += 8)
	{
		int difference = (int) (a >> shift & 0xff) - (int) (b >> shift & 0xff);

		if (difference < -1 || difference > 1)
			return false;
	}
	return true;
}

static void color(const char* what, const RGBColor* fg, const RGBColor* bg, const RGBColor* paint, UInt32 back, UInt32 ink, UInt32 dim)
{
	UInt32 plain[kHeight][kWidth], gray[kHeight][kWidth];
	int pixels = 0, wrong = 0;

	// QuickDraw's own bitmap font: no antialiasing
	draw(32, fg, bg, paint, srcOr, 4, 9, plain);
	draw(32, fg, bg, paint, grayishTextOr, 4, 9, gray);
	for (int y = 0; y < kHeight; y++)
		for (int x = 0; x < kWidth; x++)
		{
			pixels += near(plain[y][x], ink);
			if (near(plain[y][x], ink))
				wrong += !near(gray[y][x], dim);
			else if (plain[y][x] == back)
				wrong += gray[y][x] != back;
		}
	if (pixels == 0 || wrong != 0)
		printf("%s: %d glyph pixels, %d wrong\n", what, pixels, wrong);
	check(what, pixels > 0 && wrong == 0);
}

int main(void)
{
	const RGBColor black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff }, red = { 0xffff, 0, 0 }, blue = { 0, 0, 0xffff },
		green = { 0, 0xffff, 0 };
	UInt32 plain[kHeight][kWidth], gray[kHeight][kWidth];
	int all = 0, kept = 0, stray = 0, pattern = 0;

	color("black on white", &black, &white, &white, 0xffffff, 0x000000, 0x7f7f7f);
	color("red, blue background, over green", &red, &blue, &green, 0x00ff00, 0xff0000, 0x7f007f);
	color("red on white", &red, &white, &white, 0xffffff, 0xff0000, 0xff7f7f);
	color("white, black background, over black", &white, &black, &black, 0x000000, 0xffffff, 0x7f7f7f);

	draw(1, &black, &white, &white, srcOr, 4, 9, plain);
	draw(1, &black, &white, &white, grayishTextOr, 4, 9, gray);
	for (int y = 0; y < kHeight; y++)
		for (int x = 0; x < kWidth; x++)
		{
			all += plain[y][x];
			kept += gray[y][x];
			stray += gray[y][x] && !plain[y][x];
			pattern += gray[y][x] != (plain[y][x] && ((x + y) & 1) == 0);
		}
	check("1-bit: the glyphs are dithered", all > 0 && kept > all / 4 && kept < all * 3 / 4);
	check("1-bit: nothing outside the glyphs", stray == 0);
	check("1-bit: a checkerboard", pattern == 0);

	printf(failures ? "FAIL qd_text_grayish\n" : "PASS qd_text_grayish\n");
	return failures != 0;
}
#endif
