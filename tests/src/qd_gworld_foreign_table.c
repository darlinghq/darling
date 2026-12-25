// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): an indexed offscreen world made with a color table, and UpdateGWorld with one, take every
// entry of the table, which says its own length (ctSize + 1 entries after the header). The table here is in memory the Memory Manager
// of this process did not allocate (the heap of a classic program is such memory): its handle is a master pointer of the test's own.
// Contract: Inside Macintosh: Imaging With QuickDraw, "ColorTable" (ctSize is the number of entries minus one) and chapter 6
// (NewGWorld copies the color table it is given); QuickDraw Reference, UpdateGWorld.
// i386 and ppc only. Build: clang -target i386-apple-macos10.13 ... -framework Carbon (see the guest test recipe)
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_gworld_foreign_table (no 64-bit API)\n"); return 0; }
#else

// A table of 256 entries (a ramp from white to blue) in storage of its own, and a master pointer to it
static struct { ColorTable header; ColorSpec more[255]; } gStorage;
static Ptr gMaster;

static CTabHandle foreign_table(unsigned short green)
{
	ColorTable *t = &gStorage.header;
	t->ctSeed = 0x1234;
	t->ctFlags = 0;
	t->ctSize = 255;
	for (int i = 0; i < 256; i++) {
		t->ctTable[i].value = (short) i;
		t->ctTable[i].rgb.red = (unsigned short) (0xFFFF - i * 0x101);
		t->ctTable[i].rgb.green = green;
		t->ctTable[i].rgb.blue = 0xFFFF;
	}
	gMaster = (Ptr) t;
	return (CTabHandle) &gMaster;
}

static int table_is(CTabHandle t, unsigned short green)
{
	if (!t || !*t || (*t)->ctSize != 255)
		return 0;
	for (int i = 0; i < 256; i++) {
		const RGBColor *c = &(*t)->ctTable[i].rgb;
		if (c->red != (unsigned short) (0xFFFF - i * 0x101) || c->green != green || c->blue != 0xFFFF)
			return 0;
	}
	return 1;
}

int main(void)
{
	Rect bounds = { 0, 0, 16, 16 };
	GWorldPtr world = NULL;

	CHECK(NewGWorld(&world, 8, &bounds, foreign_table(0x1111), NULL, 0) == noErr && world);
	if (!world) { printf("FAIL qd_gworld_foreign_table\n"); return 1; }
	PixMapHandle pm = GetGWorldPixMap(world);
	CHECK(pm && *pm && (*pm)->pmTable != (CTabHandle) &gMaster);   // a copy
	CHECK(table_is((*pm)->pmTable, 0x1111));

	// the last entry draws: the color of entry 255 is stored as 255
	GWorldPtr oldPort;
	GDHandle oldDevice;
	GetGWorld(&oldPort, &oldDevice);
	SetGWorld(world, NULL);
	RGBColor last = { 0, 0x1111, 0xFFFF };
	RGBForeColor(&last);
	Rect one = { 0, 0, 1, 1 };
	PaintRect(&one);
	SetGWorld(oldPort, oldDevice);
	CHECK(((unsigned char *) GetPixBaseAddr(pm))[0] == 255);

	// UpdateGWorld with another table of that kind gives the world all of its entries
	GWorldFlags f = UpdateGWorld(&world, 8, &bounds, foreign_table(0x2222), NULL, 0);
	CHECK(!(f & (1L << 31)));
	pm = GetGWorldPixMap(world);
	CHECK(table_is((*pm)->pmTable, 0x2222));

	DisposeGWorld(world);
	if (failures) { printf("FAIL qd_gworld_foreign_table (%d)\n", failures); return 1; }
	printf("PASS qd_gworld_foreign_table\n");
	return 0;
}
#endif
