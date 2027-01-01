// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// Covers a quirk (see unpack_row() in QDPictures.c): DrawPicture() draws a picture whose packed rows do not unpack to exactly the
// bytes of a row. A repeat that goes past the end of the row is cut there, and a row that ends early is no error. Observed on
// Mac OS X 10.14.4.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

enum { kRows = 4, kWidth = 16 };

static unsigned char picture[512];
static int length;
static int failures;

static void byte(int v) { picture[length++] = v; }
static void word(int v) { byte(v >> 8); byte(v & 255); }
static void longWord(long v) { word(v >> 16); word(v & 65535); }
static void rectangle(void) { word(0); word(0); word(kRows); word(kWidth); }

// An 8-bit picture whose row y is one repeat of the color y % 3 + 1, sixteen pixels long except for row 1, which repeats it
// `second` times
static void build(int second)
{
	length = 0;
	word(0); rectangle();
	word(0x0011); word(0x02FF);
	word(0x0C00); word(-2); word(0); longWord(0x00480000); longWord(0x00480000); rectangle(); longWord(0);
	word(0x0001); word(10); rectangle();
	word(0x0098); word(0x8000 | kWidth); rectangle();
	word(0); word(0); longWord(0); longWord(0x00480000); longWord(0x00480000);
	word(0); word(8); word(1); word(8); longWord(0); longWord(0); longWord(0);
	longWord(0); word(0); word(3);	// the color table: white, red, green, blue
	word(0); word(0xFFFF); word(0xFFFF); word(0xFFFF);
	word(1); word(0xFFFF); word(0); word(0);
	word(2); word(0); word(0xFFFF); word(0);
	word(3); word(0); word(0); word(0xFFFF);
	rectangle(); rectangle(); word(0);
	for (int y = 0; y < kRows; y++)
	{
		byte(2);
		byte(257 - (y == 1 ? second : kWidth));
		byte(y % 3 + 1);
	}
	if (length & 1)
		byte(0);
	word(0x00FF);
	picture[0] = length >> 8;
	picture[1] = length & 255;
}

int main(void)
{
	static const int seconds[] = { 16, 24, 40, 8, 2 };
	static const unsigned char colors[3][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };
	Rect bounds = { 0, 0, kRows, kWidth };
	GWorldPtr world = NULL;

	if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	for (int c = 0; c < 5; c++)
	{
		Handle handle = NULL;

		build(seconds[c]);
		PtrToHand(picture, &handle, length);
		EraseRect(&bounds);
		DrawPicture((PicHandle) handle, &bounds);
		OSErr error = QDError();
		if (error != noErr)
		{
			printf("FAIL %d: QDError %d\n", seconds[c], error);
			failures++;
		}
		PixMapHandle pixels = GetGWorldPixMap(world);
		for (int y = 0; y < kRows; y++)
		{
			const unsigned char* row = (const unsigned char*) GetPixBaseAddr(pixels) + y * ((*pixels)->rowBytes & 0x3FFF);
			// What a short row's data does not reach is not defined, and there the row after a short one can differ too
			if (seconds[c] < kWidth && y == 2)
				continue;
			int defined = y == 1 && seconds[c] < kWidth ? seconds[c] : kWidth;

			for (int x = 0; x < defined; x++)
				if (memcmp(row + 4 * x + 1, colors[y % 3], 3) != 0)
				{
					printf("FAIL %d: pixel %d,%d is %02x%02x%02x\n", seconds[c], x, y, row[4 * x + 1], row[4 * x + 2], row[4 * x + 3]);
					failures++;
					break;
				}
		}
		DisposeHandle(handle);
	}
	printf("%s: %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
