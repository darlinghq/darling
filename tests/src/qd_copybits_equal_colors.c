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

// CopyBits between 8-bit offscreen worlds whose color tables hold the same colors under different seeds, entries 1 to 244
// black (a palette faded to black). i386 only. Outside the classic environment the colors are matched again, and every black
// entry becomes 255, as observed black-box on Mac OS X 10.14.4 (i386). In the classic environment (the classic launcher's
// _QDSetWindowPortsOnScreen) a value whose color is the same in both tables is kept (QUIRK, QDDrawing.c, same_color_at), and an
// entry that differs is still matched by color.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char *what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

extern void _QDSetWindowPortsOnScreen(Boolean on);

static const unsigned char pix[8] = {0, 1, 2, 10, 100, 200, 254, 255};

// The 8-bit standard table with entries 1 to 244 black, and entry `odd` red (none for 0), under a seed of its own
static CTabHandle fadedTable(int odd)
{
	CTabHandle t = GetCTable(8);
	for (int i = 1; i <= 244; i++)
		(*t)->ctTable[i].rgb = (RGBColor) {0, 0, 0};
	if (odd)
		(*t)->ctTable[odd].rgb = (RGBColor) {0xFFFF, 0, 0};
	CTabChanged(t);
	return t;
}

static GWorldPtr world(CTabHandle t)
{
	Rect r = {0, 0, 4, 8};
	GWorldPtr w = NULL;
	if (NewGWorld(&w, 8, &r, t, NULL, 0) != noErr || !w)
		return NULL;
	LockPixels(GetGWorldPixMap(w));
	return w;
}

// Copies the eight values from a world with the source table into one with the destination table and gives the result in out
static int copy(CTabHandle st, CTabHandle dt, unsigned char *out)
{
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	GWorldPtr s = world(st), d = world(dt);
	if (!s || !d)
		return 0;
	unsigned char *p = (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(s)), *q = (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(d));
	for (int i = 0; i < 8; i++) {
		p[i] = pix[i];
		q[i] = 7;
	}
	SetGWorld(d, NULL);
	RGBColor black = {0, 0, 0}, white = {0xFFFF, 0xFFFF, 0xFFFF};
	RGBForeColor(&black);
	RGBBackColor(&white);
	Rect r = {0, 0, 4, 8};
	CopyBits(GetPortBitMapForCopyBits(s), GetPortBitMapForCopyBits(d), &r, &r, srcCopy, NULL);
	int different = (*(*GetGWorldPixMap(s))->pmTable)->ctSeed != (*(*GetGWorldPixMap(d))->pmTable)->ctSeed;
	for (int i = 0; i < 8; i++)
		out[i] = q[i];
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(s);
	DisposeGWorld(d);
	return different;
}

static int same(const unsigned char *a, const unsigned char *b)
{
	for (int i = 0; i < 8; i++)
		if (a[i] != b[i])
			return 0;
	return 1;
}

int main(void)
{
	unsigned char out[8];
	static const unsigned char matched[8] = {0, 255, 255, 255, 255, 255, 254, 255};
	static const unsigned char kept[8] = {0, 1, 2, 10, 100, 200, 254, 255};

	expect("tables of different seeds", copy(fadedTable(0), fadedTable(0), out));
	expect("outside the classic environment equal black entries are matched again to 255 (observed on 10.14.4)", same(out, matched));

	_QDSetWindowPortsOnScreen(true);
	expect("tables of different seeds (classic)", copy(fadedTable(0), fadedTable(0), out));
	expect("quirk: in the classic environment a value whose color is the same in both tables is kept", same(out, kept));
	// entry 10 red in the source only: its pixel is matched by color to another entry, the others are kept
	copy(fadedTable(10), fadedTable(0), out);
	expect("quirk: an entry whose color differs is matched by color", out[3] != 10 && out[1] == 1 && out[2] == 2 && out[4] == 100 && out[5] == 200);
	_QDSetWindowPortsOnScreen(false);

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
