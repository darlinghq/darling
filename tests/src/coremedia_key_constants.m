// CFLAGS: -framework Foundation -framework CoreMedia
// Copyright (C) 2026 Darling developers
//
// CoreMedia string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <CoreMedia/CoreMedia.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define CF_ROW(constant, expected) #constant, &constant, CFSTR(expected)

static const struct {
	const char *name;
	const CFStringRef *constant;
	CFStringRef expected;
} cfRows[] = {
	{CF_ROW(kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount, "AudioIndependentSampleDecoderRefreshCount")},
	{CF_ROW(kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData, "CryptorSubsampleAuxiliaryData")},
	{CF_ROW(kCMSampleAttachmentKey_DependsOnOthers, "DependsOnOthers")},
	{CF_ROW(kCMSampleAttachmentKey_DoNotDisplay, "DoNotDisplay")},
	{CF_ROW(kCMSampleAttachmentKey_EarlierDisplayTimesAllowed, "EarlierDisplayTimesAllowed")},
	{CF_ROW(kCMSampleAttachmentKey_HDR10PlusPerFrameData, "HDR10PlusPerFrameData")},
	{CF_ROW(kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess, "HEVCStepwiseTemporalSubLayerAccess")},
	{CF_ROW(kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType, "HEVCSyncSampleNALUnitType")},
	{CF_ROW(kCMSampleAttachmentKey_HEVCTemporalLevelInfo, "HEVCTemporalLevelInfo")},
	{CF_ROW(kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess, "HEVCTemporalSubLayerAccess")},
	{CF_ROW(kCMSampleAttachmentKey_HasRedundantCoding, "HasRedundantCoding")},
	{CF_ROW(kCMSampleAttachmentKey_PostDecodeProcessingMetadata, "PostDecodeProcessingMetadata")},
	{CF_ROW(kCMSampleBufferAttachmentKey_CameraIntrinsicMatrix, "CameraIntrinsicMatrix")},
	{CF_ROW(kCMSampleBufferAttachmentKey_DisplayEmptyMediaImmediately, "DisplayEmptyMediaImmediately")},
	{CF_ROW(kCMSampleBufferAttachmentKey_DrainAfterDecoding, "DrainAfterDecoding")},
	{CF_ROW(kCMSampleBufferAttachmentKey_DroppedFrameReason, "DroppedFrameReason")},
	{CF_ROW(kCMSampleBufferAttachmentKey_DroppedFrameReasonInfo, "DroppedFrameReasonInfo")},
	{CF_ROW(kCMSampleBufferAttachmentKey_EmptyMedia, "EmptyMedia")},
	{CF_ROW(kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration, "EndsPreviousSampleDuration")},
	{CF_ROW(kCMSampleBufferAttachmentKey_FillDiscontinuitiesWithSilence, "FillDiscontinuitiesWithSilence")},
	{CF_ROW(kCMSampleBufferAttachmentKey_ForceKeyFrame, "ForceKeyFrame")},
	{CF_ROW(kCMSampleBufferAttachmentKey_GradualDecoderRefresh, "GradualDecoderRefresh")},
	{CF_ROW(kCMSampleBufferAttachmentKey_PermanentEmptyMedia, "PermanentEmptyMedia")},
	{CF_ROW(kCMSampleBufferAttachmentKey_PostNotificationWhenConsumed, "PostNotificationWhenConsumed")},
	{CF_ROW(kCMSampleBufferAttachmentKey_ResumeOutput, "ResumeOutput")},
	{CF_ROW(kCMSampleBufferAttachmentKey_Reverse, "Reverse")},
	{CF_ROW(kCMSampleBufferAttachmentKey_SampleReferenceByteOffset, "SampleReferenceByteOffset")},
	{CF_ROW(kCMSampleBufferAttachmentKey_SampleReferenceURL, "SampleReferenceURL")},
	{CF_ROW(kCMSampleBufferAttachmentKey_SpeedMultiplier, "SpeedMultiplier")},
	{CF_ROW(kCMSampleBufferAttachmentKey_StillImageLensStabilizationInfo, "StillImageLensStabilizationInfo")},
	{CF_ROW(kCMSampleBufferAttachmentKey_TransitionID, "TransitionID")},
	{CF_ROW(kCMSampleBufferAttachmentKey_TrimDurationAtEnd, "TrimDurationAtEnd")},
	{CF_ROW(kCMSampleBufferConduitNotificationParameter_MaxUpcomingOutputPTS, "MaxUpcomingOutputPTS")},
	{CF_ROW(kCMSampleBufferConduitNotificationParameter_MinUpcomingOutputPTS, "MinUpcomingOutputPTS")},
	{CF_ROW(kCMSampleBufferConduitNotificationParameter_ResumeTag, "ResumeTag")},
	{CF_ROW(kCMSampleBufferConduitNotificationParameter_UpcomingOutputPTSRangeMayOverlapQueuedOutputPTSRange, "UpcomingOutputPTSRangeMayOverlapQueuedOutputPTSRange")},
	{CF_ROW(kCMSampleBufferConduitNotification_InhibitOutputUntil, "InhibitOutputUntil")},
	{CF_ROW(kCMSampleBufferConduitNotification_ResetOutput, "ResetOutput")},
	{CF_ROW(kCMSampleBufferConduitNotification_UpcomingOutputPTSRangeChanged, "UpcomingOutputPTSRangeChanged")},
	{CF_ROW(kCMSampleBufferConsumerNotification_BufferConsumed, "BufferConsumed")},
	{CF_ROW(kCMSampleBufferDroppedFrameReasonInfo_CameraModeSwitch, "CameraModeSwitch")},
	{CF_ROW(kCMSampleBufferDroppedFrameReason_Discontinuity, "Discontinuity")},
	{CF_ROW(kCMSampleBufferDroppedFrameReason_FrameWasLate, "FrameWasLate")},
	{CF_ROW(kCMSampleBufferDroppedFrameReason_OutOfBuffers, "OutOfBuffers")},
	{CF_ROW(kCMSampleBufferLensStabilizationInfo_Active, "Active")},
	{CF_ROW(kCMSampleBufferLensStabilizationInfo_Off, "Off")},
	{CF_ROW(kCMSampleBufferLensStabilizationInfo_OutOfRange, "OutOfRange")},
	{CF_ROW(kCMSampleBufferLensStabilizationInfo_Unavailable, "Unavailable")},
	{CF_ROW(kCMSampleBufferNotificationParameter_OSStatus, "OSStatus")},
	{CF_ROW(kCMSampleBufferNotification_DataBecameReady, "FigSampleBufferDataBecameReady")},
	{CF_ROW(kCMSampleBufferNotification_DataFailed, "CMSampleBufferDataFailed")},
	{CF_ROW(kCMTimeMappingSourceKey, "source")},
	{CF_ROW(kCMTimeMappingTargetKey, "target")},
	{CF_ROW(kCMTimeRangeDurationKey, "duration")},
	{CF_ROW(kCMTimeRangeStartKey, "start")},
	{CF_ROW(kCMTimebaseNotificationKey_EventTime, "CMTimebaseEventTime")},
	{CF_ROW(kCMTimebaseNotification_EffectiveRateChanged, "CMTimebaseEffectiveRateChanged")},
	{CF_ROW(kCMTimebaseNotification_TimeJumped, "CMTimebaseTimeJumped")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(cfRows) / sizeof(cfRows[0]); i++) {
			CFStringRef value = *cfRows[i].constant;
			if (value == NULL || !CFEqual(value, cfRows[i].expected)) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", cfRows[i].name,
				    value ? [(NSString *)value UTF8String] : "(null)", [(NSString *)cfRows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
