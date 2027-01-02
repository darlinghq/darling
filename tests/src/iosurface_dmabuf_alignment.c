// Copyright (C) 2026 Lubos Dolezel
//
// Every surface that fits the host's udmabuf limit exports a DMA-BUF.
//
// The export (_IOSurfaceGetDMABuf) is a udmabuf over the surface's memory, and
// the kernel takes only whole host pages: 4 KiB on x86_64 hosts, 16 KiB on
// Apple Silicon and Asahi Linux. Darling used to align the allocation size
// (kIOSurfaceAllocSize) to 4 KiB, so on a 16 KiB host the export was skipped
// for every surface whose size is not a multiple of 16 KiB: 1280x720 and
// 3840x2160 4:2:0 video frames (1,382,400 and 12,441,600 bytes) and every small
// surface stayed on the copy path. (1920x1080 4:2:0, 3,110,400 bytes, rounds up
// to exactly 190 pages of 16 KiB and exported all along.)
// The allocation is now aligned to the host page size, which the guest
// reports through getpagesize().
//
// The test checks, for video-frame and small shapes:
//  - IOSurfaceGetPropertyAlignment(kIOSurfaceAllocSize) is the host page size
//    (at least 4 KiB), IOSurfaceAlignProperty agrees with it, and a surface's
//    IOSurfaceGetAllocSize is that alignment of what its planes need, so an
//    application that sizes a buffer with the alignment function gets the
//    surface's own size;
//  - rows keep their 64-byte alignment and, where the host's pages are larger
//    than 4 KiB, planes after the first start on a host page (so that each can be
//    exported on its own), which IOSurfaceGetBaseAddressOfPlane reports;
//  - the surface exports a DMA-BUF that holds the allocation and three rows of
//    room past it, up to a host page (for GPUs that work in blocks of rows), and
//    a mapping of it shows what the CPU wrote under a lock (the export is the memory, not
//    a copy);
//  - a sweep of sizes around page boundaries, every one of which exports.
// Negative control: a surface over the kernel's udmabuf limit (when the host
// has a limit below its size) still has none, so the export checks above can
// fail.
//
// Prints SKIP, and passes, where the host cannot export surfaces at all (no
// writable /dev/udmabuf, or DMA-BUF export is off in the org.darlinghq.iosurface
// defaults).
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurface.h>
#include <CoreVideo/CoreVideo.h>
#include <IOSurface/IOSurfacePriv.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define FORMAT_BGRA 0x42475241u /* 'BGRA' */
#define FORMAT_420V 0x34323076u /* '420v' */

static void setNumber(CFMutableDictionaryRef dict, CFStringRef key, int value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &value);
	CFDictionarySetValue(dict, key, number);
	CFRelease(number);
}

static IOSurfaceRef createBGRA(int width, int height)
{
	CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setNumber(props, kIOSurfaceWidth, width);
	setNumber(props, kIOSurfaceHeight, height);
	setNumber(props, kIOSurfaceBytesPerElement, 4);
	setNumber(props, kIOSurfacePixelFormat, (int) FORMAT_BGRA);
	IOSurfaceRef surface = IOSurfaceCreate(props);
	CFRelease(props);
	return surface;
}

// Full-size 1-byte luma and half-size 2-byte chroma, as video frames have.
static IOSurfaceRef createBiPlanar(int width, int height)
{
	CFMutableDictionaryRef props = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	setNumber(props, kIOSurfaceWidth, width);
	setNumber(props, kIOSurfaceHeight, height);
	setNumber(props, kIOSurfacePixelFormat, (int) FORMAT_420V);
	CFMutableArrayRef planes = CFArrayCreateMutable(NULL, 2, &kCFTypeArrayCallBacks);
	for (int i = 0; i < 2; i++)
	{
		CFMutableDictionaryRef plane = CFDictionaryCreateMutable(NULL, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		setNumber(plane, kIOSurfacePlaneWidth, i == 0 ? width : width / 2);
		setNumber(plane, kIOSurfacePlaneHeight, i == 0 ? height : height / 2);
		setNumber(plane, kIOSurfacePlaneBytesPerElement, i == 0 ? 1 : 2);
		CFArrayAppendValue(planes, plane);
		CFRelease(plane);
	}
	CFDictionarySetValue(props, kIOSurfacePlaneInfo, planes);
	CFRelease(planes);
	IOSurfaceRef surface = IOSurfaceCreate(props);
	CFRelease(props);
	return surface;
}

static bool getBuffer(IOSurfaceRef surface, size_t plane, _IOSurfaceDMABuf* buffer)
{
	memset(buffer, 0, sizeof(*buffer));
	buffer->version = _IOSURFACE_DMABUF_VERSION;
	buffer->fd = -1;
	return _IOSurfaceGetDMABuf(surface, plane, buffer);
}

// The bytes the planes of the surface need, from what the surface reports.
static size_t planesEnd(IOSurfaceRef surface)
{
	size_t planes = IOSurfaceGetPlaneCount(surface);
	const uint8_t* base = IOSurfaceGetBaseAddress(surface);
	if (planes == 0)
		return IOSurfaceGetBytesPerRow(surface) * IOSurfaceGetHeight(surface);
	size_t end = 0;
	for (size_t i = 0; i < planes; i++)
	{
		size_t offset = (size_t) ((const uint8_t*) IOSurfaceGetBaseAddressOfPlane(surface, i) - base);
		size_t planeEnd = offset + IOSurfaceGetBytesPerRowOfPlane(surface, i) * IOSurfaceGetHeightOfPlane(surface, i);
		if (planeEnd > end)
			end = planeEnd;
	}
	return end;
}

static long udmabufLimitMiB(void)
{
	FILE* file = fopen("/Volumes/SystemRoot/sys/module/udmabuf/parameters/size_limit_mb", "r");
	if (!file)
		return -1;
	long limit = -1;
	if (fscanf(file, "%ld", &limit) != 1)
		limit = -1;
	fclose(file);
	return limit;
}

// What the DMA-BUF of a whole surface holds: the allocation and, past it, room
// for three more rows, up to a host page. A software rasterizer reads and writes
// a render target in blocks of four rows, so the memory a GPU is given reaches
// past the last row; that room is not part of the allocation size (see
// IOSurfacePriv.h).
static size_t exportedSize(IOSurfaceRef surface)
{
	size_t page = (size_t) getpagesize();
	size_t planes = IOSurfaceGetPlaneCount(surface);
	size_t widest = planes ? 0 : IOSurfaceGetBytesPerRow(surface);
	for (size_t i = 0; i < planes; i++)
	{
		size_t bytesPerRow = IOSurfaceGetBytesPerRowOfPlane(surface, i);
		if (bytesPerRow > widest)
			widest = bytesPerRow;
	}
	return (IOSurfaceGetAllocSize(surface) + 3 * widest + page - 1) / page * page;
}

// The checks every exportable surface has to pass.
static void checkSurface(const char* name, IOSurfaceRef surface)
{
	CHECK(surface != NULL);
	if (!surface)
		return;
	size_t page = (size_t) getpagesize();
	size_t alignment = IOSurfaceGetPropertyAlignment(kIOSurfaceAllocSize);
	size_t allocSize = IOSurfaceGetAllocSize(surface);
	size_t end = planesEnd(surface);

	// The allocation is the planes' end rounded up to the host page, no more.
	CHECK(alignment >= 4096 && alignment >= page && alignment % page == 0);
	CHECK(allocSize % page == 0);
	CHECK(allocSize >= end && allocSize - end < alignment);
	CHECK(IOSurfaceAlignProperty(kIOSurfaceAllocSize, end) == allocSize);

	// Rows keep their 64-byte alignment; planes start on host pages.
	size_t planes = IOSurfaceGetPlaneCount(surface);
	const uint8_t* base = IOSurfaceGetBaseAddress(surface);
	for (size_t i = 0; i < (planes ? planes : 1); i++)
	{
		size_t offset = planes ? (size_t) ((const uint8_t*) IOSurfaceGetBaseAddressOfPlane(surface, i) - base) : 0;
		size_t bytesPerRow = planes ? IOSurfaceGetBytesPerRowOfPlane(surface, i) : IOSurfaceGetBytesPerRow(surface);
		CHECK(bytesPerRow % 64 == 0 && offset % 64 == 0);
	}
	if (planes == 2)
	{
		// Where the host's pages are larger than 4 KiB the chroma plane starts on
		// the first host page after the luma plane, so that it can be exported
		// on its own; elsewhere on the next 64 bytes.
		size_t luma = IOSurfaceGetBytesPerRowOfPlane(surface, 0) * IOSurfaceGetHeightOfPlane(surface, 0);
		size_t unit = page > 4096 ? page : 64;
		CHECK((size_t) ((const uint8_t*) IOSurfaceGetBaseAddressOfPlane(surface, 1) - base) == (luma + unit - 1) / unit * unit);
	}

	// It exports, and the export is the surface's memory.
	for (size_t i = 0; i < (planes ? planes : 1); i++)
	{
		_IOSurfaceDMABuf buffer;
		if (!getBuffer(surface, i, &buffer))
		{
			printf("FAIL: %s (%zu bytes of %zu) plane %zu has no DMA-BUF\n", name, allocSize, page, i);
			g_failures++;
			return;
		}
		if (i == 0)
			CHECK(buffer.size == exportedSize(surface));
		else
			CHECK(buffer.size % page == 0 && buffer.size <= exportedSize(surface));
	}
	_IOSurfaceDMABuf buffer;
	if (!getBuffer(surface, 0, &buffer))
		return;
	CHECK(IOSurfaceLock(surface, 0, NULL) == kIOReturnSuccess);
	uint8_t* bytes = IOSurfaceGetBaseAddress(surface);
	bytes[0] = 0x5a;
	bytes[end - 1] = 0xa5;
	CHECK(IOSurfaceUnlock(surface, 0, NULL) == kIOReturnSuccess);
	uint8_t* mapping = mmap(NULL, buffer.size, PROT_READ | PROT_WRITE, MAP_SHARED, buffer.fd, 0);
	CHECK(mapping != MAP_FAILED);
	if (mapping != MAP_FAILED)
	{
		CHECK(mapping[0] == 0x5a && mapping[end - 1] == 0xa5);
		munmap(mapping, buffer.size);
	}
	printf("%s: %zu bytes needed, %zu allocated (page %zu): exported\n", name, end, allocSize, page);
}

static void checkPixelBuffer(size_t width, size_t height)
{
	CFMutableDictionaryRef attributes = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(attributes, kCVPixelBufferIOSurfacePropertiesKey, empty);
	CFRelease(empty);
	CVPixelBufferRef buffer = NULL;
	CVReturn result = CVPixelBufferCreate(NULL, width, height, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
		attributes, &buffer);
	CFRelease(attributes);
	CHECK(result == kCVReturnSuccess && buffer != NULL);
	if (buffer == NULL)
		return;
	char name[48];
	snprintf(name, sizeof(name), "CVPixelBuffer 420v %zux%zu", width, height);
	IOSurfaceRef surface = CVPixelBufferGetIOSurface(buffer);
	checkSurface(name, surface);
	CVPixelBufferRelease(buffer);
}

int main(void)
{
	if (access("/Volumes/SystemRoot/dev/udmabuf", R_OK | W_OK) != 0)
	{
		printf("SKIP: the host has no usable /dev/udmabuf\n");
		return 0;
	}

	IOSurfaceRef probe = createBGRA(128, 128);
	_IOSurfaceDMABuf unused;
	if (probe && !getBuffer(probe, 0, &unused))
	{
		CFPropertyListRef value = CFPreferencesCopyAppValue(CFSTR("DMABuf"), CFSTR("org.darlinghq.iosurface"));
		bool off = value != NULL && CFGetTypeID(value) == CFBooleanGetTypeID() && !CFBooleanGetValue(value);
		if (value)
			CFRelease(value);
		if (off)
		{
			printf("SKIP: DMA-BUF export is off in the org.darlinghq.iosurface defaults\n");
			return 0;
		}
	}
	if (probe)
		CFRelease(probe);

	// Video frames. 1280x720 is 84.4 pages of 16 KiB and 3840x2160 is 759.4.
	IOSurfaceRef frame = createBiPlanar(1920, 1080);
	checkSurface("420v 1920x1080", frame);
	if (frame)
		CFRelease(frame);
	frame = createBiPlanar(3840, 2160);
	checkSurface("420v 3840x2160", frame);
	if (frame)
		CFRelease(frame);
	// The same through CoreVideo, which lays out the planes itself.
	checkPixelBuffer(1920, 1080);
	checkPixelBuffer(3840, 2160);
	frame = createBiPlanar(1280, 720);
	checkSurface("420v 1280x720", frame);
	if (frame)
		CFRelease(frame);
	// Small surfaces: 8,192 and 4,096 bytes, and one row of 64.
	IOSurfaceRef small = createBGRA(64, 32);
	checkSurface("BGRA 64x32", small);
	if (small)
		CFRelease(small);
	small = createBGRA(32, 32);
	checkSurface("BGRA 32x32", small);
	if (small)
		CFRelease(small);
	small = createBGRA(1, 1);
	checkSurface("BGRA 1x1", small);
	if (small)
		CFRelease(small);

	// Sizes either side of page boundaries (rows of 64 bytes, so 16 pixels).
	size_t page = (size_t) getpagesize();
	for (int rows = 1; rows <= 3 * (int) (page / 64) + 3; rows += (int) (page / 64) / 2 + 1)
	{
		char name[32];
		snprintf(name, sizeof(name), "BGRA 16x%d", rows);
		IOSurfaceRef surface = createBGRA(16, rows);
		checkSurface(name, surface);
		if (surface)
			CFRelease(surface);
	}

	// Negative control: over the kernel's limit there is no export, so the
	// checks above are able to fail.
	long limit = udmabufLimitMiB();
	IOSurfaceRef big = createBGRA(7680, 4320);
	CHECK(big != NULL);
	if (big)
	{
		size_t size = IOSurfaceGetAllocSize(big);
		if (limit < 0 || (uint64_t) limit * 1024 * 1024 >= size)
			printf("SKIP: no udmabuf size limit below %zu MiB to test the control\n", size >> 20);
		else
		{
			_IOSurfaceDMABuf buffer;
			CHECK(!getBuffer(big, 0, &buffer));
		}
		CFRelease(big);
	}

	printf("%s\n", g_failures ? "FAILED" : "ALL PASSED");
	return g_failures != 0;
}
