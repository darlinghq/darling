// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// The H.264 encoder takes a 420v or y420 buffer of the size of the session without a copy. A buffer made around the
// caller's planes (CVPixelBufferCreateWithPlanarBytes) has the caller's values: a plane that is missing, has no
// address, a stride below a row or too few rows, or a count that the format does not have, must be refused for that
// frame with an error, not read, and the frames after it must still be encoded. The planes are exactly as large as
// their rows, with a guard behind them, and the sanitizers of tests/coremedia --sanitize find a read behind them.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { width = 128, height = 64 };

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

typedef struct {
	const char* name;
	OSType format;
	size_t planes;
	int lumaAddress, chromaAddress;
	size_t lumaWidth, chromaWidth; // the columns that a plane claims
	size_t lumaStride, chromaStride, lumaRows, chromaRows;
} Layout;

#define BI kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange
#define PL kCVPixelFormatType_420YpCbCr8Planar

// The first and the second are the good ones.
static const Layout layouts[] = {
	{ "good 420v", BI, 2, 1, 1, width, width / 2, width, width, height, height / 2 },
	{ "good y420", PL, 3, 1, 1, width, width / 2, width, width / 2, height, height / 2 },
	{ "420v with one plane", BI, 1, 1, 1, width, width / 2, width, width, height, height / 2 },
	{ "420v with three planes", BI, 3, 1, 1, width, width / 2, width, width, height, height / 2 },
	{ "y420 with two wide planes", PL, 2, 1, 1, width, width / 2, width, width, height, height / 2 },
	{ "420v with no luma address", BI, 2, 0, 1, width, width / 2, width, width, height, height / 2 },
	{ "420v with no chroma address", BI, 2, 1, 0, width, width / 2, width, width, height, height / 2 },
	{ "420v luma stride below a row", BI, 2, 1, 1, width, width / 2, width / 2, width, height, height / 2 },
	{ "420v chroma stride below a row", BI, 2, 1, 1, width, width / 2, width, width / 2, height, height / 2 },
	{ "420v stride 0", BI, 2, 1, 1, width, width / 2, 0, 0, height, height / 2 },
	{ "420v luma with too few rows", BI, 2, 1, 1, width, width / 2, width, width, height / 2, height / 2 },
	{ "420v chroma with too few rows", BI, 2, 1, 1, width, width / 2, width, width, height, height / 4 },
	{ "y420 with a short chroma stride", PL, 3, 1, 1, width, width / 2, width, width / 4, height, height / 2 },
	{ "420v narrow luma", BI, 2, 1, 1, width / 2, width / 2, width, width, height, height / 2 },
	{ "420v narrow chroma", BI, 2, 1, 1, width, width / 4, width, width, height, height / 2 },
	{ "y420 narrow luma", PL, 3, 1, 1, width / 2, width / 2, width, width / 2, height, height / 2 },
	{ "y420 narrow chroma", PL, 3, 1, 1, width, width / 4, width, width / 2, height, height / 2 },
};
#define COUNT (sizeof layouts / sizeof layouts[0])

static OSStatus g_status[COUNT];
static int g_sample[COUNT], g_done[COUNT];

static void output(void* refcon, void* frame, OSStatus status, VTEncodeInfoFlags flags, CMSampleBufferRef sample)
{
	size_t i = (size_t) frame;
	g_status[i] = status;
	g_sample[i] = sample != NULL;
	g_done[i] = 1;
}

int main(void)
{
	VTCompressionSessionRef session = NULL;
	CHECK(VTCompressionSessionCreate(NULL, width, height, kCMVideoCodecType_H264, NULL, NULL, NULL, output, NULL, &session) == noErr);
	if (session == NULL)
		return 1;
	for (size_t i = 0; i < COUNT; i++) {
		const Layout* layout = &layouts[i];
		// each plane ends with the last byte of the columns that it claims, as malloc'ed memory that the sanitizers watch
		size_t widths[3] = { layout->lumaWidth, layout->chromaWidth, layout->chromaWidth };
		size_t heights[3] = { layout->lumaRows, layout->chromaRows, layout->chromaRows };
		size_t strides[3] = { layout->lumaStride, layout->chromaStride, layout->chromaStride };
		size_t bytes[3] = { 1, layout->format == BI ? 2 : 1, 1 };
		uint8_t* memory[3];
		void* bases[3];
		for (int p = 0; p < 3; p++) {
			size_t size = (heights[p] - 1) * strides[p] + widths[p] * bytes[p];
			memory[p] = malloc(size);
			memset(memory[p], 0x80, size);
			bases[p] = memory[p];
		}
		if (!layout->lumaAddress)
			bases[0] = NULL;
		if (!layout->chromaAddress)
			bases[1] = NULL;
		CVPixelBufferRef buffer = NULL;
		CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, width, height, layout->format, NULL, 0, layout->planes, bases, widths,
			heights, strides, NULL, NULL, NULL, &buffer) == kCVReturnSuccess);
		OSStatus status = VTCompressionSessionEncodeFrame(session, buffer, CMTimeMake((int64_t) i, 30), kCMTimeInvalid, NULL,
			(void*) i, NULL);
		VTCompressionSessionCompleteFrames(session, kCMTimeInvalid);
		if (i < 2) {
			CHECK(status == noErr && g_done[i] && g_status[i] == noErr && g_sample[i]);
		} else {
			// refused: by the call or by the callback, with no sample
			int refused = status != noErr || (g_done[i] && g_status[i] != noErr && !g_sample[i]);
			if (!refused)
				printf("FAIL %s: the frame was encoded\n", layout->name), g_failures++;
		}
		CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL);
		CVPixelBufferRelease(buffer);
		for (int p = 0; p < 3; p++)
			free(memory[p]);
	}
	VTCompressionSessionInvalidate(session);
	CFRelease(session);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
