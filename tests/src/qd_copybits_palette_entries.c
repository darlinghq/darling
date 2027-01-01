// Copyright (C) 2026 Lubos Dolezel
//
// CopyBits from an offscreen world whose color table names palette entries (bit 14 of ctFlags): a pixel of an animated and explicit entry
// of the window's palette gets the index of that entry, so that AnimatePalette changes what was copied; any other entry gives its color. The
// position in the table is the pixel value, the value field the palette entry. Contract: Apple's "develop", January 1990, "All About
// the Palette Manager", and Winter 1991, "Palette Manager Animation". i386 only. Needs a window system.
#include <Carbon/Carbon.h>
#include <stddef.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_copybits_palette_entries (QuickDraw is 32-bit only)\n");
	return 77;
}
#else

enum { kEntries = 64, kAnimated = 40, kCourteous = 41, kLinked = 0x4000 };

static int failures;
static WindowRef window;

static void expect(const char* what, int got, int wanted)
{
	if (got != wanted)
	{
		printf("FAIL: %s: %d, not %d\n", what, got, wanted);
		failures++;
	}
}

static unsigned char* pixelOf(PixMapHandle pixels, int x, int y)
{
	Rect bounds = (*pixels)->bounds;

	return (unsigned char*) GetPixBaseAddr(pixels) + (y - bounds.top) * (GetPixRowBytes(pixels) & 0x3FFF) + x - bounds.left;
}

// Copies a world with the pixel values 40 and 41 (and white, 0) in the mode; the window's pixel values at them
static void copyWorld(CTabHandle table, short mode, int* first, int* second, int* white)
{
	Rect r = { 0, 0, 16, 48 };
	GWorldPtr world = NULL;

	if (NewGWorld(&world, 8, &r, table, NULL, 0) != noErr)
	{
		printf("FAIL: NewGWorld\n");
		failures++;
		return;
	}

	PixMapHandle pixels = GetGWorldPixMap(world);

	LockPixels(pixels);
	for (int y = 0; y < 16; y++)
		for (int x = 0; x < 48; x++)
			*pixelOf(pixels, x, y) = x < 16 ? kAnimated : x < 32 ? kCourteous : 0;
	SetPortWindowPort(window);
	ForeColor(blackColor);
	BackColor(whiteColor);
	CopyBits((BitMap*) *pixels, GetPortBitMapForCopyBits(GetWindowPort(window)), &r, &r, mode, NULL);

	PixMapHandle shown = GetPortPixMap(GetWindowPort(window));

	*first = *pixelOf(shown, 8, 8);
	*second = *pixelOf(shown, 24, 8);
	*white = *pixelOf(shown, 40, 8);
	UnlockPixels(pixels);
	DisposeGWorld(world);
}

int main(void)
{
	Rect content = { 120, 120, 280, 440 };
	GDHandle device = GetMainDevice();

	if (CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &content, &window) != noErr ||
		HasDepth(device, 8, 0, 0) != 8 || SetDepth(device, 8, 0, 0) != noErr)
	{
		printf("FAIL: no window on a screen of 8 bits\n");
		return 1;
	}
	ShowWindow(window);
	SetPortWindowPort(window);
	SetGDevice(device);

	const RGBColor placeholder = { 0xE1E1, 0x3434, 0xE1E1 }, courteous = { 0xFFFF, 0, 0 }, other = { 0x1212, 0x9898, 0x3434 };
	CTabHandle table = (CTabHandle) NewHandleClear(offsetof(ColorTable, ctTable) + kEntries * sizeof(ColorSpec));
	PaletteHandle palette = NewPalette(kEntries, NULL, pmCourteous, 0);

	(*table)->ctSeed = GetCTSeed();
	(*table)->ctSize = kEntries - 1;
	for (int i = 0; i < kEntries; i++)
	{
		RGBColor c = { (unsigned short) (0xFFFF - i * 0x400), (unsigned short) (0xFFFF - i * 0x400), (unsigned short) (0xFFFF - i * 0x400) };

		(*table)->ctTable[i].value = i;
		(*table)->ctTable[i].rgb = i == kAnimated ? placeholder : c;
		SetEntryColor(palette, i, &(*table)->ctTable[i].rgb);
	}
	SetEntryUsage(palette, kAnimated, pmAnimated | pmExplicit, 0);
	SetEntryColor(palette, kCourteous, &courteous);
	SetPalette(window, palette, false);
	ActivatePalette(window);

	int first, second, white;

	copyWorld(table, srcCopy, &first, &second, &white);
	expect("an ordinary table: the animated entry is taken by no other color", first != kAnimated, 1);

	(*table)->ctFlags |= kLinked;
	copyWorld(table, srcCopy, &first, &second, &white);
	expect("srcCopy: the pixel of the animated entry", first, kAnimated);
	expect("srcCopy: the pixel of the courteous entry", second, (int) Color2Index(&courteous));
	expect("srcCopy: white", white, 0);

	AnimateEntry(window, kAnimated, &other);
	RGBColor now = (*(*(*device)->gdPMap)->pmTable)->ctTable[first].rgb;
	expect("AnimateEntry changes the color of the copied pixel", now.red == other.red && now.green == other.green && now.blue == other.blue, 1);

	Rect all = { 0, 0, 16, 48 };
	SetPortWindowPort(window);
	ForeColor(blackColor);
	PaintRect(&all);
	copyWorld(table, transparent, &first, &second, &white);
	expect("transparent: the pixel of the animated entry", first, kAnimated);
	expect("transparent: the background stays", white, 255);

	// the value fields need not be in order
	(*table)->ctTable[kCourteous].value = kAnimated;
	(*table)->ctTable[kAnimated].value = kCourteous;
	copyWorld(table, srcCopy, &first, &second, &white);
	expect("values out of order: the pixel of position 40", first, (int) Color2Index(&courteous));
	expect("values out of order: the pixel of position 41", second, kAnimated);

	SetPalette(window, NULL, false);
	(*table)->ctTable[kCourteous].value = kCourteous;
	(*table)->ctTable[kAnimated].value = kAnimated;
	copyWorld(table, srcCopy, &first, &second, &white);
	expect("without a palette: the color of the table", first, (int) Color2Index(&placeholder));

	DisposeWindow(window);
	DisposePalette(palette);
	RestoreDeviceClut(device);
	if (!failures)
		printf("PASS qd_copybits_palette_entries\n");
	return failures ? 1 : 0;
}
#endif
