// Copyright (C) 2026 Lubos Dolezel
//
// AVSampleBufferDisplayLayer draws the YCbCr frames that cameras and decoders give, in the right colours. No window is
// used. Built with -DMAC_PROBE, the program leaves out the layer's contents, which macOS does not set.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <QuartzCore/QuartzCore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// Left half red, right half blue (BT.601).
static CMSampleBufferRef createFrame(OSType type)
{
	BOOL full = type == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;
	const uint8_t red[3] = { full ? 76 : 81, full ? 85 : 90, full ? 255 : 240 };
	const uint8_t blue[3] = { full ? 29 : 41, full ? 255 : 240, full ? 107 : 110 };
	CVPixelBufferRef pixels = NULL;
	if (CVPixelBufferCreate(NULL, 64, 32, type, NULL, &pixels) != kCVReturnSuccess)
		return NULL;
	CVBufferSetAttachment(pixels, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_601_4,
		kCVAttachmentMode_ShouldPropagate);
	CVPixelBufferLockBaseAddress(pixels, 0);
	for (int y = 0; y < 32; y++) {
		uint8_t *row = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixels, 0) + y * CVPixelBufferGetBytesPerRowOfPlane(pixels, 0);
		memset(row, red[0], 32);
		memset(row + 32, blue[0], 32);
	}
	for (int y = 0; y < 16; y++) {
		uint8_t *row = (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(pixels, 1) + y * CVPixelBufferGetBytesPerRowOfPlane(pixels, 1);
		for (int x = 0; x < 32; x++) {
			row[2 * x] = (x < 16 ? red : blue)[1];
			row[2 * x + 1] = (x < 16 ? red : blue)[2];
		}
	}
	CVPixelBufferUnlockBaseAddress(pixels, 0);
	CMVideoFormatDescriptionRef format = NULL;
	CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixels, &format);
	CMSampleTimingInfo timing = { kCMTimeInvalid, CMTimeMake(0, 600), kCMTimeInvalid };
	CMSampleBufferRef frame = NULL;
	CMSampleBufferCreateReadyWithImageBuffer(NULL, pixels, format, &timing, &frame);
	CFRelease(format);
	CFRelease(pixels);
	return frame;
}

#ifndef MAC_PROBE
static BOOL near(const uint8_t *pixel, int r, int g, int b)
{
	return abs(pixel[0] - r) < 12 && abs(pixel[1] - g) < 12 && abs(pixel[2] - b) < 12;
}
#endif

int main(void)
{
	const OSType types[] = { kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange };
	for (int i = 0; i < 2; i++) @autoreleasepool {
		AVSampleBufferDisplayLayer *layer = [AVSampleBufferDisplayLayer layer];
		layer.bounds = CGRectMake(0, 0, 64, 32);
		CMSampleBufferRef frame = createFrame(types[i]);
		CHECK(frame != NULL);
		if (frame == NULL)
			continue;
		[layer enqueueSampleBuffer:frame];
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
		CHECK(layer.status == AVQueuedSampleBufferRenderingStatusRendering && layer.error == nil);
#ifndef MAC_PROBE
		CGImageRef image = (CGImageRef)layer.contents;
		CHECK(image != NULL && CGImageGetWidth(image) == 64 && CGImageGetHeight(image) == 32);
		uint8_t drawn[32][64][4];
		memset(drawn, 0, sizeof(drawn));
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(drawn, 64, 32, 8, 256, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
		if (image != NULL)
			CGContextDrawImage(context, CGRectMake(0, 0, 64, 32), image);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		CHECK(near(drawn[16][8], 255, 0, 0));
		CHECK(near(drawn[16][56], 0, 0, 255));
#endif
		CFRelease(frame);
	}
	printf(g_failures ? "%d failures\n" : "OK\n", g_failures);
	return g_failures != 0;
}
