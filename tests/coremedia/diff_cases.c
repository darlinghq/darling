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

static void print_value(const char *prefix, CFTypeRef v);

static int compare_strings(const void *a, const void *b)
{
	return strcmp(*(const char *const *)a, *(const char *const *)b);
}

// Keys of a pixel format description that are not compared, at any depth, matched by their start. Each group would
// only add lines to the pins that say the same thing for every format.
static const struct {
	const char *prefix;
	const char *why;
} skipped_keys[] = {
	{ "OpenGL", "legacy OpenGL formats: Darling has none of these keys" },
	{ "QDCompatibility", "QuickDraw: Darling has none of these keys" },
	{ "CGBitmap", "Core Graphics bitmap compatibility: Darling has none of these keys" },
	{ "CGImage", "Core Graphics image compatibility: Darling has none of these keys" },
	{ "IOSurface", "IOSurface compatibility flags: Darling has none of these keys" },
	{ "FillExtendedPixelsCallback", "a CFData holding a function pointer, which Darling does not provide" },
	{ "BlackBlock", "the bytes of one black pixel, which Darling does not provide" },
};

// Formats that Darling has no description for. Only whether there is a description is compared, not the keys of
// Apple's: they would be reported once for each of these formats.
static const OSType formats_without_description[] = {
	kCVPixelFormatType_444YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_30RGB, kCVPixelFormatType_64ARGB,
	kCVPixelFormatType_420YpCbCr8PlanarFullRange, kCVPixelFormatType_422YpCbCr10,
	kCVPixelFormatType_4444YpCbCrA8, kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange,
};

static int key_is_skipped(const char *name, CFTypeRef value)
{
	// Darling states a block size of 1, Apple leaves the key out for 1: the same meaning.
	if (strcmp(name, "BlockWidth") == 0 || strcmp(name, "BlockHeight") == 0) {
		int64_t n = 0;
		return CFGetTypeID(value) == CFNumberGetTypeID() && CFNumberGetValue(value, kCFNumberSInt64Type, &n) && n == 1;
	}
	for (size_t i = 0; i < sizeof skipped_keys / sizeof skipped_keys[0]; i++)
		if (strncmp(name, skipped_keys[i].prefix, strlen(skipped_keys[i].prefix)) == 0)
			return 1;
	return 0;
}

static void print_dictionary(const char *prefix, CFDictionaryRef d)
{
	CFIndex n = CFDictionaryGetCount(d);
	const void **keys = malloc(sizeof(void *) * (size_t)n), **values = malloc(sizeof(void *) * (size_t)n);
	CFDictionaryGetKeysAndValues(d, keys, values);
	char **names = malloc(sizeof(char *) * (size_t)n);
	const void **ordered = malloc(sizeof(void *) * (size_t)n);
	for (CFIndex i = 0; i < n; i++) {
		char buf[256];
		CFStringGetCString(keys[i], buf, sizeof buf, kCFStringEncodingUTF8);
		names[i] = strdup(buf);
	}
	qsort(names, (size_t)n, sizeof(char *), compare_strings);
	for (CFIndex i = 0; i < n; i++) {
		for (CFIndex j = 0; j < n; j++) {
			char buf[256];
			CFStringGetCString(keys[j], buf, sizeof buf, kCFStringEncodingUTF8);
			if (strcmp(buf, names[i]) == 0)
				ordered[i] = values[j];
		}
		char path[512];
		snprintf(path, sizeof path, "%s.%s", prefix, names[i]);
		if (!key_is_skipped(names[i], ordered[i]))
			print_value(path, ordered[i]);
		free(names[i]);
	}
	free(names);
	free(ordered);
	free(keys);
	free(values);
}

static void print_value(const char *prefix, CFTypeRef v)
{
	if (CFGetTypeID(v) == CFNumberGetTypeID()) {
		int64_t n;
		CFNumberGetValue(v, kCFNumberSInt64Type, &n);
		printf("%s: %lld\n", prefix, (long long)n);
	} else if (CFGetTypeID(v) == CFBooleanGetTypeID()) {
		printf("%s: %s\n", prefix, CFBooleanGetValue(v) ? "true" : "false");
	} else if (CFGetTypeID(v) == CFStringGetTypeID()) {
		char buf[256];
		CFStringGetCString(v, buf, sizeof buf, kCFStringEncodingUTF8);
		printf("%s: \"%s\"\n", prefix, buf);
	} else if (CFGetTypeID(v) == CFDictionaryGetTypeID()) {
		printf("%s: dictionary of %ld\n", prefix, (long)CFDictionaryGetCount(v));
		print_dictionary(prefix, v);
	} else if (CFGetTypeID(v) == CFArrayGetTypeID()) {
		printf("%s: array of %ld\n", prefix, (long)CFArrayGetCount(v));
		for (CFIndex i = 0; i < CFArrayGetCount(v); i++) {
			char path[512];
			snprintf(path, sizeof path, "%s[%ld]", prefix, (long)i);
			print_value(path, CFArrayGetValueAtIndex(v, i));
		}
	} else {
		CFStringRef name = CFCopyTypeIDDescription(CFGetTypeID(v));
		char buf[128];
		CFStringGetCString(name, buf, sizeof buf, kCFStringEncodingUTF8);
		printf("%s: <%s>\n", prefix, buf);
		CFRelease(name);
	}
}

static void pixel_format_descriptions(void)
{
	static const OSType candidates[] = {
		kCVPixelFormatType_1Monochrome, kCVPixelFormatType_32ARGB, kCVPixelFormatType_32BGRA,
		kCVPixelFormatType_32ABGR, kCVPixelFormatType_32RGBA, kCVPixelFormatType_24RGB, kCVPixelFormatType_16LE565,
		kCVPixelFormatType_422YpCbCr8, kCVPixelFormatType_422YpCbCr8_yuvs, kCVPixelFormatType_4444YpCbCrA8,
		kCVPixelFormatType_420YpCbCr8Planar, kCVPixelFormatType_420YpCbCr8PlanarFullRange,
		kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange,
		kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_422YpCbCr8BiPlanarFullRange,
		kCVPixelFormatType_444YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_OneComponent8,
		kCVPixelFormatType_TwoComponent8, kCVPixelFormatType_30RGB, kCVPixelFormatType_64ARGB,
		kCVPixelFormatType_64RGBAHalf, kCVPixelFormatType_128RGBAFloat, kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange,
		kCVPixelFormatType_422YpCbCr10, 'zzzz', 0,
	};
	CFArrayRef all = CVPixelFormatDescriptionArrayCreateWithAllPixelFormatTypes(NULL);
	printf("all formats array: %d\n", all != NULL);
	for (size_t i = 0; i < sizeof candidates / sizeof candidates[0]; i++) {
		char name[16], key[64];
		snprintf(name, sizeof name, "0x%08x", (unsigned)candidates[i]);
		int listed = 0;
		for (CFIndex k = 0; all && k < CFArrayGetCount(all); k++) {
			int32_t v = 0;
			CFNumberGetValue(CFArrayGetValueAtIndex(all, k), kCFNumberSInt32Type, &v);
			listed |= (OSType)v == candidates[i];
		}
		printf("format %s in all formats: %d\n", name, listed);
		CFDictionaryRef d = CVPixelFormatDescriptionCreateWithPixelFormatType(NULL, candidates[i]);
		printf("format %s description: %d\n", name, d != NULL);
		int compare_keys = 1;
		for (size_t k = 0; k < sizeof formats_without_description / sizeof formats_without_description[0]; k++)
			if (formats_without_description[k] == candidates[i])
				compare_keys = 0;
		if (d && compare_keys) {
			snprintf(key, sizeof key, "format %s", name);
			print_dictionary(key, d);
		}
		if (d)
			CFRelease(d);
	}
	if (all)
		CFRelease(all);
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
	pixel_format_descriptions();
	return 0;
}
