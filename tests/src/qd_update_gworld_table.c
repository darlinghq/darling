// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): UpdateGWorld with a color table gives an indexed offscreen world that table, also when
// the depth and the bounds stay as they are. The world's own table and that of its device are the same table, so they change
// together. Without clipPix or stretchPix the pixel values are not touched: they show the colors of the new table. With one of
// them every pixel is brought along to the entry of the new table that is nearest to the color it had.
// The call reports mapPix when it replaced the table. A NULL table, and a table of the colors the world has, change nothing.
// A new size makes new pixels, which the call reports with reallocPix (bit 20 of GWorldFlags, QDOffscreen.h); bit 0 is
// pixPurge, a flag a program passes in, never one the call reports.
// Contract: QuickDraw Reference, UpdateGWorld ("Changes the pixel depth, boundary rectangle, or color table for an existing
// offscreen graphics world": the colors are mapped to the new table; "you should pass either clipPix or stretchPix to ensure
// that the pixel map is updated to reflect the new color table"); Inside Macintosh: Imaging With QuickDraw, chapter 7.
// The unmapped reading of a call without the flags is an inference (see UpdateGWorld in QDDrawing.c).
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_update_gworld_table.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_update_gworld_table (no 64-bit API)\n"); return 0; }
#else

enum { kGwFlagErr = 1L << 31, kPixPurge = 1L << 0, kMapPix = 1L << 16, kReallocPix = 1L << 20, kClipPix = 1L << 28,
	kStretchPix = 1L << 29 };

static int same(const RGBColor *c, unsigned short r, unsigned short g, unsigned short b)
{
	return c->red == r && c->green == g && c->blue == b;
}

static unsigned char *pixels(GWorldPtr w)
{
	return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(w));
}

// The standard table with entry 7 changed to red and entry 35 (the red of the standard table) to green
static CTabHandle changed_table(void)
{
	CTabHandle table = GetCTable(8);
	(*table)->ctTable[7].rgb = (RGBColor) { 0xFFFF, 0, 0 };
	(*table)->ctTable[35].rgb = (RGBColor) { 0, 0xFFFF, 0 };
	CTabChanged(table);
	return table;
}

static void test_new_table_keeps_pixel_values(void)
{
	GWorldPtr w = NULL;
	Rect r = { 0, 0, 4, 8 };
	CGrafPtr port; GDHandle dev;
	RGBColor red = { 0xFFFF, 0, 0 }, c;

	CHECK(NewGWorld(&w, 8, &r, NULL, NULL, 0) == noErr && w);
	GetGWorld(&port, &dev);
	SetGWorld(w, NULL);
	RGBForeColor(&red);
	PaintRect(&r);
	GetCPixel(1, 1, &c);
	CHECK(same(&c, 0xFFFF, 0, 0));
	CHECK(pixels(w)[0] == 35);
	CTabHandle old = (*GetGWorldPixMap(w))->pmTable;
	long seed = (*old)->ctSeed;

	CTabHandle table = changed_table();
	GWorldFlags f = UpdateGWorld(&w, 8, &r, table, NULL, 0);
	CHECK(!(f & kGwFlagErr));
	CHECK((f & kMapPix) != 0);
	// The world has the new table (its own copy, in the world's own handle), with a seed of its own, and its device shows it
	CTabHandle own = (*GetGWorldPixMap(w))->pmTable;
	CHECK(own == old);
	CHECK(own != table);
	CHECK((*own)->ctSeed != seed && (*own)->ctSeed != (*table)->ctSeed);
	CHECK((*own)->ctTable[7].rgb.red == 0xFFFF && (*own)->ctTable[7].rgb.green == 0);
	SetGWorld(w, NULL);
	Index2Color(7, &c);
	CHECK(same(&c, 0xFFFF, 0, 0));
	Index2Color(35, &c);
	CHECK(same(&c, 0, 0xFFFF, 0));
	// The pixel keeps its value, and so shows the color that entry 35 has now
	CHECK(pixels(w)[0] == 35);
	GetCPixel(1, 1, &c);
	CHECK(same(&c, 0, 0xFFFF, 0));

	// The same colors again, a table of the colors the world has, and none, change nothing
	f = UpdateGWorld(&w, 8, &r, table, NULL, 0);
	CHECK(f == 0);
	f = UpdateGWorld(&w, 8, &r, NULL, NULL, 0);
	CHECK(f == 0);
	CHECK(pixels(w)[0] == 35);

	SetGWorld(port, dev);
	DisposeCTable(table);
	DisposeGWorld(w);
}

static void test_flags_bring_the_pixels_along(void)
{
	static const long flags[2] = { kClipPix, kStretchPix };

	for (int i = 0; i < 2; i++) {
		GWorldPtr w = NULL;
		Rect r = { 0, 0, 4, 8 };
		CGrafPtr port; GDHandle dev;
		RGBColor red = { 0xFFFF, 0, 0 }, c;

		CHECK(NewGWorld(&w, 8, &r, NULL, NULL, 0) == noErr && w);
		GetGWorld(&port, &dev);
		SetGWorld(w, NULL);
		RGBForeColor(&red);
		PaintRect(&r);
		CHECK(pixels(w)[0] == 35);

		// Entry 7 is red in the new table and entry 35 is green: the pixel of the red moves to the entry that is red now
		CTabHandle table = changed_table();
		GWorldFlags f = UpdateGWorld(&w, 8, &r, table, NULL, flags[i]);
		CHECK(!(f & kGwFlagErr));
		CHECK((f & kMapPix) != 0);
		CHECK(pixels(w)[0] == 7);
		GetCPixel(1, 1, &c);
		CHECK(same(&c, 0xFFFF, 0, 0));

		SetGWorld(port, dev);
		DisposeCTable(table);
		DisposeGWorld(w);
	}
}

static void test_other_worlds_and_devices_are_left_alone(void)
{
	GWorldPtr w = NULL, other = NULL;
	Rect r = { 0, 0, 4, 8 };
	GDHandle device;

	// A world of 4 bits takes the table of its depth as well
	CHECK(NewGWorld(&w, 4, &r, NULL, NULL, 0) == noErr && w);
	CTabHandle table = GetCTable(4);
	(*table)->ctTable[3].rgb = (RGBColor) { 0x1234, 0x2345, 0x3456 };
	CTabChanged(table);
	GWorldFlags f = UpdateGWorld(&w, 4, &r, table, NULL, 0);
	CHECK(!(f & kGwFlagErr));
	CTabHandle own = (*GetGWorldPixMap(w))->pmTable;
	CHECK((*own)->ctTable[3].rgb.red == 0x1234);

	// A device given: the table is ignored, as the documentation says
	CHECK(NewGWorld(&other, 8, &r, NULL, NULL, 0) == noErr && other);
	device = GetGWorldDevice(other);
	CTabHandle t8 = changed_table();
	CTabHandle before = (*GetGWorldPixMap(other))->pmTable;
	unsigned short r0 = (*before)->ctTable[7].rgb.red;
	f = UpdateGWorld(&other, 8, &r, t8, device, 0);
	CHECK(!(f & kGwFlagErr));
	CHECK((*(*GetGWorldPixMap(other))->pmTable)->ctTable[7].rgb.red == r0);

	// A table that is not valid changes nothing
	f = UpdateGWorld(&other, 8, &r, (CTabHandle) NULL, NULL, kClipPix);
	CHECK(f == 0);

	DisposeCTable(table);
	DisposeCTable(t8);
	DisposeGWorld(w);
	DisposeGWorld(other);
}

static void test_new_size_reports_reallocPix(void)
{
	GWorldPtr w = NULL;
	Rect r = { 0, 0, 4, 8 }, bigger = { 0, 0, 16, 32 };

	CHECK(NewGWorld(&w, 8, &r, NULL, NULL, 0) == noErr && w);
	GWorldFlags f = UpdateGWorld(&w, 8, &bigger, NULL, NULL, 0);
	CHECK(!(f & kGwFlagErr));
	CHECK((f & kReallocPix) != 0);
	CHECK(!(f & kPixPurge));
	Rect now;
	GetPortBounds(w, &now);
	CHECK(now.right == 32 && now.bottom == 16);

	// A new depth makes new pixels as well
	f = UpdateGWorld(&w, 32, &bigger, NULL, NULL, 0);
	CHECK(!(f & kGwFlagErr));
	CHECK((f & kReallocPix) != 0);
	CHECK(!(f & kPixPurge));
	DisposeGWorld(w);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	test_new_table_keeps_pixel_values();
	test_flags_bring_the_pixels_along();
	test_other_worlds_and_devices_are_left_alone();
	test_new_size_reports_reallocPix();
	if (failures == 0)
		printf("PASS qd_update_gworld_table\n");
	return failures != 0;
}
#endif
