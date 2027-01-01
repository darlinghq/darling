// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// libswscale may be given the planes of a caller's buffer as they are, with a size that av_buffer_create is told.
// The memory of a caller's plane ends at its last active byte, so the size must never go past it. The test replaces
// av_buffer_create (the macro of the build line) and compares every size that is given for a range inside one of the
// planes with what is left of that plane. Whole pictures with padded rows, and crops through a clean aperture, in
// both directions. The crops must take the direct path, or the check would see nothing. The bytes between the end of a
// row and its stride belong to the caller too: they are filled with a pattern and must be the same afterwards, also
// where a picture is letterboxed into an area that does not reach the last row (the direct path would write a whole
// block there).
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <libavutil/buffer.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The build line renames the calls of av_buffer_create, the header included.
extern AVBufferRef* (av_buffer_create)(uint8_t*, size_t, void (*)(void*, uint8_t*), void*, int);
extern OSStatus VTPixelTransferSessionSetPropertyInternal(VTSessionRef, CFStringRef, CFTypeRef);

static struct { uint8_t* start; size_t size; } g_planes[2];
static int g_count, g_direct, g_tooLarge;
enum { padding = 0xa5 };

AVBufferRef* darling_test_buffer_create(uint8_t* data, size_t size, void (*release)(void*, uint8_t*), void* opaque, int flags)
{
	for (int i = 0; i < g_count; i++) {
		if (data >= g_planes[i].start && data < g_planes[i].start + g_planes[i].size) {
			g_direct++;
			if (size > (size_t) (g_planes[i].start + g_planes[i].size - data))
				g_tooLarge++;
		}
	}
	return (av_buffer_create)(data, size, release, opaque, flags);
}

static void noRelease(void* refcon, const void* address) {}

static int failures;

static const struct {
	const char* name;
	OSType format;
	int width, height, stride;
	int cropWidth, cropHeight, cropX, cropY; // 0: the whole picture
	int mustBeDirect;
	int letterbox; // the caller's buffer has this aspect, the other one 128x64, and the picture is letterboxed
} cases[] = {
	{ "420v 128, stride 256", '420v', 128, 64, 256, 0, 0, 0, 0, 0, 0 },
	{ "420v 192, stride 192", '420v', 192, 64, 192, 0, 0, 0, 0, 0, 0 },
	{ "420v 100, stride 128", '420v', 100, 64, 128, 0, 0, 0, 0, 0, 0 },
	{ "420v 256, left 128 columns", '420v', 256, 64, 256, 128, 64, -64, 0, 1, 0 },
	{ "420v 256, upper 32 rows, left 128", '420v', 256, 64, 320, 128, 32, -64, -16, 1, 0 },
	{ "BGRA 64, stride 512", 'BGRA', 64, 64, 512, 0, 0, 0, 0, 0, 0 },
	{ "BGRA 256, left 64 columns", 'BGRA', 256, 64, 1024, 64, 64, -96, 0, 1, 0 },
	{ "BGRA 256, upper rows only", 'BGRA', 256, 64, 1024, 256, 32, 0, -16, 1, 0 },
	{ "420v 114, stride 128, letterboxed", '420v', 114, 96, 128, 0, 0, 0, 0, 0, 1 },
	{ "422v 114, stride 128, letterboxed", '422v', 114, 96, 128, 0, 0, 0, 0, 0, 1 },
	{ "422v 114, stride 128, whole", '422v', 114, 64, 128, 0, 0, 0, 0, 0, 0 },
	{ "BGRA 70, stride 512, letterboxed", 'BGRA', 70, 96, 512, 0, 0, 0, 0, 0, 1 },
};

int main(void)
{
	for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		for (int write = 0; write < 2; write++) {
			int planar = cases[i].format == '420v' || cases[i].format == '422v';
			int full = cases[i].format == '422v'; // chroma has all the rows
			int width = cases[i].width, height = cases[i].height, stride = cases[i].stride;
			void* bases[2];
			size_t widths[2] = { width, width / 2 }, heights[2] = { height, full ? height : height / 2 }, strides[2] = { stride, stride };
			g_count = planar ? 2 : 1;
			for (int k = 0; k < g_count; k++) {
				// rows before the last are padded to the stride, the last one ends at its active bytes
				g_planes[k].size = (heights[k] - 1) * stride + (planar ? width : 4 * width);
				if (posix_memalign((void**) &g_planes[k].start, 64, g_planes[k].size) != 0)
					abort();
				memset(g_planes[k].start, 100, g_planes[k].size);
				// the padding of the rows before the last one
				size_t active = planar ? width : 4 * width;
				for (size_t y = 0; y + 1 < heights[k]; y++)
					memset(g_planes[k].start + y * stride + active, padding, stride - active);
				bases[k] = g_planes[k].start;
			}
			CVPixelBufferRef caller = NULL, other = NULL;
			CVReturn made = planar ? CVPixelBufferCreateWithPlanarBytes(NULL, width, height, cases[i].format, NULL, 0, 2, bases,
				widths, heights, strides, NULL, NULL, NULL, &caller)
				: CVPixelBufferCreateWithBytes(NULL, width, height, cases[i].format, bases[0], stride, noRelease, NULL, NULL, &caller);
			CVPixelBufferCreate(NULL, 128, 64, planar ? kCVPixelFormatType_32BGRA : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
				NULL, &other);
			int letterbox = cases[i].letterbox;
			VTPixelTransferSessionRef session = NULL;
			VTPixelTransferSessionCreate(NULL, &session);
			if (made != kCVReturnSuccess || caller == NULL || other == NULL || session == NULL) {
				printf("FAIL %s: setup\n", cases[i].name);
				failures++;
				return 1;
			}
			if (cases[i].cropWidth) {
				int values[4] = { cases[i].cropWidth, cases[i].cropHeight, cases[i].cropX, cases[i].cropY };
				CFStringRef keys[4] = { kCVImageBufferCleanApertureWidthKey, kCVImageBufferCleanApertureHeightKey,
					kCVImageBufferCleanApertureHorizontalOffsetKey, kCVImageBufferCleanApertureVerticalOffsetKey };
				CFNumberRef numbers[4];
				for (int k = 0; k < 4; k++)
					numbers[k] = CFNumberCreate(NULL, kCFNumberIntType, &values[k]);
				CFDictionaryRef aperture = CFDictionaryCreate(NULL, (const void**) keys, (const void**) numbers, 4,
					&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
				VTPixelTransferSessionSetPropertyInternal((VTSessionRef) session, kVTPixelTransferPropertyKey_ScalingMode,
					kVTScalingMode_CropSourceToCleanAperture);
				if (write)
					VTPixelTransferSessionSetPropertyInternal((VTSessionRef) session,
						kVTPixelTransferPropertyKey_DestinationCleanAperture, aperture);
				else
					CVBufferSetAttachment(caller, kCVImageBufferCleanApertureKey, aperture, kCVAttachmentMode_ShouldPropagate);
				for (int k = 0; k < 4; k++)
					CFRelease(numbers[k]);
				CFRelease(aperture);
			}
			if (letterbox)
				VTPixelTransferSessionSetPropertyInternal((VTSessionRef) session, kVTPixelTransferPropertyKey_ScalingMode,
					kVTScalingMode_Letterbox);
			g_direct = g_tooLarge = 0;
			OSStatus status = write ? VTPixelTransferSessionTransferImage(session, other, caller)
				: VTPixelTransferSessionTransferImage(session, caller, other);
			if (status != noErr) {
				printf("FAIL %s, %s: status %d\n", cases[i].name, write ? "write" : "read", (int) status);
				failures++;
			}
			for (int k = 0; k < g_count; k++) {
				size_t active = planar ? width : 4 * width;
				for (size_t y = 0; y + 1 < heights[k]; y++)
					for (size_t x = active; x < (size_t) stride; x++)
						if (g_planes[k].start[y * stride + x] != padding) {
							printf("FAIL %s, %s: the padding of row %zu of plane %d was written\n", cases[i].name,
								write ? "write" : "read", y, k);
							failures++;
							y = heights[k];
							break;
						}
			}
			if (g_tooLarge) {
				printf("FAIL %s, %s: a size given to FFmpeg goes past the plane\n", cases[i].name, write ? "write" : "read");
				failures++;
			}
			if (cases[i].mustBeDirect && g_direct == 0) {
				printf("FAIL %s, %s: the direct path was not taken, nothing was checked\n", cases[i].name, write ? "write" : "read");
				failures++;
			}
			VTPixelTransferSessionInvalidate(session);
			CFRelease(session);
			CVPixelBufferRelease(caller);
			CVPixelBufferRelease(other);
			for (int k = 0; k < g_count; k++)
				free(g_planes[k].start);
		}
	}
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
