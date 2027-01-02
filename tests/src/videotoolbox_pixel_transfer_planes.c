// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// A pixel transfer between a buffer that Darling allocated and one made around the caller's planes
// (CVPixelBufferCreateWithPlanarBytes). The values of such a buffer are the caller's: a plane that is missing, has no
// address, a stride below a row, too few rows, or a count that is not the format's must be refused with
// kVTPixelTransferNotSupportedErr, and nothing behind the planes of the caller may be read or written. The planes are
// exactly as large as their rows, with a guard behind them, so that a reader or writer that assumes the padding of
// Darling's own buffers is found (by the guard, and by the sanitizers of tests/coremedia --sanitize).
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreVideo/CoreVideo.h>
#include <VideoToolbox/VideoToolbox.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { width = 128, height = 16, guard = 256 };

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// One plane of the caller: exactly rows * stride bytes at a 64-byte boundary, and a guard of 0xa5 behind it.
typedef struct { uint8_t* memory; size_t size; } Plane;

static Plane makePlane(size_t size, int fill)
{
	Plane plane = { NULL, size };
	if (posix_memalign((void**) &plane.memory, 64, size + guard) != 0)
		abort();
	memset(plane.memory, fill, size);
	memset(plane.memory + size, 0xa5, guard);
	return plane;
}

static int guardIntact(Plane plane)
{
	for (size_t i = 0; i < guard; i++)
		if (plane.memory[plane.size + i] != 0xa5)
			return 0;
	return 1;
}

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

// width x height; the good ones have what the format needs, the others one thing wrong. 420v has chroma of two bytes
// per element in one plane, y420 has Cb and Cr in two planes.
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
	{ "420v stride over 32 bits", BI, 2, 1, 1, width, width / 2, ((size_t) 1 << 32) + width, width, height, height / 2 },
	{ "420v narrow luma", BI, 2, 1, 1, width / 2, width / 2, width, width, height, height / 2 },
	{ "420v narrow chroma", BI, 2, 1, 1, width, width / 4, width, width, height, height / 2 },
	{ "y420 narrow luma", PL, 3, 1, 1, width / 2, width / 2, width, width / 2, height, height / 2 },
	{ "y420 narrow chroma", PL, 3, 1, 1, width, width / 4, width, width / 2, height, height / 2 },
};

static int isGood(const Layout* layout) { return layout->name[0] == 'g'; }

// Makes the buffer of a layout. Each plane of the caller ends with the last byte of the columns that it claims, as
// a caller's plane may, and has a guard behind it.
static CVPixelBufferRef make(const Layout* layout, Plane* planes, int lumaFill, int chromaFill)
{
	int biPlanar = layout->format == BI;
	size_t widths[3] = { layout->lumaWidth, layout->chromaWidth, layout->chromaWidth };
	size_t heights[3] = { layout->lumaRows, layout->chromaRows, layout->chromaRows };
	size_t strides[3] = { layout->lumaStride, layout->chromaStride, layout->chromaStride };
	size_t bytes[3] = { 1, biPlanar ? 2 : 1, 1 };
	void* bases[3];
	for (int i = 0; i < 3; i++) {
		size_t stride = strides[i] > ((size_t) 1 << 31) ? width : strides[i];
		planes[i] = makePlane((heights[i] - 1) * stride + widths[i] * bytes[i], i == 0 ? lumaFill : chromaFill);
		bases[i] = planes[i].memory;
	}
	if (!layout->lumaAddress)
		bases[0] = NULL;
	if (!layout->chromaAddress)
		bases[1] = NULL;
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithPlanarBytes(NULL, width, height, layout->format, NULL, 0, layout->planes, bases, widths, heights,
		strides, NULL, NULL, NULL, &buffer) == kCVReturnSuccess);
	return buffer;
}

static int blackBGRA(CVPixelBufferRef buffer)
{
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	const uint8_t* base = CVPixelBufferGetBaseAddress(buffer);
	size_t stride = CVPixelBufferGetBytesPerRow(buffer);
	int ok = 1;
	for (size_t y = 0; y < height; y++)
		for (size_t x = 0; x < width; x++) {
			const uint8_t* p = base + y * stride + 4 * x;
			ok &= p[0] < 4 && p[1] < 4 && p[2] < 4 && p[3] == 255;
		}
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	return ok;
}

static void release(Plane* planes)
{
	for (int i = 0; i < 3; i++)
		free(planes[i].memory);
}

static int guardsIntact(const Plane* planes) { return guardIntact(planes[0]) && guardIntact(planes[1]) && guardIntact(planes[2]); }

static void expectRefused(const Layout* layout, const char* what, OSStatus status)
{
	if (status != kVTPixelTransferNotSupportedErr)
		printf("FAIL %s, %s: the status is %d\n", layout->name, what, (int) status), g_failures++;
}

// One layout against Darling's own buffer of the format `other`: the caller's buffer is read from (black of the video
// range: 16 for luma, 128 for no colour), or written to from a black one, and the memory behind the planes must stay.
static void run(VTPixelTransferSessionRef session, const Layout* layout, OSType other, int write)
{
	char what[64];
	snprintf(what, sizeof what, "%s %s", write ? "write from" : "read to", other == kCVPixelFormatType_32BGRA ? "BGRA" : "its own format");
	Plane planes[3];
	CVPixelBufferRef peer = NULL;
	CHECK(CVPixelBufferCreate(NULL, width, height, other, NULL, &peer) == kCVReturnSuccess);
	int good = isGood(layout);
	if (write) {
		// a peer of black, and planes of 0x55 that must all change for a good layout and none for a bad one
		CVPixelBufferLockBaseAddress(peer, 0);
		if (other == kCVPixelFormatType_32BGRA)
			memset(CVPixelBufferGetBaseAddress(peer), 0, CVPixelBufferGetBytesPerRow(peer) * height);
		else
			for (size_t p = 0; p < CVPixelBufferGetPlaneCount(peer); p++)
				memset(CVPixelBufferGetBaseAddressOfPlane(peer, p), p == 0 ? 16 : 128,
					CVPixelBufferGetBytesPerRowOfPlane(peer, p) * CVPixelBufferGetHeightOfPlane(peer, p));
		CVPixelBufferUnlockBaseAddress(peer, 0);
	}
	CVPixelBufferRef caller = make(layout, planes, write ? 0x55 : 16, write ? 0x55 : 128);
	OSStatus status = write ? VTPixelTransferSessionTransferImage(session, peer, caller)
		: VTPixelTransferSessionTransferImage(session, caller, peer);
	if (good) {
		CHECK(status == noErr);
		if (!write && other == kCVPixelFormatType_32BGRA)
			CHECK(blackBGRA(peer));
	} else {
		expectRefused(layout, what, status);
	}
	if (write) {
		int untouched = 1;
		for (int p = 0; p < 3; p++)
			for (size_t k = 0; k < planes[p].size; k++)
				untouched &= planes[p].memory[k] == 0x55;
		if (good ? untouched : !untouched)
			printf("FAIL %s, %s: the planes %s\n", layout->name, what, good ? "were not written" : "were changed"), g_failures++;
	}
	if (!guardsIntact(planes))
		printf("FAIL %s, %s: the memory behind a plane was written\n", layout->name, what), g_failures++;
	CHECK(CVPixelBufferGetBaseAddressOfPlane(caller, 0) == NULL);
	CVPixelBufferRelease(caller);
	CVPixelBufferRelease(peer);
	release(planes);
}

int main(void)
{
	VTPixelTransferSessionRef session = NULL;
	CHECK(VTPixelTransferSessionCreate(NULL, &session) == noErr);
	for (size_t i = 0; i < sizeof layouts / sizeof layouts[0]; i++)
		for (int write = 0; write < 2; write++) {
			run(session, &layouts[i], kCVPixelFormatType_32BGRA, write);
			run(session, &layouts[i], layouts[i].format, write);
		}
	VTPixelTransferSessionInvalidate(session);
	CFRelease(session);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
