/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Direct arrays use the same laid-out Core Text runs as ATSUI measuring and drawing.

struct ATSGlyphVector {
	ATSUGlyphInfoArray *glyphs;
	ATSLayoutRecord *records;
	Fixed *advances, *baselines;
	SInt16 *devices;
	UInt16 *styleIndices;
	ATSUStyleSettingRef *styles;
	ItemCount count, styleCount;
};

static __thread ATSULineRef gDirectLine;

static SInt16 glyphCoordinate(double coordinate)
{
	return (SInt16) fmax(INT16_MIN, fmin(INT16_MAX, round(coordinate)));
}

static Fixed glyphFixed(double coordinate)
{
	return (Fixed) fmax(INT32_MIN, fmin(INT32_MAX, round(coordinate * 65536.0)));
}

static void freeGlyphVector(struct ATSGlyphVector *line)
{
	free(line->glyphs);
	free(line->records);
	free(line->advances);
	free(line->baselines);
	free(line->devices);
	free(line->styleIndices);
	free(line->styles);
}

static OSStatus styleIndex(struct ATSGlyphVector *line, ATSUStyleSettingRef style, UInt16 *index)
{
	ItemCount i = 0;
	while (i < line->styleCount && line->styles[i] != style)
		i++;
	if (i == line->styleCount) {
		if (i >= UINT16_MAX)
			return memFullErr;
		ATSUStyleSettingRef *styles = realloc(line->styles, ((size_t) i + 1) * sizeof(*styles));
		if (!styles)
			return memFullErr;
		line->styles = styles;
		line->styles[i] = style;
		line->styleCount++;
	}
	*index = (UInt16) i;
	return noErr;
}

static OSStatus makeGlyphVector(struct OpaqueATSUTextLayout *layout, UniCharArrayOffset start, UniCharCount length,
		struct ATSGlyphVector *out)
{
	resolveRange(layout, &start, &length);
	if (!rangeValid(layout, start, length))
		return kATSUInvalidTextRangeErr;
	CTLineRef line = makeLine(layout, start, length, lineStartOf(layout, start));
	if (!line)
		return memFullErr;
	CFIndex count = CTLineGetGlyphCount(line);
	if ((size_t) count >= (SIZE_MAX - sizeof(ATSUGlyphInfoArray)) / sizeof(ATSUGlyphInfo)) {
		CFRelease(line);
		return memFullErr;
	}
	size_t size = offsetof(ATSUGlyphInfoArray, glyphs) + (size_t) count * sizeof(ATSUGlyphInfo);
	out->glyphs = calloc(1, size);
	out->records = calloc((size_t) count + 1, sizeof(*out->records));
	out->advances = calloc((size_t) count + 1, sizeof(*out->advances));
	out->baselines = calloc((size_t) count + 1, sizeof(*out->baselines));
	out->devices = calloc((size_t) count + 1, sizeof(*out->devices));
	out->styleIndices = calloc((size_t) count + 1, sizeof(*out->styleIndices));
	if (!out->glyphs || !out->records || !out->advances || !out->baselines || !out->devices || !out->styleIndices) {
		CFRelease(line);
		return memFullErr;
	}
	out->glyphs->layout = layout;
	CFArrayRef runs = CTLineGetGlyphRuns(line);
	ItemCount at = 0;
	OSStatus status = noErr;
	for (CFIndex j = 0; status == noErr && runs && j < CFArrayGetCount(runs); j++) {
		CTRunRef run = (CTRunRef) CFArrayGetValueAtIndex(runs, j);
		CFIndex runCount = CTRunGetGlyphCount(run);
		for (CFIndex i = 0; i < runCount; i++, at++) {
			CFRange one = CFRangeMake(i, 1);
			CGGlyph glyph;
			CGPoint position;
			CFIndex offset;
			CGSize advance;
			CTRunGetGlyphs(run, one, &glyph);
			CTRunGetPositions(run, one, &position);
			CTRunGetStringIndices(run, one, &offset);
			CTRunGetAdvances(run, one, &advance);
			UniCharArrayOffset index = start + (offset < 0 || (UInt32) offset > length ? 0 : (UInt32) offset);
			const struct Run *styled = runAt(layout, index);
			ATSUStyle style = styled ? styled->style : NULL;
			status = styleIndex(out, (ATSUStyleSettingRef) style, &out->styleIndices[at]);
			if (status != noErr)
				break;
			ATSGlyphInfoFlags flags = sizeof(UniChar);
			if (index < start + length && layout->text &&
					CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetWhitespace), layout->text[index]))
				flags |= kATSGlyphInfoIsWhiteSpace;
			SInt16 x = glyphCoordinate(position.x);
			out->glyphs->glyphs[at] = (ATSUGlyphInfo) {
				glyph, 0, flags, index, style, (Float32) position.y, (Float32) position.x, x, x
			};
			out->records[at] = (ATSLayoutRecord) { glyph, flags, index * sizeof(UniChar), glyphFixed(position.x) };
			out->advances[at] = glyphFixed(advance.width);
			out->baselines[at] = glyphFixed(position.y);
		}
	}
	out->records[at] = (ATSLayoutRecord) { 0xFFFF, kATSGlyphInfoTerminatorGlyph,
		(start + length) * sizeof(UniChar), glyphFixed(CTLineGetTypographicBounds(line, NULL, NULL, NULL)) };
	out->glyphs->numGlyphs = at;
	out->count = at + 1;
	CFRelease(line);
	return status;
}

static OSStatus overrideGlyphVector(struct OpaqueATSUTextLayout *layout, UniCharArrayOffset start, struct ATSGlyphVector *line)
{
	struct LineControls *controls = lineFind(layout, lineStartOf(layout, start), false);
	struct Attribute *value = controls ? setFind(&controls->attributes, kATSULayoutOperationOverrideTag) : NULL;
	if (!value)
		value = setFind(&layout->controls, kATSULayoutOperationOverrideTag);
	if (!value || value->size != sizeof(ATSULayoutOperationOverrideSpecifier))
		return noErr;
	ATSULayoutOperationOverrideSpecifier info;
	memcpy(&info, value->data, sizeof(info));
	if (!info.overrideUPP || !(info.operationSelector & kATSULayoutOperationPostLayoutAdjustment))
		return noErr;

	ATSULineRef outer = gDirectLine;
	gDirectLine = line;
	ATSULayoutOperationCallbackStatus result = kATSULayoutOperationCallbackStatusContinue;
	OSStatus status = InvokeATSUDirectLayoutOperationOverrideUPP(kATSULayoutOperationPostLayoutAdjustment,
		line, (UInt32) layout->refCon, NULL, &result, info.overrideUPP);
	gDirectLine = outer;
	if (status == noErr) {
		for (ItemCount i = 0; i < line->glyphs->numGlyphs; i++) {
			ATSUGlyphInfo *glyph = &line->glyphs->glyphs[i];
			glyph->glyphID = line->records[i].glyphID;
			glyph->layoutFlags = line->records[i].flags;
			glyph->idealX = (Float32) UNFIXED(line->records[i].realPos);
			glyph->screenX = glyphCoordinate(glyph->idealX + line->devices[i]);
			glyph->deltaY = (Float32) UNFIXED(line->baselines[i]);
			if (line->styleIndices[i] < line->styleCount)
				glyph->style = (ATSUStyle) line->styles[line->styleIndices[i]];
		}
	}
	return status;
}

static void *lineArray(struct ATSGlyphVector *line, ATSUDirectDataSelector selector, ItemCount *count, size_t *stride)
{
	*count = line->count;
	switch (selector) {
	case kATSUDirectDataAdvanceDeltaFixedArray: *stride = sizeof(Fixed); return line->advances;
	case kATSUDirectDataBaselineDeltaFixedArray: *stride = sizeof(Fixed); return line->baselines;
	case kATSUDirectDataDeviceDeltaSInt16Array: *stride = sizeof(SInt16); return line->devices;
	case kATSUDirectDataStyleIndexUInt16Array: *stride = sizeof(UInt16); return line->styleIndices;
	case kATSUDirectDataStyleSettingATSUStyleSettingRefArray:
		*count = line->styleCount;
		*stride = sizeof(ATSUStyleSettingRef);
		return line->styles;
	case kATSUDirectDataLayoutRecordATSLayoutRecordVersion1: *stride = sizeof(ATSLayoutRecord); return line->records;
	default:
		*count = 0;
		*stride = 0;
		return NULL;
	}
}

OSStatus ATSUDirectGetLayoutDataArrayPtrFromLineRef(ATSULineRef iLineRef, ATSUDirectDataSelector iDataSelector,
		Boolean iCreate, void *oLayoutDataArrayPtr[], ItemCount *oLayoutDataCount)
{
	if (!iLineRef || iLineRef != gDirectLine || !oLayoutDataArrayPtr || !oLayoutDataCount)
		return paramErr;
	size_t stride;
	*oLayoutDataArrayPtr = lineArray(iLineRef, iDataSelector, oLayoutDataCount, &stride);
	return stride ? noErr : paramErr;
}

struct DirectCopy {
	struct DirectCopy *next;
	ATSUDirectDataSelector selector;
	void *bytes;
};

static pthread_mutex_t gDirectCopiesLock = PTHREAD_MUTEX_INITIALIZER;
static struct DirectCopy *gDirectCopies;

OSStatus ATSUDirectGetLayoutDataArrayPtrFromTextLayout(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset,
		ATSUDirectDataSelector iDataSelector, void *oLayoutDataArrayPtr[], ItemCount *oLayoutDataCount)
{
	struct OpaqueATSUTextLayout *layout = layoutOf(iTextLayout);
	if (!layout)
		return kATSUInvalidTextLayoutErr;
	if (!oLayoutDataArrayPtr || !oLayoutDataCount)
		return paramErr;
	*oLayoutDataArrayPtr = NULL;
	UniCharArrayOffset start = resolveLineStart(layout, iLineOffset);
	if (start < layout->offset || start > layoutEnd(layout))
		return kATSUInvalidTextRangeErr;
	struct ATSGlyphVector vector = {0};
	OSStatus status = makeGlyphVector(layout, start, lineEndOf(layout, start) - start, &vector);
	if (status == noErr) {
		size_t stride;
		void *array = lineArray(&vector, iDataSelector, oLayoutDataCount, &stride);
		if (!stride) {
			status = paramErr;
		} else if (*oLayoutDataCount) {
			struct DirectCopy *copy = calloc(1, sizeof(*copy));
			size_t bytes = (size_t) *oLayoutDataCount * stride;
			if (copy)
				copy->bytes = malloc(bytes);
			if (!copy || !copy->bytes) {
				free(copy);
				status = memFullErr;
			} else {
				copy->selector = iDataSelector;
				memcpy(copy->bytes, array, bytes);
				pthread_mutex_lock(&gDirectCopiesLock);
				copy->next = gDirectCopies;
				gDirectCopies = copy;
				pthread_mutex_unlock(&gDirectCopiesLock);
				*oLayoutDataArrayPtr = copy->bytes;
			}
		}
	}
	freeGlyphVector(&vector);
	return status;
}

OSStatus ATSUDirectReleaseLayoutDataArrayPtr(ATSULineRef iLineRef, ATSUDirectDataSelector iDataSelector, void *iLayoutDataArrayPtr[])
{
	if (!iLayoutDataArrayPtr || !*iLayoutDataArrayPtr)
		return paramErr;
	if (iLineRef) {
		if (iLineRef != gDirectLine)
			return paramErr;
		ItemCount count;
		size_t stride;
		if (lineArray(iLineRef, iDataSelector, &count, &stride) != *iLayoutDataArrayPtr)
			return paramErr;
	} else {
		pthread_mutex_lock(&gDirectCopiesLock);
		struct DirectCopy **link = &gDirectCopies;
		while (*link && ((*link)->bytes != *iLayoutDataArrayPtr || (*link)->selector != iDataSelector))
			link = &(*link)->next;
		struct DirectCopy *copy = *link;
		if (copy)
			*link = copy->next;
		pthread_mutex_unlock(&gDirectCopiesLock);
		if (!copy)
			return paramErr;
		free(copy->bytes);
		free(copy);
	}
	*iLayoutDataArrayPtr = NULL;
	return noErr;
}

OSStatus ATSUDirectAddStyleSettingRef(ATSULineRef iLineRef, ATSUStyleSettingRef iStyleSettingRef, UInt16 *oStyleIndex)
{
	if (!iLineRef || iLineRef != gDirectLine || !oStyleIndex)
		return paramErr;
	return styleIndex(iLineRef, iStyleSettingRef, oStyleIndex);
}

OSStatus ATSUGetGlyphInfo(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength,
		ByteCount *ioBufferSize, ATSUGlyphInfoArray *oGlyphInfoPtr)
{
	struct OpaqueATSUTextLayout *layout = layoutOf(iTextLayout);
	if (!layout)
		return kATSUInvalidTextLayoutErr;
	if (!ioBufferSize)
		return paramErr;
	struct ATSGlyphVector vector = {0};
	OSStatus status = makeGlyphVector(layout, iLineStart, iLineLength, &vector);
	if (status == noErr)
		status = overrideGlyphVector(layout, iLineStart, &vector);
	if (status == noErr) {
		ByteCount required = (ByteCount) (offsetof(ATSUGlyphInfoArray, glyphs) +
			(size_t) vector.glyphs->numGlyphs * sizeof(ATSUGlyphInfo));
		ByteCount provided = oGlyphInfoPtr ? *ioBufferSize : 0;
		*ioBufferSize = required;
		if (oGlyphInfoPtr) {
			if (provided < required)
				status = kATSUInvalidAttributeSizeErr;
			else
				memcpy(oGlyphInfoPtr, vector.glyphs, required);
		}
	}
	freeGlyphVector(&vector);
	return status;
}

OSStatus ATSUDrawGlyphInfo(ATSUGlyphInfoArray *iGlyphInfoArray, Float32Point iLocation)
{
	if (!iGlyphInfoArray)
		return paramErr;
	if (!layoutOf(iGlyphInfoArray->layout))
		return kATSUInvalidTextLayoutErr;

	CGContextRef context = NULL;
	CGrafPtr port = NULL;
	if (ATSUGetLayoutControl(iGlyphInfoArray->layout, kATSUCGContextTag, sizeof(context), &context, NULL) != noErr || !context) {
		GetPort(&port);
		if (!port || QDBeginCGContext(port, &context) != noErr)
			return kATSUQuickDrawTextErr;
		Rect bounds;
		GetPortBounds(port, &bounds);
		iLocation.y = (Float32) (bounds.bottom - bounds.top) - iLocation.y;
	}
	CGContextSaveGState(context);
	CGContextSetTextMatrix(context, CGAffineTransformIdentity);
	ATSUStyle previous = NULL;
	CTFontRef font = NULL;
	OSStatus status = noErr;
	for (ItemCount i = 0; i < iGlyphInfoArray->numGlyphs; i++) {
		const ATSUGlyphInfo *glyph = &iGlyphInfoArray->glyphs[i];
		if (!font || glyph->style != previous) {
			if (font) CFRelease(font);
			previous = glyph->style;
			font = ATSMakeStyleFont(previous);
			if (!font) {
				status = kATSUInvalidFontErr;
				break;
			}
			CGColorRef color = makeColor(previous);
			if (color) {
				CGContextSetFillColorWithColor(context, color);
				CGColorRelease(color);
			}
		}
		if (glyph->glyphID != 0xFFFF) {
			CGGlyph id = glyph->glyphID;
			CGPoint point = CGPointMake(iLocation.x + glyph->idealX, iLocation.y + glyph->deltaY);
			CTFontDrawGlyphs(font, &id, &point, 1, context);
		}
	}
	if (font) CFRelease(font);
	CGContextRestoreGState(context);
	if (port)
		QDEndCGContext(port, &context);
	return status;
}
