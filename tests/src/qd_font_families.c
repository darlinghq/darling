// Copyright (C) 2026 Lubos Dolezel
//
// The Font Manager of QuickDraw (32-bit only, as in macOS): the family iterator, GetFNum, GetFontName, RealFont,
// GetSysFont, GetAppFont and the FMGetFontFamily* calls agree about the families of the system. The expected results
// are those observed on macOS 10.14.4 (probe fm1.c in vd-upstream/mac-probes/rl1207-host6/menu-resmenu-font); the
// families themselves differ between systems, so the tests go through the iterator.
// Reference: Inside Macintosh: Text, "Font Manager"; Fonts.h.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_font_families (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kInvalidFontFamily = -1 };
typedef FMFontFamilyIterator Iterator;

static int same(ConstStr255Param a, ConstStr255Param b)
{
	return a[0] == b[0] && memcmp(a + 1, b + 1, a[0]) == 0;
}

static void test_iterator(void)
{
	Iterator it;
	SInt16 family = 0, previous = -32768;
	int n = 0, first = 1;
	SInt16 firstFamily = 0;
	OSStatus status;

	CHECK(FMCreateFontFamilyIterator(NULL, NULL, 0, &it) == noErr);
	while ((status = FMGetNextFontFamily(&it, &family)) == noErr) {
		Str255 name, again;
		TextEncoding encoding = 99;
		short number = -5;
		if (first) {
			firstFamily = family;
			first = 0;
		}
		// in order of the numbers, each once
		CHECK(n == 0 || family > previous);
		previous = family;
		n++;
		CHECK(FMGetFontFamilyName(family, name) == noErr);
		CHECK(name[0] > 0);
		CHECK(FMGetFontFamilyFromName(name) == family);
		GetFNum(name, &number);
		CHECK(number == family);
		GetFontName(family, again);
		CHECK(same(name, again));
		CHECK(FMGetFontFamilyTextEncoding(family, &encoding) == noErr && encoding != 99);
		// (a family of a script other than Roman is not a real font for RealFont on macOS)
		if ((encoding & 0xFFFF) == 0)
			CHECK(RealFont(family, 12));
		CHECK(family != 0 && family != 1 && family != -1);
	}
	CHECK(n > 0);
	CHECK(status == kFMIterationCompleted);
	// at the end it stays at the end
	CHECK(FMGetNextFontFamily(&it, &family) == kFMIterationCompleted);
	// reset starts again
	CHECK(FMResetFontFamilyIterator(NULL, NULL, 0, &it) == noErr);
	family = 7;
	CHECK(FMGetNextFontFamily(&it, &family) == noErr && family == firstFamily);
	CHECK(FMDisposeFontFamilyIterator(&it) == noErr);
	// a disposed iterator is not one
	CHECK(FMGetNextFontFamily(&it, &family) == paramErr);
	CHECK(FMDisposeFontFamilyIterator(&it) == paramErr);
}

static void test_names_and_numbers(void)
{
	Str255 name;
	short number;

	// numbers that are no family: no name, in each call
	short bad[] = { -1, 100, 1000, 30000, 32767 };
	for (int i = 0; i < 5; i++) {
		memset(name, 0x55, sizeof(name));
		GetFontName(bad[i], name);
		CHECK(name[0] == 0);
		CHECK(FMGetFontFamilyName(bad[i], name) == kFMInvalidFontFamilyErr);
		CHECK(!RealFont(bad[i], 12));
	}
	// unknown names, and the empty one, are family 0 for GetFNum and kInvalidFontFamily for the Font Manager
	number = 5;
	GetFNum("\pNo Such Font Family", &number);
	CHECK(number == 0);
	CHECK(FMGetFontFamilyFromName("\pNo Such Font Family") == kInvalidFontFamily);
	number = 5;
	GetFNum("\p", &number);
	CHECK(number == 0);
	CHECK(FMGetFontFamilyFromName("\p") == kInvalidFontFamily);

	// 0 and 1 are the system and the application font: they have names, the ones of the families GetSysFont and
	// GetAppFont give when those are families
	Str255 sys, app, sysName, appName;
	GetFontName(0, sys);
	GetFontName(1, app);
	CHECK(sys[0] > 0 && app[0] > 0);
	CHECK(RealFont(0, 12) && RealFont(1, 12));
	CHECK(FMGetFontFamilyName(0, name) == noErr && same(name, sys));
	CHECK(FMGetFontFamilyName(1, name) == noErr && same(name, app));
	GetFontName(GetSysFont(), sysName);
	GetFontName(GetAppFont(), appName);
	CHECK(same(sysName, sys) && same(appName, app));

	// the name is found whatever its case
	Iterator it;
	SInt16 family;
	FMCreateFontFamilyIterator(NULL, NULL, 0, &it);
	if (FMGetNextFontFamily(&it, &family) == noErr) {
		FMGetFontFamilyName(family, name);
		Str255 upper;
		memcpy(upper, name, name[0] + 1);
		for (int i = 1; i <= upper[0]; i++)
			if (upper[i] >= 'a' && upper[i] <= 'z')
				upper[i] -= 32;
		GetFNum(upper, &number);
		CHECK(number == family);
	}
	FMDisposeFontFamilyIterator(&it);
}

// QUIRK: Geneva, Monaco, Courier and Symbol have the family numbers 3, 4, 22 and 23 when they are installed. Not
// documented for these families. Evidence: black-box observation on
// macOS 10.14.4 i386 (tier 2), probe fm1.c.
// Test: test_quirk_classic_family_numbers (this function)
static void test_quirk_classic_family_numbers(void)
{
	struct { const char *name; short number; } classic[] = { { "\pGeneva", 3 }, { "\pMonaco", 4 }, { "\pCourier", 22 }, { "\pSymbol", 23 } };
	for (int i = 0; i < 4; i++) {
		short number = -1;
		GetFNum((ConstStr255Param) classic[i].name, &number);
		CHECK(number == 0 || number == classic[i].number);
	}
}

// The families of Fonts.h are drawn in their own family, or its stand-in, when a program names them by number.
static void test_standard_family_numbers(void)
{
	struct { short number; const char *name; int monospaced; } families[] = {
		{ 3, "Geneva", 0 }, { 4, "Monaco", 1 }, { 20, "Times", 0 }, { 21, "Helvetica", 0 }, { 22, "Courier", 1 } };
	GWorldPtr world = NULL;
	CGrafPtr port;
	GDHandle device;
	Rect bounds = { 0, 0, 40, 200 };

	GetGWorld(&port, &device);
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!world)
		return;
	SetGWorld(world, NULL);
	TextSize(18);
	for (int i = 0; i < 5; i++) {
		CFStringRef name = CFStringCreateWithCString(NULL, families[i].name, kCFStringEncodingASCII);
		CTFontRef font = CTFontCreateWithName(name, 18, NULL);
		const void *key = kCTFontAttributeName, *value = font;
		CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CFAttributedStringRef string = CFAttributedStringCreate(NULL, CFSTR("September"), attributes);
		CTLineRef line = CTLineCreateWithAttributedString(string);
		double expected = CTLineGetTypographicBounds(line, NULL, NULL, NULL);

		TextFont(families[i].number);
		double width = TextWidth("September", 0, 9);
		if (width < expected - 2 || width > expected + 2) {
			printf("FAIL family %d (%s): September is %g wide, in %s %g\n", families[i].number, families[i].name, width,
				families[i].name, expected);
			g_failures++;
		}
		if (families[i].monospaced)
			CHECK(TextWidth("iiiiiiii", 0, 8) == TextWidth("MMMMMMMM", 0, 8));
		CFRelease(line);
		CFRelease(string);
		CFRelease(attributes);
		CFRelease(font);
		CFRelease(name);
	}
	SetGWorld(port, device);
	DisposeGWorld(world);
}

// A family with no 'FOND' resource is named by its font name resource, the 'FONT' resource of size 0 (ID 128 times the family number)
// whose name is the family's: GetFNum, GetFontName and RealFont find it in the resource chain, and a named 'FONT' of a size is not a
// family (Inside Macintosh volume I, "The Font Manager"; Inside Macintosh: Text, "Font Manager").
static void test_font_name_resource(void)
{
	enum { kFamily = 240 };
	FSRef dir;
	FSCatalogInfo info;
	short number = -1, file;
	Str255 name;

	CHECK(FSPathMakeRef((const UInt8 *) "/private/tmp", &dir, NULL) == noErr);
	CHECK(FSGetCatalogInfo(&dir, kFSCatInfoVolume | kFSCatInfoNodeID, &info, NULL, NULL, NULL) == noErr);
	HCreateResFile(info.volume, (SInt32) info.nodeID, "\pqdfontname.rsrc");
	CHECK(ResError() == noErr);
	file = HOpenResFile(info.volume, (SInt32) info.nodeID, "\pqdfontname.rsrc", fsRdWrPerm);
	CHECK(file > 0);
	if (file <= 0)
		return;
	AddResource(NewHandle(0), 'FONT', kFamily * 128, "\pDarlingOldFamily");
	AddResource(NewHandleClear(26), 'FONT', kFamily * 128 + 9, "\pDarlingSizeName");
	CHECK(ResError() == noErr);

	GetFNum("\pDarlingOldFamily", &number);
	CHECK(number == kFamily);
	number = -1;
	GetFNum("\pDarlingSizeName", &number);
	CHECK(number == 0);
	GetFontName(kFamily, name);
	CHECK(same(name, "\pDarlingOldFamily"));
	CHECK(RealFont(kFamily, 12));
	GetFontName(kFamily + 1, name);
	CHECK(name[0] == 0);

	CloseResFile(file);
	HDelete(info.volume, (SInt32) info.nodeID, "\pqdfontname.rsrc");
	GetFNum("\pDarlingOldFamily", &number);
	CHECK(number == 0);
}

int main(void)
{
	test_iterator();
	test_standard_family_numbers();
	test_names_and_numbers();
	test_quirk_classic_family_numbers();
	test_font_name_resource();
	printf(g_failures ? "FAIL qd_font_families\n" : "PASS qd_font_families\n");
	return g_failures != 0;
}
#endif
