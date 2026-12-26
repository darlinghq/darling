// Copyright (C) 2026 Lubos Dolezel
//
// The Palette Manager's palette and color table calls, the Color Picker's color model and SmallFract conversions, and the
// Picture Utilities (32-bit only): a picture drawn with three colors and three comments of two kinds reports those colors,
// its rectangles and its comments.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (Palette Manager and Picture Utilities: 32-bit only)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

static const RGBColor red = {0xFFFF, 0, 0}, green = {0, 0xFFFF, 0}, blue = {0, 0, 0xFFFF};

static Boolean same(RGBColor a, RGBColor b)
{
	return a.red == b.red && a.green == b.green && a.blue == b.blue;
}

static Boolean near(unsigned a, unsigned b)
{
	return abs((int) a - (int) b) <= 4;
}

static void palettes(void)
{
	CTabHandle table = GetCTable(8), back = GetCTable(8);
	PaletteHandle p = NewPalette(16, NULL, pmCourteous, 0);
	CHECK(table && back && p);
	if (!table || !back || !p)
		return;
	// CTab2Palette and Palette2CTab resize their target to the other's number of entries (Inside Macintosh: Advanced Color Imaging Reference,
	// "CTab2Palette", "Palette2CTab")
	CTab2Palette(table, p, pmTolerant, 0x1000);
	CHECK((*p)->pmEntries == 256);
	Palette2CTab(p, back);
	for (int i = 0; i < 256; i++)
		CHECK(same((*back)->ctTable[i].rgb, (*table)->ctTable[i].rgb));
	PaletteHandle four = NewPalette(4, NULL, pmCourteous, 0);
	CTabHandle small = (CTabHandle) NewHandleClear(8);
	CHECK(four && small);
	if (four && small) {
		SetEntryColor(four, 3, &blue);
		Palette2CTab(four, small);
		CHECK(GetHandleSize((Handle) small) == 8 + 4 * 8);
		CHECK((*small)->ctSize == 3);
		CHECK(same((*small)->ctTable[3].rgb, blue) && (*small)->ctTable[3].value == 3);
		Palette2CTab(four, back);
		CHECK(GetHandleSize((Handle) back) == 8 + 4 * 8 && (*back)->ctSize == 3);
		CTab2Palette(small, p, pmTolerant, 0x1000);
		CHECK((*p)->pmEntries == 4);
		CTab2Palette(table, p, pmTolerant, 0x1000);
		CHECK((*p)->pmEntries == 256);
	}
	if (four)
		DisposePalette(four);
	if (small)
		DisposeCTable(small);

	short usage = 0, tolerance = 0;
	SetEntryUsage(p, 3, pmAnimated | pmExplicit, 0x2000);
	GetEntryUsage(p, 3, &usage, &tolerance);
	CHECK(usage == (pmAnimated | pmExplicit) && tolerance == 0x2000);
	GetEntryUsage(p, 4, &usage, &tolerance);
	CHECK(usage == pmTolerant && tolerance == 0x1000);

	RGBColor c;
	ResizePalette(p, 260);
	CHECK((*p)->pmEntries == 260);
	GetEntryColor(p, 259, &c);
	GetEntryUsage(p, 259, &usage, &tolerance);
	CHECK(c.red == 0 && c.green == 0 && c.blue == 0 && usage == pmCourteous && tolerance == 0);

	SetPaletteUpdates(p, (short) pmAllUpdates);
	CHECK(GetPaletteUpdates(p) == (short) pmAllUpdates);
	CHECK(PMgrVersion() >= 0x0200);
	DisposePalette(p);
	DisposeCTable(table);
	DisposeCTable(back);
}

static void colorModels(void)
{
	CHECK(Fix2SmallFract(0x8000) == 0x8000);
	CHECK(SmallFract2Fix(0x8000) == 0x8000);
	CHECK(Fix2SmallFract(0x10000) == 0xFFFF);

	const RGBColor in = {50000, 20000, 10000};
	RGBColor out;
	HSVColor hsv;
	RGB2HSV(&in, &hsv);
	HSV2RGB(&hsv, &out);
	CHECK(near(out.red, in.red) && near(out.green, in.green) && near(out.blue, in.blue));

	CMYColor cmy;
	RGB2CMY(&in, &cmy);
	CHECK(cmy.cyan == 65535 - in.red);
	CMY2RGB(&cmy, &out);
	CHECK(same(out, in));
}

static void pictureInfo(void)
{
	Rect bounds = {0, 0, 40, 60};
	GWorldPtr world = NULL;
	CGrafPtr port;
	GDHandle device;
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!world)
		return;
	GetGWorld(&port, &device);
	SetGWorld(world, NULL);

	PicHandle picture = OpenPicture(&bounds);
	const RGBColor *colors[3] = {&red, &green, &blue};
	for (int i = 0; i < 3; i++) {
		Rect r = {0, (short) (i * 20), 40, (short) (i * 20 + 20)};
		RGBForeColor(colors[i]);
		PaintRect(&r);
		PicComment(i == 2 ? 151 : 150, 0, NULL);
	}
	ClosePicture();
	SetGWorld(port, device);

	PictInfo info;
	CHECK(GetPictInfo(picture, &info, returnColorTable | recordComments, 8, popularMethod, 0) == noErr);
	CHECK(info.uniqueColors == 3);
	CHECK(info.rectCount == 3);
	CHECK(info.commentCount == 3 && info.uniqueComments == 2);
	CHECK(info.theColorTable && (*info.theColorTable)->ctSize == 2);
	if (info.theColorTable) {
		int found = 0;
		for (int i = 0; i <= (*info.theColorTable)->ctSize; i++)
			for (int j = 0; j < 3; j++)
				if (same((*info.theColorTable)->ctTable[i].rgb, *colors[j]))
					found |= 1 << j;
		CHECK(found == 7);
		DisposeCTable(info.theColorTable);
	}
	if (info.commentHandle)
		DisposeHandle((Handle) info.commentHandle);

	// errors, and accumulation over two pictures
	CHECK(GetPictInfo(picture, &info, 0, 0, systemMethod, 1) == pictInfoVersionErr);
	CHECK(GetPictInfo(picture, &info, returnColorTable, 0, systemMethod, 0) == colorsRequestedErr);
	PictInfoID id;
	CHECK(NewPictInfo(&id, 0, 0, systemMethod, 0) == noErr);
	CHECK(RecordPictInfo(id, picture) == noErr && RecordPictInfo(id, picture) == noErr);
	CHECK(RetrievePictInfo(id, &info, 0) == noErr && info.rectCount == 6 && info.uniqueColors == 3);
	CHECK(DisposePictInfo(id) == noErr);
	CHECK(DisposePictInfo(id) == pictInfoIDErr);

	KillPicture(picture);
	DisposeGWorld(world);
}

int main(void)
{
	palettes();
	colorModels();
	pictureInfo();
	if (g_failures) {
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASSED\n");
	return 0;
}
#endif
