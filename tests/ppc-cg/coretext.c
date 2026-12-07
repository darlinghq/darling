// Copyright (C) 2026 Lubos Dolezel
// A CoreText program for 32-bit PowerPC (Mac OS X 10.5), linked with the ppc slice of CoreText: it makes a font
// (FreeType and fontconfig of the host, through the host-library bridge), lays out and draws a line and a frame in a
// bitmap context, sorts the matching font descriptors with a callback, and checks the results.
//
// The bitmap context is 8 bits per component, RGBA, alpha premultiplied and last, so a pixel is the bytes R, G, B, A in
// memory on either byte order.
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <stdio.h>
#include <string.h>

static int failures;

// cond is evaluated once
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

enum { W = 160, H = 48 };

// The number of pixels darker than mid grey in the rows [top, bottom) of the context's memory
static int darkPixels(const unsigned char* pixels, int top, int bottom)
{
	int count = 0;
	for (int y = top; y < bottom; y++)
		for (int x = 0; x < W; x++)
			if (pixels[(y * W + x) * 4] < 128)
				count++;
	return count;
}

static CGContextRef whiteContext(CGColorSpaceRef rgb, unsigned char* pixels)
{
	CGContextRef c = CGBitmapContextCreate(pixels, W, H, 8, W * 4, rgb, kCGImageAlphaPremultipliedLast);
	CGContextSetRGBFillColor(c, 1, 1, 1, 1);
	CGContextFillRect(c, CGRectMake(0, 0, W, H));
	return c;
}

struct sortContext {
	int calls;
	int refConSeen;
};

static CFComparisonResult compareNames(CTFontDescriptorRef first, CTFontDescriptorRef second, void* refCon)
{
	struct sortContext* context = refCon;
	context->calls++;
	context->refConSeen = 1;
	CFStringRef a = CTFontDescriptorCopyAttribute(first, kCTFontNameAttribute);
	CFStringRef b = CTFontDescriptorCopyAttribute(second, kCTFontNameAttribute);
	CFComparisonResult result = a && b ? CFStringCompare(a, b, 0) : kCFCompareEqualTo;
	if (a)
		CFRelease(a);
	if (b)
		CFRelease(b);
	return result;
}

int main(void)
{
	// unbuffered, so that the checks before a crash are printed
	setvbuf(stdout, NULL, _IONBF, 0);
	CTFontRef font = CTFontCreateWithName(CFSTR("Liberation Sans"), 24, NULL);
	CHECK(font != NULL, "CTFontCreateWithName Liberation Sans 24");
	if (font == NULL)
		return 1;
	CFStringRef family = CTFontCopyFamilyName(font);
	char name[128] = "";
	if (family)
		CFStringGetCString(family, name, sizeof(name), kCFStringEncodingUTF8);
	CHECK(strcmp(name, "Liberation Sans") == 0, "CTFontCopyFamilyName (%s)", name);
	if (family)
		CFRelease(family);
	CGFloat ascent = CTFontGetAscent(font), descent = CTFontGetDescent(font), size = CTFontGetSize(font);
	CHECK(size == 24 && ascent > 15 && ascent < 26 && descent > 2 && descent < 10,
	      "CTFontGetSize %g, CTFontGetAscent %g, CTFontGetDescent %g", (double) size, (double) ascent, (double) descent);
	UniChar characters[2] = { 'H', 'i' };
	CGGlyph glyphs[2] = { 0, 0 };
	CHECK(CTFontGetGlyphsForCharacters(font, characters, glyphs, 2) && glyphs[0] != 0 && glyphs[1] != 0
	          && glyphs[0] != glyphs[1], "CTFontGetGlyphsForCharacters (%u, %u)", glyphs[0], glyphs[1]);
	CGSize advances[2];
	double total = CTFontGetAdvancesForGlyphs(font, kCTFontHorizontalOrientation, glyphs, advances, 2);
	CHECK(advances[0].width > advances[1].width && total > 15 && total < 40,
	      "CTFontGetAdvancesForGlyphs (%g + %g = %g)", (double) advances[0].width, (double) advances[1].width, total);

	// A line
	const void* keys[] = { kCTFontAttributeName };
	const void* values[] = { font };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, keys, values, 1, &kCFTypeDictionaryKeyCallBacks,
	                                                &kCFTypeDictionaryValueCallBacks);
	CFAttributedStringRef text = CFAttributedStringCreate(NULL, CFSTR("Hello"), attributes);
	CTLineRef line = CTLineCreateWithAttributedString(text);
	CHECK(line != NULL && CTLineGetGlyphCount(line) == 5, "CTLineCreateWithAttributedString, 5 glyphs (%ld)",
	      line ? (long) CTLineGetGlyphCount(line) : -1L);
	CGFloat lineAscent = 0, lineDescent = 0, leading = 0;
	double width = CTLineGetTypographicBounds(line, &lineAscent, &lineDescent, &leading);
	CHECK(width > 40 && width < 80 && lineAscent == ascent, "CTLineGetTypographicBounds (width %g, ascent %g)", width,
	      (double) lineAscent);
	CFArrayRef runs = CTLineGetGlyphRuns(line);
	CHECK(runs != NULL && CFArrayGetCount(runs) == 1, "CTLineGetGlyphRuns, one run");
	CFIndex index = CTLineGetStringIndexForPosition(line, CGPointMake(width + 10, 0));
	CHECK(index == 5, "CTLineGetStringIndexForPosition past the end (%ld)", (long) index);

	CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
	static unsigned char pixels[W * H * 4];
	CGContextRef c = whiteContext(rgb, pixels);
	CGContextSetRGBFillColor(c, 0, 0, 0, 1);
	CGContextSetTextPosition(c, 4, 30);
	CTLineDraw(line, c);
	CGContextFlush(c);
	// The baseline is at y = 30 from the bottom: the glyphs are in the rows above row H - 30 of the memory
	int above = darkPixels(pixels, 0, H - 30), below = darkPixels(pixels, H - 24, H);
	CHECK(above > 40 && below == 0, "CTLineDraw: %d dark pixels above the baseline, %d well below it", above, below);
	CGContextRelease(c);

	// A frame of two lines in a rectangle
	CFAttributedStringRef twoLines = CFAttributedStringCreate(NULL, CFSTR("one\ntwo"), attributes);
	CTFramesetterRef framesetter = CTFramesetterCreateWithAttributedString(twoLines);
	CGMutablePathRef path = CGPathCreateMutable();
	CGPathAddRect(path, NULL, CGRectMake(0, 0, W, 2 * H));
	CTFrameRef frame = CTFramesetterCreateFrame(framesetter, CFRangeMake(0, 0), path, NULL);
	CFArrayRef lines = frame ? CTFrameGetLines(frame) : NULL;
	CHECK(lines != NULL && CFArrayGetCount(lines) == 2, "CTFramesetterCreateFrame, two lines (%ld)",
	      lines ? (long) CFArrayGetCount(lines) : -1L);
	CGPoint origins[2] = { { 0, 0 }, { 0, 0 } };
	if (lines != NULL && CFArrayGetCount(lines) == 2)
		CTFrameGetLineOrigins(frame, CFRangeMake(0, 2), origins);
	CHECK(origins[0].y > origins[1].y, "CTFrameGetLineOrigins, the first line above (%g, %g)", (double) origins[0].y,
	      (double) origins[1].y);
	CFRange visible = frame ? CTFrameGetVisibleStringRange(frame) : CFRangeMake(0, 0);
	CHECK(visible.location == 0 && visible.length == 7, "CTFrameGetVisibleStringRange (%ld, %ld)",
	      (long) visible.location, (long) visible.length);

	// Line breaking (ICU's line break iterator): a line that does not fit is broken after a space, and a frame
	// narrower than the text has more than one line
	CFStringRef sentence = CFSTR("alpha beta gamma delta");
	CFAttributedStringRef words = CFAttributedStringCreate(NULL, sentence, attributes);
	CTLineRef whole = CTLineCreateWithAttributedString(words);
	double wholeWidth = whole ? CTLineGetTypographicBounds(whole, NULL, NULL, NULL) : 0;
	CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedString(words);
	CFIndex lineBreak = typesetter ? CTTypesetterSuggestLineBreak(typesetter, 0, wholeWidth * 0.6) : 0;
	CHECK(lineBreak > 0 && lineBreak < CFStringGetLength(sentence) &&
	      CFStringGetCharacterAtIndex(sentence, lineBreak - 1) == ' ',
	      "CTTypesetterSuggestLineBreak at %g of %g points: after a space (%ld)", wholeWidth * 0.6, wholeWidth,
	      (long) lineBreak);
	CTFramesetterRef wrapper = CTFramesetterCreateWithAttributedString(words);
	CGMutablePathRef narrow = CGPathCreateMutable();
	CGPathAddRect(narrow, NULL, CGRectMake(0, 0, wholeWidth * 0.6, 4 * H));
	CTFrameRef wrapped = wrapper ? CTFramesetterCreateFrame(wrapper, CFRangeMake(0, 0), narrow, NULL) : NULL;
	CFArrayRef wrappedLines = wrapped ? CTFrameGetLines(wrapped) : NULL;
	CFIndex wrappedCount = wrappedLines ? CFArrayGetCount(wrappedLines) : 0;
	int atSpaces = wrappedCount > 1;
	for (CFIndex i = 0; atSpaces && i + 1 < wrappedCount; i++) {
		CFRange r = CTLineGetStringRange(CFArrayGetValueAtIndex(wrappedLines, i));
		atSpaces = r.length > 0 && CFStringGetCharacterAtIndex(sentence, r.location + r.length - 1) == ' ';
	}
	CHECK(atSpaces, "CTFramesetterCreateFrame in a narrow rectangle: %ld lines, broken after spaces", (long) wrappedCount);

	// The descriptors of a collection, sorted with a callback
	CTFontCollectionRef collection = CTFontCollectionCreateFromAvailableFonts(NULL);
	struct sortContext sort = { 0, 0 };
	CFArrayRef sorted = collection ? CTFontCollectionCreateMatchingFontDescriptorsSortedWithCallback(collection,
	                                                                                               compareNames, &sort)
	                               : NULL;
	CFIndex count = sorted ? CFArrayGetCount(sorted) : 0;
	int ordered = count > 1;
	for (CFIndex i = 1; ordered && i < count; i++)
		ordered = compareNames(CFArrayGetValueAtIndex(sorted, i - 1), CFArrayGetValueAtIndex(sorted, i), &sort)
		          != kCFCompareGreaterThan;
	CHECK(count > 1 && sort.calls > 0 && sort.refConSeen && ordered,
	      "CTFontCollectionCreateMatchingFontDescriptorsSortedWithCallback (%ld descriptors, %d calls)", (long) count,
	      sort.calls);

	CFURLRef notAFont = CFURLCreateWithFileSystemPath(NULL, CFSTR("/usr/lib/libSystem.B.dylib"), kCFURLPOSIXPathStyle,
	                                                  false);
	CHECK(!CTFontManagerIsSupportedFont(notAFont), "CTFontManagerIsSupportedFont, a library");

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
