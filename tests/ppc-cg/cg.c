// Copyright (C) 2026 Lubos Dolezel
// A Quartz 2D program for 32-bit PowerPC (Mac OS X 10.5), linked with the ppc slice of CoreGraphics: it fills, strokes
// and composites in bitmap contexts, decodes a PNG (libpng of the host, through the host-library bridge) and draws
// text (FreeType and fontconfig of the host, the same way), and checks the pixels.
//
// The bitmap contexts are 8 bits per component, RGBA, alpha premultiplied and last, so a pixel is the bytes R, G, B, A
// in memory on either byte order. Row 0 of the memory is the top of the context (y is the context height there).
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include <CoreGraphics/CoreGraphics.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond, ...) do { \
		printf("%s: ", (cond) ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!(cond)) failures++; \
	} while (0)

static CGColorSpaceRef rgb;

static CGContextRef make_context(size_t w, size_t h)
{
	CGContextRef c = CGBitmapContextCreate(NULL, w, h, 8, w * 4, rgb, kCGImageAlphaPremultipliedLast);
	if (c != NULL) {
		CGContextSetRGBFillColor(c, 1, 1, 1, 1);
		CGContextFillRect(c, CGRectMake(0, 0, w, h));
	}
	return c;
}

// The pixel in column x of memory row y, as 0xRRGGBBAA
static unsigned pixel(CGContextRef c, size_t x, size_t y)
{
	const unsigned char* p = (const unsigned char*)CGBitmapContextGetData(c) + y * CGBitmapContextGetBytesPerRow(c) + x * 4;
	return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3];
}

static void fills(void)
{
	CGContextRef c = make_context(16, 16);
	CHECK(c != NULL, "CGBitmapContextCreate 16x16");
	if (c == NULL)
		return;
	CGContextSetRGBFillColor(c, 1, 0, 0, 1);
	CGContextFillRect(c, CGRectMake(0, 0, 16, 16));
	CGContextSetRGBFillColor(c, 0, 0, 1, 1);
	CGContextFillRect(c, CGRectMake(0, 0, 8, 8));
	CHECK(pixel(c, 0, 15) == 0x0000ffff, "blue rectangle at the bottom left (0x%08x)", pixel(c, 0, 15));
	CHECK(pixel(c, 15, 0) == 0xff0000ff, "red at the top right (0x%08x)", pixel(c, 15, 0));
	CHECK(pixel(c, 7, 8) == 0x0000ffff && pixel(c, 8, 8) == 0xff0000ff, "the rectangle ends at x 8 (0x%08x 0x%08x)",
		pixel(c, 7, 8), pixel(c, 8, 8));

	// half-transparent green over red
	CGContextSetRGBFillColor(c, 0, 1, 0, 0.5);
	CGContextFillRect(c, CGRectMake(8, 8, 8, 8));
	const unsigned m = pixel(c, 12, 4);
	CHECK((m >> 24) >= 0x7c && (m >> 24) <= 0x83 && ((m >> 16) & 0xff) >= 0x7c && ((m >> 16) & 0xff) <= 0x83
		&& (m & 0xff) == 0xff, "green at alpha 0.5 over red (0x%08x)", m);
	CGContextRelease(c);
}

static void paths(void)
{
	CGContextRef c = make_context(32, 32);
	CGContextSetRGBFillColor(c, 0, 1, 0, 1);
	CGContextAddEllipseInRect(c, CGRectMake(4, 4, 24, 24));
	CGContextFillPath(c);
	CHECK(pixel(c, 16, 16) == 0x00ff00ff, "the ellipse fills the centre (0x%08x)", pixel(c, 16, 16));
	CHECK(pixel(c, 5, 5) == 0xffffffff, "and not the corner of its rectangle (0x%08x)", pixel(c, 5, 5));

	CGContextSetRGBStrokeColor(c, 0, 0, 0, 1);
	CGContextSetLineWidth(c, 2);
	CGContextMoveToPoint(c, 0, 1);
	CGContextAddLineToPoint(c, 32, 1);
	CGContextStrokePath(c);
	CHECK(pixel(c, 0, 31) == 0x000000ff && pixel(c, 16, 30) == 0x000000ff && pixel(c, 16, 29) == 0xffffffff,
		"a 2-pixel line along the bottom (0x%08x 0x%08x 0x%08x)", pixel(c, 0, 31), pixel(c, 16, 30), pixel(c, 16, 29));
	CGContextRelease(c);
}

static void images(void)
{
	CGContextRef src = make_context(2, 2);
	CGContextSetRGBFillColor(src, 1, 0, 0, 1);
	CGContextFillRect(src, CGRectMake(0, 1, 1, 1)); // the top left
	CGImageRef img = CGBitmapContextCreateImage(src);
	CHECK(img != NULL && CGImageGetWidth(img) == 2 && CGImageGetHeight(img) == 2 && CGImageGetBitsPerPixel(img) == 32,
		"CGBitmapContextCreateImage 2x2, 32 bits per pixel");
	CGContextRef dst = make_context(8, 8);
	CGContextSetInterpolationQuality(dst, kCGInterpolationNone);
	CGContextDrawImage(dst, CGRectMake(0, 0, 8, 8), img);
	CHECK(pixel(dst, 1, 1) == 0xff0000ff && pixel(dst, 6, 6) == 0xffffffff,
		"drawn at 4 times its size (0x%08x 0x%08x)", pixel(dst, 1, 1), pixel(dst, 6, 6));
	CGImageRelease(img);
	CGContextRelease(dst);
	CGContextRelease(src);
}

// 4x2 pixels, RGBA: red, green, blue and white in each row
static const unsigned char png[] = {
	0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00,
	0x04, 0x00, 0x00, 0x00, 0x02, 0x08, 0x06, 0x00, 0x00, 0x00, 0x7f, 0xa8, 0x7d, 0x63, 0x00, 0x00, 0x00, 0x15, 0x49,
	0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0, 0x1f, 0x0c, 0x19, 0xfe, 0x83, 0x01, 0x03, 0xba, 0x00,
	0x00, 0x34, 0xfb, 0x13, 0xed, 0x4a, 0x68, 0x05, 0x2c, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42,
	0x60, 0x82,
};

static void png_image(void)
{
	CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, png, sizeof(png), NULL);
	CGImageRef img = CGImageCreateWithPNGDataProvider(provider, NULL, false, kCGRenderingIntentDefault);
	CHECK(img != NULL, "CGImageCreateWithPNGDataProvider");
	if (img != NULL) {
		CHECK(CGImageGetWidth(img) == 4 && CGImageGetHeight(img) == 2, "the PNG is %ux%u",
			(unsigned)CGImageGetWidth(img), (unsigned)CGImageGetHeight(img));
		CGContextRef c = make_context(4, 2);
		CGContextDrawImage(c, CGRectMake(0, 0, 4, 2), img);
		CHECK(pixel(c, 0, 0) == 0xff0000ff && pixel(c, 1, 0) == 0x00ff00ff && pixel(c, 2, 1) == 0x0000ffff
			&& pixel(c, 3, 1) == 0xffffffff, "its pixels (0x%08x 0x%08x 0x%08x 0x%08x)",
			pixel(c, 0, 0), pixel(c, 1, 0), pixel(c, 2, 1), pixel(c, 3, 1));
		CGContextRelease(c);
		CGImageRelease(img);
	}
	CGDataProviderRelease(provider);
}

static void text(void)
{
	CGContextRef c = make_context(64, 32);
	CGContextSelectFont(c, "Liberation Sans", 20, kCGEncodingMacRoman);
	CGContextSetRGBFillColor(c, 0, 0, 0, 1);
	CGContextSetTextDrawingMode(c, kCGTextFill);
	CGContextShowTextAtPoint(c, 4, 8, "Hi", 2);
	unsigned dark = 0, left = 0;
	for (size_t y = 0; y < 32; y++) {
		for (size_t x = 0; x < 64; x++) {
			if ((pixel(c, x, y) >> 24) < 0x80) {
				dark++;
				if (x < 4)
					left++;
			}
		}
	}
	CHECK(dark > 20 && left == 0, "\"Hi\" in 20 points: %u dark pixels, none left of x 4", dark);
	const CGPoint end = CGContextGetTextPosition(c);
	CHECK(end.x > 20 && end.x < 40, "the text position advanced to x %.1f", (double)end.x);
	CGContextRelease(c);
}

int main(void)
{
	// a line at a time, so that the output shows how far a run that does not finish got
	setvbuf(stdout, NULL, _IOLBF, 0);
	rgb = CGColorSpaceCreateDeviceRGB();
	CHECK(rgb != NULL, "CGColorSpaceCreateDeviceRGB");
	fills();
	paths();
	images();
	png_image();
	text();
	CGColorSpaceRelease(rgb);
	printf("%s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
