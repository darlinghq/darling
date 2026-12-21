/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// The Quartz context of a 16-bit (thousands of colors) QuickDraw port: what it draws, fills and text alike, ends up in the port's
// 1-5-5-5 pixels, the pixels it does not touch keep their value, and the port's other pixels are not changed by QDEndCGContext. The
// pixel layout is the one of PixMap pixelFormat (Imaging With QuickDraw, "Pixel Formats"). i386 only.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__
static unsigned short pixelAt(GWorldPtr g, int x, int y)
{
	PixMapHandle pm = GetPortPixMap(g);
	const unsigned char* row = (const unsigned char*) GetPixBaseAddr(pm) + y * GetPixRowBytes(pm);
	// the pixel format of a 16-bit port is 1-5-5-5 in the byte order its pixel map says
	return (*pm)->pixelFormat == 0x4C353535 ? (unsigned short) (row[2 * x] | row[2 * x + 1] << 8)
		: (unsigned short) (row[2 * x] << 8 | row[2 * x + 1]);
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw ports are 32-bit only)\n");
	return 0;
#else
	GWorldPtr g = NULL;
	Rect r = {0, 0, 40, 96};
	expect("NewGWorld at 16 bits", NewGWorld(&g, 16, &r, NULL, NULL, 0) == noErr);
	if (!g)
		return 1;
	PixMapHandle pm = GetPortPixMap(g);
	expect("the pixel map has 16 bits", (*pm)->pixelSize == 16);
	SetGWorld(g, NULL);

	// a known first picture: every pixel is a 1-5-5-5 value of its own (a ramp), so unchanged pixels are recognizable
	LockPixels(pm);
	unsigned char* base = (unsigned char*) GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);
	int little = (*pm)->pixelFormat == 0x4C353535;
	for (int y = 0; y < 40; y++)
		for (int x = 0; x < 96; x++) {
			unsigned short v = (unsigned short) (((x & 31) << 10) | ((y & 31) << 5) | ((x + y) & 31));
			unsigned char* p = base + y * rowBytes + 2 * x;
			if (little) { p[0] = v & 0xFF; p[1] = v >> 8; } else { p[0] = v >> 8; p[1] = v & 0xFF; }
		}

	CGContextRef c = NULL;
	expect("QDBeginCGContext on a 16-bit port", QDBeginCGContext(g, &c) == noErr && c != NULL);
	if (!c)
		return 1;
	// a red square at the local (10, 10) to (20, 20); the context's y runs up from the lower left corner of the port
	CGContextSetRGBFillColor(c, 1, 0, 0, 1);
	CGContextFillRect(c, CGRectMake(10, 40 - 20, 10, 10));
	// text in white on a blue band
	CGContextSetRGBFillColor(c, 0, 0, 1, 1);
	CGContextFillRect(c, CGRectMake(30, 5, 60, 20));
	CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	CGContextSelectFont(c, "Helvetica", 14, kCGEncodingMacRoman);
	CGContextShowTextAtPoint(c, 32, 10, "Wave", 4);
	expect("QDEndCGContext", QDEndCGContext(g, &c) == noErr);

	expect("a filled pixel is the 1-5-5-5 red", pixelAt(g, 15, 15) == 0x7C00);
	expect("the band is the 1-5-5-5 blue where there is no text", pixelAt(g, 88, 20) == 0x001F);
	int white = 0;
	for (int y = 12; y < 36; y++)
		for (int x = 30; x < 90; x++)
			if (pixelAt(g, x, y) == 0x7FFF)
				white++;
	expect("the text left white pixels in the band", white > 10);
	int untouched = 1;
	for (int y = 0; y < 40 && untouched; y++)
		for (int x = 0; x < 96; x++) {
			if ((x >= 10 && x < 20 && y >= 10 && y < 20) || (x >= 30 && y >= 10 && y < 35))
				continue;
			unsigned short v = (unsigned short) (((x & 31) << 10) | ((y & 31) << 5) | ((x + y) & 31));
			if (pixelAt(g, x, y) != v) {
				untouched = 0;
				break;
			}
		}
	expect("the pixels the drawing did not touch keep their value", untouched);
	UnlockPixels(pm);
	DisposeGWorld(g);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
