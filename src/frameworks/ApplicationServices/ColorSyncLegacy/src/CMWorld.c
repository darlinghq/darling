/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "CMLegacyPrivate.h"
#include <CarbonCore/MixedModeCallable.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct CMStage {
	CGColorSpaceRef space;
	OSType signature;
	CGColorRenderingIntent intent;
};

struct OpaqueCMWorldRef {
	UInt32 count;
	CFMutableDictionaryRef properties;
	struct CMStage stages[];
};

static CGColorRenderingIntent cgIntent(UInt32 intent)
{
	switch (intent) {
		case 0: return kCGRenderingIntentPerceptual;
		case 1: return kCGRenderingIntentRelativeColorimetric;
		case 2: return kCGRenderingIntentSaturation;
		case 3: return kCGRenderingIntentAbsoluteColorimetric;
		default: return kCGRenderingIntentDefault;
	}
}

void CWDisposeColorWorld(CMWorldRef cw)
{
	if (!cw)
		return;
	for (UInt32 i = 0; i < cw->count; i++)
		if (cw->stages[i].space)
			CGColorSpaceRelease(cw->stages[i].space);
	if (cw->properties)
		CFRelease(cw->properties);
	free(cw);
}

CMError CWConcatColorWorld(CMWorldRef *cw, NCMConcatProfileSet *set, CMConcatCallBackUPP proc, void *refCon)
{
	if (!cw || !set || set->profileCount < 2)
		return paramErr;
	if (set->profileCount > (SIZE_MAX - sizeof(struct OpaqueCMWorldRef)) / sizeof(struct CMStage))
		return memFullErr;
	*cw = NULL;
	CMWorldRef world = calloc(1, sizeof(*world) + set->profileCount * sizeof(struct CMStage));
	if (!world)
		return memFullErr;
	world->count = set->profileCount;
	world->properties = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CMError status = world->properties ? noErr : memFullErr;
	for (UInt32 i = 0; status == noErr && i < world->count; i++) {
		const NCMConcatProfileSpec *spec = &set->profileSpecs[i];
		if (!_CMIsProfile(spec->profile)) {
			status = cmInvalidProfile;
			break;
		}
		if (spec->transformTag > kUseBtoB) {
			status = paramErr;
			break;
		}
		struct CMStage *stage = &world->stages[i];
		stage->space = _CMCreateColorSpace(spec->profile);
		stage->signature = _CMProfileSpace(spec->profile);
		stage->intent = cgIntent(spec->renderingIntent);
		if (!stage->space || CGColorSpaceGetNumberOfComponents(stage->space) > 4)
			status = cmCantConcatenateError;
		if (status == noErr && proc && _MixedModeCallableProc(proc)((long) (100ULL * (i + 1) / world->count), refCon))
			status = userCanceledErr;
	}
	if (status != noErr) {
		CWDisposeColorWorld(world);
		return status;
	}
	*cw = world;
	return noErr;
}

CMError NCWNewColorWorld(CMWorldRef *cw, CMProfileRef src, CMProfileRef dst)
{
	struct {
		OSType cmm;
		UInt32 flags, flagsMask, profileCount;
		NCMConcatProfileSpec profiles[2];
	} __attribute__((packed, aligned(2))) set = {
		kDefaultCMMSignature, 0, 0, 2,
		{{ kUseProfileIntent, kUseAtoB, src }, { kUseProfileIntent, kUseBtoA, dst }}
	};
	return CWConcatColorWorld(cw, (NCMConcatProfileSet *) &set, NULL, NULL);
}

CMError CMGetCWInfo(CMWorldRef cw, CMCWInfoRecord *info)
{
	if (!cw || !info)
		return paramErr;
	memset(info, 0, sizeof(*info));
	info->cmmCount = 1;
	info->cmmInfo[0].CMMType = kDefaultCMMSignature;
	// GUESS: this version identifies the built-in matcher.
	info->cmmInfo[0].CMMVersion = 0x00010000;
	return noErr;
}

CFTypeRef _CMCopyWorldProperty(CMWorldRef world, CFStringRef key)
{
	if (!world || !key)
		return NULL;
	CFTypeRef value = CFDictionaryGetValue(world->properties, key);
	return value ? CFRetain(value) : NULL;
}

CMError _CMSetWorldProperty(CMWorldRef world, CFStringRef key, CFTypeRef value)
{
	if (!world || !key)
		return paramErr;
	if (value)
		CFDictionarySetValue(world->properties, key, value);
	else
		CFDictionaryRemoveValue(world->properties, key);
	return noErr;
}

static CMError convert(CGColorSpaceRef source, CGColorSpaceRef target, CGColorRenderingIntent intent,
		const CGFloat *input, CGFloat *output)
{
	size_t in = CGColorSpaceGetNumberOfComponents(source);
	size_t out = CGColorSpaceGetNumberOfComponents(target);
	if (in > 4 || out > 4)
		return cmInvalidColorSpace;
	CGFloat components[5];
	memcpy(components, input, in * sizeof(*components));
	components[in] = 1;
	CGColorRef color = CGColorCreate(source, components);
	if (!color)
		return cmInvalidColorSpace;
	CGColorRef converted = CGColorCreateCopyByMatchingToColorSpace(target, intent, color, NULL);
	CGColorRelease(color);
	if (!converted)
		return cmMethodError;
	memcpy(output, CGColorGetComponents(converted), out * sizeof(*output));
	CGColorRelease(converted);
	return noErr;
}

CMError _CMConvertComponents(CMWorldRef world, const CGFloat *input, CGFloat *output, Boolean *inGamut)
{
	if (!world || !input || !output)
		return paramErr;
	CGFloat a[4], b[4];
	size_t channels = CGColorSpaceGetNumberOfComponents(world->stages[0].space);
	memcpy(a, input, channels * sizeof(*a));
	for (UInt32 i = 1; i < world->count; i++) {
		CMError status = convert(world->stages[i - 1].space, world->stages[i].space, world->stages[i].intent, a, b);
		if (status != noErr)
			return status;
		memcpy(a, b, CGColorSpaceGetNumberOfComponents(world->stages[i].space) * sizeof(*b));
	}
	memcpy(output, a, CGColorSpaceGetNumberOfComponents(world->stages[world->count - 1].space) * sizeof(*a));
	if (inGamut) {
		for (UInt32 i = world->count - 1; i > 0; i--) {
			if (convert(world->stages[i].space, world->stages[i - 1].space, kCGRenderingIntentRelativeColorimetric, a, b) != noErr)
				return cmCantGamutCheckError;
			memcpy(a, b, CGColorSpaceGetNumberOfComponents(world->stages[i - 1].space) * sizeof(*b));
		}
		// GUESS: round-trip loss above one eight-bit level indicates clipping.
		*inGamut = true;
		for (size_t i = 0; i < channels; i++)
			if (fabs(a[i] - input[i]) > 1.0 / 255)
				*inGamut = false;
	}
	return noErr;
}

static void loadColor(const struct CMStage *stage, const CMColor *color, CGFloat *components)
{
	UInt16 words[4];
	size_t count = CGColorSpaceGetNumberOfComponents(stage->space);
	memcpy(words, color, count * sizeof(*words));
	// XYZ words are unsigned 1.15, all others span the whole range
	double one = stage->signature == cmXYZData ? 32768.0 : 65535.0;
	for (size_t i = 0; i < count; i++)
		components[i] = words[i] / one;
	if (stage->signature == cmLabData) {
		components[0] *= 100;
		components[1] = components[1] * 255 - 128;
		components[2] = components[2] * 255 - 128;
	}
}

static UInt16 quantize(double value)
{
	return (UInt16) round(fmin(1, fmax(0, value)) * 65535);
}

static void storeColor(const struct CMStage *stage, CMColor *color, CGFloat *components)
{
	if (stage->signature == cmLabData) {
		components[0] /= 100;
		components[1] = (components[1] + 128) / 255;
		components[2] = (components[2] + 128) / 255;
	}
	UInt16 words[4];
	size_t count = CGColorSpaceGetNumberOfComponents(stage->space);
	for (size_t i = 0; i < count; i++)
		words[i] = quantize(stage->signature == cmXYZData ? components[i] * (32768.0 / 65535) : components[i]);
	memcpy(color, words, count * sizeof(*words));
}

CMError CWMatchColors(CMWorldRef cw, CMColor *colors, UInt32 count)
{
	if (!cw || (!colors && count))
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CGFloat input[4], output[4];
		loadColor(&cw->stages[0], &colors[i], input);
		CMError status = _CMConvertComponents(cw, input, output, NULL);
		if (status != noErr)
			return status;
		storeColor(&cw->stages[cw->count - 1], &colors[i], output);
	}
	return noErr;
}

CMError CWCheckColors(CMWorldRef cw, CMColor *colors, UInt32 count, UInt8 *result)
{
	if (!cw || ((!colors || !result) && count))
		return paramErr;
	if (count)
		memset(result, 0, (count - 1) / 8 + 1);
	for (UInt32 i = 0; i < count; i++) {
		CGFloat input[4], output[4];
		Boolean good;
		loadColor(&cw->stages[0], &colors[i], input);
		CMError status = _CMConvertComponents(cw, input, output, &good);
		if (status != noErr)
			return status;
		if (!good)
			result[i / 8] |= 0x80 >> (i % 8);
	}
	return noErr;
}

struct PixelFormat {
	unsigned bytes, channels, alphaIndex;
	unsigned packing;
	Boolean alpha, premultiplied, little, reversed;
};

static Boolean pixelFormat(const CMBitmap *bitmap, const struct CMStage *stage, struct PixelFormat *result)
{
	unsigned packing = bitmap->space & cmColorSpacePackingMask &
		~(cmAlphaFirstPacking | cmLittleEndianPacking | cmReverseChannelPacking);
	unsigned base = bitmap->space & cmColorSpaceSpaceMask;
	unsigned expected;
	switch (stage->signature) {
		case cmRGBData: expected = cmRGBSpace; break;
		case cmGrayData: expected = cmGraySpace; break;
		case cmCMYKData: expected = cmCMYKSpace; break;
		case cmXYZData: expected = cmXYZSpace; break;
		case cmLabData: expected = cmLABSpace; break;
		default: return false;
	}
	if (base != expected || bitmap->pixelSize <= 0 || bitmap->pixelSize % 8)
		return false;
	result->packing = packing;
	result->bytes = bitmap->pixelSize / 8;
	result->channels = CGColorSpaceGetNumberOfComponents(stage->space);
	result->alpha = (bitmap->space & cmColorSpaceAlphaMask) != 0;
	result->premultiplied = (bitmap->space & cmColorSpacePremulAlphaMask) != 0;
	result->little = (bitmap->space & cmLittleEndianPacking) != 0;
	result->reversed = (bitmap->space & cmReverseChannelPacking) != 0;
	result->alphaIndex = bitmap->space & cmAlphaFirstPacking ? 0 : result->channels;
	if (packing == cmWord5ColorPacking || packing == cmWord565ColorPacking)
		return base == cmRGBSpace && result->bytes == 2 && !result->alpha;
	unsigned count = result->channels + result->alpha;
	if (packing == cm32_8ColorPacking && count == 3 && result->bytes == 4) {
		result->alphaIndex = 0;
		return true;
	}
	unsigned word = (!packing || packing == cm48_16ColorPacking || packing == cm64_16ColorPacking || packing == 0x2600) ? 2 : 1;
	return result->bytes == count * word;
}

static UInt16 readWord(const UInt8 *p, Boolean little)
{
	return (UInt16) p[little ? 1 : 0] << 8 | p[little ? 0 : 1];
}

static void writeWord(UInt8 *p, UInt16 word, Boolean little)
{
	p[little ? 1 : 0] = word >> 8;
	p[little ? 0 : 1] = word;
}

static double loadPixel(const UInt8 *p, const struct PixelFormat *format, CMColor *color)
{
	UInt16 channels[4];
	double alpha = 1;
	if (format->packing == cmWord5ColorPacking || format->packing == cmWord565ColorPacking) {
		UInt16 bits = readWord(p, format->little);
		unsigned green = format->packing == cmWord565ColorPacking ? 6 : 5;
		channels[0] = quantize(((bits >> (green + 5)) & 31) / 31.0);
		channels[1] = quantize(((bits >> 5) & ((1u << green) - 1)) / (double) ((1u << green) - 1));
		channels[2] = quantize((bits & 31) / 31.0);
	} else {
		Boolean padding = format->packing == cm32_8ColorPacking && format->channels == 3 && !format->alpha;
		unsigned slots = format->channels + (format->alpha || padding);
		unsigned word = format->bytes / slots;
		unsigned index = 0;
		for (unsigned i = 0; i < slots; i++) {
			UInt16 value = word == 2 ? readWord(p + 2 * i, format->little) : p[i] * 257;
			if ((format->alpha || padding) && i == format->alphaIndex) {
				if (format->alpha)
					alpha = value / 65535.0;
			} else {
				channels[index++] = value;
			}
		}
	}
	for (unsigned i = 0; i < format->channels; i++) {
		unsigned index = format->reversed ? format->channels - 1 - i : i;
		UInt16 value = channels[index];
		if (format->premultiplied)
			value = alpha > 0 ? quantize(value / (65535.0 * alpha)) : 0;
		memcpy((UInt8 *) color + i * 2, &value, 2);
	}
	return alpha;
}

static void storePixel(UInt8 *p, const struct PixelFormat *format, const CMColor *color, double alpha)
{
	UInt16 channels[4];
	for (unsigned i = 0; i < format->channels; i++) {
		unsigned index = format->reversed ? format->channels - 1 - i : i;
		memcpy(&channels[i], (const UInt8 *) color + index * 2, 2);
		if (format->premultiplied)
			channels[i] = round(channels[i] * alpha);
	}
	if (format->packing == cmWord5ColorPacking || format->packing == cmWord565ColorPacking) {
		unsigned green = format->packing == cmWord565ColorPacking ? 6 : 5;
		writeWord(p, ((channels[0] >> 11) << (green + 5)) |
			((channels[1] >> (16 - green)) << 5) | (channels[2] >> 11), format->little);
	} else {
		Boolean padding = format->packing == cm32_8ColorPacking && format->channels == 3 && !format->alpha;
		unsigned slots = format->channels + (format->alpha || padding);
		unsigned word = format->bytes / slots;
		unsigned index = 0;
		for (unsigned i = 0; i < slots; i++) {
			if (padding && i == format->alphaIndex)
				continue;
			UInt16 value = format->alpha && i == format->alphaIndex ? quantize(alpha) : channels[index++];
			if (word == 2)
				writeWord(p + 2 * i, value, format->little);
			else
				p[i] = (value + 128) / 257;
		}
	}
}

static CMError matchBitmap(CMWorldRef world, const CMBitmap *source, CMBitmapCallBackUPP callback,
		void *context, CMBitmap *target, Boolean gamut)
{
	struct PixelFormat input, output;
	if (!world || !source || !target)
		return paramErr;
	if (!source->image || source->width < 0 || source->height < 0 || source->rowBytes < 0 ||
		!pixelFormat(source, &world->stages[0], &input) || source->width > source->rowBytes / (long) input.bytes ||
		(source->height && source->rowBytes > LONG_MAX / source->height))
		return cmInvalidSrcMap;
	if (!target->image || target->width != source->width || target->height != source->height || target->rowBytes < 0 ||
		(target->height && target->rowBytes > LONG_MAX / target->height))
		return cmInvalidDstMap;
	if (gamut) {
		if (target->space != cmGamutResult1Space || target->pixelSize != 1 ||
			(target->width && (target->width - 1) / 8 >= target->rowBytes))
			return cmInvalidDstMap;
	} else if (!pixelFormat(target, &world->stages[world->count - 1], &output) ||
		target->width > target->rowBytes / (long) output.bytes)
		return cmInvalidDstMap;
	for (long y = 0; y < source->height; y++) {
		if (callback && _MixedModeCallableProc(callback)((long) (100LL * y / source->height), context))
			return userCanceledErr;
		const UInt8 *src = (const UInt8 *) source->image + y * source->rowBytes;
		UInt8 *dst = (UInt8 *) target->image + y * target->rowBytes;
		if (gamut && target->width)
			memset(dst, 0, (target->width - 1) / 8 + 1);
		for (long x = 0; x < source->width; x++) {
			CMColor color;
			double alpha = loadPixel(src + x * input.bytes, &input, &color);
			CGFloat a[4], b[4];
			Boolean good;
			loadColor(&world->stages[0], &color, a);
			CMError status = _CMConvertComponents(world, a, b, gamut ? &good : NULL);
			if (status != noErr)
				return status;
			if (gamut) {
				if (!good)
					dst[x / 8] |= 0x80 >> (x % 8);
			} else {
				storeColor(&world->stages[world->count - 1], &color, b);
				storePixel(dst + x * output.bytes, &output, &color, alpha);
			}
		}
	}
	return noErr;
}

CMError CWMatchBitmap(CMWorldRef cw, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc,
		void *refCon, CMBitmap *matchedBitmap)
{
	return matchBitmap(cw, bitmap, progressProc, refCon, matchedBitmap ? matchedBitmap : (CMBitmap *) bitmap, false);
}

CMError CWCheckBitmap(CMWorldRef cw, const CMBitmap *bitmap, CMBitmapCallBackUPP progressProc,
		void *refCon, CMBitmap *resultBitmap)
{
	return matchBitmap(cw, bitmap, progressProc, refCon, resultBitmap, true);
}

CMError _CMMatchFloatBitmap(CMWorldRef world, const CMFloatBitmap *source, CMFloatBitmap *destination)
{
	if (!world || !source || !destination)
		return paramErr;
	if (source->height != destination->height || source->width != destination->width ||
		source->space != world->stages[0].signature || destination->space != world->stages[world->count - 1].signature)
		return cmErrIncompatibleProfile;
	size_t inputs = CGColorSpaceGetNumberOfComponents(world->stages[0].space);
	size_t outputs = CGColorSpaceGetNumberOfComponents(world->stages[world->count - 1].space);
	Boolean inAlpha = source->flags & kCMFloatBitmapFlagsAlpha;
	Boolean outAlpha = destination->flags & kCMFloatBitmapFlagsAlpha;
	for (size_t i = 0; i < inputs + inAlpha; i++)
		if (!source->buffers[i])
			return cmInvalidSrcMap;
	for (size_t i = 0; i < outputs + outAlpha; i++)
		if (!destination->buffers[i])
			return cmInvalidDstMap;
	for (size_t y = 0; y < source->height; y++)
		for (size_t x = 0; x < source->width; x++) {
			ptrdiff_t from = (ptrdiff_t) y * source->rowStride + (ptrdiff_t) x * source->colStride;
			ptrdiff_t to = (ptrdiff_t) y * destination->rowStride + (ptrdiff_t) x * destination->colStride;
			CGFloat input[4], output[4];
			float alpha = 1;
			if (inAlpha)
				memcpy(&alpha, (const char *) source->buffers[inputs] + from, sizeof(alpha));
			for (size_t i = 0; i < inputs; i++) {
				float value;
				memcpy(&value, (const char *) source->buffers[i] + from, sizeof(value));
				input[i] = source->flags & kCMFloatBitmapFlagsAlphaPremul ? (alpha ? value / alpha : 0) : value;
			}
			CMError status = _CMConvertComponents(world, input, output, NULL);
			if (status != noErr)
				return status;
			for (size_t i = 0; i < outputs; i++) {
				float value = destination->flags & kCMFloatBitmapFlagsAlphaPremul ? output[i] * alpha : output[i];
				memcpy((char *) destination->buffers[i] + to, &value, sizeof(value));
			}
			if (outAlpha)
				memcpy((char *) destination->buffers[outputs] + to, &alpha, sizeof(alpha));
		}
	return noErr;
}
#endif
