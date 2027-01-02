/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include <ColorSync/ColorSync.h>
#include <CoreFoundation/CFRuntime.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "ICCBytes.h"
#include "ICCTransform.h"

struct StageEntry
{
	ICCStage stage;
	CFDataRef profile;
};

struct MatrixTables
{
	float contribution[3][256][3];
	uint8_t output[3][ICC_MATRIX_CODES+1];
};

struct __ColorSyncTransform
{
	CFRuntimeBase base;
	struct StageEntry* entries;
	size_t count;
	CFMutableDictionaryRef properties;
	CFArrayRef sequence;
	struct MatrixTables* fast;
	ICCFastLut* fastLut;
	bool extended, sourcePCS, destinationPCS;
	bool matrixPrepared, lutPrepared;
};

static pthread_mutex_t propertyLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t prepareLock = PTHREAD_MUTEX_INITIALIZER;

static void transformFinalize(CFTypeRef object)
{
	struct __ColorSyncTransform* transform = (struct __ColorSyncTransform*)object;
	for (size_t i = 0; i < transform->count; i++)
		if (transform->entries[i].profile)
			CFRelease(transform->entries[i].profile);
	free(transform->entries);
	free(transform->fast);
	if (transform->fastLut)
	{
		free(transform->fastLut->points);
		free(transform->fastLut);
	}
	if (transform->properties)
		CFRelease(transform->properties);
	if (transform->sequence)
		CFRelease(transform->sequence);
}

static const CFRuntimeClass transformClass = {
	.className = "ColorSyncTransform",
	.finalize = transformFinalize,
};

static CFTypeID transformType;
static pthread_once_t transformOnce = PTHREAD_ONCE_INIT;

static void registerTransform(void)
{
	transformType = _CFRuntimeRegisterClass(&transformClass);
}

CFTypeID ColorSyncTransformGetTypeID(void)
{
	pthread_once(&transformOnce, registerTransform);
	return transformType;
}

static bool isTransform(ColorSyncTransformRef transform)
{
	return transform && CFGetTypeID(transform) == ColorSyncTransformGetTypeID();
}

static bool matching(CFTypeRef a, CFTypeRef b)
{
	return a && CFEqual(a, b);
}

static CFTypeRef option(CFDictionaryRef options, CFStringRef key)
{
	return options ? CFDictionaryGetValue(options, key) : NULL;
}

static bool flag(CFDictionaryRef options, CFStringRef key)
{
	return matching(option(options, key), kCFBooleanTrue);
}

static CFStringRef spaceName(uint32_t space)
{
	switch (space)
	{
	case ICC_RGB: return kColorSyncSigRgbData;
	case ICC_GRAY: return kColorSyncSigGrayData;
	case ICC_CMYK: return kColorSyncSigCmykData;
	case ICC_LAB: return kColorSyncSigLabData;
	case ICC_XYZ: return kColorSyncSigXYZData;
	default: return NULL;
	}
}

static bool makeStages(struct __ColorSyncTransform* transform, CFArrayRef sequence, bool bpc)
{
	struct StageEntry* entries = transform->entries;
	size_t count = transform->count;
	bool previousPCS = false;
	for (size_t i = 0; i < count; i++)
	{
		CFDictionaryRef info = CFArrayGetValueAtIndex(sequence, (CFIndex)i);
		if (!info || CFGetTypeID(info) != CFDictionaryGetTypeID())
			return false;
		CFDataRef data = ColorSyncProfileCopyData((ColorSyncProfileRef)option(info, kColorSyncProfile), NULL);
		if (!data)
			return false;
		entries[i].profile = data;
		const uint8_t* bytes = CFDataGetBytePtr(data);
		size_t length = CFDataGetLength(data);
		if (!ICCProfileValidate(bytes, length))
			return false;

		const uint32_t klass = ICCRead32(bytes + 12);
		ICCDirection direction;
		const CFTypeRef tag = option(info, kColorSyncTransformTag);
		if (!tag)
		{
			if (klass == ICC_LINK)
				direction = ICCDeviceToDevice;
			else if (klass == ICC_ABSTRACT)
				direction = ICCPCSToPCS;
			else
				direction = previousPCS ? ICCPCSToDevice : ICCDeviceToPCS;
		}
		else if (matching(tag, kColorSyncTransformDeviceToPCS))
			direction = ICCDeviceToPCS;
		else if (matching(tag, kColorSyncTransformPCSToDevice))
			direction = ICCPCSToDevice;
		else if (matching(tag, kColorSyncTransformPCSToPCS))
			direction = ICCPCSToPCS;
		else if (matching(tag, kColorSyncTransformDeviceToDevice))
			direction = ICCDeviceToDevice;
		else if (matching(tag, kColorSyncTransformGamutCheck) && i + 1 == count)
			direction = ICCGamutCheck;
		else
			return false;

		ICCIntent intent = ICCUseHeader;
		const CFTypeRef value = option(info, kColorSyncRenderingIntent);
		if (matching(value, kColorSyncRenderingIntentPerceptual))
			intent = ICCPerceptual;
		else if (matching(value, kColorSyncRenderingIntentRelative))
			intent = ICCRelative;
		else if (matching(value, kColorSyncRenderingIntentSaturation))
			intent = ICCSaturation;
		else if (matching(value, kColorSyncRenderingIntentAbsolute))
			intent = ICCAbsolute;
		else if (value && !matching(value, kColorSyncRenderingIntentUseProfileHeader))
			return false;

		ICCStage* stage = &entries[i].stage;
		if (!ICCMakeStage(stage, bytes, length, direction, intent))
			return false;
		bool inputPCS = direction == ICCPCSToDevice || direction == ICCPCSToPCS || direction == ICCGamutCheck;
		if (i && (previousPCS != inputPCS ||
			(!inputPCS && entries[i-1].stage.destination != stage->source)))
			return false;
		if (!i)
			transform->sourcePCS = inputPCS;
		if (i && direction == ICCPCSToDevice && (bpc || flag(info, kColorSyncBlackPointCompensation)))
		{
			ICCStage forward;
			if (ICCMakeStage(&forward, bytes, length, ICCDeviceToPCS, intent))
				ICCEnableBPC(&entries[i-1].stage, &forward, stage);
		}
		previousPCS = direction == ICCDeviceToPCS || direction == ICCPCSToPCS;
	}
	transform->destinationPCS = previousPCS;
	return true;
}

ColorSyncTransformRef ColorSyncTransformCreate(CFArrayRef sequence, CFDictionaryRef options)
{
	if (!sequence || CFGetTypeID(sequence) != CFArrayGetTypeID() ||
		(options && CFGetTypeID(options) != CFDictionaryGetTypeID()))
		return NULL;
	const CFIndex count = CFArrayGetCount(sequence);
	if (count < 1 || (size_t)count > SIZE_MAX / sizeof(struct StageEntry))
		return NULL;
	struct __ColorSyncTransform* transform = (struct __ColorSyncTransform*)_CFRuntimeCreateInstance(
		NULL, ColorSyncTransformGetTypeID(), sizeof *transform - sizeof(CFRuntimeBase), NULL);
	if (!transform)
		return NULL;
	transform->entries = calloc((size_t)count, sizeof *transform->entries);
	transform->properties = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableArrayRef snapshot = CFArrayCreateMutable(NULL, count, &kCFTypeArrayCallBacks);
	if (!transform->entries || !transform->properties || !snapshot)
	{
		if (snapshot)
			CFRelease(snapshot);
		CFRelease(transform);
		return NULL;
	}
	for (CFIndex i = 0; i < count; i++)
	{
		CFTypeRef entry = CFArrayGetValueAtIndex(sequence, i);
		CFDictionaryRef copy = entry && CFGetTypeID(entry) == CFDictionaryGetTypeID() ?
			CFDictionaryCreateCopy(NULL, entry) : NULL;
		if (!copy)
		{
			CFRelease(snapshot);
			CFRelease(transform);
			return NULL;
		}
		CFArrayAppendValue(snapshot, copy);
		CFRelease(copy);
	}
	transform->sequence = CFArrayCreateCopy(NULL, snapshot);
	CFRelease(snapshot);
	if (!transform->sequence)
	{
		CFRelease(transform);
		return NULL;
	}
	transform->count = (size_t)count;
	transform->extended = flag(options, kColorSyncExtendedRange);
	if (!makeStages(transform, transform->sequence, flag(options, kColorSyncBlackPointCompensation)))
	{
		CFRelease(transform);
		return NULL;
	}

	const ICCStage* first = &transform->entries[0].stage;
	const ICCStage* last = &transform->entries[count-1].stage;
	CFDictionarySetValue(transform->properties, kColorSyncTransformSrcSpace, spaceName(first->source));
	CFDictionarySetValue(transform->properties, kColorSyncTransformDstSpace, spaceName(last->destination));
	return transform;
}

CFArrayRef ColorSyncTransformGetProfileSequence(ColorSyncTransformRef transform)
{
	// An owned snapshot inside the transform preserves the original profile references.
	return isTransform(transform) ? transform->sequence : NULL;
}

static const struct MatrixTables* matrixTables(ColorSyncTransformRef transform)
{
	pthread_mutex_lock(&prepareLock);
	if (!transform->matrixPrepared)
	{
		transform->matrixPrepared = true;
		struct MatrixTables* tables = malloc(sizeof *tables);
		float input[3][256], matrix[3][3];
		if (tables && ICCFastMatrix(&transform->entries[0].stage, &transform->entries[1].stage,
			input, matrix, tables->output))
		{
			for (unsigned s = 0; s < 3; s++)
				for (unsigned i = 0; i < 256; i++)
					for (unsigned d = 0; d < 3; d++)
						tables->contribution[s][i][d] = input[s][i]*matrix[d][s]*ICC_MATRIX_CODES;
			transform->fast = tables;
		}
		else
			free(tables);
	}
	const struct MatrixTables* result = transform->fast;
	pthread_mutex_unlock(&prepareLock);
	return result;
}

static const ICCFastLut* lutTables(ColorSyncTransformRef transform)
{
	pthread_mutex_lock(&prepareLock);
	if (!transform->lutPrepared)
	{
		transform->lutPrepared = true;
		ICCFastLut* fast = malloc(sizeof *fast);
		if (fast && ICCPrepareFastLut(fast, &transform->entries[0].stage, &transform->entries[1].stage))
			transform->fastLut = fast;
		else
			free(fast);
	}
	const ICCFastLut* result = transform->fastLut;
	pthread_mutex_unlock(&prepareLock);
	return result;
}

static CFArrayRef copyFragment(ColorSyncTransformRef transform, CFTypeRef key, CFDictionaryRef options);

CFTypeRef ColorSyncTransformCopyProperty(ColorSyncTransformRef transform, CFTypeRef key, CFDictionaryRef options)
{
	(void)options;
	if (!isTransform(transform) || !key)
		return NULL;
	pthread_mutex_lock(&propertyLock);
	CFTypeRef value = CFDictionaryGetValue(transform->properties, key);
	if (value)
		CFRetain(value);
	pthread_mutex_unlock(&propertyLock);
	if (!value && (matching(key, kColorSyncTransformSimplifiedConversionData) ||
		matching(key, kColorSyncTransformParametricConversionData) || matching(key, kColorSyncTransformFullConversionData)))
		value = copyFragment(transform, key, options);
	return value;
}

void ColorSyncTransformSetProperty(ColorSyncTransformRef transform, CFTypeRef key, CFTypeRef value)
{
	if (!isTransform(transform) || !key || key == (CFTypeRef)transform || value == (CFTypeRef)transform || matching(key, kColorSyncTransformSrcSpace) ||
		matching(key, kColorSyncTransformDstSpace))
		return;
	pthread_mutex_lock(&propertyLock);
	if (value)
		CFDictionarySetValue(transform->properties, key, value);
	else
		CFDictionaryRemoveValue(transform->properties, key);
	pthread_mutex_unlock(&propertyLock);
}

typedef struct {
	ColorSyncDataDepth depth;
	unsigned bytes, channels, alpha, colorOffset, pixelBytes;
	bool skip, premultiplied, little, floating, zeroPadding;
	size_t rowBytes, usedBytes;
} PixelFormat;

// QUIRK: the unlabelled depth value 6 uses binary32, even with a nonidentity
// transform. Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_pixels.
enum { ICCDepthFloatAlias = 6 };

static bool makeFormat(PixelFormat* format, ColorSyncDataDepth depth, ColorSyncDataLayout layout,
	unsigned channels, size_t width, size_t height, size_t rowBytes, bool output)
{
	if (depth == ICCDepthFloatAlias)
		depth = kColorSync32BitFloat;
	*format = (PixelFormat){ .depth = depth, .channels = channels, .rowBytes = rowBytes };
	unsigned alpha = layout & kColorSyncAlphaInfoMask;
	unsigned byteOrder = layout & kColorSyncByteOrderMask;
	if (layout & ~(kColorSyncAlphaInfoMask | kColorSyncByteOrderMask) || alpha > kColorSyncAlphaNoneSkipFirst)
		return false;
	format->alpha = alpha;
	format->colorOffset = alpha == kColorSyncAlphaFirst || alpha == kColorSyncAlphaPremultipliedFirst ||
		alpha == kColorSyncAlphaNoneSkipFirst;
	format->skip = alpha == kColorSyncAlphaNoneSkipFirst || alpha == kColorSyncAlphaNoneSkipLast;
	format->premultiplied = alpha == kColorSyncAlphaPremultipliedFirst || alpha == kColorSyncAlphaPremultipliedLast;
	switch (depth)
	{
	case kColorSync1BitGamut:
		if (!output || channels != 1 || layout)
			return false;
		format->usedBytes = width/8 + (width%8 != 0);
		break;
	case kColorSync8BitInteger: format->bytes = 1; break;
	case kColorSync16BitInteger: format->bytes = 2; break;
	case kColorSync32BitInteger: return false; // Unsupported by Convert, observed on macOS 27.3.
	case kColorSync16BitFloat: format->bytes = 2; format->floating = true; break;
	case kColorSync32BitFloat:
		if (byteOrder)
			return false;
		format->bytes = 4;
		format->floating = true;
		break;
	case kColorSync10BitInteger:
		// QUIRK: both skip-alpha layouts use the same RGB word with two high pad bits.
		// Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_pixels.
		if (channels != 3 || !format->skip)
			return false;
		format->pixelBytes = 4;
		break;
	default: return false;
	}
	if (depth != kColorSync1BitGamut)
	{
		if (!format->pixelBytes)
			format->pixelBytes = format->bytes * (channels + (alpha != 0));
		unsigned size = depth == kColorSync10BitInteger ? 4 : format->bytes;
		const uint16_t one = 1;
		switch (byteOrder)
		{
		case kColorSyncByteOrderDefault: format->little = *(const unsigned char*)&one != 0; break;
		case kColorSyncByteOrder16Little: case kColorSyncByteOrder16Big:
			if (size != 2) return false;
			format->little = byteOrder == kColorSyncByteOrder16Little;
			break;
		case kColorSyncByteOrder32Little: case kColorSyncByteOrder32Big:
			if (size != 4) return false;
			format->little = byteOrder == kColorSyncByteOrder32Little;
			break;
		default: return false;
		}
		if (width > SIZE_MAX / format->pixelBytes)
			return false;
		format->usedBytes = width * format->pixelBytes;
	}
	// QUIRK: byte, uint16 and binary16 output clear the remainder of each row.
	// Packed RGB and binary32 leave it alone. Observed on macOS 27.3 arm64, tier 2.
	// Test: ColorSyncMacCompatibility.c, test_pixels.
	format->zeroPadding = output && (depth == kColorSync8BitInteger ||
		depth == kColorSync16BitInteger || depth == kColorSync16BitFloat);
	size_t tail = format->zeroPadding ? rowBytes : format->usedBytes;
	return format->usedBytes <= rowBytes &&
		(!height || !rowBytes || height - 1 <= (SIZE_MAX - tail)/rowBytes);
}

static uint32_t loadValue(const uint8_t* p, unsigned n, bool little)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < n; i++)
		value = (value << 8) | p[little ? n-1-i : i];
	return value;
}

static void storeValue(uint8_t* p, unsigned n, bool little, uint32_t value)
{
	for (unsigned i = 0; i < n; i++)
	{
		p[little ? i : n-1-i] = (uint8_t)value;
		value >>= 8;
	}
}

static double halfToDouble(uint32_t bits)
{
	unsigned exponent = (bits >> 10) & 31;
	unsigned fraction = bits & 1023;
	double value = !exponent ? ldexp(fraction, -24) : exponent == 31 ? (fraction ? NAN : INFINITY) :
		ldexp(1024 + fraction, (int)exponent - 25);
	return bits & 0x8000 ? -value : value;
}

static uint32_t roundedEven(double value)
{
	uint32_t lower = (uint32_t)value;
	double fraction = value - lower;
	return lower + (fraction > 0.5 || (fraction == 0.5 && (lower & 1)));
}

static uint32_t doubleToHalf(double value)
{
	uint32_t sign = signbit(value) ? 0x8000 : 0;
	value = fabs(value);
	if (isnan(value))
		return sign | 0x7e00;
	if (value >= 65520)
		return sign | 0x7c00;
	if (value < 0x1p-14)
		return sign | roundedEven(ldexp(value, 24));
	int exponent;
	double mantissa = frexp(value, &exponent);
	return sign | (((uint32_t)(exponent + 13) << 10) + roundedEven(mantissa * 2048));
}

static double readSample(const uint8_t* p, const PixelFormat* f)
{
	uint32_t bits = loadValue(p, f->bytes, f->little);
	switch (f->depth)
	{
	case kColorSync8BitInteger: return bits/255.;
	case kColorSync16BitInteger: return bits/65535.;
	case kColorSync16BitFloat: return halfToDouble(bits);
	default: {
		float value;
		memcpy(&value, &bits, sizeof value);
		return value;
	}
	}
}

static uint32_t integerSample(double value, double maximum)
{
	return (uint32_t)(ICCClamp(value)*maximum + .5);
}

static void writeSample(uint8_t* p, const PixelFormat* f, double value)
{
	uint32_t bits;
	switch (f->depth)
	{
	case kColorSync8BitInteger: bits = integerSample(value, 255); break;
	case kColorSync16BitInteger: bits = integerSample(value, 65535); break;
	case kColorSync16BitFloat: bits = doubleToHalf(value); break;
	default: {
		float out = value > FLT_MAX ? INFINITY : value < -FLT_MAX ? -INFINITY : (float)value;
		memcpy(&bits, &out, sizeof bits);
		break;
	}
	}
	storeValue(p, f->bytes, f->little, bits);
}

static double loadPixel(const uint8_t* pixel, const PixelFormat* f, double values[ICC_CHANNELS])
{
	double alpha = 1;
	if (f->depth == kColorSync10BitInteger)
	{
		uint32_t word = loadValue(pixel, 4, f->little);
		for (unsigned c = 0; c < 3; c++)
			values[c] = ((word >> (20 - 10*c)) & 1023)/1023.;
	}
	else
	{
		for (unsigned c = 0; c < f->channels; c++)
			values[c] = readSample(pixel + (c + f->colorOffset)*f->bytes, f);
		if (f->alpha && !f->skip)
			alpha = readSample(pixel + (f->colorOffset ? 0 : f->channels)*f->bytes, f);
	}
	alpha = ICCClamp(alpha);
	if (f->premultiplied)
		for (unsigned c = 0; c < f->channels; c++)
			values[c] = alpha ? values[c]/alpha : 0;
	return alpha;
}

static void storePixel(uint8_t* row, size_t index, const PixelFormat* f, double values[ICC_CHANNELS], double alpha)
{
	uint8_t* pixel = row + index*f->pixelBytes;
	if (f->depth == kColorSync1BitGamut)
	{
		uint8_t mask = (uint8_t)(0x80 >> (index%8));
		if (values[0] >= 0.5)
			row[index/8] |= mask;
		else
			row[index/8] &= (uint8_t)~mask;
		return;
	}
	if (f->premultiplied)
		for (unsigned c = 0; c < f->channels; c++)
			values[c] *= alpha;
	if (f->depth == kColorSync10BitInteger)
	{
		uint32_t word = 0;
		for (unsigned c = 0; c < 3; c++)
			word |= integerSample(values[c], 1023) << (20 - 10*c);
		storeValue(pixel, 4, f->little, word);
		return;
	}
	for (unsigned c = 0; c < f->channels; c++)
	{
		uint8_t* sample = pixel + (c + f->colorOffset)*f->bytes;
		// QUIRK: byte premultiplication truncates the scaled color toward zero.
		// Observed on macOS 27.3 arm64, tier 2. Test: ColorSyncMacCompatibility.c, test_pixels.
		if (f->premultiplied && f->depth == kColorSync8BitInteger)
			*sample = (uint8_t)(ICCClamp(values[c])*255 + 1e-12);
		else
			writeSample(sample, f, values[c]);
	}
	if (f->skip && f->zeroPadding)
		memset(pixel + (f->colorOffset ? 0 : f->channels)*f->bytes, 0, f->bytes);
	if (f->alpha && !f->skip)
		writeSample(pixel + (f->colorOffset ? 0 : f->channels)*f->bytes, f, alpha);
}

static inline uint8_t lookupCode(const float lookup[4097], float value)
{
	float pos = value > 0 ? (value < 1 ? value*4096 : 4096) : 0;
	unsigned i = (unsigned)pos;
	float y = lookup[i];
	if (i < 4096)
		y += (lookup[i+1] - y)*(pos - i);
	return (uint8_t)(y + .5f);
}

static void matrixRow(const struct MatrixTables* tables, size_t width, uint8_t* dst, const uint8_t* src)
{
	for (size_t i = 0; i < width; i++)
	{
		const float* r = tables->contribution[0][src[0]];
		const float* g = tables->contribution[1][src[1]];
		const float* b = tables->contribution[2][src[2]];
		uint8_t alpha = src[3];
		for (unsigned c = 0; c < 3; c++)
		{
			float pos = r[c] + g[c] + b[c];
			pos = pos > 0 ? pos : 0;
			pos = pos < ICC_MATRIX_CODES ? pos : ICC_MATRIX_CODES;
			dst[c] = tables->output[c][(unsigned)(pos + .5f)];
		}
		dst[3] = alpha;
		dst += 4;
		src += 4;
	}
}

static inline void lerp4(float out[4], const float a[4], const float b[4], float weight)
{
	for (unsigned i = 0; i < 4; i++)
		out[i] = a[i] + (b[i] - a[i])*weight;
}

static inline void lerpCube(float out[4], const float points[][4], ICCGridCoordinate m,
	ICCGridCoordinate y, ICCGridCoordinate k)
{
	float ll[4], lh[4], hl[4], hh[4], low[4], high[4];
	lerp4(ll, points[m.low+y.low+k.low], points[m.low+y.low+k.high], k.fraction);
	lerp4(lh, points[m.low+y.high+k.low], points[m.low+y.high+k.high], k.fraction);
	lerp4(hl, points[m.high+y.low+k.low], points[m.high+y.low+k.high], k.fraction);
	lerp4(hh, points[m.high+y.high+k.low], points[m.high+y.high+k.high], k.fraction);
	lerp4(low, ll, lh, y.fraction);
	lerp4(high, hl, hh, y.fraction);
	lerp4(out, low, high, m.fraction);
}

static inline void lerpSquare(float out[4], const float points[][4], ICCGridCoordinate m, ICCGridCoordinate y)
{
	float low[4], high[4];
	lerp4(low, points[m.low+y.low], points[m.low+y.high], y.fraction);
	lerp4(high, points[m.high+y.low], points[m.high+y.high], y.fraction);
	lerp4(out, low, high, m.fraction);
}

static void lutRowFolded(const ICCFastLut* lut, size_t width, uint8_t* dst, const uint8_t* src)
{
	for (size_t i = 0; i < width; i++)
	{
		ICCGridCoordinate c = lut->coordinates[0][src[0]], m = lut->coordinates[1][src[1]];
		ICCGridCoordinate y = lut->coordinates[2][src[2]];
		const float (*points)[4] = lut->points + src[3];
		float low[4], high[4], result[4];
		lerpSquare(low, points + c.low, m, y);
		lerpSquare(high, points + c.high, m, y);
		lerp4(result, low, high, c.fraction);
		for (unsigned j = 0; j < 3; j++)
			dst[j] = lookupCode(lut->output[j], result[j]);
		dst += 3;
		src += 4;
	}
}

static void lutRow(const ICCFastLut* lut, size_t width, uint8_t* dst, const uint8_t* src)
{
	for (size_t i = 0; i < width; i++)
	{
		ICCGridCoordinate c = lut->coordinates[0][src[0]], m = lut->coordinates[1][src[1]];
		ICCGridCoordinate y = lut->coordinates[2][src[2]], k = lut->coordinates[3][src[3]];
		float low[4], high[4], result[4];
		lerpCube(low, lut->points + c.low, m, y, k);
		lerpCube(high, lut->points + c.high, m, y, k);
		lerp4(result, low, high, c.fraction);
		for (unsigned j = 0; j < 3; j++)
			dst[j] = lookupCode(lut->output[j], result[j]);
		dst += 3;
		src += 4;
	}
}

static void applyTransform(const struct __ColorSyncTransform* transform, double values[ICC_CHANNELS], bool extended)
{
	for (size_t i = 0; i < transform->count; i++)
	{
		const ICCStage* stage = &transform->entries[i].stage;
		ICCApplyStage(stage, values, values);
		if (i + 1 < transform->count && (stage->reverse || stage->link))
			for (unsigned n = 0; n < stage->outputs; n++)
				values[n] = extended && isfinite(values[n]) ? values[n] : ICCClamp(values[n]);
	}
}

static void convertRow(const struct __ColorSyncTransform* transform, size_t width, uint8_t* dst, const PixelFormat* df,
	const uint8_t* src, const PixelFormat* sf, bool extended)
{
	for (size_t i = 0; i < width; i++)
	{
		double values[ICC_CHANNELS] = {0};
		double alpha = loadPixel(src + i*sf->pixelBytes, sf, values);
		if (transform->sourcePCS)
		{
			// GUESS: floating PCS endpoints use CIE units. Integer endpoints use ICC encodings.
			ICCDecodePCS(values, transform->entries[0].stage.source, sf->floating);
		}
		else
			for (unsigned c = 0; c < sf->channels; c++)
				values[c] = extended && isfinite(values[c]) ? values[c] : ICCClamp(values[c]);
		applyTransform(transform, values, extended);
		if (transform->destinationPCS)
			ICCEncodePCS(values, transform->entries[transform->count-1].stage.destination, df->floating);
		else if (!extended)
			for (unsigned c = 0; c < df->channels; c++)
				values[c] = ICCClamp(values[c]);
		storePixel(dst, i, df, values, alpha);
	}
}

bool ColorSyncTransformConvert(ColorSyncTransformRef transform, size_t width, size_t height,
	void* dst, ColorSyncDataDepth dstDepth, ColorSyncDataLayout dstLayout, size_t dstBytesPerRow,
	const void* src, ColorSyncDataDepth srcDepth, ColorSyncDataLayout srcLayout, size_t srcBytesPerRow, CFDictionaryRef options)
{
	if (!isTransform(transform) || (options && CFGetTypeID(options) != CFDictionaryGetTypeID()))
		return false;
	const ICCStage* first = &transform->entries[0].stage;
	const ICCStage* last = &transform->entries[transform->count-1].stage;
	PixelFormat df, sf;
	if ((dstDepth == kColorSync1BitGamut && !last->gamut) ||
		!makeFormat(&df, dstDepth, dstLayout, last->outputs, width, height, dstBytesPerRow, true) ||
		!makeFormat(&sf, srcDepth, srcLayout, first->inputs, width, height, srcBytesPerRow, false))
		return false;
	if (!width || !height)
		return true;
	if (!dst || !src)
		return false;

	// An expanded in-place row can overwrite later source pixels or rows.
	uint8_t* snapshot = NULL;
	if (src == dst && (df.pixelBytes != sf.pixelBytes || df.rowBytes != sf.rowBytes))
	{
		if (height > SIZE_MAX / sf.usedBytes)
			return false;
		snapshot = malloc(height * sf.usedBytes);
		if (!snapshot)
			return false;
		for (size_t row = 0; row < height; row++)
			memcpy(snapshot + row*sf.usedBytes, (const uint8_t*)src + row*sf.rowBytes, sf.usedBytes);
		src = snapshot;
		sf.rowBytes = sf.usedBytes;
	}
	// Floating buffers preserve signed and above-one colors, observed on macOS 27.3.
	CFTypeRef range = option(options, kColorSyncConvertUseExtendedRange);
	bool extended = range ? matching(range, kCFBooleanTrue) : transform->extended || sf.floating || df.floating;
	const struct MatrixTables* matrix = NULL;
	const ICCFastLut* lut = NULL;
	// Single-pixel and thumbnail conversions cannot amortize table construction.
	if (transform->count == 2 && !extended && (width >= 128 || height >= 128) &&
		df.depth == kColorSync8BitInteger && sf.depth == kColorSync8BitInteger && last->destination == ICC_RGB)
	{
		if (first->source == ICC_RGB && df.alpha == kColorSyncAlphaLast && sf.alpha == df.alpha)
			matrix = matrixTables(transform);
		if (first->source == ICC_CMYK && !df.alpha && !sf.alpha)
			lut = lutTables(transform);
	}
	for (size_t row = 0; row < height; row++)
	{
		uint8_t* d = (uint8_t*)dst + row*df.rowBytes;
		const uint8_t* s = (const uint8_t*)src + row*sf.rowBytes;
		if (matrix)
			matrixRow(matrix, width, d, s);
		else if (lut && lut->foldedKey)
			lutRowFolded(lut, width, d, s);
		else if (lut)
			lutRow(lut, width, d, s);
		else
			convertRow(transform, width, d, &df, s, &sf, extended);
		if (df.zeroPadding && df.usedBytes < df.rowBytes)
			memset(d + df.usedBytes, 0, df.rowBytes - df.usedBytes);
	}
	free(snapshot);
	return true;
}

static void linkText(uint8_t* tag, const char* text, size_t n)
{
	ICCWrite32(tag, ICC_MLUC);
	ICCWrite32(tag + 8, 1);
	ICCWrite32(tag + 12, 12);
	ICCWrite32(tag + 16, ICC_SIG('e','n','U','S'));
	ICCWrite32(tag + 20, 2*n);
	ICCWrite32(tag + 24, 28);
	for (size_t i = 0; i < n; i++)
		ICCWrite16(tag + 28 + 2*i, (uint8_t)text[i]);
}

static void linkTag(uint8_t* entry, uint32_t signature, size_t offset, size_t size)
{
	ICCWrite32(entry, signature);
	ICCWrite32(entry + 4, offset);
	ICCWrite32(entry + 8, size);
}

ColorSyncProfileRef ColorSyncProfileCreateLink(CFArrayRef sequence, CFDictionaryRef options)
{
	ColorSyncTransformRef transform = ColorSyncTransformCreate(sequence, options);
	if (!transform)
		return NULL;
	const ICCStage* first = &transform->entries[0].stage;
	const ICCStage* last = &transform->entries[transform->count-1].stage;
	// Device-link endpoints have device encodings, including for a link containing other links.
	if (transform->sourcePCS || transform->destinationPCS || last->gamut || transform->count > UINT32_MAX/52)
	{
		CFRelease(transform);
		return NULL;
	}

	// GUESS: use 33 grid points per axis. The result is a sampled approximation of the sequence.
	const unsigned points = 33;
	size_t cells = 1;
	for (unsigned i = 0; i < first->inputs; i++)
		cells *= points;
	const unsigned channels = first->inputs + last->outputs;
	const size_t lutSize = 52 + 4*channels + 2*cells*last->outputs;
	const char desc[] = "ICC device link", copyright[] = "Generated by Darling";
	const size_t descSize = 28 + 2*(sizeof desc - 1), copyrightSize = 28 + 2*(sizeof copyright - 1);
	const size_t seqSize = 12 + 52*transform->count;
	const size_t lutOffset = 132 + 4*12;
	const size_t descOffset = (lutOffset + lutSize + 3) & ~(size_t)3;
	const size_t copyrightOffset = (descOffset + descSize + 3) & ~(size_t)3;
	const size_t seqOffset = (copyrightOffset + copyrightSize + 3) & ~(size_t)3;
	if (seqSize > LONG_MAX - seqOffset || seqSize > UINT32_MAX - seqOffset)
	{
		CFRelease(transform);
		return NULL;
	}
	const size_t size = seqOffset + seqSize;
	uint8_t* data = calloc(1, size);
	if (!data)
	{
		CFRelease(transform);
		return NULL;
	}
	ICCWrite32(data, size);
	ICCWrite32(data + 8, 0x04300000);
	ICCWrite32(data + 12, ICC_LINK);
	ICCWrite32(data + 16, first->source);
	ICCWrite32(data + 20, last->destination);
	ICCWrite32(data + 36, ICC_SIG('a','c','s','p'));
	ICCWrite32(data + 68, 0xf6d6);
	ICCWrite32(data + 72, 0x10000);
	ICCWrite32(data + 76, 0xd32d);
	ICCWrite32(data + 128, 4);
	linkTag(data + 132, ICC_SIG('A','2','B','0'), lutOffset, lutSize);
	linkTag(data + 144, ICC_SIG('d','e','s','c'), descOffset, descSize);
	linkTag(data + 156, ICC_SIG('c','p','r','t'), copyrightOffset, copyrightSize);
	linkTag(data + 168, ICC_SIG('p','s','e','q'), seqOffset, seqSize);
	linkText(data + descOffset, desc, sizeof desc - 1);
	linkText(data + copyrightOffset, copyright, sizeof copyright - 1);
	uint8_t* seq = data + seqOffset;
	ICCWrite32(seq, ICC_SIG('p','s','e','q'));
	ICCWrite32(seq + 8, transform->count);
	for (size_t i = 0; i < transform->count; i++)
	{
		uint8_t* record = seq + 12 + 52*i;
		const uint8_t* header = CFDataGetBytePtr(transform->entries[i].profile);
		memcpy(record, header + 48, 16);
		ICCTag tech;
		if (ICCProfileFindTag(header, ICC_SIG('t','e','c','h'), &tech) && tech.size >= 12)
			memcpy(record + 16, header + tech.offset + 8, 4);
		// Empty localized manufacturer and model descriptions still require the record-size fields.
		for (unsigned j = 0; j < 2; j++)
		{
			ICCWrite32(record + 20 + 16*j, ICC_MLUC);
			ICCWrite32(record + 32 + 16*j, 12);
		}
	}
	uint8_t* lut = data + lutOffset;
	ICCWrite32(lut, ICC_SIG('m','f','t','2'));
	lut[8] = first->inputs;
	lut[9] = last->outputs;
	lut[10] = points;
	for (unsigned c = 0; c < 3; c++)
		ICCWrite32(lut + 12 + c*16, 0x10000);
	ICCWrite16(lut + 48, 2);
	ICCWrite16(lut + 50, 2);
	for (unsigned i = 0; i < first->inputs; i++)
		ICCWrite16(lut + 54 + 4*i, 65535);
	uint8_t* grid = lut + 52 + 4*first->inputs;
	for (size_t index = 0; index < cells; index++)
	{
		double values[ICC_CHANNELS] = {0};
		size_t cell = index;
		for (unsigned c = first->inputs; c-- > 0;)
		{
			values[c] = (cell%points)/(points - 1.);
			cell /= points;
		}
		applyTransform(transform, values, false);
		for (unsigned c = 0; c < last->outputs; c++)
			ICCWrite16(grid + 2*(index*last->outputs + c), integerSample(values[c], 65535));
	}
	uint8_t* output = grid + 2*cells*last->outputs;
	for (unsigned i = 0; i < last->outputs; i++)
		ICCWrite16(output + 2 + 4*i, 65535);
	ICCProfileComputeID(data, size, data + 84);
	CFDataRef bytes = CFDataCreate(NULL, data, (CFIndex)size);
	ColorSyncProfileRef profile = bytes ? ColorSyncProfileCreate(bytes, NULL) : NULL;
	if (bytes)
		CFRelease(bytes);
	free(data);
	CFRelease(transform);
	return profile;
}

static CFMutableDictionaryRef stageDictionary(void)
{
	return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

static bool stageNumber(CFMutableDictionaryRef stage, CFStringRef key, int number)
{
	CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &number);
	if (!n)
		return false;
	CFDictionarySetValue(stage, key, n);
	CFRelease(n);
	return true;
}

static CFArrayRef numericArray(const double* values, unsigned count)
{
	CFMutableArrayRef array = CFArrayCreateMutable(NULL, count, &kCFTypeArrayCallBacks);
	if (!array)
		return NULL;
	for (unsigned i = 0; i < count; i++)
	{
		CFNumberRef n = CFNumberCreate(NULL, kCFNumberDoubleType, values+i);
		if (!n)
		{
			CFRelease(array);
			return NULL;
		}
		CFArrayAppendValue(array, n);
		CFRelease(n);
	}
	return array;
}

static bool appendPower(CFMutableArrayRef stages, const double exponent[3], bool inverse)
{
	// A power stage uses one descriptor per channel, observed on macOS 27.3.
	if (exponent[0] == 1 && exponent[1] == 1 && exponent[2] == 1)
		return true;
	for (unsigned i = 0; i < 3; i++)
	{
		double parameters[7] = {exponent[i]};
		CFMutableDictionaryRef stage = stageDictionary();
		CFArrayRef curve = numericArray(parameters, 7);
		bool ok = stage && curve && stageNumber(stage, kColorSyncConversionChannelID, i) &&
			stageNumber(stage, CFSTR("com.apple.cmm.ChannelsInStageCount"), 3) &&
			stageNumber(stage, CFSTR("com.apple.cmm.GammaID"), inverse ? 5 : 2);
		if (ok)
		{
			CFDictionarySetValue(stage, kColorSyncConversionParamCurve0, curve);
			CFDictionarySetValue(stage, CFSTR("com.apple.cmm.FunctionDoesSignedReflection"), kCFBooleanTrue);
			CFDictionarySetValue(stage, CFSTR("com.apple.cmm.PureGammaOriginalTRC"), kCFBooleanTrue);
			CFArrayAppendValue(stages, stage);
		}
		if (curve)
			CFRelease(curve);
		if (stage)
			CFRelease(stage);
		if (!ok)
			return false;
	}
	return true;
}

static bool identityMatrix(const double matrix[3][4])
{
	for (unsigned r = 0; r < 3; r++)
		for (unsigned c = 0; c < 4; c++)
			if (fabs(matrix[r][c] - (r == c)) > 1e-10)
				return false;
	return true;
}

static bool appendMatrix(CFMutableArrayRef stages, const double matrix[3][4])
{
	if (identityMatrix(matrix))
		return true;
	const void* rows[3];
	for (unsigned r = 0; r < 3; r++)
		rows[r] = numericArray(matrix[r], 4);
	CFArrayRef values = rows[0] && rows[1] && rows[2] ? CFArrayCreate(NULL, rows, 3, &kCFTypeArrayCallBacks) : NULL;
	for (unsigned r = 0; r < 3; r++)
		if (rows[r])
			CFRelease(rows[r]);
	if (!values)
		return false;
	CFMutableDictionaryRef stage = stageDictionary();
	bool ok = stage != NULL;
	if (ok)
	{
		CFDictionarySetValue(stage, kColorSyncConversionMatrix, values);
		CFDictionarySetValue(stage, CFSTR("com.apple.cmm.OneChannelInputMatrix"), kCFBooleanFalse);
		CFDictionarySetValue(stage, CFSTR("com.apple.cmm.OneChannelActiveMatrix"), kCFBooleanFalse);
		CFArrayAppendValue(stages, stage);
		CFRelease(stage);
	}
	CFRelease(values);
	return ok;
}

static CFMutableDictionaryRef sampledFragment(ColorSyncTransformRef transform, CFDictionaryRef options, bool identity)
{
	const ICCStage* first = &transform->entries[0].stage;
	const ICCStage* last = &transform->entries[transform->count-1].stage;
	if (transform->sourcePCS || transform->destinationPCS || last->gamut)
		return NULL;
	int points = identity ? 2 : 17;
	CFTypeRef requested = option(options, kColorSyncConversionGridPoints);
	if (requested && (CFGetTypeID(requested) != CFNumberGetTypeID() ||
		!CFNumberGetValue(requested, kCFNumberIntType, &points) || points < 2 || points > 33))
		return NULL;
	size_t cells = 1;
	for (unsigned c = 0; c < first->inputs; c++)
		cells *= (unsigned)points;
	size_t size = cells * last->outputs * sizeof(uint16_t);
	uint16_t* lut = malloc(size);
	if (!lut)
		return NULL;
	for (size_t j = 0; j < cells; j++)
	{
		size_t cell = j;
		double values[ICC_CHANNELS] = {0};
		for (unsigned c = first->inputs; c-- > 0;)
		{
			values[c] = (cell%(unsigned)points)/(points-1.);
			cell /= (unsigned)points;
		}
		applyTransform(transform, values, false);
		for (unsigned c = 0; c < last->outputs; c++)
			lut[j*last->outputs+c] = integerSample(values[c], 65535);
	}
	CFDataRef data = CFDataCreate(NULL, (const uint8_t*)lut, (CFIndex)size);
	free(lut);
	if (!data)
		return NULL;

	// A simplified fragment uses native uint16 samples and the last input axis runs fastest.
	CFMutableDictionaryRef stage = stageDictionary();
	if (stage && (!stageNumber(stage, kColorSyncConversionGridPoints, points) ||
		!stageNumber(stage, kColorSyncConversionInpChan, first->inputs) ||
		!stageNumber(stage, kColorSyncConversionOutChan, last->outputs) ||
		!stageNumber(stage, CFSTR("com.apple.cmm.NxMLUTFormat"), 0)))
	{
		CFRelease(stage);
		stage = NULL;
	}
	if (stage)
	{
		CFDictionarySetValue(stage, kColorSyncConversionNDLut, data);
		if (first->inputs == 3 && last->outputs == 3)
			CFDictionarySetValue(stage, kColorSyncConversion3DLut, data);
		CFDictionarySetValue(stage, CFSTR("com.apple.cmm.FunctionDoesInputClamp"), kCFBooleanTrue);
	}
	CFRelease(data);
	return stage;
}

static CFArrayRef copyFragment(ColorSyncTransformRef transform, CFTypeRef key, CFDictionaryRef options)
{
	if (options && CFGetTypeID(options) != CFDictionaryGetTypeID())
		return NULL;
	CFMutableArrayRef stages = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!stages)
		return NULL;
	double input[3], matrix[3][4], output[3];
	bool powers = transform->count == 2 && ICCPowerMatrix(&transform->entries[0].stage, &transform->entries[1].stage,
		input, matrix, output);
	bool wantSampled = matching(key, kColorSyncTransformSimplifiedConversionData);
	bool unchanged = powers && identityMatrix(matrix);
	for (unsigned i = 0; unchanged && i < 3; i++)
		unchanged = fabs(input[i]*output[i] - 1) <= 1e-10;
	// QUIRK: an identity transform has no conversion property. An explicit fragment
	// request still returns an identity grid. Observed on macOS 27.3 arm64, tier 2.
	// Test: ColorSyncMacCompatibility.c, test_fragments.
	if (unchanged && key)
	{
		CFRelease(stages);
		return NULL;
	}
	if (powers && !unchanged && !wantSampled &&
		(!appendPower(stages, input, false) || !appendMatrix(stages, matrix) || !appendPower(stages, output, true)))
	{
		CFRelease(stages);
		return NULL;
	}
	if (!CFArrayGetCount(stages))
	{
		if (!wantSampled && key && !powers)
		{
			CFRelease(stages);
			return NULL;
		}
		// An identity sequence uses a two-point grid by default. Other sampled transforms use 17.
		CFMutableDictionaryRef sample = sampledFragment(transform, options, unchanged);
		if (!sample)
		{
			CFRelease(stages);
			return NULL;
		}
		CFArrayAppendValue(stages, sample);
		CFRelease(sample);
		key = kColorSyncTransformSimplifiedConversionData;
	}
	CFMutableDictionaryRef first = (CFMutableDictionaryRef)CFArrayGetValueAtIndex(stages, 0);
	CFDictionarySetValue(first, kColorSyncTransformCodeFragmentType, key ? key : kColorSyncTransformParametricConversionData);
	CFDataRef contents = CFPropertyListCreateData(NULL, stages, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (!contents)
	{
		CFRelease(stages);
		return NULL;
	}
	// The digest identifies this emitted fragment, including its type and operation data.
	uint8_t digest[COLORSYNC_MD5_LENGTH];
	ICCDigestBytes(CFDataGetBytePtr(contents), (size_t)CFDataGetLength(contents), digest);
	CFRelease(contents);
	CFDataRef id = CFDataCreate(NULL, digest, sizeof digest);
	if (!id)
	{
		CFRelease(stages);
		return NULL;
	}
	CFDictionarySetValue(first, kColorSyncTransformCodeFragmentMD5, id);
	CFDictionarySetValue(first, kColorSyncTransformProfileSequnce, transform->sequence);
	CFRelease(id);
	CFArrayRef result = CFArrayCreateCopy(NULL, stages);
	CFRelease(stages);
	return result;
}

// The SDK annotates the result as non-null. Invalid sequences returned NULL on macOS 27.3.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wnonnull"
#endif
CFTypeRef ColorSyncCreateCodeFragment(CFArrayRef profileSequence, CFDictionaryRef options)
{
	ColorSyncTransformRef transform = ColorSyncTransformCreate(profileSequence, options);
	if (!transform)
		return NULL;
	CFArrayRef result = copyFragment(transform, NULL, options);
	CFRelease(transform);
	return result;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
