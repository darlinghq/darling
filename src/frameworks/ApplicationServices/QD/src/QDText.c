/*
 * Copyright (C) 2026 fr4nck
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// QuickDraw text (32-bit only): DrawText, DrawString, DrawChar, TextWidth, StringWidth, CharWidth and GetFontInfo, drawn with Core Text through a Quartz context over the port's pixels (QDBridge.c).
// The text of the current port's font family (txFont), size (txSize, 0: 12 points) and style (bold and italic of
// txFace) is drawn from the pen location, on the baseline, in the foreground color, and the pen moves by the text's
// width. Transfer modes: srcCopy and patCopy fill the text's box with the background color first; the other modes
// draw over what is there (srcOr). The clip rectangle of the port applies; non-rectangular clip regions clip to their
// bounding box. Where the resource chain has a bitmap font ('FONT' or 'NFNT', QDBitmapFont.c) for the family and size, the text is
// drawn and measured with its glyphs, pixel by pixel, instead of with Core Text. The bytes are Mac OS Roman. The family numbers are those of the Font Manager (QDFonts.c): 0 is the
// system font, 1 and numbers that are no family the application font.
// SpaceExtra widens every space, CharExtra (color ports only) every other character; text with such extra widths is
// measured and drawn one character at a time. IsOutline and OutlineMetrics answer for the outline (Core Text) fonts.
// Reference: Inside Macintosh: Text, chapter 3 (QuickDraw Text) and chapter 4 (Font Manager, "Outline Font Routines").
#ifndef __LP64__

#include <pthread.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "QDPortPrivate.h"

enum { kQDSystemFont = 0, kQDApplFont = 1 };
enum { kQDBold = 1, kQDItalic = 2 };
enum { kQDSrcCopy = 0, kQDPatCopy = 8 };

extern bool _QDFamilyName(short familyID, Str255 name);
extern CFStringRef _QDFamilyStandIn(short familyID);

static struct QDPort *text_port(void)
{
	struct QDPort *p = PORT_FROM(gCurrentPort);
	return p && QDPortIsLive(p) ? p : NULL;
}

// The families that have a fixed number (Inside Macintosh: Text, "Font Manager"; Fonts.h): newYork 2, geneva 3, monaco 4,
// times 20, helvetica 21, courier 22. A program names them by number, whether the system has the family or not, and the
// font manager answers a name that no installed family has with the stand-in of its kind (serif, sans serif or
// monospaced), so that text set in Times does not come out in the much wider application font. New York is a serif face,
// for which the stand-in of Times stands. NULL for any other number.
static CFStringRef standard_family(short familyID)
{
	switch (familyID) {
	case 2: case 20: return CFSTR("Times");
	case 3: return CFSTR("Geneva");
	case 4: return CFSTR("Monaco");
	case 21: return CFSTR("Helvetica");
	case 22: return CFSTR("Courier");
	default: return NULL;
	}
}

// QUIRK: Geneva (family 3) and Monaco (family 4) have no bold face, so QuickDraw makes their bold itself (synthetic_bold()),
// also where the font that stands in for them has a bold face. Evidence: black-box observation on Mac OS X 10.14.4 (i386,
// tier 2): FMGetFontFromFontFamilyInstance() gives the plain face for bold, and bold text is one pixel a character wider.
// Test: tests/src/qd_text_synthetic_bold.c (quirk_geneva_and_monaco)
static Boolean family_has_no_bold_face(short familyID)
{
	return familyID == 3 || familyID == 4;
}

// The face of the font with these traits, or NULL when the family has none
static CTFontRef copy_with_traits(CTFontRef font, CTFontSymbolicTraits traits)
{
	CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, 0, NULL, traits, traits);
	if (styled && (CTFontGetSymbolicTraits(styled) & traits) != traits) {
		CFRelease(styled);
		styled = NULL;
	}
	return styled;
}

// The font of a family number, size (0: 12 points) and style (bold and italic); *styleOut, when not NULL, gets the
// styles of the face that the font has (bold and italic: those whose font exists)
static CTFontRef create_font_uncached(short familyID, short pointSize, Style face, Style *styleOut)
{
	CGFloat size = pointSize > 0 ? pointSize : 12;
	CTFontRef font = NULL;
	if (styleOut)
		*styleOut = 0;
	// the family number names a family of the Font Manager; 0 is the system font, 1 and numbers that are no family the
	// application font
	if (familyID == kQDSystemFont) {
		font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, size, NULL);
	} else if (familyID != kQDApplFont) {
		Str255 name;
		CFStringRef standIn = _QDFamilyStandIn(familyID);
		CFStringRef family = standIn ? CFRetain(standIn) : _QDFamilyName(familyID, name) ? CFStringCreateWithPascalString(NULL, name, kCFStringEncodingMacRoman) : NULL;
		if (!family && standard_family(familyID))
			family = CFRetain(standard_family(familyID));
		if (family) {
			font = CTFontCreateWithName(family, size, NULL);
			CFRelease(family);
		}
	}
	if (!font)
		font = CTFontCreateUIFontForLanguage(kCTFontUIFontApplication, size, NULL);
	if (!font)
		font = CTFontCreateWithName(CFSTR("Helvetica"), size, NULL);
	CTFontSymbolicTraits traits = 0;
	if (face & kQDBold && !family_has_no_bold_face(familyID)) traits |= kCTFontBoldTrait;
	if (face & kQDItalic) traits |= kCTFontItalicTrait;
	if (font && traits) {
		CTFontRef styled = copy_with_traits(font, traits);
		// a family with an italic face but no bold italic one keeps the italic
		if (!styled && traits == (kCTFontBoldTrait | kCTFontItalicTrait)) {
			traits = kCTFontItalicTrait;
			styled = copy_with_traits(font, traits);
		}
		if (styled) {
			CFRelease(font);
			font = styled;
			if (styleOut)
				*styleOut = (Style) ((traits & kCTFontBoldTrait ? kQDBold : 0) | (traits & kCTFontItalicTrait ? kQDItalic : 0));
		}
	}
	return font;
}

// The fonts that were made lately, by family, size and style: every measurement and every drawing of text asks for the font of
// the port, and making one (the family lookup in the font database, the styled variant) takes much longer than the measurement.
// The cache holds the fonts it made; a font is immutable, so a cached one is handed out with a reference of its own.
enum { kQDFontCacheSize = 32 };
static struct { short familyID, pointSize; Style face; Style style; CTFontRef font; } g_fontCache[kQDFontCacheSize];
static unsigned g_fontCacheNext;
static pthread_mutex_t g_fontCacheLock = PTHREAD_MUTEX_INITIALIZER;

static CTFontRef create_font_for(short familyID, short pointSize, Style face, Style *styleOut)
{
	pthread_mutex_lock(&g_fontCacheLock);
	for (int i = 0; i < kQDFontCacheSize; i++) {
		if (g_fontCache[i].font && g_fontCache[i].familyID == familyID && g_fontCache[i].pointSize == pointSize && g_fontCache[i].face == face) {
			CTFontRef font = (CTFontRef) CFRetain(g_fontCache[i].font);
			if (styleOut)
				*styleOut = g_fontCache[i].style;
			pthread_mutex_unlock(&g_fontCacheLock);
			return font;
		}
	}
	pthread_mutex_unlock(&g_fontCacheLock);

	Style style = 0;
	CTFontRef font = create_font_uncached(familyID, pointSize, face, &style);
	if (font) {
		pthread_mutex_lock(&g_fontCacheLock);
		unsigned slot = g_fontCacheNext++ % kQDFontCacheSize;
		if (g_fontCache[slot].font)
			CFRelease(g_fontCache[slot].font);
		g_fontCache[slot].familyID = familyID;
		g_fontCache[slot].pointSize = pointSize;
		g_fontCache[slot].face = face;
		g_fontCache[slot].style = style;
		g_fontCache[slot].font = (CTFontRef) CFRetain(font);
		pthread_mutex_unlock(&g_fontCacheLock);
	}
	if (styleOut)
		*styleOut = style;
	return font;
}

static void line_cache_flush(void);
static void fit_cache_flush(void);

OSErr FlushFonts(void)
{
	line_cache_flush();
	fit_cache_flush();
	pthread_mutex_lock(&g_fontCacheLock);
	for (int i = 0; i < kQDFontCacheSize; i++)
		if (g_fontCache[i].font) {
			CFRelease(g_fontCache[i].font);
			g_fontCache[i].font = NULL;
		}
	pthread_mutex_unlock(&g_fontCacheLock);
	QDFontFamiliesFlush();
	return noErr;
}

static CTFontRef create_font(const struct QDPort *p)
{
	return create_font_for(p->txFont, p->txSize, p->txFace, NULL);
}

// Whether the port's text is bold and its outline font has no bold face. QuickDraw then makes the bold itself: each glyph is
// drawn a second time one pixel to the right and each character is a pixel wider, at any size and also with fractional widths
// (Inside Macintosh: Text, "Font Manager", the bold style of a font that has none). Measured on Mac OS X 10.14.4 (i386):
// StringWidth, GetFontInfo's widMax and the pixels. Test: tests/src/qd_text_synthetic_bold.c
static Boolean synthetic_bold(const struct QDPort *p)
{
	if (!(p->txFace & kQDBold))
		return false;
	Style provided = 0;
	CTFontRef font = create_font_for(p->txFont, p->txSize, p->txFace, &provided);
	if (!font)
		return false;
	CFRelease(font);
	return !(provided & kQDBold);
}

// The attribute of the characters that take no room and draw nothing. A font has the codes 0 and 13 for the text that a program draws with
// the ends of its lines, usually with zero length, so they are not its missing glyph (Inside Macintosh volume I, Font Manager, "Characters
// in a Font"); it is the same for all fonts on Mac OS X 10.14.4. The third such code, the tab, is a space. Test: tests/src/qd_text_control_codes.c
#define kEmptyCharacter CFSTR("QDEmptyCharacter")

static CTLineRef create_line_uncached(const struct QDPort *p, const unsigned char *bytes, short byteCount, const RGBColor *color)
{
	CFStringRef string = CFStringCreateWithBytes(NULL, bytes, byteCount, kCFStringEncodingMacRoman, false);
	if (!string)
		return NULL;
	CTFontRef font = create_font(p);
	CGColorRef cgColor = NULL;
	if (color) {
		CGFloat components[4] = { color->red / 65535.0, color->green / 65535.0, color->blue / 65535.0, 1 };
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		cgColor = CGColorCreate(space, components);
		CGColorSpaceRelease(space);
	}
	// QuickDraw places one glyph per character, with no pair kerning, no ligatures and none of the other features Core Text
	// applies by default (KTDefaultFeaturesDisabled is Darling's own attribute for that)
	const int none = 0;
	CFNumberRef zero = CFNumberCreate(NULL, kCFNumberIntType, &none);
	CFTypeRef keys[5] = { kCTFontAttributeName, kCTKernAttributeName, kCTLigatureAttributeName, CFSTR("KTDefaultFeaturesDisabled"), kCTForegroundColorAttributeName };
	CFTypeRef values[5] = { font, zero, zero, kCFBooleanTrue, cgColor };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, cgColor ? 5 : 4, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(zero);
	CFAttributedStringRef attributed = CFAttributedStringCreate(NULL, string, attributes);
	for (short i = 0; attributed && i < byteCount; i++) {
		if (bytes[i] != 0 && bytes[i] != '\t' && bytes[i] != '\r')
			continue;
		// MacRoman has one UTF-16 unit for each byte
		CFMutableAttributedStringRef marked = CFAttributedStringCreateMutableCopy(NULL, 0, attributed);
		if (!marked)
			break;
		for (; i < byteCount; i++)
			if (bytes[i] == 0 || bytes[i] == '\t' || bytes[i] == '\r') {
				CFAttributedStringReplaceString(marked, CFRangeMake(i, 1), CFSTR(" "));
				if (bytes[i] != '\t')
					CFAttributedStringSetAttribute(marked, CFRangeMake(i, 1), kEmptyCharacter, kCFBooleanTrue);
			}
		CFRelease(attributed);
		attributed = marked;
	}
	CTLineRef line = attributed ? CTLineCreateWithAttributedString(attributed) : NULL;
	if (attributed) CFRelease(attributed);
	CFRelease(attributes);
	if (cgColor) CGColorRelease(cgColor);
	if (font) CFRelease(font);
	CFRelease(string);
	return line;
}

// The lines of text made lately. A program measures the same text over and over (TextEdit measures every line of a record for its
// layout, again for the alignment and once more when it draws the line, and redraws every line on each update), and making a line
// (the string, its attributes and the typesetting) costs far more than measuring or drawing a finished one. A line is the same for
// the same bytes in the same font, size and style (and, for drawing, color), so the cache keys on those and keeps a copy of the
// bytes: the program may reuse its buffer for other text. A line is immutable; a cached one is handed out with a reference of
// its own. The table is direct-mapped by a hash of the key; a new line replaces the one in its slot. FlushFonts empties it.
enum { kQDLineCacheSize = 256 };
struct LineCacheEntry {
	CTLineRef line;
	unsigned char *bytes;
	unsigned hash;
	short byteCount, familyID, pointSize;
	Style face;
	Boolean colored;
	RGBColor color;
};
static struct LineCacheEntry g_lineCache[kQDLineCacheSize];
static pthread_mutex_t g_lineCacheLock = PTHREAD_MUTEX_INITIALIZER;

static unsigned line_hash(const struct QDPort *p, const unsigned char *bytes, short byteCount, const RGBColor *color)
{
	unsigned h = 2166136261u;   // FNV-1a
#define MIX(v) (h = (h ^ (unsigned) (v)) * 16777619u)
	MIX(p->txFont); MIX(p->txSize); MIX(p->txFace); MIX(byteCount);
	if (color) {
		MIX(1); MIX(color->red); MIX(color->green); MIX(color->blue);
	}
	for (short i = 0; i < byteCount; i++)
		MIX(bytes[i]);
#undef MIX
	return h;
}

static Boolean line_matches(const struct LineCacheEntry *e, const struct QDPort *p, unsigned hash, const unsigned char *bytes,
		short byteCount, const RGBColor *color)
{
	if (!e->line || e->hash != hash || e->byteCount != byteCount || e->familyID != p->txFont || e->pointSize != p->txSize ||
			e->face != p->txFace || e->colored != (color != NULL))
		return false;
	if (color && (e->color.red != color->red || e->color.green != color->green || e->color.blue != color->blue))
		return false;
	return memcmp(e->bytes, bytes, (size_t) byteCount) == 0;
}

static void line_cache_flush(void)
{
	pthread_mutex_lock(&g_lineCacheLock);
	for (int i = 0; i < kQDLineCacheSize; i++) {
		if (g_lineCache[i].line)
			CFRelease(g_lineCache[i].line);
		free(g_lineCache[i].bytes);
		memset(&g_lineCache[i], 0, sizeof(g_lineCache[i]));
	}
	pthread_mutex_unlock(&g_lineCacheLock);
}

// The line of the bytes in the port's font, size and style, with the color as its foreground color when one is given
static CTLineRef create_line(const struct QDPort *p, const void *text, short firstByte, short byteCount, const RGBColor *color)
{
	const unsigned char *bytes = (const unsigned char *) text + firstByte;
	if (byteCount <= 0)
		return NULL;
	unsigned hash = line_hash(p, bytes, byteCount, color);
	struct LineCacheEntry *e = &g_lineCache[hash % kQDLineCacheSize];

	pthread_mutex_lock(&g_lineCacheLock);
	if (line_matches(e, p, hash, bytes, byteCount, color)) {
		CTLineRef line = (CTLineRef) CFRetain(e->line);
		pthread_mutex_unlock(&g_lineCacheLock);
		return line;
	}
	pthread_mutex_unlock(&g_lineCacheLock);

	CTLineRef line = create_line_uncached(p, bytes, byteCount, color);
	unsigned char *copy = line ? malloc((size_t) byteCount) : NULL;
	if (!copy)
		return line;
	memcpy(copy, bytes, (size_t) byteCount);
	pthread_mutex_lock(&g_lineCacheLock);
	if (e->line)
		CFRelease(e->line);
	free(e->bytes);
	e->line = (CTLineRef) CFRetain(line);
	e->bytes = copy;
	e->hash = hash;
	e->byteCount = byteCount;
	e->familyID = p->txFont;
	e->pointSize = p->txSize;
	e->face = p->txFace;
	e->colored = color != NULL;
	if (color)
		e->color = *color;
	pthread_mutex_unlock(&g_lineCacheLock);
	return line;
}

static short coordinate(double value)
{
	return value < -32768 ? -32768 : value > 32767 ? 32767 : (short)value;
}

struct Extras {
	double space, other;   // pixels added to a space and to any other character
};

static struct Extras text_extras(const struct QDPort *p)
{
	struct Extras e = { (Fixed) p->spExtra / 65536.0, 0 };
	if (QDPortIsColor(p))
		e.other = p->chExtra * (double) (p->txSize > 0 ? p->txSize : 12) / 4096.0;
	return e;
}

static Boolean has_extras(struct Extras e)
{
	return e.space != 0 || e.other != 0;
}

static double extra_of(struct Extras e, unsigned char c)
{
	return c == ' ' ? e.space : e.other;
}

// The extra width of the first count characters, in whole pixels
static int extra_offset(struct Extras e, const unsigned char *text, int count)
{
	double sum = 0;
	for (int i = 0; i < count; i++)
		sum += extra_of(e, text[i]);
	return (int) floor(sum + 0.5);
}

void SpaceExtra(Fixed extra)
{
	struct QDPort *p = text_port();
	if (p)
		p->spExtra = extra;
}

// The record keeps the extra width over the text size (0: 12 points), 4.12 fixed point, so it follows a later TextSize
// (Inside Macintosh: Imaging With QuickDraw, "The CGrafPort Record", chExtra). A GrafPort has no such field.
void CharExtra(Fixed extra)
{
	struct QDPort *p = text_port();
	if (!p || !QDPortIsColor(p))
		return;
	double value = floor(extra / (16.0 * (p->txSize > 0 ? p->txSize : 12)) + 0.5);
	p->chExtra = value < -32768 ? -32768 : value > 32767 ? 32767 : (short) value;
}

static UInt8 gFractionalWidths; // the byte as set: LMGetFractEnable reads it back
static Boolean gScalingDisabled;

UInt8 _QDGetFractEnable(void)
{
	return gFractionalWidths;
}

void _QDSetFractEnable(UInt8 value)
{
	gFractionalWidths = value;
}

void SetFractEnable(Boolean fractEnable)
{
	_QDSetFractEnable(fractEnable);
}

void SetFScaleDisable(Boolean fscaleDisable)
{
	gScalingDisabled = fscaleDisable;
}

// With fractional widths off (the default) every glyph is a whole number of pixels wide:
// the width of text is the sum of the rounded advances of its characters, and each is drawn that far after the last (Inside
// Macintosh: Text, "Font Manager", fractional glyph widths). Calls the function with the glyphs of each run and their places
// from the start of the line; returns the width of the line.
typedef void (*GlyphRunSink)(CTFontRef font, const CGGlyph *glyphs, const CGPoint *places, CFIndex count, void *info);

// The advance that every character of the port's font has, whatever the glyphs that draw it say; 0 when it is theirs.
// QUIRK: Monaco (family 4) at 9 points is 6 pixels wide, with fractional widths off and on, and 6 is its widMax. The outlines
// give 5.4, which rounds to 5; the other sizes agree with them. Programs that place text of this size themselves count on
// the 6 and then draw over their own text with a narrower one. Not documented. Evidence: black-box observation on Mac OS X
// 10.14.4 (i386, tier 2): CharWidth() of 6 to 24 point Monaco. Test: tests/src/qd_monaco_advance.c
static CGFloat fixed_advance(const struct QDPort *p)
{
	enum { kMonaco = 4, kSize = 9, kAdvance = 6 };

	return p->txFont == kMonaco && p->txSize == kSize ? kAdvance : 0;
}

static int for_glyph_runs(const struct QDPort *p, CTLineRef line, GlyphRunSink sink, void *info)
{
	CFArrayRef runs = CTLineGetGlyphRuns(line);
	CGFloat fixed = fixed_advance(p);
	int bold = synthetic_bold(p) ? 1 : 0;
	double pen = 0;
	for (CFIndex runIndex = 0; runs && runIndex < CFArrayGetCount(runs); runIndex++) {
		CTRunRef run = (CTRunRef) CFArrayGetValueAtIndex(runs, runIndex);
		CFIndex count = CTRunGetGlyphCount(run);
		if (count <= 0 || CFDictionaryContainsKey(CTRunGetAttributes(run), kEmptyCharacter))
			continue;
		CGGlyph *glyphs = malloc((size_t) count * sizeof(*glyphs));
		CGPoint *places = malloc((size_t) count * sizeof(*places));
		CGSize *advances = malloc((size_t) count * sizeof(*advances));
		CTFontRef font = (CTFontRef) CFDictionaryGetValue(CTRunGetAttributes(run), kCTFontAttributeName);
		if (glyphs && places && advances && font) {
			CTRunGetGlyphs(run, CFRangeMake(0, 0), glyphs);
			CTRunGetAdvances(run, CFRangeMake(0, 0), advances);
			for (CFIndex i = 0; i < count; i++) {
				places[i] = CGPointMake(pen, 0);
				pen += fixed && advances[i].width > 0 ? fixed
						: gFractionalWidths ? advances[i].width : floor(advances[i].width + 0.5);
				if (advances[i].width > 0)
					pen += bold;
			}
			if (sink)
				sink(font, glyphs, places, count, info);
		}
		free(glyphs);
		free(places);
		free(advances);
	}
	return (int) floor(pen + 0.5);
}

static int glyph_line_width(const struct QDPort *p, CTLineRef line)
{
	return for_glyph_runs(p, line, NULL, NULL);
}

// The room the glyphs have above and below the baseline: the ascent and descent that GetFontInfo gives for the port. Zero
// for both when glyphs keep their own shape.
struct GlyphRoom {
	CGContextRef context;
	short ascent, descent;
	Boolean antialias;
	Boolean flipped; // the context is a port's, whose rows go down: an edge halfway between two rows may round the other way
};

// The rows above and below the baseline that the glyph covers by half or more when it is drawn scaled by fit vertically.
// Hinting moves edges to whole rows, so this can differ from the bounds of the outline.
static Boolean glyph_rows(CTFontRef font, CGGlyph glyph, CGFloat fit, const struct GlyphRoom *room, int *above, int *below)
{
	int side = (int) ceil(CTFontGetSize(font)) * 4 + 8, base = side / 2;
	uint8_t *bits = calloc((size_t) side * (size_t) side, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = bits && space ? CGBitmapContextCreate(bits, (size_t) side, (size_t) side, 8, (size_t) side * 4, space,
			kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast) : NULL;
	if (space)
		CGColorSpaceRelease(space);
	if (context == NULL) {
		free(bits);
		return false;
	}
	CGPoint origin = CGPointZero;
	CGContextSetRGBFillColor(context, 0, 0, 0, 1);
	CGContextSetShouldAntialias(context, room->antialias);
	CGContextSetShouldSmoothFonts(context, room->antialias);
	if (room->flipped) {
		CGContextTranslateCTM(context, 0, side);
		CGContextScaleCTM(context, 1, -1);
		CGContextSetTextMatrix(context, CGAffineTransformMake(1, 0, 0, -fit, side / 4, side - base));
	} else
		CGContextSetTextMatrix(context, CGAffineTransformMake(1, 0, 0, fit, side / 4, base));
	CTFontDrawGlyphs(font, &glyph, &origin, 1, context);
	CGContextRelease(context);
	*above = *below = 0;
	// row 0 of the bitmap is the top one; the baseline is between rows side - base - 1 and side - base
	for (int row = 0; row < side; row++)
		for (int col = 0; col < side; col++)
			if (bits[((size_t) row * side + col) * 4 + 3] >= 128) {
				int up = side - base - row;
				if (up > *above)
					*above = up;
				if (1 - up > *below)
					*below = 1 - up;
				break;
			}
	free(bits);
	return true;
}

// The rows that the font's own letters and signs take above and below the baseline, measured once for a font and way of
// drawing. A font whose metrics are rounded down, or that is a substitute for another, can have descenders or brackets a
// row beyond the ascent or descent that GetFontInfo gives: these are how the font looks, and are not scaled.
enum { kQDInkCacheSize = 16 };
static struct InkEntry {
	CTFontRef font;
	Boolean antialias, flipped;
	int above, below;
} g_inkCache[kQDInkCacheSize];
static unsigned g_inkCacheNext;
static pthread_mutex_t g_inkCacheLock = PTHREAD_MUTEX_INITIALIZER;

static void font_ink(CTFontRef font, const struct GlyphRoom *room, int *above, int *below)
{
	pthread_mutex_lock(&g_inkCacheLock);
	for (int i = 0; i < kQDInkCacheSize; i++) {
		struct InkEntry *e = &g_inkCache[i];
		if (e->font == font && e->antialias == room->antialias && e->flipped == room->flipped) {
			*above = e->above;
			*below = e->below;
			pthread_mutex_unlock(&g_inkCacheLock);
			return;
		}
	}
	pthread_mutex_unlock(&g_inkCacheLock);

	// the characters of ASCII that reach the farthest up or down
	static const UniChar tall[] = {'(', ')', '[', ']', '{', '}', '|', '/', '\\', '$', '@', '&', '%', '!', '_', ',', ';', 'A', 'C', 'G', 'O',
			'Q', 'S', 'b', 'd', 'f', 'h', 'k', 'l', 'g', 'j', 'p', 'q', 'y'};
	enum { count = sizeof(tall) / sizeof(tall[0]) };
	CGGlyph glyphs[count] = {0};
	CTFontGetGlyphsForCharacters(font, tall, glyphs, count);
	*above = *below = 0;
	for (int i = 0; i < count; i++) {
		int up, down;
		if (glyphs[i] && glyph_rows(font, glyphs[i], 1, room, &up, &down)) {
			if (up > *above)
				*above = up;
			if (down > *below)
				*below = down;
		}
	}

	pthread_mutex_lock(&g_inkCacheLock);
	struct InkEntry *e = &g_inkCache[g_inkCacheNext++ % kQDInkCacheSize];
	if (e->font)
		CFRelease(e->font);
	*e = (struct InkEntry) { (CTFontRef) CFRetain(font), room->antialias, room->flipped, *above, *below };
	pthread_mutex_unlock(&g_inkCacheLock);
}

// The vertical scale that keeps the glyph within the room: 1 for the glyphs that are within it anyway
static CGFloat glyph_fit(CTFontRef font, CGGlyph glyph, const struct GlyphRoom *room)
{
	CGRect box = CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, &glyph, NULL, 1);
	// hinting moves an edge by two rows at most: most glyphs need no measuring
	if (CGRectGetMaxY(box) <= room->ascent - 2 && -CGRectGetMinY(box) <= room->descent - 2)
		return 1;
	CGFloat fit = 1;
	int ascent = room->ascent, descent = room->descent;
	for (int i = 0; i < 4; i++) {
		int above, below;
		if (!glyph_rows(font, glyph, fit, room, &above, &below) || (above <= ascent && below <= descent))
			break;
		if (i == 0) {
			int inkAbove, inkBelow;
			font_ink(font, room, &inkAbove, &inkBelow);
			if (inkAbove > ascent)
				ascent = inkAbove;
			if (inkBelow > descent)
				descent = inkBelow;
			if (above <= ascent && below <= descent)
				break;
		}
		CGFloat over = above > ascent ? (ascent - 0.25) / above : 1;
		if (below > descent && (descent - 0.25) / below < over)
			over = (descent - 0.25) / below;
		fit *= over;
	}
	return fit;
}

// The scales found lately, by font (which has the size and style), glyph and way of drawing: the programs of QuickDraw draw
// the same text over and over, and finding a scale takes a rendering of the glyph. An entry holds its font, so that the
// address of a released one cannot name another.
enum { kQDFitCacheSize = 1024 };
static struct FitEntry {
	CTFontRef font;
	CGGlyph glyph;
	short ascent, descent;
	Boolean antialias, flipped;
	CGFloat fit;
} g_fitCache[kQDFitCacheSize];
static pthread_mutex_t g_fitCacheLock = PTHREAD_MUTEX_INITIALIZER;

static void fit_cache_flush(void)
{
	pthread_mutex_lock(&g_fitCacheLock);
	for (int i = 0; i < kQDFitCacheSize; i++)
		if (g_fitCache[i].font) {
			CFRelease(g_fitCache[i].font);
			g_fitCache[i].font = NULL;
		}
	pthread_mutex_unlock(&g_fitCacheLock);
	pthread_mutex_lock(&g_inkCacheLock);
	for (int i = 0; i < kQDInkCacheSize; i++)
		if (g_inkCache[i].font) {
			CFRelease(g_inkCache[i].font);
			g_inkCache[i].font = NULL;
		}
	pthread_mutex_unlock(&g_inkCacheLock);
}

static CGFloat cached_glyph_fit(CTFontRef font, CGGlyph glyph, const struct GlyphRoom *room)
{
	struct FitEntry *entry = &g_fitCache[(((uintptr_t) font >> 4) * 31 + glyph) % kQDFitCacheSize];
	pthread_mutex_lock(&g_fitCacheLock);
	if (entry->font == font && entry->glyph == glyph && entry->ascent == room->ascent && entry->descent == room->descent &&
			entry->antialias == room->antialias && entry->flipped == room->flipped) {
		CGFloat fit = entry->fit;
		pthread_mutex_unlock(&g_fitCacheLock);
		return fit;
	}
	pthread_mutex_unlock(&g_fitCacheLock);

	CGFloat fit = glyph_fit(font, glyph, room);
	pthread_mutex_lock(&g_fitCacheLock);
	if (entry->font)
		CFRelease(entry->font);
	*entry = (struct FitEntry) { (CTFontRef) CFRetain(font), glyph, room->ascent, room->descent, room->antialias, room->flipped, fit };
	pthread_mutex_unlock(&g_fitCacheLock);
	return fit;
}

// Unless SetPreserveGlyph is on, a glyph of an outline font that reaches beyond the font's ascent or descent is scaled down
// vertically to fit (Inside Macintosh: Text, "Font Manager", SetPreserveGlyph), so that a line of text stays within its
// own rows, as the glyphs of a bitmap font do (font_ink: what counts as the font's own).
static void draw_glyph_run(CTFontRef font, const CGGlyph *glyphs, const CGPoint *places, CFIndex count, void *info)
{
	const struct GlyphRoom *room = info;
	CFIndex pending = 0; // the first glyph not drawn yet: those that keep their shape are drawn together
	for (CFIndex i = 0; i < count; i++) {
		CGFloat fit = room->ascent > 0 || room->descent > 0 ? cached_glyph_fit(font, glyphs[i], room) : 1;
		if (fit >= 1)
			continue;
		if (i > pending)
			CTFontDrawGlyphs(font, &glyphs[pending], &places[pending], (size_t) (i - pending), room->context);
		CGAffineTransform matrix = CGContextGetTextMatrix(room->context);
		CGContextSetTextMatrix(room->context, CGAffineTransformScale(matrix, 1, fit));
		CTFontDrawGlyphs(font, &glyphs[i], &places[i], 1, room->context);
		CGContextSetTextMatrix(room->context, matrix);
		pending = i + 1;
	}
	if (count > pending)
		CTFontDrawGlyphs(font, &glyphs[pending], &places[pending], (size_t) (count - pending), room->context);
}

// Draws the line of the port's text at the text position, in the fill color
static void draw_glyph_line(const struct QDPort *p, CTLineRef line, CGContextRef ctx)
{
	struct GlyphRoom room = { ctx, 0, 0, QDTextShouldAntialias(p), CGContextGetTextMatrix(ctx).d < 0 };
	if (!GetPreserveGlyph()) {
		CTFontRef font = create_font(p);
		if (font) {
			room.ascent = (short) (CTFontGetAscent(font) + 0.5); // as GetFontInfo rounds them
			room.descent = (short) (CTFontGetDescent(font) + 0.5);
			CFRelease(font);
		}
	}
	for_glyph_runs(p, line, draw_glyph_run, &room);
	if (synthetic_bold(p)) {
		CGContextSaveGState(ctx);
		CGContextTranslateCTM(ctx, 1, 0);
		for_glyph_runs(p, line, draw_glyph_run, &room);
		CGContextRestoreGState(ctx);
	}
}

// The width of one character, without extra width
static double ct_advance(const struct QDPort *p, const void *text, int index)
{
	CTLineRef line = create_line(p, text, (short) index, 1, NULL);
	if (!line)
		return 0;
	int width = glyph_line_width(p, line);
	CFRelease(line);
	return width;
}

struct Ink {
	double left, right, low, high;
	Boolean any;
};

static void add_glyph_ink(CTFontRef font, const CGGlyph *glyphs, const CGPoint *places, CFIndex count, void *info)
{
	struct Ink *ink = info;
	CGRect *boxes = malloc((size_t) count * sizeof(*boxes));
	if (!boxes)
		return;
	CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, glyphs, boxes, count);
	for (CFIndex i = 0; i < count; i++) {
		if (CGRectIsEmpty(boxes[i]))
			continue;
		double x0 = places[i].x + CGRectGetMinX(boxes[i]), x1 = places[i].x + CGRectGetMaxX(boxes[i]);
		double y0 = CGRectGetMinY(boxes[i]), y1 = CGRectGetMaxY(boxes[i]);
		if (!ink->any || x0 < ink->left) ink->left = x0;
		if (!ink->any || x1 > ink->right) ink->right = x1;
		if (!ink->any || y0 < ink->low) ink->low = y0;
		if (!ink->any || y1 > ink->high) ink->high = y1;
		ink->any = true;
	}
	free(boxes);
}

// The smallest whole-pixel rectangle containing the glyph ink, relative to a baseline origin at 0,0. Core Text gives
// glyph boxes in y-up coordinates; QuickDraw rectangles use y down.
static Boolean ct_text_bounds(const struct QDPort *p, const void *text, short byteCount, Rect *bounds)
{
	CTLineRef line = create_line(p, text, 0, byteCount, NULL);
	if (!line)
		return false;
	struct Ink ink = { 0, 0, 0, 0, false };
	for_glyph_runs(p, line, add_glyph_ink, &ink);
	CFRelease(line);
	if (ink.any && synthetic_bold(p))
		ink.right += 1;
	if (ink.any) {
		bounds->left = coordinate(floor(ink.left));
		bounds->right = coordinate(ceil(ink.right));
		bounds->top = coordinate(floor(-ink.high));
		bounds->bottom = coordinate(ceil(-ink.low));
	} else {
		memset(bounds, 0, sizeof(*bounds));
	}
	return true;
}

static void bitmap_text_bounds(const struct QDBitmapFont *font, struct Extras extras, const unsigned char *text, short byteCount, Rect *bounds)
{
	int x = 0, left = 0, right = 0, top = 0, bottom = 0;
	Boolean haveInk = false;
	for (short i = 0; i < byteCount; i++) {
		struct QDBitmapGlyph glyph;
		QDBitmapFontGlyph(font, text[i], &glyph);
		int first, last;
		QDBitmapFontRows(font, &first, &last);
		int from = -glyph.offset < 0 ? -glyph.offset : 0, to = glyph.advance - glyph.offset > glyph.width ? glyph.advance - glyph.offset : glyph.width;
		for (int row = first + font->ascent; row < last + font->ascent; row++)
			for (int column = from; column < to; column++)
				if (QDBitmapGlyphBit(font, &glyph, column, row)) {
					int gx = x + extra_offset(extras, text, i) + glyph.offset + column;
					int gy = row - font->ascent;
					if (!haveInk) {
						left = gx; right = gx + 1; top = gy; bottom = gy + 1; haveInk = true;
					} else {
						if (gx < left) left = gx;
						if (gx + 1 > right) right = gx + 1;
						if (gy < top) top = gy;
						if (gy + 1 > bottom) bottom = gy + 1;
					}
				}
		x += glyph.advance;
	}
	if (haveInk)
		*bounds = (Rect){coordinate(top), coordinate(left), coordinate(bottom), coordinate(right)};
	else
		memset(bounds, 0, sizeof(*bounds));
}

// The ink of text with extra widths: that of each character at its own place
static void spaced_text_bounds(const struct QDPort *p, struct Extras extras, const unsigned char *text, short byteCount, Rect *bounds)
{
	double x = 0;
	Boolean haveInk = false;
	for (int i = 0; i < byteCount; i++) {
		Rect r;
		if (ct_text_bounds(p, text + i, 1, &r) && r.right > r.left && r.bottom > r.top) {
			double offset = floor(x + 0.5);
			r.left = coordinate(r.left + offset);
			r.right = coordinate(r.right + offset);
			if (!haveInk) {
				*bounds = r;
				haveInk = true;
			} else {
				if (r.left < bounds->left) bounds->left = r.left;
				if (r.top < bounds->top) bounds->top = r.top;
				if (r.right > bounds->right) bounds->right = r.right;
				if (r.bottom > bounds->bottom) bounds->bottom = r.bottom;
			}
		}
		x += ct_advance(p, text, i) + extra_of(extras, text[i]);
	}
}

void QDTextBounds(short byteCount, const void *textAddr, Rect *bounds)
{
	struct QDPort *p = text_port();
	if (!bounds)
		return;
	memset(bounds, 0, sizeof(*bounds));
	if (!p || !textAddr || byteCount <= 0)
		return;
	struct QDBitmapFont font;
	if (QDBitmapFontOpen(p->txFont, p->txSize, p->txFace, &font)) {
		bitmap_text_bounds(&font, text_extras(p), (const unsigned char *)textAddr, byteCount, bounds);
		QDBitmapFontClose(&font);
	} else if (has_extras(text_extras(p))) {
		spaced_text_bounds(p, text_extras(p), (const unsigned char *)textAddr, byteCount, bounds);
	} else {
		ct_text_bounds(p, textAddr, byteCount, bounds);
	}
}

// The width of the text in pixels.
static short ct_width(const struct QDPort *p, const void *text, short firstByte, short byteCount)
{
	struct Extras extras = text_extras(p);
	if (has_extras(extras)) {
		double sum = 0;
		for (int i = firstByte; i < firstByte + byteCount; i++)
			sum += ct_advance(p, text, i) + extra_of(extras, ((const unsigned char *) text)[i]);
		return coordinate(floor(sum + 0.5));
	}
	CTLineRef line = create_line(p, text, firstByte, byteCount, NULL);
	if (!line)
		return 0;
	int width = glyph_line_width(p, line);
	CFRelease(line);
	return coordinate(width);
}

void StdText(short byteCount, const void *textAddr, Point numer, Point denom);
short StdTxMeas(short byteCount, const void *textAddr, Point *numer, Point *denom, FontInfo *info);

// Every measurement goes through the measuring procedure of the port (txMeasProc, the standard one is StdTxMeas): TextWidth and
// its variations, GetFontInfo (with no text) and the drawing of text, which advances the pen by the width it measured.
static short measure(struct QDPort *p, const void *text, short firstByte, short byteCount, FontInfo *info)
{
	Point numer = {1, 1}, denom = {1, 1};
	FontInfo scratch;
	CQDProcsPtr procs = p->grafProcs;
	const void *bytes = text ? (const char *) text + firstByte : NULL;
	if (procs && procs->txMeasProc)
		return procs->txMeasProc(byteCount, bytes, &numer, &denom, info ? info : &scratch);
	return StdTxMeas(byteCount, bytes, &numer, &denom, info ? info : &scratch);
}

short TextWidth(const void *text, short firstByte, short byteCount)
{
	struct QDPort *p = text_port();
	if (!p || !text || byteCount <= 0)
		return 0;
	return measure(p, text, firstByte, byteCount, NULL);
}

// charLocs gets byteCount + 1 integers: the first is 0 and each next one the width of the text up to that byte, the last that of all of it
// (Inside Macintosh: Text, chapter 3, "MeasureText").
void MeasureText(short count, const void *textAddr, void *charLocs)
{
	short *locs = charLocs;
	if (!locs || count < 0)
		return;
	locs[0] = 0;
	for (int i = 1; i <= count; i++)
		locs[i] = TextWidth(textAddr, 0, (short) i);
}

short StringWidth(ConstStr255Param s) { return s ? TextWidth(s, 1, s[0]) : 0; }
short CharWidth(CharParameter ch) { unsigned char c = (unsigned char) ch; return TextWidth(&c, 0, 1); }

static void fill_info(const struct QDPort *p, FontInfo *info)
{
	memset(info, 0, sizeof(*info));
	if (!p)
		return;
	struct QDBitmapFont bf;
	if (QDBitmapFontOpen(p->txFont, p->txSize, p->txFace, &bf)) {
		info->ascent = bf.ascent;
		info->descent = bf.descent;
		info->widMax = bf.widMax;
		info->leading = bf.leading;
		QDBitmapFontClose(&bf);
		return;
	}
	CTFontRef font = create_font(p);
	if (!font)
		return;
	CGRect box = CTFontGetBoundingBox(font);
	info->ascent = (short) (CTFontGetAscent(font) + 0.5);
	info->descent = (short) (CTFontGetDescent(font) + 0.5);
	info->leading = (short) (CTFontGetLeading(font) + 0.5);
	// (the quirk of fixed_advance())
	info->widMax = fixed_advance(p) ? (short) fixed_advance(p) : (short) (box.size.width + 0.5);
	info->widMax += synthetic_bold(p) ? 1 : 0;
	CFRelease(font);
}

OSErr FetchFontInfo(SInt16 fontID, SInt16 fontSize, SInt16 fontStyle, FontInfo *info)
{
	if (!info)
		return paramErr;
	struct QDPort request;
	memset(&request, 0, sizeof(request));
	request.txFont = fontID;
	request.txSize = fontSize;
	request.txFace = (Style)fontStyle;
	fill_info(&request, info);
	return noErr;
}

// The metrics of the current port's font and size: ascent, descent, leading and the widest character, in Fixed points. The
// width table handle of the record is NULL (there is no width table).
void FontMetrics(FMetricRecPtr theMetrics)
{
	struct QDPort *p = text_port();
	if (!theMetrics)
		return;
	memset(theMetrics, 0, sizeof(*theMetrics));
	if (!p)
		return;
	struct QDBitmapFont bf;
	if (QDBitmapFontOpen(p->txFont, p->txSize, p->txFace, &bf)) {
		theMetrics->ascent = (Fixed) bf.ascent << 16;
		theMetrics->descent = (Fixed) bf.descent << 16;
		theMetrics->leading = (Fixed) bf.leading << 16;
		theMetrics->widMax = (Fixed) bf.widMax << 16;
		QDBitmapFontClose(&bf);
		return;
	}
	CTFontRef font = create_font(p);
	if (!font)
		return;
	CGRect box = CTFontGetBoundingBox(font);
	theMetrics->ascent = (Fixed) (CTFontGetAscent(font) * 65536.0 + 0.5);
	theMetrics->descent = (Fixed) (CTFontGetDescent(font) * 65536.0 + 0.5);
	theMetrics->leading = (Fixed) (CTFontGetLeading(font) * 65536.0 + 0.5);
	theMetrics->widMax = (Fixed) (box.size.width * 65536.0 + 0.5);
	CFRelease(font);
}

static UInt8 metric_byte(CGFloat value)
{
	long rounded = (long) (value + 0.5);
	return rounded < 0 ? 0 : rounded > 255 ? 255 : (UInt8) rounded;
}

// The font for a request, as QuickDraw asks for it before it draws or measures text: the record belongs to the Font
// Manager and every call fills in the same one. The family, size and style are those of the request, resolved as for
// drawing (an unknown family is the application font, size 0 is 12 points). The metrics (ascent, descent, widMax,
// leading) are the font's at the requested size, unscaled and without the styles, in pixels up to 255. curStyle has
// the styles of the request that the font provides itself (bold and italic, when the family has such a face) and the bold
// that QuickDraw makes itself, for which boldPixels and extra are 1 (measured on Mac OS X 10.14.4); the other styles are
// not drawn by Darling's QuickDraw, and the other values with which it would draw them are 0. There is no font resource:
// fontHandle is NULL. The
// scaling factors are those of the request (the font is scaled exactly).
// Reference: Font Manager Reference, FMInput and FMOutput; Inside Macintosh: Text, "Font Manager".
FMOutPtr FMSwapFont(const FMInput *inRec)
{
	static FMOutput output;
	Style provided = 0;
	CTFontRef font;
	memset(&output, 0, sizeof(output));
	if (!inRec) {
		output.errNum = paramErr;
		return &output;
	}
	output.numer = inRec->numer;
	output.denom = inRec->denom;
	font = create_font_for(inRec->family, inRec->size, inRec->face, &provided);
	if (!font) {
		output.errNum = fontNotDeclared;
		return &output;
	}
	CGRect box = CTFontGetBoundingBox(font);
	output.ascent = metric_byte(CTFontGetAscent(font));
	output.descent = metric_byte(CTFontGetDescent(font));
	output.widMax = metric_byte(box.size.width);
	UInt8 leading = metric_byte(CTFontGetLeading(font));
	output.leading = (SInt8) (leading > 127 ? 127 : leading);
	output.curStyle = (SInt8) provided;
	if (inRec->face & kQDBold && !(provided & kQDBold)) {
		output.curStyle |= kQDBold;
		output.boldPixels = 1;
		output.extra = 1;
	}
	CFRelease(font);
	return &output;
}

// Whether the port's text at the size scaled by numer over denom (vertically) is drawn with a bitmap font
static Boolean uses_bitmap_font(const struct QDPort *p, Point numer, Point denom)
{
	long size = p->txSize > 0 ? p->txSize : 12;
	struct QDBitmapFont bf;
	if (!gScalingDisabled && numer.v > 0 && denom.v > 0)
		size = size * numer.v / denom.v;
	if (!QDBitmapFontOpen(p->txFont, coordinate(size), p->txFace, &bf))
		return false;
	QDBitmapFontClose(&bf);
	return true;
}

Boolean IsOutline(Point numer, Point denom)
{
	struct QDPort *p = text_port();
	return p && !uses_bitmap_font(p, numer, denom);
}

static Fixed fixed_from(double value)
{
	return (Fixed) floor(value * 65536.0 + 0.5);
}

// The metrics of the glyphs of the text in the port's outline font, scaled by numer over denom: the advance width, left side
// bearing and bounding box of each, and the highest and lowest point of all of them. Every result pointer may be NULL.
// The vertical values count upwards from the baseline, as yMin of a descender is negative. A box is relative to its own
// glyph's origin (GUESS FO1: top is the upper edge, a positive number above the baseline).
OSErr OutlineMetrics(short byteCount, const void *textPtr, Point numer, Point denom, short *yMax, short *yMin,
		Fixed *awArray, Fixed *lsbArray, Rect *boundsArray)
{
	struct QDPort *p = text_port();
	if (!p || byteCount < 0 || (byteCount > 0 && !textPtr))
		return paramErr;
	if (uses_bitmap_font(p, numer, denom))
		return fontNotOutlineErr;
	CTFontRef font = create_font(p);
	if (!font)
		return fontNotDeclared;
	double sx = numer.h > 0 && denom.h > 0 ? (double) numer.h / denom.h : 1;
	double sy = numer.v > 0 && denom.v > 0 ? (double) numer.v / denom.v : 1;
	short highest = 0, lowest = 0;
	Boolean haveInk = false;
	for (short i = 0; i < byteCount; i++) {
		CFStringRef string = CFStringCreateWithBytes(NULL, (const UInt8 *) textPtr + i, 1, kCFStringEncodingMacRoman, false);
		UniChar character = string ? CFStringGetCharacterAtIndex(string, 0) : 0;
		if (string)
			CFRelease(string);
		CGGlyph glyph = 0;   // the missing glyph, for a character the font does not have
		CTFontGetGlyphsForCharacters(font, &character, &glyph, 1);
		CGSize advance = CGSizeZero;
		CGRect box = CGRectZero;
		CTFontGetAdvancesForGlyphs(font, kCTFontOrientationDefault, &glyph, &advance, 1);
		CTFontGetBoundingRectsForGlyphs(font, kCTFontOrientationDefault, &glyph, &box, 1);
		Rect r = {0, 0, 0, 0};
		double left = 0;
		if (!CGRectIsEmpty(box)) {
			left = CGRectGetMinX(box) * sx;
			r.left = coordinate(floor(left));
			r.right = coordinate(ceil(CGRectGetMaxX(box) * sx));
			r.top = coordinate(ceil(CGRectGetMaxY(box) * sy));
			r.bottom = coordinate(floor(CGRectGetMinY(box) * sy));
			if (!haveInk || r.top > highest)
				highest = r.top;
			if (!haveInk || r.bottom < lowest)
				lowest = r.bottom;
			haveInk = true;
		}
		if (awArray)
			awArray[i] = fixed_from(advance.width * sx);
		if (lsbArray)
			lsbArray[i] = fixed_from(left);
		if (boundsArray)
			boundsArray[i] = r;
	}
	CFRelease(font);
	if (yMax)
		*yMax = highest;
	if (yMin)
		*yMin = lowest;
	return noErr;
}

void GetFontInfo(FontInfo *info)
{
	struct QDPort *p = text_port();
	if (!info)
		return;
	if (!p) {
		memset(info, 0, sizeof(*info));
		return;
	}
	measure(p, NULL, 0, 0, info);
}

// The standard measuring procedure: the metrics of the port's font into *info (also for no text) and the width of the text,
// scaled by numer over denom (the horizontal parts, when both are not zero).
short StdTxMeas(short byteCount, const void *textAddr, Point *numer, Point *denom, FontInfo *info)
{
	struct QDPort *p = text_port();
	if (info)
		fill_info(p, info);
	if (!p || !textAddr || byteCount <= 0)
		return 0;
	short width;
	struct QDBitmapFont bf;
	if (QDBitmapFontOpen(p->txFont, p->txSize, p->txFace, &bf)) {
		width = (short) (QDBitmapFontWidth(&bf, (const unsigned char *) textAddr, byteCount)
				+ extra_offset(text_extras(p), (const unsigned char *) textAddr, byteCount));
		QDBitmapFontClose(&bf);
	} else {
		width = ct_width(p, textAddr, 0, byteCount);
	}
	if (numer && denom && numer->h > 0 && denom->h > 0)
		width = (short) ((long) width * numer->h / denom->h);
	return width;
}

// Set while grayishTextOr draws in a 1-bit map: of the glyphs only every other pixel is drawn, in a checkerboard of the port's
// coordinates.
static __thread Boolean gDitherText;

static Boolean dithered_away(int x, int y)
{
	return gDitherText && ((x + y) & 1) != 0;
}

// Text in a map of fewer than 16 bits per pixel, which no Quartz context draws into: the line is drawn into a 32-bit bitmap of its
// own, and the pixels that the glyphs cover by half or more are the glyph (the look of a bitmap font: no intermediate colors in a map
// with a color table); in the copy and pattern copy modes the box of the text is first erased with the background color (Imaging With
// QuickDraw, "Text Transfer Modes": srcCopy draws the background, srcOr only the glyphs). The other Boolean source modes act on the
// glyph as on a black source pixel and on the rest of the box as on a white one (Imaging With QuickDraw, Table 4-1): srcXor inverts
// the glyph and srcBic paints it in the background color; notSrcCopy paints the glyph in the background color and the rest of the box
// in the foreground color, and notSrcOr, notSrcXor and notSrcBic paint, invert and erase the rest of the box and leave the glyph.
static void draw_text_indexed(struct QDPort *p, CTLineRef line, CGFloat ascent, CGFloat descent, double width, int penX, double background)
{
	int w = (int) width + 3, h = (int) (ascent + descent) + 3, baseRow = h - ((int) descent + 2);
	uint8_t *bits = calloc((size_t) w * (size_t) h, 4);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	if (bits == NULL || space == NULL) {
		free(bits);
		if (space)
			CGColorSpaceRelease(space);
		return;
	}
	CGContextRef ctx = CGBitmapContextCreate(bits, (size_t) w, (size_t) h, 8, (size_t) w * 4, space,
			kCGBitmapByteOrder32Big | kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	if (ctx == NULL) {
		free(bits);
		return;
	}
	CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
	CGContextSetShouldAntialias(ctx, QDTextShouldAntialias(p));
	CGContextSetShouldSmoothFonts(ctx, QDTextShouldAntialias(p));
	CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
	CGContextSetTextPosition(ctx, 1, h - baseRow); // the baseline on a row boundary
	draw_glyph_line(p, line, ctx);
	CGContextRelease(ctx);
	int left = penX - 1, top = p->penLoc.v - baseRow;
	int above = (int) (p->penLoc.v - ascent), below = (int) ceil(p->penLoc.v + descent);
	if (p->txMode >= notSrcCopy && p->txMode <= notSrcBic) {
		// the box of the text: the background width of the line (its advance), or the line's own width for the later pieces of a
		// line drawn a character at a time
		int boxWidth = (int) ceil(background > 0 ? background : width);
		if (p->txMode == notSrcCopy) {
			QDPortPlotArea(p, penX, above, boxWidth, below - above, NULL, 0, 0, p->fgColor);
			QDPortPlotArea(p, left, top, w, h, bits + 3, 4, w * 4, p->bkColor);
		} else {
			for (int y = above; y < below; y++)
				for (int x = penX; x < penX + boxWidth; x++) {
					int col = x - left, row = y - top;
					if (col >= 0 && col < w && row >= 0 && row < h && bits[((size_t) row * w + col) * 4 + 3] >= 128)
						continue;
					if (p->txMode == notSrcXor)
						QDPortInvert(p, x, y);
					else
						QDPortPlot(p, x, y, p->txMode == notSrcOr ? p->fgColor : p->bkColor);
				}
		}
		free(bits);
		return;
	}
	if (gDitherText)
		for (int row = 0; row < h; row++)
			for (int col = 0; col < w; col++)
				if (dithered_away(left + col, top + row))
					bits[((size_t) row * w + col) * 4 + 3] = 0;
	if (p->txMode == kQDSrcCopy || p->txMode == kQDPatCopy)
		QDPortPlotArea(p, penX, above, (int) ceil(background), below - above, NULL, 0, 0, p->bkColor);
	if (p->txMode == srcXor) {
		for (int row = 0; row < h; row++)
			for (int col = 0; col < w; col++)
				if (bits[((size_t) row * w + col) * 4 + 3] >= 128)
					QDPortInvert(p, left + col, top + row);
	} else
		QDPortPlotArea(p, left, top, w, h, bits + 3, 4, w * 4, p->txMode == srcBic ? p->bkColor : p->fgColor);
	free(bits);
}

// Text in a bitmap font, a pixel at a time (QDPortPlot and QDPortInvert, which apply the clip). The characters are drawn from the pen
// location on the baseline. The pixels of a character's cell (its advance wide, from the font's ascent above the baseline to its descent
// below) and of its image are drawn by the transfer mode: the srcCopy and patCopy modes give the glyph the foreground color and
// the rest of the cell the background color; srcOr and patOr paint the foreground color where the glyph is, srcXor and patXor
// invert there, srcBic and patBic paint the background color; the notSrc modes do the same with the glyph's complement over the cell.
// Styles are not synthesized: the font of the resource is drawn as it is.
static void draw_bitmap_text(struct QDPort *p, const struct QDBitmapFont *f, const unsigned char *text, short byteCount)
{
	int mode = p->txMode & 7, op = mode & 3, complement = mode >= 4;
	int x0 = p->penLoc.h, baseline = p->penLoc.v;
	struct Extras extras = text_extras(p);
	for (short i = 0; i < byteCount; i++) {
		struct QDBitmapGlyph g;
		QDBitmapFontGlyph(f, text[i], &g);
		int cell = g.advance + extra_offset(extras, text, i + 1) - extra_offset(extras, text, i);
		int imageLeft = x0 + g.offset, imageRight = imageLeft + g.width;
		int left = x0 < imageLeft ? x0 : imageLeft, right = x0 + cell > imageRight ? x0 + cell : imageRight;
		int top, bottom;
		QDBitmapFontRows(f, &top, &bottom);
		for (int row = top; row < bottom; row++) {
			for (int x = left; x < right; x++) {
				Boolean inCell = x >= x0 && x < x0 + cell;
				Boolean glyph = QDBitmapGlyphBit(f, &g, x - imageLeft, row + f->ascent);
				if ((!inCell && !glyph) || dithered_away(x, baseline + row))
					continue;
				Boolean ink = glyph != complement;
				if (op == 0)
					QDPortPlot(p, x, baseline + row, ink ? p->fgColor : p->bkColor);
				else if (ink && op == 1)
					QDPortPlot(p, x, baseline + row, p->fgColor);
				else if (ink && op == 2)
					QDPortInvert(p, x, baseline + row);
				else if (ink && op == 3)
					QDPortPlot(p, x, baseline + row, p->bkColor);
			}
		}
		x0 += cell;
	}
}

static void draw_text_pixels(struct QDPort *p, const void *text, short byteCount, short advance)
{
	// the place the text can be drawn in (the pen location on the baseline, the glyphs above it and below): what the program wrote into the
	// screen's memory there comes first
	short reach = (short) ((p->txSize > 12 ? p->txSize : 12) * 2);
	Rect box = { (short) (p->penLoc.v - reach), (short) (p->penLoc.h - reach), (short) (p->penLoc.v + reach), (short) (p->penLoc.h + advance + reach) };

	QDPortTakeScreenWrites(p, &box);
	struct QDBitmapFont bf;
	if (QDBitmapFontOpen(p->txFont, p->txSize, p->txFace, &bf)) {
		if ((p->txMode & 3) != 2)
			QDPortColorsBegin(p);
		draw_bitmap_text(p, &bf, (const unsigned char *) text, byteCount);
		QDPortColorsEnd();
		QDBitmapFontClose(&bf);
		return;
	}
	// Text with extra widths is drawn a character at a time, the background of all of it with the first
	struct Extras extras = text_extras(p);
	int pieces = has_extras(extras) ? byteCount : 1;
	short length = pieces == 1 ? byteCount : 1;
	CGContextRef ctx = NULL;
	if (p->pixMap.pixelSize < 16) {
		const RGBColor black = { 0, 0, 0 };
		double offset = 0;
		if ((p->txMode & 3) != 2)
			QDPortColorsBegin(p);
		for (int i = 0; i < pieces; i++) {
			CTLineRef line = create_line(p, text, (short) i, length, &black);
			if (!line)
				continue;
			CGFloat ascent, descent;
			CTLineGetTypographicBounds(line, &ascent, &descent, NULL);
			int width = glyph_line_width(p, line);
			draw_text_indexed(p, line, ascent, descent, width, p->penLoc.h + (int) floor(offset + 0.5),
					pieces == 1 ? width : i == 0 ? advance : 0);
			CFRelease(line);
			if (pieces > 1)
				offset += width + extra_of(extras, ((const unsigned char *) text)[i]);
		}
		QDPortColorsEnd();
		return;
	}
	if (QDBeginCGContextIn((CGrafPtr) gCurrentPort, &ctx, &box) != noErr || !ctx)
		return;
	CGFloat fg[4] = { p->fgColor.red / 65535.0, p->fgColor.green / 65535.0, p->fgColor.blue / 65535.0, 1 };
	const RGBColor *glyph = p->txMode == notSrcCopy || p->txMode == srcBic ? &p->bkColor : &p->fgColor;
	CGFloat bk[4] = { p->bkColor.red / 65535.0, p->bkColor.green / 65535.0, p->bkColor.blue / 65535.0, 1 };
	double offset = 0;
	for (int i = 0; i < pieces; i++) {
		CTLineRef line = create_line(p, text, (short) i, length, glyph);
		if (!line)
			continue;
		CGFloat ascent, descent;
		CTLineGetTypographicBounds(line, &ascent, &descent, NULL);
		int width = glyph_line_width(p, line);
		short height = (short) (p->portRect.bottom - p->portRect.top);
		// The context already follows the port rectangle (x is the local x): only flip to QuickDraw's y down.
		CGContextSaveGState(ctx);
		CGContextSetShouldAntialias(ctx, QDTextShouldAntialias(p));
		CGContextSetShouldSmoothFonts(ctx, QDTextShouldAntialias(p));
		CGContextTranslateCTM(ctx, 0, height);
		CGContextScaleCTM(ctx, 1, -1);
		Rect clip;
		if (p->clipRgn && GetRegionBounds(p->clipRgn, &clip))
			CGContextClipToRect(ctx, CGRectMake(clip.left, clip.top, clip.right - clip.left, clip.bottom - clip.top));
		if (i == 0 && (p->txMode == kQDSrcCopy || p->txMode == kQDPatCopy || p->txMode == notSrcCopy)) {
			CGContextSetRGBFillColor(ctx, p->txMode == notSrcCopy ? fg[0] : bk[0], p->txMode == notSrcCopy ? fg[1] : bk[1],
					p->txMode == notSrcCopy ? fg[2] : bk[2], 1);
			CGContextFillRect(ctx, CGRectMake(p->penLoc.h, p->penLoc.v - ascent, pieces == 1 ? width : advance, ascent + descent));
		}
		// the glyphs are filled with the foreground color; notSrcCopy, which swaps the colors (Imaging With QuickDraw, Table 4-1), and
		// srcBic fill them with the background color
		CGContextSetRGBFillColor(ctx, glyph->red / 65535.0, glyph->green / 65535.0, glyph->blue / 65535.0, 1);
		CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1, -1));
		CGContextSetTextPosition(ctx, p->penLoc.h + floor(offset + 0.5), p->penLoc.v);
		draw_glyph_line(p, line, ctx);
		CGContextRestoreGState(ctx);
		CFRelease(line);
		if (pieces > 1)
			offset += width + extra_of(extras, ((const unsigned char *) text)[i]);
	}
	QDEndCGContext((CGrafPtr) gCurrentPort, &ctx);
}

// grayishTextOr draws the glyphs as srcOr does, dimmed: in color with the color halfway between the foreground and the background
// color, and in black and white with a dithered glyph (Inside Macintosh: Text, "The grayishTextOr Transfer Mode").
// On Mac OS X 10.14.4 (i386) each component is the mean of the two, rounded down; there a 1-bit offscreen world shows the glyphs
// solid, and the dithering that the book describes is followed here.
// GUESS: the dither is a checkerboard of the port's coordinates. Test: tests/src/qd_text_grayish.c
static void draw_text_grayish(struct QDPort *p, const void *text, short byteCount, short advance)
{
	RGBColor fg = p->fgColor;
	short mode = p->txMode;

	if (p->pixMap.pixelSize == 1)
		gDitherText = true;
	else {
		p->fgColor.red = (unsigned short) (((unsigned) fg.red + p->bkColor.red) / 2);
		p->fgColor.green = (unsigned short) (((unsigned) fg.green + p->bkColor.green) / 2);
		p->fgColor.blue = (unsigned short) (((unsigned) fg.blue + p->bkColor.blue) / 2);
	}
	p->txMode = srcOr;
	draw_text_pixels(p, text, byteCount, advance);
	p->txMode = mode;
	p->fgColor = fg;
	gDitherText = false;
}

static void draw_text(struct QDPort *p, const void *text, short byteCount, short advance)
{
	QDScreenDrawingBegin();
	if (p->txMode == grayishTextOr)
		draw_text_grayish(p, text, byteCount, advance);
	else
		draw_text_pixels(p, text, byteCount, advance);
	QDScreenDrawingEnd();
}

// The standard text procedure: draws the text at the pen location and moves the pen by the width that the measuring procedure of
// the port gives. numer and denom, the scaling of the text, are not used.
// QUIRK: the pen moves by the width when the pen is hidden, and while a picture is recorded (which hides the pen), although
// nothing is drawn. Observed black-box on Mac OS X 10.14.4 (i386, tier 2): a hidden DrawString moved the pen as far as a visible one,
// and the pen advanced by the widths of three text calls while a picture was open. Test: tests/src/qd_std_procs.c (testText,
// quirk_hidden_pen_text_moves_the_pen) and tests/src/qd_picture_text.c.
void StdText(short byteCount, const void *textAddr, Point numer, Point denom)
{
	struct QDPort *p = text_port();
	(void) numer;
	(void) denom;
	if (!p || !textAddr || byteCount <= 0)
		return;
	short advance = measure(p, textAddr, 0, byteCount, NULL);
	if (!QDStdDrawingHidden(p))
		draw_text(p, textAddr, byteCount, advance);
	p->penLoc.h = (short) (p->penLoc.h + advance);
}

void DrawText(const void *text, short firstByte, short byteCount)
{
	struct QDPort *p = text_port();
	if (!p || !text || byteCount <= 0)
		return;
	Point one = {1, 1};
	const void *bytes = (const char *) text + firstByte;
	CQDProcsPtr procs = p->grafProcs;
	if (procs && procs->textProc)
		procs->textProc(byteCount, bytes, one, one);
	else
		StdText(byteCount, bytes, one, one);
}

void DrawString(ConstStr255Param s) { if (s) DrawText(s, 1, s[0]); }
void DrawChar(CharParameter ch) { unsigned char c = (unsigned char) ch; DrawText(&c, 0, 1); }

#endif /* !__LP64__ */
