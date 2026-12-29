/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef DARLING
#include <ColorSyncLegacy/CMTypes.h>
#endif

#define CHECK(expression) do { \
	if (!(expression)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expression); \
		exit(1); \
	} \
} while (0)

#define CALL_UPP(name, callback, ...) do { \
	name##UPP upp = New##name##UPP(callback); \
	CHECK(upp != NULL); \
	Invoke##name##UPP(__VA_ARGS__); \
	Dispose##name##UPP(upp); \
} while (0)

#define CHECK_UPP(name, callback, result, ...) do { \
	name##UPP upp = New##name##UPP(callback); \
	CHECK(upp != NULL); \
	CHECK(Invoke##name##UPP(__VA_ARGS__) == (result)); \
	Dispose##name##UPP(upp); \
} while (0)

static unsigned callbacks;

static short measure(short count, const void* text, Point* numer, Point* denom, FontInfo* info)
{
	CHECK(count == 1 && *(const char*) text == 'x');
	CHECK(numer->h == 1 && denom->h == 1 && info != NULL);
	return 12;
}

static void getPictureBytes(void* data, short count)
{
	CHECK(count == 1);
	*(char*) data = 'Q';
	callbacks++;
}

static void opcode(const Rect* from, const Rect* to, UInt16 op, SInt16 version)
{
	CHECK(from->right == 7 && to->right == 7 && op == 0x11 && version == 2);
	callbacks++;
}

static OSStatus glyphStream(void* stream, ByteCount size)
{
	CHECK(stream == &callbacks && size == sizeof(callbacks));
	return paramErr;
}

static void shield(short left, short top, short right, short bottom)
{
	CHECK(left == -1 && top == 2 && right == 3 && bottom == 4);
	callbacks++;
}

static OSStatus regionMessage(UInt16 message, RgnHandle region, const Rect* rect, void* context)
{
	CHECK(region == context);
	CHECK(message == kQDRegionToRectsMsgParse && rect->right == 7);
	return noErr;
}

static Boolean rightRun(short index, void* context)
{
	CHECK(context == &callbacks && index == 2);
	return true;
}

static void notify(AppleEvent* event)
{
	CHECK(event && event->descriptorType == 'null');
	callbacks++;
}

static void extended(void* data, short message, void* other)
{
	CHECK(data == other && message == 3);
	callbacks++;
}

#define ITERATOR(name, entry_type) \
static void name(void* data, DMListIndexType index, entry_type entry) \
{ \
	CHECK(data == &callbacks && index == 4 && entry == NULL); \
	callbacks++; \
}

ITERATOR(component, DMComponentListEntryPtr)
ITERATOR(mode, DMDisplayModeListEntryPtr)
ITERATOR(profile, DMProfileListEntryPtr)
ITERATOR(display, DisplayListEntryPtr)

static OSErr pick(SInt16 requested, UInt32* data, SInt16* bankType)
{
	CHECK(requested == 2);
	*data = 17;
	*bankType = 0;
	return noErr;
}

static OSErr record(UInt32 data, RGBColor* colors, SInt32 count, SInt32* unique)
{
	CHECK(data == 17 && colors->green == 0xFFFF && count == 1);
	*unique = 1;
	return noErr;
}

static OSErr table(UInt32 data, SInt16 requested, void* bank, CSpecArray result)
{
	CHECK(data == 17 && requested == 2 && bank == &callbacks);
	result[0].rgb.blue = 100;
	return noErr;
}

static OSErr closePick(UInt32 data)
{
	CHECK(data == 17);
	return noErr;
}

static OSStatus path(void* data)
{
	CHECK(data == &callbacks);
	return noErr;
}

static OSStatus pathPoint(const Float32Point* point, void* data)
{
	CHECK(point && data == &callbacks);
	return noErr;
}

static OSStatus pathLine(const Float32Point* first, const Float32Point* last, void* data)
{
	CHECK(first != last && data == &callbacks);
	return noErr;
}

static OSStatus pathCurve(const Float32Point* first, const Float32Point* control, const Float32Point* last, void* data)
{
	CHECK(first != control && control != last && data == &callbacks);
	return noErr;
}

// The extent in y of the points handed out for an outline.
static float outlineTop, outlineBottom;

static OSStatus outlinePoint(const Float32Point* point, void* data)
{
	(void)data;
	if (point->y < outlineTop)
		outlineTop = point->y;
	if (point->y > outlineBottom)
		outlineBottom = point->y;
	return noErr;
}

static OSStatus outlineCurve(const Float32Point* first, const Float32Point* control, const Float32Point* last, void* data)
{
	(void)first;
	(void)control;
	return outlinePoint(last, data);
}

static Boolean redraw(ATSUTextLayout layout, UniCharArrayOffset offset, UniCharCount length,
		ATSTrapezoid* trapezoids, ItemCount count)
{
	CHECK(!layout && offset == 2 && length == 1 && !trapezoids && count == 0);
	return true;
}

static OSStatus override(ATSULayoutOperationSelector operation, ATSULineRef line, UInt32 refCon,
		void* parameter, ATSULayoutOperationCallbackStatus* status)
{
	CHECK(operation == 1 && !line && refCon == 43 && parameter == &callbacks);
	*status = 0;
	return noErr;
}

static OSStatus familyFilter(FMFontFamily family, void* context)
{
	CHECK(family == 1 && context == &callbacks);
	return noErr;
}

static OSStatus fontFilter(FMFont font, void* context)
{
	CHECK(font == 2 && context == &callbacks);
	return noErr;
}

static Boolean profileFilter(CMProfileRef profileRef, void* context)
{
	CHECK(!profileRef && context == &callbacks);
	return false;
}

static void idle(void)
{
	callbacks++;
}

static void sheet(PMPrintSession session, WindowRef window, Boolean accepted)
{
	CHECK(!session && !window && accepted);
	callbacks++;
}

static void item(DialogRef dialog, short number)
{
	CHECK(!dialog && number == 3);
	callbacks++;
}

static void printInit(PMPrintSettings settings, PMDialog* dialog)
{
	CHECK(!settings && dialog && !*dialog);
	callbacks++;
}

static void pageInit(PMPageFormat format, PMDialog* dialog)
{
	CHECK(!format && dialog && !*dialog);
	callbacks++;
}

int main(void)
{
	char text = 'x';
	Point scale = {1, 1};
	FontInfo fontInfo;
	Rect rect = {0, 0, 6, 7};
	RgnHandle region = NewRgn();
	CHECK(region != NULL);
	CHECK_UPP(QDTxMeas, measure, 12, 1, &text, &scale, &scale, &fontInfo, upp);
	CALL_UPP(QDGetPic, getPictureBytes, &text, 1, upp);
	CHECK(text == 'Q');
	CALL_UPP(QDOpcode, opcode, &rect, &rect, 0x11, 2, upp);
	CHECK_UPP(QDStdGlyphs, glyphStream, paramErr, &callbacks, sizeof(callbacks), upp);
	CALL_UPP(QDJShieldCursor, shield, -1, 2, 3, 4, upp);
	CHECK_UPP(RegionToRects, regionMessage, noErr, kQDRegionToRectsMsgParse, region, &rect, region, upp);
	DisposeRgn(region);
	CHECK_UPP(StyleRunDirection, rightRun, true, 2, &callbacks, upp);

	AppleEvent event = {'null', NULL};
	CALL_UPP(DMNotification, notify, &event, upp);
	CALL_UPP(DMExtendedNotification, extended, &callbacks, 3, &callbacks, upp);
	CALL_UPP(DMComponentListIterator, component, &callbacks, 4, NULL, upp);
	CALL_UPP(DMDisplayModeListIterator, mode, &callbacks, 4, NULL, upp);
	CALL_UPP(DMProfileListIterator, profile, &callbacks, 4, NULL, upp);
	CALL_UPP(DMDisplayListIterator, display, &callbacks, 4, NULL, upp);

	UInt32 cookie = 0;
	SInt16 bankType;
	SInt32 unique = 0;
	RGBColor color = {0, 0xFFFF, 0};
	CSpecArray result;
	CHECK_UPP(InitPickMethod, pick, noErr, 2, &cookie, &bankType, upp);
	CHECK(cookie == 17 && bankType == 0);
	CHECK_UPP(RecordColors, record, noErr, cookie, &color, 1, &unique, upp);
	CHECK(unique == 1);
	CHECK_UPP(CalcColorTable, table, noErr, cookie, 2, &callbacks, result, upp);
	CHECK(result[0].rgb.blue == 100);
	CHECK_UPP(DisposeColorPickMethod, closePick, noErr, cookie, upp);

	Float32Point points[] = {{0, 0}, {1, 1}, {2, 2}};
	ATSULayoutOperationCallbackStatus status;
	CHECK_UPP(ATSQuadraticNewPath, path, noErr, &callbacks, upp);
	CHECK_UPP(ATSQuadraticLine, pathLine, noErr, points, points + 2, &callbacks, upp);
	CHECK_UPP(ATSQuadraticCurve, pathCurve, noErr, points, points + 1, points + 2, &callbacks, upp);
	CHECK_UPP(ATSQuadraticClosePath, path, noErr, &callbacks, upp);
	CHECK_UPP(ATSCubicMoveTo, pathPoint, noErr, points, &callbacks, upp);
	CHECK_UPP(ATSCubicLineTo, pathPoint, noErr, points + 2, &callbacks, upp);
	CHECK_UPP(ATSCubicCurveTo, pathCurve, noErr, points, points + 1, points + 2, &callbacks, upp);
	CHECK_UPP(ATSCubicClosePath, path, noErr, &callbacks, upp);
	ATSUStyle style;
	CHECK(ATSUCreateStyle(&style) == noErr);
	ATSCubicMoveToUPP move = NewATSCubicMoveToUPP(pathPoint);
	ATSCubicLineToUPP line = NewATSCubicLineToUPP(pathPoint);
	ATSCubicCurveToUPP curve = NewATSCubicCurveToUPP(pathCurve);
	ATSCubicClosePathUPP close = NewATSCubicClosePathUPP(path);
	OSStatus callbackResult;
	CHECK(ATSUGlyphGetCubicPaths(style, 0, move, line, curve, close, &callbacks, &callbackResult) == noErr);
	CHECK(callbackResult == noErr);

	// The outline of an L stands on the baseline, with y growing downwards
	// Helvetica, or the installed font that stands in for it
	CTFontRef helvetica = CTFontCreateWithName(CFSTR("Helvetica"), 100, NULL);
	CHECK(helvetica != NULL);
	CFStringRef postScriptName = CTFontCopyPostScriptName(helvetica);
	CHECK(postScriptName != NULL);
	ATSUFontID font = ATSFontFindFromPostScriptName(postScriptName, kATSOptionFlagsDefault);
	CFRelease(postScriptName);
	CHECK(font != kATSFontRefUnspecified);
	Fixed size = Long2Fix(100);
	ATSUAttributeTag tags[] = {kATSUFontTag, kATSUSizeTag};
	ByteCount sizes[] = {sizeof(font), sizeof(size)};
	ATSUAttributeValuePtr values[] = {&font, &size};
	CHECK(ATSUSetAttributes(style, 2, tags, sizes, values) == noErr);
	UniChar character = 'L';
	CGGlyph letter = 0;
	CHECK(CTFontGetGlyphsForCharacters(helvetica, &character, &letter, 1));
	CFRelease(helvetica);
	CHECK(letter != 0);
	ATSCubicMoveToUPP outlineMove = NewATSCubicMoveToUPP(outlinePoint);
	ATSCubicCurveToUPP outlineTo = NewATSCubicCurveToUPP(outlineCurve);
	CHECK(ATSUGlyphGetCubicPaths(style, letter, outlineMove, outlineMove, outlineTo, close, &callbacks,
		&callbackResult) == noErr);
	CHECK(outlineTop < -50 && outlineBottom < 1);
	DisposeATSCubicMoveToUPP(outlineMove);
	DisposeATSCubicCurveToUPP(outlineTo);
	DisposeATSCubicMoveToUPP(move);
	DisposeATSCubicLineToUPP(line);
	DisposeATSCubicCurveToUPP(curve);
	DisposeATSCubicClosePathUPP(close);
	CHECK(ATSUDisposeStyle(style) == noErr);

	CHECK_UPP(RedrawBackground, redraw, true, NULL, 2, 1, NULL, 0, upp);
	CHECK_UPP(ATSUDirectLayoutOperationOverride, override, noErr, 1, NULL, 43, &callbacks, &status, upp);
	CHECK(status == 0);
	CHECK_UPP(FMFontFamilyCallbackFilter, familyFilter, noErr, 1, &callbacks, upp);
	CHECK_UPP(FMFontCallbackFilter, fontFilter, noErr, 2, &callbacks, upp);
	CHECK_UPP(CMProfileFilter, profileFilter, false, NULL, &callbacks, upp);

	PMDialog dialog = NULL;
	CALL_UPP(PMIdle, idle, upp);
	CALL_UPP(PMSheetDone, sheet, NULL, NULL, true, upp);
	CALL_UPP(PMItem, item, NULL, 3, upp);
	CALL_UPP(PMPrintDialogInit, printInit, NULL, &dialog, upp);
	CALL_UPP(PMPageSetupDialogInit, pageInit, NULL, &dialog, upp);
	CHECK(callbacks == 14);
	return 0;
}
