// CFLAGS: -framework Foundation -framework CoreImage -framework CoreGraphics -framework CoreVideo
// Copyright (C) 2026 Darling developers
//
// -[CIContext render:toCVPixelBuffer:] into 32BGRA, 420f and 420v buffers. The luma and chroma are those of the standard
// equations of the matrix that the buffer names. Black-box observation on macOS 26.7.3 through the public API, where the
// documentation is silent: the matrix of a buffer that names none; a chroma sample is the mean of its four pixels; a pixel
// of the image goes to its own place in the buffer, whose lower left corner is the origin; the rest keeps its values.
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

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	CIContext *context = [CIContext contextWithOptions:nil];
	const struct { const char *name; CFStringRef key; double kr, kb; } matrices[] = {
		{"BT.601", kCVImageBufferYCbCrMatrix_ITU_R_601_4, 0.299, 0.114}, {"BT.709", kCVImageBufferYCbCrMatrix_ITU_R_709_2, 0.2126, 0.0722},
		{"SMPTE 240M", kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, 0.212, 0.087}, {"BT.2020", kCVImageBufferYCbCrMatrix_ITU_R_2020, 0.2627, 0.0593},
		{"no matrix", NULL, 0, 0},
	};
	int v[3], w[3];

	for (int f = 0; f < 2; f++) {
		for (int m = 0; m < 5; m++) {
			double kr = matrices[m].key ? matrices[m].kr : matrices[f].kr, kb = matrices[m].key ? matrices[m].kb : matrices[f].kb;
			CVPixelBufferRef buffer = make(16, formats[f + 1]);
			if (matrices[m].key != NULL)
				CVBufferSetAttachment(buffer, kCVImageBufferYCbCrMatrixKey, matrices[m].key, kCVAttachmentMode_ShouldPropagate);
			[context render:colour(200, 120, 60, CGRectMake(0, 0, 16, 16)) toCVPixelBuffer:buffer];
			double y = kr * 200 + (1 - kr - kb) * 120 + kb * 60, cb = (60 - y) / 2 / (1 - kb), cr = (200 - y) / 2 / (1 - kr);
			if (f) {
				y = 16 + y * 219 / 255;
				cb *= 224 / 255.0;
				cr *= 224 / 255.0;
			}
			get(buffer, 8, 8, v);
			CHECK(near(v[0], y) && near(v[1], 128 + cb) && near(v[2], 128 + cr), "%s, %s: %d %d %d and not %.0f %.0f %.0f",
				names[f + 1], matrices[m].name, v[0], v[1], v[2], y, 128 + cb, 128 + cr);
			CVPixelBufferRelease(buffer);
		}
	}

	// White, and red from column 7 on: the chroma of columns 6 and 7 is the mean of both.
	CVPixelBufferRef edge = make(16, formats[1]);
	[context render:[colour(255, 0, 0, CGRectMake(7, 0, 9, 16)) imageByCompositingOverImage:colour(255, 255, 255, CGRectMake(0, 0, 16, 16))]
		toCVPixelBuffer:edge];
	get(edge, 6, 5, v);
	get(edge, 7, 5, w);
	CHECK(v[0] == 255 && near(w[0], 76) && near(v[2], 191.75) && v[2] == w[2], "an edge inside a chroma sample: %d %d, Cr %d", v[0], w[0], v[2]);
	CVPixelBufferRelease(edge);

	// The same of an image that is a bitmap and not computed: 4 x 4 pixels, half transparent, moved to 8, 4.
	const uint32_t half = 0x80800000; // premultiplied red
	uint32_t square[16];
	for (int i = 0; i < 16; i++)
		square[i] = half;
	CGColorSpaceRef rgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef bitmap = CGBitmapContextCreate(square, 4, 4, 8, 16, rgb, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGImageRef cgImage = CGBitmapContextCreateImage(bitmap);
	CVPixelBufferRef target = make(32, formats[0]);
	[context render:[[CIImage imageWithCGImage:cgImage] imageByApplyingTransform:CGAffineTransformMakeTranslation(8, 4)] toCVPixelBuffer:target];
	get(target, 8, 27, v);
	CHECK(near(v[2], 128) && v[1] == 0 && v[0] == 0, "a bitmap: %d %d %d", v[0], v[1], v[2]);
	const int beside[][2] = {{7, 27}, {12, 27}, {8, 28}, {8, 23}};
	for (int i = 0; i < 4; i++) {
		get(target, beside[i][0], beside[i][1], v);
		CHECK(v[0] == kOld && v[2] == kOld, "%d %d at %d, %d, beside a bitmap", v[0], v[2], beside[i][0], beside[i][1]);
	}
	CVPixelBufferRelease(target);
	CGImageRelease(cgImage);
	CGContextRelease(bitmap);
	CGColorSpaceRelease(rgb);

	for (int f = 0; f < 3; f++) {
		const int white = f == 2 ? 235 : 255;
		// Pixels at 8 to 23 from the left and 4 to 19 from the bottom.
		CVPixelBufferRef buffer = make(32, formats[f]);
		[context render:colour(255, 255, 255, CGRectMake(8, 4, 16, 16)) toCVPixelBuffer:buffer];
		const int inside[][2] = {{8, 12}, {23, 12}, {8, 27}, {23, 27}}, outside[][2] = {{7, 12}, {24, 27}, {8, 11}, {23, 28}, {0, 31}, {31, 0}};
		for (int i = 0; i < 4; i++) {
			get(buffer, inside[i][0], inside[i][1], v);
			CHECK(v[0] == white, "%s: %d at %d, %d, inside the image", names[f], v[0], inside[i][0], inside[i][1]);
		}
		for (int i = 0; i < 6; i++) {
			get(buffer, outside[i][0], outside[i][1], v);
			CHECK(v[0] == kOld && v[1] == kOld && v[2] == kOld, "%s: %d %d %d at %d, %d, outside the image", names[f], v[0], v[1], v[2],
				outside[i][0], outside[i][1]);
		}
		CVPixelBufferRelease(buffer);

		// Partly outside the buffer: its last 8 columns and first 12 rows are left. An image beside it and an empty one change nothing.
		buffer = make(32, formats[f]);
		[context render:colour(255, 255, 255, CGRectMake(-8, -4, 16, 16)) toCVPixelBuffer:buffer];
		[context render:colour(255, 255, 255, CGRectMake(100, 100, 32, 32)) toCVPixelBuffer:buffer];
		[context render:[CIImage emptyImage] toCVPixelBuffer:buffer];
		get(buffer, 7, 20, v);
		get(buffer, 8, 20, w);
		CHECK(v[0] == white && w[0] == kOld, "%s: %d and %d at the right edge", names[f], v[0], w[0]);
		get(buffer, 0, 31, v);
		get(buffer, 0, 19, w);
		CHECK(v[0] == white && w[0] == kOld, "%s: %d and %d at the upper edge", names[f], v[0], w[0]);
		get(buffer, 31, 0, v);
		CHECK(v[0] == kOld, "%s: an image that is not in the buffer wrote %d", names[f], v[0]);
		CVPixelBufferRelease(buffer);

		// An image without an end fills the buffer.
		buffer = make(32, formats[f]);
		[context render:[CIImage imageWithColor:[CIColor colorWithRed:1 green:1 blue:1]] toCVPixelBuffer:buffer];
		get(buffer, 0, 0, v);
		get(buffer, 31, 31, w);
		CHECK(v[0] == white && w[0] == white, "%s: %d and %d of an infinite image", names[f], v[0], w[0]);
		CVPixelBufferRelease(buffer);
	}

	[pool release];
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
