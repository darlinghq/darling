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

// The styles that QuickDraw makes from a bitmap font that has only a plain strike (Inside Macintosh volume I, "QuickDraw", the
// character styles, and "The Font Manager", the screen's font characterization table: bold, outline and extend add a pixel to a
// character's width, shadow two, condense takes one away). 32-bit only. The font is made here: its 'A' is one pixel wide and five
// rows high, three above the base line and two below, 4 pixels of advance.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT(cond) do { if (!(cond)) { printf("FAIL line %d: %s (style 0x%x)\n", __LINE__, #cond, style); failures++; } } while (0)

#ifndef __LP64__

enum { kFamily = 200, kSize = 12, kPen = 8, kBase = 10 };

static int style;

// Big-endian words of the 'NFNT': the header, a strike of five rows of one word, the location table and the offset/width table
static const unsigned short font[] = {
	0x9000, 'A', 'A', 4, 0, 0xFFFE, 1, 5, 13, 3, 2, 0, 1,
	0x8000, 0x8000, 0x8000, 0x8000, 0x8000,
	0, 1, 1,
	0x0004, 0x0004, 0xFFFF
};

static int ink(int x, int y)  // x from the pen, y from the base line
{
	return GetPixel(kPen + x, kBase + y);
}

static void draw(Style face)
{
	Rect all = {0, 0, 24, 40};
	style = face;
	EraseRect(&all);
	TextFace(face);
	MoveTo(kPen, kBase);
	DrawChar('A');
}

int main(void)
{
	Handle data = NewHandle(sizeof(font));
	short i;
	for (i = 0; i < (short) (sizeof(font) / 2); i++) {
		((unsigned char *) *data)[2 * i] = font[i] >> 8;
		((unsigned char *) *data)[2 * i + 1] = font[i] & 0xFF;
	}

	FSRef folder, file;
	short resources = -1;
	UniChar name[] = {'q', 'd', 's', 't', 'y', 'l', 'e', 's'};
	if (FSFindFolder(kOnSystemDisk, kTemporaryFolderType, true, &folder) == noErr) {
		if (FSMakeFSRefUnicode(&folder, 8, name, kTextEncodingUnknown, &file) == noErr)
			FSDeleteObject(&file);
		if (FSCreateResourceFile(&folder, 8, name, kFSCatInfoNone, NULL, 0, NULL, &file, NULL) == noErr)
			FSOpenResourceFile(&file, 0, NULL, fsRdWrPerm, &resources);
	}
	if (resources < 0) {
		printf("FAIL: no resource file\n");
		return 1;
	}
	AddResource(data, 'NFNT', 128 * kFamily + kSize, (ConstStr255Param) "");

	Rect r = {0, 0, 24, 40};
	GWorldPtr world = NULL;
	NewGWorld(&world, 32, &r, NULL, NULL, 0);
	LockPixels(GetGWorldPixMap(world));
	SetGWorld(world, NULL);
	TextFont(kFamily);
	TextSize(kSize);

	draw(normal);
	EXPECT(CharWidth('A') == 4);
	EXPECT(ink(0, -3) && ink(0, 1) && !ink(1, -1) && !ink(2, 1));

	draw(bold);
	EXPECT(CharWidth('A') == 5);
	EXPECT(ink(0, -1) && ink(1, -1) && !ink(2, -1));

	draw(extend);
	EXPECT(CharWidth('A') == 5);
	EXPECT(ink(0, -1) && !ink(1, -1));

	draw(condense);
	EXPECT(CharWidth('A') == 3);

	// half a pixel of skew per row from the base line
	draw(italic);
	EXPECT(CharWidth('A') == 4);
	EXPECT(ink(1, -3) && !ink(0, -3) && ink(0, -1) && ink(-1, 1) && !ink(0, 1));

	// the underline is on the second row below the base line, and leaves a pixel free beside the descending stroke
	draw(underline);
	EXPECT(ink(0, 1) && !ink(1, 1) && ink(2, 1) && ink(3, 1) && !ink(4, 1));

	// hollow: the stroke itself is white, its border black
	draw(outline);
	EXPECT(CharWidth('A') == 5);
	EXPECT(ink(0, -1) && !ink(1, -1) && ink(2, -1) && !ink(3, -1) && ink(1, -4));

	draw(shadow);
	EXPECT(CharWidth('A') == 6);
	EXPECT(ink(0, -1) && !ink(1, -1) && ink(2, -1) && ink(3, -1) && !ink(4, -1));

	style = bold | extend;
	TextFace(style);
	EXPECT(StringWidth((ConstStr255Param) "\002AA") == 12);
	FontInfo info;
	GetFontInfo(&info);
	EXPECT(info.widMax == 6 && info.ascent == 3 && info.descent == 2);

	DisposeGWorld(world);
	CloseResFile(resources);
	FSDeleteObject(&file);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}

#else

int main(void)
{
	printf("PASS\n");
	return 0;
}

#endif
