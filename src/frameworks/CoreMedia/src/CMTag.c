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
#include "CMClass.h"
#include <string.h>

_Static_assert(sizeof(CMTag) == 16, "CMTag has no padding");

#define TAG(category_, dataType_, value_) \
	{ .category = kCMTagCategory_##category_, .dataType = kCMTagDataType_##dataType_, .value = (value_) }

const CMTag kCMTagInvalid = TAG(Undefined, Invalid, 0);
const CMTag kCMTagMediaTypeVideo = TAG(MediaType, OSType, kCMMediaType_Video);
const CMTag kCMTagMediaTypeAudio = TAG(MediaType, OSType, kCMMediaType_Audio);
const CMTag kCMTagMediaTypeMetadata = TAG(MediaType, OSType, kCMMediaType_Metadata);
const CMTag kCMTagMediaSubTypeMebx = TAG(MediaSubType, OSType, 'mebx');
const CMTag kCMTagPackingTypeNone = TAG(PackingType, OSType, kCMPackingType_None);
const CMTag kCMTagPackingTypeSideBySide = TAG(PackingType, OSType, kCMPackingType_SideBySide);
const CMTag kCMTagPackingTypeOverUnder = TAG(PackingType, OSType, kCMPackingType_OverUnder);
const CMTag kCMTagProjectionTypeRectangular = TAG(ProjectionType, OSType, kCMProjectionType_Rectangular);
const CMTag kCMTagProjectionTypeEquirectangular = TAG(ProjectionType, OSType, kCMProjectionType_Equirectangular);
const CMTag kCMTagProjectionTypeHalfEquirectangular = TAG(ProjectionType, OSType,
	kCMProjectionType_HalfEquirectangular);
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

// A getter of another type converts the raw value.
int64_t CMTagGetSInt64Value(CMTag tag) { return (int64_t)tag.value; }
OSType CMTagGetOSTypeValue(CMTag tag) { return (OSType)tag.value; }
uint64_t CMTagGetFlagsValue(CMTag tag) { return tag.value; }

Float64 CMTagGetFloat64Value(CMTag tag)
{
	Float64 value;
	memcpy(&value, &tag.value, sizeof(value));
	return value;
}

Boolean CMTagEqualToTag(CMTag tag1, CMTag tag2)
{
	return tag1.category == tag2.category && tag1.dataType == tag2.dataType && tag1.value == tag2.value;
}

#define ORDER(a, b) ((a) < (b) ? kCFCompareLessThan : (a) > (b) ? kCFCompareGreaterThan : kCFCompareEqualTo)

// SInt64 values compare unsigned. Floating point values compare as numbers: NaN equals any, and -0 equals 0.
CFComparisonResult CMTagCompare(CMTag tag1, CMTag tag2)
{
	if (tag1.category != tag2.category)
		return ORDER(tag1.category, tag2.category);
	if (tag1.dataType != tag2.dataType)
		return ORDER(tag1.dataType, tag2.dataType);
	if (tag1.dataType == kCMTagDataType_Float64)
		return ORDER(CMTagGetFloat64Value(tag1), CMTagGetFloat64Value(tag2));
	return ORDER(tag1.value, tag2.value);
}

CFHashCode CMTagHash(CMTag tag)
{
	uint64_t h = tag.value ^ (((uint64_t)tag.category << 32 | tag.dataType) * 0x9E3779B97F4A7C15ULL);
	h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ULL;
	h = (h ^ (h >> 27)) * 0x94D049BB133111EBULL;
	return (CFHashCode)(h ^ (h >> 31));
}

// The characters of a four character code, which end at its first zero byte.
static void fourChars(uint32_t code, char chars[5])
{
	for (int i = 0; i < 4; i++)
		chars[i] = (char)(code >> (24 - 8 * i));
	chars[4] = 0;
}

CFStringRef CMTagCopyDescription(CFAllocatorRef allocator, CMTag tag)
{
	char category[5], code[5];
	fourChars(tag.category, category);
	switch (tag.dataType) {
		case kCMTagDataType_Invalid:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s'{INVALID}"), category);
		case kCMTagDataType_SInt64:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s' value:%lld <int64>}"), category,
				(long long)tag.value);
		case kCMTagDataType_Float64:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s' value:%.2f <Flt64>}"), category,
				CMTagGetFloat64Value(tag));
		case kCMTagDataType_OSType:
			fourChars((uint32_t)tag.value, code);
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s' value:'%s' <OSType>}"), category, code);
		case kCMTagDataType_Flags:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s' value:0x%llx <flags>}"), category,
				(unsigned long long)tag.value);
		default:
			return CFStringCreateWithFormat(allocator, NULL, CFSTR("{category:'%s' value:<raw:0x%llx type:%u>}"),
				category, (unsigned long long)tag.value, (unsigned)tag.dataType);
	}
}

// All three are SInt64 numbers, the value as its 64 bits whatever the data type, known or not.
CFDictionaryRef CMTagCopyAsDictionary(CMTag tag, CFAllocatorRef allocator)
{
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

Boolean _CMTagReadDictionary(CFDictionaryRef dict, CMTag *tagOut)
{
	int64_t category, dataType, value;
	if (dict == NULL || CFGetTypeID(dict) != CFDictionaryGetTypeID()
		|| !readNumber(dict, kCMTagCategoryKey, &category) || !readNumber(dict, kCMTagDataTypeKey, &dataType)
		|| !readNumber(dict, kCMTagValueKey, &value) || category < 0 || category > UINT32_MAX
		|| dataType < 0 || dataType > UINT32_MAX)
		return false;
	*tagOut = makeTag((CMTagCategory)category, (CMTagDataType)dataType, (uint64_t)value);
	return true;
}

CMTag CMTagMakeFromDictionary(CFDictionaryRef dict)
{
	CMTag tag;
	return _CMTagReadDictionary(dict, &tag) ? tag : kCMTagInvalid;
}

// Private FigTag exports mirroring the public CMTag symbols.
extern const CMTag kFigTagInvalid;
extern const CMTag kFigTagMediaTypeVideo;
extern const CMTag kFigTagMediaTypeMetadata;
extern const CMTag kFigTagMediaSubTypeMebx;
extern const CMTag kFigTagPackingTypeNone;
extern const CMTag kFigTagPackingTypeSideBySide;
extern const CMTag kFigTagPackingTypeOverUnder;
extern const CMTag kFigTagProjectionTypeRectangular;
extern const CMTag kFigTagProjectionTypeFisheye;
extern const CMTag kFigTagStereoLeftAndRightEye;
extern const CMTag kFigTagStereoLeftEye;
extern const CMTag kFigTagStereoRightEye;
extern const CMTag kFigTagStereoNone;
extern const CMTag kFigTagResourceTypeVenueDescription;

const CMTag kFigTagInvalid = TAG(Undefined, Invalid, 0);
const CMTag kFigTagMediaTypeVideo = TAG(MediaType, OSType, kCMMediaType_Video);
const CMTag kFigTagMediaTypeMetadata = TAG(MediaType, OSType, kCMMediaType_Metadata);
const CMTag kFigTagMediaSubTypeMebx = TAG(MediaSubType, OSType, 'mebx');
const CMTag kFigTagPackingTypeNone = TAG(PackingType, OSType, kCMPackingType_None);
const CMTag kFigTagPackingTypeSideBySide = TAG(PackingType, OSType, kCMPackingType_SideBySide);
const CMTag kFigTagPackingTypeOverUnder = TAG(PackingType, OSType, kCMPackingType_OverUnder);
const CMTag kFigTagProjectionTypeRectangular = TAG(ProjectionType, OSType, kCMProjectionType_Rectangular);
const CMTag kFigTagProjectionTypeFisheye = TAG(ProjectionType, OSType, kCMProjectionType_Fisheye);
const CMTag kFigTagStereoLeftAndRightEye = TAG(StereoView, Flags, kCMStereoView_LeftEye | kCMStereoView_RightEye);
const CMTag kFigTagStereoLeftEye = TAG(StereoView, Flags, kCMStereoView_LeftEye);
const CMTag kFigTagStereoRightEye = TAG(StereoView, Flags, kCMStereoView_RightEye);
const CMTag kFigTagStereoNone = TAG(StereoView, Flags, kCMStereoView_None);

// GUESS: no permitted source gives the category or OSType value of kFigTagResourceTypeVenueDescription;
// use a distinct private category/OSType so it never collides with kFigTagInvalid or any public CMTag.
const CMTag kFigTagResourceTypeVenueDescription = {
	.category = 'rsrc',
	.dataType = kCMTagDataType_OSType,
	.value = 'vend',
};

int64_t FigTagGetSInt64Value(CMTag tag);
int64_t FigTagGetSInt64Value(CMTag tag)
{
	return CMTagGetSInt64Value(tag);
}

Boolean FigTagEqualToTag(CMTag tag1, CMTag tag2);
Boolean FigTagEqualToTag(CMTag tag1, CMTag tag2)
{
	return CMTagEqualToTag(tag1, tag2);
}
