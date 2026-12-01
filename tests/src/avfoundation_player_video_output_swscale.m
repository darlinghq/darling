// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework IOSurface -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVPlayerItemVideoOutput converts a decoded 32BGRA frame to the bi-planar 4:2:0 formats with libswscale
// (the host's, when it has one). This test holds that conversion to what the per-pixel loop it replaced
// gave, which is kept below as the reference:
//   - every sample is within 2 levels of the loop's, for ITU-R BT.601, BT.709, BT.2020 and SMPTE 240M, in the
//     video and the full range, at sizes that are odd, small, the 1080p of the timing and 1921x1081 (the last
//     rows and columns of the picture are not libswscale's, and a width or height that is odd has chroma
//     blocks of fewer pixels). The two differ by at most 1 level where this was measured (the test allows 2),
//     because libswscale rounds in fixed point with 15 fractional bits at each of its stages and the loop
//     in floating point;
//   - the buffer is IOSurface-backed and keeps the format asked for;
//   - several threads converting at once through one output give what one thread gives;
//   - on a 1080p frame the conversion is faster than the loop, by 3 times when this test is built without optimisation and
//     by 1.25 times when it is optimised (the median of 7 runs of each; skipped with a note when the machine is loaded,
//     because then the runs are not comparable).
#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>
#import <IOSurface/IOSurface.h>
#include <dispatch/dispatch.h>
#include <math.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

@interface AVPlayerItemVideoOutput (Test)
- (CVPixelBufferRef)_copyOutputBufferForFrame:(CVPixelBufferRef)frame serial:(uint64_t)serial;
@end

#define kJobs 4

typedef struct { CFStringRef *matrix; double kr, kb; const char *name; } Matrix;

static const Matrix kMatrices[] = {
	{ (CFStringRef *)&kCVImageBufferYCbCrMatrix_ITU_R_601_4, 0.299, 0.114, "BT.601" },
	{ (CFStringRef *)&kCVImageBufferYCbCrMatrix_ITU_R_709_2, 0.2126, 0.0722, "BT.709" },
	{ (CFStringRef *)&kCVImageBufferYCbCrMatrix_ITU_R_2020, 0.2627, 0.0593, "BT.2020" },
	{ (CFStringRef *)&kCVImageBufferYCbCrMatrix_SMPTE_240M_1995, 0.212, 0.087, "SMPTE 240M" },
};

static int clampByte(double v) { return v < 0 ? 0 : (v > 255 ? 255 : (int)(v + 0.5)); }

// The loop libswscale replaced, unchanged: the planes of a picture computed from 32BGRA pixels, a chroma sample
// being the average of the 2x2 block it covers (fewer pixels at the right and bottom edge).
static void referenceConvert(const uint8_t *source, size_t sourceStride, size_t width, size_t height,
                             uint8_t *luma, size_t lumaStride, uint8_t *chroma, size_t chromaStride,
                             double kr, double kb, BOOL full)
{
	double kg = 1 - kr - kb;
	double lumaScale = full ? 255 : 219, lumaOffset = full ? 0 : 16, chromaScale = full ? 255 : 224;
	for (size_t y = 0; y < height; y++) {
		const uint8_t *row = source + y * sourceStride;
		for (size_t x = 0; x < width; x++) {
			double l = (kr * row[4 * x + 2] + kg * row[4 * x + 1] + kb * row[4 * x]) / 255;
			luma[y * lumaStride + x] = clampByte(lumaOffset + lumaScale * l);
		}
	}
	for (size_t y = 0; y < height; y += 2) {
		for (size_t x = 0; x < width; x += 2) {
			int count = 0;
			double r = 0, g = 0, b = 0;
			for (size_t dy = 0; dy < 2 && y + dy < height; dy++)
				for (size_t dx = 0; dx < 2 && x + dx < width; dx++) {
					const uint8_t *p = source + (y + dy) * sourceStride + 4 * (x + dx);
					b += p[0]; g += p[1]; r += p[2];
					count++;
				}
			r /= 255.0 * count; g /= 255.0 * count; b /= 255.0 * count;
			double l = kr * r + kg * g + kb * b;
			uint8_t *c = chroma + (y / 2) * chromaStride + x;
			c[0] = clampByte(128 + chromaScale * (b - l) / (2 * (1 - kb)));
			c[1] = clampByte(128 + chromaScale * (r - l) / (2 * (1 - kr)));
		}
	}
}

// A picture with a different value in every sample and smooth runs between, as video has: the chroma of the
// two neighbouring pixels of a block must be told apart, so the pattern changes from pixel to pixel too.
static CVPixelBufferRef makeSource(size_t w, size_t h, CFStringRef matrix)
{
	CVPixelBufferRef pb = NULL;
	CVPixelBufferCreate(NULL, w, h, kCVPixelFormatType_32BGRA, NULL, &pb);
	CVPixelBufferLockBaseAddress(pb, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(pb);
	size_t stride = CVPixelBufferGetBytesPerRow(pb);
	for (size_t y = 0; y < h; y++)
		for (size_t x = 0; x < w; x++) {
			uint8_t *p = base + y * stride + 4 * x;
			p[0] = (x * 53 + y * 17) & 255; p[1] = (x * 29 + y * 71 + 40) & 255; p[2] = (x * 97 + y * 13 + 90) & 255; p[3] = 255;
		}
	CVPixelBufferUnlockBaseAddress(pb, 0);
	if (matrix)
		CVBufferSetAttachment(pb, kCVImageBufferYCbCrMatrixKey, matrix, kCVAttachmentMode_ShouldPropagate);
	return pb;
}

static AVPlayerItemVideoOutput *outputFor(OSType format)
{
	return [[[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(format) }] autorelease];
}

// The largest difference between the samples of a converted buffer and the reference's, over all planes.
static int maxDifference(CVPixelBufferRef out, CVPixelBufferRef src, const Matrix *m, BOOL full)
{
	size_t w = CVPixelBufferGetWidth(src), h = CVPixelBufferGetHeight(src);
	size_t cw = (w + 1) / 2 * 2, ch = (h + 1) / 2;
	uint8_t *refLuma = calloc(w, h), *refChroma = calloc(cw, ch);
	CVPixelBufferLockBaseAddress(src, kCVPixelBufferLock_ReadOnly);
	CVPixelBufferLockBaseAddress(out, kCVPixelBufferLock_ReadOnly);
	referenceConvert(CVPixelBufferGetBaseAddress(src), CVPixelBufferGetBytesPerRow(src), w, h, refLuma, w, refChroma, cw, m->kr, m->kb, full);
	const uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(out, 0), *chroma = CVPixelBufferGetBaseAddressOfPlane(out, 1);
	size_t ls = CVPixelBufferGetBytesPerRowOfPlane(out, 0), cs = CVPixelBufferGetBytesPerRowOfPlane(out, 1);
	int worst = 0;
	for (size_t y = 0; y < h; y++)
		for (size_t x = 0; x < w; x++)
			worst = MAX(worst, abs((int)luma[y * ls + x] - (int)refLuma[y * w + x]));
	for (size_t y = 0; y < ch; y++)
		for (size_t x = 0; x < cw; x++)
			worst = MAX(worst, abs((int)chroma[y * cs + x] - (int)refChroma[y * cw + x]));
	CVPixelBufferUnlockBaseAddress(out, kCVPixelBufferLock_ReadOnly);
	CVPixelBufferUnlockBaseAddress(src, kCVPixelBufferLock_ReadOnly);
	free(refLuma);
	free(refChroma);
	return worst;
}

static void testAccuracy(void)
{
	static const size_t sizes[][2] = { { 7, 5 }, { 2, 2 }, { 10, 6 }, { 33, 19 }, { 64, 48 }, { 1920, 1080 }, { 1921, 1081 } };
	OSType formats[] = { kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange };
	int overall = 0;
	for (size_t z = 0; z < sizeof sizes / sizeof sizes[0]; z++)
		for (size_t k = 0; k < sizeof kMatrices / sizeof kMatrices[0]; k++)
			for (int f = 0; f < 2; f++) {
				size_t w = sizes[z][0], h = sizes[z][1];
				CVPixelBufferRef src = makeSource(w, h, *kMatrices[k].matrix);
				CVPixelBufferRef out = [outputFor(formats[f]) _copyOutputBufferForFrame:src serial:1];
				CHECK(out != NULL);
				if (!out) {
					CVPixelBufferRelease(src);
					continue;
				}
				CHECK(CVPixelBufferGetPixelFormatType(out) == formats[f]);
				CHECK(CVPixelBufferGetIOSurface(out) != NULL);
				CHECK(CVPixelBufferGetWidthOfPlane(out, 1) == (w + 1) / 2 && CVPixelBufferGetHeightOfPlane(out, 1) == (h + 1) / 2);
				int worst = maxDifference(out, src, &kMatrices[k], f == 1);
				overall = MAX(overall, worst);
				if (worst > 2)
					printf("FAIL %zux%zu %s %s: a sample is %d levels off the loop's\n", w, h, kMatrices[k].name, f ? "full" : "video", worst);
				CHECK(worst <= 2);
				CVPixelBufferRelease(out);
				CVPixelBufferRelease(src);
			}
	printf("largest difference to the reference loop: %d levels\n", overall);
}

// Four threads, each with its own sizes and matrices, converting through one output at the same time: every result
// is what the same conversion gives when it runs alone.
static void testConcurrent(void)
{
	AVPlayerItemVideoOutput *output = outputFor(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	static const size_t sizes[kJobs][2] = { { 64, 48 }, { 33, 19 }, { 320, 240 }, { 64, 48 } };
	static CVPixelBufferRef sources[kJobs], expected[kJobs];
	for (int j = 0; j < kJobs; j++) {
		sources[j] = makeSource(sizes[j][0], sizes[j][1], *kMatrices[j].matrix);
		expected[j] = [output _copyOutputBufferForFrame:sources[j] serial:100 + j];
	}
	__block int mismatches = 0;
	dispatch_apply(kJobs * 8, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^(size_t i) {
		int j = i % kJobs;
		for (int round = 0; round < 10; round++) {
			CVPixelBufferRef out = [output _copyOutputBufferForFrame:sources[j] serial:1000 + i];
			BOOL same = out != NULL;
			if (out) {
				CVPixelBufferLockBaseAddress(out, kCVPixelBufferLock_ReadOnly);
				CVPixelBufferLockBaseAddress(expected[j], kCVPixelBufferLock_ReadOnly);
				for (int p = 0; p < 2 && same; p++) {
					size_t rows = CVPixelBufferGetHeightOfPlane(out, p), bytes = CVPixelBufferGetWidthOfPlane(out, p) * (p ? 2 : 1);
					for (size_t y = 0; y < rows && same; y++)
						same = memcmp((uint8_t *)CVPixelBufferGetBaseAddressOfPlane(out, p) + y * CVPixelBufferGetBytesPerRowOfPlane(out, p),
						              (uint8_t *)CVPixelBufferGetBaseAddressOfPlane(expected[j], p) + y * CVPixelBufferGetBytesPerRowOfPlane(expected[j], p), bytes) == 0;
				}
				CVPixelBufferUnlockBaseAddress(expected[j], kCVPixelBufferLock_ReadOnly);
				CVPixelBufferUnlockBaseAddress(out, kCVPixelBufferLock_ReadOnly);
				CVPixelBufferRelease(out);
			}
			if (!same)
				__sync_fetch_and_add(&mismatches, 1);
		}
	});
	CHECK(mismatches == 0);
	for (int j = 0; j < kJobs; j++) {
		CVPixelBufferRelease(sources[j]);
		if (expected[j])
			CVPixelBufferRelease(expected[j]);
	}
}

static double nowMs(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int compareDoubles(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static double median(double *v, int n) { qsort(v, n, sizeof *v, compareDoubles); return v[n / 2]; }

// The loop is compiled with this test: unoptimised it is slow (3x or more behind libswscale on 1080p), optimised it is only
// about 1.6x behind, because libswscale's BGRA to NV12 conversion takes about 2 ms there and buffer creation another one.
#ifdef __OPTIMIZE__
#define kSpeedup 1.25
#else
#define kSpeedup 3
#endif

// Whether the host has libswscale. The frameworks reach it through this wrapper library, whose availability function
// says whether the host library could be loaded. Without it they convert with the loop, and the speed check would
// compare the loop with itself.
static int swscaleAvailable(void)
{
	void *wrapper = dlopen("/usr/lib/native/libswscale.dylib", RTLD_LAZY);
	int (*available)(void) = wrapper ? (int (*)(void))dlsym(wrapper, "darling_swscale_available") : NULL;
	return available && available();
}

static void testSpeed(void)
{
	if (!swscaleAvailable()) {
		printf("SKIP: the host has no libswscale, so the speed of its conversion cannot be checked\n");
		return;
	}
	double load[1];
	long cpus = sysconf(_SC_NPROCESSORS_ONLN);
	if (getloadavg(load, 1) == 1 && load[0] > 0.75 * cpus) {
		printf("SKIP: the machine is loaded (load average %.1f on %ld cores), the timings would not be comparable\n", load[0], cpus);
		return;
	}
	enum { kRuns = 7, w = 1920, h = 1080 };
	CVPixelBufferRef src = makeSource(w, h, kCVImageBufferYCbCrMatrix_ITU_R_709_2);
	AVPlayerItemVideoOutput *output = outputFor(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	uint8_t *luma = malloc(w * h), *chroma = malloc(w * h / 2);
	double fast[kRuns], slow[kRuns];
	CVPixelBufferRelease([output _copyOutputBufferForFrame:src serial:1]); // the first conversion makes libswscale's tables
	CVPixelBufferLockBaseAddress(src, kCVPixelBufferLock_ReadOnly);
	for (int i = 0; i < kRuns; i++) {
		double t0 = nowMs();
		CVPixelBufferRef out = [output _copyOutputBufferForFrame:src serial:2 + i];
		fast[i] = nowMs() - t0;
		CVPixelBufferRelease(out);
		t0 = nowMs();
		referenceConvert(CVPixelBufferGetBaseAddress(src), CVPixelBufferGetBytesPerRow(src), w, h, luma, w, chroma, w, 0.2126, 0.0722, NO);
		slow[i] = nowMs() - t0;
	}
	CVPixelBufferUnlockBaseAddress(src, kCVPixelBufferLock_ReadOnly);
	double fastMs = median(fast, kRuns), slowMs = median(slow, kRuns);
	printf("1080p conversion, median of %d: %.2f ms with libswscale (buffer creation included), %.2f ms with the loop (%.1fx)\n",
	       kRuns, fastMs, slowMs, slowMs / fastMs);
	CHECK(fastMs * kSpeedup <= slowMs);
	free(luma);
	free(chroma);
	CVPixelBufferRelease(src);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		testAccuracy();
		testConcurrent();
		testSpeed();
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
