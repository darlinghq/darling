/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef DARLING
#include <ColorSyncLegacy/CMApplication.h>
#endif

#define CHECK(expression) do { \
	if (!(expression)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
		exit(1); \
	} \
} while (0)

struct rects {
	unsigned count, initialized, terminated;
	Rect values[2];
};

static OSStatus collect(UInt16 message, RgnHandle region, const Rect* rect, void* context)
{
	struct rects* seen = context;
	if (message == kQDRegionToRectsMsgInit) {
		CHECK(!region && !rect);
		seen->initialized++;
	} else if (message == kQDRegionToRectsMsgTerminate) {
		CHECK(!region && !rect);
		seen->terminated++;
	} else {
		CHECK(message == kQDRegionToRectsMsgParse && rect && seen->count < 2);
		seen->values[seen->count++] = *rect;
	}
	return noErr;
}

static Boolean right(short index, void* context)
{
	const Boolean* directions = context;
	return directions[index];
}

static void testQuickDraw(void)
{
	Rect first, second, result;
	MacSetRect(&first, 1, 2, 4, 5);
	MacSetRect(&second, 7, 2, 11, 5);
	MacUnionRect(&first, &second, &result);
	CHECK(result.left == 1 && result.right == 11);
	CHECK(MacPtInRect((Point) {2, 1}, &first));
	CHECK(!MacPtInRect((Point) {5, 1}, &first));
	MacOffsetRect(&result, 2, 1);
	MacInsetRect(&result, 1, 1);
	CHECK(result.left == 4 && result.top == 4 && result.right == 12);
	CHECK(!MacEqualRect(&first, &result));
	Point a = {4, 9}, b = {2, 6};
	CHECK(deltapoint(&a, &b) == 0x00020003);

	RgnHandle r1 = NewRgn(), r2 = NewRgn(), joined = NewRgn();
	CHECK(r1 && r2 && joined);
	CHECK(IsValidRgnHandle(r1));
	CHECK(!IsValidRgnHandle(NULL));
	MacSetRectRgn(r1, first.left, first.top, first.right, first.bottom);
	MacSetRectRgn(r2, second.left, second.top, second.right, second.bottom);
	MacUnionRgn(r1, r2, joined);
	struct rects seen = {0};
	RegionToRectsUPP upp = NewRegionToRectsUPP(collect);
	CHECK(QDRegionToRects(joined, kQDParseRegionFromTopLeft, upp, &seen) == noErr);
	CHECK(seen.initialized == 1 && seen.terminated == 1 && seen.count == 2);
	CHECK(MacEqualRect(&first, &seen.values[0]) && MacEqualRect(&second, &seen.values[1]));
	// a single direction is refused (Mac OS X 10.14.4)
	CHECK(QDRegionToRects(joined, kQDParseRegionFromTop, upp, &seen) == paramErr);
	DisposeRegionToRectsUPP(upp);
	MacCopyRgn(r1, joined);
	CHECK(MacEqualRgn(r1, joined));
	MacXorRgn(joined, r1, joined);
	CHECK(EmptyRgn(joined));
	MacOffsetRgn(r2, -6, 0);
	CHECK(PtInRgn((Point) {2, 1}, r2));

	GWorldPtr world;
	Rect bounds = {0, 0, 16, 16};
	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	CGrafPtr saved;
	GDHandle device;
	GetGWorld(&saved, &device);
	MacSetPort(world);
	CGrafPtr old;
	CHECK(!QDSwapPort(world, &old) && old == world);
	SpaceExtra(0x00008000);
	CHECK(GetPortSpExtra(world) == 0x00008000);
	SetQDError(paramErr);
	CHECK(QDError() == paramErr);
	MoveTo(0, 0);
	MacLineTo(4, 3);
	Point pen;
	GetPen(&pen);
	CHECK(pen.h == 4 && pen.v == 3);
	MacFrameRect(&first);
	MacFrameRgn(r1);
	MacPaintRgn(r1);
	CHECK(MacGetPixel(2, 3));
	MacInvertRgn(r1);
	CHECK(!MacGetPixel(2, 3));
	Pattern black;
	GetQDGlobalsBlack(&black);
	MacFillRgn(r1, &black);
	MacFillRect(&second, &black);
	CHECK(MacGetPixel(8, 3));
	MacInvertRect(&second);
	CHECK(!MacGetPixel(8, 3));

	MovePortTo(4, 5);
	CHECK(QDLocalToGlobalRegion(world, r1) == r1 && PtInRgn((Point) {7, 5}, r1));
	CHECK(QDGlobalToLocalRegion(world, r1) == r1 && PtInRgn((Point) {2, 1}, r1));
	CHECK(QDSwapPort(saved, &old) && old == world);
	SetGWorld(saved, device);
	DisposeGWorld(world);
	DisposeRgn(joined);
	DisposeRgn(r2);
	DisposeRgn(r1);

	Boolean directions[] = {false, true, true, false};
	short ordering[4];
	StyleRunDirectionUPP direction = NewStyleRunDirectionUPP(right);
	GetFormatOrder(ordering, 0, 3, false, direction, (Ptr) directions);
	CHECK(ordering[0] == 0 && ordering[1] == 2 && ordering[2] == 1 && ordering[3] == 3);
	DisposeStyleRunDirectionUPP(direction);

	PaletteHandle palette = NewPalette(1, NULL, pmTolerant, 0);
	CHECK(palette && (*palette)->pmEntries == 1);
	MacResizePalette(palette, 2);
	CHECK((*palette)->pmEntries == 2);
	DisposePalette(palette);
}

static OSStatus countFont(ATSFontRef font, void* context)
{
	CHECK(font != kATSFontRefUnspecified);
	(*(unsigned*) context)++;
	return noErr;
}

static OSStatus countFamily(ATSFontFamilyRef family, void* context)
{
	(*(unsigned*) context)++;
	return noErr;
}

static void testFonts(void)
{
	ATSFontIterator fonts;
	ATSFontRef first, repeat;
	CHECK(ATSFontIteratorCreate(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &fonts) == noErr);
	CHECK(ATSFontIteratorNext(fonts, &first) == noErr);
	CHECK(ATSFontIteratorReset(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &fonts) == noErr);
	CHECK(ATSFontIteratorNext(fonts, &repeat) == noErr && repeat == first);
	CHECK(ATSFontIteratorRelease(&fonts) == noErr);
	CHECK(ATSFontIteratorNext(NULL, &first) != noErr);

	unsigned fontsSeen = 0, familiesSeen = 0;
	CHECK(ATSFontApplyFunction(countFont, &fontsSeen) == noErr && fontsSeen > 0);
	CHECK(ATSFontFamilyApplyFunction(countFamily, &familiesSeen) == noErr && familiesSeen > 0);
	CFStringRef name;
	CHECK(ATSFontGetName(first, kATSOptionFlagsDefault, &name) == noErr);
	CHECK(name && CFStringGetLength(name) > 0);
	CFRelease(name);
	CHECK(ATSFontGetGeneration(first) != 0);

	ATSFontFamilyIterator families;
	ATSFontFamilyRef family;
	CHECK(ATSFontFamilyIteratorCreate(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &families) == noErr);
	CHECK(ATSFontFamilyIteratorNext(families, &family) == noErr);
	CHECK(ATSFontFamilyIteratorReset(kATSFontContextUnspecified, NULL, NULL, kATSOptionFlagsDefault, &families) == noErr);
	ATSFontFamilyRef next;
	CHECK(ATSFontFamilyIteratorNext(families, &next) == noErr && next == family);
	CHECK(ATSFontFamilyIteratorRelease(&families) == noErr);
	Str255 quickDrawName;
	CHECK(ATSFontFamilyGetQuickDrawName(family, quickDrawName) == noErr);
	CHECK(ATSFontFamilyFindFromQuickDrawName(quickDrawName) == family);

	FMFontFamily fm = FMGetFontFamilyFromATSFontFamilyRef(family);
	CHECK(FMGetATSFontFamilyRefFromFontFamily(fm) == family);
	FMGeneration generation;
	CHECK(FMGetFontFamilyGeneration(fm, &generation) == noErr);
	CHECK(generation == ATSFontFamilyGetGeneration(family));
	CHECK(FMGetFontFamilyGeneration(fm, NULL) != noErr);
	UInt32 encoding;
	CHECK(FMGetFontFamilyTextEncoding(fm, &encoding) == noErr);
	CHECK(ATSFontFamilyGetEncoding(family) == encoding);
	CHECK(GetDefFontSize() > 0);

	FMFontIterator iterator;
	FMFont font, fontAgain;
	CHECK(FMCreateFontIterator(NULL, NULL, 0, &iterator) == noErr);
	CHECK(FMGetNextFont(&iterator, &font) == noErr);
	CHECK(FMGetFontGeneration(font, &generation) == noErr);
	CHECK(FMResetFontIterator(NULL, NULL, 0, &iterator) == noErr);
	CHECK(FMGetNextFont(&iterator, &fontAgain) == noErr && fontAgain == font);
	ByteCount length;
	CHECK(FMGetFontTable(font, 'head', 0, 0, NULL, &length) == noErr);
	CHECK(length >= 54);
	unsigned char header[4];
	CHECK(FMGetFontTable(font, 'head', 0, sizeof(header), header, &length) == noErr);
	CHECK(length == sizeof(header));
	CHECK(FMDisposeFontIterator(&iterator) == noErr);
}

static void testLayout(void)
{
	ATSUStyle style;
	ATSUTextLayout layout;
	UniChar text[] = {'i', 'i', 'i', 'i'};
	UniChar other[] = {'W', 'W', 'W', 'W'};
	UniCharCount length = sizeof(text) / sizeof(*text);
	UniCharArrayHandle buffer = (UniCharArrayHandle) NewHandle(sizeof(text));
	CHECK(buffer && *buffer);
	memcpy(*buffer, text, sizeof(text));
	CHECK(ATSUCreateStyle(&style) == noErr);
	CHECK(ATSUCreateTextLayoutWithTextHandle(buffer, 0, length, length, 1, &length, &style, &layout) == noErr);
	ATSUTextMeasurement before, after;
	CHECK(ATSUMeasureText(layout, 0, length, NULL, &before, NULL, NULL) == noErr);
	memcpy(*buffer, other, sizeof(other));
	CHECK(ATSUSetTextHandleLocation(layout, buffer, 0, length, length) == noErr);
	CHECK(ATSUMeasureText(layout, 0, length, NULL, &after, NULL, NULL) == noErr);
	CHECK(before > 0 && after > before);
	CHECK(ATSUMeasureText(layout, 0, length + 1, NULL, &after, NULL, NULL) != noErr);
	CHECK(ATSUIdle(layout) == noErr);
	CHECK(ATSUDisposeTextLayout(layout) == noErr);
	CHECK(ATSUDisposeStyle(style) == noErr);
	DisposeHandle((Handle) buffer);
}

static void testPicture(void)
{
	// A version 1 picture containing only the version and end opcodes.
	const unsigned char bytes[] = {0, 13, 0, 0, 0, 0, 0, 8, 0, 12, 0x11, 1, 0xFF};
	CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, bytes, sizeof(bytes), NULL);
	CHECK(provider);
	QDPictRef picture = QDPictCreateWithProvider(provider);
	CGDataProviderRelease(provider);
	CHECK(picture && QDPictRetain(picture) == picture);
	QDPictRelease(picture);
	CGRect bounds = QDPictGetBounds(picture);
	CHECK(bounds.size.width == 12 && bounds.size.height == 8);
	float x, y;
	QDPictGetResolution(picture, &x, &y);
	CHECK(x == 72 && y == 72);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 12, 8, 8, 48, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CHECK(context);
	CHECK(QDPictDrawToCGContext(context, bounds, picture) == noErr);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	QDPictRelease(picture);
}

static void testPrint(void)
{
	PMPrintSettings settings;
	PMPageFormat format;
	CHECK(PMBegin() == noErr);
	CHECK(PMNewPageFormat(&format) == noErr);
	CHECK(PMNewPrintSettings(&settings) == noErr);
	CHECK(PMDefaultPageFormat(format) == noErr);
	CHECK(PMDefaultPrintSettings(settings) == noErr);
	Boolean changed;
	CHECK(PMValidatePageFormat(format, &changed) == noErr);
	CHECK(PMValidatePrintSettings(settings, &changed) == noErr);
	CHECK(PMSetJobNameCFString(settings, CFSTR("sample document")) == noErr);
	CFStringRef name;
	CHECK(PMGetJobNameCFString(settings, &name) == noErr && CFEqual(name, CFSTR("sample document")));
	Str255 pascalName;
	CHECK(PMGetJobName(settings, pascalName) == noErr && pascalName[0] == 15);
	CHECK(!memcmp(pascalName + 1, "sample document", 15));
	PMSetError(paramErr);
	CHECK(PMError() == paramErr);
	PMSetError(noErr);
	CHECK(PMError() == noErr);
	PMPaperMargins margins = {0, 0, 0, 0};
	PMPaper custom;
	CHECK(PMPaperCreate(NULL, CFSTR("sample"), CFSTR("Sample"), 144, 288, &margins, &custom) == noErr);
	double width, height;
	CHECK(PMPaperGetWidth(custom, &width) == noErr && width == 144);
	CHECK(PMPaperGetHeight(custom, &height) == noErr && height == 288);
	PMRelease(custom);
	CHECK(PMDisposePageFormat(format) == noErr);
	CHECK(PMDisposePrintSettings(settings) == noErr);
	CHECK(PMEnd() == noErr);
}

static void testColorSync(void)
{
	const CMXYZColor xyz = {0, 0x8000, 0xFFFF};
	CMFixedXYZColor fixed;
	CMXYZColor roundTrip;
	CHECK(CMConvertXYZToFixedXYZ(&xyz, &fixed, 1) == noErr);
	CHECK(fixed.X == 0 && fixed.Y == 0x10000 && fixed.Z == 0x1FFFE);
	CHECK(CMConvertFixedXYZToXYZ(&fixed, &roundTrip, 1) == noErr);
	CHECK(roundTrip.X == xyz.X && roundTrip.Y == xyz.Y && roundTrip.Z == xyz.Z);
	CHECK(CMConvertFixedXYZToXYZ(&fixed, NULL, 1) != noErr);

	CMSearchRecord searchSpec = {0};
	UInt32 count;
	CMProfileSearchRef search;
	CHECK(CMNewProfileSearch(&searchSpec, NULL, &count, &search) == noErr);
	CHECK(CMUpdateProfileSearch(search, NULL, &count) == noErr);
	FSSpec file;
	CHECK(CMSearchGetIndProfileFileSpec(search, 0, &file) != noErr);
	CMDisposeProfileSearch(search);
}

int main(void)
{
	testQuickDraw();
	testFonts();
	testLayout();
	testPicture();
	testPrint();
	testColorSync();
	return 0;
}
