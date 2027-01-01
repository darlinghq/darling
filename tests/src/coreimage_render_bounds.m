// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics -framework CoreVideo
// Copyright (C) 2026 Darling developers
//
// -[CIContext render:toCVPixelBuffer:bounds:colorSpace:] into 32BGRA, 420f and 420v buffers. Black-box observation on macOS
// 26.7.3 through the public API: the bounds are in the coordinates of the image, whose origin is the lower left corner of
// the buffer, and leave out pixels without moving them; what the bounds or the image do not cover keeps its values; the
// values are in the given colour space, and linear without one.
#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CoreImage.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(ok, ...) do { if (!(ok)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

enum { kOld = 77 };
static const OSType formats[] = {kCVPixelFormatType_32BGRA, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange};
static const char *const names[] = {"BGRA", "420f", "420v"};

static CVPixelBufferRef make(int side, OSType format)
{
	CVPixelBufferRef buffer = NULL;
	CVPixelBufferCreate(NULL, side, side, format, NULL, &buffer);
	CVPixelBufferLockBaseAddress(buffer, 0);
	if (CVPixelBufferIsPlanar(buffer)) {
		for (size_t i = 0; i < 2; i++)
			memset(CVPixelBufferGetBaseAddressOfPlane(buffer, i), kOld, CVPixelBufferGetBytesPerRowOfPlane(buffer, i) * CVPixelBufferGetHeightOfPlane(buffer, i));
	} else {
		memset(CVPixelBufferGetBaseAddress(buffer), kOld, CVPixelBufferGetBytesPerRow(buffer) * side);
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return buffer;
}

// Y, Cb and Cr, or blue, green and red, at a pixel counted from the top left.
static void get(CVPixelBufferRef buffer, int x, int y, int *out)
{
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	if (CVPixelBufferIsPlanar(buffer)) {
		const uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(buffer, 0), *chroma = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
		out[0] = luma[y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) + x];
		chroma += y / 2 * CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) + x / 2 * 2;
		out[1] = chroma[0];
		out[2] = chroma[1];
	} else {
		const uint8_t *p = (const uint8_t *)CVPixelBufferGetBaseAddress(buffer) + y * CVPixelBufferGetBytesPerRow(buffer) + x * 4;
		out[0] = p[0];
		out[1] = p[1];
		out[2] = p[2];
	}
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
}

static CIImage *colour(double r, double g, double b, CGRect rect)
{
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	const CGFloat parts[] = {r / 255, g / 255, b / 255, 1};
	CGColorRef color = CGColorCreate(space, parts);
	CIImage *image = [[CIImage imageWithColor:[CIColor colorWithCGColor:color]] imageByCroppingToRect:rect];
	CGColorRelease(color);
	CGColorSpaceRelease(space);
	return image;
}

static int near(int a, double b)
{
	return fabs(a - b) <= 1.5;
}

static double linear(double v)
{
	return 255 * pow((v / 255 + 0.055) / 1.055, 2.4);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	CIContext *context = [CIContext contextWithOptions:nil];
	CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	// The bounds, and the columns and rows (from the top) that they leave of an image of 24 x 24 at 0, 0; the buffer has 32 x 32.
	const struct { CGRect bounds; int left, right, top, bottom; } cases[] = {
		{{{0, 0}, {32, 32}}, 0, 24, 8, 32}, {{{0, 0}, {24, 24}}, 0, 24, 8, 32}, {{{0, 0}, {8, 8}}, 0, 8, 24, 32}, {{{8, 4}, {8, 8}}, 8, 16, 20, 28},
		{{{16, 16}, {32, 32}}, 16, 24, 8, 16}, {{{-8, -8}, {12, 12}}, 0, 4, 28, 32}, {{{24, 24}, {8, 8}}, 0, 0, 0, 0}, {{{100, 100}, {24, 24}}, 0, 0, 0, 0},
		{{{4, 4}, {0, 0}}, 0, 0, 0, 0},
	};
	int v[3];

	for (int f = 0; f < 3; f++) {
		const int white = f == 2 ? 235 : 255;
		for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
			CVPixelBufferRef buffer = make(32, formats[f]);
			[context render:colour(255, 255, 255, CGRectMake(0, 0, 24, 24)) toCVPixelBuffer:buffer bounds:cases[i].bounds colorSpace:srgb];
			int wrong = 0, x0 = -1, y0 = -1;
			for (int y = 0; y < 32; y++) {
				for (int x = 0; x < 32; x++) {
					BOOL inside = x >= cases[i].left && x < cases[i].right && y >= cases[i].top && y < cases[i].bottom;
					get(buffer, x, y, v);
					if (inside ? v[0] != white : v[0] != kOld || v[1] != kOld) {
						if (wrong++ == 0) {
							x0 = x;
							y0 = y;
						}
					}
				}
			}
			CHECK(wrong == 0, "%s, bounds %zu: %d pixels are wrong, the first at %d, %d", names[f], i, wrong, x0, y0);
			CVPixelBufferRelease(buffer);
		}
	}

	// BT.601, which is what a 420f buffer without a matrix has.
	const double c[] = {200, 120, 60};
	for (int f = 0; f < 2; f++) {
		for (int k = 0; k < 2; k++) {
			double r = k ? linear(c[0]) : c[0], g = k ? linear(c[1]) : c[1], b = k ? linear(c[2]) : c[2], y = 0.299 * r + 0.587 * g + 0.114 * b;
			double wanted[3] = {b, g, r};
			if (f) {
				wanted[0] = y;
				wanted[1] = 128 + (b - y) / 1.772;
				wanted[2] = 128 + (r - y) / 1.402;
			}
			CVPixelBufferRef buffer = make(16, formats[f]);
			[context render:colour(c[0], c[1], c[2], CGRectMake(0, 0, 16, 16)) toCVPixelBuffer:buffer bounds:CGRectMake(0, 0, 16, 16)
				colorSpace:k ? NULL : srgb];
			get(buffer, 8, 8, v);
			CHECK(near(v[0], wanted[0]) && near(v[1], wanted[1]) && near(v[2], wanted[2]), "%s, %s: %d %d %d and not %.0f %.0f %.0f", names[f],
				k ? "no colour space" : "sRGB", v[0], v[1], v[2], wanted[0], wanted[1], wanted[2]);
			CVPixelBufferRelease(buffer);
		}
	}

	// A picture that is put together from two pixel buffers.
	CVPixelBufferRef left = make(32, formats[1]), right = make(32, formats[1]), both = make(32, formats[1]);
	[context render:colour(255, 255, 255, CGRectMake(0, 0, 32, 32)) toCVPixelBuffer:left bounds:CGRectMake(0, 0, 32, 32) colorSpace:srgb];
	[context render:colour(120, 120, 120, CGRectMake(0, 0, 32, 32)) toCVPixelBuffer:right bounds:CGRectMake(0, 0, 32, 32) colorSpace:srgb];
	CIImage *a = [[CIImage imageWithCVPixelBuffer:left] imageByCroppingToRect:CGRectMake(0, 0, 16, 32)];
	CIImage *b = [[CIImage imageWithCVPixelBuffer:right] imageByApplyingTransform:CGAffineTransformMakeTranslation(16, 0)];
	CIImage *back = colour(0, 0, 0, CGRectMake(0, 0, 32, 32));
	CIImage *whole = [[b imageByCompositingOverImage:[a imageByCompositingOverImage:back]] imageByCroppingToRect:CGRectMake(0, 0, 32, 32)];
	[context render:whole toCVPixelBuffer:both bounds:CGRectMake(0, 0, 32, 32) colorSpace:srgb];
	int w[3];
	get(both, 4, 16, v);
	get(both, 28, 16, w);
	CHECK(near(v[0], 255) && near(w[0], 120) && near(v[1], 128) && near(w[1], 128), "two buffers side by side: %d and %d", v[0], w[0]);
	CVPixelBufferRelease(left);
	CVPixelBufferRelease(right);
	CVPixelBufferRelease(both);

	CGColorSpaceRelease(srgb);
	[pool release];
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
