// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics -framework CoreVideo
// Copyright (C) 2026 Darling developers
//
// Images made from 4:2:0 pixel buffers. The colours are those of the standard equations of the matrix that the buffer
// names (BT.601, BT.709, SMPTE 240M, BT.2020), for full range (420f) and for video range (420v). What the documentation
// leaves open is black-box observation on macOS 26.7.3 through the public API: the matrix of a buffer that names none,
// and that a chroma sample lies in the middle of its four pixels and is blended with its neighbours.
#import <CoreGraphics/CoreGraphics.h>
#import <CoreImage/CoreImage.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(ok, ...) do { if (!(ok)) { failures++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

static CVPixelBufferRef make(int width, int height, OSType format, int y, int cb, int cr)
{
	CVPixelBufferRef buffer = NULL;
	CVPixelBufferCreate(NULL, width, height, format, NULL, &buffer);
	CVPixelBufferLockBaseAddress(buffer, 0);
	for (size_t plane = 0; plane < 2; plane++) {
		uint8_t *p = CVPixelBufferGetBaseAddressOfPlane(buffer, plane);
		size_t size = CVPixelBufferGetBytesPerRowOfPlane(buffer, plane) * CVPixelBufferGetHeightOfPlane(buffer, plane);
		for (size_t i = 0; i < size; i++)
			p[i] = plane == 0 ? y : i & 1 ? cr : cb;
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return buffer;
}

static void setCr(CVPixelBufferRef buffer, int x, int y, int cr)
{
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t *p = CVPixelBufferGetBaseAddressOfPlane(buffer, 1);
	p[y * CVPixelBufferGetBytesPerRowOfPlane(buffer, 1) + 2 * x + 1] = cr;
	CVPixelBufferUnlockBaseAddress(buffer, 0);
}

// The pixels as sRGB, RGBA, the top row first.
static uint8_t *pixels(CVPixelBufferRef buffer, int width, int height)
{
	uint8_t *data = calloc(width * height, 4);
	CIImage *image = [CIImage imageWithCVPixelBuffer:buffer];
	CHECK(image != nil && CGRectEqualToRect([image extent], CGRectMake(0, 0, width, height)), "the extent of a buffer of %d x %d", width, height);
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	if (image != nil)
		[[CIContext contextWithOptions:nil] render:image toBitmap:data rowBytes:width * 4 bounds:CGRectMake(0, 0, width, height)
			format:kCIFormatRGBA8 colorSpace:space];
	CGColorSpaceRelease(space);
	return data;
}

static int near(int a, double b)
{
	return fabs(a - b) <= 1.5;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	const struct { const char *name; CFStringRef key; double kr, kb; } matrices[] = {
		{"BT.601", kCVImageBufferYCbCrMatrix_ITU_R_601_4, 0.299, 0.114}, {"BT.709", kCVImageBufferYCbCrMatrix_ITU_R_709_2, 0.2126, 0.0722},
		{"SMPTE 240M", kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, 0.212, 0.087}, {"BT.2020", kCVImageBufferYCbCrMatrix_ITU_R_2020, 0.2627, 0.0593},
		{"no matrix", NULL, 0, 0},
	};
	const OSType formats[] = {kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange};

	for (int f = 0; f < 2; f++) {
		for (int m = 0; m < 5; m++) {
			double kr = matrices[m].kr, kb = matrices[m].kb;
			if (matrices[m].key == NULL) { // full range is BT.601, video range is BT.709
				kr = matrices[f].kr;
				kb = matrices[f].kb;
			}
			CVPixelBufferRef buffer = make(16, 16, formats[f], 120, 100, 160);
			if (matrices[m].key != NULL)
				CVBufferSetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, matrices[m].key, kCVAttachmentMode_ShouldPropagate);
			double y = f ? (120 - 16) * 255 / 219.0 : 120, scale = f ? 255 / 224.0 : 1, cb = (100 - 128) * scale, cr = (160 - 128) * scale;
			double r = y + 2 * (1 - kr) * cr, b = y + 2 * (1 - kb) * cb, g = (y - kr * r - kb * b) / (1 - kr - kb);
			uint8_t *p = pixels(buffer, 16, 16) , *q = p + (8 * 16 + 8) * 4;
			CHECK(near(q[0], r) && near(q[1], g) && near(q[2], b) && q[3] == 255, "%s, %s: %d %d %d %d and not %.0f %.0f %.0f",
				f ? "420v" : "420f", matrices[m].name, q[0], q[1], q[2], q[3], r, g, b);
			free(p);
			CVPixelBufferRelease(buffer);
		}
		CVPixelBufferRef black = make(8, 8, formats[f], f ? 16 : 0, 128, 128), white = make(8, 8, formats[f], f ? 235 : 255, 128, 128);
		uint8_t *p = pixels(black, 8, 8), *q = pixels(white, 8, 8);
		CHECK(p[0] == 0 && p[1] == 0 && p[2] == 0 && q[0] == 255 && q[1] == 255 && q[2] == 255, "%s: black %d %d %d, white %d %d %d",
			f ? "420v" : "420f", p[0], p[1], p[2], q[0], q[1], q[2]);
		free(p);
		free(q);
		CVPixelBufferRelease(black);
		CVPixelBufferRelease(white);
	}

	// The right half has another Cr. Red is 120 + 1.402 * (Cr - 128), and goes over in two pixels.
	CVPixelBufferRef step = make(16, 16, formats[0], 120, 128, 128);
	for (int y = 0; y < 8; y++)
		for (int x = 4; x < 8; x++)
			setCr(step, x, y, 178);
	uint8_t *p = pixels(step, 16, 16) + 8 * 16 * 4;
	const double red[] = {120, 120 + 70.1 / 4, 120 + 70.1 * 3 / 4, 120 + 70.1};
	for (int x = 6; x < 10; x++)
		CHECK(near(p[4 * x], red[x - 6]), "red at column %d is %d and not %.0f", x, p[4 * x], red[x - 6]);
	free(p - 8 * 16 * 4);
	CVPixelBufferRelease(step);

	// The top row of the buffer is the top row of the image; the sides may be odd.
	CVPixelBufferRef odd = make(9, 7, formats[0], 200, 128, 128);
	CVPixelBufferLockBaseAddress(odd, 0);
	uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(odd, 0);
	luma[0] = 10;
	luma[6 * CVPixelBufferGetBytesPerRowOfPlane(odd, 0) + 8] = 50;
	CVPixelBufferUnlockBaseAddress(odd, 0);
	p = pixels(odd, 9, 7);
	CHECK(near(p[0], 10) && near(p[4], 200) && near(p[(6 * 9 + 8) * 4], 50) && near(p[(6 * 9 + 7) * 4], 200),
		"9 x 7: %d %d ... %d %d", p[0], p[4], p[(6 * 9 + 7) * 4], p[(6 * 9 + 8) * 4]);
	free(p);
	CVPixelBufferRelease(odd);

	[pool release];
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
