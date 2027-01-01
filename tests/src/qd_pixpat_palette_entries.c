// Copyright (C) 2027 Lubos Dolezel
//
// A pixel pattern whose color table has bit 14 of ctFlags set is a table of palette entries: the position in the table is the pixel
// value and the value field names the entry of the palette of the port that is drawn into, as in a pixel map that CopyBits copies. An
// application's default palette serves a window without one of its own; a port without any palette takes the table's own colors.
// Contract: Inside Macintosh volume VI, chapter 20 ("Palette Manager"). The expected colors are black-box observation on macOS
// 10.14.4 i386 (tier 2). Needs a window system.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_pixpat_palette_entries (QuickDraw is 32-bit only)\n");
	return 77;
}
#else

enum { kPaletteTable = 0x4000, kPixels = 4 };

static int failures;

static const RGBColor own[kPixels] = { { 0x1111, 0, 0 }, { 0, 0x2222, 0 }, { 0, 0, 0x3333 }, { 0x4444, 0x4444, 0 } };
// The entries that the table's positions name; the last is beyond the palette
static const short names[kPixels] = { 4, 2, 1, 99 };
static const RGBColor paletteColors[6] = { { 0xFFFF, 0xFFFF, 0xFFFF }, { 0x6060, 0x6060, 0x6060 }, { 0x8080, 0x1010, 0x1010 },
	{ 0x1010, 0x8080, 0x1010 }, { 0x1010, 0x1010, 0x8080 }, { 0x8080, 0x8080, 0 } };
static const RGBColor defaultColors[6] = { { 0xFFFF, 0xFFFF, 0xFFFF }, { 0x6060, 0x6060, 0x6060 }, { 0x2020, 0xC0C0, 0xC0C0 },
	{ 0xC0C0, 0x2020, 0xC0C0 }, { 0xC0C0, 0xC0C0, 0x2020 }, { 0, 0, 0 } };
static const RGBColor black = { 0, 0, 0 };

// An 8 by 8 pattern of 8 bit pixels, two columns of each of the pixel values 0 to 3
static PixPatHandle makePattern(void)
{
	PixPatHandle pattern = NewPixPat();
	PixMapHandle map = (**pattern).patMap;

	(**map).rowBytes = (short) (0x8000 | 8);
	SetRect(&(**map).bounds, 0, 0, 8, 8);
	(**map).pixelType = 0;
	(**map).pixelSize = (**map).cmpSize = 8;
	(**map).cmpCount = 1;
	SetHandleSize((**pattern).patData, 64);
	for (int i = 0; i < 64; i++)
		(*(**pattern).patData)[i] = (char) ((i % 8) / 2);

	CTabHandle table = (**map).pmTable;

	SetHandleSize((Handle) table, sizeof(ColorTable) + (kPixels - 1) * sizeof(ColorSpec));
	(**table).ctSeed = GetCTSeed();
	(**table).ctFlags = kPaletteTable;
	(**table).ctSize = kPixels - 1;
	for (int i = 0; i < kPixels; i++)
	{
		(**table).ctTable[i].value = names[i];
		(**table).ctTable[i].rgb = own[i];
	}
	PixPatChanged(pattern);
	return pattern;
}

static PaletteHandle makePalette(const RGBColor* colors)
{
	PaletteHandle palette = NewPalette(6, NULL, pmTolerant, 0);

	for (short i = 0; i < 6; i++)
		SetEntryColor(palette, i, &colors[i]);
	return palette;
}

static void expectColumns(const char* what, WindowRef window, const RGBColor* wanted)
{
	SetPortWindowPort(window);
	for (int i = 0; i < kPixels; i++)
	{
		RGBColor c;

		GetCPixel((short) (2 * i), 2, &c);
		if (c.red >> 8 != wanted[i].red >> 8 || c.green >> 8 != wanted[i].green >> 8 || c.blue >> 8 != wanted[i].blue >> 8)
		{
			printf("FAIL: %s: pixel value %d is (%02x %02x %02x), not (%02x %02x %02x)\n", what, i, c.red >> 8, c.green >> 8, c.blue >> 8,
				wanted[i].red >> 8, wanted[i].green >> 8, wanted[i].blue >> 8);
			failures++;
		}
	}
}

// FillCRect, PaintRect with the pen's pixel pattern and CopyBits of the pattern's map draw the columns in these colors
static void expectDrawn(const char* what, WindowRef window, const RGBColor* wanted)
{
	Rect box = { 0, 0, 8, 8 };
	PixPatHandle pattern = makePattern();
	char label[64];

	SetPortWindowPort(window);
	EraseRect(&box);
	FillCRect(&box, pattern);
	snprintf(label, sizeof(label), "%s, FillCRect", what);
	expectColumns(label, window, wanted);

	EraseRect(&box);
	PenPixPat(pattern);
	PaintRect(&box);
	PenNormal();
	snprintf(label, sizeof(label), "%s, PaintRect", what);
	expectColumns(label, window, wanted);

	EraseRect(&box);
	(**(**pattern).patMap).baseAddr = *(**pattern).patData;
	CopyBits((BitMap*) *(**pattern).patMap, GetPortBitMapForCopyBits(GetWindowPort(window)), &box, &box, srcCopy, NULL);
	(**(**pattern).patMap).baseAddr = NULL;
	snprintf(label, sizeof(label), "%s, CopyBits", what);
	expectColumns(label, window, wanted);
}

static WindowRef makeWindow(short left)
{
	Rect content = { 120, left, 220, left + 160 };
	WindowRef window = NULL;

	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &content, &window) != noErr)
		return NULL;
	ShowWindow(window);
	return window;
}

int main(void)
{
	WindowRef plain = makeWindow(80), with = makeWindow(280);

	if (!plain || !with)
	{
		printf("FAIL: no window\n");
		return 1;
	}
	expectDrawn("no palette", plain, own);

	SetPalette(with, makePalette(paletteColors), false);
	ActivatePalette(with);
	{
		// QUIRK test: test_quirk_pixpat_entry_beyond_palette_is_black: the entry 99 of a palette of 6 entries is black
		const RGBColor wanted[kPixels] = { paletteColors[4], paletteColors[2], paletteColors[1], black };

		expectDrawn("the window's palette", with, wanted);
	}

	SetPalette((WindowRef) -1, makePalette(defaultColors), false);
	{
		const RGBColor wanted[kPixels] = { defaultColors[4], defaultColors[2], defaultColors[1], black };

		expectDrawn("the application's default palette", plain, wanted);
	}
	printf(failures ? "FAIL qd_pixpat_palette_entries\n" : "PASS qd_pixpat_palette_entries\n");
	return failures != 0;
}
#endif
