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

static Boolean shrink(CMTag tag, void *context)
{
	CMMutableTagCollectionRef collection = context;
	if (CMTagGetSInt64Value(tag) != 40)
		return false;
	CMTagCollectionRemoveAllTags(collection);
	CMTagCollectionAddTag(collection, CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, 7));
	return true;
}

static void testOrderAndCallbacks(void)
{
	// -NaN and NaN included: every input order gives the same set
	const double values[5] = { -1, 1, __builtin_nan(""), -__builtin_nan(""), 0 };
	CMTag reference[5];
	for (int i = 0; i < 5; i++)
		reference[i] = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, values[i]);
	CMTagCollectionRef expected = NULL;
	CHECK(CMTagCollectionCreate(NULL, reference, 5, &expected) == noErr && CMTagCollectionGetCount(expected) == 5);
	for (int step = 1; step <= 4; step++)
		for (int start = 0; start < 5; start++) {
			CMTag tags[10];
			for (int i = 0; i < 10; i++)
				tags[i] = reference[(start + i * step) % 5];
			CMTagCollectionRef collection = NULL;
			CHECK(CMTagCollectionCreate(NULL, tags, 10, &collection) == noErr);
			CHECK(CMTagCollectionGetCount(collection) == 5 && CFEqual(collection, expected));
			for (int i = 0; i < 5; i++)
				CHECK(CMTagCollectionContainsTag(collection, reference[i]));
			CFRelease(collection);
		}
	CFRelease(expected);

	// a callback that empties the collection ends the walk, and the tag it saw is the one returned or copied
	for (int copying = 0; copying < 2; copying++) {
		CMMutableTagCollectionRef collection = NULL;
		CHECK(CMTagCollectionCreateMutable(NULL, 0, &collection) == noErr);
		for (int i = 0; i < 50; i++)
			CMTagCollectionAddTag(collection, CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, i));
		CMTag found[50];
		CMItemCount copied = 0;
		if (copying)
			CHECK(CMTagCollectionGetTagsWithFilterFunction(collection, found, 50, &copied, shrink, collection) == noErr
				&& copied == 1);
		else
			found[0] = CMTagCollectionApplyUntil(collection, shrink, collection);
		CHECK(CMTagGetSInt64Value(found[0]) == 40 && CMTagCollectionGetCount(collection) == 1);
		CFRelease(collection);
	}

	// both copies; a NULL source clears the output
	CMTagCollectionRef copy = NULL;
	CMMutableTagCollectionRef mutableCopy = NULL;
	CHECK(CMTagCollectionCreate(NULL, reference, 2, &expected) == noErr);
	CHECK(CMTagCollectionCreateCopy(expected, NULL, &copy) == noErr && CFEqual(copy, expected));
	CHECK(CMTagCollectionCreateMutableCopy(expected, NULL, &mutableCopy) == noErr && CFEqual(mutableCopy, expected));
	CHECK(CMTagCollectionAddTag(mutableCopy, reference[2]) == noErr && CMTagCollectionGetCount(mutableCopy) == 3);
	CHECK(CMTagCollectionGetCount(expected) == 2 && CMTagCollectionGetCount(copy) == 2);
	CFRelease(copy);
	CFRelease(mutableCopy);
	copy = expected;
	mutableCopy = (CMMutableTagCollectionRef)expected;
	CHECK(CMTagCollectionCreateCopy(NULL, NULL, &copy) == kCMTagCollectionError_ParamErr && copy == NULL);
	CHECK(CMTagCollectionCreateMutableCopy(NULL, NULL, &mutableCopy) == kCMTagCollectionError_ParamErr);
	CHECK(mutableCopy == NULL);
	CFRelease(expected);
}

// A copy of dict with key set to value, or without key when value is NULL.
static CFMutableDictionaryRef copyChanged(CFDictionaryRef dict, CFStringRef key, CFTypeRef value)
{
	CFMutableDictionaryRef changed = CFDictionaryCreateMutableCopy(NULL, 0, dict);
	if (value != NULL)
		CFDictionarySetValue(changed, key, value);
	else
		CFDictionaryRemoveValue(changed, key);
	return changed;
}

static void testHostileDictionaries(void)
{
	CFDictionaryRef good = CMTagCopyAsDictionary(kCMTagStereoLeftEye, NULL);
	const CFStringRef keys[3] = { kCMTagCategoryKey, kCMTagDataTypeKey, kCMTagValueKey };
	const double fraction = 1.5;
	const int64_t huge = INT64_MAX, negative = -1;
	CFNumberRef real = CFNumberCreate(NULL, kCFNumberDoubleType, &fraction);
	CFNumberRef large = CFNumberCreate(NULL, kCFNumberSInt64Type, &huge);
	CFNumberRef below = CFNumberCreate(NULL, kCFNumberSInt64Type, &negative);
	const CFTypeRef wrong[4] = { NULL, CFSTR("7"), real, good };
	for (int k = 0; k < 3; k++)
		for (int w = 0; w < 4; w++) {
			CFMutableDictionaryRef bad = copyChanged(good, keys[k], wrong[w]);
			CHECK(!CMTagIsValid(CMTagMakeFromDictionary(bad)));
			CFRelease(bad);
		}
	// category and data type must fit 32 bits, and the data type must be a known one
	for (int k = 0; k < 2; k++) {
		CFMutableDictionaryRef bad = copyChanged(good, keys[k], large);
		CHECK(!CMTagIsValid(CMTagMakeFromDictionary(bad)));
		CFDictionarySetValue(bad, keys[k], below);
		CHECK(!CMTagIsValid(CMTagMakeFromDictionary(bad)));
		CFRelease(bad);
	}
	CHECK(!CMTagIsValid(CMTagMakeFromDictionary((CFDictionaryRef)CFSTR("tag"))));

	CMTagCollectionRef collection = NULL;
	CFMutableArrayRef array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	const void *key = kCMTagCollectionTagsArrayKey, *value = array;
	CFDictionaryRef dict = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	for (int i = 0; i < 100000; i++)
		CFArrayAppendValue(array, good);
	CHECK(CMTagCollectionCreateFromDictionary(dict, NULL, &collection) == noErr);
	CHECK(CMTagCollectionGetCount(collection) == 1);
	CFRelease(collection);
	// one bad element at the end of a huge array
	CFArrayAppendValue(array, real);
	CHECK(CMTagCollectionCreateFromDictionary(dict, NULL, &collection)
		== kCMTagCollectionError_InvalidTagCollectionDictionary && collection == NULL);
	CFDictionaryRef notArray = CFDictionaryCreate(NULL, &key, (const void **)&good, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CHECK(CMTagCollectionCreateFromDictionary(notArray, NULL, &collection)
		== kCMTagCollectionError_InvalidTagCollectionDictionary);
	CHECK(CMTagCollectionCreateFromDictionary(good, NULL, &collection)
		== kCMTagCollectionError_InvalidTagCollectionDictionary);
	CHECK(CMTagCollectionCreateFromDictionary((CFDictionaryRef)array, NULL, &collection)
		== kCMTagCollectionError_ParamErr && collection == NULL);
	CFRelease(notArray);
	CFRelease(dict);
	CFRelease(array);
	CFRelease(real);
	CFRelease(large);
	CFRelease(below);
	CFRelease(good);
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
	// the version is the second 32-bit word of Darling's format
	CFMutableDataRef newer = CFDataCreateMutableCopy(NULL, 0, data);
	CFDataGetMutableBytePtr(newer)[4]++;
	CHECK(CMTagCollectionCreateFromData(newer, NULL, &back) == kCMTagCollectionError_InvalidTagCollectionDataVersion);
	CHECK(back == NULL);
	CFRelease(newer);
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

	// a pixel buffer and a sample buffer under their own tags
	CMVideoFormatDescriptionRef video = NULL;
	CMSampleBufferRef sample = NULL;
	const CMSampleTimingInfo timing = { kCMTimeInvalid, kCMTimeZero, kCMTimeInvalid };
	CHECK(CMVideoFormatDescriptionCreateForImageBuffer(NULL, pixels[1], &video) == noErr);
	CHECK(CMSampleBufferCreateReadyWithImageBuffer(NULL, pixels[1], video, &timing, &sample) == noErr);
	const void *mixedBuffers[2] = { pixels[0], sample };
	CFArrayRef mixedArray = CFArrayCreate(NULL, mixedBuffers, 2, &kCFTypeArrayCallBacks);
	CMTaggedBufferGroupRef mixed = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, collections, mixedArray, &mixed) == noErr);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferAtIndex(mixed, 1) == sample);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferAtIndex(mixed, 1) == NULL);
	index = 99;
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTag(mixed, kCMTagStereoRightEye, &index) == sample && index == 1);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(mixed, kCMTagStereoRightEye, NULL) == NULL);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTagCollection(mixed, tags[1], &index) == sample && index == 1);
	// one of each type carries the media type tag
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTag(mixed, kCMTagMediaTypeVideo, NULL) == sample);
	CMTaggedBufferGroupFormatDescriptionRef mixedFormat = NULL;
	CHECK(CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(NULL, mixed, &mixedFormat) == noErr);
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(mixedFormat, mixed));
	CHECK(!CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(mixedFormat, group));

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
	testOrderAndCallbacks();
	testHostileDictionaries();
	testConversions();
	testGroups();
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
