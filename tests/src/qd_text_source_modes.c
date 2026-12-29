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

// DrawText in the Boolean source modes, into offscreen worlds of 8 and 32 bits a pixel. i386 only. The glyphs act as the black pixels
// of a source and the rest of the text's box as the white ones (Imaging With QuickDraw, Table 4-1): notSrcCopy paints the glyphs in
// the background color and the rest of the box in the foreground color, srcBic paints the glyphs in the background color. The world
// is filled with a third color first, so the test can tell what each mode painted.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>

static int failures = 0;

static void expect(const char *what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static const RGBColor red = {0xFFFF, 0, 0}, black = {0, 0, 0}, white = {0xFFFF, 0xFFFF, 0xFFFF};

struct counts { int red, black, white; };

// Close to the color: the glyphs of an outline font are antialiased in a direct world, and a full pixel of light text on a dark
// background need not come out exactly white
static int same(RGBColor a, RGBColor b)
{
	return abs((int) a.red - (int) b.red) <= 0x2000 && abs((int) a.green - (int) b.green) <= 0x2000 && abs((int) a.blue - (int) b.blue) <= 0x2000;
}

// Draws "HH" at (4, 20) in the mode, with a black foreground and a white background, on red, and counts the colors in the box of the
// text: from 8 pixels above the baseline to the baseline, as wide as the text
static struct counts draw(short depth, short mode)
{
	struct counts n = {0, 0, 0};
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	Rect r = {0, 0, 32, 64};
	GWorldPtr w = NULL;
	if (NewGWorld(&w, depth, &r, NULL, NULL, 0) != noErr || !w)
		return n;
	LockPixels(GetGWorldPixMap(w));
	SetGWorld(w, NULL);
	RGBForeColor(&red);
	PaintRect(&r);
	RGBForeColor(&black);
	RGBBackColor(&white);
	TextFont(21); // Helvetica
	TextSize(12);
	TextMode(mode);
	MoveTo(4, 20);
	DrawText("HH", 0, 2);
	short width = TextWidth("HH", 0, 2);
	for (short y = 12; y < 20; y++)
		for (short x = 4; x < 4 + width; x++) {
			RGBColor c;
			GetCPixel(x, y, &c);
			if (same(c, red))
				n.red++;
			else if (same(c, black))
				n.black++;
			else if (same(c, white))
				n.white++;
		}
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(w);
	return n;
}

int main(void)
{
	static const short depths[2] = {8, 32};
	for (int i = 0; i < 2; i++) {
		char what[128];
		struct counts or_ = draw(depths[i], srcOr), copy = draw(depths[i], srcCopy), not_ = draw(depths[i], notSrcCopy),
			bic = draw(depths[i], srcBic);
		snprintf(what, sizeof what, "%d bits: srcOr paints black glyphs and leaves the rest (%d black, %d red)", depths[i], or_.black, or_.red);
		expect(what, or_.black > 0 && or_.red > or_.black && or_.white == 0);
		snprintf(what, sizeof what, "%d bits: srcCopy paints black glyphs on white (%d black, %d white, %d red)", depths[i], copy.black, copy.white, copy.red);
		expect(what, copy.black > 0 && copy.white > copy.black && copy.red == 0);
		snprintf(what, sizeof what, "%d bits: notSrcCopy paints white glyphs on black (%d black, %d white, %d red)", depths[i], not_.black, not_.white, not_.red);
		expect(what, not_.white > 0 && not_.black > not_.white && not_.red == 0);
		snprintf(what, sizeof what, "%d bits: notSrcCopy is srcCopy with the colors swapped (exactly, in 8 bits) (%d/%d white, %d/%d black)", depths[i], not_.white, copy.black, not_.black, copy.white);
		expect(what, depths[i] != 8 || (not_.white == copy.black && not_.black == copy.white));
		snprintf(what, sizeof what, "%d bits: srcBic paints the glyphs white and leaves the rest (%d white, %d red, %d black)", depths[i], bic.white, bic.red, bic.black);
		expect(what, bic.white > 0 && bic.red > bic.white && bic.black == 0 && (depths[i] != 8 || (bic.white == or_.black && bic.red == or_.red)));
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}

#else

int main(void)
{
	printf("PASS (i386 only)\n");
	return 0;
}

#endif
