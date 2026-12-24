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

#ifndef _CMTAGCOLLECTION_H_
#define _CMTAGCOLLECTION_H_

#include <CoreMedia/CMTag.h>

CF_IMPLICIT_BRIDGING_ENABLED

typedef const struct CF_BRIDGED_TYPE(id) OpaqueCMTagCollection *CMTagCollectionRef;
typedef struct CF_BRIDGED_MUTABLE_TYPE(id) OpaqueCMTagCollection *CMMutableTagCollectionRef;

typedef void (*CMTagCollectionApplierFunction)(CMTag tag, void *context);
typedef Boolean (*CMTagCollectionTagFilterFunction)(CMTag tag, void *context);

typedef CF_ENUM(OSStatus, CMTagCollectionError) {
	kCMTagCollectionError_ParamErr = -15740, // GUESS
	kCMTagCollectionError_AllocationFailed = -15741, // GUESS
	kCMTagCollectionError_InternalError = -15742, // GUESS
	kCMTagCollectionError_InvalidTag = -15743, // GUESS
	kCMTagCollectionError_InvalidTagCollectionData = -15744, // GUESS
	kCMTagCollectionError_InvalidTagCollectionDictionary = -15745, // GUESS
	kCMTagCollectionError_InvalidTagCollectionDataVersion = -15746, // GUESS
	kCMTagCollectionError_TagNotFound = -15747, // GUESS
	kCMTagCollectionError_ExhaustedBufferSize = -15748, // GUESS
	kCMTagCollectionError_NotYetImplemented = -15749, // GUESS
};

CM_EXPORT CFTypeID CMTagCollectionGetTypeID(void) API_AVAILABLE(macos(14.0));

CM_EXPORT OSStatus CMTagCollectionCreate(CFAllocatorRef allocator, const CMTag *tags, CMItemCount tagCount,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *newCollectionOut) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateMutable(CFAllocatorRef allocator, CFIndex capacity,
	CM_RETURNS_RETAINED_PARAMETER CMMutableTagCollectionRef *newMutableCollectionOut) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateCopy(CMTagCollectionRef tagCollection, CFAllocatorRef allocator,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *newCollectionCopyOut) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateMutableCopy(CMTagCollectionRef tagCollection, CFAllocatorRef allocator,
	CM_RETURNS_RETAINED_PARAMETER CMMutableTagCollectionRef *newMutableCollectionCopyOut) API_AVAILABLE(macos(14.0));

CM_EXPORT CFDataRef CMTagCollectionCopyAsData(CMTagCollectionRef tagCollection, CFAllocatorRef allocator)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateFromData(CFDataRef data, CFAllocatorRef allocator,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *newCollectionOut) API_AVAILABLE(macos(14.0));
CM_EXPORT CFDictionaryRef CMTagCollectionCopyAsDictionary(CMTagCollectionRef tagCollection, CFAllocatorRef allocator)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateFromDictionary(CFDictionaryRef dict, CFAllocatorRef allocator,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *newCollectionOut) API_AVAILABLE(macos(14.0));
CM_EXPORT CFStringRef CMTagCollectionCopyDescription(CFAllocatorRef allocator, CMTagCollectionRef tagCollection)
	API_AVAILABLE(macos(14.0));

CM_EXPORT CMItemCount CMTagCollectionGetCount(CMTagCollectionRef tagCollection) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagCollectionIsEmpty(CMTagCollectionRef tagCollection) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagCollectionContainsTag(CMTagCollectionRef tagCollection, CMTag tag) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagCollectionContainsTagsOfCollection(CMTagCollectionRef tagCollection,
	CMTagCollectionRef containedTagCollection) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagCollectionContainsSpecifiedTags(CMTagCollectionRef tagCollection, const CMTag *containedTags,
	CMItemCount containedTagCount) API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTagCollectionContainsCategory(CMTagCollectionRef tagCollection, CMTagCategory category)
	API_AVAILABLE(macos(14.0));
CM_EXPORT CMItemCount CMTagCollectionGetCountOfCategory(CMTagCollectionRef tagCollection, CMTagCategory category)
	API_AVAILABLE(macos(14.0));
CM_EXPORT CMItemCount CMTagCollectionCountTagsWithFilterFunction(CMTagCollectionRef tagCollection,
	CMTagCollectionTagFilterFunction filterApplier, void *context) API_AVAILABLE(macos(14.0));

CM_EXPORT OSStatus CMTagCollectionGetTags(CMTagCollectionRef tagCollection, CMTag *tagBuffer,
	CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionGetTagsWithCategory(CMTagCollectionRef tagCollection, CMTagCategory category,
	CMTag *tagBuffer, CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionGetTagsWithFilterFunction(CMTagCollectionRef tagCollection, CMTag *tagBuffer,
	CMItemCount tagBufferCount, CMItemCount *numberOfTagsCopied, CMTagCollectionTagFilterFunction filter,
	void *context) API_AVAILABLE(macos(14.0));

CM_EXPORT void CMTagCollectionApply(CMTagCollectionRef tagCollection, CMTagCollectionApplierFunction applier,
	void *context) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTag CMTagCollectionApplyUntil(CMTagCollectionRef tagCollection, CMTagCollectionTagFilterFunction applier,
	void *context) API_AVAILABLE(macos(14.0));

CM_EXPORT OSStatus CMTagCollectionAddTag(CMMutableTagCollectionRef tagCollection, CMTag tagToAdd)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionAddTagsFromArray(CMMutableTagCollectionRef tagCollection, CMTag *tags,
	CMItemCount tagCount) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionAddTagsFromCollection(CMMutableTagCollectionRef tagCollection,
	CMTagCollectionRef collectionWithTagsToAdd) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionRemoveTag(CMMutableTagCollectionRef tagCollection, CMTag tagToRemove)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionRemoveAllTags(CMMutableTagCollectionRef tagCollection) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionRemoveAllTagsOfCategory(CMMutableTagCollectionRef tagCollection,
	CMTagCategory category) API_AVAILABLE(macos(14.0));

CM_EXPORT OSStatus CMTagCollectionCopyTagsOfCategories(CFAllocatorRef allocator, CMTagCollectionRef tagCollection,
	const CMTagCategory *categories, CMItemCount categoriesCount,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *collectionWithTagsOfCategories) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateUnion(CMTagCollectionRef tagCollection1, CMTagCollectionRef tagCollection2,
	CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *tagCollectionOut) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateIntersection(CMTagCollectionRef tagCollection1,
	CMTagCollectionRef tagCollection2, CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *tagCollectionOut)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateDifference(CMTagCollectionRef tagCollectionMinuend,
	CMTagCollectionRef tagCollectionSubtrahend, CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *tagCollectionOut)
	API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTagCollectionCreateExclusiveOr(CMTagCollectionRef tagCollection1,
	CMTagCollectionRef tagCollection2, CM_RETURNS_RETAINED_PARAMETER CMTagCollectionRef *tagCollectionOut)
	API_AVAILABLE(macos(14.0));

CF_IMPLICIT_BRIDGING_DISABLED

#endif
