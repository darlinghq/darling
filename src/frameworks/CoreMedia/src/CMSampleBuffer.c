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

#include <CoreMedia/CMSampleBuffer.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/coremedia_key_constants.m
const CFStringRef kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount = CFSTR("AudioIndependentSampleDecoderRefreshCount");
const CFStringRef kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData = CFSTR("CryptorSubsampleAuxiliaryData");
const CFStringRef kCMSampleAttachmentKey_DependsOnOthers = CFSTR("DependsOnOthers");
const CFStringRef kCMSampleAttachmentKey_DoNotDisplay = CFSTR("DoNotDisplay");
const CFStringRef kCMSampleAttachmentKey_EarlierDisplayTimesAllowed = CFSTR("EarlierDisplayTimesAllowed");
const CFStringRef kCMSampleAttachmentKey_HDR10PlusPerFrameData = CFSTR("HDR10PlusPerFrameData");
const CFStringRef kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess = CFSTR("HEVCStepwiseTemporalSubLayerAccess");
const CFStringRef kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType = CFSTR("HEVCSyncSampleNALUnitType");
const CFStringRef kCMSampleAttachmentKey_HEVCTemporalLevelInfo = CFSTR("HEVCTemporalLevelInfo");
const CFStringRef kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess = CFSTR("HEVCTemporalSubLayerAccess");
const CFStringRef kCMSampleAttachmentKey_HasRedundantCoding = CFSTR("HasRedundantCoding");
const CFStringRef kCMSampleAttachmentKey_PostDecodeProcessingMetadata = CFSTR("PostDecodeProcessingMetadata");
const CFStringRef kCMSampleBufferAttachmentKey_CameraIntrinsicMatrix = CFSTR("CameraIntrinsicMatrix");
const CFStringRef kCMSampleBufferAttachmentKey_DisplayEmptyMediaImmediately = CFSTR("DisplayEmptyMediaImmediately");
const CFStringRef kCMSampleBufferAttachmentKey_DrainAfterDecoding = CFSTR("DrainAfterDecoding");
const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReason = CFSTR("DroppedFrameReason");
const CFStringRef kCMSampleBufferAttachmentKey_DroppedFrameReasonInfo = CFSTR("DroppedFrameReasonInfo");
const CFStringRef kCMSampleBufferAttachmentKey_EmptyMedia = CFSTR("EmptyMedia");
const CFStringRef kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration = CFSTR("EndsPreviousSampleDuration");
const CFStringRef kCMSampleBufferAttachmentKey_FillDiscontinuitiesWithSilence = CFSTR("FillDiscontinuitiesWithSilence");
const CFStringRef kCMSampleBufferAttachmentKey_ForceKeyFrame = CFSTR("ForceKeyFrame");
const CFStringRef kCMSampleBufferAttachmentKey_GradualDecoderRefresh = CFSTR("GradualDecoderRefresh");
const CFStringRef kCMSampleBufferAttachmentKey_PermanentEmptyMedia = CFSTR("PermanentEmptyMedia");
const CFStringRef kCMSampleBufferAttachmentKey_PostNotificationWhenConsumed = CFSTR("PostNotificationWhenConsumed");
const CFStringRef kCMSampleBufferAttachmentKey_ResumeOutput = CFSTR("ResumeOutput");
const CFStringRef kCMSampleBufferAttachmentKey_Reverse = CFSTR("Reverse");
const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceByteOffset = CFSTR("SampleReferenceByteOffset");
const CFStringRef kCMSampleBufferAttachmentKey_SampleReferenceURL = CFSTR("SampleReferenceURL");
const CFStringRef kCMSampleBufferAttachmentKey_SpeedMultiplier = CFSTR("SpeedMultiplier");
const CFStringRef kCMSampleBufferAttachmentKey_StillImageLensStabilizationInfo = CFSTR("StillImageLensStabilizationInfo");
const CFStringRef kCMSampleBufferAttachmentKey_TransitionID = CFSTR("TransitionID");
const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtEnd = CFSTR("TrimDurationAtEnd");
const CFStringRef kCMSampleBufferConduitNotificationParameter_MaxUpcomingOutputPTS = CFSTR("MaxUpcomingOutputPTS");
const CFStringRef kCMSampleBufferConduitNotificationParameter_MinUpcomingOutputPTS = CFSTR("MinUpcomingOutputPTS");
const CFStringRef kCMSampleBufferConduitNotificationParameter_ResumeTag = CFSTR("ResumeTag");
const CFStringRef kCMSampleBufferConduitNotificationParameter_UpcomingOutputPTSRangeMayOverlapQueuedOutputPTSRange = CFSTR("UpcomingOutputPTSRangeMayOverlapQueuedOutputPTSRange");
const CFStringRef kCMSampleBufferConduitNotification_InhibitOutputUntil = CFSTR("InhibitOutputUntil");
const CFStringRef kCMSampleBufferConduitNotification_ResetOutput = CFSTR("ResetOutput");
const CFStringRef kCMSampleBufferConduitNotification_UpcomingOutputPTSRangeChanged = CFSTR("UpcomingOutputPTSRangeChanged");
const CFStringRef kCMSampleBufferConsumerNotification_BufferConsumed = CFSTR("BufferConsumed");
const CFStringRef kCMSampleBufferDroppedFrameReasonInfo_CameraModeSwitch = CFSTR("CameraModeSwitch");
const CFStringRef kCMSampleBufferDroppedFrameReason_Discontinuity = CFSTR("Discontinuity");
const CFStringRef kCMSampleBufferDroppedFrameReason_FrameWasLate = CFSTR("FrameWasLate");
const CFStringRef kCMSampleBufferDroppedFrameReason_OutOfBuffers = CFSTR("OutOfBuffers");
const CFStringRef kCMSampleBufferLensStabilizationInfo_Active = CFSTR("Active");
const CFStringRef kCMSampleBufferLensStabilizationInfo_Off = CFSTR("Off");
const CFStringRef kCMSampleBufferLensStabilizationInfo_OutOfRange = CFSTR("OutOfRange");
const CFStringRef kCMSampleBufferLensStabilizationInfo_Unavailable = CFSTR("Unavailable");
const CFStringRef kCMSampleBufferNotificationParameter_OSStatus = CFSTR("OSStatus");
const CFStringRef kCMSampleBufferNotification_DataBecameReady = CFSTR("FigSampleBufferDataBecameReady");
const CFStringRef kCMSampleBufferNotification_DataFailed = CFSTR("CMSampleBufferDataFailed");

const CMSampleTimingInfo kCMTimingInfoInvalid = {
    .duration = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
    .presentationTimeStamp = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
    .decodeTimeStamp = { .value = 0, .timescale = 0, .flags = 0, .epoch = 0 },
};

const CFStringRef kCMSampleAttachmentKey_DisplayImmediately = CFSTR("DisplayImmediately");
const CFStringRef kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding = CFSTR("ResetDecoderBeforeDecoding");
const CFStringRef kCMSampleBufferAttachmentKey_TrimDurationAtStart = CFSTR("TrimDurationAtStart");
