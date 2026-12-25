// Copyright (C) 2026 Lubos Dolezel
//
// The inverse color table (32-bit QuickDraw): MakeITable, Color2Index, and the mapping of colors to indices when drawing in
// ports of 8 bits. Contract: Inside Macintosh: Imaging With QuickDraw, "Color Matching" (the inverse table: iTabSeed, iTabRes,
// iTTable, 3 to 5 bits per component, 4 by default) and the QuickDraw Reference (MakeITable, Color2Index, SetEntries).
// A fill of 8 bits maps its color once, not once for each pixel: the timing check fills a screen's worth of pixels.
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_inverse_table.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifndef __LP64__

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static uint8_t pixelAt(GWorldPtr world, int x, int y)
{
	PixMapHandle pm = GetGWorldPixMap(world);
	return ((uint8_t*) GetPixBaseAddr(pm))[y * GetPixRowBytes(pm) + x];
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	Rect bounds = {0, 0, 480, 640};
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 8, &bounds, NULL, NULL, 0) == noErr && world);
	if (!world) return 1;
	CGrafPtr savedPort; GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(world, GetGWorldDevice(world));
	// the color table of the world's pixel map (the standard table of 8 bits: white first, black last)
	CTabHandle table = (*GetGWorldPixMap(world))->pmTable;
	CHECK(table && *table);

	// MakeITable: the size, the seed and the resolution
	ITabHandle it = (ITabHandle) NewHandle(0);
	MakeITable(table, it, 0);
	CHECK(QDError() == noErr);
	CHECK(GetHandleSize((Handle) it) == 6 + 4096);
	CHECK((*it)->iTabRes == 4 && (*it)->iTabSeed == (*table)->ctSeed);
	MakeITable(table, it, 3);
	CHECK(GetHandleSize((Handle) it) == 6 + 512 && (*it)->iTabRes == 3);
	MakeITable(table, it, 5);
	CHECK(GetHandleSize((Handle) it) == 6 + 32768 && (*it)->iTabRes == 5);
	MakeITable(table, it, 9);
	CHECK((*it)->iTabRes == 4);

	// NULL for the color table and the inverse table stands for those of the current device, and a resolution of 0 for the
	// device's gdResPref (QuickDraw Reference, MakeITable)
	GDHandle device = GetGWorldDevice(world);
	ITabHandle deviceTable = (ITabHandle) (*device)->gdITable;
	CHECK(deviceTable != NULL);
	short pref = (*device)->gdResPref;
	(*device)->gdResPref = 3;
	MakeITable(NULL, NULL, 0);
	CHECK(QDError() == noErr);
	CHECK(*deviceTable && (*deviceTable)->iTabRes == 3 && GetHandleSize((Handle) deviceTable) == 6 + 512);
	MakeITable(NULL, NULL, 5);
	CHECK(QDError() == noErr);
	CHECK((*deviceTable)->iTabRes == 5 && GetHandleSize((Handle) deviceTable) == 6 + 32768);
	CHECK((*deviceTable)->iTTable[0] == 255 && (*deviceTable)->iTTable[32767] == 0);
	(*device)->gdResPref = pref;
	MakeITable(NULL, NULL, 0);
	CHECK(QDError() == noErr && (*deviceTable)->iTabRes == pref);

	// the cells of pure colors give the entries of those colors
	MakeITable(table, it, 4);
	CHECK((*it)->iTTable[0] == 255);     // black
	CHECK((*it)->iTTable[4095] == 0);    // white
	// the cell of an entry of the table, for the entries that are alone in their cell, is that entry
	int alone = 0, found = 0;
	for (int i = 0; i <= (*table)->ctSize; i++) {
		RGBColor c = (*table)->ctTable[i].rgb;
		unsigned cell = ((c.red >> 12) << 8) | ((c.green >> 12) << 4) | (c.blue >> 12);
		int others = 0;
		for (int j = 0; j <= (*table)->ctSize; j++) {
			RGBColor d = (*table)->ctTable[j].rgb;
			if (j != i && ((d.red >> 12) << 8 | (d.green >> 12) << 4 | (d.blue >> 12)) == cell) others = 1;
		}
		if (!others) { alone++; if ((*it)->iTTable[cell] == i) found++; }
	}
	CHECK(alone > 100 && found == alone);

	// drawing at 8 bits: a color of the table paints its index, and a changed table is looked at again
	for (int i = 0; i < 256; i += 17) {
		RGBColor c = (*table)->ctTable[i].rgb;
		RGBForeColor(&c);
		Rect r = {10, 10, 20, 20};
		PaintRect(&r);
		CHECK(pixelAt(world, 15, 15) == i);
	}
	(*table)->ctTable[7].rgb = (RGBColor) {1234, 54321, 4321};
	CTabChanged(table);
	RGBForeColor(&(*table)->ctTable[7].rgb);
	Rect r2 = {30, 30, 40, 40};
	PaintRect(&r2);
	CHECK(pixelAt(world, 35, 35) == 7);

	// a fill of the screen's worth of pixels takes a short time
	double start = now();
	RGBColor c = (*table)->ctTable[40].rgb;
	RGBForeColor(&c);
	PaintRect(&bounds);
	double seconds = now() - start;
	// (the same fill at 32 bits, which maps no color, is the measure: a search of the table for each pixel took ten times as long)
	GWorldPtr direct = NULL;
	CHECK(NewGWorld(&direct, 32, &bounds, NULL, NULL, 0) == noErr && direct);
	SetGWorld(direct, GetGWorldDevice(direct));
	RGBForeColor(&c);
	start = now();
	PaintRect(&bounds);
	double directSeconds = now() - start;
	SetGWorld(world, GetGWorldDevice(world));
	DisposeGWorld(direct);
	printf("fill of 640 x 480 at 8 bits: %.3f s, at 32 bits: %.3f s\n", seconds, directSeconds);
	CHECK(seconds < 2.5 * directSeconds + 0.05);
	CHECK(pixelAt(world, 600, 400) == 40);

	DisposeHandle((Handle) it);
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(world);
	printf(failures ? "FAIL qd_inverse_table\n" : "PASS qd_inverse_table\n");
	return failures != 0;
}
#else
int main(void) { printf("PASS (QuickDraw is 32-bit only)\n"); return 0; }
#endif
