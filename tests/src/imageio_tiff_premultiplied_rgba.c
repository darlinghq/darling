// Copyright (C) 2026 Lubos Dolezel
//
// A big-endian TIFF with four 8-bit samples per pixel and associated (premultiplied) alpha, as written by Mac OS X
// applications (ExtraSamples 1, Baseline TIFF 6.0), read through ImageIO and drawn into an RGBA bitmap context with
// premultiplied alpha: the context holds the premultiplied samples of the file, whatever the byte order of the
// machine. An opaque pixel keeps its colour, a half-transparent pixel keeps its premultiplied samples. The same image
// drawn pixel for pixel into a context with blue, green, red, alpha bytes (little-endian premultiplied-first, the
// layout of a window's contents) gives those samples in that order.
#ifdef __ppc__
// the ppc build of the tests reads CoreFoundation's headers only
#include <CoreFoundation/CoreFoundation.h>
typedef struct CGImageSource *CGImageSourceRef;
typedef struct CGImage *CGImageRef;
typedef struct CGContext *CGContextRef;
typedef struct CGColorSpace *CGColorSpaceRef;
enum { kCGImageAlphaPremultipliedLast = 1, kCGImageAlphaPremultipliedFirst = 2, kCGBitmapByteOrder32Little = 2 << 12 };
extern CGImageSourceRef CGImageSourceCreateWithData(CFDataRef data, CFDictionaryRef options);
extern size_t CGImageSourceGetCount(CGImageSourceRef source);
extern CGImageRef CGImageSourceCreateImageAtIndex(CGImageSourceRef source, size_t index, CFDictionaryRef options);
extern CGColorSpaceRef CGColorSpaceCreateDeviceRGB(void);
extern CGContextRef CGBitmapContextCreate(void *data, size_t width, size_t height, size_t bitsPerComponent,
                                          size_t bytesPerRow, CGColorSpaceRef space, unsigned int bitmapInfo);
extern void CGContextDrawImage(CGContextRef context, CGRect rect, CGImageRef image);
extern void CGContextRelease(CGContextRef context);
extern void CGColorSpaceRelease(CGColorSpaceRef space);
extern void CGImageRelease(CGImageRef image);
static CGRect CGRectMake(CGFloat x, CGFloat y, CGFloat width, CGFloat height)
{
	CGRect rect = { { x, y }, { width, height } };
	return rect;
}
extern size_t CGImageGetWidth(CGImageRef image);
#else
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#endif
#include <stdio.h>
#include <string.h>

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static int near(int a, int b)
{
	return a - b <= 1 && b - a <= 1;
}

int main(void)
{
	// "MM" TIFF, 2x1, RGB plus one extra sample (associated alpha), eight bits per sample, one strip:
	// opaque (51, 102, 153, 255) and half-transparent premultiplied (64, 32, 0, 128).
	static const unsigned char tiff[] = {
		'M', 'M', 0x00, 0x2a, 0x00, 0x00, 0x00, 0x08,
		0x00, 0x0a, // ten directory entries
		0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, // ImageWidth 2
		0x01, 0x01, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, // ImageLength 1
		0x01, 0x02, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x86, // BitsPerSample, at 134
		0x01, 0x03, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, // Compression none
		0x01, 0x06, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, // Photometric RGB
		0x01, 0x11, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x8e, // StripOffsets, 142
		0x01, 0x15, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x04, 0x00, 0x00, // SamplesPerPixel 4
		0x01, 0x16, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, // RowsPerStrip 1
		0x01, 0x17, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x08, // StripByteCounts 8
		0x01, 0x52, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, // ExtraSamples: associated alpha
		0x00, 0x00, 0x00, 0x00, // no next directory
		0x00, 0x08, 0x00, 0x08, 0x00, 0x08, 0x00, 0x08, // the four BitsPerSample values, at 134
		51, 102, 153, 255, 64, 32, 0, 128, // the pixels, at 142
	};

	CFDataRef data = CFDataCreate(NULL, tiff, sizeof tiff);
	CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
	expect("the TIFF is a source with an image", source != NULL && CGImageSourceGetCount(source) == 1);
	if (source == NULL)
		return 1;
	CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
	expect("the image is 2 pixels wide", image != NULL && CGImageGetWidth(image) == 2);
	if (image == NULL)
		return 1;

	unsigned char pixels[8];
	memset(pixels, 0, sizeof pixels);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixels, 2, 1, 8, 8, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(0, 0, 2, 1), image);
	printf("pixels: %d %d %d %d, %d %d %d %d\n", pixels[0], pixels[1], pixels[2], pixels[3], pixels[4], pixels[5], pixels[6], pixels[7]);
	expect("the opaque pixel keeps its colour", near(pixels[0], 51) && near(pixels[1], 102) && near(pixels[2], 153) && pixels[3] == 255);
	expect("the half-transparent pixel keeps its premultiplied samples",
	       near(pixels[4], 64) && near(pixels[5], 32) && near(pixels[6], 0) && near(pixels[7], 128));

	CGContextRelease(context);

	unsigned char bgra[8];
	memset(bgra, 0, sizeof bgra);
	context = CGBitmapContextCreate(bgra, 2, 1, 8, 8, space, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);
	CGContextDrawImage(context, CGRectMake(0, 0, 2, 1), image);
	printf("bgra: %d %d %d %d, %d %d %d %d\n", bgra[0], bgra[1], bgra[2], bgra[3], bgra[4], bgra[5], bgra[6], bgra[7]);
	expect("the opaque pixel in a blue, green, red, alpha context",
	       near(bgra[0], 153) && near(bgra[1], 102) && near(bgra[2], 51) && bgra[3] == 255);
	expect("the half-transparent pixel in a blue, green, red, alpha context",
	       near(bgra[4], 0) && near(bgra[5], 32) && near(bgra[6], 64) && near(bgra[7], 128));

	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(image);
	CFRelease(source);
	CFRelease(data);
	printf("%s, %d failures\n", failures == 0 ? "PASS" : "FAIL", failures);
	return failures != 0;
}
