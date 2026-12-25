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

// GUESS: a collection is a set. It is kept sorted, so equal collections have equal arrays.

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"
#include <limits.h>
#include <string.h>

struct OpaqueCMTagCollection {
	CFRuntimeBase base;
	CMTag *tags;
	CMItemCount count, space;
	CMItemCount limit; // 0 for none
	Boolean isMutable;
};

typedef struct OpaqueCMTagCollection Collection;

static void tagCollectionFinalize(CFTypeRef cf)
{
	Collection *collection = (Collection *)cf;
	if (collection->tags != NULL)
		CFAllocatorDeallocate(CFGetAllocator(cf), collection->tags);
}

static Boolean tagCollectionEqual(CFTypeRef cf1, CFTypeRef cf2)
{
	const Collection *a = cf1, *b = cf2;
	if (a->count != b->count)
		return false;
	for (CMItemCount i = 0; i < a->count; i++)
		if (!CMTagEqualToTag(a->tags[i], b->tags[i]))
			return false;
	return true;
}

static CFHashCode tagCollectionHash(CFTypeRef cf)
{
	const Collection *collection = cf;
	CFHashCode hash = (CFHashCode)collection->count;
	for (CMItemCount i = 0; i < collection->count; i++)
		hash = hash * 31 + CMTagHash(collection->tags[i]);
	return hash;
}

CM_CLASS(CMTagCollection_, "CMTagCollection", .finalize = tagCollectionFinalize, .equal = tagCollectionEqual, .hash = tagCollectionHash)

CFTypeID CMTagCollectionGetTypeID(void) { return CMTagCollection_GetTypeID(); }

// A signed key with the IEEE 754 total order: unlike <, it places -0, +0 and every NaN.
static int64_t floatKey(uint64_t bits)
{
	int64_t key = (int64_t)bits;
	return key ^ (int64_t)((uint64_t)(key >> 63) >> 1);
}

// The order of the array: that of CMTagCompare, made total for the floating point values it calls equal.
static CFComparisonResult orderTags(CMTag a, CMTag b)
{
	CFComparisonResult order = CMTagCompare(a, b);
	if (order != kCFCompareEqualTo || a.value == b.value)
		return order;
	return floatKey(a.value) < floatKey(b.value) ? kCFCompareLessThan : kCFCompareGreaterThan;
}

// The index of the tag, or of the place where it belongs.
static CMItemCount findTag(const Collection *collection, CMTag tag, Boolean *found)
{
	CMItemCount low = 0, high = collection->count;
	*found = false;
	while (low < high) {
		CMItemCount middle = low + (high - low) / 2;
		CFComparisonResult order = orderTags(collection->tags[middle], tag);
		if (order == kCFCompareEqualTo) {
			*found = true;
			return middle;
		}
		if (order == kCFCompareLessThan)
			low = middle + 1;
		else
			high = middle;
	}
	return low;
}

static OSStatus insertTag(Collection *collection, CMTag tag)
{
	if (!CMTagIsValid(tag))
		return kCMTagCollectionError_InvalidTag;
	Boolean found;
	CMItemCount index = findTag(collection, tag, &found);
	if (found)
		return noErr;
	if (collection->limit != 0 && collection->count >= collection->limit)
		return kCMTagCollectionError_ExhaustedBufferSize; // GUESS
	if (collection->count == collection->space) {
		CMItemCount space = collection->space != 0 ? collection->space * 2 : 4;
		if (space > LONG_MAX / (CMItemCount)sizeof(CMTag))
			return kCMTagCollectionError_AllocationFailed;
		CMTag *tags = CFAllocatorAllocate(CFGetAllocator(collection), space * sizeof(CMTag), 0);
		if (tags == NULL)
			return kCMTagCollectionError_AllocationFailed;
		if (collection->tags != NULL) {
			memcpy(tags, collection->tags, collection->count * sizeof(CMTag));
			CFAllocatorDeallocate(CFGetAllocator(collection), collection->tags);
		}
		collection->tags = tags;
		collection->space = space;
	}
	memmove(collection->tags + index + 1, collection->tags + index, (collection->count - index) * sizeof(CMTag));
	collection->tags[index] = tag;
	collection->count++;
	return noErr;
}

static OSStatus newCollection(CFAllocatorRef allocator, const CMTag *tags, CMItemCount tagCount, CMItemCount limit,
	Boolean isMutable, Collection **collectionOut)
{
	*collectionOut = NULL;
	Collection *collection = CM_NEW(Collection *, CMTagCollection_, allocator);
	if (collection == NULL)
		return kCMTagCollectionError_AllocationFailed;
	collection->limit = limit;
	collection->isMutable = isMutable;
	for (CMItemCount i = 0; i < tagCount; i++) {
		OSStatus status = insertTag(collection, tags[i]);
		if (status != noErr) {
			CFRelease(collection);
			return status;
		}
	}
	*collectionOut = collection;
	return noErr;
}

OSStatus CMTagCollectionCreate(CFAllocatorRef allocator, const CMTag *tags, CMItemCount tagCount,
	CMTagCollectionRef *newCollectionOut)
{
	if (newCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionOut = NULL;
	if (tagCount < 0 || (tags == NULL && tagCount != 0))
		return kCMTagCollectionError_ParamErr;
	return newCollection(allocator, tags, tagCount, 0, false, (Collection **)newCollectionOut);
}

OSStatus CMTagCollectionCreateMutable(CFAllocatorRef allocator, CFIndex capacity,
	CMMutableTagCollectionRef *newMutableCollectionOut)
{
	if (newMutableCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newMutableCollectionOut = NULL;
	if (capacity < 0)
		return kCMTagCollectionError_ParamErr;
	return newCollection(allocator, NULL, 0, capacity, true, newMutableCollectionOut);
}

OSStatus CMTagCollectionCreateCopy(CMTagCollectionRef tagCollection, CFAllocatorRef allocator,
	CMTagCollectionRef *newCollectionCopyOut)
{
	if (newCollectionCopyOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionCopyOut = NULL;
	if (tagCollection == NULL)
		return kCMTagCollectionError_ParamErr;
	return CMTagCollectionCreate(allocator, tagCollection->tags, tagCollection->count, newCollectionCopyOut);
}

OSStatus CMTagCollectionCreateMutableCopy(CMTagCollectionRef tagCollection, CFAllocatorRef allocator,
	CMMutableTagCollectionRef *newMutableCollectionCopyOut)
{
	if (newMutableCollectionCopyOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newMutableCollectionCopyOut = NULL;
	if (tagCollection == NULL)
		return kCMTagCollectionError_ParamErr;
	return newCollection(allocator, tagCollection->tags, tagCollection->count, 0, true, newMutableCollectionCopyOut);
}

#pragma mark - Inspecting

CMItemCount CMTagCollectionGetCount(CMTagCollectionRef tagCollection)
{
	return tagCollection != NULL ? tagCollection->count : 0;
}

Boolean CMTagCollectionIsEmpty(CMTagCollectionRef tagCollection)
{
	return CMTagCollectionGetCount(tagCollection) == 0;
}

Boolean CMTagCollectionContainsTag(CMTagCollectionRef tagCollection, CMTag tag)
{
	Boolean found = false;
	if (tagCollection != NULL)
		findTag(tagCollection, tag, &found);
	return found;
}

Boolean CMTagCollectionContainsSpecifiedTags(CMTagCollectionRef tagCollection, const CMTag *containedTags,
	CMItemCount containedTagCount)
{
	if (tagCollection == NULL || containedTagCount < 0 || (containedTags == NULL && containedTagCount != 0))
		return false;
	for (CMItemCount i = 0; i < containedTagCount; i++)
		if (!CMTagCollectionContainsTag(tagCollection, containedTags[i]))
			return false;
	return true;
}

Boolean CMTagCollectionContainsTagsOfCollection(CMTagCollectionRef tagCollection,
	CMTagCollectionRef containedTagCollection)
{
	return containedTagCollection != NULL && CMTagCollectionContainsSpecifiedTags(tagCollection,
		containedTagCollection->tags, containedTagCollection->count);
}

CMItemCount CMTagCollectionGetCountOfCategory(CMTagCollectionRef tagCollection, CMTagCategory category)
{
	CMItemCount matches = 0;
	for (CMItemCount i = 0; i < CMTagCollectionGetCount(tagCollection); i++)
		matches += CMTagHasCategory(tagCollection->tags[i], category) ? 1 : 0;
	return matches;
}

Boolean CMTagCollectionContainsCategory(CMTagCollectionRef tagCollection, CMTagCategory category)
{
	return CMTagCollectionGetCountOfCategory(tagCollection, category) != 0;
}

CMItemCount CMTagCollectionCountTagsWithFilterFunction(CMTagCollectionRef tagCollection,
	CMTagCollectionTagFilterFunction filterApplier, void *context)
{
	CMItemCount matches = 0;
	for (CMItemCount i = 0; filterApplier != NULL && i < CMTagCollectionGetCount(tagCollection); i++)
		matches += filterApplier(tagCollection->tags[i], context) ? 1 : 0;
	return matches;
}

// Copies the matching tags that fit; ExhaustedBufferSize if some did not.
static OSStatus copyTags(CMTagCollectionRef tagCollection, CMTag *tagBuffer, CMItemCount tagBufferCount,
	CMItemCount *numberOfTagsCopied, Boolean (^matches)(CMTag))
{
	if (numberOfTagsCopied != NULL)
		*numberOfTagsCopied = 0;
	if (tagCollection == NULL || tagBuffer == NULL || tagBufferCount < 0)
		return kCMTagCollectionError_ParamErr;
	CMItemCount copied = 0;
	OSStatus status = noErr;
	for (CMItemCount i = 0; i < tagCollection->count && status == noErr; i++) {
		// A copy: the filter may change the collection.
		CMTag tag = tagCollection->tags[i];
		if (!matches(tag))
			continue;
		if (copied < tagBufferCount)
			tagBuffer[copied++] = tag;
		else
			status = kCMTagCollectionError_ExhaustedBufferSize;
	}
	if (numberOfTagsCopied != NULL)
		*numberOfTagsCopied = copied;
	return status;
}

OSStatus CMTagCollectionGetTags(CMTagCollectionRef tagCollection, CMTag *tagBuffer, CMItemCount tagBufferCount,
	CMItemCount *numberOfTagsCopied)
{
	return copyTags(tagCollection, tagBuffer, tagBufferCount, numberOfTagsCopied, ^Boolean(CMTag tag) { return true; });
}

OSStatus CMTagCollectionGetTagsWithCategory(CMTagCollectionRef tagCollection, CMTagCategory category,
	CMTag *tagBuffer, CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied)
{
	return copyTags(tagCollection, tagBuffer, tagBufferCount, numberOfTagsCopied,
		^Boolean(CMTag tag) { return CMTagHasCategory(tag, category); });
}

OSStatus CMTagCollectionGetTagsWithFilterFunction(CMTagCollectionRef tagCollection, CMTag *tagBuffer,
	CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied, CMTagCollectionTagFilterFunction filter,
	void *context)
{
	if (filter == NULL)
		return kCMTagCollectionError_ParamErr;
	return copyTags(tagCollection, tagBuffer, tagBufferCount, numberOfTagsCopied,
		^Boolean(CMTag tag) { return filter(tag, context); });
}

void CMTagCollectionApply(CMTagCollectionRef tagCollection, CMTagCollectionApplierFunction applier, void *context)
{
	for (CMItemCount i = 0; applier != NULL && i < CMTagCollectionGetCount(tagCollection); i++)
		applier(tagCollection->tags[i], context);
}

CMTag CMTagCollectionApplyUntil(CMTagCollectionRef tagCollection, CMTagCollectionTagFilterFunction applier,
	void *context)
{
	for (CMItemCount i = 0; applier != NULL && i < CMTagCollectionGetCount(tagCollection); i++) {
		CMTag tag = tagCollection->tags[i];
		if (applier(tag, context))
			return tag;
	}
	return kCMTagInvalid;
}

#pragma mark - Modifying

// Adds all of the tags or, on an error, none.
static OSStatus addTags(CMMutableTagCollectionRef tagCollection, const CMTag *tags, CMItemCount tagCount)
{
	if (tagCollection == NULL || !tagCollection->isMutable || tagCount < 0 || (tags == NULL && tagCount != 0))
		return kCMTagCollectionError_ParamErr;
	Collection *sum;
	OSStatus status = newCollection(CFGetAllocator(tagCollection), tagCollection->tags, tagCollection->count,
		tagCollection->limit, true, &sum);
	for (CMItemCount i = 0; status == noErr && i < tagCount; i++)
		status = insertTag(sum, tags[i]);
	if (status == noErr) {
		// Both came from the same allocator, so the arrays can trade places.
		CMTag *old = tagCollection->tags;
		tagCollection->tags = sum->tags;
		tagCollection->count = sum->count;
		tagCollection->space = sum->space;
		sum->tags = old;
	}
	if (sum != NULL)
		CFRelease(sum);
	return status;
}

OSStatus CMTagCollectionAddTag(CMMutableTagCollectionRef tagCollection, CMTag tagToAdd)
{
	return addTags(tagCollection, &tagToAdd, 1);
}

OSStatus CMTagCollectionAddTagsFromArray(CMMutableTagCollectionRef tagCollection, CMTag *tags, CMItemCount tagCount)
{
	return addTags(tagCollection, tags, tagCount);
}

OSStatus CMTagCollectionAddTagsFromCollection(CMMutableTagCollectionRef tagCollection,
	CMTagCollectionRef collectionWithTagsToAdd)
{
	if (collectionWithTagsToAdd == NULL)
		return kCMTagCollectionError_ParamErr;
	return addTags(tagCollection, collectionWithTagsToAdd->tags, collectionWithTagsToAdd->count);
}

OSStatus CMTagCollectionRemoveTag(CMMutableTagCollectionRef tagCollection, CMTag tagToRemove)
{
	if (tagCollection == NULL || !tagCollection->isMutable)
		return kCMTagCollectionError_ParamErr;
	Boolean found;
	CMItemCount index = findTag(tagCollection, tagToRemove, &found);
	if (!found)
		return kCMTagCollectionError_TagNotFound;
	tagCollection->count--;
	memmove(tagCollection->tags + index, tagCollection->tags + index + 1,
		(tagCollection->count - index) * sizeof(CMTag));
	return noErr;
}

OSStatus CMTagCollectionRemoveAllTags(CMMutableTagCollectionRef tagCollection)
{
	if (tagCollection == NULL || !tagCollection->isMutable)
		return kCMTagCollectionError_ParamErr;
	tagCollection->count = 0;
	return noErr;
}

OSStatus CMTagCollectionRemoveAllTagsOfCategory(CMMutableTagCollectionRef tagCollection, CMTagCategory category)
{
	if (tagCollection == NULL || !tagCollection->isMutable)
		return kCMTagCollectionError_ParamErr;
	CMItemCount kept = 0;
	for (CMItemCount i = 0; i < tagCollection->count; i++)
		if (!CMTagHasCategory(tagCollection->tags[i], category))
			tagCollection->tags[kept++] = tagCollection->tags[i];
	tagCollection->count = kept;
	return noErr;
}

#pragma mark - Deriving

OSStatus CMTagCollectionCopyTagsOfCategories(CFAllocatorRef allocator, CMTagCollectionRef tagCollection,
	const CMTagCategory *categories, CMItemCount categoriesCount,
	CMTagCollectionRef *collectionWithTagsOfCategories)
{
	if (collectionWithTagsOfCategories == NULL)
		return kCMTagCollectionError_ParamErr;
	*collectionWithTagsOfCategories = NULL;
	if (tagCollection == NULL || categoriesCount < 0 || (categories == NULL && categoriesCount != 0))
		return kCMTagCollectionError_ParamErr;
	Collection *result;
	OSStatus status = newCollection(allocator, NULL, 0, 0, false, &result);
	for (CMItemCount i = 0; status == noErr && i < tagCollection->count; i++)
		for (CMItemCount c = 0; status == noErr && c < categoriesCount; c++)
			if (CMTagHasCategory(tagCollection->tags[i], categories[c]))
				status = insertTag(result, tagCollection->tags[i]);
	if (status != noErr) {
		if (result != NULL)
			CFRelease(result);
		return status;
	}
	*collectionWithTagsOfCategories = result;
	return noErr;
}

// A new collection of the tags found only in a, only in b, or in both, as asked.
static OSStatus combine(CMTagCollectionRef a, CMTagCollectionRef b, Boolean onlyA, Boolean onlyB, Boolean both,
	CMTagCollectionRef *collectionOut)
{
	if (collectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*collectionOut = NULL;
	if (a == NULL || b == NULL)
		return kCMTagCollectionError_ParamErr;
	Collection *result;
	OSStatus status = newCollection(CFGetAllocator(a), NULL, 0, 0, false, &result);
	for (CMItemCount i = 0; status == noErr && i < a->count; i++)
		if (CMTagCollectionContainsTag(b, a->tags[i]) ? both : onlyA)
			status = insertTag(result, a->tags[i]);
	for (CMItemCount i = 0; onlyB && status == noErr && i < b->count; i++)
		if (!CMTagCollectionContainsTag(a, b->tags[i]))
			status = insertTag(result, b->tags[i]);
	if (status != noErr) {
		if (result != NULL)
			CFRelease(result);
		return status;
	}
	*collectionOut = result;
	return noErr;
}

OSStatus CMTagCollectionCreateUnion(CMTagCollectionRef tagCollection1, CMTagCollectionRef tagCollection2,
	CMTagCollectionRef *tagCollectionOut)
{
	return combine(tagCollection1, tagCollection2, true, true, true, tagCollectionOut);
}

OSStatus CMTagCollectionCreateIntersection(CMTagCollectionRef tagCollection1, CMTagCollectionRef tagCollection2,
	CMTagCollectionRef *tagCollectionOut)
{
	return combine(tagCollection1, tagCollection2, false, false, true, tagCollectionOut);
}

OSStatus CMTagCollectionCreateDifference(CMTagCollectionRef tagCollectionMinuend,
	CMTagCollectionRef tagCollectionSubtrahend, CMTagCollectionRef *tagCollectionOut)
{
	return combine(tagCollectionMinuend, tagCollectionSubtrahend, true, false, false, tagCollectionOut);
}

OSStatus CMTagCollectionCreateExclusiveOr(CMTagCollectionRef tagCollection1, CMTagCollectionRef tagCollection2,
	CMTagCollectionRef *tagCollectionOut)
{
	return combine(tagCollection1, tagCollection2, true, true, false, tagCollectionOut);
}

#pragma mark - Converting

CFStringRef CMTagCollectionCopyDescription(CFAllocatorRef allocator, CMTagCollectionRef tagCollection)
{
	if (tagCollection == NULL)
		return NULL;
	CFMutableStringRef description = CFStringCreateMutable(allocator, 0);
	if (description == NULL)
		return NULL;
	CFStringAppend(description, CFSTR("CMTagCollection{"));
	for (CMItemCount i = 0; i < tagCollection->count; i++) {
		CFStringRef tag = CMTagCopyDescription(allocator, tagCollection->tags[i]);
		if (tag == NULL) {
			CFRelease(description);
			return NULL;
		}
		if (i != 0)
			CFStringAppend(description, CFSTR(", "));
		CFStringAppend(description, tag);
		CFRelease(tag);
	}
	CFStringAppend(description, CFSTR("}"));
	return description;
}

CFDictionaryRef CMTagCollectionCopyAsDictionary(CMTagCollectionRef tagCollection, CFAllocatorRef allocator)
{
	if (tagCollection == NULL)
		return NULL;
	CFMutableArrayRef array = CFArrayCreateMutable(allocator, 0, &kCFTypeArrayCallBacks);
	if (array == NULL)
		return NULL;
	for (CMItemCount i = 0; i < tagCollection->count; i++) {
		CFDictionaryRef tag = CMTagCopyAsDictionary(tagCollection->tags[i], allocator);
		if (tag == NULL) {
			CFRelease(array);
			return NULL;
		}
		CFArrayAppendValue(array, tag);
		CFRelease(tag);
	}
	const void *key = kCMTagCollectionTagsArrayKey, *value = array;
	CFDictionaryRef dict = CFDictionaryCreate(allocator, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(array);
	return dict;
}

OSStatus CMTagCollectionCreateFromDictionary(CFDictionaryRef dict, CFAllocatorRef allocator,
	CMTagCollectionRef *newCollectionOut)
{
	if (newCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionOut = NULL;
	if (dict == NULL || CFGetTypeID(dict) != CFDictionaryGetTypeID())
		return kCMTagCollectionError_ParamErr;
	CFArrayRef array = CFDictionaryGetValue(dict, kCMTagCollectionTagsArrayKey);
	if (array == NULL || CFGetTypeID(array) != CFArrayGetTypeID())
		return kCMTagCollectionError_InvalidTagCollectionDictionary;
	Collection *result;
	OSStatus status = newCollection(allocator, NULL, 0, 0, false, &result);
	for (CFIndex i = 0; status == noErr && i < CFArrayGetCount(array); i++) {
		status = insertTag(result, CMTagMakeFromDictionary(CFArrayGetValueAtIndex(array, i)));
		if (status == kCMTagCollectionError_InvalidTag)
			status = kCMTagCollectionError_InvalidTagCollectionDictionary;
	}
	if (status != noErr) {
		if (result != NULL)
			CFRelease(result);
		return status;
	}
	*newCollectionOut = result;
	return noErr;
}

// Darling's own data format, not Apple's: this header, then the tags, in host (little-endian) order.
typedef struct {
	uint32_t magic, version;
	uint64_t count;
} CollectionData;

#define kDataMagic 'CMTC'
#define kDataVersion 1

CFDataRef CMTagCollectionCopyAsData(CMTagCollectionRef tagCollection, CFAllocatorRef allocator)
{
	if (tagCollection == NULL)
		return NULL;
	CollectionData header = { kDataMagic, kDataVersion, (uint64_t)tagCollection->count };
	CFMutableDataRef data = CFDataCreateMutable(allocator, 0);
	if (data == NULL)
		return NULL;
	CFDataAppendBytes(data, (const UInt8 *)&header, sizeof(header));
	if (tagCollection->count != 0)
		CFDataAppendBytes(data, (const UInt8 *)tagCollection->tags, tagCollection->count * sizeof(CMTag));
	return data;
}

OSStatus CMTagCollectionCreateFromData(CFDataRef data, CFAllocatorRef allocator, CMTagCollectionRef *newCollectionOut)
{
	if (newCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionOut = NULL;
	if (data == NULL || CFGetTypeID(data) != CFDataGetTypeID())
		return kCMTagCollectionError_ParamErr;
	const UInt8 *bytes = CFDataGetBytePtr(data);
	size_t length = (size_t)CFDataGetLength(data);
	CollectionData header;
	if (length < sizeof(header))
		return kCMTagCollectionError_InvalidTagCollectionData;
	memcpy(&header, bytes, sizeof(header));
	if (header.magic != kDataMagic)
		return kCMTagCollectionError_InvalidTagCollectionData;
	if (header.version != kDataVersion)
		return kCMTagCollectionError_InvalidTagCollectionDataVersion;
	length -= sizeof(header);
	if (length % sizeof(CMTag) != 0 || header.count != length / sizeof(CMTag))
		return kCMTagCollectionError_InvalidTagCollectionData;
	Collection *result;
	OSStatus status = newCollection(allocator, NULL, 0, 0, false, &result);
	for (uint64_t i = 0; status == noErr && i < header.count; i++) {
		CMTag tag;
		memcpy(&tag, bytes + sizeof(header) + i * sizeof(CMTag), sizeof(CMTag));
		status = insertTag(result, tag);
		if (status == kCMTagCollectionError_InvalidTag)
			status = kCMTagCollectionError_InvalidTagCollectionData;
	}
	if (status != noErr) {
		if (result != NULL)
			CFRelease(result);
		return status;
	}
	*newCollectionOut = result;
	return noErr;
}
