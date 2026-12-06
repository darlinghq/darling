// Copyright (C) 2026 Lubos Dolezel
// An ImageIO program for 32-bit PowerPC (Mac OS X 10.5), linked with the ppc slice of ImageIO: it encodes a bitmap as
// PNG and decodes it again (libpng of the host, through the host-library bridge), reads the image properties, and
// decodes an ASTC texture file (the decoder is part of ImageIO), comparing pixels.
//
// The bitmap contexts are 8 bits per component, RGBA, alpha premultiplied and last, so a pixel is the bytes R, G, B, A
// in memory on either byte order.
//
// Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <program>` prints a line for each check and "PASS".
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

// cond is evaluated once
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int near(int a, int b)
{
	return a - b <= 1 && b - a <= 1;
}

// Draws the image into a new w x h RGBA bitmap and returns its pixels (the caller frees them)
static unsigned char* pixelsOf(CGImageRef image, int w, int h)
{
	unsigned char* pixels = calloc(w * h, 4);
	CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
	CGContextRef c = CGBitmapContextCreate(pixels, w, h, 8, w * 4, rgb, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(c, CGRectMake(0, 0, w, h), image);
	CGContextRelease(c);
	CGColorSpaceRelease(rgb);
	return pixels;
}

static int intProperty(CFDictionaryRef properties, CFStringRef key)
{
	int value = -1;
	CFNumberRef number = properties ? CFDictionaryGetValue(properties, key) : NULL;
	if (number)
		CFNumberGetValue(number, kCFNumberIntType, &value);
	return value;
}

int main(void)
{
	// unbuffered, so that the checks before a crash are printed
	setvbuf(stdout, NULL, _IONBF, 0);
	// A 4x2 image: red, green, blue, white over black, grey, yellow, transparent black... all opaque
	static const unsigned char source[4 * 2 * 4] = {
		255, 0, 0, 255,   0, 255, 0, 255,   0, 0, 255, 255,   255, 255, 255, 255,
		0, 0, 0, 255,     128, 128, 128, 255, 255, 255, 0, 255, 0, 255, 255, 255,
	};
	CGColorSpaceRef rgb = CGColorSpaceCreateDeviceRGB();
	CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, source, sizeof(source), NULL);
	CGImageRef image = CGImageCreate(4, 2, 8, 32, 16, rgb, kCGImageAlphaNoneSkipLast, provider, NULL, false,
	                                 kCGRenderingIntentDefault);
	CHECK(image != NULL, "CGImageCreate 4x2");

	CFMutableDataRef png = CFDataCreateMutable(NULL, 0);
	CGImageDestinationRef destination = CGImageDestinationCreateWithData(png, CFSTR("public.png"), 1, NULL);
	CHECK(destination != NULL, "CGImageDestinationCreateWithData public.png");
	CGImageDestinationAddImage(destination, image, NULL);
	CHECK(CGImageDestinationFinalize(destination), "CGImageDestinationFinalize");
	const unsigned char signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
	CHECK(CFDataGetLength(png) > 8 && memcmp(CFDataGetBytePtr(png), signature, 8) == 0, "a PNG file (%ld bytes)",
	      (long) CFDataGetLength(png));
	CFRelease(destination);

	CGImageSourceRef imageSource = CGImageSourceCreateWithData(png, NULL);
	CHECK(imageSource != NULL, "CGImageSourceCreateWithData");
	CFStringRef type = imageSource ? CGImageSourceGetType(imageSource) : NULL;
	CHECK(type != NULL && CFEqual(type, CFSTR("public.png")), "CGImageSourceGetType public.png");
	CHECK(imageSource && CGImageSourceGetCount(imageSource) == 1, "CGImageSourceGetCount 1");
	CFDictionaryRef properties = imageSource ? CGImageSourceCopyPropertiesAtIndex(imageSource, 0, NULL) : NULL;
	CHECK(intProperty(properties, kCGImagePropertyPixelWidth) == 4
	          && intProperty(properties, kCGImagePropertyPixelHeight) == 2,
	      "CGImageSourceCopyPropertiesAtIndex, 4x2 (%d x %d)", intProperty(properties, kCGImagePropertyPixelWidth),
	      intProperty(properties, kCGImagePropertyPixelHeight));
	CGImageRef decoded = imageSource ? CGImageSourceCreateImageAtIndex(imageSource, 0, NULL) : NULL;
	CHECK(decoded && CGImageGetWidth(decoded) == 4 && CGImageGetHeight(decoded) == 2,
	      "CGImageSourceCreateImageAtIndex, 4x2");
	if (decoded) {
		unsigned char* pixels = pixelsOf(decoded, 4, 2);
		int same = 1;
		for (int i = 0; i < 8; i++)
			for (int k = 0; k < 3; k++)
				if (!near(pixels[i * 4 + k], source[i * 4 + k]))
					same = 0;
		CHECK(same, "the decoded pixels are the encoded ones (first %u %u %u, last %u %u %u)", pixels[0], pixels[1],
		      pixels[2], pixels[28], pixels[29], pixels[30]);
		free(pixels);
	}

	// An ASTC file: a 4x4 image of one 4x4 block of constant colour (a void-extent block), RGBA 16-bit UNORM values
	// 0xffff, 0x8000, 0x0000, 0xffff, little-endian in the file
	static const unsigned char astc[32] = {
		0x13, 0xab, 0xa1, 0x5c, 4, 4, 1, 4, 0, 0, 4, 0, 0, 1, 0, 0,
		0xfc, 0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x80, 0x00, 0x00, 0xff, 0xff,
	};
	CFDataRef astcData = CFDataCreate(NULL, astc, sizeof(astc));
	CGImageSourceRef astcSource = CGImageSourceCreateWithData(astcData, NULL);
	CGImageRef astcImage = astcSource ? CGImageSourceCreateImageAtIndex(astcSource, 0, NULL) : NULL;
	CHECK(astcImage && CGImageGetWidth(astcImage) == 4 && CGImageGetHeight(astcImage) == 4,
	      "an ASTC file, 4x4");
	if (astcImage) {
		unsigned char* pixels = pixelsOf(astcImage, 4, 4);
		CHECK(pixels[0] == 255 && near(pixels[1], 128) && pixels[2] == 0 && pixels[3] == 255
		          && memcmp(pixels, pixels + 15 * 4, 4) == 0,
		      "the ASTC colour (%u %u %u %u)", pixels[0], pixels[1], pixels[2], pixels[3]);
		free(pixels);
	}

	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures ? 1 : 0;
}
