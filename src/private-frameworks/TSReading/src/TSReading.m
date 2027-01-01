// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// The names are ours, the bits were measured.
enum {
	OPAQUE = 1,
	ALPHA_ONLY = 2,
	COLOR_WITH_ALPHA = 3,
	FORMAT = 3,
	SIXTEEN_BITS = 4, // only for OPAQUE
	TOP_LEFT_ORIGIN = 8,
	ALPHA_LAST = 16, // ignored for OPAQUE, not measured for ALPHA_ONLY
};

// The caller releases the context. NULL without a format. Also NULL for 16 bits: CoreGraphics cannot draw into them here.
EXPORT CGContextRef TSDBitmapContextCreate(uint32_t options, CGSize size)
{
	if (!(options & FORMAT) || !(size.width > 0 && size.height > 0)) return NULL;
	size_t width = ceil(size.width), height = ceil(size.height), bits = 8, pixel = 4;
	CGBitmapInfo info = kCGBitmapByteOrder32Little | (options & ALPHA_LAST ? kCGImageAlphaPremultipliedLast : kCGImageAlphaPremultipliedFirst);
	if ((options & FORMAT) == ALPHA_ONLY) {
		pixel = 1;
		info = (CGBitmapInfo)kCGImageAlphaOnly;
	} else if ((options & FORMAT) == OPAQUE && (options & SIXTEEN_BITS)) {
		bits = 5;
		pixel = 2;
		info = kCGBitmapByteOrder16Little | kCGImagePixelFormatRGB555 | kCGImageAlphaNoneSkipFirst;
	} else if ((options & FORMAT) == OPAQUE) info = kCGBitmapByteOrder32Little | kCGImageAlphaNoneSkipFirst;

	CGColorSpaceRef space = (options & FORMAT) == ALPHA_ONLY ? NULL : CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, width, height, bits, (width * pixel + 31) / 32 * 32, space, info);
	CGColorSpaceRelease(space);
	if (!context) NSLog(@"TSDBitmapContextCreate: no context for the options %u and %zu x %zu pixels", options, width, height);
	if (context && (options & TOP_LEFT_ORIGIN)) {
		CGContextTranslateCTM(context, 0, height);
		CGContextScaleCTM(context, 1, -1);
	}
	return context;
}
