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
	{CF_ROW(kCMMetadataBaseDataType_AffineTransformF64, "com.apple.metadata.affine-transform-float64")},
	{CF_ROW(kCMMetadataBaseDataType_BMP, "com.apple.metadata.datatype.BMP")},
	{CF_ROW(kCMMetadataBaseDataType_DimensionsF32, "com.apple.metadata.datatype.dimensions-float32")},
	{CF_ROW(kCMMetadataBaseDataType_ExtendedRasterRectangleValue, "com.apple.metadata.datatype.extended-raster-rectangle-value")},
	{CF_ROW(kCMMetadataBaseDataType_Float32, "com.apple.metadata.datatype.float32")},
	{CF_ROW(kCMMetadataBaseDataType_Float64, "com.apple.metadata.datatype.float64")},
	{CF_ROW(kCMMetadataBaseDataType_GIF, "com.apple.metadata.datatype.GIF")},
	{CF_ROW(kCMMetadataBaseDataType_JPEG, "com.apple.metadata.datatype.JPEG")},
	{CF_ROW(kCMMetadataBaseDataType_JSON, "com.apple.metadata.datatype.JSON")},
	{CF_ROW(kCMMetadataBaseDataType_PNG, "com.apple.metadata.datatype.PNG")},
	{CF_ROW(kCMMetadataBaseDataType_PerspectiveTransformF64, "com.apple.metadata.perspective-transform-float64")},
	{CF_ROW(kCMMetadataBaseDataType_PointF32, "com.apple.metadata.datatype.point-float32")},
	{CF_ROW(kCMMetadataBaseDataType_PolygonF32, "com.apple.metadata.datatype.polygon-float32")},
	{CF_ROW(kCMMetadataBaseDataType_PolylineF32, "com.apple.metadata.datatype.polyline-float32")},
	{CF_ROW(kCMMetadataBaseDataType_RasterRectangleValue, "com.apple.metadata.datatype.raster-rectangle-value")},
	{CF_ROW(kCMMetadataBaseDataType_RawData, "com.apple.metadata.datatype.raw-data")},
	{CF_ROW(kCMMetadataBaseDataType_RectF32, "com.apple.metadata.datatype.rectangle-float32")},
	{CF_ROW(kCMMetadataBaseDataType_SInt16, "com.apple.metadata.datatype.int16")},
	{CF_ROW(kCMMetadataBaseDataType_SInt32, "com.apple.metadata.datatype.int32")},
	{CF_ROW(kCMMetadataBaseDataType_SInt64, "com.apple.metadata.datatype.int64")},
	{CF_ROW(kCMMetadataBaseDataType_SInt8, "com.apple.metadata.datatype.int8")},
	{CF_ROW(kCMMetadataBaseDataType_UInt16, "com.apple.metadata.datatype.uint16")},
	{CF_ROW(kCMMetadataBaseDataType_UInt32, "com.apple.metadata.datatype.uint32")},
	{CF_ROW(kCMMetadataBaseDataType_UInt64, "com.apple.metadata.datatype.uint64")},
	{CF_ROW(kCMMetadataBaseDataType_UInt8, "com.apple.metadata.datatype.uint8")},
	{CF_ROW(kCMMetadataBaseDataType_UTF16, "com.apple.metadata.datatype.UTF-16")},
	{CF_ROW(kCMMetadataDataType_QuickTimeMetadataDirection, "com.apple.quicktime.direction")},
	{CF_ROW(kCMMetadataDataType_QuickTimeMetadataLocation_ISO6709, "com.apple.quicktime.location.ISO6709")},
	{CF_ROW(kCMMetadataDataType_QuickTimeMetadataMilliLux, "com.apple.quicktime.milli-lux")},
	{CF_ROW(kCMMetadataDataType_QuickTimeMetadataUUID, "com.apple.quicktime.uuid")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataDirection_Facing, "mdta/com.apple.quicktime.direction.facing")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleMono, "mdta/com.apple.quicktime.video.display-mask-rect.mono")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleStereoLeft, "mdta/com.apple.quicktime.video.display-mask-rect.stereo-left")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataDisplayMaskRectangleStereoRight, "mdta/com.apple.quicktime.video.display-mask-rect.stereo-right")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataLivePhotoStillImageTransform, "mdta/com.apple.quicktime.live-photo-still-image-transform")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataLivePhotoStillImageTransformReferenceDimensions, "mdta/com.apple.quicktime.live-photo-still-image-transform-reference-dimensions")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataLocation_ISO6709, "mdta/com.apple.quicktime.location.ISO6709")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataPreferredAffineTransform, "mdta/com.apple.quicktime.preferred-affine-transform")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataPresentationImmersiveMedia, "mdta/com.apple.quicktime.video.presentation.immersive-media")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataSceneIlluminance, "mdta/com.apple.quicktime.scene-illuminance")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataSegmentIdentifier, "mdta/com.apple.quicktime.segment-identifier")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataSpatialAudioMix, "mdta/com.apple.quicktime.cinematic-audio")},
	{CF_ROW(kCMMetadataIdentifier_QuickTimeMetadataVideoOrientation, "mdta/com.apple.quicktime.video-orientation")},
	{CF_ROW(kCMMetadataKeySpace_HLSDateRange, "lsdr")},
	{CF_ROW(kCMMetadataKeySpace_ID3, "org.id3")},
	{CF_ROW(kCMMetadataKeySpace_ISOUserData, "uiso")},
	{CF_ROW(kCMMetadataKeySpace_Icy, "icy")},
	{CF_ROW(kCMMetadataKeySpace_QuickTimeMetadata, "mdta")},
	{CF_ROW(kCMMetadataKeySpace_QuickTimeUserData, "udta")},
	{CF_ROW(kCMMetadataKeySpace_iTunes, "itsk")},
	{CF_ROW(kCMFormatDescriptionExtensionKey_MetadataKeyTable, "MetadataKeyTable")},
	{CF_ROW(kCMFormatDescriptionExtension_AlphaChannelMode, "AlphaChannelMode")},
	{CF_ROW(kCMFormatDescriptionExtension_AlternativeTransferCharacteristics, "AlternativeTransferCharacteristics")},
	{CF_ROW(kCMFormatDescriptionExtension_AuxiliaryTypeInfo, "AuxiliaryTypeInfo")},
	{CF_ROW(kCMFormatDescriptionExtension_BytesPerRow, "CVBytesPerRow")},
	{CF_ROW(kCMFormatDescriptionExtension_CameraCalibrationDataLensCollection, "CameraCalibrationDataLensCollection")},
	{CF_ROW(kCMFormatDescriptionExtension_ChromaLocationBottomField, "CVImageBufferChromaLocationBottomField")},
	{CF_ROW(kCMFormatDescriptionExtension_ChromaLocationTopField, "CVImageBufferChromaLocationTopField")},
	{CF_ROW(kCMFormatDescriptionExtension_CleanAperture, "CVCleanAperture")},
	{CF_ROW(kCMFormatDescriptionExtension_ContentColorVolume, "ContentColorVolume")},
	{CF_ROW(kCMFormatDescriptionExtension_ConvertedFromExternalSphericalTags, "ConvertedFromExternalSphericalTags")},
	{CF_ROW(kCMFormatDescriptionExtension_FieldCount, "CVFieldCount")},
	{CF_ROW(kCMFormatDescriptionExtension_FieldDetail, "CVFieldDetail")},
	{CF_ROW(kCMFormatDescriptionExtension_GammaLevel, "CVImageBufferGammaLevel")},
	{CF_ROW(kCMFormatDescriptionExtension_HasAdditionalViews, "HasAdditionalViews")},
	{CF_ROW(kCMFormatDescriptionExtension_HasLeftStereoEyeView, "HasLeftStereoEyeView")},
	{CF_ROW(kCMFormatDescriptionExtension_HasRightStereoEyeView, "HasRightStereoEyeView")},
	{CF_ROW(kCMFormatDescriptionExtension_HeroEye, "HeroEye")},
	{CF_ROW(kCMFormatDescriptionExtension_HorizontalDisparityAdjustment, "HorizontalDisparityAdjustment")},
	{CF_ROW(kCMFormatDescriptionExtension_HorizontalFieldOfView, "HorizontalFieldOfView")},
	{CF_ROW(kCMFormatDescriptionExtension_ICCProfile, "CVImageBufferICCProfile")},
	{CF_ROW(kCMFormatDescriptionExtension_LogTransferFunction, "LogTransferFunction")},
	{CF_ROW(kCMFormatDescriptionExtension_OriginalCompressionSettings, "com.apple.fig.format_description.original_compression_settings")},
	{CF_ROW(kCMFormatDescriptionExtension_PixelAspectRatio, "CVPixelAspectRatio")},
	{CF_ROW(kCMFormatDescriptionExtension_ProjectionKind, "ProjectionKind")},
	{CF_ROW(kCMFormatDescriptionExtension_ProtectedContentOriginalFormat, "CommonEncryptionOriginalFormat")},
	{CF_ROW(kCMFormatDescriptionExtension_RevisionLevel, "RevisionLevel")},
	{CF_ROW(kCMFormatDescriptionExtension_SpatialQuality, "SpatialQuality")},
	{CF_ROW(kCMFormatDescriptionExtension_StereoCameraBaseline, "StereoCameraBaseline")},
	{CF_ROW(kCMFormatDescriptionExtension_TemporalQuality, "TemporalQuality")},
	{CF_ROW(kCMFormatDescriptionExtension_Vendor, "Vendor")},
	{CF_ROW(kCMFormatDescriptionExtension_VerbatimImageDescription, "VerbatimSampleDescription")},
	{CF_ROW(kCMFormatDescriptionExtension_Version, "Version")},
	{CF_ROW(kCMFormatDescriptionExtension_ViewPackingKind, "ViewPackingKind")},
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
