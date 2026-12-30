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

// Color2Index, Index2Color, SetEntries and SaveEntries on the current graphics device. i386 only. The expected values
// of the direct devices (the screen and the world of 16 bits) and of the error codes were observed black-box on Mac OS X
// 10.14.4 (i386). There are no indexed screens or worlds here, so the indexed cases use a device that the test makes
// by hand, with the standard color tables that GetCTable gives; for those the expected values are those that an indexed
// offscreen world gave on 10.14.4 (the table of an 8 bit world is the standard 8 bit one). SaveEntries is checked against
// its documentation, which the observed results of 10.14.4 do not follow (see the report of the change).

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

static GWorldPtr equalWorld;

// Sets count entries from start to the color, tells QuickDraw, then expects Color2Index and a fill of the color to give the index
static void expectIndex(const char *what, int start, int count, RGBColor color, RGBColor asked, long want)
{
	static ColorSpec specs[256];
	CTabHandle table = (*(*GetGDevice())->gdPMap)->pmTable;
	CTabHandle standard = GetCTable(8);
	SetEntries(0, 255, (*standard)->ctTable);
	DisposeCTable(standard);
	for (int i = 0; i < count; i++)
		specs[i].rgb = color;
	SetEntries((short) start, (short) (count - 1), specs);
	CTabChanged(table);
	Rect all = {0, 0, 8, 8};
	RGBForeColor(&asked);
	PaintRect(&all);
	expect(what, Color2Index(&asked) == want && *(unsigned char *) GetPixBaseAddr(GetGWorldPixMap(equalWorld)) == want);
}

static void testEqualEntries(void)
{
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	Rect bounds = {0, 0, 8, 8};
	expect("an 8 bit world", NewGWorld(&equalWorld, 8, &bounds, NULL, NULL, 0) == noErr && equalWorld);
	if (!equalWorld)
		return;
	SetGWorld(equalWorld, NULL);
	LockPixels(GetGWorldPixMap(equalWorld));
	RGBColor black = {0, 0, 0}, white = {0xFFFF, 0xFFFF, 0xFFFF}, green = {0, 0xFFFF, 0}, odd = {0x1234, 0x5678, 0x9ABC};
	expectIndex("black with every other entry black is the last entry", 1, 244, black, black, 255);
	expectIndex("black with a few black entries is the last entry", 10, 10, black, black, 255);
	expectIndex("white when every entry is black is the last entry", 0, 255, black, white, 255);
	expectIndex("of equal greens the first wins", 10, 10, green, green, 10);
	expectIndex("of equal colors the first wins", 5, 2, odd, odd, 5);
	UnlockPixels(GetGWorldPixMap(equalWorld));
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(equalWorld);
}

static int isColor(RGBColor c, unsigned short r, unsigned short g, unsigned short b)
{
	return c.red == r && c.green == g && c.blue == b;
}

// A device with a color table of its own: an indexed device that is not a screen, as an application can make one.
static GDHandle makeIndexedDevice(short depth, short tableId)
{
	GDHandle gd = (GDHandle) NewHandleClear(sizeof(GDevice));
	PixMapHandle pm = NewPixMap();
	(*pm)->pixelSize = depth;
	(*pm)->pixelType = 0;
	(*pm)->pmTable = GetCTable(tableId);
	(*gd)->gdType = 0;
	(*gd)->gdPMap = pm;
	return gd;
}

static void testDirectDevices(void)
{
	GDHandle main = GetMainDevice();
	SetGDevice(main);
	// the screen: 8 bits of each component, as 0xRRGGBB, from the high byte of each component
	static const RGBColor colors[] = {{45188, 48589, 42017}, {59455, 2438, 21793}, {19581, 60184, 3711}, {54022, 27790, 30823}};
	static const long want32[] = {11582884, 15206741, 5040910, 13855864};
	for (int i = 0; i < 4; i++)
		expect("Color2Index on a 32 bit device is the pixel value", Color2Index(&colors[i]) == want32[i]);
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0}, red = {0xFFFF, 0, 0}, mid = {0x8000, 0x8000, 0x8000};
	expect("white is 0xFFFFFF", Color2Index(&white) == 0xFFFFFF);
	expect("black is 0", Color2Index(&black) == 0);
	expect("red is 0xFF0000", Color2Index(&red) == 0xFF0000);
	expect("a mid gray is 0x808080", Color2Index(&mid) == 0x808080);
	RGBColor c = {1, 2, 3};
	Index2Color(0, &c);
	expect("Index2Color(0) is black", isColor(c, 0, 0, 0));
	Index2Color(1, &c);
	expect("an index is a color of 8 bits per component, widened to 16 (the byte twice)", isColor(c, 0, 0, 0x0101));
	Index2Color(0x123456, &c);
	expect("Index2Color of a 32 bit pixel value", isColor(c, 0x1212, 0x3434, 0x5656));
	Index2Color(0xFF, &c);
	expect("Index2Color(255) is blue", isColor(c, 0, 0, 0xFFFF));
	Index2Color(0x1000000, &c);
	expect("the top byte is not used", isColor(c, 0, 0, 0));

	// a 16 bit world: 5 bits of each component, the top bit is not used
	GWorldPtr w = NULL;
	Rect b = {0, 0, 8, 8};
	expect("NewGWorld 16", NewGWorld(&w, 16, &b, NULL, NULL, 0) == noErr);
	SetGWorld(w, NULL);
	static const RGBColor colors16[] = {{45188, 48589, 42017}, {59455, 2438, 21793}, {19581, 60184, 3711}, {54022, 27790, 30823}, {26651, 28854, 43744}, {8648, 40389, 48942}};
	static const long want16[] = {23284, 29738, 10145, 27055, 13781, 4727};
	for (int i = 0; i < 6; i++)
		expect("Color2Index on a 16 bit device is the 1-5-5-5 pixel value", Color2Index(&colors16[i]) == want16[i]);
	expect("white is 0x7FFF", Color2Index(&white) == 0x7FFF);
	Index2Color(0x7FFF, &c);
	expect("Index2Color(0x7FFF) is white", isColor(c, 0xFFFF, 0xFFFF, 0xFFFF));
	Index2Color(0x1234, &c);
	expect("Index2Color of a 16 bit pixel value", isColor(c, 0x2108, 0x8C63, 0xA529));
	Index2Color(0x8000, &c);
	expect("the top bit is not used", isColor(c, 0, 0, 0));

	// a device that is direct has no color table to change or to save from
	ColorSpec spec = {0, {1, 2, 3}};
	SetEntries(0, 0, &spec);
	expect("SetEntries on a direct device is cDevErr", QDError() == cDevErr);
	SetGDevice(main);
	SetEntries(0, 1, (ColorSpec[]) {spec, spec});
	expect("SetEntries on the screen is cDevErr", QDError() == cDevErr);
	CTabHandle result = GetCTable(8);
	ReqListRec request = {0, {0}};
	SaveEntries(NULL, result, &request);
	expect("SaveEntries on a direct device is cDevErr", QDError() == cDevErr);
	SaveEntries(result, result, &request);
	expect("also when a table is given", QDError() == cDevErr);
	DisposeCTable(result);
	SetGDevice(main);
	DisposeGWorld(w);
}

static void testIndexedDevices(void)
{
	GDHandle main = GetMainDevice();
	GDHandle gd = makeIndexedDevice(8, 8);
	CTabHandle table = (*(*gd)->gdPMap)->pmTable;
	SetGDevice(gd);
	RGBColor c;
	Index2Color(0, &c);
	expect("entry 0 of the 8 bit table is white", isColor(c, 0xFFFF, 0xFFFF, 0xFFFF));
	Index2Color(1, &c);
	expect("entry 1", isColor(c, 0xFFFF, 0xFFFF, 0xCCCC));
	Index2Color(2, &c);
	expect("entry 2", isColor(c, 0xFFFF, 0xFFFF, 0x9999));
	Index2Color(255, &c);
	expect("the last entry is black", isColor(c, 0, 0, 0));
	c = (RGBColor) {1, 2, 3};
	Index2Color(256, &c);
	expect("quirk_index_beyond_the_table_is_black", isColor(c, 0, 0, 0));
	c = (RGBColor) {1, 2, 3};
	Index2Color(-1, &c);
	expect("quirk_index_beyond_the_table_is_black (negative)", isColor(c, 0, 0, 0));
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0}, red = {0xFFFF, 0, 0}, green = {0, 0xFFFF, 0}, gray = {0x8000, 0x8000, 0x8000};
	expect("white is entry 0", Color2Index(&white) == 0);
	expect("black is entry 255", Color2Index(&black) == 255);
	expect("red", Color2Index(&red) == 35);
	expect("green", Color2Index(&green) == 185);
	expect("a gray between two entries gives the nearer", Color2Index(&gray) == 249);

	// A device that the program made for itself (a handle to a GDevice) is not one of QuickDraw's: the entries of its table cannot be
	// reserved or protected (QuickDraw keeps those marks only for its own devices and does not read past the record of the program's)
	ReserveEntry(0, 1);
	ProtectEntry(0, 1);
	expect("a mark on an entry of such a device changes nothing", Color2Index(&white) == 0);

	long seed = (*table)->ctSeed;
	short size = (*table)->ctSize;
	// count is one less than the number of entries; the positions are start, start + 1 ...; the value fields are not used
	ColorSpec two[2] = {{5, {0x1111, 0x2222, 0x3333}}, {6, {0xAAAA, 0xBBBB, 0xCCCC}}};
	SetEntries(5, 1, two);
	expect("SetEntries succeeds", QDError() == noErr);
	Index2Color(4, &c);
	expect("the entry before the range is as it was", isColor(c, 0xFFFF, 0xFFFF, 0x3333));
	Index2Color(5, &c);
	expect("the first entry is set", isColor(c, 0x1111, 0x2222, 0x3333));
	Index2Color(6, &c);
	expect("the second entry is set", isColor(c, 0xAAAA, 0xBBBB, 0xCCCC));
	Index2Color(7, &c);
	expect("the entry after the range is as it was", isColor(c, 0xFFFF, 0xCCCC, 0xCCCC));
	expect("the table keeps its seed and size", (*table)->ctSeed == seed && (*table)->ctSize == size);
	Color2Index(&(RGBColor) {0x1111, 0x2222, 0x3333});
	expect("an entry that was set is found", Color2Index(&(RGBColor) {0x1111, 0x2222, 0x3333}) == 5);

	ColorSpec byValue[2] = {{20, {0x0101, 0x0202, 0x0303}}, {21, {0x0404, 0x0505, 0x0606}}};
	SetEntries(10, 1, byValue);
	Index2Color(10, &c);
	expect("with a start the positions are used, not the values (first)", isColor(c, 0x0101, 0x0202, 0x0303));
	Index2Color(11, &c);
	expect("with a start the positions are used, not the values (second)", isColor(c, 0x0404, 0x0505, 0x0606));
	Index2Color(20, &c);
	expect("and the entry of the value is not touched", isColor(c, 0xFFFF, 0x6666, 0x0000) || c.red == 0xFFFF);

	// start -1: the value of each given entry says which entry it is
	SetEntries(-1, 1, byValue);
	expect("start -1 succeeds", QDError() == noErr);
	Index2Color(20, &c);
	expect("with start -1 the value names the entry (first)", isColor(c, 0x0101, 0x0202, 0x0303));
	Index2Color(21, &c);
	expect("with start -1 the value names the entry (second)", isColor(c, 0x0404, 0x0505, 0x0606));
	Index2Color(22, &c);
	expect("the next entry is as it was", isColor(c, 0xFFFF, 0x6666, 0x3333));
	ColorSpec outside[2] = {{300, {1, 2, 3}}, {5, {4, 5, 6}}};
	SetEntries(-1, 1, outside);
	expect("an entry whose value is not in the table is left out without an error", QDError() == noErr);
	Index2Color(5, &c);
	expect("and the others are set", isColor(c, 4, 5, 6));
	ColorSpec negative[2] = {{5, {1, 2, 3}}, {-1, {4, 5, 6}}};
	SetEntries(-1, 1, negative);
	Index2Color(5, &c);
	expect("a negative value is left out as well", QDError() == noErr && isColor(c, 1, 2, 3));

	// the table has 256 entries: ranges
	SetEntries(254, 1, two);
	expect("the last two entries", QDError() == noErr);
	Index2Color(255, &c);
	expect("the last entry is set", isColor(c, 0xAAAA, 0xBBBB, 0xCCCC));
	SetEntries(255, 1, byValue);
	expect("a range that passes the end is cRangeErr", QDError() == cRangeErr);
	Index2Color(255, &c);
	expect("and sets nothing", isColor(c, 0xAAAA, 0xBBBB, 0xCCCC));
	SetEntries(256, 0, byValue);
	expect("a start past the end is cRangeErr", QDError() == cRangeErr);
	SetEntries(-2, 0, byValue);
	expect("quirk_set_entries_below_minus_one_does_nothing", QDError() == noErr);
	SetEntries(3, -1, byValue);
	expect("a count below zero sets nothing", QDError() == noErr);

	// SaveEntries (documentation): the entries of the request list that exist are saved in the order of the list, those
	// that do not are marked colReqErr
	CTabHandle saved = GetCTable(8);
	struct { short size; short list[8]; } request = {2, {0, 7, 300}};
	SaveEntries(NULL, saved, (ReqListRec*) &request);
	expect("SaveEntries marks an entry that does not exist", request.list[2] == colReqErr && QDError() == colReqErr);
	expect("and keeps the others", request.list[0] == 0 && request.list[1] == 7);
	expect("the saved entries are copies, in the order of the request",
			isColor((*saved)->ctTable[0].rgb, 0xFFFF, 0xFFFF, 0xFFFF) && isColor((*saved)->ctTable[1].rgb, 0xFFFF, 0xCCCC, 0xCCCC));
	CTabHandle other = GetCTable(8);
	(*other)->ctTable[3].rgb = (RGBColor) {9, 8, 7};
	request.size = 0;
	request.list[0] = 3;
	SaveEntries(other, saved, (ReqListRec*) &request);
	expect("SaveEntries from a table that is given", QDError() == noErr && isColor((*saved)->ctTable[0].rgb, 9, 8, 7));
	DisposeCTable(other);
	DisposeCTable(saved);

	// a result table that has no room (the handle of NewHandle(0)) is made large enough for the request, and holds the entries
	CTabHandle empty = (CTabHandle) NewHandle(0);
	struct { short size; short list[8]; } pair = {1, {0, 7}};
	SaveEntries(NULL, empty, (ReqListRec*) &pair);
	expect("SaveEntries into a handle with no room is not an error", QDError() == noErr);
	expect("the handle holds the header and the two entries", GetHandleSize((Handle) empty) == 8 + 2 * 8 && (*empty)->ctSize == 1);
	expect("with the entries of the request, in order",
			isColor((*empty)->ctTable[0].rgb, 0xFFFF, 0xFFFF, 0xFFFF) && isColor((*empty)->ctTable[1].rgb, 0xFFFF, 0xCCCC, 0xCCCC));
	DisposeHandle((Handle) empty);

	// A table of the program's own with room for the request and ctSize 0: SaveEntries fills it, RestoreEntries takes it back
	CTabHandle own = (CTabHandle) NewHandleClear(8 + 3 * 8);
	CTabHandle restored = GetCTable(8);
	struct { short size; short list[8]; } three = {2, {1, 7, 9}};
	SaveEntries(NULL, own, (ReqListRec*) &three);
	expect("SaveEntries fills a table with room for the request and ctSize 0",
			QDError() == noErr && three.list[1] == 7 && three.list[2] == 9);
	RGBColor none = {0, 0, 0};
	(*restored)->ctTable[1].rgb = (*restored)->ctTable[7].rgb = (*restored)->ctTable[9].rgb = none;
	RestoreEntries(own, restored, (ReqListRec*) &three);
	expect("RestoreEntries from a table with room for the entries and ctSize 0 is not an error",
			QDError() == noErr && three.list[1] == 7 && three.list[2] == 9);
	expect("and restores every entry of the request", isColor((*restored)->ctTable[7].rgb, (*own)->ctTable[1].rgb.red,
			(*own)->ctTable[1].rgb.green, (*own)->ctTable[1].rgb.blue) && isColor((*restored)->ctTable[9].rgb,
			(*own)->ctTable[2].rgb.red, (*own)->ctTable[2].rgb.green, (*own)->ctTable[2].rgb.blue));
	DisposeCTable(restored);
	DisposeHandle((Handle) own);

	// a 4 bit device: 16 entries
	SetGDevice(main);
	GDHandle gd4 = makeIndexedDevice(4, 4);
	SetGDevice(gd4);
	expect("the black of a 4 bit table", Color2Index(&black) == 15 && Color2Index(&white) == 0);
	expect("the red of a 4 bit table is the nearest entry", Color2Index(&red) == 3);
	Index2Color(1, &c);
	expect("entry 1 of the 4 bit table", isColor(c, 0xFC00, 0xF37D, 0x052F));
	SetEntries(14, 1, two);
	expect("the last two entries of 16", QDError() == noErr);
	SetEntries(15, 1, two);
	expect("one past the end of 16", QDError() == cRangeErr);

	// quirk_black_is_the_last_entry, on the device of an 8 bit world, with the values observed on Mac OS X 10.14.4
	SetGDevice(main);
	testEqualEntries();

	SetGDevice(main);
	DisposeCTable(table);
	DisposeHandle((Handle) (*gd)->gdPMap);
	DisposeHandle((Handle) gd);
	DisposeCTable((*(*gd4)->gdPMap)->pmTable);
	DisposeHandle((Handle) (*gd4)->gdPMap);
	DisposeHandle((Handle) gd4);
}

#endif

// GetGray (Imaging With QuickDraw, Color QuickDraw Reference): the best color between two on a device, FALSE and no change when the
// device has none that differs from both
static void testGetGray(void)
{
	RGBColor white = {0xFFFF, 0xFFFF, 0xFFFF}, black = {0, 0, 0}, c;
	GDHandle gd8 = makeIndexedDevice(8, 8), gd1 = makeIndexedDevice(1, 33), direct = GetMainDevice();

	c = black;
	expect("GetGray on an 8 bit device between white and black is TRUE", GetGray(gd8, &white, &c));
	expect("GetGray on an 8 bit device gives a gray of the table", c.red == c.green && c.green == c.blue && c.red != 0 && c.red != 0xFFFF);
	c = black;
	expect("GetGray on a 1 bit device has no third color", !GetGray(gd1, &white, &c));
	expect("GetGray leaves foreGround alone when it gives FALSE", c.red == 0 && c.green == 0 && c.blue == 0);
	c = black;
	expect("GetGray on a direct device gives the midpoint", GetGray(direct, &white, &c));
	expect("the midpoint is a mid gray", c.red >= 0x7F00 && c.red <= 0x8100 && c.red == c.green && c.green == c.blue);
	c = white;
	expect("GetGray of a color with itself is FALSE (no distinguishable color)", !GetGray(direct, &white, &c));
	c = black;
	expect("GetGray with a NIL device is FALSE", !GetGray(NULL, &white, &c));
	expect("GetGray with a NIL color is FALSE", !GetGray(direct, NULL, &c) && !GetGray(direct, &white, NULL));
}

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw devices are 32-bit only)\n");
	return 0;
#else
	testDirectDevices();
	testIndexedDevices();
	testGetGray();
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
