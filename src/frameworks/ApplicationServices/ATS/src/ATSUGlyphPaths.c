/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <QD/ATSUnicodeGlyphs.h>
#include <CarbonCore/MacErrors.h>
#include <stdlib.h>
#include <string.h>

struct CubicPath {
	ATSCubicMoveToUPP move;
	ATSCubicLineToUPP line;
	ATSCubicCurveToUPP curve;
	ATSCubicClosePathUPP close;
	void *data;
	OSStatus result;
	CGPoint current;
};

struct QuadraticPath {
	ATSQuadraticNewPathUPP move;
	ATSQuadraticLineUPP line;
	ATSQuadraticCurveUPP curve;
	ATSQuadraticClosePathUPP close;
	void *data;
	OSStatus result;
	Float32Point current;
	Boolean cubic;
};

// ATSUI's glyph coordinates have y growing downwards from the baseline, as QuickDraw's (observed with all three
// path functions on Mac OS X 10.14.4); Core Text's paths have it growing upwards.
static Float32Point point(CGPoint p)
{
	return (Float32Point) { (Float32) p.x, (Float32) -p.y };
}

static void callCubic(void *info, const CGPathElement *element)
{
	struct CubicPath *callbacks = info;
	if (callbacks->result != noErr)
		return;
	const CGPoint *p = element->points;
	switch (element->type) {
	case kCGPathElementMoveToPoint: {
		Float32Point to = point(p[0]);
		callbacks->current = p[0];
		callbacks->result = InvokeATSCubicMoveToUPP(&to, callbacks->data, callbacks->move);
		break;
	}
	case kCGPathElementAddLineToPoint: {
		Float32Point to = point(p[0]);
		callbacks->current = p[0];
		callbacks->result = InvokeATSCubicLineToUPP(&to, callbacks->data, callbacks->line);
		break;
	}
	case kCGPathElementAddQuadCurveToPoint: {
		CGPoint from = callbacks->current, control = p[0], to = p[1];
		// Raising the degree gives the same curve with two cubic control points.
		Float32Point a = point(CGPointMake((from.x + 2 * control.x) / 3, (from.y + 2 * control.y) / 3));
		Float32Point b = point(CGPointMake((to.x + 2 * control.x) / 3, (to.y + 2 * control.y) / 3));
		Float32Point c = point(to);
		callbacks->current = to;
		callbacks->result = InvokeATSCubicCurveToUPP(&a, &b, &c, callbacks->data, callbacks->curve);
		break;
	}
	case kCGPathElementAddCurveToPoint: {
		Float32Point a = point(p[0]), b = point(p[1]), c = point(p[2]);
		callbacks->current = p[2];
		callbacks->result = InvokeATSCubicCurveToUPP(&a, &b, &c, callbacks->data, callbacks->curve);
		break;
	}
	case kCGPathElementCloseSubpath:
		callbacks->result = InvokeATSCubicClosePathUPP(callbacks->data, callbacks->close);
		break;
	}
}

static void checkQuadratic(void *info, const CGPathElement *element)
{
	if (element->type == kCGPathElementAddCurveToPoint)
		*(Boolean *) info = true;
}

static void callQuadratic(void *info, const CGPathElement *element)
{
	struct QuadraticPath *callbacks = info;
	if (callbacks->result != noErr)
		return;
	const CGPoint *p = element->points;
	switch (element->type) {
	case kCGPathElementMoveToPoint:
		callbacks->current = point(p[0]);
		callbacks->result = InvokeATSQuadraticNewPathUPP(callbacks->data, callbacks->move);
		break;
	case kCGPathElementAddLineToPoint: {
		Float32Point to = point(p[0]);
		callbacks->result = InvokeATSQuadraticLineUPP(&callbacks->current, &to, callbacks->data, callbacks->line);
		callbacks->current = to;
		break;
	}
	case kCGPathElementAddQuadCurveToPoint: {
		Float32Point control = point(p[0]), to = point(p[1]);
		callbacks->result = InvokeATSQuadraticCurveUPP(&callbacks->current, &control, &to, callbacks->data, callbacks->curve);
		callbacks->current = to;
		break;
	}
	case kCGPathElementCloseSubpath:
		callbacks->result = InvokeATSQuadraticClosePathUPP(callbacks->data, callbacks->close);
		break;
	case kCGPathElementAddCurveToPoint:
		break; // The path was checked before any callback ran.
	}
}

static OSStatus copyOutline(ATSUStyle style, GlyphID glyph, CGPathRef *outline)
{
	if (!ATSStyleIsValid(style))
		return kATSUInvalidStyleErr;
	CTFontRef font = ATSMakeStyleFont(style);
	if (!font)
		return kATSUInvalidFontErr;
	if (glyph >= CTFontGetGlyphCount(font)) {
		CFRelease(font);
		return paramErr;
	}
	*outline = CTFontCreatePathForGlyph(font, glyph, NULL);
	CFRelease(font);
	return noErr;
}

OSStatus ATSUGlyphGetCubicPaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ATSCubicMoveToUPP iMoveToProc,
		ATSCubicLineToUPP iLineToProc, ATSCubicCurveToUPP iCurveToProc, ATSCubicClosePathUPP iClosePathProc,
		void *iCallbackDataPtr, OSStatus *oCallbackResult)
{
	if (!iMoveToProc || !iLineToProc || !iCurveToProc || !iClosePathProc || !oCallbackResult)
		return paramErr;
	CGPathRef outline;
	OSStatus status = copyOutline(iATSUStyle, iGlyphID, &outline);
	if (status != noErr)
		return status;
	struct CubicPath callbacks = { iMoveToProc, iLineToProc, iCurveToProc, iClosePathProc, iCallbackDataPtr, noErr, {0, 0} };
	if (outline) {
		CGPathApply(outline, &callbacks, callCubic);
		CGPathRelease(outline);
	}
	*oCallbackResult = callbacks.result;
	return noErr;
}

OSStatus ATSUGlyphGetQuadraticPaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ATSQuadraticNewPathUPP iNewPathProc,
		ATSQuadraticLineUPP iLineProc, ATSQuadraticCurveUPP iCurveProc, ATSQuadraticClosePathUPP iClosePathProc,
		void *iCallbackDataPtr, OSStatus *oCallbackResult)
{
	if (!iNewPathProc || !iLineProc || !iCurveProc || !iClosePathProc || !oCallbackResult)
		return paramErr;
	CGPathRef outline;
	OSStatus status = copyOutline(iATSUStyle, iGlyphID, &outline);
	if (status != noErr)
		return status;
	struct QuadraticPath callbacks = { iNewPathProc, iLineProc, iCurveProc, iClosePathProc, iCallbackDataPtr, noErr, {0, 0}, false };
	if (outline) {
		CGPathApply(outline, &callbacks.cubic, checkQuadratic);
		if (!callbacks.cubic)
			CGPathApply(outline, &callbacks, callQuadratic);
		CGPathRelease(outline);
	}
	// GUESS: report a scaler error when the outline cannot be represented by these callbacks.
	if (callbacks.cubic)
		return kATSUNoFontScalerAvailableErr;
	*oCallbackResult = callbacks.result;
	return noErr;
}

struct PathVector {
	Float32Point point;
	Boolean newContour, control;
};

struct PathVectors {
	struct PathVector *points;
	size_t count, capacity;
	Boolean failed;
};

static void collectVector(void *info, const CGPathElement *element)
{
	struct PathVectors *vectors = info;
	if (vectors->failed || element->type == kCGPathElementCloseSubpath)
		return;
	unsigned controls = element->type == kCGPathElementAddCurveToPoint ? 2 :
		(element->type == kCGPathElementAddQuadCurveToPoint ? 1 : 0);
	if (vectors->count + controls + 1 > vectors->capacity) {
		size_t capacity = vectors->capacity ? vectors->capacity * 2 : 32;
		if (capacity > SIZE_MAX / sizeof(*vectors->points)) {
			vectors->failed = true;
			return;
		}
		struct PathVector *points = realloc(vectors->points, capacity * sizeof(*points));
		if (!points) {
			vectors->failed = true;
			return;
		}
		vectors->points = points;
		vectors->capacity = capacity;
	}
	for (unsigned i = 0; i <= controls; i++)
		vectors->points[vectors->count++] = (struct PathVector) {
			point(element->points[i]), element->type == kCGPathElementMoveToPoint, i < controls
		};
}

OSStatus ATSUGlyphGetCurvePaths(ATSUStyle iATSUStyle, GlyphID iGlyphID, ByteCount *ioBufferSize, ATSUCurvePaths *oPaths)
{
	if (!ioBufferSize)
		return paramErr;
	CGPathRef outline;
	OSStatus status = copyOutline(iATSUStyle, iGlyphID, &outline);
	if (status != noErr)
		return status;
	struct PathVectors vectors = {0};
	if (outline) {
		CGPathApply(outline, &vectors, collectVector);
		CGPathRelease(outline);
	}
	if (vectors.failed) {
		free(vectors.points);
		return memFullErr;
	}

	UInt32 contours = 0;
	size_t required = sizeof(contours);
	for (size_t start = 0; start < vectors.count;) {
		size_t end = start + 1;
		while (end < vectors.count && !vectors.points[end].newContour)
			end++;
		size_t count = end - start;
		required += sizeof(UInt32) + ((count + 31) / 32) * sizeof(UInt32) + count * sizeof(Float32Point);
		contours++;
		start = end;
	}
	ByteCount provided = *ioBufferSize;
	*ioBufferSize = (ByteCount) required;
	if (oPaths && provided < required) {
		free(vectors.points);
		return kATSUOutputBufferTooSmallErr;
	}
	if (oPaths) {
		UInt8 *buffer = (UInt8 *) oPaths;
		memcpy(buffer, &contours, sizeof(contours));
		buffer += sizeof(contours);
		for (size_t start = 0; start < vectors.count;) {
			size_t end = start + 1;
			while (end < vectors.count && !vectors.points[end].newContour)
				end++;
			UInt32 count = (UInt32) (end - start);
			memcpy(buffer, &count, sizeof(count));
			buffer += sizeof(count);
			// GUESS: the first vector of each group is the high bit of the control word.
			for (UInt32 i = 0; i < count;) {
				UInt32 bits = 0;
				for (unsigned bit = 0; bit < 32 && i < count; bit++, i++)
					if (vectors.points[start + i].control)
						bits |= 1u << (31 - bit);
				memcpy(buffer, &bits, sizeof(bits));
				buffer += sizeof(bits);
			}
			for (size_t i = start; i < end; i++) {
				memcpy(buffer, &vectors.points[i].point, sizeof(Float32Point));
				buffer += sizeof(Float32Point);
			}
			start = end;
		}
	}
	free(vectors.points);
	return noErr;
}
#endif
