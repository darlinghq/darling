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

// Color tables and pixel maps: GetCTable and the standard tables, the seeds, NewPixMap, DisposePixMap and the state of
// pixels. i386 only. The contents of the standard tables were taken from Mac OS X 10.14.4 (x86_64, GetCTable; tier 2)
// and are compared by a checksum over every entry (value, red, green, blue); the other values are those documented in the
// QuickDraw Reference.

#include <ApplicationServices/ApplicationServices.h>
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

extern void _ResourceManagerSetClassicLookupErrors(Boolean classic) __attribute__((weak_import));

#ifndef __LP64__
// A 'clut' resource whose ctSize is -1 is a table with no entries (ctSize is the number of entries minus one, Inside
// Macintosh volume V, "Color QuickDraw"); GetCTable gives it like any other.
static void emptyTableResource(void)
{
	static const unsigned char empty[8] = {0x12, 0x34, 0x56, 0x78, 0, 0, 0xFF, 0xFF};
	const char* path = "/tmp/qd_color_tables.rsrc";
	FSRef ref;
	FSSpec spec;

	fclose(fopen(path, "w"));
	if (FSPathMakeRef((const UInt8*) path, &ref, NULL) != noErr
			|| FSGetCatalogInfo(&ref, 0, NULL, NULL, &spec, NULL) != noErr) {
		expect("a resource file for the empty table", 0);
		return;
	}
	FSpCreateResFile(&spec, 'TEST', 'rsrc', 0);
	short file = FSpOpenResFile(&spec, fsRdWrPerm);
	Handle h = NewHandle(sizeof(empty));
	memcpy(*h, empty, sizeof(empty));
	AddResource(h, 'clut', 1000, "\p");
	expect("the empty 'clut' is added", file != -1 && ResError() == noErr);

	// For a classic program a lookup misses with resNotFound once a file has a resource of the type, which this one has now.
	// That miss on the way to a standard table stays inside GetCTable. (The switch is Darling's, hence the weak import.)
	if (_ResourceManagerSetClassicLookupErrors) {
		_ResourceManagerSetClassicLookupErrors(true);
		LMSetResErr(noErr);
		CTabHandle std = GetCTable(8);
		expect("classic program: GetCTable(8) leaves noErr", std != NULL && ResError() == noErr);
		if (std)
			DisposeCTable(std);
		_ResourceManagerSetClassicLookupErrors(false);
	}

	CTabHandle t = GetCTable(1000);
	expect("GetCTable of a table with no entries", t != NULL);
	if (t) {
		expect("the empty table has its seed and size", (*t)->ctSeed == 0x12345678 && (*t)->ctSize == -1);
		DisposeCTable(t);
	}
	CloseResFile(file);
	remove(path);
}

static unsigned int checksum(CTabHandle t)
{
	unsigned int h = 2166136261u;
	for (int i = 0; i <= (*t)->ctSize; i++) {
		unsigned int words[4] = {(unsigned short) (*t)->ctTable[i].value, (*t)->ctTable[i].rgb.red,
			(*t)->ctTable[i].rgb.green, (*t)->ctTable[i].rgb.blue};
		for (int w = 0; w < 4; w++) {
			h = (h ^ (words[w] & 0xFF)) * 16777619u;
			h = (h ^ (words[w] >> 8)) * 16777619u;
		}
	}
	return h;
}

static int entryIs(CTabHandle t, int i, unsigned short r, unsigned short g, unsigned short b)
{
	return (*t)->ctTable[i].rgb.red == r && (*t)->ctTable[i].rgb.green == g && (*t)->ctTable[i].rgb.blue == b;
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw color tables are 32-bit only)\n");
	return 0;
#else
	CTabHandle t4 = GetCTable(4), t8 = GetCTable(8), t40 = GetCTable(40);
	expect("GetCTable(4)", t4 != NULL);
	expect("GetCTable(8)", t8 != NULL);
	expect("GetCTable(40)", t40 != NULL);
	if (!t4 || !t8 || !t40)
		return 1;
	expect("table 4 size", (*t4)->ctSize == 15 && (*t4)->ctSeed == 4 && (unsigned short) (*t4)->ctFlags == 0x8000);
	expect("table 4 entries", checksum(t4) == 0x3b86abdaU);
	expect("table 4 starts with white and ends with black", entryIs(t4, 0, 0xFFFF, 0xFFFF, 0xFFFF) && entryIs(t4, 15, 0, 0, 0));
	expect("table 8 size", (*t8)->ctSize == 255 && (*t8)->ctSeed == 8 && (unsigned short) (*t8)->ctFlags == 0x8000);
	expect("table 8 entries", checksum(t8) == 0xd89918d1U);
	expect("table 8: white first, black last", entryIs(t8, 0, 0xFFFF, 0xFFFF, 0xFFFF) && entryIs(t8, 255, 0, 0, 0));
	expect("table 8: the color cube", entryIs(t8, 1, 0xFFFF, 0xFFFF, 0xCCCC) && entryIs(t8, 6, 0xFFFF, 0xCCCC, 0xFFFF)
			&& entryIs(t8, 210, 0, 0, 0xFFFF) && entryIs(t8, 214, 0, 0, 0x3333));
	expect("table 8: the ramps", entryIs(t8, 215, 0xEEEE, 0, 0) && entryIs(t8, 225, 0, 0xEEEE, 0)
			&& entryIs(t8, 235, 0, 0, 0xEEEE) && entryIs(t8, 245, 0xEEEE, 0xEEEE, 0xEEEE) && entryIs(t8, 254, 0x1111, 0x1111, 0x1111));
	expect("table 40 (gray) entries", checksum(t40) == 0x0467f8c5U && (*t40)->ctSeed == 40);
	expect("table 40 ramps down by one step", entryIs(t40, 1, 0xFEFE, 0xFEFE, 0xFEFE) && (*t40)->ctTable[1].value == 1);
	expect("each call makes a new table", GetCTable(8) != t8);

	// QUIRK: GetCTable of a standard table leaves ResError as it was, both ways (black-box observation on Mac OS X 10.14.4).
	static const short standard[] = {1, 2, 4, 8, 33, 34, 36, 40};
	static const OSErr stale[] = {noErr, resNotFound};
	for (int i = 0; i < (int) (sizeof(standard) / sizeof(standard[0])); i++) {
		for (int b = 0; b < 2; b++) {
			LMSetResErr(stale[b]);
			CTabHandle s = GetCTable(standard[i]);
			OSErr after = ResError();
			if (s == NULL || after != stale[b]) {
				printf("FAIL: GetCTable(%d) with ResError %d: table %p, ResError %d\n", standard[i], stale[b], (void*) s, after);
				failures++;
			}
			if (s)
				DisposeCTable(s);
		}
	}

	// The standard 4-color table (ID 2): white, two grays, black; ctFlags 0x8000, as observed on Mac OS X 10.14.4 (tier 2)
	CTabHandle t2 = GetCTable(2);
	expect("GetCTable(2)", t2 != NULL);
	if (t2) {
		expect("table 2 size", (*t2)->ctSize == 3 && (unsigned short) (*t2)->ctFlags == 0x8000);
		expect("table 2 entries", entryIs(t2, 0, 0xFFFF, 0xFFFF, 0xFFFF) && entryIs(t2, 1, 0xACAC, 0xACAC, 0xACAC)
				&& entryIs(t2, 2, 0x5555, 0x5555, 0x5555) && entryIs(t2, 3, 0, 0, 0));
		DisposeCTable(t2);
	}

	// The gray tables of the other depths
	CTabHandle g1 = GetCTable(33), g2 = GetCTable(34), g4 = GetCTable(36);
	expect("gray tables exist", g1 && g2 && g4);
	if (g1 && g2 && g4) {
		expect("1-bit gray: white, black", (*g1)->ctSize == 1 && entryIs(g1, 0, 0xFFFF, 0xFFFF, 0xFFFF) && entryIs(g1, 1, 0, 0, 0));
		expect("2-bit gray: four levels", (*g2)->ctSize == 3 && entryIs(g2, 1, 0xAAAA, 0xAAAA, 0xAAAA) && entryIs(g2, 2, 0x5555, 0x5555, 0x5555));
		expect("4-bit gray: sixteen levels", (*g4)->ctSize == 15 && entryIs(g4, 1, 0xEEEE, 0xEEEE, 0xEEEE) && entryIs(g4, 15, 0, 0, 0));
		DisposeCTable(g1);
		DisposeCTable(g2);
		DisposeCTable(g4);
	}
	expect("an ID with no table", GetCTable(12345) == NULL);
	emptyTableResource();

	// The seed
	SInt32 s1 = GetCTSeed(), s2 = GetCTSeed();
	expect("seeds are different", s1 != s2);
	SInt32 before = (*t8)->ctSeed;
	CTabChanged(t8);
	expect("CTabChanged gives the table a new seed", (*t8)->ctSeed != before);
	DisposeCTable(t4);
	DisposeCTable(t8);
	DisposeCTable(t40);

	// Pixel maps
	PixMapHandle pm = NewPixMap();
	expect("NewPixMap", pm != NULL);
	if (pm) {
		expect("a new pixel map has a resolution of 72 dpi", (*pm)->hRes == 72 << 16 && (*pm)->vRes == 72 << 16);
		expect("a new pixel map has a color table", (*pm)->pmTable != NULL);
		expect("a new pixel map's pixels are not locked", GetPixelsState(pm) == 0);
		DisposePixMap(pm);
	}
	GWorldPtr gw = NULL;
	Rect r = {0, 0, 50, 50};
	NewGWorld(&gw, 32, &r, NULL, NULL, 0);
	PixMapHandle gp = GetGWorldPixMap(gw);
	expect("the pixels of a graphics world start unlocked", GetPixelsState(gp) == 0);
	LockPixels(gp);
	expect("LockPixels sets the locked flag", GetPixelsState(gp) == 0x80);
	UnlockPixels(gp);
	expect("UnlockPixels clears it", GetPixelsState(gp) == 0);
	AllowPurgePixels(gp);
	expect("AllowPurgePixels sets the purgeable flag", GetPixelsState(gp) == 0x40);
	LockPixels(gp);
	expect("the flags are independent", GetPixelsState(gp) == 0xC0);
	NoPurgePixels(gp);
	expect("NoPurgePixels clears the purgeable flag and keeps the lock", GetPixelsState(gp) == 0x80);
	UnlockPixels(gp);
	expect("the row size of a graphics world's pixels", GetPixRowBytes(gp) == 208);
	DisposeGWorld(gw);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
