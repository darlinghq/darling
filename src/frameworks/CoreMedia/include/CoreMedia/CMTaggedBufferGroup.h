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

#ifndef _CMTAGGEDBUFFERGROUP_H_
#define _CMTAGGEDBUFFERGROUP_H_

#include <CoreMedia/CMSampleBuffer.h>
#include <CoreMedia/CMTagCollection.h>
#include <CoreVideo/CVPixelBuffer.h>

CF_IMPLICIT_BRIDGING_ENABLED

typedef struct CF_BRIDGED_TYPE(id) OpaqueCMTaggedBufferGroup *CMTaggedBufferGroupRef;
typedef CMFormatDescriptionRef CMTaggedBufferGroupFormatDescriptionRef;
typedef FourCharCode CMTaggedBufferGroupFormatType;

typedef CF_ENUM(OSStatus, CMTaggedBufferGroupError) {
	kCMTaggedBufferGroupError_ParamErr = -15780, // GUESS
	kCMTaggedBufferGroupError_AllocationFailed = -15781, // GUESS
	kCMTaggedBufferGroupError_InternalError = -15782, // GUESS
};

CM_EXPORT CFTypeID CMTaggedBufferGroupGetTypeID(void) API_AVAILABLE(macos(14.0));

// buffers holds CVPixelBuffers and CMSampleBuffers, one for each collection of tagCollections.
CM_EXPORT OSStatus CMTaggedBufferGroupCreate(CFAllocatorRef allocator, CFArrayRef tagCollections, CFArrayRef buffers,
	CM_RETURNS_RETAINED_PARAMETER CMTaggedBufferGroupRef *groupOut) API_AVAILABLE(macos(14.0));
CM_EXPORT OSStatus CMTaggedBufferGroupCreateCombined(CFAllocatorRef allocator, CFArrayRef taggedBufferGroups,
	CM_RETURNS_RETAINED_PARAMETER CMTaggedBufferGroupRef *groupOut) API_AVAILABLE(macos(14.0));

CM_EXPORT CMItemCount CMTaggedBufferGroupGetCount(CMTaggedBufferGroupRef group) API_AVAILABLE(macos(14.0));
CM_EXPORT CMItemCount CMTaggedBufferGroupGetNumberOfMatchesForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection) API_AVAILABLE(macos(14.0));
CM_EXPORT CMTagCollectionRef CMTaggedBufferGroupGetTagCollectionAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
	API_AVAILABLE(macos(14.0));

CM_EXPORT CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
	API_AVAILABLE(macos(14.0));
CM_EXPORT CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferForTag(CMTaggedBufferGroupRef group, CMTag tag,
	CFIndex *indexOut) API_AVAILABLE(macos(14.0));
CM_EXPORT CVPixelBufferRef CMTaggedBufferGroupGetCVPixelBufferForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection, CFIndex *indexOut) API_AVAILABLE(macos(14.0));
CM_EXPORT CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferAtIndex(CMTaggedBufferGroupRef group, CFIndex index)
	API_AVAILABLE(macos(14.0));
CM_EXPORT CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferForTag(CMTaggedBufferGroupRef group, CMTag tag,
	CFIndex *indexOut) API_AVAILABLE(macos(14.0));
CM_EXPORT CMSampleBufferRef CMTaggedBufferGroupGetCMSampleBufferForTagCollection(CMTaggedBufferGroupRef group,
	CMTagCollectionRef tagCollection, CFIndex *indexOut) API_AVAILABLE(macos(14.0));

CM_EXPORT OSStatus CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(CFAllocatorRef allocator,
	CMTaggedBufferGroupRef taggedBufferGroup,
	CM_RETURNS_RETAINED_PARAMETER CMTaggedBufferGroupFormatDescriptionRef *formatDescriptionOut)
	API_AVAILABLE(macos(14.0));
CM_EXPORT Boolean CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(
	CMTaggedBufferGroupFormatDescriptionRef desc, CMTaggedBufferGroupRef taggedBufferGroup)
	API_AVAILABLE(macos(14.0));

CF_IMPLICIT_BRIDGING_DISABLED

#endif
