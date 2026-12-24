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

// CMTaggedBufferGroup: an immutable list of pixel and sample buffers, each with its tag collection.

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"

struct OpaqueCMTaggedBufferGroup {
	CFRuntimeBase base;
	CFMutableArrayRef collections, buffers; // parallel
};

typedef struct OpaqueCMTaggedBufferGroup Group;

static void taggedBufferGroupFinalize(CFTypeRef cf)
{
	const Group *group = cf;
	if (group->collections != NULL)
		CFRelease(group->collections);
	if (group->buffers != NULL)
		CFRelease(group->buffers);
}

CM_CLASS(CMTaggedBufferGroup_, "CMTaggedBufferGroup", .finalize = taggedBufferGroupFinalize)

CFTypeID CMTaggedBufferGroupGetTypeID(void) { return CMTaggedBufferGroup_GetTypeID(); }

static Group *newGroup(CFAllocatorRef allocator)
{
	Group *group = CM_NEW(Group *, CMTaggedBufferGroup_, allocator);
	if (group == NULL)
		return NULL;
	group->collections = CFArrayCreateMutable(allocator, 0, &kCFTypeArrayCallBacks);
	group->buffers = CFArrayCreateMutable(allocator, 0, &kCFTypeArrayCallBacks);
	if (group->collections == NULL || group->buffers == NULL) {
		CFRelease(group);
		return NULL;
	}
	return group;
}

static Boolean isObject(CFTypeRef cf, CFTypeID type) { return cf != NULL && CFGetTypeID(cf) == type; }

OSStatus CMTaggedBufferGroupCreate(CFAllocatorRef allocator, CFArrayRef tagCollections, CFArrayRef buffers,
	CMTaggedBufferGroupRef *groupOut)
{
	if (groupOut == NULL)
		return kCMTaggedBufferGroupError_ParamErr;
	*groupOut = NULL;
	if (!isObject(tagCollections, CFArrayGetTypeID()) || !isObject(buffers, CFArrayGetTypeID())
		|| CFArrayGetCount(tagCollections) != CFArrayGetCount(buffers))
		return kCMTaggedBufferGroupError_ParamErr;
	Group *group = newGroup(allocator);
	if (group == NULL)
		return kCMTaggedBufferGroupError_AllocationFailed;
	for (CFIndex i = 0; i < CFArrayGetCount(buffers); i++) {
		CFTypeRef tags = CFArrayGetValueAtIndex(tagCollections, i);
		CFTypeRef buffer = CFArrayGetValueAtIndex(buffers, i);
		if (!isObject(tags, CMTagCollectionGetTypeID())
			|| (!isObject(buffer, CVPixelBufferGetTypeID()) && !isObject(buffer, CMSampleBufferGetTypeID()))) {
			CFRelease(group);
			return kCMTaggedBufferGroupError_ParamErr;
		}
		// A copy, so that changing a mutable collection later does not change the group.
		CMTagCollectionRef copy;
		if (CMTagCollectionCreateCopy((CMTagCollectionRef)tags, allocator, &copy) != noErr) {
			CFRelease(group);
			return kCMTaggedBufferGroupError_AllocationFailed;
		}
		CFArrayAppendValue(group->collections, copy);
		CFRelease(copy);
		CFArrayAppendValue(group->buffers, buffer);
	}
	*groupOut = group;
	return noErr;
}

OSStatus CMTaggedBufferGroupCreateCombined(CFAllocatorRef allocator, CFArrayRef taggedBufferGroups,
	CMTaggedBufferGroupRef *groupOut)
{
	if (groupOut == NULL)
		return kCMTaggedBufferGroupError_ParamErr;
	*groupOut = NULL;
	if (!isObject(taggedBufferGroups, CFArrayGetTypeID()))
		return kCMTaggedBufferGroupError_ParamErr;
	Group *group = newGroup(allocator);
	if (group == NULL)
		return kCMTaggedBufferGroupError_AllocationFailed;
	for (CFIndex i = 0; i < CFArrayGetCount(taggedBufferGroups); i++) {
		const Group *part = CFArrayGetValueAtIndex(taggedBufferGroups, i);
		if (!isObject(part, CMTaggedBufferGroupGetTypeID())) {
			CFRelease(group);
			return kCMTaggedBufferGroupError_ParamErr;
		}
		CFRange all = CFRangeMake(0, CFArrayGetCount(part->buffers));
		CFArrayAppendArray(group->collections, part->collections, all);
		CFArrayAppendArray(group->buffers, part->buffers, all);
	}
	*groupOut = group;
	return noErr;
}

CMItemCount CMTaggedBufferGroupGetCount(CMTaggedBufferGroupRef group)
{
	return group != NULL ? CFArrayGetCount(group->buffers) : 0;
}

static Boolean isIndex(CMTaggedBufferGroupRef group, CFIndex index)
{
	return index >= 0 && index < CMTaggedBufferGroupGetCount(group);
}

CMTagCollectionRef CMTaggedBufferGroupGetTagCollectionAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
{
	return isIndex(group, index) ? (CMTagCollectionRef)CFArrayGetValueAtIndex(group->collections, index) : NULL;
}

static CFTypeRef bufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index, CFTypeID type)
{
	if (!isIndex(group, index))
		return NULL;
	CFTypeRef buffer = CFArrayGetValueAtIndex(group->buffers, index);
	return CFGetTypeID(buffer) == type ? buffer : NULL;
}

CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
{
	return (CVPixelBufferRef)bufferAtIndex(group, index, CVPixelBufferGetTypeID());
}

CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
{
	return (CMSampleBufferRef)bufferAtIndex(group, index, CMSampleBufferGetTypeID());
}

CMItemCount CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection)
{
	CMItemCount matches = 0;
	for (CFIndex i = 0; tagCollection != NULL && i < CMTaggedBufferGroupGetCount(group); i++)
		matches += CMTagCollectionContainsTagsOfCollection(CMTaggedBufferGroupGetTagCollectionAtIndex(group, i),
			tagCollection) ? 1 : 0;
	return matches;
}

// The only buffer of the given type whose collection matches; NULL when there is none or more than one.
static CFTypeRef uniqueBuffer(CMTaggedBufferGroupRef group, CFTypeID type, CFIndex *indexOut,
	Boolean (^matches)(CMTagCollectionRef))
{
	CFTypeRef found = NULL;
	CFIndex foundIndex = 0;
	for (CFIndex i = 0; i < CMTaggedBufferGroupGetCount(group); i++) {
		CFTypeRef buffer = bufferAtIndex(group, i, type);
		if (buffer == NULL || !matches(CMTaggedBufferGroupGetTagCollectionAtIndex(group, i)))
			continue;
		if (found != NULL) {
			found = NULL;
			foundIndex = 0;
			break;
		}
		found = buffer;
		foundIndex = i;
	}
	if (indexOut != NULL)
		*indexOut = foundIndex;
	return found;
}

static CFTypeRef bufferForTag(CMTaggedBufferGroupRef group, CFTypeID type, CMTag tag, CFIndex *indexOut)
{
	return uniqueBuffer(group, type, indexOut,
		^Boolean(CMTagCollectionRef tags) { return CMTagCollectionContainsTag(tags, tag); });
}

static CFTypeRef bufferForTagCollection(CMTaggedBufferGroupRef group, CFTypeID type, CMTagCollectionRef wanted,
	CFIndex *indexOut)
{
	return uniqueBuffer(group, type, indexOut,
		^Boolean(CMTagCollectionRef tags) { return CMTagCollectionContainsTagsOfCollection(tags, wanted); });
}

CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferForTag(CMTaggedBufferGroupRef group, CMTag tag, CFIndex *indexOut)
{
	return (CVPixelBufferRef)bufferForTag(group, CVPixelBufferGetTypeID(), tag, indexOut);
}

CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferForTag(CMTaggedBufferGroupRef group, CMTag tag,
	CFIndex *indexOut)
{
	return (CMSampleBufferRef)bufferForTag(group, CMSampleBufferGetTypeID(), tag, indexOut);
}

CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection, CFIndex *indexOut)
{
	return (CVPixelBufferRef)bufferForTagCollection(group, CVPixelBufferGetTypeID(), tagCollection, indexOut);
}

CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection, CFIndex *indexOut)
{
	return (CMSampleBufferRef)bufferForTagCollection(group, CMSampleBufferGetTypeID(), tagCollection, indexOut);
}

#pragma mark - Format description

static void setNumber(CFMutableDictionaryRef dict, CFStringRef key, int64_t value)
{
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt64Type, &value);
	if (number != NULL) {
		CFDictionarySetValue(dict, key, number);
		CFRelease(number);
	}
}

// GUESS: what makes two groups' formats equal is, entry by entry and in order, the tags and the buffer's format.
static CFDictionaryRef copyEntryFormat(CMTagCollectionRef tags, CFTypeRef buffer)
{
	CFMutableDictionaryRef entry = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFDictionaryRef tagDictionary = CMTagCollectionCopyAsDictionary(tags, NULL);
	if (entry == NULL || tagDictionary == NULL) {
		if (entry != NULL)
			CFRelease(entry);
		if (tagDictionary != NULL)
			CFRelease(tagDictionary);
		return NULL;
	}
	CFDictionarySetValue(entry, CFSTR("tags"), tagDictionary);
	CFRelease(tagDictionary);
	if (CFGetTypeID(buffer) == CVPixelBufferGetTypeID()) {
		CVPixelBufferRef pixels = (CVPixelBufferRef)buffer;
		setNumber(entry, CFSTR("width"), CVPixelBufferGetWidth(pixels));
		setNumber(entry, CFSTR("height"), CVPixelBufferGetHeight(pixels));
		setNumber(entry, CFSTR("pixelFormat"), CVPixelBufferGetPixelFormatType(pixels));
	} else {
		CMFormatDescriptionRef format = CMSampleBufferGetFormatDescription((CMSampleBufferRef)buffer);
		if (format != NULL)
			CFDictionarySetValue(entry, CFSTR("sampleFormat"), format);
	}
	return entry;
}

OSStatus CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(CFAllocatorRef allocator,
	CMTaggedBufferGroupRef taggedBufferGroup, CMTaggedBufferGroupFormatDescriptionRef *formatDescriptionOut)
{
	if (formatDescriptionOut == NULL)
		return kCMTaggedBufferGroupError_ParamErr;
	*formatDescriptionOut = NULL;
	if (taggedBufferGroup == NULL)
		return kCMTaggedBufferGroupError_ParamErr;
	CFMutableArrayRef entries = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (entries == NULL)
		return kCMTaggedBufferGroupError_AllocationFailed;
	for (CFIndex i = 0; i < CMTaggedBufferGroupGetCount(taggedBufferGroup); i++) {
		CFDictionaryRef entry = copyEntryFormat(CMTaggedBufferGroupGetTagCollectionAtIndex(taggedBufferGroup, i),
			CFArrayGetValueAtIndex(taggedBufferGroup->buffers, i));
		if (entry == NULL) {
			CFRelease(entries);
			return kCMTaggedBufferGroupError_AllocationFailed;
		}
		CFArrayAppendValue(entries, entry);
		CFRelease(entry);
	}
	const void *key = CFSTR("TaggedBuffers"), *value = entries;
	CFDictionaryRef extensions = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(entries);
	if (extensions == NULL)
		return kCMTaggedBufferGroupError_AllocationFailed;
	*formatDescriptionOut = _CMTaggedBufferGroupFormatDescriptionNew(allocator, extensions);
	CFRelease(extensions);
	return *formatDescriptionOut != NULL ? noErr : kCMTaggedBufferGroupError_AllocationFailed;
}

Boolean CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(CMTaggedBufferGroupFormatDescriptionRef desc,
	CMTaggedBufferGroupRef taggedBufferGroup)
{
	CMTaggedBufferGroupFormatDescriptionRef own;
	if (desc == NULL || CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(NULL, taggedBufferGroup, &own) != noErr)
		return false;
	Boolean equal = CMFormatDescriptionEqual(desc, own);
	CFRelease(own);
	return equal;
}
