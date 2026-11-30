// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics -framework CoreVideo
// Copyright (C) 2026 Darling developers
//
// The CPU image path of CoreImage, from the documented contract: a CIImage made from a 32BGRA pixel buffer has the
// buffer's size as its extent and a CGImage in an RGB colour space; CILanczosScaleTransform scales by inputScale and
// stretches horizontally by inputAspectRatio; CIContext createCGImage:fromRect: returns the part of an image inside a
// rectangle (origin at the bottom left); imageByApplyingCGOrientation: swaps the sides for the orientations 5 to 8 and
// moves the pixels as the TIFF/EXIF orientation says; render:toCVPixelBuffer: draws into a buffer; filterWithName: gives
// nil for a filter that is not implemented. Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kW = 64, kH = 32 };

// BGRA, premultiplied: red grows with x, green with the row counted from the top, blue is 40, a corner marks the top left.
static CVPixelBufferRef makeBuffer(void)
{
	CVPixelBufferRef buffer = NULL;
	CVPixelBufferCreate(NULL, kW, kH, kCVPixelFormatType_32BGRA, NULL, &buffer);
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
	size_t stride = CVPixelBufferGetBytesPerRow(buffer);
	for (int y = 0; y < kH; y++)
		for (int x = 0; x < kW; x++) {
			uint8_t *p = base + y * stride + x * 4;
			p[0] = 40; p[1] = (uint8_t)(y * 255 / (kH - 1)); p[2] = (uint8_t)(x * 255 / (kW - 1)); p[3] = 255;
		}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return buffer;
}

// The RGB of a pixel of an image, x from the left and y from the top.
static void pixel(CGImageRef image, int x, int y, int rgb[3])
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	uint8_t data[4] = { 0, 0, 0, 0 };
	CGContextRef context = CGBitmapContextCreate(data, 1, 1, 8, 4, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(-x, -(int)(CGImageGetHeight(image) - 1 - y), CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	rgb[0] = data[0]; rgb[1] = data[1]; rgb[2] = data[2];
}

static BOOL near(int a, int b) { return abs(a - b) <= 12; }

int main(void)
{
	@autoreleasepool {
		CVPixelBufferRef buffer = makeBuffer();
		CIImage *image = [CIImage imageWithCVPixelBuffer:buffer];
		CHECK(image != nil);
		CHECK(CGRectEqualToRect([image extent], CGRectMake(0, 0, kW, kH)));
		CGImageRef cg = [image CGImage];
		CHECK(cg != NULL && CGColorSpaceGetModel(CGImageGetColorSpace(cg)) == kCGColorSpaceModelRGB);
		int rgb[3];
		pixel(cg, 63, 0, rgb);
		CHECK(near(rgb[0], 255) && near(rgb[1], 0) && near(rgb[2], 40)); // top right
		pixel(cg, 0, 31, rgb);
		CHECK(near(rgb[0], 0) && near(rgb[1], 255)); // bottom left

		CVPixelBufferRef planar = NULL;
		CVPixelBufferCreate(NULL, 16, 16, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &planar);
		CHECK([CIImage imageWithCVPixelBuffer:planar] == nil);
		CVPixelBufferRelease(planar);
		CHECK([CIImage imageWithCGImage:cg] != nil);

		// Scale: half the size, stretched to twice the width: 64 x 16.
		CIFilter *scale = [CIFilter filterWithName:@"CILanczosScaleTransform"];
		CHECK(scale != nil);
		[scale setValue:image forKey:kCIInputImageKey];
		[scale setValue:@0.5 forKey:kCIInputScaleKey];
		[scale setValue:@2.0 forKey:kCIInputAspectRatioKey];
		CIImage *scaled = [scale valueForKey:kCIOutputImageKey];
		CHECK(scaled != nil && CGRectEqualToRect([scaled extent], CGRectMake(0, 0, 64, 16)));
		CIContext *context = [CIContext contextWithOptions:nil];
		CGImageRef out = [context createCGImage:scaled fromRect:[scaled extent]];
		CHECK(out != NULL && CGImageGetWidth(out) == 64 && CGImageGetHeight(out) == 16);
		if (out != NULL) {
			pixel(out, 48, 8, rgb); // three quarters across, the middle row
			CHECK(near(rgb[0], 192) && near(rgb[1], 127) && near(rgb[2], 40));
			CGImageRelease(out);
		}

		// Cropping: the bottom left 16 x 8 pixels (origin at the bottom left) hold the bottom rows of the buffer.
		CGImageRef crop = [context createCGImage:image fromRect:CGRectMake(0, 0, 16, 8)];
		CHECK(crop != NULL && CGImageGetWidth(crop) == 16 && CGImageGetHeight(crop) == 8);
		if (crop != NULL) {
			pixel(crop, 0, 7, rgb);
			CHECK(near(rgb[1], 255));
			pixel(crop, 0, 0, rgb);
			CHECK(rgb[1] > 150 && rgb[1] < 255);
			CGImageRelease(crop);
		}
		CHECK([context createCGImage:image fromRect:CGRectMake(500, 500, 10, 10)] == NULL);

		// Orientation 6 (rotate): the sides swap, and the left column of the picture becomes the top row.
		CIImage *rotated = [image imageByApplyingCGOrientation:6];
		CHECK(CGRectEqualToRect([rotated extent], CGRectMake(0, 0, kH, kW)));
		CIImage *flipped = [image imageByApplyingCGOrientation:2];
		CHECK(CGRectEqualToRect([flipped extent], CGRectMake(0, 0, kW, kH)));
		pixel([flipped CGImage], 0, 0, rgb); // mirrored: the top left now has the top right's colour
		CHECK(near(rgb[0], 255) && near(rgb[1], 0));

		// Rendering into a buffer.
		CVPixelBufferRef target = NULL;
		CVPixelBufferCreate(NULL, kW, kH, kCVPixelFormatType_32BGRA, NULL, &target);
		[context render:image toCVPixelBuffer:target];
		CVPixelBufferLockBaseAddress(target, kCVPixelBufferLock_ReadOnly);
		const uint8_t *p = (const uint8_t *)CVPixelBufferGetBaseAddress(target) + 0 * CVPixelBufferGetBytesPerRow(target) + 63 * 4;
		CHECK(near(p[2], 255) && near(p[1], 0) && near(p[0], 40) && p[3] == 255);
		CVPixelBufferUnlockBaseAddress(target, kCVPixelBufferLock_ReadOnly);
		CVPixelBufferRelease(target);

		CHECK([CIFilter filterWithName:@"CINoSuchFilter"] == nil);
		CVPixelBufferRelease(buffer);
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
