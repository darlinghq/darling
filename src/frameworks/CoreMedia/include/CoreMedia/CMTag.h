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

#ifndef _CMTAG_H_
#define _CMTAG_H_

#include <CoreMedia/CMBase.h>
#include <CoreMedia/CMFormatDescription.h>

// Apple documents these names and types but no numbers: every value marked GUESS is Darling's own.

CF_IMPLICIT_BRIDGING_ENABLED

typedef CF_ENUM(FourCharCode, CMTagCategory) {
	kCMTagCategory_Undefined = 0, // GUESS
	kCMTagCategory_MediaType = 'mdia', // GUESS
	kCMTagCategory_MediaSubType = 'msub', // GUESS
	kCMTagCategory_TrackID = 'trak', // GUESS
	kCMTagCategory_ChannelID = 'chnl', // GUESS
	kCMTagCategory_VideoLayerID = 'vlay', // GUESS
	kCMTagCategory_PixelFormat = 'pixf', // GUESS
	kCMTagCategory_PackingType = 'pack', // GUESS
	kCMTagCategory_ProjectionType = 'proj', // GUESS
	kCMTagCategory_StereoView = 'eyes', // GUESS
	kCMTagCategory_StereoViewInterpretation = 'eyei', // GUESS
};

typedef CF_ENUM(uint32_t, CMTagDataType) {
	kCMTagDataType_Invalid = 0, // GUESS
	kCMTagDataType_SInt64 = 2, // GUESS
	kCMTagDataType_Float64 = 3, // GUESS
	kCMTagDataType_OSType = 5, // GUESS
	kCMTagDataType_Flags = 7, // GUESS
};

typedef uint64_t CMTagValue;

// GUESS: the member order; the documentation names the three members and their types.
typedef struct CMTag {
	CMTagCategory category;
	CMTagDataType dataType;
	CMTagValue value;
} CMTag;

typedef CF_ENUM(OSStatus, CMTagError) {
	kCMTagError_ParamErr = -15730, // GUESS
	kCMTagError_AllocationFailed = -15731, // GUESS
};

typedef CF_ENUM(uint64_t, CMPackingType) {
	kCMPackingType_None = 'none', // GUESS
	kCMPackingType_SideBySide = 'side', // GUESS
	kCMPackingType_OverUnder = 'over', // GUESS
};

typedef CF_ENUM(uint64_t, CMProjectionType) {
	kCMProjectionType_Rectangular = 'rect', // GUESS
	kCMProjectionType_Equirectangular = 'equi', // GUESS
	kCMProjectionType_HalfEquirectangular = 'hequ', // GUESS
	kCMProjectionType_Fisheye = 'fish', // GUESS
	kCMProjectionType_ParametricImmersive = 'prim', // GUESS
};

typedef CF_OPTIONS(uint64_t, CMStereoViewComponents) {
	kCMStereoView_None = 0, // GUESS
	kCMStereoView_LeftEye = 1 << 0, // GUESS
	kCMStereoView_RightEye = 1 << 1, // GUESS
};

typedef CF_OPTIONS(uint64_t, CMStereoViewInterpretationOptions) {
	kCMStereoViewInterpretation_Default = 0, // GUESS
	kCMStereoViewInterpretation_StereoOrderReversed = 1 << 0, // GUESS
	kCMStereoViewInterpretation_AdditionalViews = 1 << 1, // GUESS
};

CM_EXPORT const CMTag kCMTagInvalid API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagMediaTypeVideo API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagMediaTypeAudio API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagMediaTypeMetadata API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagMediaSubTypeMebx API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagPackingTypeNone API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagPackingTypeSideBySide API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagPackingTypeOverUnder API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagProjectionTypeRectangular API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagProjectionTypeEquirectangular API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagProjectionTypeFisheye API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagStereoInterpretationOrderReversed API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagStereoLeftAndRightEye API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagStereoLeftEye API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagStereoRightEye API_AVAILABLE(macos(14.0));
CM_EXPORT const CMTag kCMTagStereoNone API_AVAILABLE(macos(14.0));

CM_EXPORT CMTag CMTagMakeWithSInt64Value(CMTagCategory category, int64_t value) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTag CMTagMakeWithFloat64Value(CMTagCategory category, Float64 value) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTag CMTagMakeWithOSTypeValue(CMTagCategory category, OSType value) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTag CMTagMakeWithFlagsValue(CMTagCategory category, uint64_t flagsForTag) API_AVAILABLE(macos(14.0));

static inline CMTagCategory CMTagGetCategory(CMTag tag) { return tag.category; }
static inline CMTagValue CMTagGetValue(CMTag tag) { return tag.value; }
static inline Boolean CMTagHasCategory(CMTag tag, CMTagCategory category) { return tag.category == category; }
static inline Boolean CMTagCategoryEqualToTagCategory(CMTag tag1, CMTag tag2) { return tag1.category == tag2.category; }
static inline Boolean CMTagCategoryValueEqualToValue(CMTag tag1, CMTag tag2) { return tag1.value == tag2.value; }

// GUESS: valid means a known data type; the category is not judged.
static inline Boolean CMTagIsValid(CMTag tag)
{
	return tag.dataType == kCMTagDataType_SInt64 || tag.dataType == kCMTagDataType_Float64
		|| tag.dataType == kCMTagDataType_OSType || tag.dataType == kCMTagDataType_Flags;
}

CM_EXPORT CMTagDataType CMTagGetValueDataType(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagHasSInt64Value(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagHasFloat64Value(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagHasOSTypeValue(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagHasFlagsValue(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT int64_t CMTagGetSInt64Value(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Float64 CMTagGetFloat64Value(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT OSType CMTagGetOSTypeValue(CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT uint64_t CMTagGetFlagsValue(CMTag tag) API_AVAILABLE(macos(14.0));

CM_EXPORT Boolean CMTagEqualToTag(CMTag tag1, CMTag tag2) API_AVAILABLE(macos(14.0));
CM_EXPORT CFComparisonResult CMTagCompare(CMTag tag1, CMTag tag2) API_AVAILABLE(macos(14.0));
CM_EXPORT CFHashCode CMTagHash(CMTag tag) API_AVAILABLE(macos(14.0));

CM_EXPORT CFStringRef CMTagCopyDescription(CFAllocatorRef allocator, CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT CFDictionaryRef CMTagCopyAsDictionary(CMTag tag, CFAllocatorRef allocator) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTag CMTagMakeFromDictionary(CFDictionaryRef dict) API_AVAILABLE(macos(14.0));

CF_IMPLICIT_BRIDGING_DISABLED

#endif
