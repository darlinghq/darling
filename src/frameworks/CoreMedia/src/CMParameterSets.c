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

/*
 * Video format descriptions made of parameter sets (ITU-T H.264), and the decoder configuration record that keeps the
 * sets in the description (ISO/IEC 14496-15).
 */

#include <CoreMedia/CoreMedia.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdlib.h>
#include <string.h>

#pragma mark - Reading a NAL unit

/* Reads the bits of a NAL unit without its emulation prevention bytes. Past the end every bit is 0 and failed is set. */
struct bitReader {
	const uint8_t *next, *end;
	unsigned zeros;		// zero bytes before next
	unsigned bits, left;	// the current byte, and how many bits of it are left
	Boolean failed;
};

static struct bitReader readerFor(const uint8_t *nal, size_t size, size_t offset)
{
	return (struct bitReader){ .next = nal + (offset < size ? offset : size), .end = nal + size };
}

static unsigned readBit(struct bitReader *r)
{
	if (r->left == 0) {
		if (r->zeros >= 2 && r->next < r->end && *r->next == 3) {
			r->next++;
			r->zeros = 0;
		}
		if (r->next == r->end) {
			r->failed = true;
			return 0;
		}
		r->bits = *r->next++;
		r->zeros = r->bits == 0 ? r->zeros + 1 : 0;
		r->left = 8;
	}
	return (r->bits >> --r->left) & 1;
}

static uint32_t readBits(struct bitReader *r, unsigned count)
{
	uint32_t value = 0;
	while (count-- > 0)
		value = value << 1 | readBit(r);
	return value;
}

/* An unsigned Exp-Golomb code, ue(v). The signed codes have the same length, and no field read here needs their value
   but the scaling lists. */
static uint32_t readCode(struct bitReader *r)
{
	unsigned zeros = 0;
	while (!r->failed && readBit(r) == 0)
		zeros++;
	if (zeros > 31)
		r->failed = true;
	return r->failed ? 0 : (uint32_t)((1u << zeros) - 1 + readBits(r, zeros));
}

#pragma mark - H.264 parameter sets

enum { nalTypeSPS = 7, nalTypePPS = 8, nalTypeSPSExtension = 13 };

/* The level with the largest pictures, 6.2, allows a side of 1055 macroblocks. */
enum { maxSideInMacroblocks = 8191 };

struct videoParameters {
	int32_t width, height;
	unsigned chromaFormat, lumaDepth, chromaDepth;
	Boolean progressive;
	Boolean hasUsability;		// has video usability information; what follows comes from it
	Boolean fullRange;
	unsigned primaries, transfer, matrix;		// ITU-T H.273; 2 is unspecified
	unsigned topChromaLocation, bottomChromaLocation;
	unsigned aspectWidth, aspectHeight;		// 0 when unspecified
};

static Boolean profileHasChromaFormat(unsigned profile)
{
	switch (profile) {
		case 100: case 110: case 122: case 244: case 44: case 83: case 86: case 118: case 128: case 138: case 139:
		case 134: case 135:
			return true;
	}
	return false;
}

static void skipScalingList(struct bitReader *r, unsigned size)
{
	int last = 8, next = 8;
	for (unsigned i = 0; i < size && !r->failed; i++) {
		if (next != 0) {
			uint32_t code = readCode(r);
			int delta = (int)((code >> 1) & 0xff);
			next = (last + (code & 1 ? delta + 1 : 256 - delta)) & 0xff;
		}
		last = next == 0 ? last : next;
	}
}

static void skipHRDParameters(struct bitReader *r)
{
	uint32_t count = readCode(r);
	if (count > 31)
		r->failed = true;
	readBits(r, 8);
	for (uint32_t i = 0; i <= count && !r->failed; i++) {
		readCode(r);
		readCode(r);
		readBit(r);
	}
	readBits(r, 20);
}

/* vui_parameters(), E.1.1 */
static void readUsability(struct bitReader *r, struct videoParameters *video)
{
	static const uint8_t ratios[][2] = { { 0, 0 }, { 1, 1 }, { 12, 11 }, { 10, 11 }, { 16, 11 }, { 40, 33 }, { 24, 11 },
		{ 20, 11 }, { 32, 11 }, { 80, 33 }, { 18, 11 }, { 15, 11 }, { 64, 33 }, { 160, 99 }, { 4, 3 }, { 3, 2 }, { 2, 1 } };
	if (readBit(r)) {
		unsigned index = readBits(r, 8);
		if (index == 255) {
			video->aspectWidth = readBits(r, 16);
			video->aspectHeight = readBits(r, 16);
		} else if (index < sizeof(ratios) / sizeof(*ratios)) {
			video->aspectWidth = ratios[index][0];
			video->aspectHeight = ratios[index][1];
		}
	}
	if (readBit(r))		// overscan
		readBit(r);
	if (readBit(r)) {
		readBits(r, 3);
		video->fullRange = readBit(r);
		if (readBit(r)) {
			video->primaries = readBits(r, 8);
			video->transfer = readBits(r, 8);
			video->matrix = readBits(r, 8);
		}
	}
	if (readBit(r)) {
		video->topChromaLocation = readCode(r);
		video->bottomChromaLocation = readCode(r);
	}
	if (readBit(r)) {	// timing
		readBits(r, 32);
		readBits(r, 32);
		readBit(r);
	}
	Boolean nalHRD = readBit(r);
	if (nalHRD)
		skipHRDParameters(r);
	Boolean vclHRD = readBit(r);
	if (vclHRD)
		skipHRDParameters(r);
	if (nalHRD || vclHRD)
		readBit(r);
	readBit(r);
	if (readBit(r)) {	// bitstream restriction
		readBit(r);
		for (int i = 0; i < 6; i++)
			readCode(r);
	}
}

/* seq_parameter_set_data(), 7.3.2.1.1. False when the set is cut short or no picture can have its values. */
static Boolean readSequenceParameterSet(const uint8_t *nal, size_t size, struct videoParameters *video)
{
	*video = (struct videoParameters){ .chromaFormat = 1, .lumaDepth = 8, .chromaDepth = 8, .primaries = 2, .transfer = 2,
		.matrix = 2 };
	struct bitReader reader = readerFor(nal, size, 4), *r = &reader;
	Boolean separatePlanes = false;

	if (readCode(r) > 31)
		return false;
	if (profileHasChromaFormat(nal[1])) {
		video->chromaFormat = readCode(r);
		if (video->chromaFormat > 3)
			return false;
		if (video->chromaFormat == 3)
			separatePlanes = readBit(r);
		video->lumaDepth = 8 + (readCode(r) & 0xff);
		video->chromaDepth = 8 + (readCode(r) & 0xff);
		if (video->lumaDepth > 14 || video->chromaDepth > 14)
			return false;
		readBit(r);
		if (readBit(r)) {
			for (int i = 0; i < (video->chromaFormat == 3 ? 12 : 8); i++) {
				if (readBit(r))
					skipScalingList(r, i < 6 ? 16 : 64);
			}
		}
	}
	if (readCode(r) > 12)
		return false;
	uint32_t orderCountType = readCode(r);
	if (orderCountType == 0) {
		if (readCode(r) > 12)
			return false;
	} else if (orderCountType == 1) {
		readBit(r);
		readCode(r);
		readCode(r);
		uint32_t cycle = readCode(r);
		if (cycle > 255)
			return false;
		for (uint32_t i = 0; i < cycle; i++)
			readCode(r);
	}
	readCode(r);
	readBit(r);
	uint32_t columns = readCode(r), rows = readCode(r);
	video->progressive = readBit(r);
	if (!video->progressive)
		readBit(r);
	readBit(r);
	if (r->failed || columns >= maxSideInMacroblocks || rows >= maxSideInMacroblocks)
		return false;

	int64_t width = (columns + 1) * 16, height = (rows + 1) * 16 * (video->progressive ? 1 : 2);
	if (readBit(r)) {
		/* 7.4.2.1.1: the units are those of the chroma samples, and of the luma samples without chroma planes */
		Boolean planes = video->chromaFormat != 0 && !separatePlanes;
		unsigned unitX = planes && video->chromaFormat != 3 ? 2 : 1;
		unsigned unitY = (planes && video->chromaFormat == 1 ? 2 : 1) * (video->progressive ? 1 : 2);
		int64_t left = readCode(r), right = readCode(r), top = readCode(r), bottom = readCode(r);
		width -= (left + right) * unitX;
		height -= (top + bottom) * unitY;
	}
	video->width = width > 0 ? (int32_t)width : 0;
	video->height = height > 0 ? (int32_t)height : 0;
	if (readBit(r)) {
		video->hasUsability = true;
		readUsability(r, video);
	}
	return !r->failed && video->width > 0 && video->height > 0;
}

#pragma mark - Extensions of the description

static void setInt(CFMutableDictionaryRef dict, CFStringRef key, int32_t value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &value);
	CFDictionarySetValue(dict, key, number);
	CFRelease(number);
}

static void setString(CFMutableDictionaryRef dict, CFStringRef key, CFStringRef value)
{
	if (value != NULL)
		CFDictionarySetValue(dict, key, value);
}

/* chroma_sample_loc_type, figure E-1 */
static CFStringRef chromaLocation(unsigned type)
{
	switch (type) {
		case 0: return kCVImageBufferChromaLocation_Left;
		case 1: return kCVImageBufferChromaLocation_Center;
		case 2: return kCVImageBufferChromaLocation_TopLeft;
		case 3: return kCVImageBufferChromaLocation_Top;
		case 4: return kCVImageBufferChromaLocation_BottomLeft;
		case 5: return kCVImageBufferChromaLocation_Bottom;
	}
	return NULL;
}

static CFDictionaryRef copyExtensions(const struct videoParameters *video, CFStringRef atomName, CFDataRef record)
{
	CFMutableDictionaryRef extensions = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef atoms = CFDictionaryCreate(NULL, (const void **)&atomName, (const void **)&record, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(extensions, kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms, atoms);
	CFRelease(atoms);
	if (video->progressive)
		setInt(extensions, kCMFormatDescriptionExtension_FieldCount, 1);
	setString(extensions, kCMFormatDescriptionExtension_ChromaLocationTopField, chromaLocation(video->topChromaLocation));
	setString(extensions, kCMFormatDescriptionExtension_ChromaLocationBottomField,
		chromaLocation(video->bottomChromaLocation));
	if (!video->hasUsability)
		return extensions;

	CFDictionarySetValue(extensions, kCMFormatDescriptionExtension_FullRangeVideo,
		video->fullRange ? kCFBooleanTrue : kCFBooleanFalse);
	setString(extensions, kCMFormatDescriptionExtension_ColorPrimaries,
		CVColorPrimariesGetStringForIntegerCodePoint(video->primaries));
	setString(extensions, kCMFormatDescriptionExtension_TransferFunction,
		CVTransferFunctionGetStringForIntegerCodePoint(video->transfer));
	setString(extensions, kCMFormatDescriptionExtension_YCbCrMatrix,
		CVYCbCrMatrixGetStringForIntegerCodePoint(video->matrix));
	if (video->aspectWidth != 0 && video->aspectHeight != 0) {
		CFMutableDictionaryRef aspect = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		setInt(aspect, kCMFormatDescriptionKey_PixelAspectRatioHorizontalSpacing, video->aspectWidth);
		setInt(aspect, kCMFormatDescriptionKey_PixelAspectRatioVerticalSpacing, video->aspectHeight);
		CFDictionarySetValue(extensions, kCMFormatDescriptionExtension_PixelAspectRatio, aspect);
		CFRelease(aspect);
	}
	return extensions;
}

#pragma mark - H.264

/* Whether the avcC record of a profile ends with the chroma format, the bit depths and the SPS extensions */
static Boolean recordHasChromaFormat(unsigned profile)
{
	return profile == 100 || profile == 110 || profile == 122 || profile == 144;
}

static void appendByte(CFMutableDataRef data, unsigned value)
{
	uint8_t byte = value;
	CFDataAppendBytes(data, &byte, 1);
}

/* A parameter set of any kind, with the id that it starts with. */
struct parameterSet {
	const uint8_t *nal;
	size_t size;
	unsigned type;
	uint32_t identifier;
};

static void appendSets(CFMutableDataRef record, const struct parameterSet *sets, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		appendByte(record, sets[i].size >> 8);
		appendByte(record, sets[i].size);
		CFDataAppendBytes(record, sets[i].nal, sets[i].size);
	}
}

/* Puts a set into one of the arrays of the record, after the sets with the same or a lower id. */
static void insertSet(struct parameterSet *sets, size_t *count, struct parameterSet set)
{
	size_t i = (*count)++;
	for (; i > 0 && sets[i - 1].identifier > set.identifier; i--)
		sets[i] = sets[i - 1];
	sets[i] = set;
}

enum { maxSequenceSets = 31, maxPictureSets = 255, maxExtensionSets = 255 };

struct h264ParameterSets {
	struct parameterSet sequence[maxSequenceSets], picture[maxPictureSets], extension[maxExtensionSets];
	size_t sequenceCount, pictureCount, extensionCount;
};

/* Sorts the NAL units into the arrays of the record. */
static OSStatus collectH264ParameterSets(struct h264ParameterSets *sets, size_t count, const uint8_t *const *nals,
	const size_t *sizes)
{
	unsigned profile = 0;
	for (size_t i = 0; i < count; i++) {
		const uint8_t *nal = nals[i];
		/* neither the forbidden bit nor a nal_ref_idc of 0 is allowed */
		if (nal == NULL || sizes[i] == 0 || sizes[i] > UINT16_MAX || (nal[0] & 0x80) != 0 || (nal[0] & 0x60) == 0)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		struct parameterSet set = { nal, sizes[i], nal[0] & 0x1f };
		struct bitReader r = readerFor(nal, sizes[i], set.type == nalTypeSPS ? 4 : 1);
		set.identifier = readCode(&r);
		if (set.type != nalTypeSPS && set.type != nalTypePPS && set.type != nalTypeSPSExtension)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		if (r.failed)
			return kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription;
		if (set.type == nalTypeSPS && sets->sequenceCount < maxSequenceSets) {
			profile = MAX(profile, nal[1]);
			insertSet(sets->sequence, &sets->sequenceCount, set);
		} else if (set.type == nalTypePPS && sets->pictureCount < maxPictureSets) {
			insertSet(sets->picture, &sets->pictureCount, set);
		} else if (set.type == nalTypeSPSExtension && sets->extensionCount < maxExtensionSets) {
			insertSet(sets->extension, &sets->extensionCount, set);
		} else {
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		}
	}
	if (sets->sequenceCount == 0 || sets->pictureCount == 0)
		return kCMFormatDescriptionBridgeError_InvalidParameter;
	if (!recordHasChromaFormat(profile)) {
		/* the record has no array for the extensions, so they go with the sequence parameter sets */
		if (sets->sequenceCount + sets->extensionCount > maxSequenceSets)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		for (size_t i = 0; i < sets->extensionCount; i++)
			insertSet(sets->sequence, &sets->sequenceCount, sets->extension[i]);
		sets->extensionCount = 0;
	}
	return noErr;
}

/* The record of the sets, and in video what the first sequence parameter set says. */
static OSStatus copyH264Record(const struct h264ParameterSets *sets, int nalLength, struct videoParameters *video,
	CFDataRef *recordOut)
{
	unsigned profile = 0, compatibility = 0xff, level = 0;
	struct videoParameters current, high;	// high: of the first set with a chroma format in the record
	Boolean any = false, anyHigh = false;
	for (size_t i = 0; i < sets->sequenceCount; i++) {
		const struct parameterSet *set = &sets->sequence[i];
		if (set->type != nalTypeSPS)
			continue;
		if (!readSequenceParameterSet(set->nal, set->size, &current))
			return kCMFormatDescriptionError_InvalidParameter;
		if (!any)
			*video = current;
		any = true;
		if (current.width != video->width || current.height != video->height)
			return kCMFormatDescriptionError_InvalidParameter;
		if (recordHasChromaFormat(set->nal[1])) {
			if (!anyHigh)
				high = current;
			anyHigh = true;
			if (current.chromaFormat != high.chromaFormat || current.lumaDepth != high.lumaDepth
				|| current.chromaDepth != high.chromaDepth)
				return kCMFormatDescriptionBridgeError_InvalidParameter;
		}
		profile = MAX(profile, set->nal[1]);
		compatibility &= set->nal[2];
		level = MAX(level, set->nal[3]);
	}

	/* AVCDecoderConfigurationRecord, ISO/IEC 14496-15 */
	CFMutableDataRef record = CFDataCreateMutable(NULL, 0);
	const uint8_t start[] = { 1, profile, compatibility, level, 0xfc | (nalLength - 1), 0xe0 | sets->sequenceCount };
	CFDataAppendBytes(record, start, sizeof(start));
	appendSets(record, sets->sequence, sets->sequenceCount);
	appendByte(record, sets->pictureCount);
	appendSets(record, sets->picture, sets->pictureCount);
	if (recordHasChromaFormat(profile)) {
		appendByte(record, 0xfc | high.chromaFormat);
		appendByte(record, 0xf8 | (high.lumaDepth - 8));
		appendByte(record, 0xf8 | (high.chromaDepth - 8));
		appendByte(record, sets->extensionCount);
		appendSets(record, sets->extension, sets->extensionCount);
	}
	*recordOut = record;
	return noErr;
}

/* QUIRK: some results are not documented. The sets are kept in the order of their ids. The sequence parameter sets have to
   agree on the size, and those of the high profiles on the chroma format and the bit depths. The first one also gives the
   extensions for the field count, the chroma location, the colors and the pixel aspect ratio. On an error
   *formatDescriptionOut stays as it is.
   Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/coremedia_h264_parameter_sets.c */
OSStatus CMVideoFormatDescriptionCreateFromH264ParameterSets(CFAllocatorRef allocator, size_t parameterSetCount,
	const uint8_t *const *parameterSetPointers, const size_t *parameterSetSizes, int NALUnitHeaderLength,
	CMFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut == NULL)
		return kCMFormatDescriptionError_InvalidParameter;
	if (parameterSetPointers == NULL || parameterSetSizes == NULL
		|| (NALUnitHeaderLength != 1 && NALUnitHeaderLength != 2 && NALUnitHeaderLength != 4))
		return kCMFormatDescriptionBridgeError_InvalidParameter;

	struct h264ParameterSets *sets = calloc(1, sizeof(*sets));
	if (sets == NULL)
		return kCMFormatDescriptionError_AllocationFailed;
	struct videoParameters video;
	CFDataRef record = NULL;
	OSStatus status = collectH264ParameterSets(sets, parameterSetCount, parameterSetPointers, parameterSetSizes);
	if (status == noErr)
		status = copyH264Record(sets, NALUnitHeaderLength, &video, &record);
	free(sets);
	if (status != noErr)
		return status;
	CFDictionaryRef extensions = copyExtensions(&video, CFSTR("avcC"), record);
	CFRelease(record);
	status = CMVideoFormatDescriptionCreate(allocator, kCMVideoCodecType_H264, video.width, video.height, extensions,
		formatDescriptionOut);
	CFRelease(extensions);
	return status;
}
