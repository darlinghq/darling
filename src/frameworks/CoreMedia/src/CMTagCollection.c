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

// GUESS: a collection is a set. It is kept sorted by CMTagCompare, so equal collections have equal arrays.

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

// The index of the tag, or of the place where it belongs.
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
	if (tagCollection == NULL)
		return kCMTagCollectionError_ParamErr;
	return CMTagCollectionCreate(allocator, tagCollection->tags, tagCollection->count, newCollectionCopyOut);
}

OSStatus CMTagCollectionCreateMutableCopy(CMTagCollectionRef tagCollection, CFAllocatorRef allocator,
	CMMutableTagCollectionRef *newMutableCollectionCopyOut)
{
	if (tagCollection == NULL || newMutableCollectionCopyOut == NULL)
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
		if (!matches(tagCollection->tags[i]))
			continue;
		if (copied < tagBufferCount)
			tagBuffer[copied++] = tagCollection->tags[i];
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
	for (CMItemCount i = 0; applier != NULL && i < CMTagCollectionGetCount(tagCollection); i++)
		if (applier(tagCollection->tags[i], context))
			return tagCollection->tags[i];
	return kCMTagInvalid;
}
