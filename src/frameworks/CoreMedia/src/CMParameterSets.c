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
 * Video format descriptions made of parameter sets (ITU-T H.264 and H.265), and the decoder configuration records that
 * keep the sets in the description (ISO/IEC 14496-15).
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

#pragma mark - What a sequence parameter set says about the video

struct videoParameters {
	int32_t width, height;
	unsigned chromaFormat, lumaDepth, chromaDepth;
	Boolean progressive;
	Boolean hasUsability;		// has video usability information; what follows comes from it
	Boolean fullRange;
	unsigned primaries, transfer, matrix;		// ITU-T H.273; 2 is unspecified
	unsigned topChromaLocation, bottomChromaLocation;
	unsigned aspectWidth, aspectHeight;		// 0 when unspecified
	unsigned spatialSegmentation;			// H.265 only
};

static const struct videoParameters unspecifiedVideo = { .chromaFormat = 1, .lumaDepth = 8, .chromaDepth = 8,
	.progressive = true, .primaries = 2, .transfer = 2, .matrix = 2 };

/* The start of vui_parameters(), which is the same in H.264, E.1.1, and H.265, E.2.1 */
static void readSignal(struct bitReader *r, struct videoParameters *video)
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
}

#pragma mark - H.264 parameter sets

enum { nalTypeSPS = 7, nalTypePPS = 8, nalTypeSPSExtension = 13 };

/* The level with the largest pictures, 6.2, allows a side of 1055 macroblocks. */
enum { maxSideInMacroblocks = 8191 };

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
	readSignal(r, video);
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
	*video = unspecifiedVideo;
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

static CFMutableDictionaryRef copyExtensions(const struct videoParameters *video, CFStringRef atomName, CFDataRef record)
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

#pragma mark - The decoder configuration records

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

#pragma mark - H.265 parameter sets

enum { nalTypeVPS265 = 32, nalTypeSPS265 = 33, nalTypePPS265 = 34, nalTypePrefixSEI = 39, nalTypeSuffixSEI = 40 };

/* The first bytes of profile_tier_level(), 7.3.3, as they are in the record; the rest is skipped. */
struct profile265 {
	uint8_t general[12];
	unsigned subLayers;
	Boolean nested;
};

/* sps_max_sub_layers_minus1 and what follows it, the same in a video parameter set */
static void readProfile(struct bitReader *r, unsigned subLayersMinus1, struct profile265 *profile)
{
	for (int i = 0; i < 12; i++)
		profile->general[i] = readBits(r, 8);
	profile->subLayers = subLayersMinus1 + 1;
	unsigned present[8] = { 0 };
	for (unsigned i = 0; subLayersMinus1 > 0 && i < 8; i++)
		present[i] = readBits(r, 2);
	for (unsigned i = 0; i < subLayersMinus1; i++) {
		if (present[i] & 2)
			readBits(r, 88);
		if (present[i] & 1)
			readBits(r, 8);
	}
}

/* video_parameter_set_rbsp(), 7.3.2.1, up to the profile */
static Boolean readVideoParameterSet265(const uint8_t *nal, size_t size, struct profile265 *profile)
{
	struct bitReader r = readerFor(nal, size, 2);
	memset(profile, 0, sizeof(*profile));
	readBits(&r, 12);
	unsigned subLayersMinus1 = readBits(&r, 3);
	profile->nested = readBit(&r);
	readBits(&r, 16);
	readProfile(&r, subLayersMinus1, profile);
	return !r.failed && subLayersMinus1 < 7;
}

/* scaling_list_data(), 7.3.4 */
static void skipScalingLists265(struct bitReader *r)
{
	for (int size = 0; size < 4; size++) {
		for (int matrix = 0; matrix < 6; matrix += size == 3 ? 3 : 1) {
			int codes = 1;
			if (readBit(r))
				codes = (size > 1) + (size == 0 ? 16 : 64);
			while (codes-- > 0 && !r->failed)
				readCode(r);
		}
	}
}

/* A short-term reference picture set: the distances of the earlier pictures and then of the later ones */
struct pictureSet {
	int32_t distances[16];
	unsigned earlier, count;
};

static void addPicture(struct bitReader *r, struct pictureSet *set, int32_t distance)
{
	if (set->count == 16)
		r->failed = true;
	else
		set->distances[set->count++] = distance;
}

/* st_ref_pic_set(), 7.3.7. set holds the set before this one. The set has to be derived (7.4.8), since the length of the
   next one depends on the number of its pictures. */
static void readPictureSet(struct bitReader *r, Boolean first, struct pictureSet *set)
{
	if (first || !readBit(r)) {
		uint32_t earlier = readCode(r), later = readCode(r);
		set->earlier = set->count = 0;
		if (earlier > 16 || later > 16 - earlier) {
			r->failed = true;
			return;
		}
		int32_t distance = 0;
		for (uint32_t i = 0; i < earlier + later; i++) {
			uint32_t step = readCode(r);
			readBit(r);
			if (step > INT16_MAX)
				r->failed = true;
			if (r->failed)
				return;
			if (i == earlier)
				distance = 0;
			distance += i < earlier ? -(int32_t)step - 1 : (int32_t)step + 1;
			addPicture(r, set, distance);
		}
		set->earlier = earlier;
		return;
	}

	const struct pictureSet from = *set;
	Boolean negative = readBit(r);
	uint32_t code = readCode(r);
	if (code > INT16_MAX)
		r->failed = true;
	if (r->failed)
		return;
	int32_t delta = negative ? -(int32_t)code - 1 : (int32_t)code + 1;
	Boolean kept[17];
	for (unsigned i = 0; i <= from.count; i++)
		kept[i] = readBit(r) || readBit(r);
	set->count = 0;
	for (int sign = -1; sign <= 1; sign += 2) {
		/* the pictures on the other side come first, the last one of them foremost, and then the reference itself */
		unsigned otherStart = sign < 0 ? from.earlier : 0, otherEnd = sign < 0 ? from.count : from.earlier;
		unsigned start = sign < 0 ? 0 : from.earlier, end = sign < 0 ? from.earlier : from.count;
		for (unsigned i = otherEnd; i-- > otherStart;) {
			if (kept[i] && (from.distances[i] + delta) * sign > 0)
				addPicture(r, set, from.distances[i] + delta);
		}
		if (kept[from.count] && delta * sign > 0)
			addPicture(r, set, delta);
		for (unsigned i = start; i < end; i++) {
			if (kept[i] && (from.distances[i] + delta) * sign > 0)
				addPicture(r, set, from.distances[i] + delta);
		}
		if (sign < 0)
			set->earlier = set->count;
	}
}

/* hrd_parameters(), E.2.2, with the common part */
static void skipHRDParameters265(struct bitReader *r, unsigned subLayers)
{
	Boolean nal = readBit(r), vcl = readBit(r), subPicture = false;
	if (nal || vcl) {
		subPicture = readBit(r);
		if (subPicture)
			readBits(r, 19);
		readBits(r, 8);
		if (subPicture)
			readBits(r, 4);
		readBits(r, 15);
	}
	for (unsigned i = 0; i < subLayers; i++) {
		Boolean lowDelay = false;
		uint32_t count = 0;
		if (readBit(r) || readBit(r))	// the picture rate is fixed
			readCode(r);
		else
			lowDelay = readBit(r);
		if (!lowDelay)
			count = readCode(r);
		if (count > 31)
			r->failed = true;
		for (uint32_t buffer = 0; buffer < (count + 1) * (nal + vcl) && !r->failed; buffer++) {
			for (int code = 0; code < (subPicture ? 4 : 2); code++)
				readCode(r);
			readBit(r);
		}
	}
}

/* vui_parameters(), E.2.1 */
static void readUsability265(struct bitReader *r, unsigned subLayers, struct videoParameters *video)
{
	readSignal(r, video);
	readBit(r);
	video->progressive = !readBit(r);
	readBit(r);
	if (readBit(r)) {	// default display window
		for (int i = 0; i < 4; i++)
			readCode(r);
	}
	if (readBit(r)) {	// timing
		readBits(r, 32);
		readBits(r, 32);
		if (readBit(r))
			readCode(r);
		if (readBit(r))
			skipHRDParameters265(r, subLayers);
	}
	if (readBit(r)) {	// bitstream restriction
		readBits(r, 3);
		uint32_t segmentation = readCode(r);
		if (segmentation < 4096)
			video->spatialSegmentation = segmentation;
		for (int i = 0; i < 4; i++)
			readCode(r);
	}
}

/* seq_parameter_set_rbsp(), 7.3.2.2, of the base layer up to its extensions. False when the set is cut short or breaks
   the limits of the standard. The width or the height is 0 when nothing is left of the picture. */
static Boolean readSequenceParameterSet265(const uint8_t *nal, size_t size, struct videoParameters *video,
	struct profile265 *profile)
{
	*video = unspecifiedVideo;
	struct bitReader reader = readerFor(nal, size, 2), *r = &reader;
	memset(profile, 0, sizeof(*profile));

	readBits(r, 4);
	unsigned subLayersMinus1 = readBits(r, 3);
	profile->nested = readBit(r);
	readProfile(r, subLayersMinus1, profile);
	readCode(r);
	video->chromaFormat = readCode(r);
	if (subLayersMinus1 > 6 || video->chromaFormat > 3)
		return false;
	if (video->chromaFormat == 3)
		readBit(r);
	uint32_t columns = readCode(r), rows = readCode(r);
	if (r->failed || columns > maxSideInMacroblocks * 16 || rows > maxSideInMacroblocks * 16)
		return false;
	int64_t width = columns, height = rows;
	if (readBit(r)) {	// conformance window
		unsigned unitX = video->chromaFormat == 1 || video->chromaFormat == 2 ? 2 : 1;
		unsigned unitY = video->chromaFormat == 1 ? 2 : 1;
		int64_t left = readCode(r), right = readCode(r), top = readCode(r), bottom = readCode(r);
		width -= (left + right) * unitX;
		height -= (top + bottom) * unitY;
	}
	video->width = width > 0 ? (int32_t)width : 0;
	video->height = height > 0 ? (int32_t)height : 0;
	uint32_t lumaDepth = readCode(r), chromaDepth = readCode(r), orderCountBits = readCode(r) + 4;
	if (r->failed || lumaDepth > 8 || chromaDepth > 8 || orderCountBits > 16)
		return false;
	video->lumaDepth = 8 + lumaDepth;
	video->chromaDepth = 8 + chromaDepth;

	for (unsigned i = readBit(r) ? 0 : subLayersMinus1; i <= subLayersMinus1; i++) {
		for (int code = 0; code < 3; code++)
			readCode(r);
	}
	for (int code = 0; code < 6; code++)	// the sizes of the blocks
		readCode(r);
	if (readBit(r) && readBit(r))
		skipScalingLists265(r);
	readBits(r, 2);
	if (readBit(r)) {	// PCM
		readBits(r, 8);
		readCode(r);
		readCode(r);
		readBit(r);
	}
	uint32_t pictureSets = readCode(r);
	if (pictureSets > 64)
		return false;
	struct pictureSet set;
	for (uint32_t i = 0; i < pictureSets && !r->failed; i++)
		readPictureSet(r, i == 0, &set);
	if (readBit(r)) {	// long-term reference pictures
		uint32_t pictures = readCode(r);
		if (pictures > 32)
			return false;
		for (uint32_t i = 0; i < pictures; i++)
			readBits(r, orderCountBits + 1);
	}
	readBits(r, 2);
	if (readBit(r))
		readUsability265(r, subLayersMinus1 + 1, video);
	return !r->failed;
}

/* The next message of supplemental enhancement information, 7.3.5. Its first bytes go into payload. */
static Boolean readMessage(struct bitReader *r, unsigned *type, unsigned *size, uint8_t payload[24])
{
	/* the unit ends with a byte 0x80, and maybe zeros */
	const uint8_t *last = r->end;
	while (last > r->next && last[-1] == 0)
		last--;
	if (last - r->next < 2 && (last == r->next || r->next[0] == 0x80))
		return false;
	unsigned *const numbers[] = { type, size };
	for (int i = 0; i < 2; i++) {
		uint32_t byte;
		*numbers[i] = 0;
		do {
			byte = readBits(r, 8);
			*numbers[i] += byte;
		} while (byte == 0xff);
	}
	for (unsigned i = 0; i < *size && !r->failed; i++) {
		uint8_t byte = readBits(r, 8);
		if (i < 24)
			payload[i] = byte;
	}
	return !r->failed;
}

/* What the messages say about the picture. The first message of a type counts. */
static void addMessageExtensions(CFMutableDictionaryRef extensions, const struct parameterSet *set)
{
	struct bitReader r = readerFor(set->nal, set->size, 2);
	unsigned type, size;
	uint8_t payload[24];
	while (readMessage(&r, &type, &size, payload)) {
		CFStringRef key;
		CFTypeRef value;
		if (type == 137 && size == 24) {
			key = kCMFormatDescriptionExtension_MasteringDisplayColorVolume;
		} else if (type == 144 && size == 4) {
			key = kCMFormatDescriptionExtension_ContentLightLevelInfo;
		} else if (type == 148 && size == 8) {
			key = kCMFormatDescriptionExtension_AmbientViewingEnvironment;
		} else {
			continue;
		}
		value = CFDataCreate(NULL, payload, size);
		CFDictionaryAddValue(extensions, key, value);
		CFRelease(value);
	}
}

/* Orders the units of the record: by type, by layer, and by the id of the set or the type of the first message. */
static Boolean readIdentifier265(struct parameterSet *set)
{
	struct bitReader r = readerFor(set->nal, set->size, 2);
	unsigned layer = (set->nal[0] & 1) << 5 | set->nal[1] >> 3;
	uint32_t identifier, highest;
	if (set->type == nalTypeVPS265) {
		highest = 15;
		identifier = readBits(&r, 4);
	} else if (set->type == nalTypeSPS265) {
		struct profile265 profile;
		highest = 15;
		readBits(&r, 4);
		unsigned subLayersMinus1 = readBits(&r, 3);
		if (layer == 0 || subLayersMinus1 != 7) {	// F.7.3.2.2.1
			readBit(&r);
			readProfile(&r, subLayersMinus1, &profile);
		}
		identifier = readCode(&r);
	} else if (set->type == nalTypePPS265) {
		highest = 63;
		identifier = readCode(&r);
		readCode(&r);
	} else {
		unsigned type = 0, size;
		uint8_t payload[24];
		highest = UINT16_MAX;
		if (!readMessage(&r, &type, &size, payload))
			return false;
		identifier = type;
	}
	set->identifier = set->type << 26 | layer << 20 | identifier;
	return !r.failed && identifier <= highest;
}

/* Sorts the NAL units, and keeps the first of those with the same id. */
static OSStatus collectH265ParameterSets(struct parameterSet *sets, size_t *setCount, size_t count,
	const uint8_t *const *nals, const size_t *sizes)
{
	for (size_t i = 0; i < count; i++) {
		if (nals[i] == NULL || sizes[i] == 0 || sizes[i] > UINT16_MAX)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		struct parameterSet set = { nals[i], sizes[i], (nals[i][0] >> 1) & 0x3f };
		Boolean message = set.type == nalTypePrefixSEI || set.type == nalTypeSuffixSEI;
		if (!message && set.type != nalTypeVPS265 && set.type != nalTypeSPS265 && set.type != nalTypePPS265)
			return kCMFormatDescriptionBridgeError_InvalidParameter;
		if (sizes[i] < 3 || (nals[i][0] & 0x80) != 0 || !readIdentifier265(&set))
			return kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription;
		size_t same = 0;
		while (same < *setCount && sets[same].identifier != set.identifier)
			same++;
		if (same == *setCount)
			insertSet(sets, setCount, set);
	}
	return noErr;
}

/* The record of the sets, and in video what the first sequence parameter set of the base layer says. */
static OSStatus copyH265Record(const struct parameterSet *sets, size_t count, int nalLength,
	struct videoParameters *video, CFDataRef *recordOut)
{
	struct profile265 profile, current;
	Boolean any = false, anyVPS = false;
	unsigned arrays = 0;
	for (size_t i = 0; i < count; i++) {
		if (i == 0 || sets[i].type != sets[i - 1].type)
			arrays++;
		if ((sets[i].identifier >> 20 & 0x3f) != 0)	// not the base layer
			continue;
		if (sets[i].type == nalTypeVPS265) {
			if (!readVideoParameterSet265(sets[i].nal, sets[i].size, &current))
				return kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription;
			if (!anyVPS)
				profile = current;
			anyVPS = true;
			if (memcmp(profile.general, current.general, sizeof(current.general)) != 0
				|| profile.subLayers != current.subLayers || profile.nested != current.nested)
				return kCMFormatDescriptionBridgeError_InvalidParameter;
		} else if (sets[i].type == nalTypeSPS265) {
			struct videoParameters other;
			if (!readSequenceParameterSet265(sets[i].nal, sets[i].size, &other, &current))
				return kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription;
			if (other.width == 0 || other.height == 0)
				return kCMFormatDescriptionError_InvalidParameter;
			if (!any) {
				*video = other;
				if (!anyVPS)
					profile = current;
			}
			any = true;
			if (other.width != video->width || other.height != video->height || other.chromaFormat != video->chromaFormat
				|| other.lumaDepth != video->lumaDepth || other.chromaDepth != video->chromaDepth
				|| other.spatialSegmentation != video->spatialSegmentation)
				return kCMFormatDescriptionBridgeError_InvalidParameter;
		}
	}
	if (!any)
		return kCMFormatDescriptionError_InvalidParameter;

	/* HEVCDecoderConfigurationRecord, ISO/IEC 14496-15. The parallelism type and the frame rate are 0, unknown. */
	CFMutableDataRef record = CFDataCreateMutable(NULL, 0);
	appendByte(record, 1);
	CFDataAppendBytes(record, profile.general, sizeof(profile.general));
	const uint8_t rest[] = { 0xf0 | video->spatialSegmentation >> 8, video->spatialSegmentation, 0xfc,
		0xfc | video->chromaFormat, 0xf8 | (video->lumaDepth - 8), 0xf8 | (video->chromaDepth - 8), 0, 0,
		profile.subLayers << 3 | profile.nested << 2 | (nalLength - 1), arrays };
	CFDataAppendBytes(record, rest, sizeof(rest));
	for (size_t start = 0, end; start < count; start = end) {
		for (end = start + 1; end < count && sets[end].type == sets[start].type; end++)
			;
		appendByte(record, 0x80 | sets[start].type);
		appendByte(record, (end - start) >> 8);
		appendByte(record, end - start);
		appendSets(record, sets + start, end - start);
	}
	*recordOut = record;
	return noErr;
}

static void addExtension(const void *key, const void *value, void *extensions)
{
	CFDictionarySetValue(extensions, key, value);
}

/* QUIRK: some results are not documented. The sets are kept in the order of their types and ids, and only the first one of
   those with the same id. The sequence parameter sets have to agree on the size, the chroma format and the bit depths, and
   the video parameter sets on the profile. The first sequence parameter set and the messages also give the extensions for
   the bit depth, the field count, the chroma location, the colors, the pixel aspect ratio and the light levels. The
   extensions of the caller replace them; a color primary or a chroma location for the top field replaces the related ones
   too. On an error *formatDescriptionOut stays as it is.
   Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/coremedia_hevc_parameter_sets.c */
OSStatus CMVideoFormatDescriptionCreateFromHEVCParameterSets(CFAllocatorRef allocator, size_t parameterSetCount,
	const uint8_t *const *parameterSetPointers, const size_t *parameterSetSizes, int NALUnitHeaderLength,
	CFDictionaryRef extensions, CMFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut == NULL || parameterSetCount == 0)
		return kCMFormatDescriptionError_InvalidParameter;
	if (parameterSetPointers == NULL || parameterSetSizes == NULL
		|| (NALUnitHeaderLength != 1 && NALUnitHeaderLength != 2 && NALUnitHeaderLength != 4))
		return kCMFormatDescriptionBridgeError_InvalidParameter;

	struct parameterSet *sets = calloc(parameterSetCount, sizeof(*sets));
	if (sets == NULL)
		return kCMFormatDescriptionError_AllocationFailed;
	size_t count = 0;
	struct videoParameters video;
	CFDataRef record = NULL;
	OSStatus status = collectH265ParameterSets(sets, &count, parameterSetCount, parameterSetPointers, parameterSetSizes);
	if (status == noErr)
		status = copyH265Record(sets, count, NALUnitHeaderLength, &video, &record);
	if (status == noErr) {
		video.hasUsability = true;	// the range is always told
		CFMutableDictionaryRef all = copyExtensions(&video, CFSTR("hvcC"), record);
		CFRelease(record);
		setInt(all, kCMFormatDescriptionExtension_BitsPerComponent, MAX(video.lumaDepth, video.chromaDepth));
		for (size_t i = 0; i < count; i++) {
			if (sets[i].type >= nalTypePrefixSEI)
				addMessageExtensions(all, &sets[i]);
		}
		if (extensions != NULL) {
			if (CFDictionaryContainsKey(extensions, kCMFormatDescriptionExtension_ColorPrimaries)) {
				CFDictionaryRemoveValue(all, kCMFormatDescriptionExtension_TransferFunction);
				CFDictionaryRemoveValue(all, kCMFormatDescriptionExtension_YCbCrMatrix);
			}
			if (CFDictionaryContainsKey(extensions, kCMFormatDescriptionExtension_ChromaLocationTopField))
				CFDictionaryRemoveValue(all, kCMFormatDescriptionExtension_ChromaLocationBottomField);
			CFDictionaryApplyFunction(extensions, addExtension, all);
		}
		status = CMVideoFormatDescriptionCreate(allocator, kCMVideoCodecType_HEVC, video.width, video.height, all,
			formatDescriptionOut);
		CFRelease(all);
	}
	free(sets);
	return status;
}
