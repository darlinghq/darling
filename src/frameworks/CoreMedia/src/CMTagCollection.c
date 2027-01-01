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

// A collection is a set, which may hold invalid tags. Its members differ by CMTagCompare and are kept in that order.

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"
#include <limits.h>
#include <string.h>

struct OpaqueCMTagCollection {
	CFRuntimeBase base;
	CMTag *tags;
	CMItemCount count, space;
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

static CFStringRef tagCollectionDescription(CFTypeRef cf)
{
	return CMTagCollectionCopyDescription(CFGetAllocator(cf), cf);
}

CM_CLASS(CMTagCollection_, "CMTagCollection", .finalize = tagCollectionFinalize, .equal = tagCollectionEqual,
	.hash = tagCollectionHash, .copyDebugDesc = tagCollectionDescription)

CFTypeID CMTagCollectionGetTypeID(void) { return CMTagCollection_GetTypeID(); }

// The index of the first tag that does not sort before the given one; found if CMTagCompare calls them equal.
static CMItemCount findTag(const Collection *collection, CMTag tag, Boolean *found)
{
	CMItemCount low = 0, high = collection->count;
	*found = false;
	while (low < high) {
		CMItemCount middle = low + (high - low) / 2;
		CFComparisonResult order = CMTagCompare(collection->tags[middle], tag);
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

// Makes room for one more tag.
static OSStatus reserveTag(Collection *collection)
{
	if (collection->count < collection->space)
		return noErr;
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
	return noErr;
}

// Adds at the end; sortTags must follow.
static OSStatus appendTag(Collection *collection, CMTag tag)
{
	OSStatus status = reserveTag(collection);
	if (status == noErr)
		collection->tags[collection->count++] = tag;
	return status;
}

static Boolean isSorted(const CMTag *tags, CMItemCount count)
{
	for (CMItemCount i = 1; i < count; i++)
		if (CMTagCompare(tags[i - 1], tags[i]) != kCFCompareLessThan)
			return false;
	return true;
}

// A stable merge sort. It stays within the arrays whatever the comparisons say.
static void mergeSort(CMTag *tags, CMTag *spare, CMItemCount count)
{
	CMTag *from = tags, *to = spare;
	for (CMItemCount width = 1; width < count; width *= 2) {
		for (CMItemCount low = 0; low < count; low += 2 * width) {
			CMItemCount middle = low + width < count ? low + width : count;
			CMItemCount high = middle + width < count ? middle + width : count;
			for (CMItemCount i = low, a = low, b = middle; i < high; i++)
				to[i] = b >= high || (a < middle && CMTagCompare(from[a], from[b]) != kCFCompareGreaterThan)
					? from[a++] : from[b++];
		}
		CMTag *swap = from;
		from = to;
		to = swap;
	}
	if (from != tags)
		memcpy(tags, from, count * sizeof(CMTag));
}

// Sorts, and of tags that compare equal keeps the one added first. NaN compares equal to every float, so one pass
// can leave the others out of order; after it a NaN that is left is alone in its category, and a second pass ends.
// GUESS: what macOS does with a NaN that is not the first of its category.
static OSStatus sortTags(Collection *collection)
{
	if (isSorted(collection->tags, collection->count))
		return noErr;
	CMTag *spare = CFAllocatorAllocate(CFGetAllocator(collection), collection->count * sizeof(CMTag), 0);
	if (spare == NULL)
		return kCMTagCollectionError_AllocationFailed;
	do {
		mergeSort(collection->tags, spare, collection->count);
		CMItemCount kept = 1;
		for (CMItemCount i = 1; i < collection->count; i++)
			if (CMTagCompare(collection->tags[kept - 1], collection->tags[i]) != kCFCompareEqualTo)
				collection->tags[kept++] = collection->tags[i];
		collection->count = kept;
	} while (!isSorted(collection->tags, collection->count));
	CFAllocatorDeallocate(CFGetAllocator(collection), spare);
	return noErr;
}

// Puts one tag in its place, unless it is a member already.
static OSStatus insertTag(Collection *collection, CMTag tag)
{
	Boolean found;
	CMItemCount index = findTag(collection, tag, &found);
	if (found)
		return noErr;
	OSStatus status = reserveTag(collection);
	if (status != noErr)
		return status;
	memmove(collection->tags + index + 1, collection->tags + index, (collection->count - index) * sizeof(CMTag));
	collection->tags[index] = tag;
	collection->count++;
	return noErr;
}

// Sorts a collection that was filled with appendTag and hands it out; releases it on an error.
static OSStatus finishCollection(Collection *collection, OSStatus status, Collection **collectionOut)
{
	if (status == noErr)
		status = sortTags(collection);
	if (status == noErr)
		*collectionOut = collection;
	else if (collection != NULL)
		CFRelease(collection);
	return status;
}

static OSStatus newCollection(CFAllocatorRef allocator, const CMTag *tags, CMItemCount tagCount,
	Boolean isMutable, Collection **collectionOut)
{
	*collectionOut = NULL;
	Collection *collection = CM_NEW(Collection *, CMTagCollection_, allocator);
	if (collection == NULL)
		return kCMTagCollectionError_AllocationFailed;
	collection->isMutable = isMutable;
	OSStatus status = noErr;
	for (CMItemCount i = 0; status == noErr && i < tagCount; i++)
		status = appendTag(collection, tags[i]);
	return finishCollection(collection, status, collectionOut);
}

OSStatus CMTagCollectionCreate(CFAllocatorRef allocator, const CMTag *tags, CMItemCount tagCount,
	CMTagCollectionRef *newCollectionOut)
{
	if (newCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionOut = NULL;
	if (tagCount < 0 || (tags == NULL && tagCount != 0))
		return kCMTagCollectionError_ParamErr;
	return newCollection(allocator, tags, tagCount, false, (Collection **)newCollectionOut);
}

OSStatus CMTagCollectionCreateMutable(CFAllocatorRef allocator, CFIndex capacity,
	CMMutableTagCollectionRef *newMutableCollectionOut)
{
	if (newMutableCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newMutableCollectionOut = NULL;
	if (capacity < 0)
		return kCMTagCollectionError_ParamErr;
	// The capacity does not limit the number of tags.
	return newCollection(allocator, NULL, 0, true, newMutableCollectionOut);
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
	return newCollection(allocator, tagCollection->tags, tagCollection->count, true, newMutableCollectionCopyOut);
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
	if (tagCollection == NULL)
		return false;
	Boolean found;
	CMItemCount index = findTag(tagCollection, tag, &found);
	// Stricter than membership: with 0.0 in it, a collection does not contain -0.0.
	return found && CMTagEqualToTag(tagCollection->tags[index], tag);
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
	for (CMItemCount i = copied; i < tagBufferCount; i++)
		tagBuffer[i] = kCMTagInvalid;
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
	if (tagCount == 1)
		return insertTag(tagCollection, tags[0]);
	Collection *sum;
	OSStatus status = newCollection(CFGetAllocator(tagCollection), NULL, 0, true, &sum);
	for (CMItemCount i = 0; status == noErr && i < tagCollection->count; i++)
		status = appendTag(sum, tagCollection->tags[i]);
	for (CMItemCount i = 0; status == noErr && i < tagCount; i++)
		status = appendTag(sum, tags[i]);
	status = finishCollection(sum, status, &sum);
	if (status == noErr) {
		// Both came from the same allocator, so the arrays can trade places.
		CMTag *old = tagCollection->tags;
		tagCollection->tags = sum->tags;
		tagCollection->count = sum->count;
		tagCollection->space = sum->space;
		sum->tags = old;
		CFRelease(sum);
	}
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
	// GUESS: like ContainsTag.
	if (!found || !CMTagEqualToTag(tagCollection->tags[index], tagToRemove))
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
	OSStatus status = newCollection(allocator, NULL, 0, false, &result);
	for (CMItemCount i = 0; status == noErr && i < tagCollection->count; i++)
		for (CMItemCount c = 0; status == noErr && c < categoriesCount; c++)
			if (CMTagHasCategory(tagCollection->tags[i], categories[c]))
				status = insertTag(result, tagCollection->tags[i]);
	return finishCollection(result, status, (Collection **)collectionWithTagsOfCategories);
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
	OSStatus status = newCollection(CFGetAllocator(a), NULL, 0, false, &result);
	// GUESS: the set operations go by membership, as CMTagCompare has it.
	Boolean found;
	for (CMItemCount i = 0; status == noErr && i < a->count; i++) {
		findTag(b, a->tags[i], &found);
		if (found ? both : onlyA)
			status = appendTag(result, a->tags[i]);
	}
	for (CMItemCount i = 0; onlyB && status == noErr && i < b->count; i++) {
		findTag(a, b->tags[i], &found);
		if (!found)
			status = appendTag(result, b->tags[i]);
	}
	return finishCollection(result, status, (Collection **)collectionOut);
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
	CFStringAppend(description, CFSTR("CMTagCollection{\n"));
	for (CMItemCount i = 0; i < tagCollection->count; i++) {
		CFStringRef tag = CMTagCopyDescription(allocator, tagCollection->tags[i]);
		if (tag == NULL) {
			CFRelease(description);
			return NULL;
		}
		CFStringAppend(description, tag);
		CFStringAppend(description, CFSTR("\n"));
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
	OSStatus status = newCollection(allocator, NULL, 0, false, &result);
	for (CFIndex i = 0; status == noErr && i < CFArrayGetCount(array); i++) {
		// GUESS: an element that is not a tag dictionary is refused.
		CMTag tag;
		status = _CMTagReadDictionary(CFArrayGetValueAtIndex(array, i), &tag) ? appendTag(result, tag)
			: kCMTagCollectionError_InvalidTagCollectionDictionary;
	}
	return finishCollection(result, status, (Collection **)newCollectionOut);
}

// The data format, all big-endian: the total size and 'tgco'; a 20 byte atom: its size, 'tgin', 0, 'tag ', 'coll';
// and an atom: its size, 'tgli', 0, the count, then category, data type and value of each tag.
#define kDataPrefixSize 44
#define kDataTagSize 16
#define kDataMaxCount ((UINT32_MAX - kDataPrefixSize) / kDataTagSize)
// What macOS returns for data that is not a tag collection; the name of this code is unknown.
#define kBadDataStatus (-12894)

static void put32(UInt8 *bytes, uint32_t value)
{
	for (int i = 0; i < 4; i++)
		bytes[i] = (UInt8)(value >> (24 - 8 * i));
}

static uint32_t get32(const UInt8 *bytes)
{
	return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

// Everything before the first tag, for count <= kDataMaxCount.
static void makeDataPrefix(UInt8 prefix[kDataPrefixSize], uint32_t count)
{
	const uint32_t words[kDataPrefixSize / 4] = {
		kDataPrefixSize + count * kDataTagSize, 'tgco',
		20, 'tgin', 0, 'tag ', 'coll',
		16 + count * kDataTagSize, 'tgli', 0, count,
	};
	for (int i = 0; i < kDataPrefixSize / 4; i++)
		put32(prefix + 4 * i, words[i]);
}

CFDataRef CMTagCollectionCopyAsData(CMTagCollectionRef tagCollection, CFAllocatorRef allocator)
{
	if (tagCollection == NULL || (uint64_t)tagCollection->count > kDataMaxCount)
		return NULL;
	CFMutableDataRef data = CFDataCreateMutable(allocator, 0);
	if (data == NULL)
		return NULL;
	UInt8 prefix[kDataPrefixSize];
	makeDataPrefix(prefix, (uint32_t)tagCollection->count);
	CFDataAppendBytes(data, prefix, sizeof(prefix));
	for (CMItemCount i = 0; i < tagCollection->count; i++) {
		const CMTag tag = tagCollection->tags[i];
		UInt8 bytes[kDataTagSize];
		put32(bytes, tag.category);
		put32(bytes + 4, tag.dataType);
		put32(bytes + 8, (uint32_t)(tag.value >> 32));
		put32(bytes + 12, (uint32_t)tag.value);
		CFDataAppendBytes(data, bytes, sizeof(bytes));
	}
	return data;
}

OSStatus CMTagCollectionCreateFromData(CFDataRef data, CFAllocatorRef allocator, CMTagCollectionRef *newCollectionOut)
{
	if (newCollectionOut == NULL)
		return kCMTagCollectionError_ParamErr;
	*newCollectionOut = NULL;
	if (data == NULL || CFGetTypeID(data) != CFDataGetTypeID() || CFDataGetLength(data) == 0)
		return kCMTagCollectionError_ParamErr;
	const UInt8 *bytes = CFDataGetBytePtr(data);
	size_t length = (size_t)CFDataGetLength(data);
	// GUESS for all that follows: only the exact layout is accepted.
	if (length < kDataPrefixSize || (length - kDataPrefixSize) % kDataTagSize != 0
		|| (length - kDataPrefixSize) / kDataTagSize > kDataMaxCount)
		return kBadDataStatus;
	uint32_t count = (uint32_t)((length - kDataPrefixSize) / kDataTagSize);
	// GUESS: the two zero words are versions.
	UInt8 prefix[kDataPrefixSize], expected[kDataPrefixSize];
	makeDataPrefix(expected, count);
	memcpy(prefix, bytes, sizeof(prefix));
	memset(prefix + 16, 0, 4);
	memset(prefix + 36, 0, 4);
	if (memcmp(prefix, expected, sizeof(prefix)) != 0)
		return kBadDataStatus;
	if (get32(bytes + 16) != 0 || get32(bytes + 36) != 0)
		return kCMTagCollectionError_InvalidTagCollectionDataVersion;
	Collection *result;
	OSStatus status = newCollection(allocator, NULL, 0, false, &result);
	for (uint32_t i = 0; status == noErr && i < count; i++) {
		const UInt8 *entry = bytes + kDataPrefixSize + (size_t)i * kDataTagSize;
		const CMTag tag = {
			.category = get32(entry),
			.dataType = get32(entry + 4),
			.value = (uint64_t)get32(entry + 8) << 32 | get32(entry + 12),
		};
		status = appendTag(result, tag);
	}
	return finishCollection(result, status, (Collection **)newCollectionOut);
}

// Private FigTagCollection wrappers for the public CMTagCollection functions.
Boolean FigTagCollectionContainsTag(CMTagCollectionRef tagCollection, CMTag tag);
Boolean FigTagCollectionContainsTag(CMTagCollectionRef tagCollection, CMTag tag)
{
	return CMTagCollectionContainsTag(tagCollection, tag);
}

OSStatus FigTagCollectionGetTagsWithCategory(CMTagCollectionRef tagCollection, CMTagCategory category,
	CMTag *tagBuffer, CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied);
OSStatus FigTagCollectionGetTagsWithCategory(CMTagCollectionRef tagCollection, CMTagCategory category,
	CMTag *tagBuffer, CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied)
{
	return CMTagCollectionGetTagsWithCategory(tagCollection, category, tagBuffer, tagBufferCount, numberOfTagsCopied);
}
