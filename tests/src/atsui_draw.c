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

// ATSUI drawing and measuring: ATSUDrawText into a Quartz context (the kATSUCGContextTag layout control) and, in 32-bit code,
// into the current QuickDraw port; the unjustified bounds, glyph bounds, caret positions (ATSUOffsetToPosition) and hit
// testing (ATSUPositionToOffset). The behaviour is the documented one (ATSUI Reference, "Drawing Text" and "Hit-Testing");
// glyph shapes are not compared, only where ink goes and how far apart things are.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

enum { kWidth = 300, kHeight = 80 };

// How many bytes of the bitmap are not zero in the columns from x0 up to x1
static int inkBetween(const unsigned char* base, size_t rowBytes, int x0, int x1)
{
	int n = 0;
	for (int y = 0; y < kHeight; y++)
		for (int x = x0; x < x1; x++)
			for (int c = 0; c < 4; c++)
				if (base[y * rowBytes + x * 4 + c])
					n++;
	return n;
}

int main(void)
{
	static const UniChar text[] = {'W','o','r','l','d',' ','o','f',' ','T','e','x','t'};
	enum { kLength = 13 };
	ATSUStyle style;
	ATSUCreateStyle(&style);
	Fixed size = 24 << 16;
	ATSUAttributeTag tag = kATSUSizeTag;
	ByteCount bytes = sizeof(size);
	ATSUAttributeValuePtr value = &size;
	ATSUSetAttributes(style, 1, &tag, &bytes, &value);
	ATSUTextLayout layout;
	ATSUCreateTextLayoutWithTextPtr(text, 0, kLength, kLength, 1, (UniCharCount[]) {kLength}, (ATSUStyle[]) {style}, &layout);

	// Measuring
	ATSUTextMeasurement before = -1, after = -1, ascent = -1, descent = -1;
	expect("ATSUGetUnjustifiedBounds", ATSUGetUnjustifiedBounds(layout, 0, kLength, &before, &after, &ascent, &descent) == noErr);
	expect("the text has a width", before == 0 && after > (30 << 16) && after < (400 << 16));
	expect("the line has a height above and below the baseline", ascent > (10 << 16) && descent > (1 << 16) && ascent < (60 << 16));
	ATSUTextMeasurement halfBefore, halfAfter;
	ATSUGetUnjustifiedBounds(layout, 0, 5, &halfBefore, &halfAfter, NULL, NULL);
	expect("part of the text is narrower", halfAfter > 0 && halfAfter < after);
	expect("a range outside the text", ATSUGetUnjustifiedBounds(layout, 5, 100, &before, &after, &ascent, &descent) == kATSUInvalidTextRangeErr);

	// Where the offsets are: the caret moves right with the offset and is as tall as the line
	ATSUCaret main, second;
	Boolean split = true;
	Fixed last = -1;
	int increasing = 1;
	for (UniCharArrayOffset i = 0; i <= kLength; i++) {
		if (ATSUOffsetToPosition(layout, i, true, &main, &second, &split) != noErr) {
			increasing = 0;
			break;
		}
		if (main.fX < last)
			increasing = 0;
		last = main.fX;
	}
	expect("the caret moves to the right", increasing);
	ATSUOffsetToPosition(layout, 0, true, &main, &second, &split);
	expect("the first caret is at the start of the line", main.fX == 0 && !split && second.fX == main.fX);
	expect("the caret spans the line", main.fY == -ascent && main.fDeltaY == descent && main.fDeltaX == main.fX);
	ATSUOffsetToPosition(layout, kLength, true, &main, &second, &split);
	expect("the last caret is at the end of the line", main.fX == after || (main.fX - after < 65536 && after - main.fX < 65536));
	expect("an offset outside", ATSUOffsetToPosition(layout, 99, true, &main, &second, &split) == kATSUInvalidTextRangeErr);

	// Hit testing is the inverse
	ATSUOffsetToPosition(layout, 5, true, &main, NULL, NULL);
	UniCharArrayOffset hit = 0, secondary = 0;
	Boolean leading = false;
	expect("a position at a glyph edge", ATSUPositionToOffset(layout, main.fX, 0, &hit, &leading, &secondary) == noErr && hit == 5);
	hit = 0;
	expect("a position a little right of the start of the first glyph", ATSUPositionToOffset(layout, 1 << 16, 0, &hit, &leading, &secondary) == noErr && hit == 0 && leading);
	hit = 0;
	expect("a position beyond the line", ATSUPositionToOffset(layout, 5000 << 16, 0, &hit, &leading, &secondary) == noErr && hit == kLength);
	hit = 0;
	expect("a position before the line", ATSUPositionToOffset(layout, -500 << 16, 0, &hit, &leading, &secondary) == noErr && hit == 0);

	// Glyph bounds: a box from the caret of the start to the caret of the end
	ATSTrapezoid box;
	ItemCount boxes = 0;
	ATSUOffsetToPosition(layout, 2, true, &main, NULL, NULL);
	ATSUOffsetToPosition(layout, 6, true, &second, NULL, NULL);
	expect("ATSUGetGlyphBounds", ATSUGetGlyphBounds(layout, 100 << 16, 50 << 16, 2, 4, 0, 1, &box, &boxes) == noErr && boxes == 1);
	expect("the box is as wide as the range", box.upperLeft.x == (100 << 16) + main.fX && box.upperRight.x == (100 << 16) + second.fX
			&& box.lowerLeft.x == box.upperLeft.x && box.lowerRight.x == box.upperRight.x);
	expect("the box is as tall as the line", box.upperLeft.y == (50 << 16) - ascent && box.lowerLeft.y == (50 << 16) + descent);
	expect("a count without a buffer", ATSUGetGlyphBounds(layout, 0, 0, 0, kLength, 0, 0, NULL, &boxes) == noErr && boxes == 1);
	Rect image;
	expect("ATSUMeasureTextImage", ATSUMeasureTextImage(layout, 0, kLength, 20 << 16, 40 << 16, &image) == noErr);
	expect("the image is where the ink is: above the baseline of the line, to the right of its start", image.left >= 19 && image.right >= 20 + 30 && image.top < 40 && image.top > 40 - 40 && image.bottom <= 40 + 12);

	// Drawing into a Quartz context
	size_t rowBytes = kWidth * 4;
	unsigned char* pixels = calloc(kHeight, rowBytes);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, kWidth, kHeight, 8, rowBytes, space, kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	ATSUAttributeTag contextTag = kATSUCGContextTag;
	ByteCount contextSize = sizeof(context);
	ATSUAttributeValuePtr contextValue = &context;
	expect("the context as a layout control", ATSUSetLayoutControls(layout, 1, &contextTag, &contextSize, &contextValue) == noErr);
	CGContextRef gotContext = NULL;
	expect("and back", ATSUGetLayoutControl(layout, kATSUCGContextTag, sizeof(gotContext), &gotContext, NULL) == noErr && gotContext == context);
	expect("ATSUDrawText", ATSUDrawText(layout, 0, kLength, 20 << 16, 30 << 16) == noErr);
	CGContextFlush(context);
	expect("something was drawn", inkBetween(pixels, rowBytes, 20, 250) > 0);
	expect("nothing was drawn left of the text", inkBetween(pixels, rowBytes, 0, 15) == 0);
	// A line of the text only
	memset(pixels, 0, kHeight * rowBytes);
	expect("a part of the text", ATSUDrawText(layout, 0, 5, 20 << 16, 30 << 16) == noErr);
	CGContextFlush(context);
	int partInk = inkBetween(pixels, rowBytes, 20, 280);
	int rightPart = inkBetween(pixels, rowBytes, 20 + (int) (halfAfter >> 16) + 4, 280);
	expect("a part of the text is drawn only where it is", partInk > 0 && rightPart == 0);
	expect("a range outside", ATSUDrawText(layout, 5, 100, 0, 0) == kATSUInvalidTextRangeErr);
	CGContextRelease(context);

#ifndef __LP64__
	// Drawing into the current port at the pen location
	GWorldPtr world = NULL;
	Rect bounds = {0, 0, kHeight, kWidth};
	expect("NewGWorld", NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	SetPort(world);
	MoveTo(20, 40);
	ATSUTextLayout portLayout;
	ATSUCreateTextLayoutWithTextPtr(text, 0, kLength, kLength, 1, (UniCharCount[]) {kLength}, (ATSUStyle[]) {style}, &portLayout);
	expect("ATSUDrawText into the port at the pen", ATSUDrawText(portLayout, 0, kLength, kATSUUseGrafPortPenLoc, kATSUUseGrafPortPenLoc) == noErr);
	PixMapHandle pm = GetPortPixMap(world);
	unsigned char* base = (unsigned char*) GetPixBaseAddr(pm);
	long portRowBytes = GetPixRowBytes(pm);
	int lit = 0, litAbove = 0;
	for (int y = 0; y < kHeight; y++)
		for (int x = 0; x < kWidth; x++)
			for (int c = 0; c < 4; c++)
				if (base[y * portRowBytes + x * 4 + c]) {
					lit++;
					if (y < 40 - (int) (ascent >> 16) - 2)
						litAbove++;
				}
	expect("ink in the port", lit > 0);
	expect("the text stands on the pen's line (nothing above its ascent)", litAbove == 0);
	ATSUDisposeTextLayout(portLayout);
	DisposeGWorld(world);
#endif
	free(pixels);
	ATSUDisposeTextLayout(layout);
	ATSUDisposeStyle(style);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
