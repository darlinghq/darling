// Copyright (C) 2026 Lubos Dolezel
//
// The rowBytes field of the pixel map is what QuickDraw goes by (Inside Macintosh: Imaging With QuickDraw, "The PixMap Record"): a program
// that stores a shorter row length there, which its offscreen world's memory holds, writes its pixels with that length, and CopyBits, the
// drawing calls and GetCPixel read and write the same rows. A program that unpacks pictures of its own does this.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

enum { WIDTH = 64, HEIGHT = 16 };

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	Rect bounds = { 0, 0, HEIGHT, WIDTH };
	GWorldPtr source = NULL, copy = NULL;
	CGrafPtr port;
	GDHandle device;

	CHECK(NewGWorld(&source, 8, &bounds, NULL, NULL, 0) == noErr);
	CHECK(NewGWorld(&copy, 8, &bounds, NULL, NULL, 0) == noErr);
	if (!source || !copy)
		return 1;

	PixMapHandle map = GetGWorldPixMap(source);
	long made = GetPixRowBytes(map);
	unsigned char *pixels = (unsigned char *) GetPixBaseAddr(map);

	CHECK(made >= WIDTH);
	CHECK(LockPixels(map));
	// the high bit says that the record is a pixel map
	(*map)->rowBytes = (short) (0x8000 | WIDTH);
	CHECK(GetPixRowBytes(map) == WIDTH);

	// row y holds the index y, in rows of WIDTH bytes
	for (int y = 0; y < HEIGHT; y++)
		memset(pixels + y * WIDTH, y, WIDTH);

	GetGWorld(&port, &device);
	CHECK(LockPixels(GetGWorldPixMap(copy)));
	SetGWorld(copy, NULL);
	CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(copy), &bounds, &bounds, srcCopy, NULL);
	CHECK(QDError() == noErr);

	const unsigned char *copied = (const unsigned char *) GetPixBaseAddr(GetGWorldPixMap(copy));
	long copyRow = GetPixRowBytes(GetGWorldPixMap(copy));
	int wrong = 0;

	for (int y = 0; y < HEIGHT; y++)
		for (int x = 0; x < WIDTH; x++)
			wrong += copied[y * copyRow + x] != y;
	CHECK(wrong == 0);

	// drawing goes into the same rows: black is the last index of the standard table of 8 bits
	Rect line = { 5, 0, 6, WIDTH };
	RGBColor black = { 0, 0, 0 };

	SetGWorld(source, NULL);
	RGBForeColor(&black);
	PaintRect(&line);
	CHECK(pixels[5 * WIDTH] == 0xFF && pixels[5 * WIDTH + WIDTH - 1] == 0xFF);
	CHECK(pixels[5 * WIDTH - 1] == 4 && pixels[6 * WIDTH] == 6);
	SetGWorld(port, device);

	// and the made length can be stored back
	(*map)->rowBytes = (short) (0x8000 | made);
	CHECK(GetPixRowBytes(map) == made);

	DisposeGWorld(source);
	DisposeGWorld(copy);
	printf(g_failures ? "%d failures\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
