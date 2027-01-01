/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <QD/ATSUnicodeGlyphs.h>
#include <CarbonCore/MacErrors.h>
#include <math.h>
#include <string.h>

static OSStatus getMetrics(ATSUStyle style, ItemCount count, const GlyphID *glyphIDs, ByteOffset offset,
		ATSGlyphIdealMetrics *ideal, ATSGlyphScreenMetrics *screen)
{
	if (!ATSStyleIsValid(style))
		return kATSUInvalidStyleErr;
	if (count && (!glyphIDs || (!ideal && !screen)))
		return paramErr;
	if (!count)
		return noErr;
	CTFontRef font = ATSMakeStyleFont(style);
	if (!font)
		return kATSUInvalidFontErr;

	UInt16 direction = 0;
	ATSUGetAttribute(style, kATSUVerticalCharacterTag, sizeof(direction), &direction, NULL);
	CTFontOrientation orientation = direction ? kCTFontOrientationVertical : kCTFontOrientationHorizontal;
	CFIndex glyphCount = CTFontGetGlyphCount(font);
	// iInputOffset is the distance in bytes from one glyph ID to the next (0: the IDs are packed)
	const UInt8 *bytes = (const UInt8 *) glyphIDs;
	ByteOffset stride = offset ? offset : sizeof(GlyphID);
	OSStatus status = noErr;

	for (ItemCount i = 0; i < count; i++) {
		CGGlyph glyph;
		memcpy(&glyph, bytes + (size_t) i * stride, sizeof(glyph));
		if (glyph >= glyphCount) {
			status = kATSInvalidGlyphAccess;
			break;
		}
		CGSize advance;
		CGRect bounds;
		CTFontGetAdvancesForGlyphs(font, orientation, &glyph, &advance, 1);
		CTFontGetBoundingRectsForGlyphs(font, orientation, &glyph, &bounds, 1);
		Float32Point left = { (Float32) CGRectGetMinX(bounds), (Float32) CGRectGetMinY(bounds) };
		Float32Point right = { (Float32) (advance.width - CGRectGetMaxX(bounds)),
			(Float32) (advance.height - CGRectGetMaxY(bounds)) };
		if (ideal) {
			ideal[i] = (ATSGlyphIdealMetrics) { { (Float32) advance.width, (Float32) advance.height }, left, right };
		} else {
			CGRect pixels = CGRectIntegral(bounds);
			screen[i] = (ATSGlyphScreenMetrics) {
				{ (Float32) round(advance.width), (Float32) round(advance.height) },
				{ (Float32) CGRectGetMinX(pixels), (Float32) CGRectGetMaxY(pixels) },
				(UInt32) pixels.size.height, (UInt32) pixels.size.width, left, right
			};
		}
	}
	CFRelease(font);
	return status;
}

OSStatus ATSUGlyphGetIdealMetrics(ATSUStyle iATSUStyle, ItemCount iNumOfGlyphs, GlyphID iGlyphIDs[],
		ByteOffset iInputOffset, ATSGlyphIdealMetrics oIdealMetrics[])
{
	return getMetrics(iATSUStyle, iNumOfGlyphs, iGlyphIDs, iInputOffset, oIdealMetrics, NULL);
}

OSStatus ATSUGlyphGetScreenMetrics(ATSUStyle iATSUStyle, ItemCount iNumOfGlyphs, GlyphID iGlyphIDs[],
		ByteOffset iInputOffset, Boolean iForcingAntiAlias, Boolean iAntiAliasSwitch, ATSGlyphScreenMetrics oScreenMetrics[])
{
	// Core Text provides typographic bounds here. Round them outward to cover the screen pixels.
	return getMetrics(iATSUStyle, iNumOfGlyphs, iGlyphIDs, iInputOffset, NULL, oScreenMetrics);
}

OSStatus ATSUGetNativeCurveType(ATSUStyle iATSUStyle, ATSCurveType *oCurveType)
{
	if (!oCurveType)
		return paramErr;
	if (!ATSStyleIsValid(iATSUStyle))
		return kATSUInvalidStyleErr;
	CTFontRef font = ATSMakeStyleFont(iATSUStyle);
	if (!font)
		return kATSUInvalidFontErr;
	CFArrayRef tags = CTFontCopyAvailableTables(font, kCTFontTableOptionNoOptions);
	*oCurveType = kATSOtherCurveType;
	for (CFIndex i = 0; tags && i < CFArrayGetCount(tags); i++) {
		CTFontTableTag tag = (CTFontTableTag) (uintptr_t) CFArrayGetValueAtIndex(tags, i);
		if (tag == 'glyf') {
			*oCurveType = kATSQuadCurveType;
			break;
		}
		if (tag == 'CFF ' || tag == 'CFF2') {
			*oCurveType = kATSCubicCurveType;
			break;
		}
	}
	if (tags)
		CFRelease(tags);
	CFRelease(font);
	return noErr;
}
#endif
