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
#include <CoreFoundation/CFRuntime.h>
#include <CoreVideo/CoreVideo.h>
#include <libavutil/buffer.h>
#include <libavutil/frame.h>
#include <libavutil/log.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
		"av_buffer_create", "av_frame_alloc", "av_frame_free",
#endif
		"av_log_set_callback", "av_log_set_level", "av_opt_set_int",
	};
	static const char *const scale[] = {
#if SCALER_HAS_THREADS
		"sws_scale_frame",
#else
		"sws_scale",
#endif
		"sws_alloc_context", "sws_freeContext", "sws_getCoefficients", "sws_init_context", "sws_setColorspaceDetails",
	};

	return (darling_avutil_available() || darling_avutil_available_for(util, sizeof(util) / sizeof(*util))) &&
		(darling_swscale_available() || darling_swscale_available_for(scale, sizeof(scale) / sizeof(*scale)));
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

CFTypeID VTPixelTransferSessionGetTypeID(void)
{
	static CFTypeID type;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		type = _CFRuntimeRegisterClass(&VTPixelTransferSessionClass);
	});
	return type;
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
		if (number == NULL || CFGetTypeID(number) != CFNumberGetTypeID() || !CFNumberGetValue(number, kCFNumberDoubleType, &out[i]))
			return false;
	}
	return true;
}

static CFDictionaryRef create_numbers(const CFStringRef *keys, const double *values, int count)
{
	CFNumberRef boxed[4];
	for (int i = 0; i < count; i++) {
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

static PixelArea snap_area(Area area, int width, int height, int step)
{
	PixelArea out;
	snap(area.x, area.width, width, step, &out.x, &out.width);
	snap(area.y, area.height, height, step, &out.y, &out.height);
	return out;
}

#pragma mark - Pixels

typedef struct {
	uint8_t *planes[4];
	int strides[4];
	uint8_t *copy; // the memory of the planes when they are not those of the buffer
} Pixels;

static int row_bytes(int format, int width, int plane)
{
	return format == AV_PIX_FMT_BGRA ? width * 4 : plane == 0 ? width : (width + 1) / 2 * 2;
}

static int row_count(int height, int plane)
{
	return plane == 0 ? height : (height + 1) / 2;
}

// The part of a locked buffer that is read or written. When libswscale would touch memory behind the buffer or behind
// this part of a row, which a caller's own memory has no room for, it is a copy with room.
static bool open_pixels(Pixels *pixels, CVPixelBufferRef buffer, PixelArea area, int format, bool isSource, bool mustCopy)
{
	int planes = format == AV_PIX_FMT_BGRA ? 1 : 2, strides[2] = { 0 };
	size_t size = 0;
	bool copy = mustCopy || (isSource && format == AV_PIX_FMT_BGRA && area.width < ROW_BLOCK);

	memset(pixels, 0, sizeof(*pixels));
	for (int i = 0; i < planes; i++) {
		uint8_t *base = planes == 1 ? CVPixelBufferGetBaseAddress(buffer) : CVPixelBufferGetBaseAddressOfPlane(buffer, i);
		int stride = (int)(planes == 1 ? CVPixelBufferGetBytesPerRow(buffer) : CVPixelBufferGetBytesPerRowOfPlane(buffer, i));
		int offset = planes == 1 ? area.x * 4 : area.x, bytes = row_bytes(format, area.width, i);
		int block = (bytes + ROW_BLOCK - 1) / ROW_BLOCK * ROW_BLOCK;
		if (base == NULL)
			return false;
		pixels->planes[i] = base + (size_t)(i ? area.y / 2 : area.y) * stride + offset;
		pixels->strides[i] = stride;
		copy |= offset + block > stride;
		strides[i] = block + ROW_BLOCK;
		size += (size_t)strides[i] * row_count(area.height, i);
	}
	if (!copy)
		return true;

	uint8_t *memory = malloc(size);
	if (memory == NULL)
		return false;
	pixels->copy = memory;
	for (int i = 0; i < planes; i++) {
		if (isSource) {
			for (int y = 0; y < row_count(area.height, i); y++)
				memcpy(memory + (size_t)y * strides[i], pixels->planes[i] + (size_t)y * pixels->strides[i], row_bytes(format, area.width, i));
		}
		pixels->planes[i] = memory;
		pixels->strides[i] = strides[i];
		memory += (size_t)strides[i] * row_count(area.height, i);
	}
	return true;
}

// Fills a rectangle of a plane, whose elements have this size.
static void fill(uint8_t *plane, size_t stride, int x, int y, int width, int height, const uint8_t pattern[4], int size)
{
	for (int row = y; width > 0 && row < y + height; row++)
		memset_pattern4(plane + row * stride + x * size, pattern, (size_t)width * size);
}

// Moves a picture that was written to a copy into the buffer, and makes what is around the picture black.
static void finish_destination(const Pixels *pixels, CVPixelBufferRef buffer, PixelArea area, int format, bool fullRange)
{
	static const uint8_t black[4] = { 0, 0, 0, 255 }, gray[4] = { 128, 128, 128, 128 }, fullLuma[4] = { 0 }, luma[4] = { 16, 16, 16, 16 };
	int planes = format == AV_PIX_FMT_BGRA ? 1 : 2;

	for (int i = 0; i < planes; i++) {
		uint8_t *base = planes == 1 ? CVPixelBufferGetBaseAddress(buffer) : CVPixelBufferGetBaseAddressOfPlane(buffer, i);
		size_t stride = planes == 1 ? CVPixelBufferGetBytesPerRow(buffer) : CVPixelBufferGetBytesPerRowOfPlane(buffer, i);
		int step = i ? 2 : 1, element = planes == 1 ? 4 : step;
		const uint8_t *pattern = planes == 1 ? black : i ? gray : fullRange ? fullLuma : luma;
		int width = ((int)CVPixelBufferGetWidth(buffer) + step - 1) / step, height = ((int)CVPixelBufferGetHeight(buffer) + step - 1) / step;
		int x = area.x / step, y = area.y / step, columns = (area.width + step - 1) / step, rows = (area.height + step - 1) / step;

		if (pixels->copy) {
			for (int row = 0; row < rows; row++)
				memcpy(base + (y + row) * stride + x * element, pixels->planes[i] + (size_t)row * pixels->strides[i], (size_t)columns * element);
		}
		fill(base, stride, 0, 0, width, y, pattern, element);
		fill(base, stride, 0, y + rows, width, height - y - rows, pattern, element);
		fill(base, stride, 0, y, x, rows, pattern, element);
		fill(base, stride, x + columns, y, width - x - columns, rows, pattern, element);
	}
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
	long processors = sysconf(_SC_NPROCESSORS_ONLN);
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
	for (int i = 0; i < 2; i++) {
		frame->data[i] = pixels->planes[i];
		frame->linesize[i] = pixels->strides[i];
	}
	frame->buf[0] = av_buffer_create(pixels->planes[0], (size_t)pixels->strides[0] * height, keep_memory, NULL, 0);
	if (frame->buf[0] == NULL)
		av_frame_free(&frame);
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

static bool format_of(CVPixelBufferRef buffer, int *format, int *fullRange)
{
	OSType type = CVPixelBufferGetPixelFormatType(buffer);
	*format = type == kCVPixelFormatType_32BGRA ? AV_PIX_FMT_BGRA : AV_PIX_FMT_NV12;
	*fullRange = type != kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
	return type == kCVPixelFormatType_32BGRA || type == kCVPixelFormatType_420YpCbCr8BiPlanarFullRange ||
		type == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange;
}

// An image without a matrix, or with one that libswscale does not have, is read as ITU-R BT.601.
static int matrix_of(CFTypeRef name)
{
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_709_2))
		return SWS_CS_ITU709;
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_ITU_R_2020))
		return SWS_CS_BT2020;
	if (name && CFEqual(name, kCVImageBufferYCbCrMatrix_SMPTE_240M_1995))
		return SWS_CS_SMPTE240M;
	return SWS_CS_ITU601;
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
	int width = (int)CVPixelBufferGetWidth(destination), height = (int)CVPixelBufferGetHeight(destination);
	int sourceWidth = (int)CVPixelBufferGetWidth(source), sourceHeight = (int)CVPixelBufferGetHeight(source);
	Conversion c;
	memset(&c, 0, sizeof(c));
	if (!format_of(source, &c.sourceFormat, &c.sourceFullRange) || !format_of(destination, &c.format, &c.fullRange))
		return kVTPixelTransferNotSupportedErr;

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
		if (aspect_ratio(sourceAspect, v)) {
			int64_t a = llround(v[0]) * sourceWidth * height, b = llround(v[1]) * width * sourceHeight, x = a, y = b;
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

	// The matrix: that of the source unless the property says something else, for an RGB source without one BT.709
	CFTypeRef sourceMatrix = CVBufferCopyAttachment(source, kCVImageBufferYCbCrMatrixKey, NULL);
	CFTypeRef matrix = sourceMatrix;
	if (c.format != AV_PIX_FMT_BGRA) {
		CFTypeRef wanted = CFDictionaryGetValue(properties, kVTPixelTransferPropertyKey_DestinationYCbCrMatrix);
		if (wanted)
			matrix = wanted;
		else if (matrix == NULL && c.sourceFormat == AV_PIX_FMT_BGRA)
			matrix = kCVImageBufferYCbCrMatrix_ITU_R_709_2;
		c.matrix = matrix_of(matrix);
	} else {
		c.matrix = SWS_CS_DEFAULT;
	}
	if (c.sourceFormat == AV_PIX_FMT_BGRA)
		c.sourceMatrix = SWS_CS_DEFAULT;
	else // an image without a matrix gets the name of the wanted one, and its values stay
		c.sourceMatrix = sourceMatrix || c.format == AV_PIX_FMT_BGRA ? matrix_of(sourceMatrix) : c.matrix;

	OSStatus status = kVTPixelTransferNotSupportedErr;
	PixelArea sourceArea = snap_area(from, sourceWidth, sourceHeight, c.sourceFormat == AV_PIX_FMT_BGRA ? 1 : 2);
	PixelArea area = snap_area(to, width, height, c.format == AV_PIX_FMT_BGRA ? 1 : 2);
	c.sourceWidth = sourceArea.width;
	c.sourceHeight = sourceArea.height;
	c.width = area.width;
	c.height = area.height;
	if (CVPixelBufferLockBaseAddress(destination, 0) == kCVReturnSuccess) {
		if (CVPixelBufferLockBaseAddress(source, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess) {
			Pixels input, output = { { NULL } };
			if (open_pixels(&input, source, sourceArea, c.sourceFormat, true, source == destination) &&
				open_pixels(&output, destination, area, c.format, false, false) && scale(session, &c, &input, &output)) {
				finish_destination(&output, destination, area, c.format, c.fullRange);
				status = noErr;
			}
			free(input.copy);
			free(output.copy);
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
		if (c.sourceFormat != AV_PIX_FMT_BGRA && c.format == AV_PIX_FMT_BGRA)
			attach(destination, kCVImageBufferAlphaChannelIsOpaque, kCFBooleanTrue);
	}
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
