// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Lubos Dolezel
//
// CVPixelBufferGuardPlane is the check that the readers of a pixel buffer make before they use its planes: the plane
// exists, has an address (the buffer is locked), claims enough pixels and rows, a row of them fits the stride, and no
// size is beyond what an object can have. The header is in src/frameworks/CoreVideo/private, which a build has to put on
// the include path (tests/coremedia does).
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <CoreVideo/CoreVideo.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "CVPixelBufferGuard.h"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static Boolean guard(CVPixelBufferRef buffer, size_t plane, size_t bytes, size_t width, size_t height)
{
	uint8_t* base = (uint8_t*) 1;
	size_t stride = 7;
	Boolean ok = CVPixelBufferGuardPlane(buffer, plane, bytes, width, height, &base, &stride);
	// nothing is given back for a plane that is refused
	CHECK(ok || (base == (uint8_t*) 1 && stride == 7));
	return ok;
}

static void test_own_buffers(void)
{
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreate(NULL, 33, 7, kCVPixelFormatType_32BGRA, NULL, &buffer) == kCVReturnSuccess);
	// the address is only there while the buffer is locked
	CHECK(!guard(buffer, 0, 4, 33, 7));
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t* base = NULL;
	size_t stride = 0;
	CHECK(CVPixelBufferGuardPlane(buffer, 0, 4, 33, 7, &base, &stride));
	CHECK(base == CVPixelBufferGetBaseAddress(buffer) && stride == CVPixelBufferGetBytesPerRow(buffer));
	CHECK(CVPixelBufferGuardPlane(buffer, 0, 4, 1, 1, NULL, NULL));
	CHECK(guard(buffer, 0, 4, 20, 3));
	// more than the plane claims, or than a row holds
	CHECK(!guard(buffer, 0, 4, 34, 7));
	CHECK(!guard(buffer, 0, 4, 33, 8));
	CHECK(!guard(buffer, 0, stride, 33, 7));
	CHECK(!guard(buffer, 0, SIZE_MAX, 33, 7));
	CHECK(!guard(buffer, 0, SIZE_MAX / 33 + 1, 33, 7));
	CHECK(!guard(buffer, 0, (size_t) PTRDIFF_MAX / 33 + 1, 33, 7));
	CHECK(!guard(buffer, 0, 0, 33, 7) && !guard(buffer, 0, 4, 0, 7) && !guard(buffer, 0, 4, 33, 0));
	// a buffer that is not planar has plane 0 only
	CHECK(!guard(buffer, 1, 4, 1, 1));
	CHECK(!CVPixelBufferGuardPlane(NULL, 0, 4, 1, 1, NULL, NULL));
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	CVPixelBufferRelease(buffer);

	CHECK(CVPixelBufferCreate(NULL, 33, 7, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, &buffer) == kCVReturnSuccess);
	CVPixelBufferLockBaseAddress(buffer, 0);
	CHECK(guard(buffer, 0, 1, 33, 7) && guard(buffer, 1, 2, 17, 4));
	CHECK(CVPixelBufferGuardPlane(buffer, 1, 2, 17, 4, &base, &stride) && base == CVPixelBufferGetBaseAddressOfPlane(buffer, 1)
		&& stride == CVPixelBufferGetBytesPerRowOfPlane(buffer, 1));
	CHECK(!guard(buffer, 1, 2, 18, 4) && !guard(buffer, 1, 2, 17, 5));
	CHECK(!guard(buffer, 2, 1, 1, 1));
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	CVPixelBufferRelease(buffer);
}

static void test_bytes_buffer(void)
{
	static uint8_t pixels[40 * 3];
	CVPixelBufferRef buffer = NULL;
	CHECK(CVPixelBufferCreateWithBytes(NULL, 10, 3, kCVPixelFormatType_32BGRA, pixels, 40, NULL, NULL, NULL, &buffer) == kCVReturnSuccess);
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t* base = NULL;
	size_t stride = 0;
	CHECK(CVPixelBufferGuardPlane(buffer, 0, 4, 10, 3, &base, &stride) && base == pixels && stride == 40);
	CHECK(!guard(buffer, 0, 5, 10, 3));
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	CVPixelBufferRelease(buffer);
}

int main(void)
{
	test_own_buffers();
	test_bytes_buffer();
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
