// Copyright (C) 2026 Lubos Dolezel
//
// What IOSurfaceCreate makes of a surface whose properties leave out
// kIOSurfaceBytesPerElement. Observed on macOS 26.7.3 and 10.14.4 (x86_64):
// - the element size is 1 byte for every pixel format (BGRA, one and two
//   component formats, half and float formats, packed 10-bit formats, YCbCr
//   formats): the pixel format neither selects an element size nor creates
//   planes, so a biplanar format without kIOSurfacePlaneInfo is a surface of
//   zero planes;
// - an explicit element size is kept, whatever the format, and a size of 0 is
//   refused (NULL), as are a width or a height of 0;
// - explicit plane information makes planes with the sizes it names.
// The row stride never is smaller than width * bytes per element, and the
// allocation covers every row.
#import <Foundation/Foundation.h>
#import <CoreVideo/CVPixelBuffer.h>
#import <IOSurface/IOSurface.h>
#include <mach/mach.h>
#include <stdint.h>
#include <stdio.h>

static int failures;
#define CHECK(expr) do { \
	if (!(expr)) { \
		printf("FAIL line %d: %s\n", __LINE__, #expr); \
		failures++; \
	} \
} while (0)

static IOSurfaceRef createSurface(uint64_t w, uint64_t h, uint32_t fmt, int explicitBpe)
{
	NSMutableDictionary *props = [NSMutableDictionary dictionaryWithDictionary:@{
		(id)kIOSurfaceWidth: @(w),
		(id)kIOSurfaceHeight: @(h),
	}];
	if (fmt != 0)
		props[(id)kIOSurfacePixelFormat] = @(fmt);
	if (explicitBpe >= 0)
		props[(id)kIOSurfaceBytesPerElement] = @(explicitBpe);
	return IOSurfaceCreate((CFDictionaryRef)props);
}

int main(void)
{
	@autoreleasepool {
		uint32_t formats[] = {
			0,
			kCVPixelFormatType_32BGRA, kCVPixelFormatType_32ABGR, kCVPixelFormatType_32RGBA,
			kCVPixelFormatType_OneComponent8, kCVPixelFormatType_TwoComponent8,
			kCVPixelFormatType_OneComponent16, kCVPixelFormatType_TwoComponent16,
			kCVPixelFormatType_OneComponent16Half, kCVPixelFormatType_TwoComponent16Half,
			kCVPixelFormatType_OneComponent32Float, kCVPixelFormatType_TwoComponent32Float,
			kCVPixelFormatType_64RGBAHalf, kCVPixelFormatType_128RGBAFloat,
			kCVPixelFormatType_ARGB2101010LEPacked, kCVPixelFormatType_30RGBLEPackedWideGamut,
			kCVPixelFormatType_30RGB, kCVPixelFormatType_64ARGB,
			kCVPixelFormatType_16LE565, kCVPixelFormatType_16BE565, kCVPixelFormatType_16LE5551,
			kCVPixelFormatType_16Gray, kCVPixelFormatType_32AlphaGray,
			kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
			kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr10BiPlanarFullRange,
			kCVPixelFormatType_420YpCbCr8Planar, kCVPixelFormatType_422YpCbCr8,
			kCVPixelFormatType_422YpCbCr8_yuvs, kCVPixelFormatType_422YpCbCr10,
		};
		for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
			uint32_t f = formats[i];
			IOSurfaceRef s = createSurface(32, 24, f, -1);
			CHECK(s != NULL);
			if (!s)
				continue;
			CHECK(IOSurfaceGetPlaneCount(s) == 0);
			CHECK(IOSurfaceGetBytesPerElement(s) == 1);
			CHECK(IOSurfaceGetBytesPerRow(s) >= 32);
			CHECK(IOSurfaceGetAllocSize(s) >= IOSurfaceGetBytesPerRow(s) * 24);
			CFRelease(s);
		}

		// Odd sizes of a biplanar format do not create planes either.
		IOSurfaceRef odd = createSurface(31, 17, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, -1);
		CHECK(odd != NULL);
		CHECK(IOSurfaceGetPlaneCount(odd) == 0 && IOSurfaceGetBytesPerElement(odd) == 1);
		CHECK(IOSurfaceGetWidth(odd) == 31 && IOSurfaceGetHeight(odd) == 17);
		CFRelease(odd);
		IOSurfaceRef tiny = createSurface(1, 1, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, -1);
		CHECK(tiny != NULL);
		CHECK(IOSurfaceGetPlaneCount(tiny) == 0 && IOSurfaceGetBytesPerElement(tiny) == 1);
		CFRelease(tiny);

		// An explicit element size is kept for any format, including a biplanar one.
		int explicitSizes[] = { 1, 2, 4, 8, 16 };
		for (size_t i = 0; i < sizeof(explicitSizes) / sizeof(explicitSizes[0]); i++) {
			int bpe = explicitSizes[i];
			IOSurfaceRef s = createSurface(32, 24, kCVPixelFormatType_OneComponent8, bpe);
			CHECK(s != NULL);
			if (s) {
				CHECK(IOSurfaceGetBytesPerElement(s) == (size_t) bpe);
				CHECK(IOSurfaceGetBytesPerRow(s) >= 32 * (size_t) bpe);
				CFRelease(s);
			}
		}
		IOSurfaceRef bgra = createSurface(32, 24, kCVPixelFormatType_32BGRA, 4);
		CHECK(bgra != NULL);
		CHECK(IOSurfaceGetPlaneCount(bgra) == 0 && IOSurfaceGetBytesPerElement(bgra) == 4);
		CHECK(IOSurfaceGetBytesPerRow(bgra) >= 128);
		CFRelease(bgra);
		IOSurfaceRef biplanarBpe = createSurface(32, 24, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 2);
		CHECK(biplanarBpe != NULL);
		CHECK(IOSurfaceGetPlaneCount(biplanarBpe) == 0 && IOSurfaceGetBytesPerElement(biplanarBpe) == 2);
		CFRelease(biplanarBpe);

		// Refused: an element size of 0, and a width or height of 0 (with or without a format).
		CHECK(createSurface(32, 24, kCVPixelFormatType_OneComponent8, 0) == NULL);
		CHECK(createSurface(32, 24, 0, 0) == NULL);
		CHECK(createSurface(0, 24, 0, -1) == NULL);
		CHECK(createSurface(0, 24, kCVPixelFormatType_OneComponent8, -1) == NULL);
		CHECK(createSurface(32, 0, kCVPixelFormatType_32BGRA, -1) == NULL);
		CHECK(createSurface(0, 24, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, -1) == NULL);

		// Explicit plane information makes the planes it names; its sizes are kept.
		NSDictionary *planar = @{
			(id)kIOSurfaceWidth: @(32),
			(id)kIOSurfaceHeight: @(24),
			(id)kIOSurfacePixelFormat: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
			(id)kIOSurfacePlaneInfo: @[
				@{ (id)kIOSurfacePlaneWidth: @(32), (id)kIOSurfacePlaneHeight: @(24), (id)kIOSurfacePlaneBytesPerElement: @(1) },
				@{ (id)kIOSurfacePlaneWidth: @(16), (id)kIOSurfacePlaneHeight: @(12), (id)kIOSurfacePlaneBytesPerElement: @(2) },
			],
		};
		IOSurfaceRef ep = IOSurfaceCreate((CFDictionaryRef)planar);
		CHECK(ep != NULL);
		if (ep) {
			CHECK(IOSurfaceGetPlaneCount(ep) == 2);
			CHECK(IOSurfaceGetWidthOfPlane(ep, 1) == 16 && IOSurfaceGetHeightOfPlane(ep, 1) == 12);
			CHECK(IOSurfaceGetBytesPerElementOfPlane(ep, 0) == 1);
			CHECK(IOSurfaceGetBytesPerElementOfPlane(ep, 1) == 2);
			CFRelease(ep);
		}

		// The element size survives a Mach port round trip.
		IOSurfaceRef src = createSurface(32, 24, kCVPixelFormatType_32BGRA, -1);
		CHECK(src != NULL);
		if (src) {
			mach_port_t port = IOSurfaceCreateMachPort(src);
			CHECK(port != MACH_PORT_NULL);
			IOSurfaceRef looked = IOSurfaceLookupFromMachPort(port);
			CHECK(looked != NULL);
			if (looked) {
				CHECK(IOSurfaceGetBytesPerElement(looked) == 1 && IOSurfaceGetPlaneCount(looked) == 0);
				CFRelease(looked);
			}
			mach_port_deallocate(mach_task_self(), port);
			CFRelease(src);
		}
	}
	if (failures) {
		printf("iosurface-pixel-format-bpe: %d failure(s)\n", failures);
		return 1;
	}
	puts("iosurface-pixel-format-bpe passed");
	return 0;
}
