// Copyright (C) 2026 Lubos Dolezel
// Draws a neutral grey in a bitmap context whose pixels are 32-bit little-endian words, ARGB, alpha premultiplied
// (kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little), so a pixel is the bytes B, G, R, A in memory on either
// byte order of the host, and checks that every pixel stays neutral (B == G == R) and that the alpha is what was asked.
// It covers a filled rectangle and text, with a DeviceGray colour that is opaque and one at alpha 0.9, over a
// transparent background and over an opaque neutral one (how the Menu Manager draws a menu).
//
// Run it in the guest: `darling shell <program>` prints a line for each check and "PASS" (or exits with 1).
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

enum { W = 120, H = 40 };

static CGContextRef makeContext(unsigned char* pixels)
{
	CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
	CGContextRef c = CGBitmapContextCreate(pixels, W, H, 8, W * 4,
		rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(rgb);
	return c;
}

// Counts the pixels whose colour channels differ (not neutral) and the pixels that are not transparent
static void scan(const unsigned char* pixels, int* nonNeutral, int* painted, int* maxAlpha)
{
	*nonNeutral = *painted = *maxAlpha = 0;
	for (int i = 0; i < W * H; i++)
	{
		const unsigned char* p = pixels + i * 4;
		if (p[3])
			(*painted)++;
		if (p[3] > *maxAlpha)
			*maxAlpha = p[3];
		if (p[0] != p[1] || p[1] != p[2])
			(*nonNeutral)++;
	}
}

static void checkGray(const char* what, CGFloat gray, CGFloat alpha, int text, int opaque)
{
	unsigned char* pixels = calloc(W * 4, H);
	CGContextRef c = makeContext(pixels);
	CGColorSpaceRef grayspace = CGColorSpaceCreateDeviceGray();
	CGFloat comps[2] = { gray, alpha };
	CGColorRef color = CGColorCreate(grayspace, comps);

	if (opaque)
	{
		CGContextSetRGBFillColor(c, 0.95, 0.95, 0.95, 1);
		CGContextFillRect(c, CGRectMake(0, 0, W, H));
	}
	if (text)
	{
		CTFontRef font = opaque ? CTFontCreateUIFontForLanguage(kCTFontUIFontMenuItem, 14, NULL)
			: CTFontCreateWithName(CFSTR("Helvetica"), 22, NULL);
		CFStringRef keys[2] = { kCTFontAttributeName, kCTForegroundColorAttributeName };
		CFTypeRef values[2] = { font, color };
		CFDictionaryRef attrs = CFDictionaryCreate(NULL, (const void**) keys, (const void**) values, 2,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFAttributedStringRef str = CFAttributedStringCreate(NULL, CFSTR("Hamburgefons"), attrs);
		CTLineRef line = CTLineCreateWithAttributedString(str);
		CGContextSetTextPosition(c, 4, 12);
		CTLineDraw(line, c);
		CFRelease(line);
		CFRelease(str);
		CFRelease(attrs);
		CFRelease(font);
	}
	else
	{
		CGContextSetFillColorWithColor(c, color);
		CGContextFillRect(c, CGRectMake(10, 10, 60, 20));
	}

	int nonNeutral, painted, maxAlpha;
	scan(pixels, &nonNeutral, &painted, &maxAlpha);
	int expectedAlpha = opaque ? 255 : (int) (alpha * 255 + 0.5);
	CHECK(painted > 0, "%s: pixels were drawn (%d)", what, painted);
	CHECK(nonNeutral == 0, "%s: every pixel is neutral (%d are not)", what, nonNeutral);
	CHECK(opaque ? maxAlpha == 255 : (!text ? maxAlpha >= expectedAlpha - 2 : maxAlpha >= 1) && maxAlpha <= expectedAlpha + 2,
		"%s: alpha is %d, expected up to %d", what, maxAlpha, expectedAlpha);

	CGColorRelease(color);
	CGColorSpaceRelease(grayspace);
	CGContextRelease(c);
	free(pixels);
}

int main(void)
{
	checkGray("rect gray 0 alpha 1", 0, 1, 0, 0);
	checkGray("rect gray 0 alpha 0.9", 0, 0.9, 0, 0);
	checkGray("rect gray 0.5 alpha 0.9", 0.5, 0.9, 0, 0);
	checkGray("text gray 0 alpha 1", 0, 1, 1, 0);
	checkGray("text gray 0 alpha 0.9", 0, 0.9, 1, 0);
	checkGray("text gray 0.5 alpha 0.9", 0.5, 0.9, 1, 0);
	checkGray("menu text over opaque, gray 0 alpha 0.9", 0, 0.9, 1, 1);
	checkGray("menu text over opaque, gray 0 alpha 1", 0, 1, 1, 1);
	checkGray("menu text over opaque, gray 1 alpha 1", 1, 1, 1, 1);
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures ? 1 : 0;
}
