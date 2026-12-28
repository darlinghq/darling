// SPDX-License-Identifier: GPL-3.0-only
// The cases of CoreMedia and CoreVideo that the upstream tests in tests/src do not reach. Built twice by run-diff.sh,
// once with Darling's objects and once with Apple's frameworks; the two outputs are compared line by line. Each line
// is "key: value". Nothing here depends on addresses or on the order of a dictionary.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void time_line(const char *key, CMTime t)
{
	printf("%s: value=%lld scale=%d flags=0x%x epoch=%lld\n", key, (long long)t.value, (int)t.timescale,
		(unsigned)t.flags, (long long)t.epoch);
}

static void rect_line(const char *key, CGRect r)
{
	printf("%s: %g %g %g %g\n", key, r.origin.x, r.origin.y, r.size.width, r.size.height);
}

static void size_line(const char *key, CGSize s)
{
	printf("%s: %g %g\n", key, s.width, s.height);
}

static CVPixelBufferRef make_buffer(OSType format, size_t w, size_t h)
{
	CVPixelBufferRef pb = NULL;
	CVPixelBufferCreate(NULL, w, h, format, NULL, &pb);
	return pb;
}

static CFNumberRef number(double v)
{
	return CFNumberCreate(NULL, kCFNumberDoubleType, &v);
}

static void set_dictionary_number(CFMutableDictionaryRef d, CFStringRef key, double v)
{
	CFNumberRef n = number(v);
	CFDictionarySetValue(d, key, n);
	CFRelease(n);
}

// Only the type name of a description, which is all that two CF implementations are bound to agree on.
static void description_prefix(const char *key, CFTypeRef object)
{
	CFStringRef d = CFCopyDescription(object);
	char buf[4096] = "";
	CFStringGetCString(d, buf, sizeof buf, kCFStringEncodingUTF8);
	char *space = strchr(buf, ' ');
	if (space)
		*space = 0;
	printf("%s: %s\n", key, buf);
	CFRelease(d);
}

static void sample_buffer_for_image_buffer(void)
{
	CVPixelBufferRef pb = make_buffer(kCVPixelFormatType_32BGRA, 32, 16);
	description_prefix("description of a pixel buffer", pb);
	CMVideoFormatDescriptionRef fd = NULL;
	OSStatus st = CMVideoFormatDescriptionCreateForImageBuffer(NULL, pb, &fd);
	printf("fd create: %d\n", (int)st);
	CMSampleTimingInfo timing = { CMTimeMake(1, 30), CMTimeMake(100, 600), CMTimeMake(90, 600) };
	CMSampleBufferRef sb = NULL;
	st = CMSampleBufferCreateForImageBuffer(NULL, pb, true, NULL, NULL, fd, &timing, &sb);
	printf("sbuf create: %d\n", (int)st);
	if (sb) {
		description_prefix("description of a sample buffer", sb);
		printf("sbuf image buffer is the buffer: %d\n", CMSampleBufferGetImageBuffer(sb) == pb);
		printf("sbuf data buffer: %d\n", CMSampleBufferGetDataBuffer(sb) != NULL);
		printf("sbuf format description is the one given: %d\n", CMSampleBufferGetFormatDescription(sb) == fd);
		printf("sbuf samples: %ld total size: %zu\n", (long)CMSampleBufferGetNumSamples(sb),
			CMSampleBufferGetTotalSampleSize(sb));
		printf("sbuf valid: %d ready: %d\n", CMSampleBufferIsValid(sb), CMSampleBufferDataIsReady(sb));
		time_line("sbuf duration", CMSampleBufferGetDuration(sb));
		time_line("sbuf pts", CMSampleBufferGetPresentationTimeStamp(sb));
		time_line("sbuf dts", CMSampleBufferGetDecodeTimeStamp(sb));
		time_line("sbuf output pts", CMSampleBufferGetOutputPresentationTimeStamp(sb));
		CFRelease(sb);
	}
	// A sample without a timing array, a not ready buffer, and a missing image buffer.
	sb = NULL;
	st = CMSampleBufferCreateForImageBuffer(NULL, pb, true, NULL, NULL, fd, NULL, &sb);
	printf("sbuf create without timing: %d valid=%d\n", (int)st, sb ? CMSampleBufferIsValid(sb) : -1);
	if (sb) {
		time_line("sbuf no-timing pts", CMSampleBufferGetPresentationTimeStamp(sb));
		time_line("sbuf no-timing duration", CMSampleBufferGetDuration(sb));
		CFRelease(sb);
	}
	sb = NULL;
	st = CMSampleBufferCreateForImageBuffer(NULL, NULL, true, NULL, NULL, fd, &timing, &sb);
	printf("sbuf create without image buffer: %d out=%d\n", (int)st, sb != NULL);
	sb = NULL;
	st = CMSampleBufferCreateForImageBuffer(NULL, pb, true, NULL, NULL, NULL, &timing, &sb);
	printf("sbuf create without description: %d out=%d\n", (int)st, sb != NULL);
	// Output timing: an invalid output pts falls back to the pts.
	timing.decodeTimeStamp = kCMTimeInvalid;
	sb = NULL;
	st = CMSampleBufferCreateForImageBuffer(NULL, pb, true, NULL, NULL, fd, &timing, &sb);
	printf("sbuf create without dts: %d\n", (int)st);
	if (sb) {
		time_line("sbuf no-dts dts", CMSampleBufferGetDecodeTimeStamp(sb));
		time_line("sbuf no-dts output pts", CMSampleBufferGetOutputPresentationTimeStamp(sb));
		CFRelease(sb);
	}
	time_line("null sbuf output pts", CMSampleBufferGetOutputPresentationTimeStamp(NULL));
	if (fd)
		CFRelease(fd);
	CVPixelBufferRelease(pb);
}

// What a buffer allocated by CVPixelBufferCreate looks like: how rows and planes are aligned, not their exact stride.
static void created_layout(const char *name, OSType format, size_t w, size_t h)
{
	CVPixelBufferRef pb = make_buffer(format, w, h);
	if (!pb) {
		printf("created %s: failed\n", name);
		return;
	}
	CVPixelBufferLockBaseAddress(pb, 0);
	size_t planes = CVPixelBufferGetPlaneCount(pb), minimum = 0;
	printf("created %s: planes=%zu planar=%d\n", name, planes, CVPixelBufferIsPlanar(pb));
	const uint8_t *first = planes ? CVPixelBufferGetBaseAddressOfPlane(pb, 0) : CVPixelBufferGetBaseAddress(pb);
	printf("created %s first base aligned to 16: %d\n", name, (uintptr_t)first % 16 == 0);
	for (size_t i = 0; i < (planes ? planes : 1); i++) {
		size_t row = planes ? CVPixelBufferGetBytesPerRowOfPlane(pb, i) : CVPixelBufferGetBytesPerRow(pb);
		size_t rows = planes ? CVPixelBufferGetHeightOfPlane(pb, i) : CVPixelBufferGetHeight(pb);
		const uint8_t *base = planes ? CVPixelBufferGetBaseAddressOfPlane(pb, i) : CVPixelBufferGetBaseAddress(pb);
		printf("created %s plane %zu: %zux%zu row aligned to 16: %d base offset aligned to 16: %d\n", name, i,
			planes ? CVPixelBufferGetWidthOfPlane(pb, i) : CVPixelBufferGetWidth(pb), rows, row % 16 == 0,
			(size_t)(base - first) % 16 == 0);
		printf("created %s plane %zu row: %zu\n", name, i, row);
		minimum += row * rows;
	}
	printf("created %s data size covers the rows: %d\n", name, CVPixelBufferGetDataSize(pb) >= minimum);
	printf("created %s data size: %zu\n", name, CVPixelBufferGetDataSize(pb));
	CVPixelBufferUnlockBaseAddress(pb, 0);
	CVPixelBufferRelease(pb);
}

static void image_buffer_geometry(void)
{
	CVPixelBufferRef pb = make_buffer(kCVPixelFormatType_32BGRA, 32, 16);
	size_line("plain encoded", CVImageBufferGetEncodedSize(pb));
	size_line("plain display", CVImageBufferGetDisplaySize(pb));
	rect_line("plain clean", CVImageBufferGetCleanRect(pb));

	CFMutableDictionaryRef aperture = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	set_dictionary_number(aperture, kCVImageBufferCleanApertureWidthKey, 20);
	set_dictionary_number(aperture, kCVImageBufferCleanApertureHeightKey, 10);
	set_dictionary_number(aperture, kCVImageBufferCleanApertureHorizontalOffsetKey, 2);
	set_dictionary_number(aperture, kCVImageBufferCleanApertureVerticalOffsetKey, 1);
	CVBufferSetAttachment(pb, kCVImageBufferCleanApertureKey, aperture, kCVAttachmentMode_ShouldPropagate);
	size_line("aperture encoded", CVImageBufferGetEncodedSize(pb));
	size_line("aperture display", CVImageBufferGetDisplaySize(pb));
	rect_line("aperture clean", CVImageBufferGetCleanRect(pb));

	CFMutableDictionaryRef ratio = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	set_dictionary_number(ratio, kCVImageBufferPixelAspectRatioHorizontalSpacingKey, 4);
	set_dictionary_number(ratio, kCVImageBufferPixelAspectRatioVerticalSpacingKey, 3);
	CVBufferSetAttachment(pb, kCVImageBufferPixelAspectRatioKey, ratio, kCVAttachmentMode_ShouldPropagate);
	size_line("aperture and aspect display", CVImageBufferGetDisplaySize(pb));

	// An aperture without one of its four values is ignored.
	CFDictionaryRemoveValue(aperture, kCVImageBufferCleanApertureVerticalOffsetKey);
	CVBufferSetAttachment(pb, kCVImageBufferCleanApertureKey, aperture, kCVAttachmentMode_ShouldPropagate);
	rect_line("partial aperture clean", CVImageBufferGetCleanRect(pb));

	CFDictionaryRemoveValue(ratio, kCVImageBufferPixelAspectRatioVerticalSpacingKey);
	CVBufferSetAttachment(pb, kCVImageBufferPixelAspectRatioKey, ratio, kCVAttachmentMode_ShouldPropagate);
	size_line("partial aspect display", CVImageBufferGetDisplaySize(pb));

	set_dictionary_number(ratio, kCVImageBufferPixelAspectRatioVerticalSpacingKey, 0);
	CVBufferSetAttachment(pb, kCVImageBufferPixelAspectRatioKey, ratio, kCVAttachmentMode_ShouldPropagate);
	size_line("zero spacing display", CVImageBufferGetDisplaySize(pb));

	size_line("null encoded", CVImageBufferGetEncodedSize(NULL));
	size_line("null display", CVImageBufferGetDisplaySize(NULL));
	rect_line("null clean", CVImageBufferGetCleanRect(NULL));
	CFRelease(aperture);
	CFRelease(ratio);
	CVPixelBufferRelease(pb);

	// Encoded size of a planar buffer with odd dimensions.
	pb = make_buffer(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 33, 19);
	size_line("odd 420v encoded", CVImageBufferGetEncodedSize(pb));
	CVPixelBufferRelease(pb);
}

static int release_calls;
static const void *release_base;
static void release_bytes(void *refcon, const void *base)
{
	release_calls++;
	release_base = base;
	printf("release callback: refcon ok=%d\n", refcon == &release_calls);
}

static void planar_bytes(void)
{
	uint8_t y[24 * 8], uv[24 * 4];
	memset(y, 0x10, sizeof y);
	memset(uv, 0x80, sizeof uv);
	void *bases[2] = { y, uv };
	size_t widths[2] = { 16, 8 }, heights[2] = { 8, 4 }, rows[2] = { 24, 24 };
	CVPixelBufferRef pb = NULL;
	CVReturn r = CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange,
		NULL, 0, 2, bases, widths, heights, rows, NULL, NULL, NULL, &pb);
	printf("planar create: %d out=%d\n", (int)r, pb != NULL);
	if (pb) {
		CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
		printf("planar layout: planar=%d planes=%zu\n", CVPixelBufferIsPlanar(pb), CVPixelBufferGetPlaneCount(pb));
		for (size_t i = 0; i < 2; i++) {
			printf("planar plane %zu: %zux%zu row %zu base is the given one: %d\n", i,
				CVPixelBufferGetWidthOfPlane(pb, i), CVPixelBufferGetHeightOfPlane(pb, i),
				CVPixelBufferGetBytesPerRowOfPlane(pb, i), CVPixelBufferGetBaseAddressOfPlane(pb, i) == bases[i]);
		}
		printf("planar size: %zux%zu format 0x%x\n", CVPixelBufferGetWidth(pb), CVPixelBufferGetHeight(pb),
			(unsigned)CVPixelBufferGetPixelFormatType(pb));
		CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
		CVPixelBufferRelease(pb);
	}
	pb = NULL;
	r = CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, NULL, 0, 1,
		bases, widths, heights, rows, NULL, NULL, NULL, &pb);
	printf("planar wrong plane count: %d out=%d\n", (int)r, pb != NULL);
	pb = NULL;
	r = CVPixelBufferCreateWithPlanarBytes(NULL, 16, 8, kCVPixelFormatType_32BGRA, NULL, 0, 0, NULL, NULL, NULL, NULL,
		NULL, NULL, NULL, &pb);
	printf("planar non-planar format: %d out=%d\n", (int)r, pb != NULL);
}

// 2vuy: Cb Y0 Cr Y1, two bytes a pixel. The bytes are a fixed pattern, with rows padded to a stride of their own.
static void bytes_buffer(void)
{
	enum { W = 34, H = 5, STRIDE = 96 };
	static uint8_t clip[STRIDE * H];
	for (size_t i = 0; i < sizeof clip; i++)
		clip[i] = (uint8_t)(i * 7 + (i >> 5));
	release_calls = 0;
	CVPixelBufferRef pb = NULL;
	CVReturn r = CVPixelBufferCreateWithBytes(NULL, W, H, kCVPixelFormatType_422YpCbCr8, clip, STRIDE,
		release_bytes, &release_calls, NULL, &pb);
	printf("bytes create: %d\n", (int)r);
	if (pb) {
		printf("bytes size: %zux%zu format 0x%x planar=%d\n", CVPixelBufferGetWidth(pb), CVPixelBufferGetHeight(pb),
			(unsigned)CVPixelBufferGetPixelFormatType(pb), CVPixelBufferIsPlanar(pb));
		printf("bytes row: %zu data size %zu\n", CVPixelBufferGetBytesPerRow(pb), CVPixelBufferGetDataSize(pb));
		printf("bytes lock: %d\n", (int)CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly));
		const uint8_t *base = CVPixelBufferGetBaseAddress(pb);
		printf("bytes base is the caller's: %d\n", base == clip);
		unsigned hash = 17;
		for (size_t y = 0; y < H; y++)
			for (size_t x = 0; x < W * 2; x++)
				hash = hash * 31 + base[y * CVPixelBufferGetBytesPerRow(pb) + x];
		printf("bytes row hash: %u\n", hash);
		printf("bytes unlock: %d\n", (int)CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly));
		printf("bytes released before release: %d\n", release_calls);
		CVPixelBufferRelease(pb);
		printf("bytes released after release: %d base ok=%d\n", release_calls, release_base == clip);
	}
	// Stride shorter than the row, zero sizes, a planar format, an unknown format.
	pb = NULL;
	r = CVPixelBufferCreateWithBytes(NULL, W, H, kCVPixelFormatType_422YpCbCr8, clip, W * 2 - 1, NULL, NULL, NULL, &pb);
	printf("bytes short stride: %d out=%d\n", (int)r, pb != NULL);
	r = CVPixelBufferCreateWithBytes(NULL, 0, H, kCVPixelFormatType_422YpCbCr8, clip, STRIDE, NULL, NULL, NULL, &pb);
	printf("bytes zero width: %d\n", (int)r);
	r = CVPixelBufferCreateWithBytes(NULL, W, H, kCVPixelFormatType_422YpCbCr8, NULL, STRIDE, NULL, NULL, NULL, &pb);
	printf("bytes no base: %d\n", (int)r);
	r = CVPixelBufferCreateWithBytes(NULL, W, H, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, clip, STRIDE, NULL,
		NULL, NULL, &pb);
	printf("bytes planar format: %d\n", (int)r);
	r = CVPixelBufferCreateWithBytes(NULL, W, H, 'zzzz', clip, STRIDE, NULL, NULL, NULL, &pb);
	printf("bytes unknown format: %d\n", (int)r);
	// Stride that is exactly the row, and a BGRA buffer.
	pb = NULL;
	r = CVPixelBufferCreateWithBytes(NULL, W, H, kCVPixelFormatType_422YpCbCr8, clip, W * 2, NULL, NULL, NULL, &pb);
	printf("bytes exact stride: %d row %zu size %zu\n", (int)r, pb ? CVPixelBufferGetBytesPerRow(pb) : 0,
		pb ? CVPixelBufferGetDataSize(pb) : 0);
	CVPixelBufferRelease(pb);
}

int main(void)
{
	sample_buffer_for_image_buffer();
	image_buffer_geometry();
	created_layout("BGRA 33x7", kCVPixelFormatType_32BGRA, 33, 7);
	created_layout("420v 33x19", kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, 33, 19);
	created_layout("y420 34x18", kCVPixelFormatType_420YpCbCr8Planar, 34, 18);
	created_layout("2vuy 34x5", kCVPixelFormatType_422YpCbCr8, 34, 5);
	planar_bytes();
	bytes_buffer();
	return 0;
}
