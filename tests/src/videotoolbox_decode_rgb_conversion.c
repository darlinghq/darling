// Copyright (C) 2026 Darling Developers
//
// VTDecompressionSession converts decoded 4:2:0 frames to 32BGRA and 32ARGB with libswscale (the host's, when it
// has one). This test holds that conversion to what the per-pixel loop it replaced gave, which is kept below as
// the reference. The frames are made here: a pattern with a different chroma at every pixel pair (inside the RGB gamut) is encoded
// with the host H.264 encoder, then decoded twice, to the planar 4:2:0 format (which copies the decoder's
// planes) and to the RGB format, and the loop converts the planes of the first for the comparison.
//   - every channel is within 3 levels of the loop's, for the video and the full range and the BT.601 and BT.709
//     matrices (the decoder takes the matrix from the picture height when the stream names none: 720 lines and
//     up are BT.709), at sizes that are odd, small and 1280x720 (the last rows and columns of the picture are not
//     libswscale's, and an odd size has a chroma sample for fewer pixels). The colours are all inside the RGB
//     gamut: outside it the two clip differently. The loop's coefficients have 8 fractional bits and libswscale
//     converts through tables that round in each stage, so most channels are equal, some are 1 or 2 off and a few 3;
//   - the alpha of every pixel is 255 and ARGB has it first;
//   - on a 1080p frame the conversion is faster than the loop, by 3 times when this test is built without optimisation and
//     by 2 times when it is optimised (the median of 7 runs of each; skipped with a note when the machine is loaded,
//     because then the runs are not comparable).
// Prints SKIP, and exits 77, when the host has no H.264 encoder or decoder.
#include <VideoToolbox/VideoToolbox.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static inline uint8_t clamp_u8(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

// The loop libswscale replaced, unchanged except for the plane arguments: a 4:2:0 picture to packed RGB, a chroma
// sample covering the 2x2 pixels at its position.
static void referenceConvert(const uint8_t *planes[3], const size_t strides[3], int width, int height,
                             uint8_t *dst, size_t dstStride, int argb, int full, int bt709)
{
	int yScale = full ? 256 : 298;
	int yOffset = full ? 0 : 16;
	int rv, gu, gv, bu;
	if (bt709) {
		rv = full ? 403 : 459; gu = full ? -48 : -55; gv = full ? -120 : -136; bu = full ? 475 : 541;
	} else {
		rv = full ? 359 : 409; gu = full ? -88 : -100; gv = full ? -183 : -208; bu = full ? 454 : 516;
	}
	size_t rI = argb ? 1 : 2, gI = argb ? 2 : 1, bI = argb ? 3 : 0, aI = argb ? 0 : 3;
	for (int y = 0; y < height; y++) {
		uint8_t *rowDst = dst + (size_t)y * dstStride;
		const uint8_t *rowY = planes[0] + (size_t)y * strides[0];
		const uint8_t *rowU = planes[1] + (size_t)(y / 2) * strides[1];
		const uint8_t *rowV = planes[2] + (size_t)(y / 2) * strides[2];
		for (int x = 0; x < width; x++) {
			int c = yScale * ((int)rowY[x] - yOffset);
			int d = (int)rowU[x / 2] - 128;
			int e = (int)rowV[x / 2] - 128;
			rowDst[4 * x + bI] = clamp_u8((c + bu * d + 128) >> 8);
			rowDst[4 * x + gI] = clamp_u8((c + gu * d + gv * e + 128) >> 8);
			rowDst[4 * x + rI] = clamp_u8((c + rv * e + 128) >> 8);
			rowDst[4 * x + aI] = 255;
		}
	}
}

typedef struct { CMSampleBufferRef sample; CVPixelBufferRef frame; int count; } Collected;

static void encoded(void *ref, void *src, OSStatus st, VTEncodeInfoFlags fl, CMSampleBufferRef sb)
{
	Collected *c = ref;
	if (st == noErr && sb && !c->sample) {
		c->sample = (CMSampleBufferRef)CFRetain(sb);
	}
}

// One key frame of the pattern, encoded with the host's H.264 encoder (NULL when it has none).
static CMSampleBufferRef encodeFrame(int w, int h, int full)
{
	Collected c = { NULL, NULL, 0 };
	// The range of the stream is that of the source format the session is made for.
	int32_t format = full ? kCVPixelFormatType_420YpCbCr8BiPlanarFullRange : kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &format);
	const void *k[] = { kCVPixelBufferPixelFormatTypeKey }, *v[] = { number };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	VTCompressionSessionRef s = NULL;
	OSStatus st = VTCompressionSessionCreate(NULL, w, h, kCMVideoCodecType_H264, NULL, attributes, NULL, encoded, &c, &s);
	CFRelease(attributes);
	CFRelease(number);
	if (st != noErr || !s)
		return NULL;
	CVPixelBufferRef pb = NULL;
	CVPixelBufferCreate(NULL, w, h, format, NULL, &pb);
	CVPixelBufferLockBaseAddress(pb, 0);
	uint8_t *luma = CVPixelBufferGetBaseAddressOfPlane(pb, 0), *chroma = CVPixelBufferGetBaseAddressOfPlane(pb, 1);
	size_t ls = CVPixelBufferGetBytesPerRowOfPlane(pb, 0), cs = CVPixelBufferGetBytesPerRowOfPlane(pb, 1);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			luma[y * ls + x] = 72 + ((x * 5 + y * 3) % 106);
	for (int y = 0; y < (h + 1) / 2; y++)
		for (int x = 0; x < (w + 1) / 2; x++) {
			chroma[y * cs + 2 * x] = 93 + ((x * 37 + y * 11) % 70);
			chroma[y * cs + 2 * x + 1] = 93 + ((x * 13 + y * 53) % 70);
		}
	CVPixelBufferUnlockBaseAddress(pb, 0);
	VTCompressionSessionEncodeFrame(s, pb, CMTimeMake(0, 30), CMTimeMake(1, 30), NULL, NULL, NULL);
	VTCompressionSessionCompleteFrames(s, kCMTimeInvalid);
	VTCompressionSessionInvalidate(s);
	CFRelease(s);
	CVPixelBufferRelease(pb);
	return c.sample;
}

static void decoded(void *ref, void *src, OSStatus st, VTDecodeInfoFlags fl, CVImageBufferRef buffer, CMTime pts, CMTime dur)
{
	Collected *c = ref;
	if (st == noErr && buffer) {
		if (c->frame)
			CVPixelBufferRelease(c->frame);
		c->frame = CVPixelBufferRetain(buffer);
		c->count++;
	}
}

static VTDecompressionSessionRef openDecoder(CMSampleBufferRef sample, OSType format, Collected *out)
{
	int32_t f = (int32_t)format;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &f);
	const void *k[] = { kCVPixelBufferPixelFormatTypeKey }, *v[] = { number };
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, k, v, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	VTDecompressionOutputCallbackRecord record = { decoded, out };
	VTDecompressionSessionRef session = NULL;
	OSStatus st = VTDecompressionSessionCreate(NULL, CMSampleBufferGetFormatDescription(sample), NULL, attributes, &record, &session);
	CFRelease(attributes);
	CFRelease(number);
	return st == noErr ? session : NULL;
}

// Decodes the one frame again; its buffer is in out->frame afterwards.
static int decodeAgain(VTDecompressionSessionRef session, CMSampleBufferRef sample, Collected *out)
{
	int before = out->count;
	VTDecompressionSessionDecodeFrame(session, sample, 0, NULL, NULL);
	VTDecompressionSessionFinishDelayedFrames(session);
	VTDecompressionSessionWaitForAsynchronousFrames(session);
	return out->count == before + 1;
}

static double nowMs(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static int compareDoubles(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

static double median(double *v, int n) { qsort(v, n, sizeof *v, compareDoubles); return v[n / 2]; }

// The planes of a decoded planar buffer and the reference conversion of them.
static void referenceOf(CVPixelBufferRef planar, int argb, int full, int bt709, uint8_t *dst, size_t dstStride)
{
	const uint8_t *planes[3];
	size_t strides[3];
	for (int p = 0; p < 3; p++) {
		planes[p] = CVPixelBufferGetBaseAddressOfPlane(planar, p);
		strides[p] = CVPixelBufferGetBytesPerRowOfPlane(planar, p);
	}
	referenceConvert(planes, strides, (int)CVPixelBufferGetWidth(planar), (int)CVPixelBufferGetHeight(planar), dst, dstStride, argb, full, bt709);
}

static int testSize(int w, int h, int full, int *skipped)
{
	CMSampleBufferRef sample = encodeFrame(w, h, full);
	if (!sample) {
		*skipped = 1;
		return 0;
	}
	int bt709 = h >= 720, worst = 0;
	Collected planarOut = { NULL, NULL, 0 }, bgraOut = { NULL, NULL, 0 }, argbOut = { NULL, NULL, 0 };
	VTDecompressionSessionRef planar = openDecoder(sample, kCVPixelFormatType_420YpCbCr8Planar, &planarOut);
	VTDecompressionSessionRef bgra = openDecoder(sample, kCVPixelFormatType_32BGRA, &bgraOut);
	VTDecompressionSessionRef argb = openDecoder(sample, kCVPixelFormatType_32ARGB, &argbOut);
	if (!planar || !bgra || !argb) {
		*skipped = 1;
	} else {
		CHECK(decodeAgain(planar, sample, &planarOut) && decodeAgain(bgra, sample, &bgraOut) && decodeAgain(argb, sample, &argbOut));
		if (planarOut.frame && bgraOut.frame && argbOut.frame) {
			CHECK(CVPixelBufferGetWidth(bgraOut.frame) == (size_t)w && CVPixelBufferGetHeight(bgraOut.frame) == (size_t)h);
			CHECK(CVPixelBufferGetIOSurface(bgraOut.frame) != NULL && CVPixelBufferGetIOSurface(argbOut.frame) != NULL);
			uint8_t *ref = malloc((size_t)w * h * 4);
			CVPixelBufferLockBaseAddress(planarOut.frame, kCVPixelBufferLock_ReadOnly);
			for (int format = 0; format < 2; format++) {
				CVPixelBufferRef got = format ? argbOut.frame : bgraOut.frame;
				referenceOf(planarOut.frame, format, full, bt709, ref, (size_t)w * 4);
				CVPixelBufferLockBaseAddress(got, kCVPixelBufferLock_ReadOnly);
				const uint8_t *base = CVPixelBufferGetBaseAddress(got);
				size_t stride = CVPixelBufferGetBytesPerRow(got);
				for (int y = 0; y < h; y++)
					for (int x = 0; x < w * 4; x++) {
						int d = abs((int)base[y * stride + x] - (int)ref[(size_t)y * w * 4 + x]);
						if (d > worst)
							worst = d;
						if (x % 4 == (format ? 0 : 3))
							CHECK(base[y * stride + x] == 255);
					}
				CVPixelBufferUnlockBaseAddress(got, kCVPixelBufferLock_ReadOnly);
			}
			CVPixelBufferUnlockBaseAddress(planarOut.frame, kCVPixelBufferLock_ReadOnly);
			free(ref);
		}
	}
	for (int i = 0; i < 3; i++) {
		VTDecompressionSessionRef s = i == 0 ? planar : (i == 1 ? bgra : argb);
		Collected *c = i == 0 ? &planarOut : (i == 1 ? &bgraOut : &argbOut);
		if (s) { VTDecompressionSessionInvalidate(s); CFRelease(s); }
		if (c->frame) CVPixelBufferRelease(c->frame);
	}
	CFRelease(sample);
	if (worst > 3)
		printf("FAIL %dx%d %s range, %s: a channel is %d levels off the loop's\n", w, h, full ? "full" : "video", bt709 ? "BT.709" : "BT.601", worst);
	CHECK(worst <= 3);
	return worst;
}

// The loop is compiled with this test: unoptimised it is slow (20 times behind libswscale on 1080p), optimised it is about
// 4 times behind.
#ifdef __OPTIMIZE__
#define kSpeedup 2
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

static void testSpeed(int *skipped)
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
	CMSampleBufferRef sample = encodeFrame(w, h, 0);
	Collected planarOut = { NULL, NULL, 0 }, bgraOut = { NULL, NULL, 0 };
	VTDecompressionSessionRef planar = sample ? openDecoder(sample, kCVPixelFormatType_420YpCbCr8Planar, &planarOut) : NULL;
	VTDecompressionSessionRef bgra = sample ? openDecoder(sample, kCVPixelFormatType_32BGRA, &bgraOut) : NULL;
	if (!planar || !bgra) {
		*skipped = 1;
		return;
	}
	CHECK(decodeAgain(planar, sample, &planarOut) && decodeAgain(bgra, sample, &bgraOut)); // the first decode makes libswscale's tables
	uint8_t *ref = malloc((size_t)w * h * 4);
	double planarMs[kRuns], bgraMs[kRuns], loopMs[kRuns];
	CVPixelBufferRef planes = CVPixelBufferRetain(planarOut.frame); // the later decodes replace planarOut.frame
	CVPixelBufferLockBaseAddress(planes, kCVPixelBufferLock_ReadOnly);
	for (int i = 0; i < kRuns; i++) {
		double t0 = nowMs();
		decodeAgain(planar, sample, &planarOut);
		planarMs[i] = nowMs() - t0;
		t0 = nowMs();
		decodeAgain(bgra, sample, &bgraOut);
		bgraMs[i] = nowMs() - t0;
		t0 = nowMs();
		referenceOf(planes, 0, 0, 1, ref, (size_t)w * 4);
		loopMs[i] = nowMs() - t0;
	}
	CVPixelBufferUnlockBaseAddress(planes, kCVPixelBufferLock_ReadOnly);
	CVPixelBufferRelease(planes);
	// The conversion's share of decoding to RGB is what decoding to RGB takes over decoding to planes.
	double convertMs = median(bgraMs, kRuns) - median(planarMs, kRuns), loop = median(loopMs, kRuns);
	printf("1080p to BGRA, median of %d: %.2f ms with libswscale (decode to RGB minus decode to planes), %.2f ms with the loop (%.1fx)\n",
	       kRuns, convertMs, loop, loop / (convertMs > 0.01 ? convertMs : 0.01));
	CHECK(convertMs * kSpeedup <= loop);
	free(ref);
	VTDecompressionSessionInvalidate(planar);
	VTDecompressionSessionInvalidate(bgra);
	CFRelease(planar);
	CFRelease(bgra);
	CVPixelBufferRelease(planarOut.frame);
	CVPixelBufferRelease(bgraOut.frame);
	CFRelease(sample);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	static const int sizes[][2] = { { 64, 48 }, { 33, 19 }, { 18, 6 }, { 1280, 720 } };
	int skipped = 0, worst = 0;
	for (int z = 0; z < 4; z++)
		for (int full = 0; full < 2; full++) {
			int d = testSize(sizes[z][0], sizes[z][1], full, &skipped);
			if (d > worst)
				worst = d;
		}
	if (skipped) {
		printf("SKIP: the host has no H.264 encoder or decoder for the test frames\n");
		return 77;
	}
	printf("largest difference to the reference loop: %d levels\n", worst);
	testSpeed(&skipped);
	if (skipped) {
		printf("SKIP: the host has no H.264 encoder or decoder for the test frames\n");
		return 77;
	}
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
