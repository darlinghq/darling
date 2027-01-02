// CFLAGS: -DDARLING=1 -framework Foundation -framework CoreImage -framework CoreGraphics -framework ImageIO -framework IOSurface
// Copyright (C) 2026 Lubos Dolezel
//
// Documented: +[CIImage imageWithIOSurface:] and -initWithIOSurface:options: make an image of a surface's pixels, and
// -[CIContext PNGRepresentationOfImage:format:colorSpace:options:], TIFFRepresentation... and JPEGRepresentation...
// encode an image in those file formats, in the colour space and pixel format asked for.
// Darling's behaviour only, not compared with macOS: nil for a multi-plane or non-8-bit surface, for a pixel format
// other than 8-bit RGBA/ARGB/BGRA/ABGR/L8 and for a NULL colour space.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <ImageIO/ImageIO.h>
#import <IOSurface/IOSurfaceRef.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { W = 4, H = 2 };

static IOSurfaceRef makeSurface(OSType format, int bytesPerElement)
{
	NSDictionary *properties = @{
		(id)kIOSurfaceWidth: @(W),
		(id)kIOSurfaceHeight: @(H),
		(id)kIOSurfaceBytesPerElement: @(bytesPerElement),
		(id)kIOSurfacePixelFormat: @(format),
	};
	return IOSurfaceCreate((CFDictionaryRef)properties);
}

// The top row red, the bottom row blue, the last pixel of the top row green; all opaque. BGRA in memory.
static IOSurfaceRef makeBGRASurface(void)
{
	IOSurfaceRef surface = makeSurface('BGRA', 4);
	if (surface == NULL) {
		return NULL;
	}
	IOSurfaceLock(surface, 0, NULL);
	uint8_t *base = IOSurfaceGetBaseAddress(surface);
	size_t stride = IOSurfaceGetBytesPerRow(surface);
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			uint8_t *p = base + y * stride + x * 4;
			p[0] = y == 1 ? 255 : 0;                   // blue
			p[1] = (y == 0 && x == W - 1) ? 255 : 0;  // green
			p[2] = (y == 0 && x != W - 1) ? 255 : 0;  // red
			p[3] = 255;
		}
	}
	IOSurfaceUnlock(surface, 0, NULL);
	return surface;
}

// RGBA of one pixel (x, y from the top left) of an image, drawn into an sRGB RGBA bitmap.
static void pixelOf(CGImageRef image, int x, int y, uint8_t out[4])
{
	uint8_t pixels[W * H * 4];
	memset(pixels, 0, sizeof(pixels));
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(pixels, W, H, 8, W * 4, space, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(space);
	CGContextDrawImage(context, CGRectMake(0, 0, W, H), image);
	CGContextRelease(context);
	memcpy(out, pixels + (y * W + x) * 4, 4);
}

static BOOL near(const uint8_t a[4], uint8_t r, uint8_t g, uint8_t b, int tolerance)
{
	return abs(a[0] - r) <= tolerance && abs(a[1] - g) <= tolerance && abs(a[2] - b) <= tolerance && a[3] == 255;
}

static void checkPixels(CGImageRef image, int tolerance, const char *what)
{
	uint8_t p[4];
	if (image == NULL || CGImageGetWidth(image) != W || CGImageGetHeight(image) != H) {
		printf("FAIL %s: image missing or of the wrong size\n", what);
		g_failures++;
		return;
	}
	pixelOf(image, 0, 0, p);
	if (!near(p, 255, 0, 0, tolerance)) { printf("FAIL %s: top left %d %d %d %d\n", what, p[0], p[1], p[2], p[3]); g_failures++; }
	pixelOf(image, W - 1, 0, p);
	if (!near(p, 0, 255, 0, tolerance)) { printf("FAIL %s: top right %d %d %d %d\n", what, p[0], p[1], p[2], p[3]); g_failures++; }
	pixelOf(image, 1, 1, p);
	if (!near(p, 0, 0, 255, tolerance)) { printf("FAIL %s: bottom %d %d %d %d\n", what, p[0], p[1], p[2], p[3]); g_failures++; }
}

static void checkFile(NSData *data, NSString *type, int tolerance, const char *what)
{
	if (data == nil) {
		printf("FAIL %s: no data\n", what);
		g_failures++;
		return;
	}
	CGImageSourceRef source = CGImageSourceCreateWithData((CFDataRef)data, NULL);
	CHECK(source != NULL);
	if (source == NULL) {
		return;
	}
	CFStringRef found = CGImageSourceGetType(source);
	if (found == NULL || ![(NSString *)found isEqualToString: type]) {
		printf("FAIL %s: file type %s\n", what, found ? [(NSString *)found UTF8String] : "(none)");
		g_failures++;
	}
	CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, NULL);
	if (tolerance >= 0) {
		checkPixels(image, tolerance, what);
	} else if (image == NULL || CGImageGetWidth(image) != W || CGImageGetHeight(image) != H) {
		printf("FAIL %s: image missing or of the wrong size\n", what);
		g_failures++;
	}
	CGImageRelease(image);
	CFRelease(source);
}

int main(void)
{
	@autoreleasepool {
		IOSurfaceRef surface = makeBGRASurface();
		CHECK(surface != NULL);
		if (surface == NULL) {
			return 1;
		}

		CIImage *image = [CIImage imageWithIOSurface: surface];
		CHECK(image != nil);
		CHECK(CGRectEqualToRect([image extent], CGRectMake(0, 0, W, H)));

		CIContext *context = [CIContext contextWithOptions: nil];
		CGImageRef rendered = [context createCGImage: image fromRect: [image extent]];
		checkPixels(rendered, 0, "createCGImage");
		CGImageRelease(rendered);

		CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
		CIImage *tagged = [[[CIImage alloc] initWithIOSurface: surface options: @{ kCIImageColorSpace: (id)srgb }] autorelease];
		CHECK(tagged != nil);

		checkFile([context PNGRepresentationOfImage: image format: kCIFormatRGBA8 colorSpace: srgb options: @{}], @"public.png", 0, "PNG RGBA8");
		checkFile([context PNGRepresentationOfImage: tagged format: kCIFormatBGRA8 colorSpace: srgb options: @{}], @"public.png", 0, "PNG BGRA8");
		checkFile([context TIFFRepresentationOfImage: image format: kCIFormatARGB8 colorSpace: srgb options: @{}], @"public.tiff", 0, "TIFF ARGB8");
		// lossy: only the file type and size are checked here; the encoder's colours are ImageIO's business
		checkFile([context JPEGRepresentationOfImage: image colorSpace: srgb options: @{ (id)kCGImageDestinationLossyCompressionQuality: @0.9 }],
			@"public.jpeg", -1, "JPEG");

		// nothing to encode, or nothing it can be encoded as
		CHECK([context PNGRepresentationOfImage: [CIImage emptyImage] format: kCIFormatRGBA8 colorSpace: srgb options: @{}] == nil);
		CHECK([context PNGRepresentationOfImage: image format: kCIFormatRGBAf colorSpace: srgb options: @{}] == nil);
		CHECK([context PNGRepresentationOfImage: image format: kCIFormatRGBA8 colorSpace: NULL options: @{}] == nil);
		CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
		CHECK([context PNGRepresentationOfImage: image format: kCIFormatRGBA8 colorSpace: gray options: @{}] == nil);
		CGColorSpaceRelease(gray);

		// surfaces whose pixels are not 8-bit RGB with alpha
		IOSurfaceRef luminance = makeSurface('L008', 1);
		if (luminance != NULL) {
			CHECK([CIImage imageWithIOSurface: luminance] == nil);
			CFRelease(luminance);
		}
		CHECK([CIImage imageWithIOSurface: NULL] == nil);

		CGColorSpaceRelease(srgb);
		CFRelease(surface);
	}
	if (g_failures == 0) {
		printf("OK\n");
	}
	return g_failures == 0 ? 0 : 1;
}
