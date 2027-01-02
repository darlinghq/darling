/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Copies, converts and scales pixel buffers with the libswscale of the host. What is not said by Apple's documentation
// was observed on macOS 26.7.3. Test: tests/src/videotoolbox_pixel_transfer.c

#include "VTCompressionInternal.h"
#include "../../CoreVideo/src/CVPixelBufferStorage.h"
#include <CoreFoundation/CFRuntime.h>
#include <CoreVideo/CoreVideo.h>
#include <libavutil/buffer.h>
#include <libavutil/cpu.h>
#include <libavutil/frame.h>
#include <libavutil/log.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// Scaling with several threads came with FFmpeg 5.
#define SCALER_HAS_THREADS (LIBSWSCALE_VERSION_INT >= AV_VERSION_INT(6, 1, 100))

// libswscale works in blocks: it reads and writes up to this many bytes behind the end of a row.
#define ROW_BLOCK 64

extern int darling_avutil_available(void);
extern int darling_avutil_available_for(const char *const *names, size_t count);
extern int darling_swscale_available(void);
extern int darling_swscale_available_for(const char *const *names, size_t count);

// See VTFFmpegAvailable(). tests/ffmpeg-functions.py compares the lists with the calls.
static bool scaler_available(void)
{
	static const char *const util[] = {
#if SCALER_HAS_THREADS
		"av_buffer_create", "av_cpu_count", "av_frame_alloc", "av_frame_free",
#endif
		"av_log_set_callback", "av_log_set_level", "av_opt_set_int",
	};
	static const char *const scale[] = {
#if SCALER_HAS_THREADS
		"sws_scale_frame",
#else
		"sws_scale",
#endif
		"sws_alloc_context", "sws_freeContext", "sws_getCoefficients", "sws_init_context",
		"sws_isSupportedInput", "sws_isSupportedOutput", "sws_setColorspaceDetails",
	};

	return (darling_avutil_available() || darling_avutil_available_for(util, sizeof(util) / sizeof(*util))) &&
		(darling_swscale_available() || darling_swscale_available_for(scale, sizeof(scale) / sizeof(*scale)));
}

bool VTPixelTransferAvailable(void)
{
	return scaler_available();
}

typedef struct {
	int sourceWidth, sourceHeight, sourceFormat, sourceMatrix, sourceFullRange;
	int width, height, format, matrix, fullRange;
} Conversion;

struct OpaqueVTPixelTransferSession {
	CFRuntimeBase base;
	pthread_mutex_t lock;
	bool invalidated;
	CFMutableDictionaryRef properties;
	struct SwsContext *scaler; // for the conversion below, kept for the next picture
	Conversion conversion;
	uint8_t *inputMemory, *outputMemory, *filterMemory;
	size_t inputCapacity, outputCapacity, filterCapacity;
};

static void VTPixelTransferSessionFinalize(CFTypeRef cf)
{
	struct OpaqueVTPixelTransferSession *session = (struct OpaqueVTPixelTransferSession *)cf;
	VTPixelTransferSessionInvalidate(session);
	pthread_mutex_destroy(&session->lock);
}

static const CFRuntimeClass VTPixelTransferSessionClass = {
	.className = "VTPixelTransferSession",
	.finalize = VTPixelTransferSessionFinalize,
};

#if !__BLOCKS__
static CFTypeID transferType;

static void register_transfer_type(void)
{
	transferType = _CFRuntimeRegisterClass(&VTPixelTransferSessionClass);
}
#endif

CFTypeID VTPixelTransferSessionGetTypeID(void)
{
#if __BLOCKS__
	static CFTypeID type;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		type = _CFRuntimeRegisterClass(&VTPixelTransferSessionClass);
	});
	return type;
#else
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, register_transfer_type);
	return transferType;
#endif
}

OSStatus VTPixelTransferSessionCreate(CFAllocatorRef allocator, VTPixelTransferSessionRef *pixelTransferSessionOut)
{
	if (pixelTransferSessionOut == NULL)
		return kVTParameterErr;
	*pixelTransferSessionOut = NULL;
	if (!scaler_available())
		return kVTPixelTransferNotSupportedErr;
	av_log_set_level(AV_LOG_QUIET);

	struct OpaqueVTPixelTransferSession *session = (struct OpaqueVTPixelTransferSession *)_CFRuntimeCreateInstance(allocator,
		VTPixelTransferSessionGetTypeID(), sizeof(*session) - sizeof(CFRuntimeBase), NULL);
	if (session == NULL)
		return kVTAllocationFailedErr;
	memset((char *)session + sizeof(CFRuntimeBase), 0, sizeof(*session) - sizeof(CFRuntimeBase));
	pthread_mutex_init(&session->lock, NULL);
	session->properties = CFDictionaryCreateMutable(allocator, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	*pixelTransferSessionOut = session;
	return noErr;
}

void VTPixelTransferSessionInvalidate(VTPixelTransferSessionRef session)
{
	if (session == NULL)
		return;
	pthread_mutex_lock(&session->lock);
	if (!session->invalidated) {
		session->invalidated = true;
		CFRelease(session->properties);
		free(session->inputMemory);
		free(session->outputMemory);
		free(session->filterMemory);
		if (session->scaler)
			sws_freeContext(session->scaler);
	}
	pthread_mutex_unlock(&session->lock);
}

#pragma mark - Properties

// The supported properties and the types of their values. DestinationICCProfile is not among them.
static bool property_type(CFStringRef key, CFTypeID *type)
{
	if (CFEqual(key, kVTPixelTransferPropertyKey_ScalingMode) || CFEqual(key, kVTPixelTransferPropertyKey_DownsamplingMode) ||
		CFEqual(key, kVTPixelTransferPropertyKey_DestinationColorPrimaries) ||
		CFEqual(key, kVTPixelTransferPropertyKey_DestinationTransferFunction) ||
		CFEqual(key, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix))
		*type = CFStringGetTypeID();
	else if (CFEqual(key, kVTPixelTransferPropertyKey_DestinationCleanAperture) ||
		CFEqual(key, kVTPixelTransferPropertyKey_DestinationPixelAspectRatio))
		*type = CFDictionaryGetTypeID();
	else if (CFEqual(key, kVTPixelTransferPropertyKey_RealTime))
		*type = CFBooleanGetTypeID();
	else
		return false;
	return true;
}

OSStatus VTPixelTransferSessionSetPropertyInternal(VTSessionRef cf, CFStringRef key, CFTypeRef value)
{
	struct OpaqueVTPixelTransferSession *session = (struct OpaqueVTPixelTransferSession *)cf;
	CFTypeID type;
	OSStatus status = noErr;

	pthread_mutex_lock(&session->lock);
	if (session->invalidated)
		status = kVTInvalidSessionErr;
	else if (!property_type(key, &type))
		status = kVTPropertyNotSupportedErr;
	else if (value == NULL)
		CFDictionaryRemoveValue(session->properties, key);
	else if (CFGetTypeID(value) != type)
		status = kVTParameterErr;
	else
		CFDictionarySetValue(session->properties, key, value);
	pthread_mutex_unlock(&session->lock);
	return status;
}

// The supported properties are set even if there are others.
OSStatus VTPixelTransferSessionSetPropertiesInternal(VTSessionRef session, CFDictionaryRef properties)
{
	CFIndex count = CFDictionaryGetCount(properties);
	const void *keys[count + 1], *values[count + 1];
	OSStatus status = noErr;

	CFDictionaryGetKeysAndValues(properties, keys, values);
	for (CFIndex i = 0; i < count; i++) {
		OSStatus result = VTPixelTransferSessionSetPropertyInternal(session, keys[i], values[i]);
		if (result != noErr)
			status = result;
	}
	return status;
}

OSStatus VTPixelTransferSessionCopyPropertyInternal(VTSessionRef cf, CFStringRef key, void *valueOut)
{
	struct OpaqueVTPixelTransferSession *session = (struct OpaqueVTPixelTransferSession *)cf;
	CFTypeID type;
	OSStatus status = noErr;

	pthread_mutex_lock(&session->lock);
	if (session->invalidated) {
		status = kVTInvalidSessionErr;
	} else if (!property_type(key, &type)) {
		status = kVTPropertyNotSupportedErr;
	} else {
		CFTypeRef value = CFDictionaryGetValue(session->properties, key);
		if (value)
			*(CFTypeRef *)valueOut = CFRetain(value);
	}
	pthread_mutex_unlock(&session->lock);
	return status;
}

OSStatus VTPixelTransferSessionCopySupportedPropertyDictionaryInternal(VTSessionRef cf, CFDictionaryRef *out)
{
	if (((struct OpaqueVTPixelTransferSession *)cf)->invalidated)
		return kVTInvalidSessionErr;

	const void *keys[] = {
		kVTPixelTransferPropertyKey_ScalingMode, kVTPixelTransferPropertyKey_DestinationCleanAperture,
		kVTPixelTransferPropertyKey_DestinationPixelAspectRatio, kVTPixelTransferPropertyKey_DownsamplingMode,
		kVTPixelTransferPropertyKey_DestinationColorPrimaries, kVTPixelTransferPropertyKey_DestinationTransferFunction,
		kVTPixelTransferPropertyKey_DestinationYCbCrMatrix, kVTPixelTransferPropertyKey_RealTime,
	};
	const void *values[sizeof(keys) / sizeof(*keys)];
	const void *status = kVTPropertyReadWriteStatusKey, *readWrite = kVTPropertyReadWriteStatus_ReadWrite;
	CFDictionaryRef attributes = CFDictionaryCreate(NULL, &status, &readWrite, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (size_t i = 0; i < sizeof(keys) / sizeof(*keys); i++)
		values[i] = attributes;
	*out = CFDictionaryCreate(NULL, keys, values, sizeof(keys) / sizeof(*keys), &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFRelease(attributes);
	return noErr;
}

#pragma mark - Where the image goes

typedef struct {
	double x, y, width, height; // from the top left
} Area;

typedef struct {
	int x, y, width, height;
} PixelArea;

static bool numbers(CFTypeRef dictionary, const CFStringRef *keys, double *out, int count)
{
	if (dictionary == NULL || CFGetTypeID(dictionary) != CFDictionaryGetTypeID())
		return false;
	for (int i = 0; i < count; i++) {
		CFTypeRef number = CFDictionaryGetValue(dictionary, keys[i]);
		if (number == NULL || CFGetTypeID(number) != CFNumberGetTypeID() ||
			!CFNumberGetValue(number, kCFNumberDoubleType, &out[i]) || !isfinite(out[i]))
			return false;
	}
	return true;
}

static CFDictionaryRef create_numbers(const CFStringRef *keys, const double *values, int count)
{
	CFNumberRef boxed[4];
	for (int i = 0; i < count; i++) {
		if (values[i] >= (double)INT64_MAX || values[i] <= (double)INT64_MIN || !isfinite(values[i])) {
			while (i > 0)
				CFRelease(boxed[--i]);
			return NULL;
		}
		int64_t value = llround(values[i]);
		boxed[i] = CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
	}
	CFDictionaryRef dictionary = CFDictionaryCreate(NULL, (const void **)keys, (const void **)boxed, count,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < count; i++)
		CFRelease(boxed[i]);
	return dictionary;
}

// Width, height and the offsets of the center to the right and down
static bool clean_aperture(CFTypeRef dictionary, double out[4])
{
	const CFStringRef keys[] = { kCVImageBufferCleanApertureWidthKey, kCVImageBufferCleanApertureHeightKey,
		kCVImageBufferCleanApertureHorizontalOffsetKey, kCVImageBufferCleanApertureVerticalOffsetKey };
	return numbers(dictionary, keys, out, 4) && out[0] > 0 && out[1] > 0;
}

static Area clean_area(CFTypeRef dictionary, double width, double height)
{
	double v[4];
	if (!clean_aperture(dictionary, v))
		return (Area) { 0, 0, width, height };
	return (Area) { (width - v[0]) / 2 + v[2], (height - v[1]) / 2 + v[3], v[0], v[1] };
}

static bool aspect_ratio(CFTypeRef dictionary, double out[2])
{
	const CFStringRef keys[] = { kCVImageBufferPixelAspectRatioHorizontalSpacingKey, kCVImageBufferPixelAspectRatioVerticalSpacingKey };
	return numbers(dictionary, keys, out, 2) && out[0] > 0 && out[1] > 0;
}

// Whole pixels, at least one, inside the buffer. In a 4:2:0 buffer an area begins and ends with a chroma sample.
static void snap(double start, double length, int size, int step, int *first, int *count)
{
	double end = start + length;
	int from = (int)lround(fmin(fmax(start, 0), size) / step) * step;
	int to = end > size - 0.5 ? size : (int)lround(fmax(end, 0) / step) * step;
	if (from >= size)
		from = (size - 1) / step * step;
	if (to <= from)
		to = from + step < size ? from + step : size;
	*first = from;
	*count = to - from;
}

static PixelArea snap_area(Area area, int width, int height, int horizontal, int vertical)
{
	PixelArea out;
	snap(area.x, area.width, width, horizontal, &out.x, &out.width);
	snap(area.y, area.height, height, vertical, &out.y, &out.height);
	return out;
}

#pragma mark - Pixels

typedef enum {
	Native, Interleaved, Packed422, HighBits, Luma, CopyOnly
} Packing;

typedef struct {
	OSType type;
	enum AVPixelFormat av;
	Packing packing;
	int horizontal, vertical;
	bool fullRange;
} Format;

// QUIRK: these formats can all be transferred to one another, including at a different size.
// v408 supports an identity copy. Black-box observation on macOS 27.3 (tier 2).
// Test: test_transfer_formats_27.
static const Format formats[] = {
	{ kCVPixelFormatType_32BGRA, AV_PIX_FMT_BGRA, Native, 1, 1, true },
	{ kCVPixelFormatType_32ARGB, AV_PIX_FMT_ARGB, Native, 1, 1, true },
	{ kCVPixelFormatType_24RGB, AV_PIX_FMT_RGB24, Native, 1, 1, true },
	{ kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, AV_PIX_FMT_YUV420P, Interleaved, 2, 2, false },
	{ kCVPixelFormatType_420YpCbCr8BiPlanarFullRange, AV_PIX_FMT_YUV420P, Interleaved, 2, 2, true },
	{ kCVPixelFormatType_420YpCbCr8Planar, AV_PIX_FMT_YUV420P, Native, 2, 2, false },
	{ kCVPixelFormatType_420YpCbCr8PlanarFullRange, AV_PIX_FMT_YUV420P, Native, 2, 2, true },
	{ kCVPixelFormatType_422YpCbCr8, AV_PIX_FMT_YUV422P, Packed422, 2, 1, false },
	{ kCVPixelFormatType_422YpCbCr8_yuvs, AV_PIX_FMT_YUV422P, Packed422, 2, 1, false },
	{ kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, AV_PIX_FMT_YUV420P10LE, HighBits, 2, 2, false },
	{ kCVPixelFormatType_420YpCbCr10BiPlanarFullRange, AV_PIX_FMT_YUV420P10LE, HighBits, 2, 2, true },
	{ kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange, AV_PIX_FMT_YUV422P, Interleaved, 2, 1, false },
	{ kCVPixelFormatType_444YpCbCr8BiPlanarVideoRange, AV_PIX_FMT_YUV444P, Interleaved, 1, 1, false },
	{ kCVPixelFormatType_OneComponent8, AV_PIX_FMT_YUV444P, Luma, 1, 1, true },
	{ kCVPixelFormatType_4444YpCbCrA8, AV_PIX_FMT_NONE, CopyOnly, 1, 1, false },
};

static const Format *format_of(OSType type)
{
	for (size_t i = 0; i < sizeof(formats) / sizeof(*formats); i++) {
		if (formats[i].type == type)
			return &formats[i];
	}
	return NULL;
}

bool VTPixelTransferFormatSupported(OSType type)
{
	const Format *format = format_of(type);
	return format && format->packing != CopyOnly;
}

static bool rgb(const Format *format)
{
	return format->av == AV_PIX_FMT_BGRA || format->av == AV_PIX_FMT_ARGB || format->av == AV_PIX_FMT_RGB24;
}

int VTPixelTransferFormatRange(OSType type)
{
	const Format *format = format_of(type);
	return !format || rgb(format) ? AVCOL_RANGE_UNSPECIFIED :
		format->fullRange ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
}

static enum AVPixelFormat native_format(const Format *format)
{
	switch (format->packing) {
	case Interleaved:
		if (format->vertical == 2)
			return AV_PIX_FMT_NV12;
		if (format->horizontal == 2)
			return AV_PIX_FMT_NV16;
#if LIBAVUTIL_VERSION_MAJOR >= 57
		return AV_PIX_FMT_NV24;
#else
		return format->av;
#endif
	case Packed422:
		return format->type == kCVPixelFormatType_422YpCbCr8 ? AV_PIX_FMT_UYVY422 : AV_PIX_FMT_YUYV422;
	case HighBits:
		return AV_PIX_FMT_P010LE;
	case Luma:
		return AV_PIX_FMT_GRAY8;
	default:
		return format->av;
	}
}

typedef struct {
	int horizontal, vertical, bytes;
} Plane;

static int layout(const Format *format, bool native, Plane planes[3])
{
	planes[0] = (Plane) { 1, 1, 1 };
	if (rgb(format) || format->packing == CopyOnly) {
		planes[0].bytes = format->av == AV_PIX_FMT_RGB24 ? 3 : 4;
		return 1;
	}

	int bytes = format->packing == HighBits ? 2 : 1;
	planes[0].bytes = bytes;
	planes[1] = planes[2] = (Plane) { format->horizontal, format->vertical, bytes };
	if (native) {
		switch (format->packing) {
		case Luma:
			return 1;
		case Packed422:
			planes[0] = (Plane) { 2, 1, 4 };
			return 1;
		case Interleaved:
		case HighBits:
			planes[1].bytes *= 2;
			return 2;
		default:
			break;
		}
	}
	return 3;
}

typedef struct {
	uint8_t *planes[4];
	int strides[4];
	size_t size; // storage shared by the padded planes
	size_t planeSize[3];
} Pixels;

static int elements(int length, int step)
{
	return (length + step - 1) / step;
}

static uint8_t *row(const Pixels *pixels, int plane, int y)
{
	return pixels->planes[plane] + (size_t)y * pixels->strides[plane];
}

// A plane must claim all the columns that the format has in it: a caller's plane ends after its claimed part of
// the last row, and the stride alone does not say where the memory ends. direct_pixels relies on this when it sizes
// a caller-owned plane from the width of the buffer.
static bool view_pixels(Pixels *pixels, CVPixelBufferRef buffer, const Format *format, PixelArea area)
{
	Plane planes[3];
	int count = layout(format, true, planes);
	if (CVPixelBufferGetPlaneCount(buffer) != (size_t)(count == 1 ? 0 : count))
		return false;
	for (int i = 0; i < count; i++) {
		size_t stride = count == 1 ? CVPixelBufferGetBytesPerRow(buffer) : CVPixelBufferGetBytesPerRowOfPlane(buffer, i);
		uint8_t *base = count == 1 ? CVPixelBufferGetBaseAddress(buffer) : CVPixelBufferGetBaseAddressOfPlane(buffer, i);
		Plane p = planes[i];
		size_t offset = area.x / p.horizontal * p.bytes;
		size_t bytes = elements(area.width, p.horizontal) * p.bytes;
		size_t end = area.y / p.vertical + elements(area.height, p.vertical);
		if (!base || stride == 0 || stride > INT_MAX || offset + bytes > stride || end > SIZE_MAX / stride ||
			(count != 1 && (end > CVPixelBufferGetHeightOfPlane(buffer, i) ||
			elements((int)CVPixelBufferGetWidth(buffer), p.horizontal) > CVPixelBufferGetWidthOfPlane(buffer, i))))
			return false;
		pixels->planes[i] = base + (size_t)(area.y / p.vertical) * stride + offset;
		pixels->strides[i] = (int)stride;
	}
	return true;
}

// Whether libswscale can use the planes of the buffer as they are. It goes up to a block past the end of a
// plane: reading may run on into the plane that follows, writing must not.
// A caller-owned plane may end at its last active byte even when earlier rows are padded.
static bool direct_pixels(Pixels *pixels, CVPixelBufferRef buffer, const Format *format, PixelArea area, bool written)
{
	Plane planes[3];
	int count = layout(format, true, planes);
	if (area.width < ROW_BLOCK)
		return false;
	for (int i = 0; i < count; i++) {
		Plane p = planes[i];
		int bytes = elements(area.width, p.horizontal) * p.bytes;
		int block = (bytes + ROW_BLOCK - 1) / ROW_BLOCK * ROW_BLOCK;
		size_t offset = area.x / p.horizontal * p.bytes;
		size_t stride = pixels->strides[i];
		if ((uintptr_t)pixels->planes[i] % 32 || stride % 32 || offset + block > stride)
			return false;
		size_t storage = darling_cv_pixel_buffer_plane_storage(buffer, i, !written);
		if (!storage) {
			int width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
			size_t active = elements(width, p.horizontal) * p.bytes;
			size_t rows = elements(height, p.vertical);
			if (count != 1 && rows > CVPixelBufferGetHeightOfPlane(buffer, i))
				rows = CVPixelBufferGetHeightOfPlane(buffer, i);
			// Stride validates the earlier rows; the last row of external memory has only its active bytes.
			if (offset + block > active || rows - 1 > (SIZE_MAX - active) / stride)
				return false;
			storage = (rows - 1) * stride + active;
		}
		size_t start = (size_t)(area.y / p.vertical) * stride + offset;
		size_t last = (size_t)(elements(area.height, p.vertical) - 1) * stride;
		size_t end = block + ROW_BLOCK;
		if (start > storage || last > storage - start || end > storage - start - last)
			return false;
		pixels->planeSize[i] = last + end;
	}
	return true;
}

// libswscale may access bytes outside the active rectangle and requires aligned words on some hosts.
static bool padded_pixels(Pixels *pixels, uint8_t **memory, size_t *capacity, const Format *format, int width, int height, bool native)
{
	Plane planes[3];
	int count = layout(format, native, planes);
	size_t size = 0;
	for (int i = 0; i < count; i++) {
		int bytes = elements(width, planes[i].horizontal) * planes[i].bytes;
		int stride = (bytes + ROW_BLOCK - 1) / ROW_BLOCK * ROW_BLOCK + ROW_BLOCK;
		size_t rows = elements(height, planes[i].vertical);
		if (rows > (SIZE_MAX - size) / stride)
			return false;
		pixels->strides[i] = stride;
		size += rows * stride;
	}
	if (size > *capacity) {
		void *allocation;
		if (posix_memalign(&allocation, ROW_BLOCK, size) != 0)
			return false;
		free(*memory);
		*memory = allocation;
		*capacity = size;
	}
	pixels->size = size;
	uint8_t *base = *memory;
	for (int i = 0; i < count; i++) {
		pixels->planes[i] = base;
		base += (size_t)pixels->strides[i] * elements(height, planes[i].vertical);
	}
	return true;
}

static void copy_rows(const Pixels *input, const Pixels *output, int plane, int bytes, int rows)
{
	if (input->planes[plane] == output->planes[plane] && input->strides[plane] == output->strides[plane])
		return;
	if (input->strides[plane] == bytes && output->strides[plane] == bytes) {
		memmove(output->planes[plane], input->planes[plane], (size_t)bytes * rows);
		return;
	}
	for (int y = 0; y < rows; y++)
		memmove(row(output, plane, y), row(input, plane, y), bytes);
}

static void copy_pixels(const Pixels *input, const Pixels *output, const Format *format, int width, int height)
{
	Plane planes[3];
	int count = layout(format, true, planes);
	for (int i = 0; i < count; i++)
		copy_rows(input, output, i, elements(width, planes[i].horizontal) * planes[i].bytes,
			elements(height, planes[i].vertical));
}

static unsigned read_le16(const uint8_t *p)
{
	return p[0] | (unsigned)p[1] << 8;
}

static void write_le16(uint8_t *p, unsigned value)
{
	p[0] = value;
	p[1] = value >> 8;
}

static void repack(const Pixels *buffer, const Pixels *planar, const Format *format, int width, int height, bool unpack)
{
	if (format->packing == Native) {
		copy_pixels(unpack ? buffer : planar, unpack ? planar : buffer, format, width, height);
		return;
	}

	int columns = elements(width, format->horizontal), rows = elements(height, format->vertical);
	if (format->packing == Packed422) {
		int luma = format->type == kCVPixelFormatType_422YpCbCr8;
		for (int y = 0; y < height; y++) {
			uint8_t *p = row(buffer, 0, y), *l = row(planar, 0, y);
			uint8_t *u = row(planar, 1, y), *v = row(planar, 2, y);
			for (int x = 0; x < columns; x++, p += 4) {
				int right = 2 * x + 1 < width ? 2 * x + 1 : 2 * x;
				if (unpack) {
					l[2 * x] = p[luma];
					if (right != 2 * x)
						l[right] = p[luma + 2];
					u[x] = p[1 - luma];
					v[x] = p[3 - luma];
				} else {
					p[luma] = l[2 * x];
					p[luma + 2] = l[right];
					p[1 - luma] = u[x];
					p[3 - luma] = v[x];
				}
			}
		}
		return;
	}

	if (format->packing == HighBits) {
		for (int y = 0; y < height; y++) {
			uint8_t *p = row(buffer, 0, y), *l = row(planar, 0, y);
			for (int x = 0; x < width; x++, p += 2, l += 2) {
				if (unpack)
					write_le16(l, read_le16(p) >> 6);
				else
					write_le16(p, read_le16(l) << 6);
			}
		}
		for (int y = 0; y < rows; y++) {
			uint8_t *p = row(buffer, 1, y), *u = row(planar, 1, y), *v = row(planar, 2, y);
			for (int x = 0; x < columns; x++, p += 4, u += 2, v += 2) {
				if (unpack) {
					write_le16(u, read_le16(p) >> 6);
					write_le16(v, read_le16(p + 2) >> 6);
				} else {
					write_le16(p, read_le16(u) << 6);
					write_le16(p + 2, read_le16(v) << 6);
				}
			}
		}
		return;
	}

	copy_rows(unpack ? buffer : planar, unpack ? planar : buffer, 0, width, height);
	if (format->packing == Luma) {
		if (unpack) {
			for (int y = 0; y < rows; y++) {
				memset(row(planar, 1, y), 128, columns);
				memset(row(planar, 2, y), 128, columns);
			}
		}
		return;
	}

	for (int y = 0; y < rows; y++) {
		uint8_t *p = row(buffer, 1, y), *u = row(planar, 1, y), *v = row(planar, 2, y);
		if (unpack) {
			for (int x = 0; x < columns; x++) {
				u[x] = p[2 * x];
				v[x] = p[2 * x + 1];
			}
		} else {
			for (int x = 0; x < columns; x++) {
				p[2 * x] = u[x];
				p[2 * x + 1] = v[x];
			}
		}
	}
}

static void fill(uint8_t *line, int elements, int bytes, const uint8_t pattern[4])
{
	switch (bytes) {
	case 1:
		memset(line, pattern[0], elements);
		break;
	case 2: {
		const uint8_t repeated[] = { pattern[0], pattern[1], pattern[0], pattern[1] };
		memset_pattern4(line, repeated, (size_t)elements * bytes);
		break;
	}
	case 3:
		memset(line, 0, (size_t)elements * bytes); // RGB24 black
		break;
	case 4:
		memset_pattern4(line, pattern, (size_t)elements * bytes);
		break;
	}
}

static void black_border(const Pixels *pixels, const Format *format, PixelArea area, int width, int height)
{
	Plane planes[3];
	int count = layout(format, true, planes);

	for (int i = 0; i < count; i++) {
		Plane p = planes[i];
		uint8_t luma = format->fullRange ? 0 : 16;
		uint8_t pattern[4] = { i ? 128 : luma, i ? 128 : luma };
		if (format->av == AV_PIX_FMT_BGRA)
			pattern[3] = 255;
		else if (format->av == AV_PIX_FMT_ARGB)
			pattern[0] = 255;
		else if (format->packing == HighBits) {
			pattern[0] = pattern[2] = 0;
			pattern[1] = pattern[3] = i ? 128 : luma;
		} else if (format->packing == Packed422) {
			int y = format->type == kCVPixelFormatType_422YpCbCr8;
			pattern[y] = pattern[y + 2] = luma;
			pattern[1 - y] = pattern[3 - y] = 128;
		}
		int x = area.x / p.horizontal, y = area.y / p.vertical;
		int right = x + elements(area.width, p.horizontal), bottom = y + elements(area.height, p.vertical);
		int columns = elements(width, p.horizontal), rows = elements(height, p.vertical);
		for (int r = 0; r < y; r++)
			fill(row(pixels, i, r), columns, p.bytes, pattern);
		for (int r = y; r < bottom; r++) {
			fill(row(pixels, i, r), x, p.bytes, pattern);
			fill(row(pixels, i, r) + (size_t)right * p.bytes, columns - right, p.bytes, pattern);
		}
		for (int r = bottom; r < rows; r++)
			fill(row(pixels, i, r), columns, p.bytes, pattern);
	}
}

// The caller holds the base address lock.
bool VTPixelTransferFillBlack(CVPixelBufferRef buffer)
{
	const Format *format = format_of(CVPixelBufferGetPixelFormatType(buffer));
	size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
	if (!format || format->packing == CopyOnly || !width || !height || width > INT_MAX / 8 || height > INT_MAX / 8)
		return false;
	PixelArea canvas = { 0, 0, (int)width, (int)height };
	Pixels pixels = { 0 };
	if (!view_pixels(&pixels, buffer, format, canvas))
		return false;
	black_border(&pixels, format, (PixelArea) { 0, 0, 0, 0 }, canvas.width, canvas.height);
	return true;
}

static struct SwsContext *create_scaler(const Conversion *c)
{
	struct SwsContext *scaler = sws_alloc_context();
	if (scaler == NULL)
		return NULL;
	// These flags give every converted value within half a level; without the chroma ones a picture that is converted
	// to RGB has half the colour resolution, and one from RGB takes longer.
	int result = av_opt_set_int(scaler, "sws_flags", SWS_AREA | SWS_FULL_CHR_H_INP | SWS_FULL_CHR_H_INT | SWS_ACCURATE_RND, 0);
	result |= av_opt_set_int(scaler, "srcw", c->sourceWidth, 0);
	result |= av_opt_set_int(scaler, "srch", c->sourceHeight, 0);
	result |= av_opt_set_int(scaler, "src_format", c->sourceFormat, 0);
	result |= av_opt_set_int(scaler, "dstw", c->width, 0);
	result |= av_opt_set_int(scaler, "dsth", c->height, 0);
	result |= av_opt_set_int(scaler, "dst_format", c->format, 0);
	// Without them here a picture that keeps its size is only copied, even when the ranges differ.
	result |= av_opt_set_int(scaler, "src_range", c->sourceFullRange, 0);
	result |= av_opt_set_int(scaler, "dst_range", c->fullRange, 0);
#if SCALER_HAS_THREADS
	int processors = av_cpu_count();
	if (c->height >= 256 && processors > 1)
		result |= av_opt_set_int(scaler, "threads", processors < 4 ? processors : 4, 0);
#endif
	if (result != 0 || sws_init_context(scaler, NULL, NULL) < 0 ||
		sws_setColorspaceDetails(scaler, sws_getCoefficients(c->sourceMatrix), c->sourceFullRange,
			sws_getCoefficients(c->matrix), c->fullRange, 0, 1 << 16, 1 << 16) < 0) {
		sws_freeContext(scaler);
		return NULL;
	}
	return scaler;
}

#if SCALER_HAS_THREADS
static void keep_memory(void *opaque, uint8_t *data)
{
}

// A frame for memory that stays with its owner. Without a buffer reference libswscale copies the picture.
static AVFrame *create_frame(const Pixels *pixels, int format, int width, int height)
{
	AVFrame *frame = av_frame_alloc();
	if (frame == NULL)
		return NULL;
	frame->format = format;
	frame->width = width;
	frame->height = height;
	for (int i = 0; i < 3 && pixels->planes[i]; i++) {
		frame->data[i] = pixels->planes[i];
		frame->linesize[i] = pixels->strides[i];
	}
	if (pixels->size) {
		frame->buf[0] = av_buffer_create(pixels->planes[0], pixels->size, keep_memory, NULL, 0);
		if (frame->buf[0] == NULL)
			av_frame_free(&frame);
	} else {
		for (int i = 0; i < 3 && pixels->planes[i]; i++) {
			frame->buf[i] = av_buffer_create(pixels->planes[i], pixels->planeSize[i], keep_memory, NULL, 0);
			if (frame->buf[i] == NULL) {
				av_frame_free(&frame);
				break;
			}
		}
	}
	return frame;
}
#endif

static bool scale(struct OpaqueVTPixelTransferSession *session, const Conversion *c, const Pixels *source, const Pixels *destination)
{
	if (session->scaler == NULL || memcmp(&session->conversion, c, sizeof(*c)) != 0) {
		if (session->scaler)
			sws_freeContext(session->scaler);
		session->scaler = create_scaler(c);
		session->conversion = *c;
	}
	if (session->scaler == NULL)
		return false;
#if SCALER_HAS_THREADS
	AVFrame *from = create_frame(source, c->sourceFormat, c->sourceWidth, c->sourceHeight);
	AVFrame *to = create_frame(destination, c->format, c->width, c->height);
	bool scaled = from && to && sws_scale_frame(session->scaler, to, from) >= 0;
	av_frame_free(&from);
	av_frame_free(&to);
	return scaled;
#else
	return sws_scale(session->scaler, (const uint8_t *const *)source->planes, source->strides, 0, c->sourceHeight,
		destination->planes, destination->strides) == c->height;
#endif
}

#pragma mark - Transfer

int VTPixelTransferColorSpace(CFTypeRef name)
{
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_709_2))
		return AVCOL_SPC_BT709;
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_2020))
		return AVCOL_SPC_BT2020_NCL;
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_SMPTE_240M_1995))
		return AVCOL_SPC_SMPTE240M;
	return AVCOL_SPC_SMPTE170M;
}

CFStringRef VTPixelTransferMatrixForColorSpace(int colorSpace)
{
	switch (colorSpace) {
	case AVCOL_SPC_BT709:
		return kCVImageBufferYCbCrMatrix_ITU_R_709_2;
	case AVCOL_SPC_BT2020_NCL:
		return kCVImageBufferYCbCrMatrix_ITU_R_2020;
	case AVCOL_SPC_SMPTE240M:
		return kCVImageBufferYCbCrMatrix_SMPTE_240M_1995;
	case AVCOL_SPC_BT470BG:
	case AVCOL_SPC_SMPTE170M:
		return kCVImageBufferYCbCrMatrix_ITU_R_601_4;
	default:
		return NULL;
	}
}

// Read an untagged YCbCr image as BT.601 unless assigning a destination matrix.
static int matrix_of(CFTypeRef name)
{
	switch (VTPixelTransferColorSpace(name)) {
	case AVCOL_SPC_BT709:
		return SWS_CS_ITU709;
	case AVCOL_SPC_BT2020_NCL:
		return SWS_CS_BT2020;
	case AVCOL_SPC_SMPTE240M:
		return SWS_CS_SMPTE240M;
	default:
		return SWS_CS_ITU601;
	}
}

static bool whole_image(PixelArea area, int width, int height)
{
	return area.x == 0 && area.y == 0 && area.width == width && area.height == height;
}

// The area filter has a finite tap count. Filter extreme reductions in passes before the final conversion.
static bool scale_image(struct OpaqueVTPixelTransferSession *session, const Conversion *conversion,
	const Format *sourceFormat, Pixels input, const Pixels *output)
{
	Conversion c = *conversion;
	bool useFilterMemory = true;
	int nextWidth = elements(c.sourceWidth, 16), nextHeight = elements(c.sourceHeight, 16);
	while (nextWidth > c.width || nextHeight > c.height) {
		Conversion step = c;
		step.width = nextWidth > c.width ? nextWidth : c.sourceWidth;
		step.height = nextHeight > c.height ? nextHeight : c.sourceHeight;
		step.format = c.sourceFormat;
		step.matrix = c.sourceMatrix;
		step.fullRange = c.sourceFullRange;
		uint8_t **memory = useFilterMemory ? &session->filterMemory : &session->inputMemory;
		size_t *capacity = useFilterMemory ? &session->filterCapacity : &session->inputCapacity;
		Pixels filtered = { 0 };
		if (!padded_pixels(&filtered, memory, capacity, sourceFormat, step.width, step.height, false) ||
			!scale(session, &step, &input, &filtered))
			return false;
		input = filtered;
		useFilterMemory = !useFilterMemory;
		c.sourceWidth = step.width;
		c.sourceHeight = step.height;
		nextWidth = elements(c.sourceWidth, 16);
		nextHeight = elements(c.sourceHeight, 16);
	}
	return scale(session, &c, &input, output);
}

static bool scale_pixels(struct OpaqueVTPixelTransferSession *session, const Conversion *conversion,
	CVPixelBufferRef source, const Format *from, PixelArea sourceArea, Pixels input,
	CVPixelBufferRef destination, const Format *to, PixelArea area, Pixels output)
{
	Conversion c = *conversion;
	bool singlePass = elements(c.sourceWidth, 16) <= c.width && elements(c.sourceHeight, 16) <= c.height;
	bool sourceNative = from->packing == Native, destinationNative = to->packing == Native;
	// Planar YCbCr keeps range and matrix conversions on the same path for all layouts.
	if (singlePass && (rgb(from) || rgb(to) ||
		(c.sourceFullRange == c.fullRange && c.sourceMatrix == c.matrix))) {
		enum AVPixelFormat src = native_format(from), dst = native_format(to);
		if (src != from->av && c.sourceWidth % from->horizontal == 0 && c.sourceHeight % from->vertical == 0 &&
			sws_isSupportedInput(src)) {
			c.sourceFormat = src;
			sourceNative = true;
		}
		if (dst != to->av && c.width % to->horizontal == 0 && c.height % to->vertical == 0 &&
			sws_isSupportedOutput(dst)) {
			c.format = dst;
			destinationNative = true;
		}
	}

	Pixels paddedInput = { 0 }, paddedOutput = { 0 };
	bool copyInput = !sourceNative || !singlePass || source == destination || !direct_pixels(&input, source, from, sourceArea, false);
	bool copyOutput = !destinationNative || !direct_pixels(&output, destination, to, area, true);
	if (copyInput) {
		if (!padded_pixels(&paddedInput, &session->inputMemory, &session->inputCapacity, from, c.sourceWidth, c.sourceHeight, sourceNative))
			return false;
		if (sourceNative)
			copy_pixels(&input, &paddedInput, from, c.sourceWidth, c.sourceHeight);
		else
			repack(&input, &paddedInput, from, c.sourceWidth, c.sourceHeight, true);
	}
	if (copyOutput && !padded_pixels(&paddedOutput, &session->outputMemory, &session->outputCapacity,
		to, c.width, c.height, destinationNative))
		return false;
	if (!scale_image(session, &c, from, copyInput ? paddedInput : input, copyOutput ? &paddedOutput : &output))
		return false;
	if (copyOutput) {
		if (destinationNative)
			copy_pixels(&paddedOutput, &output, to, c.width, c.height);
		else
			repack(&output, &paddedOutput, to, c.width, c.height, false);
	}
	return true;
}

static bool transfer_pixels(struct OpaqueVTPixelTransferSession *session, const Conversion *c,
	CVPixelBufferRef source, const Format *from, PixelArea sourceArea,
	CVPixelBufferRef destination, const Format *to, PixelArea area, PixelArea canvas)
{
	Pixels input = { 0 }, output = { 0 }, full = { 0 };
	bool whole = whole_image(area, canvas.width, canvas.height);
	if (!view_pixels(&input, source, from, sourceArea) || !view_pixels(&output, destination, to, area) ||
		(!whole && !view_pixels(&full, destination, to, canvas)))
		return false;

	bool sameSamples = c->sourceWidth == c->width && c->sourceHeight == c->height &&
		c->sourceFullRange == c->fullRange && c->sourceMatrix == c->matrix;
	if (sameSamples && from == to &&
		(source != destination || (sourceArea.x == area.x && sourceArea.y == area.y))) {
		copy_pixels(&input, &output, to, c->width, c->height);
	} else if (sameSamples && c->sourceFormat == c->format &&
		from->packing == Interleaved && to->packing == Native) {
		repack(&input, &output, from, c->width, c->height, true);
	} else if (sameSamples && c->sourceFormat == c->format &&
		from->packing == Native && to->packing == Interleaved) {
		repack(&output, &input, to, c->width, c->height, false);
	} else if (!scale_pixels(session, c, source, from, sourceArea, input, destination, to, area, output)) {
		return false;
	}
	if (!whole)
		black_border(&full, to, area, canvas.width, canvas.height);
	return true;
}

static void attach(CVPixelBufferRef buffer, CFStringRef key, CFTypeRef value)
{
	if (value)
		CVBufferSetAttachment(buffer, key, value, kCVAttachmentMode_ShouldPropagate);
	else
		CVBufferRemoveAttachment(buffer, key);
}

static OSStatus transfer(struct OpaqueVTPixelTransferSession *session, CVPixelBufferRef source, CVPixelBufferRef destination)
{
	CFDictionaryRef properties = session->properties;
	size_t w = CVPixelBufferGetWidth(destination), h = CVPixelBufferGetHeight(destination);
	size_t sw = CVPixelBufferGetWidth(source), sh = CVPixelBufferGetHeight(source);
	// Leave room for packed pixels, chroma rounding and the padded row stride.
	if (!w || !h || !sw || !sh || w > INT_MAX / 8 || h > INT_MAX / 8 || sw > INT_MAX / 8 || sh > INT_MAX / 8)
		return kVTPixelTransferNotSupportedErr;
	int width = (int)w, height = (int)h, sourceWidth = (int)sw, sourceHeight = (int)sh;
	const Format *sourceFormat = format_of(CVPixelBufferGetPixelFormatType(source));
	const Format *format = format_of(CVPixelBufferGetPixelFormatType(destination));
	// GUESS: refuse unidentified layouts, even for an identity transfer.
	if (!sourceFormat || !format)
		return kVTPixelTransferNotSupportedErr;
	if ((sourceFormat->packing == CopyOnly || format->packing == CopyOnly) &&
		(sourceFormat != format || width != sourceWidth || height != sourceHeight))
		return kVTPixelTransferNotSupportedErr;
	Conversion c = { 0 };
	c.sourceFormat = sourceFormat->av;
	c.format = format->av;
	c.sourceFullRange = sourceFormat->fullRange;
	c.fullRange = format->fullRange;

	// QUIRK: only both together, the primaries and the transfer function, on a source that has both, ask for a
	// conversion of the colours; one alone changes nothing, neither the pixels nor the attachments. Not documented.
	// Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: test_color_properties in the file above.
	CFTypeRef primaries = CVBufferGetAttachment(source, kCVImageBufferColorPrimariesKey, NULL);
	CFTypeRef function = CVBufferGetAttachment(source, kCVImageBufferTransferFunctionKey, NULL);
	CFTypeRef wantedPrimaries = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationColorPrimaries);
	CFTypeRef wantedFunction = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationTransferFunction);
	if (primaries && function && wantedPrimaries && wantedFunction &&
		(!CFEqual(primaries, wantedPrimaries) || !CFEqual(function, wantedFunction)))
		return kVTPixelTransferNotSupportedErr; // libswscale does not convert colours

	// The areas, and what describes them on the destination
	CFTypeRef mode = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_ScalingMode);
	CFTypeRef sourceAperture = CVBufferGetAttachment(source, kCVImageBufferCleanApertureKey, NULL);
	CFTypeRef sourceAspect = CVBufferGetAttachment(source, kCVImageBufferPixelAspectRatioKey, NULL);
	CFTypeRef aperture = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationCleanAperture);
	CFTypeRef aspect = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationPixelAspectRatio);
	bool crop = mode && CFEqual(mode, kVTScalingMode_CropSourceToCleanAperture);
	bool letterbox = mode && CFEqual(mode, kVTScalingMode_Letterbox), trim = mode && CFEqual(mode, kVTScalingMode_Trim);
	Area from = { 0, 0, sourceWidth, sourceHeight }, to = { 0, 0, width, height };
	double v[4];

	if (crop || letterbox || trim) {
		from = clean_area(sourceAperture, sourceWidth, sourceHeight);
		to = clean_area(aperture, width, height);
		if (aspect == NULL && !crop)
			aspect = sourceAspect;
		if (!crop) {
			double shape = from.width / from.height; // of the image in pixels of the destination
			if (aspect_ratio(sourceAspect, v))
				shape *= v[0] / v[1];
			if (aspect_ratio(aspect, v))
				shape *= v[1] / v[0];
			bool tooWide = to.width / to.height > shape;
			Area *cut = letterbox ? &to : &from;
			double factor = tooWide ? shape * to.height / to.width : to.width / to.height / shape;
			if (tooWide == letterbox) {
				cut->x += cut->width * (1 - factor) / 2;
				cut->width *= factor;
			} else {
				cut->y += cut->height * (1 - factor) / 2;
				cut->height *= factor;
			}
		}
		if (aperture)
			CFRetain(aperture);
		if (aspect)
			CFRetain(aspect);
	} else {
		const CFStringRef apertureKeys[] = { kCVImageBufferCleanApertureWidthKey, kCVImageBufferCleanApertureHeightKey,
			kCVImageBufferCleanApertureHorizontalOffsetKey, kCVImageBufferCleanApertureVerticalOffsetKey };
		const CFStringRef aspectKeys[] = { kCVImageBufferPixelAspectRatioHorizontalSpacingKey, kCVImageBufferPixelAspectRatioVerticalSpacingKey };
		aperture = NULL;
		aspect = NULL;
		if (clean_aperture(sourceAperture, v)) {
			for (int i = 0; i < 4; i++)
				v[i] *= i & 1 ? (double)height / sourceHeight : (double)width / sourceWidth;
			aperture = create_numbers(apertureKeys, v, 4);
		}
		if (aspect_ratio(sourceAspect, v) && v[0] < (double)INT64_MAX && v[1] < (double)INT64_MAX) {
			int64_t a = llround(v[0]), b = llround(v[1]);
			int64_t horizontal = (int64_t)sourceWidth * height, vertical = (int64_t)width * sourceHeight;
			if (a <= INT64_MAX / horizontal && b <= INT64_MAX / vertical) {
				a *= horizontal;
				b *= vertical;
				int64_t x = a, y = b;
				while (y != 0) {
					int64_t rest = x % y;
					x = y;
					y = rest;
				}
				v[0] = x ? a / x : 1;
				v[1] = x ? b / x : 1;
				aspect = create_numbers(aspectKeys, v, 2);
			}
		}
	}

	// QUIRK: untagged RGB converted to YCbCr gets BT.709 by default.
	// Black-box observation on macOS 27.3 (tier 2). Test: test_transfer_formats_27.
	CFTypeRef sourceMatrix = CVBufferCopyAttachment(source, kCVImageBufferYCbCrMatrixKey, NULL);
	CFTypeRef matrix = sourceMatrix;
	if (!rgb(format) && format->packing != CopyOnly) {
		CFTypeRef wanted = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix);
		if (wanted)
			matrix = wanted;
		else if (matrix == NULL && rgb(sourceFormat))
			matrix = kCVImageBufferYCbCrMatrix_ITU_R_709_2;
		c.matrix = matrix_of(matrix);
	} else {
		c.matrix = SWS_CS_DEFAULT;
	}
	c.sourceMatrix = rgb(sourceFormat) ? SWS_CS_DEFAULT :
		sourceMatrix || rgb(format) ? matrix_of(sourceMatrix) : c.matrix;

	OSStatus status = kVTPixelTransferNotSupportedErr;
	PixelArea sourceArea = snap_area(from, sourceWidth, sourceHeight, sourceFormat->horizontal, sourceFormat->vertical);
	PixelArea area = snap_area(to, width, height, format->horizontal, format->vertical);
	c.sourceWidth = sourceArea.width;
	c.sourceHeight = sourceArea.height;
	c.width = area.width;
	c.height = area.height;
	if (format->packing == CopyOnly) {
		if (!whole_image(sourceArea, sourceWidth, sourceHeight) || !whole_image(area, width, height))
			goto done;
		c.sourceMatrix = c.matrix;
	}
	if (CVPixelBufferLockBaseAddress(destination, 0) == kCVReturnSuccess) {
		if (source == destination || CVPixelBufferLockBaseAddress(source, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess) {
			PixelArea canvas = { 0, 0, width, height };
			if (transfer_pixels(session, &c, source, sourceFormat, sourceArea, destination, format, area, canvas))
				status = noErr;
			if (source != destination)
				CVPixelBufferUnlockBaseAddress(source, kCVPixelBufferLock_ReadOnly);
		}
		CVPixelBufferUnlockBaseAddress(destination, 0);
	}

	if (status == noErr) {
		// QUIRK: attachments of the destination that the source has no value for stay, though the documentation says that
		// all are removed. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: test_attachments.
		const CFStringRef colors[] = { kCVImageBufferColorPrimariesKey, kCVImageBufferTransferFunctionKey, kCVImageBufferICCProfileKey };
		CVBufferPropagateAttachments(source, destination);
		for (size_t i = 0; i < sizeof(colors) / sizeof(*colors); i++) {
			CFTypeRef value = CVBufferCopyAttachment(source, colors[i], NULL);
			if (value) {
				attach(destination, colors[i], value);
				CFRelease(value);
			}
		}
		if (matrix)
			attach(destination, kCVImageBufferYCbCrMatrixKey, matrix);
		if (crop || letterbox || trim || aperture)
			attach(destination, kCVImageBufferCleanApertureKey, aperture);
		if (crop || letterbox || trim || aspect)
			attach(destination, kCVImageBufferPixelAspectRatioKey, aspect);
		if (!rgb(sourceFormat) && rgb(format) && c.format != AV_PIX_FMT_RGB24)
			attach(destination, kCVImageBufferAlphaChannelIsOpaque, kCFBooleanTrue);
	}
done:
	if (sourceMatrix)
		CFRelease(sourceMatrix);
	if (aperture)
		CFRelease(aperture);
	if (aspect)
		CFRelease(aspect);
	return status;
}

OSStatus VTPixelTransferSessionTransferImage(VTPixelTransferSessionRef session, CVPixelBufferRef sourceBuffer,
	CVPixelBufferRef destinationBuffer)
{
	if (session == NULL || CFGetTypeID(session) != VTPixelTransferSessionGetTypeID())
		return kVTInvalidSessionErr;
	if (sourceBuffer == NULL || destinationBuffer == NULL)
		return kVTParameterErr;

	pthread_mutex_lock(&session->lock);
	OSStatus status = session->invalidated ? kVTInvalidSessionErr : transfer(session, sourceBuffer, destinationBuffer);
	pthread_mutex_unlock(&session->lock);
	return status;
}
