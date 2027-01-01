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

// A graphics device that the program makes with NewGDevice for an offscreen pixel map, drawn into with the colour fills, and the
// Color Manager's calls on it. i386 only. The expected values are those of the documentation (Inside Macintosh: Imaging With
// QuickDraw, "Graphics Devices"; Advanced Color Imaging, "Color Manager") and of the standard 8-bit color table.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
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

enum { kSide = 32, kWhiteIndex = 0, kRedIndex = 35 };

static unsigned char pixels[kSide * kSide];
static int order[4], calls = 0;

static Boolean answeringSearch(RGBColor* rgb, long* position)
{
	order[calls++ & 3] = 1;
	// what the function before it changed the color to
	*position = rgb->blue == 0x4321 ? 77 : 78;
	return true;
}

static Boolean passingSearch(RGBColor* rgb, long* position)
{
	order[calls++ & 3] = 2;
	rgb->blue = 0x4321;
	return false;
}

static void redComplement(RGBColor* rgb)
{
	rgb->red = 0xFFFF;
	rgb->green = rgb->blue = 0;
}

static GDHandle makeDevice(void)
{
	GDHandle gd = NewGDevice(0, -1);
	if (!gd)
		return NULL;
	expect("a new device has no attributes", (*gd)->gdFlags == 0);
	expect("a new device is indexed", (*gd)->gdType == 0 && (*gd)->gdPMap != NULL);
	PixMapHandle pm = (*gd)->gdPMap;
	Rect bounds = {0, 0, kSide, kSide};
	(*pm)->baseAddr = (Ptr) pixels;
	(*pm)->rowBytes = (short) (0x8000 | kSide);
	(*pm)->bounds = bounds;
	(*pm)->pixelSize = 8;
	(*pm)->cmpCount = 1;
	(*pm)->cmpSize = 8;
	(*pm)->pixelType = 0;
	DisposeCTable((*pm)->pmTable);
	(*pm)->pmTable = GetCTable(8);
	(*gd)->gdRect = bounds;
	SetDeviceAttribute(gd, 0, true);
	return gd;
}

static void testDrawing(void)
{
	static UInt8 record[256];
	CGrafPtr port = (CGrafPtr) record;
	OpenCPort(port);
	SetPortPix((*GetGDevice())->gdPMap);
	expect("the port takes the device's pixel map", QDError() == noErr);

	PixPatHandle pattern = NewPixPat();
	RGBColor red = {0xFFFF, 0, 0};
	MakeRGBPat(pattern, &red);
	Rect r = {4, 4, 12, 12};
	FillCRect(&r, pattern);
	expect("FillCRect fills the rectangle", pixels[8 * kSide + 8] == kRedIndex && pixels[4 * kSide + 4] == kRedIndex);
	expect("FillCRect leaves the rest", pixels[12 * kSide + 12] == kWhiteIndex && pixels[0] == kWhiteIndex);

	Rect oval = {16, 16, 30, 30};
	FillCOval(&oval, pattern);
	expect("FillCOval fills the middle", pixels[23 * kSide + 23] == kRedIndex);
	expect("FillCOval leaves the corner", pixels[16 * kSide + 16] == kWhiteIndex);

	Rect round = {16, 2, 30, 14};
	FillCRoundRect(&round, 6, 6, pattern);
	expect("FillCRoundRect fills the middle", pixels[23 * kSide + 8] == kRedIndex);
	Rect arc = {0, 16, 14, 30};
	FillCArc(&arc, 0, 90, pattern);
	expect("FillCArc fills the quarter", pixels[4 * kSide + 25] == kRedIndex && pixels[10 * kSide + 19] == kWhiteIndex);

	DisposePixPat(pattern);
	CloseCPort(port);
}

static void testColorManager(void)
{
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, odd = {0x1234, 0x5678, 0x9ABC}, c;

	expect("RealColor of a table color", RealColor(&white));
	expect("RealColor of a color not in the table", !RealColor(&odd));

	c = white;
	InvertColor(&c);
	expect("InvertColor is the one's complement", c.red == 0 && c.green == 0 && c.blue == 0);
	AddComp(redComplement);
	InvertColor(&c);
	expect("InvertColor calls the complement function", c.red == 0xFFFF && c.green == 0 && c.blue == 0);
	DelComp(redComplement);
	InvertColor(&c);
	expect("DelComp restores the default", c.red == 0 && c.green == 0xFFFF && c.blue == 0xFFFF);

	// the function added last is at the head of the list
	AddSearch(answeringSearch);
	AddSearch(passingSearch);
	calls = 0;
	expect("Color2Index gives the search function's position", Color2Index(&odd) == 77);
	expect("the search functions are called from the head", calls == 2 && order[0] == 2 && order[1] == 1);
	expect("the caller's color is not changed", odd.blue == 0x9ABC);
	DelSearch(passingSearch);
	expect("DelSearch removes one function", Color2Index(&odd) == 78);
	DelSearch(answeringSearch);
	expect("the default search again", Color2Index(&white) == kWhiteIndex);

	SetClientID(5);
	expect("SetClientID sets gdID", (*GetGDevice())->gdID == 5);

	CTabHandle wanted = GetCTable(1);
	(*wanted)->ctTable[0].rgb = (RGBColor) {0xFFFF, 0, 0};
	GetSubTable(wanted, 4, NULL);
	expect("GetSubTable stores the index", (*wanted)->ctTable[0].value == kRedIndex);

	struct {
		short reqLSize;
		short reqLData[1];
	} request = {0, {7}};
	RestoreEntries(wanted, NULL, (ReqListRec*) &request);
	Index2Color(7, &c);
	expect("RestoreEntries puts the entry at the requested position", c.red == 0xFFFF && c.green == 0 && c.blue == 0);
	DisposeCTable(wanted);
}

static void testScreenBuffer(void)
{
	Rect global = {10, 10, 42, 42};
	GDHandle gd = NULL;
	PixMapHandle pm = NULL;
	expect("NewScreenBuffer", NewScreenBuffer(&global, false, &gd, &pm) == noErr && pm != NULL && gd == GetMainDevice());
	if (pm) {
		expect("its pixels can be locked", LockPixels(pm) && GetPixBaseAddr(pm) != NULL);
		UnlockPixels(pm);
		DisposeScreenBuffer(pm);
	}
	expect("no drawing is pending", QDDone(NULL));
}

#endif

int main(void)
{
#ifndef __LP64__
	GDHandle gd = makeDevice();
	expect("NewGDevice", gd != NULL);
	if (gd) {
		GDHandle saved = GetGDevice();
		SetGDevice(gd);
		testDrawing();
		testColorManager();
		SetGDevice(saved);
		DisposeGDevice(gd);
	}
	testScreenBuffer();
#endif
	printf("%s\n", failures ? "FAILED" : "PASSED");
	return failures != 0;
}
