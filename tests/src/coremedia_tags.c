// CFLAGS: -framework CoreMedia -framework CoreVideo -framework CoreFoundation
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

// CMTag, CMTagCollection and CMTaggedBufferGroup, as https://developer.apple.com/documentation/coremedia documents
// them. Enumeration values are not documented and only their use is checked. Prints PASS when everything holds;
// the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static void testTags(void)
{
	CMTag sint = CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -5);
	CMTag real = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, -2.5);
	CMTag code = CMTagMakeWithOSTypeValue(kCMTagCategory_PixelFormat, 'BGRA');
	CMTag flags = CMTagMakeWithFlagsValue(kCMTagCategory_StereoView, UINT64_MAX);

	CHECK(CMTagIsValid(sint) && CMTagIsValid(real) && CMTagIsValid(code) && CMTagIsValid(flags));
	CHECK(!CMTagIsValid(kCMTagInvalid));
	CHECK(CMTagGetCategory(sint) == kCMTagCategory_TrackID && CMTagHasCategory(sint, kCMTagCategory_TrackID));
	CHECK(CMTagGetValueDataType(sint) == kCMTagDataType_SInt64);
	CHECK(CMTagHasSInt64Value(sint) && !CMTagHasFloat64Value(sint) && !CMTagHasOSTypeValue(sint));
	CHECK(CMTagHasFloat64Value(real) && CMTagHasOSTypeValue(code) && CMTagHasFlagsValue(flags));
	CHECK(CMTagGetSInt64Value(sint) == -5 && CMTagGetFloat64Value(real) == -2.5);
	CHECK(CMTagGetOSTypeValue(code) == 'BGRA' && CMTagGetFlagsValue(flags) == UINT64_MAX);
	CHECK(CMTagGetValue(flags) == UINT64_MAX);
	// a getter of another type returns 0
	CHECK(CMTagGetSInt64Value(code) == 0 && CMTagGetFlagsValue(sint) == 0);

	CHECK(CMTagEqualToTag(sint, CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -5)));
	CHECK(!CMTagEqualToTag(sint, CMTagMakeWithSInt64Value(kCMTagCategory_ChannelID, -5)));
	CMTag asFlags = CMTagMakeWithFlagsValue(kCMTagCategory_TrackID, (uint64_t)-5);
	CHECK(!CMTagEqualToTag(sint, asFlags) && CMTagCategoryValueEqualToValue(sint, asFlags));
	CHECK(CMTagCategoryEqualToTagCategory(sint, asFlags) && !CMTagCategoryEqualToTagCategory(sint, real));
	CHECK(CMTagHash(sint) == CMTagHash(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -5)));
	CHECK(CMTagHash(sint) != CMTagHash(asFlags));

	// signed and floating point values order by value, not by their bits
	CHECK(CMTagCompare(sint, sint) == kCFCompareEqualTo);
	CHECK(CMTagCompare(sint, CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 3)) == kCFCompareLessThan);
	CHECK(CMTagCompare(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 3), sint) == kCFCompareGreaterThan);
	CHECK(CMTagCompare(real, CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, -3.0)) == kCFCompareGreaterThan);
	CMTag zero = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, 0.0);
	CMTag negativeZero = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, -0.0);
	CHECK(!CMTagEqualToTag(zero, negativeZero) && CMTagCompare(zero, negativeZero) != kCFCompareEqualTo);

	CHECK(CMTagGetOSTypeValue(kCMTagMediaTypeVideo) == kCMMediaType_Video);
	CHECK(CMTagHasCategory(kCMTagMediaTypeAudio, kCMTagCategory_MediaType));
	CHECK(CMTagGetOSTypeValue(kCMTagPackingTypeSideBySide) == kCMPackingType_SideBySide);
	CHECK(CMTagGetFlagsValue(kCMTagStereoLeftAndRightEye)
		== (CMTagGetFlagsValue(kCMTagStereoLeftEye) | CMTagGetFlagsValue(kCMTagStereoRightEye)));
	CHECK(CMTagGetFlagsValue(kCMTagStereoNone) == kCMStereoView_None && CMTagIsValid(kCMTagStereoNone));
}

static Boolean isStereo(CMTag tag, void *context)
{
	return CMTagHasCategory(tag, kCMTagCategory_StereoView);
}

static void countTag(CMTag tag, void *context)
{
	(*(int *)context)++;
}

static void testCollections(void)
{
	const CMTag video = kCMTagMediaTypeVideo, left = kCMTagStereoLeftEye, right = kCMTagStereoRightEye;
	const CMTag given[3] = { left, video, left };
	CMTagCollectionRef a = NULL, b = NULL, result = NULL;
	CMTag buffer[4];
	CMItemCount copied = 99;

	CHECK(CMTagCollectionCreate(NULL, given, 3, &a) == noErr && a != NULL);
	CHECK(CFGetTypeID(a) == CMTagCollectionGetTypeID());
	CHECK(CMTagCollectionGetCount(a) == 2 && !CMTagCollectionIsEmpty(a));
	CHECK(CMTagCollectionContainsTag(a, video) && CMTagCollectionContainsTag(a, left));
	CHECK(!CMTagCollectionContainsTag(a, right));
	CHECK(CMTagCollectionContainsSpecifiedTags(a, given, 3));
	CHECK(CMTagCollectionContainsCategory(a, kCMTagCategory_StereoView));
	CHECK(CMTagCollectionGetCountOfCategory(a, kCMTagCategory_PackingType) == 0);
	CHECK(CMTagCollectionCountTagsWithFilterFunction(a, isStereo, NULL) == 1);
	CHECK(CMTagEqualToTag(CMTagCollectionApplyUntil(a, isStereo, NULL), left));
	int applied = 0;
	CMTagCollectionApply(a, countTag, &applied);
	CHECK(applied == 2);
	CHECK(CMTagCollectionGetTags(a, buffer, 4, &copied) == noErr && copied == 2);
	CHECK(CMTagCollectionGetTags(a, buffer, 1, &copied) == kCMTagCollectionError_ExhaustedBufferSize && copied == 1);
	CHECK(CMTagCollectionGetTagsWithCategory(a, kCMTagCategory_StereoView, buffer, 1, &copied) == noErr);
	CHECK(copied == 1 && CMTagEqualToTag(buffer[0], left));

	CHECK(CMTagCollectionCreate(NULL, &kCMTagInvalid, 1, &result) == kCMTagCollectionError_InvalidTag);
	CHECK(result == NULL);
	CHECK(CMTagCollectionCreate(NULL, NULL, 1, &result) == kCMTagCollectionError_ParamErr);

	const CMTag other[2] = { right, video };
	CHECK(CMTagCollectionCreate(NULL, other, 2, &b) == noErr);
	CHECK(CMTagCollectionCreateUnion(a, b, &result) == noErr && CMTagCollectionGetCount(result) == 3);
	CHECK(CMTagCollectionContainsTagsOfCollection(result, a) && CMTagCollectionContainsTagsOfCollection(result, b));
	CHECK(!CMTagCollectionContainsTagsOfCollection(a, result));
	CFRelease(result);
	CHECK(CMTagCollectionCreateIntersection(a, b, &result) == noErr && CMTagCollectionGetCount(result) == 1);
	CHECK(CMTagCollectionContainsTag(result, video));
	CFRelease(result);
	CHECK(CMTagCollectionCreateDifference(a, b, &result) == noErr && CMTagCollectionGetCount(result) == 1);
	CHECK(CMTagCollectionContainsTag(result, left));
	CFRelease(result);
	CHECK(CMTagCollectionCreateExclusiveOr(a, b, &result) == noErr && CMTagCollectionGetCount(result) == 2);
	CHECK(CMTagCollectionContainsTag(result, left) && CMTagCollectionContainsTag(result, right));
	CFRelease(result);
	const CMTagCategory categories[2] = { kCMTagCategory_MediaType, kCMTagCategory_MediaType };
	CHECK(CMTagCollectionCopyTagsOfCategories(NULL, a, categories, 2, &result) == noErr);
	CHECK(CMTagCollectionGetCount(result) == 1 && CMTagCollectionContainsTag(result, video));
	CFRelease(result);

	// a capacity of 2; an addition that does not fit, or has an invalid tag, adds nothing
	CMMutableTagCollectionRef m = NULL;
	CHECK(CMTagCollectionCreateMutable(NULL, 2, &m) == noErr && CMTagCollectionIsEmpty(m));
	CHECK(CMTagCollectionAddTag(m, video) == noErr && CMTagCollectionAddTag(m, video) == noErr);
	CHECK(CMTagCollectionGetCount(m) == 1);
	CMTag two[2] = { left, right }, bad[2] = { left, kCMTagInvalid };
	CHECK(CMTagCollectionAddTagsFromArray(m, two, 2) != noErr && CMTagCollectionGetCount(m) == 1);
	CHECK(CMTagCollectionAddTagsFromArray(m, bad, 2) == kCMTagCollectionError_InvalidTag);
	CHECK(CMTagCollectionGetCount(m) == 1);
	CHECK(CMTagCollectionAddTag(m, left) == noErr && CMTagCollectionGetCount(m) == 2);
	// equal content is equal, whatever the order it was added in and whether it is mutable
	CHECK(CFEqual(a, m) && CFHash(a) == CFHash(m));
	CHECK(CMTagCollectionRemoveTag(m, right) == kCMTagCollectionError_TagNotFound);
	CHECK(CMTagCollectionRemoveTag(m, video) == noErr && CMTagCollectionGetCount(m) == 1);
	CHECK(CMTagCollectionContainsTag(m, left));
	CHECK(CMTagCollectionAddTagsFromCollection(m, a) == noErr && CMTagCollectionGetCount(m) == 2);
	// removing either tag keeps the other, whichever of them is stored first
	CHECK(CMTagCollectionRemoveTag(m, left) == noErr && CMTagCollectionContainsTag(m, video));
	CHECK(!CMTagCollectionContainsTag(m, left) && CMTagCollectionAddTag(m, left) == noErr);
	CHECK(CMTagCollectionRemoveAllTagsOfCategory(m, kCMTagCategory_StereoView) == noErr);
	CHECK(CMTagCollectionGetCount(m) == 1 && CMTagCollectionContainsTag(m, video));
	CHECK(CMTagCollectionRemoveAllTags(m) == noErr && CMTagCollectionIsEmpty(m));
	CHECK(CMTagCollectionAddTag((CMMutableTagCollectionRef)a, right) == kCMTagCollectionError_ParamErr);
	CHECK(CMTagCollectionGetCount(NULL) == 0 && !CMTagCollectionContainsTag(NULL, video));
	CFRelease(m);
	CFRelease(a);
	CFRelease(b);
}

static void testConversions(void)
{
	const CMTag tags[2] = { CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, 1.5), kCMTagStereoLeftEye };
	CFDictionaryRef dict = CMTagCopyAsDictionary(tags[0], NULL);
	CHECK(dict != NULL && CFDictionaryContainsKey(dict, kCMTagCategoryKey));
	CHECK(CMTagEqualToTag(CMTagMakeFromDictionary(dict), tags[0]));
	CFRelease(dict);
	CHECK(!CMTagIsValid(CMTagMakeFromDictionary(NULL)));
	CFStringRef description = CMTagCopyDescription(NULL, tags[0]);
	CHECK(description != NULL);
	CFRelease(description);

	CMTagCollectionRef collection = NULL, back = NULL;
	CHECK(CMTagCollectionCreate(NULL, tags, 2, &collection) == noErr);
	dict = CMTagCollectionCopyAsDictionary(collection, NULL);
	CHECK(dict != NULL && CMTagCollectionCreateFromDictionary(dict, NULL, &back) == noErr && CFEqual(back, collection));
	CFRelease(back);
	CFRelease(dict);
	CFDataRef data = CMTagCollectionCopyAsData(collection, NULL);
	CHECK(data != NULL && CMTagCollectionCreateFromData(data, NULL, &back) == noErr && CFEqual(back, collection));
	CFRelease(back);
	CFDataRef cut = CFDataCreate(NULL, CFDataGetBytePtr(data), CFDataGetLength(data) - 1);
	CHECK(CMTagCollectionCreateFromData(cut, NULL, &back) == kCMTagCollectionError_InvalidTagCollectionData);
	CHECK(back == NULL);
	CFRelease(cut);
	CFRelease(data);
	description = CMTagCollectionCopyDescription(NULL, collection);
	CHECK(description != NULL);
	CFRelease(description);
	CFRelease(collection);
}

static void testGroups(void)
{
	CVPixelBufferRef pixels[2];
	CMTagCollectionRef tags[2], query = NULL;
	const CMTag leftTags[2] = { kCMTagMediaTypeVideo, kCMTagStereoLeftEye };
	const CMTag rightTags[2] = { kCMTagMediaTypeVideo, kCMTagStereoRightEye };
	CHECK(CVPixelBufferCreate(NULL, 16, 16, kCVPixelFormatType_32BGRA, NULL, &pixels[0]) == kCVReturnSuccess);
	CHECK(CVPixelBufferCreate(NULL, 16, 16, kCVPixelFormatType_32BGRA, NULL, &pixels[1]) == kCVReturnSuccess);
	CHECK(CMTagCollectionCreate(NULL, leftTags, 2, &tags[0]) == noErr);
	CHECK(CMTagCollectionCreate(NULL, rightTags, 2, &tags[1]) == noErr);
	CFArrayRef collections = CFArrayCreate(NULL, (const void **)tags, 2, &kCFTypeArrayCallBacks);
	CFArrayRef buffers = CFArrayCreate(NULL, (const void **)pixels, 2, &kCFTypeArrayCallBacks);

	CMTaggedBufferGroupRef group = NULL, twice = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, collections, buffers, &group) == noErr && group != NULL);
	CHECK(CFGetTypeID(group) == CMTaggedBufferGroupGetTypeID() && CMTaggedBufferGroupGetCount(group) == 2);
	CHECK(CFEqual(CMTaggedBufferGroupGetTagCollectionAtIndex(group, 1), tags[1]));
	CHECK(CMTaggedBufferGroupGetTagCollectionAtIndex(group, 2) == NULL);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferAtIndex(group, 1) == pixels[1]);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferAtIndex(group, -1) == NULL);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferAtIndex(group, 0) == NULL);
	CFIndex index = 99;
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(group, kCMTagStereoRightEye, &index) == pixels[1] && index == 1);
	// two matches are ambiguous
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(group, kCMTagMediaTypeVideo, NULL) == NULL);
	CHECK(CMTagCollectionCreate(NULL, &leftTags[1], 1, &query) == noErr);
	CHECK(CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(group, query) == 1);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTagCollection(group, query, &index) == pixels[0] && index == 0);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTagCollection(group, query, NULL) == NULL);

	const void *both[2] = { group, group };
	CFArrayRef groups = CFArrayCreate(NULL, both, 2, &kCFTypeArrayCallBacks);
	CHECK(CMTaggedBufferGroupCreateCombined(NULL, groups, &twice) == noErr);
	CHECK(CMTaggedBufferGroupGetCount(twice) == 4);
	CHECK(CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(twice, query) == 2);

	CMTaggedBufferGroupFormatDescriptionRef format = NULL;
	CHECK(CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(NULL, group, &format) == noErr);
	CHECK(CMFormatDescriptionGetMediaType(format) == kCMMediaType_TaggedBufferGroup);
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, group));
	CHECK(!CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, twice));

	CFArrayRef one = CFArrayCreate(NULL, (const void **)tags, 1, &kCFTypeArrayCallBacks);
	CMTaggedBufferGroupRef rejected = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, one, buffers, &rejected) == kCMTaggedBufferGroupError_ParamErr);
	CHECK(CMTaggedBufferGroupCreate(NULL, collections, collections, &rejected) == kCMTaggedBufferGroupError_ParamErr);
	CHECK(rejected == NULL && CMTaggedBufferGroupGetCount(NULL) == 0);
}

int main(void)
{
	testTags();
	testCollections();
	testConversions();
	testGroups();
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
