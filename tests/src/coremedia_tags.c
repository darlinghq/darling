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
// them, with the values, texts and data of probes on macOS 15.8.3 and 26.7.3 that call public functions. Prints
// PASS when everything holds; the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

// Releases got.
static Boolean textIs(CFStringRef got, CFStringRef wanted)
{
	Boolean same = got != NULL && CFEqual(got, wanted);
	if (got != NULL)
		CFRelease(got);
	return same;
}

static void testMeasuredTags(void)
{
	const struct { CMTag tag; uint32_t category, dataType; uint64_t value; } constants[] = {
		{ kCMTagInvalid, 0, 0, 0 },
		{ kCMTagMediaTypeVideo, 'mdia', 5, 'vide' },
		{ kCMTagMediaTypeAudio, 'mdia', 5, 'soun' },
		{ kCMTagMediaTypeMetadata, 'mdia', 5, 'meta' },
		{ kCMTagMediaSubTypeMebx, 'msub', 5, 'mebx' },
		{ kCMTagPackingTypeNone, 'pack', 5, 'none' },
		{ kCMTagPackingTypeSideBySide, 'pack', 5, 'side' },
		{ kCMTagPackingTypeOverUnder, 'pack', 5, 'over' },
		{ kCMTagProjectionTypeRectangular, 'proj', 5, 'rect' },
		{ kCMTagProjectionTypeEquirectangular, 'proj', 5, 'equi' },
		{ kCMTagProjectionTypeHalfEquirectangular, 'proj', 5, 'hequ' },
		{ kCMTagProjectionTypeFisheye, 'proj', 5, 'fish' },
		{ kCMTagStereoInterpretationOrderReversed, 'eyip', 7, 1 },
		{ kCMTagStereoLeftAndRightEye, 'eyes', 7, 3 },
		{ kCMTagStereoLeftEye, 'eyes', 7, 1 },
		{ kCMTagStereoRightEye, 'eyes', 7, 2 },
		{ kCMTagStereoNone, 'eyes', 7, 0 },
	};
	for (size_t i = 0; i < sizeof(constants) / sizeof(*constants); i++) {
		CHECK(constants[i].tag.category == constants[i].category && constants[i].tag.dataType == constants[i].dataType);
		CHECK(constants[i].tag.value == constants[i].value);
	}
	const struct { int64_t got, wanted; } numbers[] = {
		{ kCMTagCategory_Undefined, 0 }, { kCMTagCategory_TrackID, 'trak' }, { kCMTagCategory_ChannelID, 'vchn' },
		{ kCMTagCategory_VideoLayerID, 'vlay' }, { kCMTagCategory_PixelFormat, 'pixf' },
		{ kCMProjectionType_ParametricImmersive, 'prim' }, { kCMStereoViewInterpretation_Default, 0 },
		{ kCMStereoViewInterpretation_AdditionalViews, 2 }, { kCMTagError_ParamErr, -15730 },
		{ kCMTagError_AllocationFailed, -15731 }, { kCMTagCollectionError_AllocationFailed, -15741 },
		{ kCMTagCollectionError_InternalError, -15742 }, { kCMTagCollectionError_InvalidTag, -15743 },
		{ kCMTagCollectionError_InvalidTagCollectionData, -15745 },
		{ kCMTagCollectionError_InvalidTagCollectionDataVersion, -15747 },
		{ kCMTagCollectionError_NotYetImplemented, -15749 }, { kCMTaggedBufferGroupError_AllocationFailed, -15781 },
		{ kCMTaggedBufferGroupError_InternalError, -15782 },
	};
	for (size_t i = 0; i < sizeof(numbers) / sizeof(*numbers); i++)
		CHECK(numbers[i].got == numbers[i].wanted);
	CHECK(CFEqual(kCMTagCategoryKey, CFSTR("category")) && CFEqual(kCMTagDataTypeKey, CFSTR("flags")));
	CHECK(CFEqual(kCMTagValueKey, CFSTR("value")) && CFEqual(kCMTagCollectionTagsArrayKey, CFSTR("tags")));
	CHECK(CFEqual(kCVImageBufferHorizontalDisparityAdjustmentKey, CFSTR("HorizontalDisparityAdjustment")));

	const struct { uint32_t category, dataType; uint64_t value; CFStringRef text; } tags[] = {
		{ 'abcd', 2, (uint64_t)-5, CFSTR("{category:'abcd' value:-5 <int64>}") },
		{ 'abcd', 3, 0x3ff8000000000000, CFSTR("{category:'abcd' value:1.50 <Flt64>}") },
		{ 'abcd', 5, 'wxyz', CFSTR("{category:'abcd' value:'wxyz' <OSType>}") },
		{ 'abcd', 7, 6, CFSTR("{category:'abcd' value:0x6 <flags>}") },
		{ 'abce', 2, 1, CFSTR("{category:'abce' value:1 <int64>}") },
		{ 0, 0, 0, CFSTR("{category:''{INVALID}") },
		{ 'abcd', 1, 7, CFSTR("{category:'abcd' value:<raw:0x7 type:1>}") },
		{ 'abcd', 4, 7, CFSTR("{category:'abcd' value:<raw:0x7 type:4>}") },
		{ 'abcd', 99, 7, CFSTR("{category:'abcd' value:<raw:0x7 type:99>}") },
	};
	for (size_t i = 0; i < sizeof(tags) / sizeof(*tags); i++) {
		const CMTag tag = { .category = tags[i].category, .dataType = tags[i].dataType, .value = tags[i].value };
		CHECK(textIs(CMTagCopyDescription(NULL, tag), tags[i].text));
		CFDictionaryRef dict = CMTagCopyAsDictionary(tag, NULL);
		CHECK(dict != NULL && CFDictionaryGetCount(dict) == 3);
		CHECK(CMTagEqualToTag(CMTagMakeFromDictionary(dict), tag));
		if (dict != NULL)
			CFRelease(dict);
	}

	const CMTag seven = CMTagMakeWithSInt64Value('abcd', 7);
	CHECK(CMTagGetSInt64Value(CMTagMakeWithOSTypeValue('abcd', 7)) == 7);
	CHECK(CMTagGetSInt64Value(CMTagMakeWithFlagsValue('abcd', 7)) == 7);
	CHECK(CMTagGetOSTypeValue(seven) == 7 && CMTagGetFlagsValue(seven) == 7);
	const double bits = CMTagGetFloat64Value(seven);
	uint64_t raw = 0;
	memcpy(&raw, &bits, sizeof(raw));
	CHECK(raw == 7);

	const CMTag order[10] = {
		CMTagMakeWithSInt64Value('abcd', -5), CMTagMakeWithSInt64Value('abcd', 3),
		CMTagMakeWithFloat64Value('abcd', -2.5), CMTagMakeWithFloat64Value('abcd', 1.5),
		CMTagMakeWithFloat64Value('abcd', __builtin_nan("")), CMTagMakeWithOSTypeValue('abcd', 3),
		CMTagMakeWithFlagsValue('abcd', 3), CMTagMakeWithSInt64Value('abce', -9), CMTagMakeWithSInt64Value(1, 3),
		kCMTagInvalid,
	};
	const char *const rows[10] = {
		"=><<<<<<>>", "<=<<<<<<>>", ">>=<=<<<>>", ">>>==<<<>>", ">>===<<<>>",
		">>>>>=<<>>", ">>>>>>=<>>", ">>>>>>>=>>", "<<<<<<<<=>", "<<<<<<<<<=",
	};
	for (int i = 0; i < 10; i++)
		for (int j = 0; j < 10; j++) {
			const CFComparisonResult wanted = rows[i][j] == '<' ? kCFCompareLessThan
				: rows[i][j] == '>' ? kCFCompareGreaterThan : kCFCompareEqualTo;
			CHECK(CMTagCompare(order[i], order[j]) == wanted);
			CHECK(CMTagEqualToTag(order[i], order[j]) == (i == j));
		}
}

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

	CHECK(CMTagEqualToTag(sint, CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -5)));
	CHECK(!CMTagEqualToTag(sint, CMTagMakeWithSInt64Value(kCMTagCategory_ChannelID, -5)));
	CMTag asFlags = CMTagMakeWithFlagsValue(kCMTagCategory_TrackID, (uint64_t)-5);
	CHECK(!CMTagEqualToTag(sint, asFlags) && CMTagCategoryValueEqualToValue(sint, asFlags));
	CHECK(CMTagCategoryEqualToTagCategory(sint, asFlags) && !CMTagCategoryEqualToTagCategory(sint, real));
	CHECK(CMTagHash(sint) == CMTagHash(CMTagMakeWithSInt64Value(kCMTagCategory_TrackID, -5)));
	CHECK(CMTagHash(sint) != CMTagHash(asFlags));

	CMTag zero = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, 0.0);
	CMTag negativeZero = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, -0.0);
	CHECK(!CMTagEqualToTag(zero, negativeZero) && CMTagCompare(zero, negativeZero) == kCFCompareEqualTo);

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

	CHECK(CMTagCollectionCreate(NULL, &kCMTagInvalid, 1, &result) == noErr && CMTagCollectionGetCount(result) == 1);
	CHECK(CMTagCollectionContainsTag(result, kCMTagInvalid));
	CFRelease(result);
	CHECK(CMTagCollectionCreate(NULL, NULL, 2, &result) == -15740 && result == NULL);
	CHECK(CMTagCollectionCreate(NULL, given, -1, &result) == -15740);
	CHECK(CMTagCollectionCreate(NULL, given, 1, NULL) == -15740);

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

	// the capacity is not a limit, and invalid tags are added like others
	CMMutableTagCollectionRef m = NULL;
	CHECK(CMTagCollectionCreateMutable(NULL, -1, &m) == -15740);
	CHECK(CMTagCollectionCreateMutable(NULL, 1, &m) == noErr && CMTagCollectionIsEmpty(m));
	CHECK(CMTagCollectionAddTag(m, video) == noErr && CMTagCollectionAddTag(m, video) == noErr);
	CHECK(CMTagCollectionGetCount(m) == 1);
	CMTag two[2] = { left, right };
	CHECK(CMTagCollectionAddTagsFromArray(m, two, 2) == noErr && CMTagCollectionGetCount(m) == 3);
	CHECK(CMTagCollectionAddTag(m, kCMTagInvalid) == noErr && CMTagCollectionGetCount(m) == 4);
	CHECK(CMTagCollectionRemoveTag(m, kCMTagInvalid) == noErr && CMTagCollectionRemoveTag(m, right) == noErr);
	CHECK(CMTagCollectionRemoveAllTagsOfCategory(m, kCMTagCategory_PackingType) == noErr);
	// equal content is equal, whatever the order it was added in and whether it is mutable
	CHECK(CFEqual(a, m) && CFHash(a) == CFHash(m));
	CHECK(CMTagCollectionRemoveTag(m, right) == -15746);
	CHECK(CMTagCollectionRemoveTag(m, video) == noErr && CMTagCollectionGetCount(m) == 1);
	CHECK(CMTagCollectionContainsTag(m, left));
	CHECK(CMTagCollectionAddTagsFromCollection(m, a) == noErr && CMTagCollectionGetCount(m) == 2);
	// removing either tag keeps the other, whichever of them is stored first
	CHECK(CMTagCollectionRemoveTag(m, left) == noErr && CMTagCollectionContainsTag(m, video));
	CHECK(!CMTagCollectionContainsTag(m, left) && CMTagCollectionAddTag(m, left) == noErr);
	CHECK(CMTagCollectionRemoveAllTagsOfCategory(m, kCMTagCategory_StereoView) == noErr);
	CHECK(CMTagCollectionGetCount(m) == 1 && CMTagCollectionContainsTag(m, video));
	CHECK(CMTagCollectionRemoveAllTags(m) == noErr && CMTagCollectionIsEmpty(m));
	CHECK(CMTagCollectionAddTag((CMMutableTagCollectionRef)a, right) == -15740);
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
	CMTag reference[3];
	for (int i = 0; i < 3; i++)
		reference[i] = CMTagMakeWithFloat64Value(kCMTagCategory_ChannelID, i);
	CMTagCollectionRef expected = NULL, copy = NULL;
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
	// category and data type must fit 32 bits
	for (int k = 0; k < 2; k++) {
		CFMutableDictionaryRef bad = copyChanged(good, keys[k], large);
		CHECK(!CMTagIsValid(CMTagMakeFromDictionary(bad)));
		CFDictionarySetValue(bad, keys[k], below);
		CHECK(!CMTagIsValid(CMTagMakeFromDictionary(bad)));
		CFRelease(bad);
	}
	CHECK(!CMTagIsValid(CMTagMakeFromDictionary((CFDictionaryRef)CFSTR("tag"))));
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CHECK(CMTagEqualToTag(CMTagMakeFromDictionary(empty), kCMTagInvalid));
	CMTagCollectionRef none = NULL;
	CHECK(CMTagCollectionCreateFromDictionary(empty, NULL, &none) == -15744 && none == NULL);
	CFRelease(empty);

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

static void testMeasuredCollection(void)
{
	const CMTag one = CMTagMakeWithSInt64Value('abcd', 1), three = CMTagMakeWithSInt64Value('abcd', 3);
	const CMTag given[6] = { kCMTagMediaTypeVideo, kCMTagStereoRightEye, kCMTagStereoLeftEye, kCMTagMediaTypeVideo,
		three, one };
	const CFStringRef text = CFSTR("CMTagCollection{\n"
		"{category:'abcd' value:1 <int64>}\n"
		"{category:'abcd' value:3 <int64>}\n"
		"{category:'eyes' value:0x1 <flags>}\n"
		"{category:'eyes' value:0x2 <flags>}\n"
		"{category:'mdia' value:'vide' <OSType>}\n"
		"}");
	CMTagCollectionRef collection = NULL;
	CHECK(CMTagCollectionCreate(NULL, given, 6, &collection) == noErr);
	CHECK(textIs(CMTagCollectionCopyDescription(NULL, collection), text));
	CHECK(textIs(CFCopyDescription(collection), text));
	CMTag found[6];
	CMItemCount count = -1;
	CHECK(CMTagCollectionGetTags(collection, found, 2, &count) == -15748 && count == 2);
	CHECK(CMTagCollectionGetTagsWithCategory(collection, 'abcd', found, 1, &count) == -15748 && count == 1);
	CHECK(CMTagCollectionGetTagsWithCategory(collection, 'zzzz', found, 6, &count) == noErr && count == 0);
	CFRelease(collection);
}

// The bytes CMTagCollectionCopyAsData gives for 'abcd' SInt64 3, 'abce' Float64 1.5 and the video media type.
static const UInt8 threeTags[92] = {
	0x00,0x00,0x00,0x5c,'t','g','c','o', 0x00,0x00,0x00,0x14,'t','g','i','n', 0,0,0,0,'t','a','g',' ','c','o','l','l',
	0x00,0x00,0x00,0x40,'t','g','l','i', 0,0,0,0, 0,0,0,3,
	'a','b','c','d', 0,0,0,2, 0,0,0,0,0,0,0,3,
	'a','b','c','e', 0,0,0,3, 0x3f,0xf8,0,0,0,0,0,0,
	'm','d','i','a', 0,0,0,5, 0,0,0,0,'v','i','d','e',
};

static const UInt8 noTags[44] = {
	0x00,0x00,0x00,0x2c,'t','g','c','o', 0x00,0x00,0x00,0x14,'t','g','i','n', 0,0,0,0,'t','a','g',' ','c','o','l','l',
	0x00,0x00,0x00,0x10,'t','g','l','i', 0,0,0,0, 0,0,0,0,
};

static OSStatus readData(const UInt8 *bytes, CFIndex length, CMTagCollectionRef *collection)
{
	CFDataRef data = CFDataCreate(NULL, bytes, length);
	OSStatus status = CMTagCollectionCreateFromData(data, NULL, collection);
	CFRelease(data);
	return status;
}

static void testData(void)
{
	const CMTag tags[3] = { kCMTagMediaTypeVideo, CMTagMakeWithSInt64Value('abcd', 3),
		CMTagMakeWithFloat64Value('abce', 1.5) };
	const struct { const UInt8 *bytes; CFIndex length, count; } vectors[2] = { { threeTags, 92, 3 }, { noTags, 44, 0 } };
	CMTagCollectionRef collection = NULL, back = NULL;
	for (int i = 0; i < 2; i++) {
		CHECK(CMTagCollectionCreate(NULL, tags, vectors[i].count, &collection) == noErr);
		CFDataRef data = CMTagCollectionCopyAsData(collection, NULL);
		CHECK(data != NULL && CFDataGetLength(data) == vectors[i].length);
		CHECK(data != NULL && memcmp(CFDataGetBytePtr(data), vectors[i].bytes, vectors[i].length) == 0);
		CHECK(readData(vectors[i].bytes, vectors[i].length, &back) == noErr && CFEqual(back, collection));
		CFRelease(back);
		CFRelease(data);
		CFRelease(collection);
	}

	CHECK(readData((const UInt8 *)"0123456789abcdefghijklmnopqrstuv", 32, &back) == -12894 && back == NULL);
	CHECK(readData(threeTags, 0, &back) == -15740);
	for (CFIndex length = 1; length < 92; length++)
		CHECK(readData(threeTags, length, &back) == -12894);
	UInt8 bad[108] = { 0 };
	memcpy(bad, threeTags, 92);
	CHECK(readData(bad, 108, &back) == -12894);
	// every byte of the sizes, names and count matters; the two zero words are read as versions
	for (int i = 0; i < 44; i++) {
		bad[i] ^= 0x80;
		const Boolean version = (i >= 16 && i < 20) || (i >= 36 && i < 40);
		CHECK(readData(bad, 92, &back) == (version ? kCMTagCollectionError_InvalidTagCollectionDataVersion : -12894));
		CHECK(back == NULL);
		bad[i] ^= 0x80;
	}
}

// 1 if the collection holds exactly these tags, in this order.
static Boolean holds(CMTagCollectionRef collection, const CMTag *wanted, CMItemCount count)
{
	CMTag found[8];
	CMItemCount copied = -1;
	if (CMTagCollectionGetTags(collection, found, 8, &copied) != noErr || copied != count)
		return false;
	for (CMItemCount i = 0; i < count; i++)
		if (!CMTagEqualToTag(found[i], wanted[i]))
			return false;
	return true;
}

static void testMembership(void)
{
	const CMTag zero = CMTagMakeWithFloat64Value('abcd', 0.0), negative = CMTagMakeWithFloat64Value('abcd', -0.0);
	const CMTag nan = CMTagMakeWithFloat64Value('abcd', __builtin_nan(""));
	const CMTag one = CMTagMakeWithFloat64Value('abcd', 1), two = CMTagMakeWithFloat64Value('abcd', 2);
	const CMTag zeros[2] = { zero, negative }, reversed[2] = { negative, zero };
	const CMTag nans[4] = { nan, CMTagMakeWithFloat64Value('abcd', 1.5),
		CMTagMakeWithFloat64Value('abcd', -__builtin_nan("")), nan };
	const CMTag signedTags[2] = { CMTagMakeWithSInt64Value('abcd', -5), CMTagMakeWithSInt64Value('abcd', 3) };
	const CMTag unsignedOrder[2] = { signedTags[1], signedTags[0] };
	// GUESS in the code: a NaN between others is dropped, and the others still end up in order
	const CMTag three = CMTagMakeWithFloat64Value('abcd', 3), four = CMTagMakeWithFloat64Value('abcd', 4);
	const CMTag between[4] = { three, four, nan, one }, ordered[3] = { one, three, four };
	const struct { const CMTag *given, *wanted; CMItemCount givenCount, wantedCount; } cases[] = {
		{ zeros, &zero, 2, 1 }, { reversed, &negative, 2, 1 }, { nans, &nan, 4, 1 },
		{ signedTags, unsignedOrder, 2, 2 }, { between, ordered, 4, 3 },
	};
	CMTagCollectionRef collection = NULL;
	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		CHECK(CMTagCollectionCreate(NULL, cases[i].given, cases[i].givenCount, &collection) == noErr);
		CHECK(holds(collection, cases[i].wanted, cases[i].wantedCount));
		CFRelease(collection);
		// one by one and all at once
		CMMutableTagCollectionRef grown = NULL;
		CHECK(CMTagCollectionCreateMutable(NULL, 0, &grown) == noErr);
		CHECK(CMTagCollectionAddTagsFromArray(grown, (CMTag *)cases[i].given, cases[i].givenCount) == noErr);
		CHECK(holds(grown, cases[i].wanted, cases[i].wantedCount));
		CHECK(CMTagCollectionRemoveAllTags(grown) == noErr);
		if (cases[i].given != between) {
			for (CMItemCount j = 0; j < cases[i].givenCount; j++)
				CHECK(CMTagCollectionAddTag(grown, cases[i].given[j]) == noErr);
			CHECK(holds(grown, cases[i].wanted, cases[i].wantedCount));
		}
		CFRelease(grown);
	}

	CMMutableTagCollectionRef m = NULL;
	CMTagCollectionRef other = NULL, result = NULL;
	CHECK(CMTagCollectionCreateMutable(NULL, 0, &m) == noErr && CMTagCollectionAddTag(m, zero) == noErr);
	CHECK(CMTagCollectionContainsTag(m, zero) && !CMTagCollectionContainsTag(m, negative));
	CHECK(CMTagCollectionRemoveTag(m, negative) == -15746 && CMTagCollectionGetCount(m) == 1);
	CHECK(CMTagCollectionCreate(NULL, &negative, 1, &other) == noErr);
	CHECK(CMTagCollectionCreateUnion(m, other, &result) == noErr && holds(result, &zero, 1));
	CFRelease(result);
	CHECK(CMTagCollectionCreateIntersection(m, other, &result) == noErr && holds(result, &zero, 1));
	CFRelease(result);
	CHECK(CMTagCollectionCreateDifference(m, other, &result) == noErr && CMTagCollectionIsEmpty(result));
	CFRelease(result);
	CHECK(CMTagCollectionCreateExclusiveOr(m, other, &result) == noErr && CMTagCollectionIsEmpty(result));
	CFRelease(result);
	CFRelease(other);
	CFRelease(m);
}

// The slots of the buffer after the tags are cleared; a buffer that is too small gets what fits and no more.
static void testRemainder(void)
{
	const CMTag given[2] = { kCMTagStereoLeftEye, kCMTagMediaTypeVideo };
	CMTagCollectionRef collection = NULL, empty = NULL;
	CHECK(CMTagCollectionCreate(NULL, given, 2, &collection) == noErr);
	CHECK(CMTagCollectionCreate(NULL, NULL, 0, &empty) == noErr);
	CHECK(textIs(CMTagCollectionCopyDescription(NULL, empty), CFSTR("CMTagCollection{\n}")));
	const CMTag odd = { .category = 'abcd', .dataType = kCMTagDataType_Invalid, .value = 7 };
	CHECK(textIs(CMTagCopyDescription(NULL, odd), CFSTR("{category:'abcd'{INVALID}")));
	CHECK(textIs(CMTagCopyDescription(NULL, CMTagMakeWithFloat64Value('abcd', 1234.567)),
		CFSTR("{category:'abcd' value:1234.57 <Flt64>}")));

	const struct { int call; CMItemCount space, count; OSStatus status; } cases[] = {
		{ 0, 5, 2, noErr }, { 1, 5, 1, noErr }, { 2, 5, 1, noErr }, { 3, 3, 0, noErr }, { 0, 1, 1, -15748 },
		{ 1, 0, 0, -15748 },
	};
	for (size_t c = 0; c < sizeof(cases) / sizeof(*cases); c++) {
		CMTag slots[6];
		memset(slots, 0xAA, sizeof(slots));
		CMItemCount count = -1;
		OSStatus status = cases[c].call == 1
			? CMTagCollectionGetTagsWithCategory(collection, kCMTagCategory_MediaType, slots, cases[c].space, &count)
			: cases[c].call == 2
			? CMTagCollectionGetTagsWithFilterFunction(collection, slots, cases[c].space, &count, isStereo, NULL)
			: CMTagCollectionGetTags(cases[c].call == 3 ? empty : collection, slots, cases[c].space, &count);
		CHECK(status == cases[c].status && count == cases[c].count);
		for (CMItemCount i = count; i < 6; i++)
			CHECK(i < cases[c].space ? CMTagEqualToTag(slots[i], kCMTagInvalid) : slots[i].value == 0xAAAAAAAAAAAAAAAA);
	}
	CFRelease(empty);
	CFRelease(collection);
}

// A large collection given in reverse order, with every tag twice.
static void testLargeData(void)
{
	enum { count = 20000 };
	static CMTag tags[2 * count];
	for (int i = 0; i < 2 * count; i++)
		tags[i] = CMTagMakeWithSInt64Value('abcd', count - 1 - i % count);
	CMTagCollectionRef collection = NULL;
	CHECK(CMTagCollectionCreate(NULL, tags, 2 * count, &collection) == noErr);
	CHECK(CMTagCollectionGetCount(collection) == count);
	CMItemCount copied = 0;
	CHECK(CMTagCollectionGetTags(collection, tags, 2 * count, &copied) == noErr && copied == count);
	for (int i = 0; i < count; i++)
		CHECK(CMTagGetSInt64Value(tags[i]) == i);
	CFRelease(collection);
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
	// two matches are ambiguous; without a single match the index is left alone
	index = 99;
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(group, kCMTagMediaTypeVideo, &index) == NULL && index == 99);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(group, kCMTagPackingTypeNone, &index) == NULL && index == 99);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTag(group, kCMTagStereoRightEye, &index) == NULL && index == 99);
	CFStringRef description = CFCopyDescription(group), first = CFCopyDescription(tags[0]);
	CHECK(CFStringHasPrefix(description, CFSTR("<CMTaggedBufferGroup 0x")));
	CHECK(CFStringFind(description, CFSTR(">: TaggedBuffers ["), 0).location != kCFNotFound);
	CHECK(CFStringFind(description, first, 0).location != kCFNotFound && CFStringHasSuffix(description, CFSTR("}]")));
	CFRelease(description);
	CFRelease(first);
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
	CHECK(CMFormatDescriptionGetMediaType(format) == 'tbgr' && CMFormatDescriptionGetMediaSubType(format) == 'tbgr');
	CHECK(CMFormatDescriptionGetExtensions(format) == NULL);
	CFStringRef formatText = CFCopyDescription(format);
	CHECK(CFStringHasPrefix(formatText, CFSTR("<CMTaggedBufferGroupFormatDescription 0x")));
	CHECK(CFStringHasSuffix(formatText, CFSTR("]> {\n\tmediaType:'tbgr' \n\tmediaSubType:'tbgr' \n\tmediaSpecific: {\n"
		"\t\tsubType: 'tbgr' \n\t} \n\textensions: {(null)}\n}")));
	CFRelease(formatText);
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, group));
	CHECK(!CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, twice));
	// other buffers of another size under the same tags match; the same buffers under other tags do not
	CVPixelBufferRef wide = NULL;
	CHECK(CVPixelBufferCreate(NULL, 32, 16, kCVPixelFormatType_32BGRA, NULL, &wide) == kCVReturnSuccess);
	const void *resized[2] = { pixels[0], wide }, *swapped[2] = { tags[1], tags[0] };
	CFArrayRef resizedBuffers = CFArrayCreate(NULL, resized, 2, &kCFTypeArrayCallBacks);
	CFArrayRef swappedCollections = CFArrayCreate(NULL, swapped, 2, &kCFTypeArrayCallBacks);
	CMTaggedBufferGroupRef other = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, collections, resizedBuffers, &other) == noErr);
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, other));
	CFRelease(other);
	CHECK(CMTaggedBufferGroupCreate(NULL, swappedCollections, buffers, &other) == noErr);
	CHECK(!CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(format, other));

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
	// a pixel and a sample buffer under the same tags are two matches, so no lookup returns either
	const void *sameTags[2] = { tags[0], tags[0] };
	CFArrayRef sameCollections = CFArrayCreate(NULL, sameTags, 2, &kCFTypeArrayCallBacks);
	CMTaggedBufferGroupRef alike = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, sameCollections, mixedArray, &alike) == noErr);
	CHECK(CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(alike, tags[0]) == 2);
	index = 99;
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTag(alike, kCMTagMediaTypeVideo, &index) == NULL);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTag(alike, kCMTagMediaTypeVideo, &index) == NULL);
	CHECK(CMTaggedBufferGroupGetCVPixelBufferForTagCollection(alike, tags[0], &index) == NULL);
	CHECK(CMTaggedBufferGroupGetCMSampleBufferForTagCollection(alike, tags[0], &index) == NULL && index == 99);
	CMTaggedBufferGroupFormatDescriptionRef mixedFormat = NULL;
	CHECK(CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(NULL, mixed, &mixedFormat) == noErr);
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(mixedFormat, mixed));
	CHECK(CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(mixedFormat, group));

	CFArrayRef one = CFArrayCreate(NULL, (const void **)tags, 1, &kCFTypeArrayCallBacks);
	CMTaggedBufferGroupRef rejected = NULL;
	CHECK(CMTaggedBufferGroupCreate(NULL, one, buffers, &rejected) == -15780);
	CHECK(CMTaggedBufferGroupCreate(NULL, collections, collections, &rejected) == kCMTaggedBufferGroupError_ParamErr);
	CHECK(rejected == NULL && CMTaggedBufferGroupGetCount(NULL) == 0);

	const void *made[] = { pixels[0], pixels[1], wide, tags[0], tags[1], query, collections, buffers, groups,
		resizedBuffers, swappedCollections, mixedArray, sameCollections, one, group, twice, other, mixed, alike,
		format, mixedFormat, video, sample };
	for (size_t i = 0; i < sizeof(made) / sizeof(*made); i++)
		if (made[i] != NULL)
			CFRelease(made[i]);
}

int main(void)
{
	testMeasuredTags();
	testTags();
	testCollections();
	testOrderAndCallbacks();
	testHostileDictionaries();
	testMeasuredCollection();
	testData();
	testMembership();
	testRemainder();
	testLargeData();
	testConversions();
	testGroups();
	if (failures == 0)
		printf("PASS\n");
	return failures;
}
