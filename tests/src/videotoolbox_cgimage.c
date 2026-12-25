// CFLAGS: -framework VideoToolbox -framework CoreVideo -framework CoreGraphics -framework CoreFoundation
// Copyright (C) 2026 Darling developers
//
// VTCreateCGImageFromCVPixelBuffer: a 32BGRA or 32ARGB buffer becomes an image of the same size and pixels, which
// outlives the buffer. An attached RGB colour space and straight alpha are kept. A buffer with a gray or CMYK space and
// a 24RGB buffer give no image, and the output is left as it was.
// A biplanar buffer either gives a white image from white pixels or an error and an untouched output (Darling does
// not convert it, so it gives the error there).
// Prints OK, or the failures with a non-zero exit status.
#include <VideoToolbox/VideoToolbox.h>
#include <CoreVideo/CoreVideo.h>
#include <CoreGraphics/CoreGraphics.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		failures++; \
		printf("FAIL line %d: %s\n", __LINE__, #cond); \
	} \
} while (0)

#define SENTINEL ((CGImageRef)1)
#define W 3
#define H 2

/* R, G, B, A; the last one is half transparent red, premultiplied. */
static const uint8_t colours[H][W][4] = {
	{ { 255, 0, 0, 255 }, { 0, 255, 0, 255 }, { 0, 0, 255, 255 } },
	{ { 255, 255, 255, 255 }, { 0, 0, 0, 255 }, { 128, 0, 0, 128 } },
};

/* The R, G, B, A of a pixel of an 8-bit, 32-bit per pixel image, as its bitmap info lays it out. */
static void read_pixel(const uint8_t *p, CGBitmapInfo info, uint8_t rgba[4])
{
	CGImageAlphaInfo alpha = info & kCGBitmapAlphaInfoMask;
	int first = alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaFirst ||
		alpha == kCGImageAlphaNoneSkipFirst;
	int little = (info & kCGBitmapByteOrderMask) == kCGBitmapByteOrder32Little;
	uint8_t w[4];
	for (int i = 0; i < 4; i++)
		w[i] = p[little ? 3 - i : i];
	for (int i = 0; i < 3; i++)
		rgba[i] = w[first ? i + 1 : i];
	rgba[3] = w[first ? 0 : 3];
}

static void check_format(OSType format)
{
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, W, H, format, NULL, &buffer) == kCVReturnSuccess);
	if (buffer == NULL)
		return;
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
	size_t stride = CVPixelBufferGetBytesPerRow(buffer);
	for (int y = 0; y < H; y++) {
		for (int x = 0; x < W; x++) {
			const uint8_t *c = colours[y][x];
			uint8_t *p = base + y * stride + x * 4;
			if (format == kCVPixelFormatType_32BGRA) {
				p[0] = c[2]; p[1] = c[1]; p[2] = c[0]; p[3] = c[3];
			} else {
				p[0] = c[3]; p[1] = c[0]; p[2] = c[1]; p[3] = c[2];
			}
		}
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);

	CGImageRef image = SENTINEL;
	CHECK(VTCreateCGImageFromCVPixelBuffer(buffer, NULL, &image) == noErr);
	CVPixelBufferRelease(buffer);
	CHECK(image != NULL && image != SENTINEL);
	if (image == NULL || image == SENTINEL)
		return;
	CHECK(CGImageGetWidth(image) == W);
	CHECK(CGImageGetHeight(image) == H);
	CHECK(CGImageGetBitsPerComponent(image) == 8);
	CHECK(CGImageGetBitsPerPixel(image) == 32);

	CFDataRef data = CGDataProviderCopyData(CGImageGetDataProvider(image));
	size_t rowBytes = CGImageGetBytesPerRow(image);
	CHECK(data != NULL && CFDataGetLength(data) >= (CFIndex)(rowBytes * (H - 1) + W * 4));
	if (failures == 0) {
		CGBitmapInfo info = CGImageGetBitmapInfo(image);
		CGImageAlphaInfo alpha = info & kCGBitmapAlphaInfoMask;
		int premultiplied = alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaPremultipliedLast;
		for (int y = 0; y < H; y++) {
			for (int x = 0; x < W; x++) {
				uint8_t rgba[4];
				read_pixel(CFDataGetBytePtr(data) + y * rowBytes + x * 4, info, rgba);
				/* Without premultiplied alpha the values of a translucent pixel may differ. */
				if (colours[y][x][3] == 255)
					CHECK(memcmp(rgba, colours[y][x], 3) == 0);
				else if (premultiplied)
					CHECK(memcmp(rgba, colours[y][x], 4) == 0);
			}
		}
	}
	if (data != NULL)
		CFRelease(data);
	CGImageRelease(image);
}

/* What the attachments of a buffer say about alpha and colour space reaches the image. */
static void check_attachments(CGColorSpaceRef space)
{
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, W, H, kCVPixelFormatType_32BGRA, NULL, &buffer) == kCVReturnSuccess);
	CHECK(space != NULL);
	if (buffer == NULL || space == NULL)
		return;
	CVBufferSetAttachment(buffer, kCVImageBufferCGColorSpaceKey, space, kCVAttachmentMode_ShouldPropagate);
	CVBufferSetAttachment(buffer, kCVImageBufferAlphaChannelModeKey, kCVImageBufferAlphaChannelMode_StraightAlpha,
		kCVAttachmentMode_ShouldPropagate);

	CGImageRef image = SENTINEL;
	CHECK(VTCreateCGImageFromCVPixelBuffer(buffer, NULL, &image) == noErr);
	CVPixelBufferRelease(buffer);
	CHECK(image != NULL && image != SENTINEL);
	if (image == NULL || image == SENTINEL)
		return;
	CGImageAlphaInfo alpha = CGImageGetAlphaInfo(image);
	CHECK(alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaLast);
	CHECK(CFEqual(CGImageGetColorSpace(image), space));
	CGImageRelease(image);
}

/* No image for this format with this attached colour space; NULL attaches none. */
static void check_refused(OSType format, CGColorSpaceRef space, OSStatus expected)
{
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, W, H, format, NULL, &buffer) == kCVReturnSuccess);
	if (buffer == NULL)
		return;
	if (space != NULL)
		CVBufferSetAttachment(buffer, kCVImageBufferCGColorSpaceKey, space, kCVAttachmentMode_ShouldPropagate);
	CGImageRef image = SENTINEL;
	CHECK(VTCreateCGImageFromCVPixelBuffer(buffer, NULL, &image) == expected);
	CHECK(image == SENTINEL);
	CVPixelBufferRelease(buffer);
}

static void check_biplanar(void)
{
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, 16, 16, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, NULL, &buffer) ==
		kCVReturnSuccess);
	if (buffer == NULL)
		return;
	CVPixelBufferLockBaseAddress(buffer, 0);
	memset(CVPixelBufferGetBaseAddressOfPlane(buffer, 0), 255, CVPixelBufferGetBytesPerRowOfPlane(buffer, 0) * 16);
	memset(CVPixelBufferGetBaseAddressOfPlane(buffer, 1), 128, CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) * 8);
	CVPixelBufferUnlockBaseAddress(buffer, 0);

	CGImageRef image = SENTINEL;
	OSStatus status = VTCreateCGImageFromCVPixelBuffer(buffer, NULL, &image);
	CVPixelBufferRelease(buffer);
	if (status != noErr) {
		CHECK(image == SENTINEL);
		return;
	}
	CHECK(image != NULL && image != SENTINEL);
	if (image == NULL || image == SENTINEL)
		return;
	CFDataRef data = CGDataProviderCopyData(CGImageGetDataProvider(image));
	CHECK(data != NULL && CFDataGetLength(data) >= 4);
	if (data != NULL && CFDataGetLength(data) >= 4) {
		/* White has no zero in its first two bytes in any layout. */
		CHECK(CFDataGetBytePtr(data)[0] > 200 && CFDataGetBytePtr(data)[1] > 200);
	}
	if (data != NULL)
		CFRelease(data);
	CGImageRelease(image);
}

int main(void)
{
	check_format(kCVPixelFormatType_32BGRA);
	check_format(kCVPixelFormatType_32ARGB);
	check_biplanar();
	CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	check_attachments(srgb);
	CGColorSpaceRelease(srgb);
	CGColorSpaceRef gray = CGColorSpaceCreateDeviceGray();
	check_refused(kCVPixelFormatType_32BGRA, gray, kVTAllocationFailedErr);
	CGColorSpaceRelease(gray);
	CGColorSpaceRef cmyk = CGColorSpaceCreateDeviceCMYK();
	check_refused(kCVPixelFormatType_32BGRA, cmyk, kVTAllocationFailedErr);
	CGColorSpaceRelease(cmyk);
	check_refused(kCVPixelFormatType_24RGB, NULL, kVTParameterErr);

	if (failures == 0)
		printf("OK\n");
	return failures ? 1 : 0;
}
