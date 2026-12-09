#import <Foundation/Foundation.h>
#import <CoreVideo/CVPixelBuffer.h>
#import <IOSurface/IOSurface.h>
#import <Metal/Metal.h>
#include <limits.h>
#include <mach/mach.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#define CHECK(expr) do { \
	if (!(expr)) { \
		fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr); \
		return 1; \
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
		struct {
			uint32_t fourcc;
			size_t expectedBpe;
			MTLPixelFormat mtlFormat; // MTLPixelFormatInvalid if no 1:1 linear MTL format
		} singlePlaneCases[] = {
			{ kCVPixelFormatType_8Indexed, 1, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_8IndexedGray_WhiteIsZero, 1, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_OneComponent8, 1, MTLPixelFormatR8Unorm },
			{ kCVPixelFormatType_16BE555, 2, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_16LE555, 2, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_16LE5551, 2, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_16BE565, 2, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_16LE565, 2, MTLPixelFormatB5G6R5Unorm },
			{ kCVPixelFormatType_16Gray, 2, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_TwoComponent8, 2, MTLPixelFormatRG8Unorm },
			{ kCVPixelFormatType_OneComponent16, 2, MTLPixelFormatR16Unorm },
			{ kCVPixelFormatType_OneComponent16Half, 2, MTLPixelFormatR16Float },
			{ kCVPixelFormatType_32ARGB, 4, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_32BGRA, 4, MTLPixelFormatBGRA8Unorm },
			{ kCVPixelFormatType_32ABGR, 4, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_32RGBA, 4, MTLPixelFormatRGBA8Unorm },
			{ kCVPixelFormatType_32AlphaGray, 4, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_30RGB, 4, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_30RGBLEPackedWideGamut, 4, MTLPixelFormatBGR10A2Unorm },
			{ kCVPixelFormatType_ARGB2101010LEPacked, 4, MTLPixelFormatBGR10A2Unorm },
			{ kCVPixelFormatType_TwoComponent16, 4, MTLPixelFormatRG16Unorm },
			{ kCVPixelFormatType_TwoComponent16Half, 4, MTLPixelFormatRG16Float },
			{ kCVPixelFormatType_OneComponent32Float, 4, MTLPixelFormatR32Float },
			{ kCVPixelFormatType_64ARGB, 8, MTLPixelFormatInvalid },
			{ kCVPixelFormatType_64RGBAHalf, 8, MTLPixelFormatRGBA16Float },
			{ kCVPixelFormatType_TwoComponent32Float, 8, MTLPixelFormatRG32Float },
			{ kCVPixelFormatType_128RGBAFloat, 16, MTLPixelFormatRGBA32Float },
		};

		const char *metalEnv = getenv("DARLING_ENABLE_METAL");
		bool expectMetal = metalEnv && metalEnv[0] == '1';
		id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
		if (expectMetal)
			CHECK(dev != nil);

		for (size_t i = 0; i < sizeof(singlePlaneCases) / sizeof(singlePlaneCases[0]); i++) {
			IOSurfaceRef s = createSurface(32, 24, singlePlaneCases[i].fourcc, -1);
			CHECK(s != NULL);
			CHECK(IOSurfaceGetPlaneCount(s) == 0);
			CHECK(IOSurfaceGetBytesPerElement(s) == singlePlaneCases[i].expectedBpe);
			CHECK(IOSurfaceGetBytesPerElementOfPlane(s, 0) == singlePlaneCases[i].expectedBpe);
			if (dev != nil && singlePlaneCases[i].mtlFormat != MTLPixelFormatInvalid) {
				MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:singlePlaneCases[i].mtlFormat width:32 height:24 mipmapped:NO];
				id<MTLTexture> tex = [dev newTextureWithDescriptor:desc iosurface:s plane:0];
				CHECK(tex != nil);
				[tex release];
			}
			CFRelease(s);
		}

		// Negative and boundary controls.
		CHECK(createSurface(0, 24, kCVPixelFormatType_OneComponent8, -1) == NULL);
		CHECK(createSurface(32, 0, kCVPixelFormatType_OneComponent8, -1) == NULL);
		CHECK(createSurface(0, 24, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, -1) == NULL);
		CHECK(createSurface(32, 0, kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, -1) == NULL);
		CHECK(createSurface(32, 24, kCVPixelFormatType_OneComponent8, 0) == NULL);
		CHECK(createSurface((uint64_t)UINT32_MAX + 1ULL, 24, kCVPixelFormatType_OneComponent8, -1) == NULL);

		// Explicit bytesPerElement overrides inferred default.
		IOSurfaceRef overridden = createSurface(32, 24, kCVPixelFormatType_OneComponent8, 4);
		CHECK(overridden != NULL);
		CHECK(IOSurfaceGetBytesPerElement(overridden) == 4);
		CFRelease(overridden);

		// Unknown / omitted format falls back to 4.
		IOSurfaceRef fallback = createSurface(32, 24, 0, -1);
		CHECK(fallback != NULL);
		CHECK(IOSurfaceGetBytesPerElement(fallback) == 4);
		CFRelease(fallback);

		// Odd-dimension (1x1) and odd (31x17) synthesized bi-planar formats, including 420f/xf20.
		IOSurfaceRef smallNv12 = createSurface(1, 1, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, -1);
		CHECK(smallNv12 != NULL);
		CHECK(IOSurfaceGetPlaneCount(smallNv12) == 2);
		CHECK(IOSurfaceGetWidthOfPlane(smallNv12, 1) == 1 && IOSurfaceGetHeightOfPlane(smallNv12, 1) == 1);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(smallNv12, 0) == 1);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(smallNv12, 1) == 2);
		CFRelease(smallNv12);

		IOSurfaceRef nv12 = createSurface(31, 17, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, -1);
		CHECK(nv12 != NULL);
		CHECK(IOSurfaceGetPlaneCount(nv12) == 2);
		CHECK(IOSurfaceGetWidthOfPlane(nv12, 0) == 31 && IOSurfaceGetHeightOfPlane(nv12, 0) == 17);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(nv12, 0) == 1);
		CHECK(IOSurfaceGetWidthOfPlane(nv12, 1) == 16 && IOSurfaceGetHeightOfPlane(nv12, 1) == 9);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(nv12, 1) == 2);
		if (dev != nil) {
			MTLTextureDescriptor *yd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR8Unorm width:31 height:17 mipmapped:NO];
			MTLTextureDescriptor *uvd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG8Unorm width:16 height:9 mipmapped:NO];
			id<MTLTexture> yt = [dev newTextureWithDescriptor:yd iosurface:nv12 plane:0];
			id<MTLTexture> uvt = [dev newTextureWithDescriptor:uvd iosurface:nv12 plane:1];
			CHECK(yt != nil && uvt != nil);
			[yt release];
			[uvt release];
		}

		// Mach port round-trip preserves synthesized bi-planar geometry and element sizes.
		mach_port_t port = IOSurfaceCreateMachPort(nv12);
		CHECK(port != MACH_PORT_NULL);
		IOSurfaceRef lookedUp = IOSurfaceLookupFromMachPort(port);
		CHECK(lookedUp != NULL);
		CHECK(IOSurfaceGetPlaneCount(lookedUp) == 2);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(lookedUp, 0) == 1);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(lookedUp, 1) == 2);
		CFRelease(lookedUp);
		mach_port_deallocate(mach_task_self(), port);
		CFRelease(nv12);

		uint32_t p010Formats[] = {
			kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange,
			kCVPixelFormatType_420YpCbCr10BiPlanarFullRange,
		};
		for (size_t i = 0; i < 2; i++) {
			IOSurfaceRef p010 = createSurface(32, 24, p010Formats[i], -1);
			CHECK(p010 != NULL);
			CHECK(IOSurfaceGetPlaneCount(p010) == 2);
			CHECK(IOSurfaceGetBytesPerElementOfPlane(p010, 0) == 2);
			CHECK(IOSurfaceGetBytesPerElementOfPlane(p010, 1) == 4);
			if (dev != nil) {
				MTLTextureDescriptor *yd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatR16Unorm width:32 height:24 mipmapped:NO];
				MTLTextureDescriptor *uvd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRG16Unorm width:16 height:12 mipmapped:NO];
				id<MTLTexture> yt = [dev newTextureWithDescriptor:yd iosurface:p010 plane:0];
				id<MTLTexture> uvt = [dev newTextureWithDescriptor:uvd iosurface:p010 plane:1];
				CHECK(yt != nil && uvt != nil);
				[yt release];
				[uvt release];
			}
			CFRelease(p010);
		}

		// Explicit kIOSurfacePlaneInfo omitting vs overriding plane BPE.
		NSDictionary *explicitPlanarProps = @{
			(id)kIOSurfaceWidth: @(32),
			(id)kIOSurfaceHeight: @(24),
			(id)kIOSurfacePixelFormat: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
			(id)kIOSurfacePlaneInfo: @[
				@{ (id)kIOSurfacePlaneWidth: @(32), (id)kIOSurfacePlaneHeight: @(24) },
				@{ (id)kIOSurfacePlaneWidth: @(16), (id)kIOSurfacePlaneHeight: @(12), (id)kIOSurfacePlaneBytesPerElement: @(4) },
			],
		};
		IOSurfaceRef ep = IOSurfaceCreate((CFDictionaryRef)explicitPlanarProps);
		CHECK(ep != NULL);
		CHECK(IOSurfaceGetPlaneCount(ep) == 2);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(ep, 0) == 1);
		CHECK(IOSurfaceGetBytesPerElementOfPlane(ep, 1) == 4);
		CFRelease(ep);

		puts("iosurface-pixel-format-bpe passed");
		return 0;
	}
}
