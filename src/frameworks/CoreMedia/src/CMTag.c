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

// CMTag: a category and a typed 64-bit value, passed around by value.

#include <CoreMedia/CoreMedia.h>
#include <string.h>

_Static_assert(sizeof(CMTag) == 16, "CMTag has no padding");

#define TAG(category_, dataType_, value_) \
	{ .category = kCMTagCategory_##category_, .dataType = kCMTagDataType_##dataType_, .value = (value_) }

const CMTag kCMTagInvalid = TAG(Undefined, Invalid, 0);
const CMTag kCMTagMediaTypeVideo = TAG(MediaType, OSType, kCMMediaType_Video);
const CMTag kCMTagMediaTypeAudio = TAG(MediaType, OSType, kCMMediaType_Audio);
const CMTag kCMTagMediaTypeMetadata = TAG(MediaType, OSType, kCMMediaType_Metadata);
const CMTag kCMTagMediaSubTypeMebx = TAG(MediaSubType, OSType, 'mebx');
// GUESS: packing and projection tags hold OSType values, stereo tags hold flags.
const CMTag kCMTagPackingTypeNone = TAG(PackingType, OSType, kCMPackingType_None);
const CMTag kCMTagPackingTypeSideBySide = TAG(PackingType, OSType, kCMPackingType_SideBySide);
const CMTag kCMTagPackingTypeOverUnder = TAG(PackingType, OSType, kCMPackingType_OverUnder);
const CMTag kCMTagProjectionTypeRectangular = TAG(ProjectionType, OSType, kCMProjectionType_Rectangular);
const CMTag kCMTagProjectionTypeEquirectangular = TAG(ProjectionType, OSType, kCMProjectionType_Equirectangular);
const CMTag kCMTagProjectionTypeFisheye = TAG(ProjectionType, OSType, kCMProjectionType_Fisheye);
const CMTag kCMTagStereoInterpretationOrderReversed = TAG(StereoViewInterpretation, Flags,
	kCMStereoViewInterpretation_StereoOrderReversed);
const CMTag kCMTagStereoLeftAndRightEye = TAG(StereoView, Flags, kCMStereoView_LeftEye | kCMStereoView_RightEye);
const CMTag kCMTagStereoLeftEye = TAG(StereoView, Flags, kCMStereoView_LeftEye);
const CMTag kCMTagStereoRightEye = TAG(StereoView, Flags, kCMStereoView_RightEye);
const CMTag kCMTagStereoNone = TAG(StereoView, Flags, kCMStereoView_None);

static CMTag makeTag(CMTagCategory category, CMTagDataType dataType, uint64_t value)
{
	return (CMTag){ .category = category, .dataType = dataType, .value = value };
}

CMTag CMTagMakeWithSInt64Value(CMTagCategory category, int64_t value)
{
	return makeTag(category, kCMTagDataType_SInt64, (uint64_t)value);
}

CMTag CMTagMakeWithFloat64Value(CMTagCategory category, Float64 value)
{
	uint64_t bits;
	memcpy(&bits, &value, sizeof(bits));
	return makeTag(category, kCMTagDataType_Float64, bits);
}

CMTag CMTagMakeWithOSTypeValue(CMTagCategory category, OSType value)
{
	return makeTag(category, kCMTagDataType_OSType, value);
}

CMTag CMTagMakeWithFlagsValue(CMTagCategory category, uint64_t flagsForTag)
{
	return makeTag(category, kCMTagDataType_Flags, flagsForTag);
}

CMTagDataType CMTagGetValueDataType(CMTag tag) { return tag.dataType; }
Boolean CMTagHasSInt64Value(CMTag tag) { return tag.dataType == kCMTagDataType_SInt64; }
Boolean CMTagHasFloat64Value(CMTag tag) { return tag.dataType == kCMTagDataType_Float64; }
Boolean CMTagHasOSTypeValue(CMTag tag) { return tag.dataType == kCMTagDataType_OSType; }
Boolean CMTagHasFlagsValue(CMTag tag) { return tag.dataType == kCMTagDataType_Flags; }

// A getter of the wrong type returns 0; the documentation only says to check the type first.
int64_t CMTagGetSInt64Value(CMTag tag) { return CMTagHasSInt64Value(tag) ? (int64_t)tag.value : 0; }
OSType CMTagGetOSTypeValue(CMTag tag) { return CMTagHasOSTypeValue(tag) ? (OSType)tag.value : 0; }
uint64_t CMTagGetFlagsValue(CMTag tag) { return CMTagHasFlagsValue(tag) ? tag.value : 0; }

Float64 CMTagGetFloat64Value(CMTag tag)
{
	Float64 value = 0;
	if (CMTagHasFloat64Value(tag))
		memcpy(&value, &tag.value, sizeof(value));
	return value;
}

Boolean CMTagEqualToTag(CMTag tag1, CMTag tag2)
{
	return tag1.category == tag2.category && tag1.dataType == tag2.dataType && tag1.value == tag2.value;
}

#define ORDER(a, b) ((a) < (b) ? kCFCompareLessThan : kCFCompareGreaterThan)

// A signed key with the IEEE 754 total order: unlike <, it places -0, +0 and every NaN.
static int64_t floatKey(uint64_t bits)
{
	int64_t key = (int64_t)bits;
	return key ^ (int64_t)((uint64_t)(key >> 63) >> 1);
}

// GUESS: the order is category, data type, then the value as its type reads it.
CFComparisonResult CMTagCompare(CMTag tag1, CMTag tag2)
{
	if (tag1.category != tag2.category)
		return ORDER(tag1.category, tag2.category);
	if (tag1.dataType != tag2.dataType)
		return ORDER(tag1.dataType, tag2.dataType);
	if (tag1.value == tag2.value)
		return kCFCompareEqualTo;
	if (tag1.dataType == kCMTagDataType_SInt64)
		return ORDER((int64_t)tag1.value, (int64_t)tag2.value);
	if (tag1.dataType == kCMTagDataType_Float64)
		return ORDER(floatKey(tag1.value), floatKey(tag2.value));
	return ORDER(tag1.value, tag2.value);
}

CFHashCode CMTagHash(CMTag tag)
{
	uint64_t h = tag.value ^ (((uint64_t)tag.category << 32 | tag.dataType) * 0x9E3779B97F4A7C15ULL);
	h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ULL;
	h = (h ^ (h >> 27)) * 0x94D049BB133111EBULL;
	return (CFHashCode)(h ^ (h >> 31));
}

CFStringRef CMTagCopyDescription(CFAllocatorRef allocator, CMTag tag)
{
	switch (tag.dataType) {
		case kCMTagDataType_SInt64:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("CMTag{category=0x%08x, SInt64=%lld}"),
				(unsigned)tag.category, (long long)tag.value);
		case kCMTagDataType_Float64:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("CMTag{category=0x%08x, Float64=%g}"),
				(unsigned)tag.category, CMTagGetFloat64Value(tag));
		case kCMTagDataType_OSType:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("CMTag{category=0x%08x, OSType=0x%08x}"),
				(unsigned)tag.category, (unsigned)tag.value);
		case kCMTagDataType_Flags:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("CMTag{category=0x%08x, Flags=0x%llx}"),
				(unsigned)tag.category, (unsigned long long)tag.value);
		default:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("CMTag{invalid}"));
	}
}

// GUESS: the number encoding. All three are SInt64 numbers, the value as its 64 bits whatever its type.
CFDictionaryRef CMTagCopyAsDictionary(CMTag tag, CFAllocatorRef allocator)
{
	if (!CMTagIsValid(tag))
		return NULL;
	const int64_t fields[3] = { tag.category, tag.dataType, (int64_t)tag.value };
	const void *keys[3] = { kCMTagCategoryKey, kCMTagDataTypeKey, kCMTagValueKey };
	const void *values[3];
	CFIndex made = 0;
	while (made < 3 && (values[made] = CFNumberCreate(allocator, kCFNumberSInt64Type, &fields[made])) != NULL)
		made++;
	CFDictionaryRef dict = made == 3 ? CFDictionaryCreate(allocator, keys, values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
	while (made > 0)
		CFRelease(values[--made]);
	return dict;
}

static Boolean readNumber(CFDictionaryRef dict, CFStringRef key, int64_t *out)
{
	CFTypeRef number = CFDictionaryGetValue(dict, key);
	return number != NULL && CFGetTypeID(number) == CFNumberGetTypeID() && !CFNumberIsFloatType(number)
		&& CFNumberGetValue(number, kCFNumberSInt64Type, out);
}

CMTag CMTagMakeFromDictionary(CFDictionaryRef dict)
{
	int64_t category, dataType, value;
	if (dict == NULL || CFGetTypeID(dict) != CFDictionaryGetTypeID()
		|| !readNumber(dict, kCMTagCategoryKey, &category) || !readNumber(dict, kCMTagDataTypeKey, &dataType)
		|| !readNumber(dict, kCMTagValueKey, &value) || category < 0 || category > UINT32_MAX
		|| dataType < 0 || dataType > UINT32_MAX)
		return kCMTagInvalid;
	CMTag tag = makeTag((CMTagCategory)category, (CMTagDataType)dataType, (uint64_t)value);
	return CMTagIsValid(tag) ? tag : kCMTagInvalid;
}
