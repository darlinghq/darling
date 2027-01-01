// Copyright (C) 2026 Lubos Dolezel
//
// IOSurface exports the memory of a surface as a DMA-BUF (_IOSurfaceGetDMABuf)
// on a host that has /dev/udmabuf. The export seals the surface's memory file
// with fcntl(F_ADD_SEALS), creates the buffer with ioctl(UDMABUF_CREATE) and
// brackets CPU access with ioctl(DMA_BUF_IOCTL_SYNC), all in the host's C
// library. Those host functions take their last argument as a C variadic
// argument: a call from arm64 macOS code passes it on the stack, where the
// Linux function does not look (it reads a register), so on arm64 every
// export failed with EINVAL and no surface ever got a DMA-BUF.
//
// The test creates a 1280x720 BGRA surface and a 1280x720 two-plane 4:2:0
// surface (the shapes of video frames) and checks, for every plane, that:
//  - the surface exports a DMA-BUF whose size, plane offset and row stride are
//    the surface's own, and that the descriptor is a valid file descriptor of
//    that size;
//  - the DMA-BUF is the surface's memory: a pattern the CPU writes under a lock
//    is what a mapping of the descriptor holds, and the other way round;
//  - asking again returns the same descriptor (it belongs to the surface) and
//    a dup() of it is a valid descriptor of the same buffer.
// (The 4:2:0 surface is 84.4 pages of 16 KiB: it exports because the allocation
// is aligned to the host page, see iosurface_dmabuf_alignment.)
// Negative controls: a plane that does not exist, a descriptor of another
// version and a missing output give no DMA-BUF, and a surface larger than the
// kernel's udmabuf limit (an 8K BGRA surface against the usual 64 MiB) gives
// none without breaking the surface: it keeps its memory, readable and
// writable, and asking again gives the same answer.
//
// Prints SKIP, and passes, where the host cannot export surfaces at all (no
// writable /dev/udmabuf, or DMA-BUF export is off in the org.darlinghq.iosurface
// defaults).
#include <CoreFoundation/CoreFoundation.h>
#include <IOSurface/IOSurface.h>
#include <IOSurface/IOSurfacePriv.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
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

static uint8_t patternByte(uint32_t salt, size_t index)
{
	return (uint8_t) (salt * 37 + index * 7 + (index >> 8) * 13 + 1);
}

// The kernel's udmabuf size limit in MiB as the host reports it, or -1.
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

static void checkPlane(IOSurfaceRef surface, size_t plane, uint32_t salt)
{
	_IOSurfaceDMABuf buffer;
	if (!getBuffer(surface, plane, &buffer))
	{
		printf("FAIL: plane %zu has no DMA-BUF\n", plane);
		g_failures++;
		return;
	}
	CHECK(buffer.fd >= 0);

	const uint8_t* base = IOSurfaceGetBaseAddress(surface);
	const uint8_t* planeBase = IOSurfaceGetBaseAddressOfPlane(surface, plane);
	size_t rows = IOSurfaceGetHeightOfPlane(surface, plane);
	size_t bytesPerRow = IOSurfaceGetBytesPerRowOfPlane(surface, plane);
	CHECK(buffer.bytesPerRow == bytesPerRow);
	// A plane after the first has a buffer of its own, imported at offset 0
	// (some GL drivers ignore a non-zero plane offset), covering whole pages of
	// the plane; the first plane's buffer holds the whole surface.
	size_t page = (size_t) getpagesize();
	size_t planeOffset = (size_t) (planeBase - base);
	bool own = plane > 0 && planeOffset % page == 0;
	if (own)
	{
		CHECK(buffer.offset == 0);
		// The plane's rows and three more, up to a page, as far as the
		// surface's memory reaches.
		size_t expected = ((uint64_t) bytesPerRow * (rows + 3) + page - 1) / page * page;
		if (expected > exportedSize(surface) - planeOffset)
			expected = exportedSize(surface) - planeOffset;
		CHECK(buffer.size == expected);
	}
	else
	{
		CHECK(buffer.offset == planeOffset);
		CHECK(buffer.size == exportedSize(surface));
		CHECK(buffer.size >= buffer.offset + (uint64_t) bytesPerRow * rows);
	}

	// The descriptor is a valid file of the buffer's size.
	struct stat st;
	CHECK(fstat(buffer.fd, &st) == 0);
	CHECK((uint64_t) st.st_size == buffer.size);
	CHECK(fcntl(buffer.fd, F_GETFD) >= 0);

	// It belongs to the surface: asking again gives the same descriptor.
	_IOSurfaceDMABuf again;
	CHECK(getBuffer(surface, plane, &again) && again.fd == buffer.fd);

	// It is the surface's memory. CPU writes under a lock show in a mapping of
	// the descriptor ...
	size_t planeSize = bytesPerRow * rows;
	CHECK(IOSurfaceLock(surface, 0, NULL) == kIOReturnSuccess);
	uint8_t* writable = IOSurfaceGetBaseAddressOfPlane(surface, plane);
	for (size_t i = 0; i < planeSize; i++)
		writable[i] = patternByte(salt, i);
	CHECK(IOSurfaceUnlock(surface, 0, NULL) == kIOReturnSuccess);

	uint8_t* mapping = mmap(NULL, buffer.size, PROT_READ | PROT_WRITE, MAP_SHARED, buffer.fd, 0);
	CHECK(mapping != MAP_FAILED);
	if (mapping != MAP_FAILED)
	{
		bool same = true;
		for (size_t i = 0; i < planeSize && same; i++)
			same = mapping[buffer.offset + i] == patternByte(salt, i);
		CHECK(same);

		// ... and writes made through the descriptor show in the surface.
		for (size_t i = 0; i < planeSize; i += 4096)
			mapping[buffer.offset + i] = (uint8_t) (patternByte(salt, i) ^ 0xff);
		CHECK(IOSurfaceLock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
		bool visible = true;
		for (size_t i = 0; i < planeSize && visible; i += 4096)
			visible = writable[i] == (uint8_t) (patternByte(salt, i) ^ 0xff);
		CHECK(IOSurfaceUnlock(surface, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
		CHECK(visible);
		munmap(mapping, buffer.size);
	}

	// A dup() is a descriptor of the same buffer, for a caller that keeps it.
	int kept = dup(buffer.fd);
	CHECK(kept >= 0 && kept != buffer.fd);
	if (kept >= 0)
	{
		struct stat keptStat;
		CHECK(fstat(kept, &keptStat) == 0 && (uint64_t) keptStat.st_size == buffer.size);
		close(kept);
	}
}

static void checkSurface(const char* name, IOSurfaceRef surface, size_t planes)
{
	printf("%s: %zu plane(s)\n", name, planes);
	CHECK(surface != NULL);
	if (!surface)
		return;
	CHECK(IOSurfaceGetPlaneCount(surface) == (planes == 1 ? 0 : planes));
	for (size_t plane = 0; plane < planes; plane++)
		checkPlane(surface, plane, (uint32_t) plane + 1);

	// Negative controls.
	_IOSurfaceDMABuf buffer;
	CHECK(!getBuffer(surface, planes, &buffer));
	memset(&buffer, 0, sizeof(buffer));
	buffer.version = _IOSURFACE_DMABUF_VERSION + 1;
	CHECK(!_IOSurfaceGetDMABuf(surface, 0, &buffer));
	CHECK(!_IOSurfaceGetDMABuf(surface, 0, NULL));
}

static void checkSurfaceTooLarge(void)
{
	// 7680x4320 BGRA is about 127 MiB.
	long limit = udmabufLimitMiB();
	IOSurfaceRef big = createBGRA(7680, 4320);
	CHECK(big != NULL);
	if (!big)
		return;
	size_t size = IOSurfaceGetAllocSize(big);
	if (limit < 0 || (size_t) limit * 1024 * 1024 >= size)
	{
		printf("SKIP: no udmabuf size limit below %zu MiB to test\n", size >> 20);
		CFRelease(big);
		return;
	}

	_IOSurfaceDMABuf buffer;
	CHECK(!getBuffer(big, 0, &buffer));
	// The refusal is remembered: the same answer, and no descriptor handed out.
	CHECK(!getBuffer(big, 0, &buffer));
	CHECK(buffer.fd == -1);

	// The surface still works on its own memory.
	CHECK(IOSurfaceLock(big, 0, NULL) == kIOReturnSuccess);
	uint8_t* bytes = IOSurfaceGetBaseAddress(big);
	bytes[0] = 0x5a;
	bytes[size - 1] = 0xa5;
	CHECK(IOSurfaceUnlock(big, 0, NULL) == kIOReturnSuccess);
	CHECK(IOSurfaceLock(big, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
	CHECK(bytes[0] == 0x5a && bytes[size - 1] == 0xa5);
	CHECK(IOSurfaceUnlock(big, kIOSurfaceLockReadOnly, NULL) == kIOReturnSuccess);
	CFRelease(big);
}

int main(void)
{
	// Without a writable /dev/udmabuf on the host no surface can be exported.
	if (access("/Volumes/SystemRoot/dev/udmabuf", R_OK | W_OK) != 0)
	{
		printf("SKIP: the host has no usable /dev/udmabuf\n");
		return 0;
	}

	IOSurfaceRef bgra = createBGRA(1280, 720);
	_IOSurfaceDMABuf probe;
	if (bgra && !getBuffer(bgra, 0, &probe))
	{
		// Turned off in the defaults is a skip; anything else is a broken export.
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

	checkSurface("BGRA 1280x720", bgra, 1);
	if (bgra)
		CFRelease(bgra);
	IOSurfaceRef nv12 = createBiPlanar(1280, 720);
	checkSurface("420v 1280x720", nv12, 2);
	if (nv12)
	{
		// The luma buffer holds the whole surface; the chroma plane has a
		// buffer of its own, imported at offset 0.
		_IOSurfaceDMABuf luma, chroma;
		CHECK(getBuffer(nv12, 0, &luma) && getBuffer(nv12, 1, &chroma));
		CHECK(luma.fd != chroma.fd && luma.offset == 0 && chroma.offset == 0 && chroma.size < luma.size);
		CFRelease(nv12);
	}
	checkSurfaceTooLarge();

	printf("%s\n", g_failures ? "FAILED" : "ALL PASSED");
	return g_failures != 0;
}
