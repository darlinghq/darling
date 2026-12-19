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

// A Quartz context of a 16-bit QuickDraw port (QDBeginCGContext) and QuickDraw drawing in the same port while the context is out: the
// context's drawing and QuickDraw's both end up in the port's pixels when QDEndCGContext gives the context back; the pixels the context
// did not draw keep what QuickDraw drew in them (a context given back must not put a stale picture of the port over them). i386 only.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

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
	SetGWorld(g, NULL);
	LockPixels(GetPortPixMap(g));
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, red = {0xFFFF, 0, 0};
	RGBBackColor(&white);
	EraseRect(&r);

	CGContextRef c = NULL;
	expect("QDBeginCGContext on a 16-bit port", QDBeginCGContext(g, &c) == noErr && c != NULL);
	if (!c)
		return 1;

	// QuickDraw draws a red square at the local (10, 10) to (20, 20) while the context is out
	Rect redSquare = {10, 10, 20, 20};
	RGBForeColor(&red);
	PaintRect(&redSquare);
	expect("the QuickDraw drawing is in the port at once", pixelAt(g, 15, 15) == 0x7C00);

	// the context draws a blue square at the local (50, 10) to (60, 20); its y runs up from the lower left corner of the port
	CGContextSetRGBFillColor(c, 0, 0, 1, 1);
	CGContextFillRect(c, CGRectMake(50, 40 - 20, 10, 10));
	expect("QDEndCGContext", QDEndCGContext(g, &c) == noErr);

	expect("what the context drew is in the port", pixelAt(g, 55, 15) == 0x001F);
	expect("what QuickDraw drew while the context was out is still in the port", pixelAt(g, 15, 15) == 0x7C00);
	expect("an untouched pixel is as it was", pixelAt(g, 80, 30) == 0x7FFF);

	DisposeGWorld(g);
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
#endif
}
