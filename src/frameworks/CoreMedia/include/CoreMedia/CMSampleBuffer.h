/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#ifndef _CMSAMPLEBUFFER_H_
#define _CMSAMPLEBUFFER_H_

#include <CoreMedia/CMBase.h>
#include <CoreMedia/CMTime.h>
#include <CoreMedia/CMFormatDescription.h>
#include <CoreMedia/CMBlockBuffer.h>

CF_IMPLICIT_BRIDGING_ENABLED

enum {
	kCMSampleBufferError_AllocationFailed = -12730,
	kCMSampleBufferError_RequiredParameterMissing = -12731,
	kCMSampleBufferError_AlreadyHasDataBuffer = -12732,
	kCMSampleBufferError_BufferNotReady = -12733,
	kCMSampleBufferError_SampleIndexOutOfRange = -12734,
	kCMSampleBufferError_BufferHasNoSampleSizes = -12735,
	kCMSampleBufferError_BufferHasNoSampleTimingInfo = -12736,
	kCMSampleBufferError_ArrayTooSmall = -12737,
	kCMSampleBufferError_InvalidEntryCount = -12738,
	kCMSampleBufferError_CannotSubdivide = -12739,
	kCMSampleBufferError_SampleTimingInfoInvalid = -12740,
	kCMSampleBufferError_InvalidMediaTypeForOperation = -12741,
	kCMSampleBufferError_InvalidSampleData = -12742,
	kCMSampleBufferError_InvalidMediaFormat = -12743,
	kCMSampleBufferError_Invalidated = -12744,
	kCMSampleBufferError_DataFailed = -16750,
	kCMSampleBufferError_DataCanceled = -16751,
};

enum {
	kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment = (1L << 0),
};

typedef struct CF_BRIDGED_TYPE(id) opaqueCMSampleBuffer *CMSampleBufferRef;

#pragma pack(push, 4)
typedef struct {
	CMTime duration;
	CMTime presentationTimeStamp;
	CMTime decodeTimeStamp;
} CMSampleTimingInfo;
#pragma pack(pop)

CM_EXPORT const CMSampleTimingInfo kCMTimingInfoInvalid;

typedef OSStatus (*CMSampleBufferMakeDataReadyCallback)(CMSampleBufferRef sbuf, void *makeDataReadyRefcon);
#if __BLOCKS__
typedef OSStatus (^CMSampleBufferMakeDataReadyHandler)(CMSampleBufferRef sbuf);
#endif

CM_EXPORT const CFStringRef kCMSampleAttachmentKey_NotSync;
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_PartialSync;
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_DisplayImmediately;
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_IsDependedOnByOthers;
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding;
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtStart;
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount API_AVAILABLE(macos(10.15));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData API_AVAILABLE(macos(12.0));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_DependsOnOthers API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_DoNotDisplay API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_EarlierDisplayTimesAllowed API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HDR10PlusPerFrameData API_AVAILABLE(macos(13.0));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HEVCTemporalLevelInfo API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_HasRedundantCoding API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleAttachmentKey_PostDecodeProcessingMetadata API_AVAILABLE(macos(15.0));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_CameraIntrinsicMatrix API_AVAILABLE(macos(10.13));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_DisplayEmptyMediaImmediately API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_DrainAfterDecoding API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReason API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReasonInfo API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_EmptyMedia API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_FillDiscontinuitiesWithSilence API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_ForceKeyFrame API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_GradualDecoderRefresh API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_PermanentEmptyMedia API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_PostNotificationWhenConsumed API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_ResumeOutput API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_Reverse API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceByteOffset API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceURL API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_SpeedMultiplier API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_StillImageLensStabilizationInfo API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_TransitionID API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtEnd API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotificationParameter_MaxUpcomingOutputPTS API_AVAILABLE(macos(10.8));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotificationParameter_MinUpcomingOutputPTS API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotificationParameter_ResumeTag API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotificationParameter_UpcomingOutputPTSRangeMayOverlapQueuedOutputPTSRange API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotification_InhibitOutputUntil API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotification_ResetOutput API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConduitNotification_UpcomingOutputPTSRangeChanged API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferConsumerNotification_BufferConsumed API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferDroppedFrameReasonInfo_CameraModeSwitch API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMSampleBufferDroppedFrameReason_Discontinuity API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMSampleBufferDroppedFrameReason_FrameWasLate API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMSampleBufferDroppedFrameReason_OutOfBuffers API_AVAILABLE(macos(10.9));
CM_EXPORT const CFStringRef kCMSampleBufferLensStabilizationInfo_Active API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMSampleBufferLensStabilizationInfo_Off API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMSampleBufferLensStabilizationInfo_OutOfRange API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMSampleBufferLensStabilizationInfo_Unavailable API_AVAILABLE(macos(10.11));
CM_EXPORT const CFStringRef kCMSampleBufferNotificationParameter_OSStatus API_AVAILABLE(macos(10.10));
CM_EXPORT const CFStringRef kCMSampleBufferNotification_DataBecameReady API_AVAILABLE(macos(10.7));
CM_EXPORT const CFStringRef kCMSampleBufferNotification_DataFailed API_AVAILABLE(macos(10.10));

CM_EXPORT CFTypeID CMSampleBufferGetTypeID(void);
CM_EXPORT OSStatus CMSampleBufferCreate(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer, Boolean dataReady,
	CMSampleBufferMakeDataReadyCallback makeDataReadyCallback, void *makeDataReadyRefcon,
	CMFormatDescriptionRef formatDescription, CMItemCount numSamples, CMItemCount numSampleTimingEntries,
	const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries,
	const size_t *sampleSizeArray, CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut);
CM_EXPORT OSStatus CMSampleBufferCreateReady(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer,
	CMFormatDescriptionRef formatDescription, CMItemCount numSamples, CMItemCount numSampleTimingEntries,
	const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries, const size_t *sampleSizeArray,
	CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut);
#if __BLOCKS__
CM_EXPORT OSStatus CMSampleBufferCreateWithMakeDataReadyHandler(CFAllocatorRef allocator, CMBlockBufferRef dataBuffer,
	Boolean dataReady, CMFormatDescriptionRef formatDescription, CMItemCount numSamples,
	CMItemCount numSampleTimingEntries, const CMSampleTimingInfo *sampleTimingArray, CMItemCount numSampleSizeEntries,
	const size_t *sampleSizeArray, CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut,
	CMSampleBufferMakeDataReadyHandler makeDataReadyHandler) API_AVAILABLE(macos(10.14.4));
#endif
CM_EXPORT OSStatus CMSampleBufferCreateCopyWithNewTiming(CFAllocatorRef allocator, CMSampleBufferRef originalSBuf,
	CMItemCount numSampleTimingEntries, const CMSampleTimingInfo *sampleTimingArray,
	CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut)
	CF_SWIFT_NAME(CMSampleBufferCreateCopyWithNewTiming(allocator:sampleBuffer:sampleTimingEntryCount:sampleTimingArray:sampleBufferOut:));
CM_EXPORT OSStatus CMSampleBufferCopySampleBufferForRange(CFAllocatorRef allocator, CMSampleBufferRef sbuf,
	CFRange sampleRange, CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut)
	CF_SWIFT_NAME(CMSampleBufferCopySampleBufferForRange(allocator:sampleBuffer:sampleRange:sampleBufferOut:));
CM_EXPORT OSStatus CMSampleBufferCreateForImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	Boolean dataReady, CMSampleBufferMakeDataReadyCallback makeDataReadyCallback, void *makeDataReadyRefcon,
	CMVideoFormatDescriptionRef formatDescription, const CMSampleTimingInfo *sampleTiming,
	CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut);
CM_EXPORT OSStatus CMSampleBufferCreateReadyWithImageBuffer(CFAllocatorRef allocator, CVImageBufferRef imageBuffer,
	CMVideoFormatDescriptionRef formatDescription, const CMSampleTimingInfo *sampleTiming,
	CF_RETURNS_RETAINED CMSampleBufferRef *sampleBufferOut);
CM_EXPORT CVImageBufferRef CMSampleBufferGetImageBuffer(CMSampleBufferRef sbuf);
CM_EXPORT Boolean CMSampleBufferDataIsReady(CMSampleBufferRef sbuf);
CM_EXPORT OSStatus CMSampleBufferMakeDataReady(CMSampleBufferRef sbuf);
CM_EXPORT OSStatus CMSampleBufferSetDataReady(CMSampleBufferRef sbuf);
CM_EXPORT OSStatus CMSampleBufferSetDataFailed(CMSampleBufferRef sbuf, OSStatus status)
	CF_SWIFT_NAME(CMSampleBufferSetDataFailed(_:status:)) API_AVAILABLE(macos(10.10));
CM_EXPORT Boolean CMSampleBufferHasDataFailed(CMSampleBufferRef sbuf, OSStatus *statusOut)
	CF_SWIFT_NAME(CMSampleBufferHasDataFailed(_:statusOut:)) API_AVAILABLE(macos(10.10));
CM_EXPORT OSStatus CMSampleBufferSetDataBuffer(CMSampleBufferRef sbuf, CMBlockBufferRef dataBuffer)
	CF_SWIFT_NAME(CMSampleBufferSetDataBuffer(_:newValue:));
CM_EXPORT OSStatus CMSampleBufferSetDataBufferFromAudioBufferList(CMSampleBufferRef sbuf,
	CFAllocatorRef blockBufferStructureAllocator, CFAllocatorRef blockBufferBlockAllocator, uint32_t flags,
	const AudioBufferList *bufferList)
	CF_SWIFT_NAME(CMSampleBufferSetDataBufferFromAudioBufferList(_:blockBufferAllocator:blockBufferMemoryAllocator:flags:bufferList:));
CM_EXPORT OSStatus CMSampleBufferCopyPCMDataIntoAudioBufferList(CMSampleBufferRef sbuf, int32_t frameOffset,
	int32_t numFrames, AudioBufferList *bufferList)
	CF_SWIFT_NAME(CMSampleBufferCopyPCMDataIntoAudioBufferList(_:at:frameCount:into:)) API_AVAILABLE(macos(10.9));
CM_EXPORT OSStatus CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(CMSampleBufferRef sbuf,
	size_t *bufferListSizeNeededOut, AudioBufferList *bufferListOut, size_t bufferListSize,
	CFAllocatorRef blockBufferStructureAllocator, CFAllocatorRef blockBufferBlockAllocator, uint32_t flags,
	CF_RETURNS_RETAINED CMBlockBufferRef *blockBufferOut)
	CF_SWIFT_NAME(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(_:bufferListSizeNeededOut:bufferListOut:bufferListSize:blockBufferAllocator:blockBufferMemoryAllocator:flags:blockBufferOut:));
CM_EXPORT CMBlockBufferRef CMSampleBufferGetDataBuffer(CMSampleBufferRef sbuf);
CM_EXPORT CMTime CMSampleBufferGetOutputPresentationTimeStamp(CMSampleBufferRef sbuf);
CM_EXPORT size_t CMSampleBufferGetSampleSize(CMSampleBufferRef sbuf, CMItemIndex sampleIndex);
CM_EXPORT OSStatus CMSampleBufferGetSampleTimingInfo(CMSampleBufferRef sbuf, CMItemIndex sampleIndex,
	CMSampleTimingInfo *timingInfoOut);
CM_EXPORT size_t CMSampleBufferGetTotalSampleSize(CMSampleBufferRef sbuf);
CM_EXPORT Boolean CMSampleBufferIsValid(CMSampleBufferRef sbuf);
CM_EXPORT CMTime CMSampleBufferGetDecodeTimeStamp(CMSampleBufferRef sbuf);
CM_EXPORT CMTime CMSampleBufferGetPresentationTimeStamp(CMSampleBufferRef sbuf);
CM_EXPORT CMTime CMSampleBufferGetDuration(CMSampleBufferRef sbuf);
CM_EXPORT CMFormatDescriptionRef CMSampleBufferGetFormatDescription(CMSampleBufferRef sbuf);
CM_EXPORT CFArrayRef CMSampleBufferGetSampleAttachmentsArray(CMSampleBufferRef sbuf, Boolean createIfNecessary);
CM_EXPORT CMItemCount CMSampleBufferGetNumSamples(CMSampleBufferRef sbuf);
CM_EXPORT OSStatus CMSampleBufferCallForEachSample(CMSampleBufferRef sbuf,
	OSStatus (*callback)(CMSampleBufferRef sampleBuffer, CMItemCount index, void *refcon), void *refcon);

CF_IMPLICIT_BRIDGING_DISABLED

#endif
