// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// CIPlanarBuffer.m reads and writes the planes of a 420v buffer. A buffer around the caller's memory carries the
// caller's values, so a plane that is missing, has no address or is smaller than its rows must be refused, with the
// buffer unlocked again and nothing written. The file is compiled as it is, with the tests of tests/coremedia.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "CIPlanarBuffer.h"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static uint8_t g_luma[64 * 8], g_chroma[64 * 4], g_rgba[16 * 8 * 4];

// A 16 x 8 buffer of 420v around the blocks above, with the given plane values; the blocks are filled with 0x40.
static void attempt(const char* name, size_t planes, int lumaAddress, int chromaAddress, size_t lumaStride, size_t chromaStride,
	size_t chromaWidth, size_t chromaHeight, int expectImage)
{
	memset(g_luma, 0x40, sizeof g_luma);
	memset(g_chroma, 0x40, sizeof g_chroma);
	void* bases[2] = { lumaAddress ? g_luma : NULL, chromaAddress ? g_chroma : NULL };
	size_t widths[2] = { 16, chromaWidth }, heights[2] = { 8, chromaHeight }, rows[2] = { lumaStride, chromaStride };
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, 0, planes,
		bases, widths, heights, rows, NULL, NULL, NULL, &buffer) == kCVReturnSuccess);
	uint8_t* image = CIPlanarBufferCopyRGBA(buffer);
	if (image == NULL == expectImage)
		printf("FAIL %s: read %s\n", name, expectImage ? "refused" : "accepted"), g_failures++;
	free(image);
	memset(g_rgba, 0xff, sizeof g_rgba);
	CIPlanarBufferWriteRGBA(buffer, g_rgba, 0, 0, 16, 8);
	int changed = 0;
	for (size_t i = 0; i < sizeof g_luma; i++)
		changed += g_luma[i] != 0x40;
	for (size_t i = 0; i < sizeof g_chroma; i++)
		changed += g_chroma[i] != 0x40;
	if ((changed != 0) != expectImage)
		printf("FAIL %s: write %s\n", name, expectImage ? "wrote nothing" : "wrote");
	g_failures += (changed != 0) != expectImage;
	// the lock of both calls is given back
	CHECK(CVPixelBufferGetBaseAddressOfPlane(buffer, 0) == NULL);
	CVPixelBufferRelease(buffer);
}

int main(void)
{
	attempt("good", 2, 1, 1, 64, 64, 8, 4, 1);
	attempt("one plane", 1, 1, 1, 64, 64, 8, 4, 0);
	attempt("no luma address", 2, 0, 1, 64, 64, 8, 4, 0);
	attempt("no chroma address", 2, 1, 0, 64, 64, 8, 4, 0);
	attempt("luma stride below a row", 2, 1, 1, 8, 64, 8, 4, 0);
	attempt("chroma stride below a row", 2, 1, 1, 64, 8, 8, 4, 0);
	attempt("stride 0", 2, 1, 1, 0, 0, 8, 4, 0);
	attempt("chroma with too few columns", 2, 1, 1, 64, 64, 4, 4, 0);
	attempt("chroma with too few rows", 2, 1, 1, 64, 64, 8, 2, 0);
	attempt("huge stride", 2, 1, 1, SIZE_MAX / 2, 64, 8, 4, 0);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
