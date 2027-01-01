/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// ATSUI: style objects, text layout objects and what is done with a layout (line breaking, drawing, measuring and
// hit-testing), on top of Core Text. A style is a set of attributes (tag, size and value bytes); a layout is a text buffer
// of the caller (a UniChar array that is not copied), the styles of runs of it, the layout and line controls and the soft
// line breaks. Core Text objects are made when a layout is used and released again. Offsets are those of the text buffer,
// as in ATSUI. Reference: the ATSUI Reference (Carbon).
#include "ATSInternal.h"
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#ifndef __LP64__
#include <QD/QD.h>
#include <QD/ATSUnicodeDrawing.h>
#include <QD/ATSUnicodeGlyphs.h>
#include <QD/ATSUnicodeDirectAccess.h>
#include <QD/ATSUnicodeFlattening.h>
#include <CarbonCore/MacMemory.h>
#include <QD/ATSUnicodeObjects.h>
#endif

#define kStyleMagic 0x41537479u   // 'ASty'
#define kLayoutMagic 0x414C6179u  // 'ALay'

struct Attribute {
	ATSUAttributeTag tag;
	ByteCount size;
	void *data;
};

struct AttributeSet {
	struct Attribute *items;
	size_t count;
};

struct Variation {
	ATSUFontVariationAxis axis;
	Fixed value;
};

struct Feature {
	ATSUFontFeatureType type;
	ATSUFontFeatureSelector selector;
};

struct OpaqueATSUStyle {
	uint32_t magic;
	struct AttributeSet attributes;
	struct Variation *variations;
	size_t variationCount;
	URefCon refCon;
	struct Feature *features;   // those set, in the order of type and selector
	size_t featureCount;
};

struct Run {
	UniCharArrayOffset start;
	UniCharCount length;
	ATSUStyle style;   // not owned: styles are the caller's
};

struct LineControls {
	UniCharArrayOffset lineStart;
	struct AttributeSet attributes;
};

struct OpaqueATSUTextLayout {
	uint32_t magic;
	const UniChar *text;
#ifndef __LP64__
	UniCharArrayHandle textHandle;
	ATSUTab *tabs;
	ItemCount tabCount;
	CTParagraphStyleRef tabStyle;
#endif
	UniCharArrayOffset offset;       // the first character of the layout
	UniCharCount length;
	UniCharCount total;              // the length of the buffer
	struct Run *runs;
	size_t runCount;
	struct AttributeSet controls;
	struct LineControls *lines;
	size_t lineCount;
	UniCharArrayOffset *softBreaks;
	size_t softBreakCount;
	Boolean transientFontMatching;
	URefCon refCon;
	ATSUHighlightMethod highlightMethod;
	ATSURGBAlphaColor background;    // what unhighlighting paints with kRedrawHighlighting
};

// QUIRK: the point size of a style that has none set is 13, which is what the system's application font size is.
// Documented only as the application font's size of the system script. Evidence: black-box observation on Mac OS X 10.14.4
// (x86_64, tier 2): ATSUGetAttribute of kATSUSizeTag of a new style gives 13 with kATSUNotSetErr.
// Test: tests/src/atsui_style.c (quirk_default_size_is_13)
#define kDefaultSize 13.0
#define FIXED(x) ((Fixed) lround((x) * 65536.0))
#define UNFIXED(f) ((double) (f) / 65536.0)

// ---------------------------------------------------------------- attribute sets

static void setFree(struct AttributeSet *s)
{
	for (size_t i = 0; i < s->count; i++)
		free(s->items[i].data);
	free(s->items);
	s->items = NULL;
	s->count = 0;
}

static struct Attribute *setFind(const struct AttributeSet *s, ATSUAttributeTag tag)
{
	for (size_t i = 0; i < s->count; i++)
		if (s->items[i].tag == tag)
			return &s->items[i];
	return NULL;
}

static OSStatus setPut(struct AttributeSet *s, ATSUAttributeTag tag, ByteCount size, const void *value)
{
	struct Attribute *a = setFind(s, tag);
	void *copy = malloc(size ? size : 1);
	if (!copy)
		return memFullErr;
	memcpy(copy, value, size);
	if (a) {
		free(a->data);
	} else {
		struct Attribute *grown = realloc(s->items, (s->count + 1) * sizeof(struct Attribute));
		if (!grown) {
			free(copy);
			return memFullErr;
		}
		s->items = grown;
		a = &s->items[s->count++];
	}
	a->tag = tag;
	a->size = size;
	a->data = copy;
	return noErr;
}

static void setRemove(struct AttributeSet *s, ATSUAttributeTag tag)
{
	for (size_t i = 0; i < s->count; i++)
		if (s->items[i].tag == tag) {
			free(s->items[i].data);
			memmove(&s->items[i], &s->items[i + 1], (s->count - i - 1) * sizeof(struct Attribute));
			s->count--;
			return;
		}
}

static OSStatus setCopy(struct AttributeSet *dst, const struct AttributeSet *src)
{
	for (size_t i = 0; i < src->count; i++) {
		OSStatus status = setPut(dst, src->items[i].tag, src->items[i].size, src->items[i].data);
		if (status != noErr)
			return status;
	}
	return noErr;
}

// ---------------------------------------------------------------- tags and sizes

// The size of the value of a tag that has a size of its own, or 0 when the tag can have any size (custom attributes)
static ByteCount styleTagSize(ATSUAttributeTag tag)
{
	switch (tag) {
		case kATSUQDBoldfaceTag: case kATSUQDItalicTag: case kATSUQDUnderlineTag: case kATSUQDCondensedTag:
		case kATSUQDExtendedTag: case kATSUNoLigatureSplitTag: case kATSUNoCaretAngleTag: case kATSUSuppressCrossKerningTag:
		case kATSUNoOpticalAlignmentTag: case kATSUForceHangingTag: case kATSUNoSpecialJustificationTag:
		case kATSUStyleStrikeThroughTag: case kATSUStyleDropShadowTag:
			return 1;
		case kATSULangRegionTag: case kATSUVerticalCharacterTag: return 2;
		case kATSUFontTag: case kATSUSizeTag: case kATSUImposeWidthTag: case kATSUBeforeWithStreamShiftTag:
		case kATSUAfterWithStreamShiftTag: case kATSUCrossStreamShiftTag: case kATSUTrackingTag:
		case kATSUHangingInhibitFactorTag: case kATSUKerningInhibitFactorTag: case kATSUDecompositionFactorTag:
		case kATSUBaselineClassTag: case kATSUStyleRenderingOptionsTag: case kATSUAscentTag: case kATSUDescentTag:
		case kATSULeadingTag:
			return 4;
		case kATSUColorTag: return 6;
		case kATSURGBAlphaColorTag: return 16;
		default: return 0;
	}
}

static Boolean isStyleTag(ATSUAttributeTag tag)
{
	return (tag >= kATSUQDBoldfaceTag && tag < kATSUMaxStyleTag) || tag > kATSUMaxATSUITagValue;
}

static ByteCount layoutTagSize(ATSUAttributeTag tag)
{
	switch (tag) {
		case kATSULineDirectionTag: return 1;
		case kATSULineLangRegionTag: return 2;
		case kATSULineWidthTag: case kATSULineRotationTag: case kATSULineJustificationFactorTag: case kATSULineFlushFactorTag:
		case kATSULineLayoutOptionsTag: case kATSULineAscentTag: case kATSULineDescentTag: case kATSULineTruncationTag:
			return 4;
		case kATSUCGContextTag: return sizeof(CGContextRef);
		default: return 0;
	}
}

static Boolean isLayoutTag(ATSUAttributeTag tag, Boolean allowContext)
{
	if (tag == kATSUCGContextTag)
		return allowContext;
	return (tag >= kATSULineWidthTag && tag < kATSUMaxLineTag) || tag > kATSUMaxATSUITagValue;
}

// The value of a tag that has not been set: zero, except where the documentation gives another default.
static void defaultValue(ATSUAttributeTag tag, ByteCount size, void *out)
{
	memset(out, 0, size);
	if (tag == kATSUSizeTag && size == 4)
		*(Fixed *) out = FIXED(kDefaultSize);
	else if (tag == kATSULineAscentTag || tag == kATSULineDescentTag)
		*(Fixed *) out = 0x7FFFFFFF;  // kATSUUseLineHeight
	else if (tag == kATSURGBAlphaColorTag && size == 16)
		((float *) out)[3] = 1.0f;
}

static OSStatus checkAttributes(ItemCount count, const ATSUAttributeTag tags[], const ByteCount sizes[], const ATSUAttributeValuePtr values[],
		Boolean (*valid)(ATSUAttributeTag), ByteCount (*expected)(ATSUAttributeTag))
{
	if (count > 0 && (!tags || !sizes || !values))
		return paramErr;
	for (ItemCount i = 0; i < count; i++) {
		if (!valid(tags[i]))
			return kATSUInvalidAttributeTagErr;
		ByteCount want = expected(tags[i]);
		if (sizes[i] == 0 || (want != 0 && sizes[i] != want))
			return kATSUInvalidAttributeSizeErr;
		if (!values[i])
			return kATSUInvalidAttributeValueErr;
	}
	return noErr;
}

static Boolean validStyleTag(ATSUAttributeTag t) { return isStyleTag(t); }
static Boolean validLayoutTag(ATSUAttributeTag t) { return isLayoutTag(t, true); }
static Boolean validLineTag(ATSUAttributeTag t) { return isLayoutTag(t, false); }

// ---------------------------------------------------------------- font features of a style
// QUIRK: how the functions on whole styles treat font features is not what the ATSUI Reference says for all of them:
// ATSUCopyAttributes replaces the destination's features with the source's; ATSUOverwriteAttributes leaves them alone;
// ATSUUnderwriteAttributes replaces them with the source's when the source has any. Features are listed in the order of
// type and selector. Evidence: black-box observation on Mac OS X 10.14.4 (i386, tier 2) with a font made for it.
// Test: tests/src/atsui_font_features.c (quirk_copies_of_features)

static size_t featureFind(const struct OpaqueATSUStyle *s, struct Feature f)
{
	size_t i = 0;
	while (i < s->featureCount && (s->features[i].type != f.type || s->features[i].selector != f.selector))
		i++;
	return i;
}

static void featureRemoveAt(struct OpaqueATSUStyle *s, size_t i)
{
	memmove(&s->features[i], &s->features[i + 1], (s->featureCount - i - 1) * sizeof(struct Feature));
	s->featureCount--;
}

// QUIRK: a setting takes the place of those it rules out: the selector that switches it the other way (selectors pair up,
// an even one and the odd one after it), and every selector of its type when the style's font, at the time of the call,
// takes one of the type at a time. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2).
// Test: tests/src/atsui_font_features.c (quirk_settings_that_replace_others)
static OSStatus featurePut(struct OpaqueATSUStyle *s, struct Feature f)
{
	ATSUFontID font = kATSUInvalidFontID;
	const struct Attribute *a = setFind(&s->attributes, kATSUFontTag);
	if (a && a->size == sizeof(font))
		memcpy(&font, a->data, sizeof(font));
	Boolean exclusive = font && ATSFontFeatureIsExclusive(font, f.type);
	for (size_t i = s->featureCount; i-- > 0;)
		if (s->features[i].type == f.type && (exclusive || (s->features[i].selector | 1) == (f.selector | 1)))
			featureRemoveAt(s, i);
	struct Feature *grown = realloc(s->features, (s->featureCount + 1) * sizeof(struct Feature));
	if (!grown)
		return memFullErr;
	s->features = grown;
	size_t at = 0;
	while (at < s->featureCount && (grown[at].type < f.type || (grown[at].type == f.type && grown[at].selector < f.selector)))
		at++;
	memmove(&grown[at + 1], &grown[at], (s->featureCount - at) * sizeof(struct Feature));
	grown[at] = f;
	s->featureCount++;
	return noErr;
}

// The features of dst become those of src, as they are.
static OSStatus replaceFeatures(struct OpaqueATSUStyle *dst, const struct OpaqueATSUStyle *src)
{
	struct Feature *copy = NULL;
	if (src->featureCount) {
		copy = malloc(src->featureCount * sizeof(struct Feature));
		if (!copy)
			return memFullErr;
		memcpy(copy, src->features, src->featureCount * sizeof(struct Feature));
	}
	free(dst->features);
	dst->features = copy;
	dst->featureCount = src->featureCount;
	return noErr;
}

// ---------------------------------------------------------------- styles

static struct OpaqueATSUStyle *styleOf(ATSUStyle s)
{
	return s && s->magic == kStyleMagic ? s : NULL;
}

OSStatus ATSUCreateStyle(ATSUStyle *oStyle)
{
	if (!oStyle)
		return paramErr;
	struct OpaqueATSUStyle *s = calloc(1, sizeof(*s));
	if (!s)
		return memFullErr;
	s->magic = kStyleMagic;
	*oStyle = s;
	return noErr;
}

static OSStatus copyVariations(struct OpaqueATSUStyle *dst, const struct OpaqueATSUStyle *src)
{
	for (size_t i = 0; i < src->variationCount; i++) {
		size_t k;
		for (k = 0; k < dst->variationCount; k++)
			if (dst->variations[k].axis == src->variations[i].axis)
				break;
		if (k == dst->variationCount) {
			struct Variation *grown = realloc(dst->variations, (k + 1) * sizeof(struct Variation));
			if (!grown)
				return memFullErr;
			dst->variations = grown;
			dst->variationCount++;
		}
		dst->variations[k] = src->variations[i];
	}
	return noErr;
}

OSStatus ATSUCreateAndCopyStyle(ATSUStyle iStyle, ATSUStyle *oStyle)
{
	struct OpaqueATSUStyle *src = styleOf(iStyle);
	if (!oStyle)
		return paramErr;
	if (!src)
		return kATSUInvalidStyleErr;
	ATSUStyle copy;
	OSStatus status = ATSUCreateStyle(&copy);
	if (status == noErr) {
		status = setCopy(&copy->attributes, &src->attributes);
		if (status == noErr)
			status = copyVariations(copy, src);
		if (status == noErr)
			status = replaceFeatures(copy, src);
		if (status != noErr)
			ATSUDisposeStyle(copy);
		else
			*oStyle = copy;
	}
	return status;
}

OSStatus ATSUDisposeStyle(ATSUStyle iStyle)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	setFree(&s->attributes);
	free(s->variations);
	free(s->features);
	s->magic = 0;
	free(s);
	return noErr;
}

OSStatus ATSUClearStyle(ATSUStyle iStyle)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	setFree(&s->attributes);
	free(s->variations);
	s->variations = NULL;
	s->variationCount = 0;
	free(s->features);
	s->features = NULL;
	s->featureCount = 0;
	return noErr;
}

OSStatus ATSUSetAttributes(ATSUStyle iStyle, ItemCount iAttributeCount, const ATSUAttributeTag iTag[], const ByteCount iValueSize[],
		const ATSUAttributeValuePtr iValue[])
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	OSStatus status = checkAttributes(iAttributeCount, iTag, iValueSize, iValue, validStyleTag, styleTagSize);
	for (ItemCount i = 0; status == noErr && i < iAttributeCount; i++)
		status = setPut(&s->attributes, iTag[i], iValueSize[i], iValue[i]);
	return status;
}

static OSStatus getFromSet(const struct AttributeSet *primary, const struct AttributeSet *fallback, ATSUAttributeTag tag,
		ByteCount expectedSize, ByteCount (*sizeOf)(ATSUAttributeTag), ATSUAttributeValuePtr out, ByteCount *actual)
{
	const struct Attribute *a = setFind(primary, tag);
	if (!a && fallback)
		a = setFind(fallback, tag);
	ByteCount size = a ? a->size : sizeOf(tag);
	if (!a && size == 0)
		size = expectedSize;
	if (actual)
		*actual = size;
	if (out && expectedSize > 0) {
		ByteCount n = size < expectedSize ? size : expectedSize;
		if (a)
			memcpy(out, a->data, n);
		else
			defaultValue(tag, n, out);
	}
	return a ? noErr : kATSUNotSetErr;
}

// An attribute that is not set gives its default value and kATSUNotSetErr.
OSStatus ATSUGetAttribute(ATSUStyle iStyle, ATSUAttributeTag iTag, ByteCount iExpectedValueSize, ATSUAttributeValuePtr oValue,
		ByteCount *oActualValueSize)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (!isStyleTag(iTag))
		return kATSUInvalidAttributeTagErr;
	return getFromSet(&s->attributes, NULL, iTag, iExpectedValueSize, styleTagSize, oValue, oActualValueSize);
}

OSStatus ATSUClearAttributes(ATSUStyle iStyle, ItemCount iTagCount, const ATSUAttributeTag iTag[])
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (iTagCount == kATSUClearAll) {
		setFree(&s->attributes);
		return noErr;
	}
	if (iTagCount > 0 && !iTag)
		return paramErr;
	for (ItemCount i = 0; i < iTagCount; i++)
		if (!isStyleTag(iTag[i]))
			return kATSUInvalidAttributeTagErr;
	for (ItemCount i = 0; i < iTagCount; i++)
		setRemove(&s->attributes, iTag[i]);
	return noErr;
}

OSStatus ATSUGetAllAttributes(ATSUStyle iStyle, ATSUAttributeInfo oAttributeInfoArray[], ItemCount iTagValuePairArraySize,
		ItemCount *oTagValuePairCount)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (oTagValuePairCount)
		*oTagValuePairCount = (ItemCount) s->attributes.count;
	for (size_t i = 0; oAttributeInfoArray && i < iTagValuePairArraySize && i < s->attributes.count; i++) {
		oAttributeInfoArray[i].fTag = s->attributes.items[i].tag;
		oAttributeInfoArray[i].fValueSize = s->attributes.items[i].size;
	}
	return noErr;
}

// Copies all attributes of the source: the destination ends up with those of the source only.
OSStatus ATSUCopyAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle)
{
	struct OpaqueATSUStyle *src = styleOf(iSourceStyle), *dst = styleOf(iDestinationStyle);
	if (!src || !dst)
		return kATSUInvalidStyleErr;
	if (src == dst)
		return noErr;
	ATSUClearStyle(dst);
	OSStatus status = setCopy(&dst->attributes, &src->attributes);
	if (status == noErr)
		status = replaceFeatures(dst, src);
	return status == noErr ? copyVariations(dst, src) : status;
}

// The source's set attributes replace those of the destination; the destination's other attributes stay.
OSStatus ATSUOverwriteAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle)
{
	struct OpaqueATSUStyle *src = styleOf(iSourceStyle), *dst = styleOf(iDestinationStyle);
	if (!src || !dst)
		return kATSUInvalidStyleErr;
	OSStatus status = setCopy(&dst->attributes, &src->attributes);
	return status == noErr ? copyVariations(dst, src) : status;
}

// Only what the destination has not set is taken from the source.
OSStatus ATSUUnderwriteAttributes(ATSUStyle iSourceStyle, ATSUStyle iDestinationStyle)
{
	struct OpaqueATSUStyle *src = styleOf(iSourceStyle), *dst = styleOf(iDestinationStyle);
	if (!src || !dst)
		return kATSUInvalidStyleErr;
	if (src->featureCount) {
		OSStatus status = replaceFeatures(dst, src);
		if (status != noErr)
			return status;
	}
	for (size_t i = 0; i < src->attributes.count; i++)
		if (!setFind(&dst->attributes, src->attributes.items[i].tag)) {
			OSStatus status = setPut(&dst->attributes, src->attributes.items[i].tag, src->attributes.items[i].size, src->attributes.items[i].data);
			if (status != noErr)
				return status;
		}
	for (size_t i = 0; i < src->variationCount; i++) {
		Boolean has = false;
		for (size_t k = 0; k < dst->variationCount; k++)
			has = has || dst->variations[k].axis == src->variations[i].axis;
		if (!has) {
			struct OpaqueATSUStyle one = {kStyleMagic, {NULL, 0}, &src->variations[i], 1, 0, NULL, 0};
			OSStatus status = copyVariations(dst, &one);
			if (status != noErr)
				return status;
		}
	}
	return noErr;
}

// Whether every setting of b is one of a: attributes, font variations and font features alike
static Boolean styleContains(const struct OpaqueATSUStyle *a, const struct OpaqueATSUStyle *b)
{
	for (size_t i = 0; i < b->attributes.count; i++) {
		const struct Attribute *wanted = &b->attributes.items[i], *other = setFind(&a->attributes, wanted->tag);
		if (!other || other->size != wanted->size || memcmp(other->data, wanted->data, other->size) != 0)
			return false;
	}
	for (size_t i = 0; i < b->variationCount; i++) {
		Boolean found = false;
		for (size_t k = 0; k < a->variationCount; k++)
			found = found || (a->variations[k].axis == b->variations[i].axis && a->variations[k].value == b->variations[i].value);
		if (!found)
			return false;
	}
	for (size_t i = 0; i < b->featureCount; i++)
		if (featureFind(a, b->features[i]) == a->featureCount)
			return false;
	return true;
}

OSStatus ATSUCompareStyles(ATSUStyle iFirstStyle, ATSUStyle iSecondStyle, ATSUStyleComparison *oComparison)
{
	struct OpaqueATSUStyle *a = styleOf(iFirstStyle), *b = styleOf(iSecondStyle);
	if (!a || !b)
		return kATSUInvalidStyleErr;
	if (!oComparison)
		return paramErr;
	Boolean first = styleContains(a, b), second = styleContains(b, a);
	*oComparison = first && second ? kATSUStyleEquals : (first ? kATSUStyleContains : (second ? kATSUStyleContainedBy : kATSUStyleUnequal));
	return noErr;
}

// ---------------------------------------------------------------- font variations of a style

OSStatus ATSUSetVariations(ATSUStyle iStyle, ItemCount iVariationCount, const ATSUFontVariationAxis iAxes[], const ATSUFontVariationValue iValue[])
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (iVariationCount > 0 && (!iAxes || !iValue))
		return paramErr;
	for (ItemCount i = 0; i < iVariationCount; i++) {
		struct Variation v = {iAxes[i], iValue[i]};
		struct OpaqueATSUStyle one = {kStyleMagic, {NULL, 0}, &v, 1, 0, NULL, 0};
		OSStatus status = copyVariations(s, &one);
		if (status != noErr)
			return status;
	}
	return noErr;
}

OSStatus ATSUClearFontVariations(ATSUStyle iStyle, ItemCount iAxisCount, const ATSUFontVariationAxis iAxes[])
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (iAxisCount > 0 && !iAxes)
		return paramErr;
	for (ItemCount i = 0; i < iAxisCount; i++)
		for (size_t k = 0; k < s->variationCount; k++)
			if (s->variations[k].axis == iAxes[i]) {
				memmove(&s->variations[k], &s->variations[k + 1], (s->variationCount - k - 1) * sizeof(struct Variation));
				s->variationCount--;
				break;
			}
	return noErr;
}

OSStatus ATSUGetAllFontVariations(ATSUStyle iStyle, ItemCount iVariationCount, ATSUFontVariationAxis oVariationAxes[],
		ATSUFontVariationValue oVariationValues[], ItemCount *oActualVariationCount)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (oActualVariationCount)
		*oActualVariationCount = (ItemCount) s->variationCount;
	for (size_t i = 0; i < iVariationCount && i < s->variationCount; i++) {
		if (oVariationAxes)
			oVariationAxes[i] = s->variations[i].axis;
		if (oVariationValues)
			oVariationValues[i] = s->variations[i].value;
	}
	return noErr;
}

// A value that was not set gives the font's default for the axis and kATSUNotSetErr.
OSStatus ATSUGetFontVariationValue(ATSUStyle iStyle, ATSUFontVariationAxis iFontVariationAxis, ATSUFontVariationValue *oFontVariationValue)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (!oFontVariationValue)
		return paramErr;
	for (size_t i = 0; i < s->variationCount; i++)
		if (s->variations[i].axis == iFontVariationAxis) {
			*oFontVariationValue = s->variations[i].value;
			return noErr;
		}
	*oFontVariationValue = 0;
	ATSUFontID font = kATSUInvalidFontID;
	const struct Attribute *f = setFind(&s->attributes, kATSUFontTag);
	if (f && f->size == sizeof(font))
		memcpy(&font, f->data, sizeof(font));
	ItemCount count = 0;
	if (font && ATSUCountFontVariations(font, &count) == noErr)
		for (ItemCount i = 0; i < count; i++) {
			ATSUFontVariationAxis axis;
			ATSUFontVariationValue min, max, def;
			if (ATSUGetIndFontVariation(font, i, &axis, &min, &max, &def) == noErr && axis == iFontVariationAxis)
				*oFontVariationValue = def;
		}
	return kATSUNotSetErr;
}

// ---------------------------------------------------------------- the font features a style has set
// QUIRK: these five give paramErr for a NULL style, for an index past the last feature and for a call of
// ATSUSetFontFeatures with no features. Not documented. Evidence: black-box observation on Mac OS X 10.14.4 (tier 2).
// Test: tests/src/atsui_font_features.c (quirk_param_errors)

static OSStatus checkStyle(struct OpaqueATSUStyle **s, ATSUStyle style)
{
	if (!style)
		return paramErr;
	*s = styleOf(style);
	return *s ? noErr : kATSUInvalidStyleErr;
}

OSStatus ATSUSetFontFeatures(ATSUStyle iStyle, ItemCount iFeatureCount, const ATSUFontFeatureType iType[],
		const ATSUFontFeatureSelector iSelector[])
{
	struct OpaqueATSUStyle *s;
	OSStatus status = checkStyle(&s, iStyle);
	if (status != noErr)
		return status;
	if (iFeatureCount == 0 || !iType || !iSelector)
		return paramErr;
	for (ItemCount i = 0; status == noErr && i < iFeatureCount; i++)
		status = featurePut(s, (struct Feature) {iType[i], iSelector[i]});
	return status;
}

OSStatus ATSUGetFontFeature(ATSUStyle iStyle, ItemCount iFeatureIndex, ATSUFontFeatureType *oFeatureType,
		ATSUFontFeatureSelector *oFeatureSelector)
{
	struct OpaqueATSUStyle *s;
	OSStatus status = checkStyle(&s, iStyle);
	if (status != noErr)
		return status;
	if (iFeatureIndex >= s->featureCount)
		return paramErr;
	if (oFeatureType)
		*oFeatureType = s->features[iFeatureIndex].type;
	if (oFeatureSelector)
		*oFeatureSelector = s->features[iFeatureIndex].selector;
	return noErr;
}

OSStatus ATSUGetAllFontFeatures(ATSUStyle iStyle, ItemCount iMaximumFeatureCount, ATSUFontFeatureType oFeatureType[],
		ATSUFontFeatureSelector oFeatureSelector[], ItemCount *oActualFeatureCount)
{
	struct OpaqueATSUStyle *s;
	OSStatus status = checkStyle(&s, iStyle);
	if (status != noErr)
		return status;
	for (size_t i = 0; i < s->featureCount && i < iMaximumFeatureCount; i++) {
		if (oFeatureType)
			oFeatureType[i] = s->features[i].type;
		if (oFeatureSelector)
			oFeatureSelector[i] = s->features[i].selector;
	}
	if (oActualFeatureCount)
		*oActualFeatureCount = (ItemCount) s->featureCount;
	return noErr;
}

// Clearing what is not set is no error. kATSUClearAll clears every feature.
OSStatus ATSUClearFontFeatures(ATSUStyle iStyle, ItemCount iFeatureCount, const ATSUFontFeatureType iType[],
		const ATSUFontFeatureSelector iSelector[])
{
	struct OpaqueATSUStyle *s;
	OSStatus status = checkStyle(&s, iStyle);
	if (status != noErr)
		return status;
	if (iFeatureCount == kATSUClearAll) {
		s->featureCount = 0;
		return noErr;
	}
	if (iFeatureCount > 0 && (!iType || !iSelector))
		return paramErr;
	for (ItemCount i = 0; i < iFeatureCount; i++) {
		size_t at = featureFind(s, (struct Feature) {iType[i], iSelector[i]});
		if (at < s->featureCount)
			featureRemoveAt(s, at);
	}
	return noErr;
}

// ---------------------------------------------------------------- text layout objects

static struct OpaqueATSUTextLayout *layoutOf(ATSUTextLayout l)
{
	if (!l || l->magic != kLayoutMagic)
		return NULL;
#ifndef __LP64__
	if (l->textHandle)
		l->text = *l->textHandle;
#endif
	return l;
}

static UniCharArrayOffset layoutEnd(const struct OpaqueATSUTextLayout *l)
{
	return l->offset + l->length;
}

OSStatus ATSUCreateTextLayout(ATSUTextLayout *oTextLayout)
{
	if (!oTextLayout)
		return paramErr;
	struct OpaqueATSUTextLayout *l = calloc(1, sizeof(*l));
	if (!l)
		return memFullErr;
	l->magic = kLayoutMagic;
	*oTextLayout = l;
	return noErr;
}

// Runs the style objects of the call cover consecutive stretches of the text from iTextOffset on.
OSStatus ATSUCreateTextLayoutWithTextPtr(ConstUniCharArrayPtr iText, UniCharArrayOffset iTextOffset, UniCharCount iTextLength,
		UniCharCount iTextTotalLength, ItemCount iNumberOfRuns, const UniCharCount iRunLengths[], ATSUStyle iStyles[],
		ATSUTextLayout *oTextLayout)
{
	if (!oTextLayout)
		return paramErr;
	*oTextLayout = NULL;
	if (iTextLength == kATSUToTextEnd)
		iTextLength = iTextTotalLength - iTextOffset;
	if (iTextOffset > iTextTotalLength || iTextLength > iTextTotalLength - iTextOffset)
		return kATSUInvalidTextRangeErr;
	if (iNumberOfRuns > 0 && (!iRunLengths || !iStyles))
		return paramErr;
	for (ItemCount i = 0; i < iNumberOfRuns; i++)
		if (!styleOf(iStyles[i]))
			return kATSUInvalidStyleErr;
	ATSUTextLayout l;
	OSStatus status = ATSUCreateTextLayout(&l);
	if (status != noErr)
		return status;
	l->text = iText;
	l->offset = iTextOffset;
	l->length = iTextLength;
	l->total = iTextTotalLength;
	UniCharArrayOffset at = iTextOffset;
	for (ItemCount i = 0; status == noErr && i < iNumberOfRuns; i++) {
		UniCharCount n = iRunLengths[i] == kATSUToTextEnd ? layoutEnd(l) - at : iRunLengths[i];
		if (n > layoutEnd(l) - at) {
			status = kATSUInvalidTextRangeErr;
			break;
		}
		status = ATSUSetRunStyle(l, iStyles[i], at, n);
		at += n;
	}
	if (status != noErr) {
		ATSUDisposeTextLayout(l);
		return status;
	}
	*oTextLayout = l;
	return noErr;
}

OSStatus ATSUCreateAndCopyTextLayout(ATSUTextLayout iTextLayout, ATSUTextLayout *oTextLayout)
{
	struct OpaqueATSUTextLayout *src = layoutOf(iTextLayout);
	if (!oTextLayout)
		return paramErr;
	if (!src)
		return kATSUInvalidTextLayoutErr;
	ATSUTextLayout l;
	OSStatus status = ATSUCreateTextLayout(&l);
	if (status != noErr)
		return status;
	l->text = src->text;
#ifndef __LP64__
	l->textHandle = src->textHandle;
#endif
	l->offset = src->offset;
	l->length = src->length;
	l->total = src->total;
	l->transientFontMatching = src->transientFontMatching;
	status = setCopy(&l->controls, &src->controls);
#ifndef __LP64__
	if (status == noErr && src->tabCount)
		status = ATSUSetTabArray(l, src->tabs, src->tabCount);
#endif
	if (status == noErr && src->runCount) {
		l->runs = malloc(src->runCount * sizeof(struct Run));
		if (!l->runs)
			status = memFullErr;
		else {
			memcpy(l->runs, src->runs, src->runCount * sizeof(struct Run));
			l->runCount = src->runCount;
		}
	}
	if (status == noErr && src->softBreakCount) {
		l->softBreaks = malloc(src->softBreakCount * sizeof(UniCharArrayOffset));
		if (!l->softBreaks)
			status = memFullErr;
		else {
			memcpy(l->softBreaks, src->softBreaks, src->softBreakCount * sizeof(UniCharArrayOffset));
			l->softBreakCount = src->softBreakCount;
		}
	}
	for (size_t i = 0; status == noErr && i < src->lineCount; i++) {
		struct LineControls *grown = realloc(l->lines, (l->lineCount + 1) * sizeof(struct LineControls));
		if (!grown) {
			status = memFullErr;
			break;
		}
		l->lines = grown;
		l->lines[l->lineCount] = (struct LineControls) {src->lines[i].lineStart, {NULL, 0}};
		l->lineCount++;
		status = setCopy(&l->lines[l->lineCount - 1].attributes, &src->lines[i].attributes);
	}
	if (status != noErr) {
		ATSUDisposeTextLayout(l);
		return status;
	}
	*oTextLayout = l;
	return noErr;
}

OSStatus ATSUDisposeTextLayout(ATSUTextLayout iTextLayout)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	free(l->runs);
	setFree(&l->controls);
	for (size_t i = 0; i < l->lineCount; i++)
		setFree(&l->lines[i].attributes);
	free(l->lines);
	free(l->softBreaks);
#ifndef __LP64__
	free(l->tabs);
	if (l->tabStyle)
		CFRelease(l->tabStyle);
#endif
	l->magic = 0;
	free(l);
	return noErr;
}

// The existing styles stay for as much of the text as is still there; the soft line breaks outside it go.
OSStatus ATSUSetTextPointerLocation(ATSUTextLayout iTextLayout, ConstUniCharArrayPtr iText, UniCharArrayOffset iTextOffset,
		UniCharCount iTextLength, UniCharCount iTextTotalLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iTextLength == kATSUToTextEnd)
		iTextLength = iTextTotalLength - iTextOffset;
	if (iTextOffset > iTextTotalLength || iTextLength > iTextTotalLength - iTextOffset)
		return kATSUInvalidTextRangeErr;
	l->text = iText;
#ifndef __LP64__
	l->textHandle = NULL;
#endif
	l->offset = iTextOffset;
	l->length = iTextLength;
	l->total = iTextTotalLength;
	size_t kept = 0;
	for (size_t i = 0; i < l->runCount; i++) {
		struct Run r = l->runs[i];
		if (r.start >= layoutEnd(l) || r.start + r.length <= l->offset)
			continue;
		if (r.start < l->offset) { r.length -= l->offset - r.start; r.start = l->offset; }
		if (r.start + r.length > layoutEnd(l)) r.length = layoutEnd(l) - r.start;
		l->runs[kept++] = r;
	}
	l->runCount = kept;
	kept = 0;
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (l->softBreaks[i] > l->offset && l->softBreaks[i] < layoutEnd(l))
			l->softBreaks[kept++] = l->softBreaks[i];
	l->softBreakCount = kept;
	return noErr;
}

// The text is always in memory of the caller's (a pointer), never in a handle.
OSStatus ATSUGetTextLocation(ATSUTextLayout iTextLayout, void **oText, Boolean *oTextIsStoredInHandle, UniCharArrayOffset *oOffset,
		UniCharCount *oTextLength, UniCharCount *oTextTotalLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (oText) *oText = (void *) l->text;
	if (oTextIsStoredInHandle) *oTextIsStoredInHandle = false;
	if (oOffset) *oOffset = l->offset;
	if (oTextLength) *oTextLength = l->length;
	if (oTextTotalLength) *oTextTotalLength = l->total;
	return noErr;
}

// Text was inserted into the buffer: the layout grows, the new text has the style of the character before it (of the first
// character when it is inserted at the start), and what lay behind the insertion moves.
static const struct Run *runAt(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset offset);

OSStatus ATSUTextInserted(ATSUTextLayout iTextLayout, UniCharArrayOffset iInsertionLocation, UniCharCount iInsertionLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iInsertionLocation < l->offset || iInsertionLocation > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	// the run that grows: the one of the character before the insertion, or of the first character at the start
	UniCharArrayOffset probe = iInsertionLocation > l->offset ? iInsertionLocation - 1 : iInsertionLocation;
	const struct Run *grows = runAt(l, probe);
	l->length += iInsertionLength;
	l->total += iInsertionLength;
	for (size_t i = 0; i < l->runCount; i++) {
		struct Run *r = &l->runs[i];
		if (r == grows)
			r->length += iInsertionLength;
		else if (r->start >= iInsertionLocation)
			r->start += iInsertionLength;
	}
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (l->softBreaks[i] > iInsertionLocation)
			l->softBreaks[i] += iInsertionLength;
	for (size_t i = 0; i < l->lineCount; i++)
		if (l->lines[i].lineStart > iInsertionLocation)
			l->lines[i].lineStart += iInsertionLength;
	return noErr;
}

OSStatus ATSUTextDeleted(ATSUTextLayout iTextLayout, UniCharArrayOffset iDeletionLocation, UniCharCount iDeletionLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iDeletionLength == kATSUToTextEnd)
		iDeletionLength = layoutEnd(l) - iDeletionLocation;
	if (iDeletionLocation < l->offset || iDeletionLocation > layoutEnd(l) || iDeletionLength > layoutEnd(l) - iDeletionLocation)
		return kATSUInvalidTextRangeErr;
	UniCharArrayOffset delEnd = iDeletionLocation + iDeletionLength;
	l->length -= iDeletionLength;
	l->total -= iDeletionLength;
	size_t kept = 0;
	for (size_t i = 0; i < l->runCount; i++) {
		struct Run r = l->runs[i];
		UniCharArrayOffset end = r.start + r.length;
		UniCharArrayOffset newStart = r.start >= delEnd ? r.start - iDeletionLength : (r.start > iDeletionLocation ? iDeletionLocation : r.start);
		UniCharArrayOffset newEnd = end >= delEnd ? end - iDeletionLength : (end > iDeletionLocation ? iDeletionLocation : end);
		if (newEnd > newStart) {
			r.start = newStart;
			r.length = newEnd - newStart;
			l->runs[kept++] = r;
		}
	}
	l->runCount = kept;
	kept = 0;
	for (size_t i = 0; i < l->softBreakCount; i++) {
		UniCharArrayOffset b = l->softBreaks[i];
		if (b > iDeletionLocation && b < delEnd)
			continue;
		if (b >= delEnd)
			b -= iDeletionLength;
		if (b > l->offset && b < layoutEnd(l))
			l->softBreaks[kept++] = b;
	}
	l->softBreakCount = kept;
	for (size_t i = 0; i < l->lineCount; i++)
		if (l->lines[i].lineStart >= delEnd)
			l->lines[i].lineStart -= iDeletionLength;
	return noErr;
}

// The text of the layout is somewhere else in memory now, with the same offsets and length.
OSStatus ATSUTextMoved(ATSUTextLayout iTextLayout, ConstUniCharArrayPtr iNewLocation)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	l->text = iNewLocation;
	return noErr;
}

// ---------------------------------------------------------------- runs

// The style objects of the runs are referred to, not copied. Assigning a style to part of the text splits the runs there.
OSStatus ATSUSetRunStyle(ATSUTextLayout iTextLayout, ATSUStyle iStyle, UniCharArrayOffset iRunStart, UniCharCount iRunLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!styleOf(iStyle))
		return kATSUInvalidStyleErr;
	if (iRunStart == kATSUFromTextBeginning)
		iRunStart = l->offset;
	if (iRunLength == kATSUToTextEnd)
		iRunLength = layoutEnd(l) - iRunStart;
	if (iRunStart < l->offset || iRunStart > layoutEnd(l) || iRunLength > layoutEnd(l) - iRunStart)
		return kATSUInvalidTextRangeErr;
	UniCharArrayOffset end = iRunStart + iRunLength;
	struct Run *out = malloc((l->runCount + 2) * sizeof(struct Run));
	if (!out)
		return memFullErr;
	size_t n = 0;
	Boolean placed = false;
	for (size_t i = 0; i < l->runCount; i++) {
		struct Run r = l->runs[i];
		UniCharArrayOffset rEnd = r.start + r.length;
		if (rEnd <= iRunStart || r.start >= end) {
			if (r.start >= end && !placed && iRunLength) { out[n++] = (struct Run) {iRunStart, iRunLength, iStyle}; placed = true; }
			out[n++] = r;
			continue;
		}
		if (r.start < iRunStart)
			out[n++] = (struct Run) {r.start, iRunStart - r.start, r.style};
		if (!placed && iRunLength) { out[n++] = (struct Run) {iRunStart, iRunLength, iStyle}; placed = true; }
		if (rEnd > end)
			out[n++] = (struct Run) {end, rEnd - end, r.style};
	}
	if (!placed && iRunLength)
		out[n++] = (struct Run) {iRunStart, iRunLength, iStyle};
	free(l->runs);
	l->runs = out;
	l->runCount = n;
	return noErr;
}

static const struct Run *runAt(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset offset)
{
	for (size_t i = 0; i < l->runCount; i++)
		if (offset >= l->runs[i].start && offset < l->runs[i].start + l->runs[i].length)
			return &l->runs[i];
	return NULL;
}

OSStatus ATSUGetRunStyle(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, ATSUStyle *oStyle, UniCharArrayOffset *oRunStart,
		UniCharCount *oRunLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iOffset == kATSUFromTextBeginning)
		iOffset = l->offset;
	if (iOffset < l->offset || iOffset > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	if (l->runCount == 0)
		return kATSUNoStyleRunsAssignedErr;
	const struct Run *r = runAt(l, iOffset == layoutEnd(l) && iOffset > l->offset ? iOffset - 1 : iOffset);
	if (!r)
		return kATSUNoStyleRunsAssignedErr;
	if (oStyle) *oStyle = r->style;
	if (oRunStart) *oRunStart = r->start;
	if (oRunLength) *oRunLength = r->length;
	return noErr;
}

// ---------------------------------------------------------------- layout and line controls

OSStatus ATSUSetLayoutControls(ATSUTextLayout iTextLayout, ItemCount iAttributeCount, const ATSUAttributeTag iTag[],
		const ByteCount iValueSize[], const ATSUAttributeValuePtr iValue[])
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	OSStatus status = checkAttributes(iAttributeCount, iTag, iValueSize, iValue, validLayoutTag, layoutTagSize);
	for (ItemCount i = 0; status == noErr && i < iAttributeCount; i++)
		status = setPut(&l->controls, iTag[i], iValueSize[i], iValue[i]);
	return status;
}

OSStatus ATSUGetLayoutControl(ATSUTextLayout iTextLayout, ATSUAttributeTag iTag, ByteCount iExpectedValueSize,
		ATSUAttributeValuePtr oValue, ByteCount *oActualValueSize)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!isLayoutTag(iTag, true))
		return kATSUInvalidAttributeTagErr;
	return getFromSet(&l->controls, NULL, iTag, iExpectedValueSize, layoutTagSize, oValue, oActualValueSize);
}

OSStatus ATSUCopyLayoutControls(ATSUTextLayout iSourceTextLayout, ATSUTextLayout iDestTextLayout)
{
	struct OpaqueATSUTextLayout *src = layoutOf(iSourceTextLayout), *dst = layoutOf(iDestTextLayout);
	if (!src || !dst)
		return kATSUInvalidTextLayoutErr;
	if (src == dst)
		return noErr;
	setFree(&dst->controls);
	return setCopy(&dst->controls, &src->controls);
}

static struct LineControls *lineFind(struct OpaqueATSUTextLayout *l, UniCharArrayOffset start, Boolean create)
{
	for (size_t i = 0; i < l->lineCount; i++)
		if (l->lines[i].lineStart == start)
			return &l->lines[i];
	if (!create)
		return NULL;
	struct LineControls *grown = realloc(l->lines, (l->lineCount + 1) * sizeof(struct LineControls));
	if (!grown)
		return NULL;
	l->lines = grown;
	l->lines[l->lineCount] = (struct LineControls) {start, {NULL, 0}};
	return &l->lines[l->lineCount++];
}

static UniCharArrayOffset resolveLineStart(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset start)
{
	return start == kATSUFromTextBeginning ? l->offset : start;
}

OSStatus ATSUSetLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ItemCount iAttributeCount,
		const ATSUAttributeTag iTag[], const ByteCount iValueSize[], const ATSUAttributeValuePtr iValue[])
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	iLineStart = resolveLineStart(l, iLineStart);
	if (iLineStart < l->offset || iLineStart > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	OSStatus status = checkAttributes(iAttributeCount, iTag, iValueSize, iValue, validLineTag, layoutTagSize);
	if (status != noErr)
		return status;
	struct LineControls *line = lineFind(l, iLineStart, true);
	if (!line)
		return memFullErr;
	for (ItemCount i = 0; status == noErr && i < iAttributeCount; i++)
		status = setPut(&line->attributes, iTag[i], iValueSize[i], iValue[i]);
	return status;
}

// The control of a line that has none of its own is the one of the layout; either not set gives the default and
// kATSUNotSetErr.
OSStatus ATSUGetLineControl(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUAttributeTag iTag,
		ByteCount iExpectedValueSize, ATSUAttributeValuePtr oValue, ByteCount *oActualValueSize)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	iLineStart = resolveLineStart(l, iLineStart);
	if (iLineStart < l->offset || iLineStart > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	if (!isLayoutTag(iTag, false))
		return kATSUInvalidAttributeTagErr;
	static const struct AttributeSet none = {NULL, 0};
	struct LineControls *line = lineFind(l, iLineStart, false);
	return getFromSet(line ? &line->attributes : &none, &l->controls, iTag, iExpectedValueSize, layoutTagSize, oValue, oActualValueSize);
}

OSStatus ATSUCopyLineControls(ATSUTextLayout iSourceTextLayout, UniCharArrayOffset iSourceLineStart, ATSUTextLayout iDestTextLayout,
		UniCharArrayOffset iDestLineStart)
{
	struct OpaqueATSUTextLayout *src = layoutOf(iSourceTextLayout), *dst = layoutOf(iDestTextLayout);
	if (!src || !dst)
		return kATSUInvalidTextLayoutErr;
	iSourceLineStart = resolveLineStart(src, iSourceLineStart);
	iDestLineStart = resolveLineStart(dst, iDestLineStart);
	if (iSourceLineStart < src->offset || iSourceLineStart > layoutEnd(src) || iDestLineStart < dst->offset || iDestLineStart > layoutEnd(dst))
		return kATSUInvalidTextRangeErr;
	struct LineControls *from = lineFind(src, iSourceLineStart, false);
	struct LineControls *to = lineFind(dst, iDestLineStart, true);
	if (!to)
		return memFullErr;
	setFree(&to->attributes);
	return from ? setCopy(&to->attributes, &from->attributes) : noErr;
}

// Core Text always replaces the fonts of characters that a font does not have, so the matching is always on; the flag is
// only kept for the caller.
OSStatus ATSUSetTransientFontMatching(ATSUTextLayout iTextLayout, Boolean iTransientFontMatching)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	l->transientFontMatching = iTransientFontMatching;
	return noErr;
}

// ---------------------------------------------------------------- from layout to Core Text

static Fixed controlRaw(struct OpaqueATSUTextLayout *l, UniCharArrayOffset lineStart, ATSUAttributeTag tag, Fixed fallback)
{
	Fixed v = 0;
	ByteCount size = 0;
	if (ATSUGetLineControl(l, lineStart, tag, sizeof(v), &v, &size) == noErr && size == sizeof(v))
		return v;
	return fallback;
}

static double controlFixed(struct OpaqueATSUTextLayout *l, UniCharArrayOffset lineStart, ATSUAttributeTag tag, double fallback)
{
	return UNFIXED(controlRaw(l, lineStart, tag, FIXED(fallback)));
}

// A Fract (1.0 is 0x40000000), as a number from 0 to 1
static double controlFract(struct OpaqueATSUTextLayout *l, UniCharArrayOffset lineStart, ATSUAttributeTag tag)
{
	double f = (double) controlRaw(l, lineStart, tag, 0) / 1073741824.0;
	return f < 0 ? 0 : (f > 1 ? 1 : f);
}

// The fonts that ATSUSetFontFallbacks() gave the process for characters that the font of a style does not have.
static pthread_mutex_t gFallbackLock = PTHREAD_MUTEX_INITIALIZER;
static ATSUFontFallbackMethod gFallbackMethod = kATSUDefaultFontFallbacks;
static ATSUFontID *gFallbackFonts;
static ItemCount gFallbackCount;

OSStatus ATSUSetFontFallbacks(ItemCount iFontFallbacksCount, const ATSUFontID iFontIDs[], ATSUFontFallbackMethod iFontFallbackMethod)
{
	if (iFontFallbackMethod > kATSUSequentialFallbacksExclusive || (iFontFallbacksCount && !iFontIDs))
		return paramErr;
	for (ItemCount i = 0; i < iFontFallbacksCount; i++)
		if (!ATSFontIDIsActive(iFontIDs[i]))
			return kATSUInvalidFontErr;
	ATSUFontID *fonts = NULL;
	if (iFontFallbacksCount) {
		fonts = calloc(iFontFallbacksCount, sizeof(*fonts));
		if (!fonts)
			return memFullErr;
		memcpy(fonts, iFontIDs, iFontFallbacksCount * sizeof(*fonts));
	}
	pthread_mutex_lock(&gFallbackLock);
	ATSUFontID *old = gFallbackFonts;
	gFallbackFonts = fonts;
	gFallbackCount = iFontFallbacksCount;
	gFallbackMethod = iFontFallbackMethod;
	pthread_mutex_unlock(&gFallbackLock);
	free(old);
	return noErr;
}

OSStatus ATSUGetFontFallbacks(ItemCount iMaxFontFallbacksCount, ATSUFontID oFontIDs[], ATSUFontFallbackMethod *oFontFallbackMethod,
		ItemCount *oActualFallbacksCount)
{
	pthread_mutex_lock(&gFallbackLock);
	if (oFontIDs)
		for (ItemCount i = 0; i < gFallbackCount && i < iMaxFontFallbacksCount; i++)
			oFontIDs[i] = gFallbackFonts[i];
	if (oFontFallbackMethod)
		*oFontFallbackMethod = gFallbackMethod;
	if (oActualFallbacksCount)
		*oActualFallbacksCount = gFallbackCount;
	pthread_mutex_unlock(&gFallbackLock);
	return noErr;
}

struct OpaqueATSUFontFallbacks {
	struct OpaqueATSUFontFallbacks *next;
	ATSUFontID *fonts;
	ItemCount count;
	ATSUFontFallbackMethod method;
};

#ifndef __LP64__
static ATSUFontFallbacks gFallbackObjects;

static ATSUFontFallbacks *findFallbackObject(ATSUFontFallbacks fallback)
{
	ATSUFontFallbacks *link = &gFallbackObjects;
	while (*link && *link != fallback)
		link = &(*link)->next;
	return link;
}

OSStatus ATSUCreateFontFallbacks(ATSUFontFallbacks *oFontFallback)
{
	if (!oFontFallback)
		return paramErr;
	ATSUFontFallbacks fallback = calloc(1, sizeof(*fallback));
	if (!fallback)
		return memFullErr;
	pthread_mutex_lock(&gFallbackLock);
	fallback->next = gFallbackObjects;
	gFallbackObjects = fallback;
	pthread_mutex_unlock(&gFallbackLock);
	*oFontFallback = fallback;
	return noErr;
}

OSStatus ATSUDisposeFontFallbacks(ATSUFontFallbacks iFontFallbacks)
{
	pthread_mutex_lock(&gFallbackLock);
	ATSUFontFallbacks *link = findFallbackObject(iFontFallbacks);
	ATSUFontFallbacks fallback = *link;
	if (fallback)
		*link = fallback->next;
	pthread_mutex_unlock(&gFallbackLock);
	if (!fallback)
		return paramErr;
	free(fallback->fonts);
	free(fallback);
	return noErr;
}

OSStatus ATSUSetObjFontFallbacks(ATSUFontFallbacks iFontFallbacks, ItemCount iFontFallbacksCount,
		const ATSUFontID iFonts[], ATSUFontFallbackMethod iFontFallbackMethod)
{
	if (iFontFallbackMethod > kATSUSequentialFallbacksExclusive || (iFontFallbacksCount && !iFonts))
		return paramErr;
	for (ItemCount i = 0; i < iFontFallbacksCount; i++)
		if (!ATSFontIDIsActive(iFonts[i]))
			return kATSUInvalidFontErr;
	ATSUFontID *fonts = NULL;
	if (iFontFallbacksCount) {
		fonts = calloc(iFontFallbacksCount, sizeof(*fonts));
		if (!fonts)
			return memFullErr;
		memcpy(fonts, iFonts, (size_t) iFontFallbacksCount * sizeof(*fonts));
	}

	pthread_mutex_lock(&gFallbackLock);
	ATSUFontFallbacks fallback = *findFallbackObject(iFontFallbacks);
	if (fallback) {
		ATSUFontID *previous = fallback->fonts;
		fallback->fonts = fonts;
		fallback->count = iFontFallbacksCount;
		fallback->method = iFontFallbackMethod;
		fonts = previous;
	}
	pthread_mutex_unlock(&gFallbackLock);
	free(fonts);
	return fallback ? noErr : paramErr;
}

OSStatus ATSUGetObjFontFallbacks(ATSUFontFallbacks iFontFallbacks, ItemCount iMaxFontFallbacksCount,
		ATSUFontID oFonts[], ATSUFontFallbackMethod *oFontFallbackMethod, ItemCount *oActualFallbacksCount)
{
	pthread_mutex_lock(&gFallbackLock);
	ATSUFontFallbacks fallback = *findFallbackObject(iFontFallbacks);
	if (fallback) {
		ItemCount count = iMaxFontFallbacksCount < fallback->count ? iMaxFontFallbacksCount : fallback->count;
		if (oFonts && count)
			memcpy(oFonts, fallback->fonts, (size_t) count * sizeof(*oFonts));
		if (oFontFallbackMethod)
			*oFontFallbackMethod = fallback->method;
		if (oActualFallbacksCount)
			*oActualFallbacksCount = fallback->count;
	}
	pthread_mutex_unlock(&gFallbackLock);
	return fallback ? noErr : paramErr;
}
#endif

// Font attributes with the fallback fonts as the cascade list, which Core Text tries before the fonts of the system. NULL
// when the method does not use the list. Core Text then goes on with the fonts of the system, and there is no last-resort
// font, so with the last-resort and the exclusive method a character can still be drawn in a font of the system.
static CTFontDescriptorRef copyFallbackAttributes(struct OpaqueATSUFontFallbacks *object)
{
	CFMutableArrayRef list = NULL;
	pthread_mutex_lock(&gFallbackLock);
	ATSUFontID *fonts = gFallbackFonts;
	ItemCount count = gFallbackCount;
	ATSUFontFallbackMethod method = gFallbackMethod;
#ifndef __LP64__
	ATSUFontFallbacks fallback = *findFallbackObject(object);
	if (fallback) {
		fonts = fallback->fonts;
		count = fallback->count;
		method = fallback->method;
	}
#endif
	if (method == kATSUSequentialFallbacksPreferred || method == kATSUSequentialFallbacksExclusive)
		list = count ? CFArrayCreateMutable(kCFAllocatorDefault, 0, &kCFTypeArrayCallBacks) : NULL;
	if (list)
		for (ItemCount i = 0; i < count; i++) {
			CTFontDescriptorRef d = ATSFontCopyDescriptorFromID(fonts[i]);
			if (d) {
				CFArrayAppendValue(list, d);
				CFRelease(d);
			}
		}
	pthread_mutex_unlock(&gFallbackLock);
	if (!list)
		return NULL;
	CTFontDescriptorRef result = NULL;
	if (CFArrayGetCount(list)) {
		const void *key = kCTFontCascadeListAttribute, *value = list;
		CFDictionaryRef attributes = CFDictionaryCreate(kCFAllocatorDefault, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
				&kCFTypeDictionaryValueCallBacks);
		if (attributes) {
			result = CTFontDescriptorCreateWithAttributes(attributes);
			CFRelease(attributes);
		}
	}
	CFRelease(list);
	return result;
}

// Whether the method lets a font replace the one of a style: the last-resort method allows none, the exclusive one only
// those of the list.
static Boolean fallbackAllowed(ATSUFontID font)
{
	pthread_mutex_lock(&gFallbackLock);
	Boolean allowed = gFallbackMethod == kATSUDefaultFontFallbacks || gFallbackMethod == kATSUSequentialFallbacksPreferred;
	if (gFallbackMethod == kATSUSequentialFallbacksExclusive)
		for (ItemCount i = 0; i < gFallbackCount && !allowed; i++)
			allowed = gFallbackFonts[i] == font;
	pthread_mutex_unlock(&gFallbackLock);
	return allowed;
}

// The style's features as a descriptor for the font, or NULL.
// QUIRK: the features of a style change the layout only for a font with a 'morx' or 'mort' table, though an OpenType
// font lists features too. Not documented. Evidence: black-box observation of line widths on Mac OS X 10.14.4 (i386,
// tier 2) with fonts made for it. Test: tests/src/atsui_font_features.c (quirk_opentype_font_ignores_features)
static CTFontDescriptorRef copyFeatureSettings(CTFontRef font, ATSUStyle style)
{
	if (!font || !style || style->featureCount == 0)
		return NULL;
	CFDataRef table = CTFontCopyTable(font, kCTFontTableMorx, kCTFontTableOptionNoOptions);
	if (!table)
		table = CTFontCopyTable(font, kCTFontTableMort, kCTFontTableOptionNoOptions);
	if (!table)
		return NULL;
	CFRelease(table);

	CFMutableArrayRef settings = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (size_t i = 0; i < style->featureCount; i++) {
		int type = style->features[i].type, selector = style->features[i].selector;
		const void *keys[2] = { kCTFontFeatureTypeIdentifierKey, kCTFontFeatureSelectorIdentifierKey };
		const void *values[2] = { CFNumberCreate(NULL, kCFNumberIntType, &type),
				CFNumberCreate(NULL, kCFNumberIntType, &selector) };
		CFDictionaryRef setting = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
				&kCFTypeDictionaryValueCallBacks);
		CFArrayAppendValue(settings, setting);
		CFRelease(setting);
		CFRelease(values[0]);
		CFRelease(values[1]);
	}
	const void *key = kCTFontFeatureSettingsAttribute, *value = settings;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
	CTFontDescriptorRef result = CTFontDescriptorCreateWithAttributes(attributes);
	CFRelease(attributes);
	CFRelease(settings);
	return result;
}

Boolean ATSStyleIsValid(ATSUStyle style)
{
	return styleOf(style) != NULL;
}

static CTFontRef styleFont(ATSUStyle style, struct OpaqueATSUFontFallbacks *fallback)
{
	ATSUFontID id = kATSUInvalidFontID;
	Fixed size = FIXED(kDefaultSize);
	Boolean bold = false, italic = false;
	if (style) {
		ByteCount n = 0;
		ATSUGetAttribute(style, kATSUFontTag, sizeof(id), &id, &n);
		if (ATSUGetAttribute(style, kATSUSizeTag, sizeof(size), &size, &n) == noErr && size <= 0)
			size = FIXED(kDefaultSize);
		ATSUGetAttribute(style, kATSUQDBoldfaceTag, sizeof(bold), &bold, &n);
		ATSUGetAttribute(style, kATSUQDItalicTag, sizeof(italic), &italic, &n);
	}
	CGFloat points = (CGFloat) UNFIXED(size);
	CTFontDescriptorRef d = id ? ATSFontCopyDescriptorFromID(id) : NULL;
	CTFontRef font = d ? CTFontCreateWithFontDescriptor(d, points, NULL) : CTFontCreateUIFontForLanguage(kCTFontUIFontUser, points, NULL);
	if (d) CFRelease(d);
	if (!font)
		font = CTFontCreateWithName(CFSTR("Helvetica"), points, NULL);
	CTFontSymbolicTraits traits = (bold ? kCTFontBoldTrait : 0) | (italic ? kCTFontItalicTrait : 0);
	if (font && traits) {
		CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, points, NULL, traits, traits);
		if (styled) {
			CFRelease(font);
			font = styled;
		}
	}
	CTFontDescriptorRef fallbacks = font ? copyFallbackAttributes(fallback) : NULL;
	if (fallbacks) {
		CTFontRef cascaded = CTFontCreateCopyWithAttributes(font, points, NULL, fallbacks);
		if (cascaded) {
			CFRelease(font);
			font = cascaded;
		}
		CFRelease(fallbacks);
	}
	CTFontDescriptorRef features = copyFeatureSettings(font, style);
	if (features) {
		CTFontRef featured = CTFontCreateCopyWithAttributes(font, points, NULL, features);
		if (featured) {
			CFRelease(font);
			font = featured;
		}
		CFRelease(features);
	}
	return font;
}

CTFontRef ATSMakeStyleFont(ATSUStyle style)
{
	return styleFont(style, NULL);
}

static CGColorRef makeColor(ATSUStyle style)
{
	CGFloat c[4] = {0, 0, 0, 1};
	if (style) {
		float rgba[4];
		unsigned short rgb[3];
		ByteCount n = 0;
		if (ATSUGetAttribute(style, kATSURGBAlphaColorTag, sizeof(rgba), rgba, &n) == noErr && n == sizeof(rgba)) {
			for (int i = 0; i < 4; i++) c[i] = rgba[i];
		} else if (ATSUGetAttribute(style, kATSUColorTag, sizeof(rgb), rgb, &n) == noErr && n == sizeof(rgb)) {
			for (int i = 0; i < 3; i++) c[i] = rgb[i] / 65535.0;
		}
	}
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGColorRef color = CGColorCreate(space, c);
	CGColorSpaceRelease(space);
	return color;
}

// The attributed string of [start, start + length) of the layout, with the style of each run applied.
static CFAttributedStringRef makeAttributedString(struct OpaqueATSUTextLayout *l, UniCharArrayOffset start, UniCharCount length)
{
	CFStringRef text = CFStringCreateWithCharacters(kCFAllocatorDefault, l->text ? l->text + start : (const UniChar *) "", l->text ? (CFIndex) length : 0);
	if (!text)
		return NULL;
	CFMutableAttributedStringRef s = CFAttributedStringCreateMutable(kCFAllocatorDefault, 0);
	CFAttributedStringReplaceString(s, CFRangeMake(0, 0), text);
	CFRelease(text);
#ifndef __LP64__
	if (l->tabStyle && CFAttributedStringGetLength(s))
		CFAttributedStringSetAttribute(s, CFRangeMake(0, CFAttributedStringGetLength(s)),
			kCTParagraphStyleAttributeName, l->tabStyle);
#endif
	struct OpaqueATSUFontFallbacks *fallback = NULL;
#ifndef __LP64__
	const struct Attribute *attribute = setFind(&l->controls, kATSULineFontFallbacksTag);
	if (attribute && attribute->size == sizeof(fallback))
		memcpy(&fallback, attribute->data, sizeof(fallback));
#endif
	UniCharArrayOffset at = start, end = start + length;
	while (at < end) {
		const struct Run *r = runAt(l, at);
		UniCharArrayOffset next = end;
		if (r && r->start + r->length < next)
			next = r->start + r->length;
		if (!r)
			for (size_t i = 0; i < l->runCount; i++)
				if (l->runs[i].start > at && l->runs[i].start < next)
					next = l->runs[i].start;
		ATSUStyle style = r ? r->style : NULL;
		CTFontRef font = styleFont(style, fallback);
		CGColorRef color = makeColor(style);
		Boolean underline = false;
		ByteCount n = 0;
		if (style)
			ATSUGetAttribute(style, kATSUQDUnderlineTag, sizeof(underline), &underline, &n);
		CFRange range = CFRangeMake((CFIndex) (at - start), (CFIndex) (next - at));
		if (font) CFAttributedStringSetAttribute(s, range, kCTFontAttributeName, font);
		if (color) CFAttributedStringSetAttribute(s, range, kCTForegroundColorAttributeName, color);
		if (underline) {
			SInt32 single = 1; // kCTUnderlineStyleSingle
			CFNumberRef number = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &single);
			CFAttributedStringSetAttribute(s, range, kCTUnderlineStyleAttributeName, number);
			CFRelease(number);
		}
		if (font) CFRelease(font);
		if (color) CGColorRelease(color);
		at = next;
	}
	return s;
}

// A line of text for [start, start + length): Core Text's line, justified when the line's controls say so.
static CTLineRef makeLine(struct OpaqueATSUTextLayout *l, UniCharArrayOffset start, UniCharCount length, UniCharArrayOffset lineStart)
{
	CFAttributedStringRef s = makeAttributedString(l, start, length);
	if (!s)
		return NULL;
	CTLineRef line = CTLineCreateWithAttributedString(s);
	CFRelease(s);
	double justification = controlFract(l, lineStart, kATSULineJustificationFactorTag);
	double width = controlFixed(l, lineStart, kATSULineWidthTag, 0);
	if (line && justification > 0 && width > 0) {
		CTLineRef justified = CTLineCreateJustifiedLine(line, (CGFloat) justification, width);
		if (justified) {
			CFRelease(line);
			line = justified;
		}
	}
	return line;
}

static void resolveRange(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset *start, UniCharCount *length)
{
	if (*start == kATSUFromTextBeginning)
		*start = l->offset;
	if (*length == kATSUToTextEnd)
		*length = *start <= layoutEnd(l) ? layoutEnd(l) - *start : 0;
}

static Boolean rangeValid(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset start, UniCharCount length)
{
	return start >= l->offset && start <= layoutEnd(l) && length <= layoutEnd(l) - start;
}

// The start of the line that offset is in: the closest soft line break before it, or the start of the layout.
static UniCharArrayOffset lineStartOf(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset offset)
{
	UniCharArrayOffset start = l->offset;
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (l->softBreaks[i] <= offset && l->softBreaks[i] > start)
			start = l->softBreaks[i];
	return start;
}

static UniCharArrayOffset lineEndOf(const struct OpaqueATSUTextLayout *l, UniCharArrayOffset lineStart)
{
	UniCharArrayOffset end = layoutEnd(l);
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (l->softBreaks[i] > lineStart && l->softBreaks[i] < end)
			end = l->softBreaks[i];
	return end;
}

// ---------------------------------------------------------------- line breaking

static Boolean isTerminator(UniChar c)
{
	return c == 0x0A || c == 0x0D || c == 0x85 || c == 0x2028 || c == 0x2029;
}

OSStatus ATSUSetSoftLineBreak(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineBreak)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iLineBreak <= l->offset || iLineBreak >= layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	size_t at = 0;
	while (at < l->softBreakCount && l->softBreaks[at] < iLineBreak)
		at++;
	if (at < l->softBreakCount && l->softBreaks[at] == iLineBreak)
		return noErr;
	UniCharArrayOffset *grown = realloc(l->softBreaks, (l->softBreakCount + 1) * sizeof(UniCharArrayOffset));
	if (!grown)
		return memFullErr;
	l->softBreaks = grown;
	memmove(&grown[at + 1], &grown[at], (l->softBreakCount - at) * sizeof(UniCharArrayOffset));
	grown[at] = iLineBreak;
	l->softBreakCount++;
	return noErr;
}

OSStatus ATSUGetSoftLineBreaks(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength,
		ItemCount iMaximumBreaks, UniCharArrayOffset oBreaks[], ItemCount *oBreakCount)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iRangeStart, &iRangeLength);
	if (!rangeValid(l, iRangeStart, iRangeLength))
		return kATSUInvalidTextRangeErr;
	ItemCount count = 0;
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (l->softBreaks[i] > iRangeStart && l->softBreaks[i] < iRangeStart + iRangeLength) {
			if (oBreaks && count < iMaximumBreaks)
				oBreaks[count] = l->softBreaks[i];
			count++;
		}
	if (oBreakCount)
		*oBreakCount = count;
	return noErr;
}

OSStatus ATSUClearSoftLineBreaks(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iRangeStart, &iRangeLength);
	if (!rangeValid(l, iRangeStart, iRangeLength))
		return kATSUInvalidTextRangeErr;
	size_t kept = 0;
	for (size_t i = 0; i < l->softBreakCount; i++)
		if (!(l->softBreaks[i] > iRangeStart && l->softBreaks[i] < iRangeStart + iRangeLength))
			l->softBreaks[kept++] = l->softBreaks[i];
	l->softBreakCount = kept;
	return noErr;
}

// Where the line that starts at iLineStart ends when it is iLineWidth wide: at the last character that fits, at the start of
// the word that does not, or where a soft line break or a paragraph or line separator ends it. A break in a word, which is
// the last resort, is reported by kATSULineBreakInWord (the break is then valid as well). The line is at least one
// character long.
OSStatus ATSUBreakLine(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUTextMeasurement iLineWidth,
		Boolean iUseAsSoftLineBreak, UniCharArrayOffset *oLineBreak)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!oLineBreak)
		return paramErr;
	if (iLineStart == kATSUFromTextBeginning)
		iLineStart = l->offset;
	if (iLineStart < l->offset || iLineStart > layoutEnd(l) || !l->text)
		return kATSUInvalidTextRangeErr;
	if (iLineStart == layoutEnd(l)) {
		*oLineBreak = iLineStart;
		return noErr;
	}
	double width = iLineWidth == kATSUUseLineControlWidth ? controlFixed(l, iLineStart, kATSULineWidthTag, 0) : UNFIXED(iLineWidth);
	UniCharArrayOffset limit = lineEndOf(l, iLineStart);
	for (UniCharArrayOffset i = iLineStart; i < limit; i++)
		if (isTerminator(l->text[i])) {
			limit = i + 1;
			if (l->text[i] == 0x0D && limit < layoutEnd(l) && l->text[limit] == 0x0A)
				limit++;
			break;
		}
	CFAttributedStringRef s = makeAttributedString(l, iLineStart, limit - iLineStart);
	CTTypesetterRef ts = s ? CTTypesetterCreateWithAttributedString(s) : NULL;
	if (s)
		CFRelease(s);
	if (!ts)
		return memFullErr;
	CFIndex count = CTTypesetterSuggestLineBreak(ts, 0, width);
	CFRelease(ts);
	if (count < 1)
		count = 1;
	UniCharArrayOffset lineBreak = iLineStart + (UniCharArrayOffset) count;
	if (lineBreak > limit)
		lineBreak = limit;
	OSStatus result = noErr;
	if (lineBreak < limit && lineBreak > iLineStart) {
		CFCharacterSetRef white = CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline);
		Boolean before = CFCharacterSetIsCharacterMember(white, l->text[lineBreak - 1]);
		Boolean after = CFCharacterSetIsCharacterMember(white, l->text[lineBreak]);
		if (!before && !after)
			result = kATSULineBreakInWord;
	}
	*oLineBreak = lineBreak;
	if (iUseAsSoftLineBreak && lineBreak > l->offset && lineBreak < layoutEnd(l)) {
		OSStatus status = ATSUSetSoftLineBreak(l, lineBreak);
		if (status != noErr)
			return status;
	}
	return result;
}

// ---------------------------------------------------------------- measuring

static Boolean basePoint(ATSUTextMeasurement *x, ATSUTextMeasurement *y)
{
	if (*x == (ATSUTextMeasurement) kATSUUseGrafPortPenLoc || *y == (ATSUTextMeasurement) kATSUUseGrafPortPenLoc) {
#ifndef __LP64__
		Point pen;
		GetPen(&pen);
		if (*x == (ATSUTextMeasurement) kATSUUseGrafPortPenLoc) *x = FIXED(pen.h);
		if (*y == (ATSUTextMeasurement) kATSUUseGrafPortPenLoc) *y = FIXED(pen.v);
#else
		return false;
#endif
	}
	return true;
}

OSStatus ATSUGetUnjustifiedBounds(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength,
		ATSUTextMeasurement *oTextBefore, ATSUTextMeasurement *oTextAfter, ATSUTextMeasurement *oAscent, ATSUTextMeasurement *oDescent)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iLineStart, &iLineLength);
	if (!rangeValid(l, iLineStart, iLineLength))
		return kATSUInvalidTextRangeErr;
	CTLineRef line = makeLine(l, iLineStart, iLineLength, lineStartOf(l, iLineStart));
	if (!line)
		return memFullErr;
	CGFloat ascent, descent, leading;
	double width = CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
	CFRelease(line);
	if (oTextBefore) *oTextBefore = 0;
	if (oTextAfter) *oTextAfter = FIXED(width);
	if (oAscent) *oAscent = FIXED(ascent);
	if (oDescent) *oDescent = FIXED(descent);
	return noErr;
}

// The image bounds of a line are those of the ink of its glyphs, in the whole pixels that contain it, placed at the location
// with y down.
OSStatus ATSUMeasureTextImage(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset, UniCharCount iLineLength,
		ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY, Rect *oTextImageRect)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!oTextImageRect)
		return paramErr;
	resolveRange(l, &iLineOffset, &iLineLength);
	if (!rangeValid(l, iLineOffset, iLineLength))
		return kATSUInvalidTextRangeErr;
	if (!basePoint(&iLocationX, &iLocationY))
		return paramErr;
	CTLineRef line = makeLine(l, iLineOffset, iLineLength, lineStartOf(l, iLineOffset));
	if (!line)
		return memFullErr;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef scratch = CGBitmapContextCreate(NULL, 1, 1, 8, 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CGRect ink = CTLineGetImageBounds(line, scratch);
	if (scratch)
		CGContextRelease(scratch);
	CFRelease(line);
	double x = UNFIXED(iLocationX), y = UNFIXED(iLocationY);
	oTextImageRect->left = (short) floor(x + ink.origin.x);
	oTextImageRect->right = (short) ceil(x + ink.origin.x + ink.size.width);
	oTextImageRect->top = (short) floor(y - (ink.origin.y + ink.size.height));
	oTextImageRect->bottom = (short) ceil(y - ink.origin.y);
	return noErr;
}

// The trapezoid of the glyphs of the range: the typographic box of the range, which is a rectangle for text that has no
// slant or rotation. The bounds are relative to the line origin at the base point.
OSStatus ATSUGetGlyphBounds(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX, ATSUTextMeasurement iTextBasePointY,
		UniCharArrayOffset iBoundsCharStart, UniCharCount iBoundsCharLength, UInt16 iTypeOfBounds, ItemCount iMaxNumberOfBounds,
		ATSTrapezoid oGlyphBounds[], ItemCount *oActualNumberOfBounds)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iBoundsCharStart, &iBoundsCharLength);
	if (!rangeValid(l, iBoundsCharStart, iBoundsCharLength))
		return kATSUInvalidTextRangeErr;
	if (!basePoint(&iTextBasePointX, &iTextBasePointY))
		return paramErr;
	UniCharArrayOffset lineStart = lineStartOf(l, iBoundsCharStart), lineEnd = lineEndOf(l, lineStart);
	if (iBoundsCharStart + iBoundsCharLength > lineEnd)
		iBoundsCharLength = lineEnd - iBoundsCharStart;
	CTLineRef line = makeLine(l, lineStart, lineEnd - lineStart, lineStart);
	if (!line)
		return memFullErr;
	CGFloat ascent, descent, leading;
	CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
	double x0 = CTLineGetOffsetForStringIndex(line, (CFIndex) (iBoundsCharStart - lineStart), NULL);
	double x1 = CTLineGetOffsetForStringIndex(line, (CFIndex) (iBoundsCharStart + iBoundsCharLength - lineStart), NULL);
	if (x1 < x0) { double t = x0; x0 = x1; x1 = t; }
	CFRelease(line);
	if (oActualNumberOfBounds)
		*oActualNumberOfBounds = 1;
	if (oGlyphBounds && iMaxNumberOfBounds >= 1) {
		// added as fixed-point numbers, so that the box agrees with the caret and with the ascent and descent of the line
		const Fixed left = iTextBasePointX + FIXED(x0), right = iTextBasePointX + FIXED(x1);
		const Fixed top = iTextBasePointY - FIXED(ascent), bottom = iTextBasePointY + FIXED(descent);
		oGlyphBounds[0].upperLeft = (FixedPoint) {left, top};
		oGlyphBounds[0].upperRight = (FixedPoint) {right, top};
		oGlyphBounds[0].lowerRight = (FixedPoint) {right, bottom};
		oGlyphBounds[0].lowerLeft = (FixedPoint) {left, bottom};
	}
	return noErr;
}

// The caret of an offset: a vertical line from the top of the line (above the baseline by the ascent) to the bottom (the
// descent below the baseline), relative to the origin of the line. fX and fY are where the caret starts, fDeltaX and
// fDeltaY where it ends. The caret is split when the offset is a boundary between two directions of text.
OSStatus ATSUOffsetToPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, Boolean iIsLeading, ATSUCaret *oMainCaret,
		ATSUCaret *oSecondCaret, Boolean *oCaretIsSplit)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iOffset == kATSUFromTextBeginning)
		iOffset = l->offset;
	if (iOffset < l->offset || iOffset > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	UniCharArrayOffset lineStart = lineStartOf(l, iOffset == layoutEnd(l) && iOffset > l->offset ? iOffset - 1 : iOffset);
	UniCharArrayOffset lineEnd = lineEndOf(l, lineStart);
	CTLineRef line = makeLine(l, lineStart, lineEnd - lineStart, lineStart);
	if (!line)
		return memFullErr;
	CGFloat ascent, descent, leading;
	CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
	CGFloat secondary = 0;
	CGFloat primary = CTLineGetOffsetForStringIndex(line, (CFIndex) (iOffset - lineStart), &secondary);
	CFRelease(line);
	Boolean split = fabs((double) (primary - secondary)) > 0.001;
	ATSUCaret main = {FIXED(primary), FIXED(-ascent), FIXED(primary), FIXED(descent)};
	ATSUCaret other = split ? (ATSUCaret) {FIXED(secondary), FIXED(-ascent), FIXED(secondary), FIXED(descent)} : main;
	if (oMainCaret) *oMainCaret = main;
	if (oSecondCaret) *oSecondCaret = other;
	if (oCaretIsSplit) *oCaretIsSplit = split;
	return noErr;
}

// The offset of the glyph edge that is closest to the position (relative to the line's origin): ioPrimaryOffset gives the
// line the position is in, by its start, on return it has the offset of the nearest edge.
OSStatus ATSUPositionToOffset(ATSUTextLayout iTextLayout, ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY,
		UniCharArrayOffset *ioPrimaryOffset, Boolean *oIsLeading, UniCharArrayOffset *oSecondaryOffset)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!ioPrimaryOffset)
		return paramErr;
	ATSUTextMeasurement y = iLocationY;
	if (!basePoint(&iLocationX, &y))
		return paramErr;
	UniCharArrayOffset offset = *ioPrimaryOffset == kATSUFromTextBeginning ? l->offset : *ioPrimaryOffset;
	if (offset < l->offset || offset > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	UniCharArrayOffset lineStart = lineStartOf(l, offset), lineEnd = lineEndOf(l, lineStart);
	CTLineRef line = makeLine(l, lineStart, lineEnd - lineStart, lineStart);
	if (!line)
		return memFullErr;
	CFIndex length = (CFIndex) (lineEnd - lineStart);
	CFIndex index = CTLineGetStringIndexForPosition(line, CGPointMake((CGFloat) UNFIXED(iLocationX), 0));
	if (index < 0)
		index = 0;
	if (index > length)
		index = length;
	// The edge that is nearest: the leading edge of the character under the position or the trailing one (the leading edge of
	// the next).
	Boolean leading = true;
	if (index < length) {
		double x = UNFIXED(iLocationX);
		double here = CTLineGetOffsetForStringIndex(line, index, NULL), next = CTLineGetOffsetForStringIndex(line, index + 1, NULL);
		if (fabs(x - next) < fabs(x - here)) {
			index++;
			leading = false;
		}
	} else {
		leading = false;
	}
	CFRelease(line);
	*ioPrimaryOffset = lineStart + (UniCharArrayOffset) index;
	if (oIsLeading) *oIsLeading = leading;
	if (oSecondaryOffset) *oSecondaryOffset = *ioPrimaryOffset;
	return noErr;
}

// ---------------------------------------------------------------- drawing

OSStatus ATSUDrawText(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineOffset, UniCharCount iLineLength,
		ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iLineOffset, &iLineLength);
	if (!rangeValid(l, iLineOffset, iLineLength))
		return kATSUInvalidTextRangeErr;
	if (!basePoint(&iLocationX, &iLocationY))
		return paramErr;
	CGContextRef context = NULL;
	ByteCount size = 0;
	Boolean explicitContext = ATSUGetLayoutControl(l, kATSUCGContextTag, sizeof(context), &context, &size) == noErr && context != NULL;
	double x = UNFIXED(iLocationX), y = UNFIXED(iLocationY);
#ifndef __LP64__
	CGrafPtr port = NULL;
	Rect bounds = {0, 0, 0, 0};
	if (!explicitContext) {
		GetPort(&port);
		if (!port)
			return paramErr;
		if (QDBeginCGContext(port, &context) != noErr)
			return kATSUQuickDrawTextErr;
		GetPortBounds(port, &bounds);
		// the context has y up from the bottom of the port; the text's y is a local coordinate down from its top
		y = (double) (bounds.bottom - bounds.top) - y;
	}
#else
	if (!explicitContext)
		return paramErr; // there are no ports in 64-bit code: a Quartz context has to be set as a layout control
#endif
	CTLineRef line = makeLine(l, iLineOffset, iLineLength, lineStartOf(l, iLineOffset));
	if (!line) {
#ifndef __LP64__
		if (!explicitContext)
			QDEndCGContext(port, &context);
#endif
		return memFullErr;
	}
	double flush = controlFract(l, lineStartOf(l, iLineOffset), kATSULineFlushFactorTag);
	double lineWidth = controlFixed(l, lineStartOf(l, iLineOffset), kATSULineWidthTag, 0);
	if (flush > 0 && lineWidth > 0)
		x += CTLineGetPenOffsetForFlush(line, (CGFloat) flush, lineWidth);
	CGContextSaveGState(context);
	CGContextSetTextMatrix(context, CGAffineTransformIdentity);
	CGContextSetTextPosition(context, (CGFloat) x, (CGFloat) y);
	CTLineDraw(line, context);
	CGContextRestoreGState(context);
	CFRelease(line);
#ifndef __LP64__
	if (!explicitContext)
		QDEndCGContext(port, &context);
#endif
	return noErr;
}

// ---------------------------------------------------------------- object state

OSStatus ATSUSetStyleRefCon(ATSUStyle iStyle, URefCon iRefCon)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	s->refCon = iRefCon;
	return noErr;
}

OSStatus ATSUGetStyleRefCon(ATSUStyle iStyle, URefCon *oRefCon)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (!oRefCon)
		return paramErr;
	*oRefCon = s->refCon;
	return noErr;
}

OSStatus ATSUStyleIsEmpty(ATSUStyle iStyle, Boolean *oIsClear)
{
	struct OpaqueATSUStyle *s = styleOf(iStyle);
	if (!s)
		return kATSUInvalidStyleErr;
	if (!oIsClear)
		return paramErr;
	*oIsClear = s->attributes.count == 0 && s->variationCount == 0 && s->featureCount == 0;
	return noErr;
}

OSStatus ATSUSetTextLayoutRefCon(ATSUTextLayout iTextLayout, URefCon iRefCon)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	l->refCon = iRefCon;
	return noErr;
}

OSStatus ATSUGetTextLayoutRefCon(ATSUTextLayout iTextLayout, URefCon *oRefCon)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!oRefCon)
		return paramErr;
	*oRefCon = l->refCon;
	return noErr;
}

OSStatus ATSUGetTransientFontMatching(ATSUTextLayout iTextLayout, Boolean *oTransientFontMatching)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!oTransientFontMatching)
		return paramErr;
	*oTransientFontMatching = l->transientFontMatching;
	return noErr;
}

// Nothing is cached: Core Text objects are made for each use.
OSStatus ATSUClearLayoutCache(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart)
{
	return layoutOf(iTextLayout) ? noErr : kATSUInvalidTextLayoutErr;
}

static OSStatus clearControls(struct AttributeSet *set, ItemCount count, const ATSUAttributeTag tags[], Boolean layout)
{
	if (count == kATSUClearAll || (count == 0 && !tags)) {
		setFree(set);
		return noErr;
	}
	if (count > 0 && !tags)
		return paramErr;
	for (ItemCount i = 0; i < count; i++)
		if (!isLayoutTag(tags[i], layout))
			return kATSUInvalidAttributeTagErr;
	for (ItemCount i = 0; i < count; i++)
		setRemove(set, tags[i]);
	return noErr;
}

OSStatus ATSUClearLayoutControls(ATSUTextLayout iTextLayout, ItemCount iTagCount, const ATSUAttributeTag iTag[])
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	return clearControls(&l->controls, iTagCount, iTag, true);
}

OSStatus ATSUClearLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ItemCount iTagCount,
		const ATSUAttributeTag iTag[])
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	iLineStart = resolveLineStart(l, iLineStart);
	if (iLineStart < l->offset || iLineStart > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	struct LineControls *line = lineFind(l, iLineStart, false);
	static struct AttributeSet none = {NULL, 0};
	return clearControls(line ? &line->attributes : &none, iTagCount, iTag, false);
}

static void describeSet(const struct AttributeSet *set, ATSUAttributeInfo info[], ItemCount size, ItemCount *count)
{
	if (count)
		*count = (ItemCount) set->count;
	for (size_t i = 0; info && i < size && i < set->count; i++) {
		info[i].fTag = set->items[i].tag;
		info[i].fValueSize = set->items[i].size;
	}
}

OSStatus ATSUGetAllLayoutControls(ATSUTextLayout iTextLayout, ATSUAttributeInfo oAttributeInfoArray[],
		ItemCount iTagValuePairArraySize, ItemCount *oTagValuePairCount)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	describeSet(&l->controls, oAttributeInfoArray, iTagValuePairArraySize, oTagValuePairCount);
	return noErr;
}

OSStatus ATSUGetAllLineControls(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, ATSUAttributeInfo oAttributeInfoArray[],
		ItemCount iTagValuePairArraySize, ItemCount *oTagValuePairCount)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	iLineStart = resolveLineStart(l, iLineStart);
	if (iLineStart < l->offset || iLineStart > layoutEnd(l))
		return kATSUInvalidTextRangeErr;
	static const struct AttributeSet none = {NULL, 0};
	struct LineControls *line = lineFind(l, iLineStart, false);
	describeSet(line ? &line->attributes : &none, oAttributeInfoArray, iTagValuePairArraySize, oTagValuePairCount);
	return noErr;
}

// The attributes that every style run of the range has set to the same bytes.
OSStatus ATSUGetContinuousAttributes(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, UniCharCount iLength, ATSUStyle oStyle)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	struct OpaqueATSUStyle *out = styleOf(oStyle);
	if (!out)
		return kATSUInvalidStyleErr;
	resolveRange(l, &iOffset, &iLength);
	if (!rangeValid(l, iOffset, iLength))
		return kATSUInvalidTextRangeErr;
	ATSUClearStyle(out);
	const struct Run *first = runAt(l, iOffset);
	const struct OpaqueATSUStyle *base = first ? styleOf(first->style) : NULL;
	if (!base)
		return noErr;
	for (size_t i = 0; i < base->attributes.count; i++) {
		const struct Attribute *a = &base->attributes.items[i];
		Boolean continuous = true;
		for (UniCharArrayOffset at = iOffset + 1; continuous && at < iOffset + iLength; at++) {
			const struct Run *r = runAt(l, at);
			const struct OpaqueATSUStyle *s = r ? styleOf(r->style) : NULL;
			const struct Attribute *b = s ? setFind(&s->attributes, a->tag) : NULL;
			continuous = b && b->size == a->size && memcmp(a->data, b->data, a->size) == 0;
		}
		if (continuous) {
			OSStatus status = setPut(&out->attributes, a->tag, a->size, a->data);
			if (status != noErr)
				return status;
		}
	}
	for (size_t i = 0; i < base->featureCount; i++) {
		Boolean continuous = true;
		for (UniCharArrayOffset at = iOffset + 1; continuous && at < iOffset + iLength; at++) {
			const struct Run *r = runAt(l, at);
			const struct OpaqueATSUStyle *s = r ? styleOf(r->style) : NULL;
			continuous = s && featureFind(s, base->features[i]) < s->featureCount;
		}
		if (continuous) {
			OSStatus status = featurePut(out, base->features[i]);
			if (status != noErr)
				return status;
		}
	}
	return noErr;
}

OSStatus ATSUBatchBreakLines(ATSUTextLayout iTextLayout, UniCharArrayOffset iRangeStart, UniCharCount iRangeLength,
		ATSUTextMeasurement iLineWidth, ItemCount *oBreakCount)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iRangeStart, &iRangeLength);
	if (!rangeValid(l, iRangeStart, iRangeLength))
		return kATSUInvalidTextRangeErr;
	if (iLineWidth == kATSUUseLineControlWidth && controlFixed(l, iRangeStart, kATSULineWidthTag, 0) <= 0)
		return paramErr;
	ItemCount count = 0;
	UniCharArrayOffset at = iRangeStart, end = iRangeStart + iRangeLength;
	while (at < end) {
		UniCharArrayOffset next = at;
		OSStatus status = ATSUBreakLine(l, at, iLineWidth, true, &next);
		if (status != noErr && status != kATSULineBreakInWord)
			return status;
		if (next <= at || next >= end)
			break;
		count++;
		at = next;
	}
	if (oBreakCount)
		*oBreakCount = count;
	return noErr;
}

// ---------------------------------------------------------------- cursor movement

// Whether the cursor may rest at the offset when it moves by the given unit. The ends of the text always count.
static Boolean isCursorStop(const struct OpaqueATSUTextLayout *l, CFStringRef text, UniCharArrayOffset offset,
		ATSUCursorMovementType type)
{
	if (offset <= l->offset || offset >= layoutEnd(l))
		return true;
	CFIndex i = (CFIndex) (offset - l->offset);
	if (CFStringIsSurrogateLowCharacter(l->text[offset]) && CFStringIsSurrogateHighCharacter(l->text[offset - 1]))
		return false;
	switch (type) {
		case kATSUByCharacter:
			return true;
		case kATSUByWord: {
			// a word starts after white space
			CFCharacterSetRef white = CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline);
			return CFCharacterSetIsCharacterMember(white, l->text[offset - 1]) && !CFCharacterSetIsCharacterMember(white, l->text[offset]);
		}
		default:
			return CFStringGetRangeOfComposedCharactersAtIndex(text, i).location == i;
	}
}

static OSStatus moveCursor(ATSUTextLayout layout, UniCharArrayOffset from, ATSUCursorMovementType type, int step,
		UniCharArrayOffset *to)
{
	struct OpaqueATSUTextLayout *l = layoutOf(layout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!to)
		return paramErr;
	if (from == kATSUFromTextBeginning)
		from = l->offset;
	if (from < l->offset || from > layoutEnd(l) || !l->text)
		return kATSUInvalidTextRangeErr;
	CFStringRef text = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, l->text + l->offset, (CFIndex) l->length, kCFAllocatorNull);
	if (!text)
		return memFullErr;
	if (step > 0 ? from < layoutEnd(l) : from > l->offset) {
		do
			from += step;
		while (!isCursorStop(l, text, from, type));
	}
	CFRelease(text);
	*to = from;
	return noErr;
}

OSStatus ATSUNextCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset, ATSUCursorMovementType iMovementType,
		UniCharArrayOffset *oNewOffset)
{
	return moveCursor(iTextLayout, iOldOffset, iMovementType, 1, oNewOffset);
}

OSStatus ATSUPreviousCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset)
{
	return moveCursor(iTextLayout, iOldOffset, iMovementType, -1, oNewOffset);
}

// Whether the character at the offset runs from right to left.
static Boolean rightToLeftAt(struct OpaqueATSUTextLayout *l, UniCharArrayOffset offset)
{
	if (offset == kATSUFromTextBeginning)
		offset = l->offset;
	if (offset < l->offset || offset >= layoutEnd(l))
		return false;
	UniCharArrayOffset lineStart = lineStartOf(l, offset);
	CTLineRef line = makeLine(l, lineStart, lineEndOf(l, lineStart) - lineStart, lineStart);
	if (!line)
		return false;
	Boolean result = false;
	CFArrayRef runs = CTLineGetGlyphRuns(line);
	for (CFIndex i = 0; i < CFArrayGetCount(runs); i++) {
		CTRunRef run = (CTRunRef) CFArrayGetValueAtIndex(runs, i);
		CFRange range = CTRunGetStringRange(run);
		CFIndex at = (CFIndex) (offset - lineStart);
		if (at >= range.location && at < range.location + range.length)
			result = (CTRunGetStatus(run) & kCTRunStatusRightToLeft) != 0;
	}
	CFRelease(line);
	return result;
}

OSStatus ATSURightwardCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	return moveCursor(iTextLayout, iOldOffset, iMovementType, rightToLeftAt(l, iOldOffset) ? -1 : 1, oNewOffset);
}

OSStatus ATSULeftwardCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOldOffset,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *oNewOffset)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	return moveCursor(iTextLayout, iOldOffset, iMovementType, rightToLeftAt(l, iOldOffset) ? 1 : -1, oNewOffset);
}

OSStatus ATSUOffsetToCursorPosition(ATSUTextLayout iTextLayout, UniCharArrayOffset iOffset, Boolean iIsLeading,
		ATSUCursorMovementType iMovementType, ATSUCaret *oMainCaret, ATSUCaret *oSecondCaret, Boolean *oCaretIsSplit)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iOffset == kATSUFromTextBeginning)
		iOffset = l->offset;
	if (iOffset < l->offset || iOffset > layoutEnd(l) || !l->text)
		return kATSUInvalidTextRangeErr;
	// an offset inside a unit gets the caret at the start of the unit
	UniCharArrayOffset start = iOffset;
	OSStatus status = moveCursor(iTextLayout, iOffset < layoutEnd(l) ? iOffset + 1 : iOffset, iMovementType, -1, &start);
	if (status != noErr)
		return status;
	if (iOffset == layoutEnd(l))
		start = iOffset;
	return ATSUOffsetToPosition(iTextLayout, start, iIsLeading, oMainCaret, oSecondCaret, oCaretIsSplit);
}

OSStatus ATSUPositionToCursorOffset(ATSUTextLayout iTextLayout, ATSUTextMeasurement iLocationX, ATSUTextMeasurement iLocationY,
		ATSUCursorMovementType iMovementType, UniCharArrayOffset *ioPrimaryOffset, Boolean *oIsLeading,
		UniCharArrayOffset *oSecondaryOffset)
{
	Boolean leading = false;
	OSStatus status = ATSUPositionToOffset(iTextLayout, iLocationX, iLocationY, ioPrimaryOffset, &leading, NULL);
	if (status != noErr)
		return status;
	UniCharArrayOffset offset = *ioPrimaryOffset, before = offset, after = offset;
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (offset > l->offset && offset < layoutEnd(l)) {
		status = moveCursor(iTextLayout, offset + 1, iMovementType, -1, &before);
		if (status == noErr)
			status = moveCursor(iTextLayout, offset - 1, iMovementType, 1, &after);
		if (status != noErr)
			return status;
		if (before != offset) {
			// inside a unit: its nearer edge
			ATSUCaret a, b, at;
			ATSUTextMeasurement x = iLocationX, y = iLocationY;
			if (basePoint(&x, &y) && ATSUOffsetToPosition(iTextLayout, before, true, &a, NULL, NULL) == noErr
					&& ATSUOffsetToPosition(iTextLayout, after, true, &b, NULL, NULL) == noErr)
				*ioPrimaryOffset = llabs((long long) x - a.fX) <= llabs((long long) x - b.fX) ? before : after;
			else
				*ioPrimaryOffset = before;
			leading = *ioPrimaryOffset == before;
		}
	}
	if (oIsLeading) *oIsLeading = leading;
	if (oSecondaryOffset) *oSecondaryOffset = *ioPrimaryOffset;
	return noErr;
}

#ifndef __LP64__
// ---------------------------------------------------------------- highlighting

// The box of the range on its line: between the positions of its two ends, from the ascent to the descent of the line (the
// line's controls replace either). Text of mixed direction gets the one box between the two ends. Without a Quartz context
// among the layout controls the coordinates are those of the current port, y down; with one, y is up.
static OSStatus highlightBox(struct OpaqueATSUTextLayout *l, ATSUTextMeasurement x, ATSUTextMeasurement y,
		UniCharArrayOffset start, UniCharCount length, Boolean yUp, CGRect *box, UniCharArrayOffset *lineStartOut,
		UniCharCount *lineLengthOut)
{
	resolveRange(l, &start, &length);
	if (!rangeValid(l, start, length))
		return kATSUInvalidTextRangeErr;
	UniCharArrayOffset lineStart = lineStartOf(l, start), lineEnd = lineEndOf(l, lineStart);
	if (start + length > lineEnd)
		length = lineEnd - start;
	CTLineRef line = makeLine(l, lineStart, lineEnd - lineStart, lineStart);
	if (!line)
		return memFullErr;
	CGFloat ascent, descent, leading;
	CTLineGetTypographicBounds(line, &ascent, &descent, &leading);
	double x0 = CTLineGetOffsetForStringIndex(line, (CFIndex) (start - lineStart), NULL);
	double x1 = CTLineGetOffsetForStringIndex(line, (CFIndex) (start + length - lineStart), NULL);
	CFRelease(line);
	if (x1 < x0) { double t = x0; x0 = x1; x1 = t; }
	Fixed set = controlRaw(l, lineStart, kATSULineAscentTag, 0x7FFFFFFF);
	if (set != 0x7FFFFFFF)
		ascent = UNFIXED(set);
	set = controlRaw(l, lineStart, kATSULineDescentTag, 0x7FFFFFFF);
	if (set != 0x7FFFFFFF)
		descent = UNFIXED(set);
	double flush = controlFract(l, lineStart, kATSULineFlushFactorTag);
	double width = controlFixed(l, lineStart, kATSULineWidthTag, 0);
	double origin = UNFIXED(x);
	if (flush > 0 && width > 0) {
		CTLineRef whole = makeLine(l, lineStart, lineEnd - lineStart, lineStart);
		if (whole) {
			origin += CTLineGetPenOffsetForFlush(whole, (CGFloat) flush, width);
			CFRelease(whole);
		}
	}
	double top = UNFIXED(y) - (yUp ? descent : ascent);
	*box = CGRectMake((CGFloat) (origin + x0), (CGFloat) top, (CGFloat) (x1 - x0), (CGFloat) (ascent + descent));
	if (lineStartOut)
		*lineStartOut = lineStart;
	if (lineLengthOut)
		*lineLengthOut = lineEnd - lineStart;
	return noErr;
}

static CGContextRef layoutContext(struct OpaqueATSUTextLayout *l)
{
	CGContextRef context = NULL;
	ByteCount size = 0;
	if (ATSUGetLayoutControl(l, kATSUCGContextTag, sizeof(context), &context, &size) != noErr)
		return NULL;
	return context;
}

static void boxToRect(CGRect box, Rect *r)
{
	r->left = (short) floor(box.origin.x);
	r->top = (short) floor(box.origin.y);
	// an empty range has no area, whatever the rounding of its position
	r->right = box.size.width > 0 ? (short) ceil(box.origin.x + box.size.width) : r->left;
	r->bottom = (short) ceil(box.origin.y + box.size.height);
}

OSStatus ATSUGetTextHighlight(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength,
		RgnHandle oHighlightRegion)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!oHighlightRegion || !basePoint(&iTextBasePointX, &iTextBasePointY))
		return paramErr;
	CGRect box;
	OSStatus status = highlightBox(l, iTextBasePointX, iTextBasePointY, iHighlightStart, iHighlightLength,
			layoutContext(l) != NULL, &box, NULL, NULL);
	if (status != noErr)
		return status;
	Rect r;
	boxToRect(box, &r);
	RectRgn(oHighlightRegion, &r);
	return noErr;
}

// What is painted over the range: a colour with the given alpha, or the inversion of what is there.
static OSStatus paintRange(ATSUTextLayout layout, ATSUTextMeasurement x, ATSUTextMeasurement y, UniCharArrayOffset start,
		UniCharCount length, const ATSURGBAlphaColor *color, Boolean redrawText)
{
	struct OpaqueATSUTextLayout *l = layoutOf(layout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (!basePoint(&x, &y))
		return paramErr;
	CGContextRef context = layoutContext(l);
	CGRect box;
	UniCharArrayOffset lineStart;
	UniCharCount lineLength;
	OSStatus status = highlightBox(l, x, y, start, length, context != NULL, &box, &lineStart, &lineLength);
	if (status != noErr)
		return status;
	if (!context) {
		// a port inverts, as QuickDraw does
		CGrafPtr port = NULL;
		GetPort(&port);
		if (!port)
			return paramErr;
		Rect r;
		boxToRect(box, &r);
		InvertRect(&r);
		return noErr;
	}
	CGContextSaveGState(context);
	CGContextClipToRect(context, box);
	if (color) {
		CGContextSetRGBFillColor(context, color->red, color->green, color->blue, color->alpha);
	} else {
		CGContextSetBlendMode(context, kCGBlendModeDifference);
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
	}
	CGContextFillRect(context, box);
	if (redrawText)
		status = ATSUDrawText(layout, lineStart, lineLength, x, y);
	CGContextRestoreGState(context);
	return status;
}

// The colour of the kRedrawHighlighting method: the kATSULineHighlightCGColorTag control, or a light blue.
static ATSURGBAlphaColor highlightColor(struct OpaqueATSUTextLayout *l)
{
	ATSURGBAlphaColor c = {0.70f, 0.84f, 1.0f, 1.0f};
	CGColorRef color = NULL;
	ByteCount size = 0;
	if (ATSUGetLayoutControl(l, kATSULineHighlightCGColorTag, sizeof(color), &color, &size) != noErr || !color)
		return c;
	const CGFloat *parts = CGColorGetComponents(color);
	size_t count = CGColorGetNumberOfComponents(color);
	if (count == 4)
		c = (ATSURGBAlphaColor) {parts[0], parts[1], parts[2], parts[3]};
	else if (count == 2)
		c = (ATSURGBAlphaColor) {parts[0], parts[0], parts[0], parts[1]};
	return c;
}

OSStatus ATSUHighlightText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX, ATSUTextMeasurement iTextBasePointY,
		UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	Boolean redraw = l->highlightMethod == kRedrawHighlighting;
	ATSURGBAlphaColor color = highlightColor(l);
	return paintRange(iTextLayout, iTextBasePointX, iTextBasePointY, iHighlightStart, iHighlightLength,
			redraw ? &color : NULL, redraw);
}

// With inversion, the same operation again takes the highlight away.
OSStatus ATSUUnhighlightText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	Boolean redraw = l->highlightMethod == kRedrawHighlighting;
	return paintRange(iTextLayout, iTextBasePointX, iTextBasePointY, iHighlightStart, iHighlightLength,
			redraw ? &l->background : NULL, redraw);
}

OSStatus ATSUHighlightInactiveText(ATSUTextLayout iTextLayout, ATSUTextMeasurement iTextBasePointX,
		ATSUTextMeasurement iTextBasePointY, UniCharArrayOffset iHighlightStart, UniCharCount iHighlightLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	ATSURGBAlphaColor color = highlightColor(l);
	color.alpha = 0.5f;
	return paintRange(iTextLayout, iTextBasePointX, iTextBasePointY, iHighlightStart, iHighlightLength, &color, false);
}

// A background redraw callback is not called yet (kATSUBackgroundCallback is refused): a callback of a CFM program is not a
// function that native code can call.
OSStatus ATSUSetHighlightingMethod(ATSUTextLayout iTextLayout, ATSUHighlightMethod iMethod,
		const ATSUUnhighlightData *iUnhighlightData)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	if (iMethod != kInvertHighlighting && iMethod != kRedrawHighlighting)
		return paramErr;
	if (iMethod == kRedrawHighlighting) {
		if (!iUnhighlightData || iUnhighlightData->dataType != kATSUBackgroundColor)
			return paramErr;
		l->background = iUnhighlightData->unhighlightData.backgroundColor;
	}
	l->highlightMethod = iMethod;
	return noErr;
}
#endif

// ---------------------------------------------------------------- font matching

// Looks for characters of the range that the font of their run does not have: the first stretch of them that one other font
// covers. kATSUFontsMatched says there was a change to make, noErr that every character can be drawn.
OSStatus ATSUMatchFontsToText(ATSUTextLayout iTextLayout, UniCharArrayOffset iTextStart, UniCharCount iTextLength,
		ATSUFontID *oFontID, UniCharArrayOffset *oChangedOffset, UniCharCount *oChangedLength)
{
	struct OpaqueATSUTextLayout *l = layoutOf(iTextLayout);
	if (!l)
		return kATSUInvalidTextLayoutErr;
	resolveRange(l, &iTextStart, &iTextLength);
	if (!rangeValid(l, iTextStart, iTextLength))
		return kATSUInvalidTextRangeErr;
	if (!l->text)
		return noErr;
	CFStringRef whole = CFStringCreateWithCharacters(kCFAllocatorDefault, l->text + iTextStart, (CFIndex) iTextLength);
	if (!whole)
		return memFullErr;
	OSStatus result = noErr;
	UniCharArrayOffset at = iTextStart, end = iTextStart + iTextLength;
	while (at < end) {
		const struct Run *r = runAt(l, at);
		CTFontRef font = ATSMakeStyleFont(r ? r->style : NULL);
		UniChar c = l->text[at];
		UniChar pair[2] = {c, 0};
		CGGlyph glyph[2] = {0, 0};
		Boolean surrogate = CFStringIsSurrogateHighCharacter(c) && at + 1 < end && CFStringIsSurrogateLowCharacter(l->text[at + 1]);
		if (surrogate)
			pair[1] = l->text[at + 1];
		Boolean covered = font && CTFontGetGlyphsForCharacters(font, pair, glyph, surrogate ? 2 : 1);
		if (!covered && font) {
			CFRange range = CFRangeMake((CFIndex) (at - iTextStart), surrogate ? 2 : 1);
			CTFontRef other = CTFontCreateForString(font, whole, range);
			// CoreText answers with a font even where none has the character
			Boolean found = other && CTFontGetGlyphsForCharacters(other, pair, glyph, surrogate ? 2 : 1);
			ATSUFontID id = found ? ATSFontIDFromCTFont(other) : kATSUInvalidFontID;
			if (other)
				CFRelease(other);
			if (id && !fallbackAllowed(id))
				id = kATSUInvalidFontID;
			if (oFontID) *oFontID = id;
			if (oChangedOffset) *oChangedOffset = at;
			if (oChangedLength) *oChangedLength = surrogate ? 2 : 1;
			result = id ? kATSUFontsMatched : kATSUFontsNotMatched;
			CFRelease(font);
			break;
		}
		if (font)
			CFRelease(font);
		at += surrogate ? 2 : 1;
	}
	CFRelease(whole);
	if (result == noErr) {
		if (oFontID) *oFontID = kATSUInvalidFontID;
		if (oChangedOffset) *oChangedOffset = iTextStart + iTextLength;
		if (oChangedLength) *oChangedLength = 0;
	}
	return result;
}

#ifndef __LP64__
OSStatus ATSUCreateTextLayoutWithTextHandle(UniCharArrayHandle iText, UniCharArrayOffset iTextOffset,
		UniCharCount iTextLength, UniCharCount iTextTotalLength, ItemCount iNumberOfRuns,
		const UniCharCount iRunLengths[], ATSUStyle iStyles[], ATSUTextLayout *oTextLayout)
{
	if (!iText || (!*iText && iTextTotalLength))
		return paramErr;
	OSStatus status = ATSUCreateTextLayoutWithTextPtr(*iText, iTextOffset, iTextLength, iTextTotalLength,
		iNumberOfRuns, iRunLengths, iStyles, oTextLayout);
	if (status == noErr)
		(*oTextLayout)->textHandle = iText;
	return status;
}

OSStatus ATSUSetTextHandleLocation(ATSUTextLayout iTextLayout, UniCharArrayHandle iText,
		UniCharArrayOffset iTextOffset, UniCharCount iTextLength, UniCharCount iTextTotalLength)
{
	if (!iText || (!*iText && iTextTotalLength))
		return paramErr;
	OSStatus status = ATSUSetTextPointerLocation(iTextLayout, *iText, iTextOffset, iTextLength, iTextTotalLength);
	if (status == noErr)
		iTextLayout->textHandle = iText;
	return status;
}

OSStatus ATSUIdle(ATSUTextLayout iTextLayout)
{
	// Line objects are released immediately after each operation.
	return layoutOf(iTextLayout) ? noErr : kATSUInvalidTextLayoutErr;
}

OSStatus ATSUMeasureText(ATSUTextLayout iTextLayout, UniCharArrayOffset iLineStart, UniCharCount iLineLength,
		ATSUTextMeasurement *oTextBefore, ATSUTextMeasurement *oTextAfter, ATSUTextMeasurement *oAscent,
		ATSUTextMeasurement *oDescent)
{
	return ATSUGetUnjustifiedBounds(iTextLayout, iLineStart, iLineLength, oTextBefore, oTextAfter, oAscent, oDescent);
}

OSStatus ATSUSetTabArray(ATSUTextLayout iTextLayout, const ATSUTab iTabs[], ItemCount iTabCount)
{
	struct OpaqueATSUTextLayout *layout = layoutOf(iTextLayout);
	if (!layout)
		return kATSUInvalidTextLayoutErr;
	if (iTabCount && !iTabs)
		return paramErr;
	for (ItemCount i = 0; i < iTabCount; i++)
		if (iTabs[i].tabType >= kATSUNumberTabTypes || iTabs[i].tabPosition < 0)
			return paramErr;

	ATSUTab *tabs = NULL;
	CTParagraphStyleRef style = NULL;
	if (iTabCount) {
		tabs = calloc(iTabCount, sizeof(*tabs));
		CFMutableArrayRef stops = CFArrayCreateMutable(NULL, iTabCount, &kCFTypeArrayCallBacks);
		if (!tabs || !stops) {
			free(tabs);
			if (stops) CFRelease(stops);
			return memFullErr;
		}
		// QUIRK: the tabs are kept and returned in the order of their positions, whatever order they were
		// given in. Black-box observation on Mac OS X 10.14.4; test graphics_carbon_legacy.
		for (ItemCount i = 0; i < iTabCount; i++) {
			ItemCount j = i;
			for (; j > 0 && tabs[j - 1].tabPosition > iTabs[i].tabPosition; j--)
				tabs[j] = tabs[j - 1];
			tabs[j] = iTabs[i];
		}
		static const CTTextAlignment alignments[] = {
			kCTLeftTextAlignment, kCTCenterTextAlignment, kCTRightTextAlignment, kCTRightTextAlignment
		};
		for (ItemCount i = 0; i < iTabCount; i++) {
			CTTextTabRef stop = CTTextTabCreate(alignments[tabs[i].tabType], UNFIXED(tabs[i].tabPosition), NULL);
			if (!stop) {
				CFRelease(stops);
				free(tabs);
				return memFullErr;
			}
			CFArrayAppendValue(stops, stop);
			CFRelease(stop);
		}
		CTParagraphStyleSetting setting = { kCTParagraphStyleSpecifierTabStops, sizeof(stops), &stops };
		style = CTParagraphStyleCreate(&setting, 1);
		CFRelease(stops);
		if (!style) {
			free(tabs);
			return memFullErr;
		}
	}

	free(layout->tabs);
	if (layout->tabStyle)
		CFRelease(layout->tabStyle);
	layout->tabs = tabs;
	layout->tabStyle = style;
	layout->tabCount = iTabCount;
	return noErr;
}

OSStatus ATSUGetTabArray(ATSUTextLayout iTextLayout, ItemCount iMaxTabCount, ATSUTab oTabs[], ItemCount *oTabCount)
{
	struct OpaqueATSUTextLayout *layout = layoutOf(iTextLayout);
	if (!layout)
		return kATSUInvalidTextLayoutErr;
	if (!oTabCount)
		return paramErr;
	ItemCount count = iMaxTabCount < layout->tabCount ? iMaxTabCount : layout->tabCount;
	if (oTabs && count)
		memcpy(oTabs, layout->tabs, count * sizeof(*oTabs));
	*oTabCount = layout->tabCount;
	return noErr;
}
#include "ATSUAccess.inc"
#include "ATSUFlatten.inc"
#endif
