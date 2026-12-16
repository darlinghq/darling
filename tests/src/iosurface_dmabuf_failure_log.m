// Copyright (C) 2026 Lubos Dolezel
//
// Darling reports why a GPU API got no DMA-BUF of an IOSurface plane, and why
// CVMetalTextureCacheCreateTextureFromImage returned kCVReturnError, in the
// program's output (NSLog), because neither the error code nor the Metal
// texture says. A failure that repeats for every video frame is reported
// once for each distinct reason (not once per surface), with the plane's
// size, format, row stride and offset, the surface's allocation size and what
// stopped the export.
//
// The test redirects its standard error to a file and checks:
//  - a surface that exports (and a texture made from it) logs nothing;
//  - a surface the kernel's udmabuf size limit refuses (8192x2304 BGRA, 72 MiB
//    against the usual 64 MiB), and one whose allocation is not a multiple of
//    the host page size, are each reported once however many surfaces and
//    textures repeat them, with the numbers a person needs;
//  - a Metal texture request that Metal refuses is reported by
//    CVMetalTextureCacheCreateTextureFromImage with the same reason, once;
//  - none of this changes what the calls return (the refused export still
//    gives a texture, a copy of the surface; the refused request still gives
//    kCVReturnError and sets the output to NULL, as macOS 26.1 does).
// Where the host cannot export any surface, the first check becomes: the
// failure is reported once for all surfaces. Prints SKIP for the parts that need a Metal device or a
// failure the host does not have (a larger udmabuf limit, a 4 KiB page size).
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <CoreVideo/CoreVideo.h>
#import <IOSurface/IOSurface.h>
#import <IOSurface/IOSurfacePriv.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static char g_logPath[] = "/tmp/iosurface_dmabuf_failure_log.XXXXXX";
static off_t g_logMark;

// The standard error output since the last mark, as a NUL-terminated string.
static char *newOutput(void)
{
	fsync(2);
	off_t end = lseek(2, 0, SEEK_END);
	size_t size = (size_t)(end - g_logMark);
	char *text = calloc(size + 1, 1);
	ssize_t got = pread(2, text, size, g_logMark);
	if (got < 0)
		got = 0;
	text[got] = 0;
	return text;
}

static void markOutput(void)
{
	g_logMark = lseek(2, 0, SEEK_END);
}

static int occurrences(const char *text, const char *needle)
{
	int n = 0;
	for (const char *p = text; (p = strstr(p, needle)) != NULL; p += strlen(needle))
		n++;
	return n;
}

static CVPixelBufferRef makeBuffer(size_t w, size_t h)
{
	NSDictionary *attrs = @{ (id)kCVPixelBufferIOSurfacePropertiesKey: @{} };
	CVPixelBufferRef pb = NULL;
	if (CVPixelBufferCreate(NULL, w, h, kCVPixelFormatType_32BGRA, (CFDictionaryRef)attrs, &pb) != kCVReturnSuccess)
		return NULL;
	return pb;
}

static bool exports(IOSurfaceRef surface)
{
	_IOSurfaceDMABuf buffer = { .version = _IOSURFACE_DMABUF_VERSION };
	return _IOSurfaceGetDMABuf(surface, 0, &buffer);
}

// Makes a texture of the buffer, the way a video app does for each frame.
static CVReturn makeTexture(CVMetalTextureCacheRef cache, CVPixelBufferRef pb, MTLPixelFormat format, CVMetalTextureRef *out)
{
	return CVMetalTextureCacheCreateTextureFromImage(NULL, cache, pb, NULL, format,
		CVPixelBufferGetWidth(pb), CVPixelBufferGetHeight(pb), 0, out);
}

int main(void)
{
	@autoreleasepool {
		int fd = mkstemp(g_logPath);
		CHECK(fd >= 0);
		unlink(g_logPath);
		dup2(fd, 2);
		close(fd);

		id<MTLDevice> device = MTLCreateSystemDefaultDevice();
		CVMetalTextureCacheRef cache = NULL;
		if (device == nil) {
			printf("SKIP: no Metal device\n");
		} else {
			CHECK(CVMetalTextureCacheCreate(NULL, NULL, device, NULL, &cache) == kCVReturnSuccess && cache != NULL);
		}

		// A surface the host exports: 256x256 BGRA is 256 KiB, a multiple of the
		// page size of every host, and far below the udmabuf limit.
		CVPixelBufferRef normal = makeBuffer(256, 256);
		CHECK(normal != NULL);
		IOSurfaceRef normalSurface = CVPixelBufferGetIOSurface(normal);
		CHECK(normalSurface != NULL);

		markOutput();
		bool hostExports = exports(normalSurface);
		if (hostExports) {
			char *text = newOutput();
			CHECK(strstr(text, "IOSurface:") == NULL);
			free(text);
			if (cache) {
				markOutput();
				for (int i = 0; i < 3; i++) {
					CVMetalTextureRef texture = NULL;
					CHECK(makeTexture(cache, normal, MTLPixelFormatBGRA8Unorm, &texture) == kCVReturnSuccess);
					if (texture)
						CFRelease(texture);
				}
				text = newOutput();
				CHECK(strstr(text, "IOSurface:") == NULL);
				CHECK(strstr(text, "-6660") == NULL);
				free(text);
			}
		} else {
			// No export on this host: the failure is reported once, for all surfaces.
			char *text = newOutput();
			CHECK(occurrences(text, "IOSurface: no DMA-BUF for a GPU API") == 1);
			CHECK(strstr(text, "plane 0 of 1 is 256x256") != NULL);
			CHECK(strstr(text, "DMA-BUF: ") != NULL);
			free(text);
			markOutput();
			CVPixelBufferRef other = makeBuffer(256, 256);
			CHECK(!exports(CVPixelBufferGetIOSurface(other)));
			CVPixelBufferRelease(other);
			text = newOutput();
			CHECK(occurrences(text, "IOSurface: no DMA-BUF for a GPU API") == 0);
			free(text);
			printf("SKIP: this host exports no DMA-BUFs; the size and alignment reports are not tested\n");
		}

		if (hostExports) {
			// A surface over the udmabuf size limit: 8192x2304 BGRA is 72 MiB, a multiple of
			// every page size, and the limit is 64 MiB unless the host raised it.
			CVPixelBufferRef big[3] = { makeBuffer(8192, 2304), makeBuffer(8192, 2304), makeBuffer(8192, 2304) };
			CHECK(big[0] && big[1] && big[2]);
			markOutput();
			if (exports(CVPixelBufferGetIOSurface(big[0]))) {
				printf("SKIP: the udmabuf size limit of this host holds a 72 MiB surface\n");
			} else {
				for (int i = 1; i < 3; i++)
					CHECK(!exports(CVPixelBufferGetIOSurface(big[i])));
				char *text = newOutput();
				CHECK(occurrences(text, "IOSurface: no DMA-BUF for a GPU API") == 1);
				CHECK(strstr(text, "plane 0 of 1 is 8192x2304") != NULL);
				CHECK(strstr(text, "format 'BGRA'") != NULL);
				CHECK(strstr(text, "bytesPerRow 32768") != NULL);
				CHECK(strstr(text, "planeOffset 0") != NULL);
				CHECK(strstr(text, "allocSize 75497472") != NULL);
				CHECK(strstr(text, "export failed at udmabuf create: errno 22 (EINVAL)") != NULL);
				CHECK(strstr(text, "size_limit_mb") != NULL);
				free(text);

				if (cache) {
					// The refused export is not an error: the texture is a copy.
					markOutput();
					for (int i = 0; i < 3; i++) {
						CVMetalTextureRef texture = NULL;
						CHECK(makeTexture(cache, big[i], MTLPixelFormatBGRA8Unorm, &texture) == kCVReturnSuccess);
						CHECK(texture != NULL);
						if (texture)
							CFRelease(texture);
					}
					text = newOutput();
					CHECK(occurrences(text, "IOSurface: no DMA-BUF for a GPU API") == 0);
					CHECK(strstr(text, "-6660") == NULL);
					free(text);
				}
			}
			for (int i = 0; i < 3; i++)
				CVPixelBufferRelease(big[i]);

			// An allocation that is not a multiple of the page size cannot be exported.
			size_t pageSize = (size_t)getpagesize();
			if (pageSize <= 4096) {
				printf("SKIP: the page size is 4096, every allocation is a multiple of it\n");
			} else {
				// 64x48 BGRA is 12 KiB: aligned to 4096 only.
				CVPixelBufferRef small[2] = { makeBuffer(64, 48), makeBuffer(64, 48) };
				CHECK(small[0] && small[1]);
				if (IOSurfaceGetAllocSize(CVPixelBufferGetIOSurface(small[0])) % pageSize == 0) {
					// Darling rounds an allocation up to the host page size (#2829): such a surface
					// exports, so there is no unaligned surface to refuse.
					printf("SKIP: allocations are rounded to the host page size, every surface is aligned\n");
					for (int i = 0; i < 2; i++)
						CVPixelBufferRelease(small[i]);
				} else {
					markOutput();
					CHECK(!exports(CVPixelBufferGetIOSurface(small[0])));
					CHECK(!exports(CVPixelBufferGetIOSurface(small[1])));
					char *text = newOutput();
					CHECK(occurrences(text, "IOSurface: no DMA-BUF for a GPU API") == 1);
					CHECK(strstr(text, "plane 0 of 1 is 64x48") != NULL);
					CHECK(strstr(text, "allocSize 12288") != NULL);
					CHECK(strstr(text, "export skipped: dataOffset") != NULL);
					CHECK(strstr(text, "multiples of the page size") != NULL);
					free(text);
					for (int i = 0; i < 2; i++)
						CVPixelBufferRelease(small[i]);
				}
			}
		}

		if (cache) {
			// A request Metal refuses (one byte per pixel from a four-byte format):
			// kCVReturnError, the output NULL, and the reason in the output.
			markOutput();
			CVReturn results[3];
			CVMetalTextureRef marker = (CVMetalTextureRef)(uintptr_t)1;
			for (int i = 0; i < 3; i++) {
				CVMetalTextureRef texture = marker;
				results[i] = makeTexture(cache, normal, MTLPixelFormatR8Unorm, &texture);
				CHECK(results[i] == kCVReturnSuccess ? texture != NULL && texture != marker : texture == NULL);
			}
			char *text = newOutput();
			if (results[0] == kCVReturnError) {
				CHECK(results[1] == kCVReturnError && results[2] == kCVReturnError);
				CHECK(occurrences(text, "CVMetalTextureCacheCreateTextureFromImage returned kCVReturnError (-6660)") == 1);
				CHECK(strstr(text, "the Metal device made no texture of MTLPixelFormat 10, 256x256") != NULL);
				CHECK(strstr(text, "plane 0 of 1 is 256x256") != NULL);
				CHECK(strstr(text, "format 'BGRA'") != NULL);
				CHECK(strstr(text, "DMA-BUF: ") != NULL);

				// A report that keeps coming is repeated after ten seconds, with the number
				// held back.
				sleep(11);
				markOutput();
				CVMetalTextureRef texture = NULL;
				CHECK(makeTexture(cache, normal, MTLPixelFormatR8Unorm, &texture) == kCVReturnError);
				free(text);
				text = newOutput();
				CHECK(occurrences(text, "CVMetalTextureCacheCreateTextureFromImage returned kCVReturnError (-6660)") == 1);
				CHECK(strstr(text, "(2 similar reports held back since the last one)") != NULL);
			} else {
				printf("SKIP: this Metal makes a texture of a four-byte plane with one byte per pixel\n");
			}
			free(text);
			CFRelease(cache);
		}

		CVPixelBufferRelease(normal);
		printf(g_failures ? "FAIL\n" : "PASS\n");
	}
	return g_failures ? 1 : 0;
}
