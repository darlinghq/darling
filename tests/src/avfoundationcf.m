// CFLAGS: -Isrc/private-frameworks/AVFoundationCF/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework AVFoundationCF -framework MediaToolbox -framework QuartzCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for AVFoundationCF.framework (MRC). */

#if !defined(__LP64__)
#error "avfoundationcf.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <AVFoundationCF/AVFoundationCF.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "avfoundationcf.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/AVFoundationCF.framework/Versions/A/AVFoundationCF";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_AVCFAggregateAssetDownloadSessionCopyError", "_AVCFAggregateAssetDownloadSessionCopyLoadedTimeRangesForMediaSelection",
	"_AVCFAggregateAssetDownloadSessionCreateWithAsset", "_AVCFAggregateAssetDownloadSessionGetDownloadStatus",
	"_AVCFAggregateAssetDownloadSessionGetTypeID", "_AVCFAggregateAssetDownloadSessionLoadMetadata", "_AVCFAggregateAssetDownloadSessionPause",
	"_AVCFAggregateAssetDownloadSessionStart", "_AVCFAggregateAssetDownloadSessionStop", "_AVCFApplicationAuthorizationChallengeProviderFairPlay",
	"_AVCFApplicationAuthorizationChallengeProviderNone", "_AVCFAssetAssociatedSubtitlesTrackReferencesKey", "_AVCFAssetCacheCopyAllKeys",
	"_AVCFAssetCacheCopyDefaultCache", "_AVCFAssetCacheCopyMediaSelectionOptionsInMediaSelectionGroup", "_AVCFAssetCacheCopyURL",
	"_AVCFAssetCacheCreateWithAsset", "_AVCFAssetCacheCreateWithURL", "_AVCFAssetCacheGetCurrentSize", "_AVCFAssetCacheGetMaxEntrySize",
	"_AVCFAssetCacheGetMaxSize", "_AVCFAssetCacheGetSizeOfEntryForKey", "_AVCFAssetCacheGetTypeID", "_AVCFAssetCacheIsPlayableOffline",
	"_AVCFAssetCacheRemoveEntryForKey", "_AVCFAssetCacheSetMaxEntrySize", "_AVCFAssetCacheSetMaxSize", "_AVCFAssetCancelLoading",
	"_AVCFAssetConsolidateTrackFallbacksWithinMediaSelectionOptionsKey", "_AVCFAssetCopyAssetTrackWithTrackID", "_AVCFAssetCopyAssetTracks",
	"_AVCFAssetCopyAudioAlternatesTrackGroup", "_AVCFAssetCopyAvailableChapterLocales",
	"_AVCFAssetCopyAvailableMediaCharacteristicsWithMediaSelectionOptions", "_AVCFAssetCopyAvailableMetadataFormats",
	"_AVCFAssetCopyAvailableVideoDynamicRanges", "_AVCFAssetCopyChapterMetadataGroupsWithTitleLocale", "_AVCFAssetCopyCommonMetadata",
	"_AVCFAssetCopyCreationDate", "_AVCFAssetCopyLyrics", "_AVCFAssetCopyMetadataForFormat", "_AVCFAssetCopyPropertyListForProxy",
	"_AVCFAssetCopyResolvedURL", "_AVCFAssetCopySubtitleAlternatesTrackGroup", "_AVCFAssetCopyTrackGroups", "_AVCFAssetCopyTracksWithMediaCharacteristic",
	"_AVCFAssetCopyTracksWithMediaType", "_AVCFAssetCreatePropertyListForProxyWithOptions", "_AVCFAssetCreateProxyWithPropertyList",
	"_AVCFAssetCreateWithByteStreamAndOptions", "_AVCFAssetDownloadCompleteFailedNotification", "_AVCFAssetDownloadCompleteNotificationErrorKey",
	"_AVCFAssetDownloadCompleteSuccessNotification", "_AVCFAssetDownloadSessionAllowHighDynamicRangeKey",
	"_AVCFAssetDownloadSessionCurrentLoadedTimeRangesKey", "_AVCFAssetDownloadSessionDidResolveMediaSelectionNotification",
	"_AVCFAssetDownloadSessionDownloadFailedNotification", "_AVCFAssetDownloadSessionDownloadInterstitials",
	"_AVCFAssetDownloadSessionDownloadSucceededNotification", "_AVCFAssetDownloadSessionInterstitialMediaSelectionCriteria",
	"_AVCFAssetDownloadSessionLoadedTimeRangesChangedNotification", "_AVCFAssetDownloadSessionMaximumAudioSampleRateKey",
	"_AVCFAssetDownloadSessionMediaSelectionKey", "_AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelKey",
	"_AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelOnlyKey", "_AVCFAssetDownloadSessionMinimumRequiredMediaBitrateKey",
	"_AVCFAssetDownloadSessionMinimumRequiredPresentationSizeKey", "_AVCFAssetDownloadSessionNewlyLoadedTimeRangeKey",
	"_AVCFAssetDownloadSessionPrefersLosslessAudioKey", "_AVCFAssetDownloadSessionPrefersMostCompatibleRendition",
	"_AVCFAssetDownloadTaskMediaSelectionPrefersMultichannelForMostPreferredLanguageOnlyKey", "_AVCFAssetDownloadTaskMediaSelectionsForMultichannelKey",
	"_AVCFAssetDownloadTaskMinimumRequiredMediaBitrateForHEVCKey", "_AVCFAssetExportPresetAppleM4V1080pHD", "_AVCFAssetExportPresetAppleM4V720pHD",
	"_AVCFAssetExportPresetAppleM4VAppleTV", "_AVCFAssetExportPresetAppleM4VAppleTVHiRes", "_AVCFAssetExportPresetAppleM4ViPod",
	"_AVCFAssetExportPresetFastStart", "_AVCFAssetExportPresetICPL", "_AVCFAssetExportPresetICPLAux", "_AVCFAssetExportPresetICPLAuxHD",
	"_AVCFAssetExportPresetICPLHD", "_AVCFAssetExportPresetPassthrough", "_AVCFAssetExportPresetPhotoStream", "_AVCFAssetExportPresetPhotoStreamHD",
	"_AVCFAssetExportSessionCancelExport", "_AVCFAssetExportSessionCopyError", "_AVCFAssetExportSessionCopyMetadata",
	"_AVCFAssetExportSessionCopyMetadataItemFilter", "_AVCFAssetExportSessionCopyOutputFileType", "_AVCFAssetExportSessionCopyOutputURL",
	"_AVCFAssetExportSessionCopyPresetName", "_AVCFAssetExportSessionCopySupportedFileTypes", "_AVCFAssetExportSessionCreateWithAssetAndPreset",
	"_AVCFAssetExportSessionExportAsynchronouslyWithCompletionCallback", "_AVCFAssetExportSessionGetAudioMix", "_AVCFAssetExportSessionGetClassID",
	"_AVCFAssetExportSessionGetProgress", "_AVCFAssetExportSessionGetStatus", "_AVCFAssetExportSessionGetTimeRange", "_AVCFAssetExportSessionGetTypeID",
	"_AVCFAssetExportSessionGetVideoFrameRateConversionAlgorithm", "_AVCFAssetExportSessionSetAudioMix", "_AVCFAssetExportSessionSetMetadata",
	"_AVCFAssetExportSessionSetMetadataItemFilter", "_AVCFAssetExportSessionSetOutputFileType", "_AVCFAssetExportSessionSetOutputURL",
	"_AVCFAssetExportSessionSetTimeRange", "_AVCFAssetExportSessionSetUsesHardwareVideoEncoderIfAvailable",
	"_AVCFAssetExportSessionSetVideoFrameRateConversionAlgorithm", "_AVCFAssetExportSessionUsesHardwareVideoEncoderIfAvailable",
	"_AVCFAssetForcedOnlySubtitlesTrackReferencesKey", "_AVCFAssetGetDuration", "_AVCFAssetGetMaximumVideoResolution", "_AVCFAssetGetNaturalSize",
	"_AVCFAssetGetPreferredRate", "_AVCFAssetGetPreferredTransform", "_AVCFAssetGetSelectionGroupForMediaCharacteristic",
	"_AVCFAssetGetStatusOfValueForProperty", "_AVCFAssetGetTypeID", "_AVCFAssetHasCompressedMovieAtom", "_AVCFAssetHasProtectedContent",
	"_AVCFAssetImageGeneratorApertureModeCleanAperture", "_AVCFAssetImageGeneratorApertureModeEncodedPixels",
	"_AVCFAssetImageGeneratorApertureModeProductionAperture", "_AVCFAssetImageGeneratorAppliesPreferredTrackTransform",
	"_AVCFAssetImageGeneratorCancelAllCGImageGeneration", "_AVCFAssetImageGeneratorCopyCGImageAtTime", "_AVCFAssetImageGeneratorCreateWithAsset",
	"_AVCFAssetImageGeneratorGenerateCGImagesAsynchronouslyForTimes", "_AVCFAssetImageGeneratorGetApertureMode", "_AVCFAssetImageGeneratorGetMaximumSize",
	"_AVCFAssetImageGeneratorGetRequestedTimeToleranceAfter", "_AVCFAssetImageGeneratorGetRequestedTimeToleranceBefore",
	"_AVCFAssetImageGeneratorGetTypeID", "_AVCFAssetImageGeneratorSetApertureMode", "_AVCFAssetImageGeneratorSetAppliesPreferredTrackTransform",
	"_AVCFAssetImageGeneratorSetMaximumSize", "_AVCFAssetImageGeneratorSetRequestedTimeToleranceAfter",
	"_AVCFAssetImageGeneratorSetRequestedTimeToleranceBefore", "_AVCFAssetIsExportable", "_AVCFAssetIsPlayable", "_AVCFAssetIsProxy",
	"_AVCFAssetIsReadable", "_AVCFAssetLoadValuesAsynchronouslyForProperties", "_AVCFAssetPropertyAvailableChapterLocales",
	"_AVCFAssetPropertyAvailableMediaCharacteristicsWithMediaSelectionOptions", "_AVCFAssetPropertyAvailableMetadataFormats",
	"_AVCFAssetPropertyAvailableVideoDynamicRanges", "_AVCFAssetPropertyCommonMetadata", "_AVCFAssetPropertyDuration",
	"_AVCFAssetPropertyHasCompressedMovieAtom", "_AVCFAssetPropertyHasProtectedContent", "_AVCFAssetPropertyLyrics",
	"_AVCFAssetPropertyMaximumVideoResolution", "_AVCFAssetPropertyNaturalSize", "_AVCFAssetPropertyPlayable", "_AVCFAssetPropertyPreferredRate",
	"_AVCFAssetPropertyPreferredTransform", "_AVCFAssetPropertyResolvedURL", "_AVCFAssetPropertyTracks", "_AVCFAssetProvidesPreciseDurationAndTiming",
	"_AVCFAssetReaderAddOutput", "_AVCFAssetReaderAudioMixOutputCreateWithOutputSettings", "_AVCFAssetReaderCanAddOutput", "_AVCFAssetReaderCancelReading",
	"_AVCFAssetReaderCopyAsset", "_AVCFAssetReaderCopyError", "_AVCFAssetReaderCopyOutputs", "_AVCFAssetReaderCreateWithAsset",
	"_AVCFAssetReaderGetStatus", "_AVCFAssetReaderGetTimeRange", "_AVCFAssetReaderGetTypeID", "_AVCFAssetReaderOutputCopyMediaType",
	"_AVCFAssetReaderOutputCopyNextSampleBuffer", "_AVCFAssetReaderOutputCopyOutputSettings", "_AVCFAssetReaderOutputCopyTrack",
	"_AVCFAssetReaderOutputCopyTracks", "_AVCFAssetReaderOutputGetTypeID", "_AVCFAssetReaderSetTimeRange", "_AVCFAssetReaderStartReading",
	"_AVCFAssetReaderTrackOutputCreateWithOutputSettings", "_AVCFAssetReaderTrackOutput_ReferenceSampleExtraction",
	"_AVCFAssetResourceLoaderGetCallbackQueue", "_AVCFAssetResourceLoaderGetTypeID", "_AVCFAssetResourceLoaderSetCallbacks",
	"_AVCFAssetResourceLoadingRequestCopyRenewalDate", "_AVCFAssetResourceLoadingRequestCreateStreamingContentKeyRequestDataForApp",
	"_AVCFAssetResourceLoadingRequestFinishLoadingWithError", "_AVCFAssetResourceLoadingRequestFinishLoadingWithResponse",
	"_AVCFAssetResourceLoadingRequestGetTypeID", "_AVCFAssetResourceLoadingRequestGetURLRequest", "_AVCFAssetResourceLoadingRequestIsFinished",
	"_AVCFAssetResourceLoadingRequestSetRenewalDate", "_AVCFAssetShouldPrepareToOptimizeForExclusivePlayback", "_AVCFAssetTrackCopyAsset",
	"_AVCFAssetTrackCopyAvailableMetadataFormats", "_AVCFAssetTrackCopyCommonMetadata", "_AVCFAssetTrackCopyExtendedLanguageTag",
	"_AVCFAssetTrackCopyFormatDescriptions", "_AVCFAssetTrackCopyLanguageCode", "_AVCFAssetTrackCopyMetadataForFormat",
	"_AVCFAssetTrackGetEstimatedDataRate", "_AVCFAssetTrackGetMediaType", "_AVCFAssetTrackGetNaturalSize", "_AVCFAssetTrackGetNaturalTimeScale",
	"_AVCFAssetTrackGetNominalFrameRate", "_AVCFAssetTrackGetNonDroppableFrameRate", "_AVCFAssetTrackGetPreferredTransform",
	"_AVCFAssetTrackGetStatusOfValueForProperty", "_AVCFAssetTrackGetTimeRange", "_AVCFAssetTrackGetTotalSampleDataLength", "_AVCFAssetTrackGetTrackID",
	"_AVCFAssetTrackGetUneditedSampleCount", "_AVCFAssetTrackGroupCreateWithAssetAndTrackIDs", "_AVCFAssetTrackHasMediaCharacteristic",
	"_AVCFAssetTrackIsEnabled", "_AVCFAssetTrackIsExcludedFromAutoselectionInTrackGroup", "_AVCFAssetTrackIsFrameReorderingRequired",
	"_AVCFAssetTrackIsPlayable", "_AVCFAssetTrackIsSelfContained", "_AVCFAssetTrackLoadValuesAsynchronouslyForProperties", "_AVCFAssetTrackPropertyAsset",
	"_AVCFAssetTrackPropertyAssociatedSubtitleTrack", "_AVCFAssetTrackPropertyAvailableMetadataFormats", "_AVCFAssetTrackPropertyCommonMetadata",
	"_AVCFAssetTrackPropertyContainsMixedSubtitles", "_AVCFAssetTrackPropertyContainsOnlyForcedSubtitles", "_AVCFAssetTrackPropertyEnabled",
	"_AVCFAssetTrackPropertyEstimatedDataRate", "_AVCFAssetTrackPropertyExcludedFromAutoselectionInTrackGroup",
	"_AVCFAssetTrackPropertyExtendedLanguageTag", "_AVCFAssetTrackPropertyFallbackTrack", "_AVCFAssetTrackPropertyFormatDescriptions",
	"_AVCFAssetTrackPropertyFrameReorderingRequired", "_AVCFAssetTrackPropertyLanguageCode", "_AVCFAssetTrackPropertyLayer",
	"_AVCFAssetTrackPropertyLocale", "_AVCFAssetTrackPropertyMediaType", "_AVCFAssetTrackPropertyNaturalSize", "_AVCFAssetTrackPropertyNaturalTimeScale",
	"_AVCFAssetTrackPropertyNominalFrameRate", "_AVCFAssetTrackPropertyPairedForcedOnlySubtitlesTrack", "_AVCFAssetTrackPropertyPlayable",
	"_AVCFAssetTrackPropertyPreferredTransform", "_AVCFAssetTrackPropertyPreferredVolume", "_AVCFAssetTrackPropertySegments",
	"_AVCFAssetTrackPropertySelfContained", "_AVCFAssetTrackPropertyTimeRange", "_AVCFAssetTrackPropertyTotalSampleDataLength",
	"_AVCFAssetTrackPropertyTrackID", "_AVCFAssetTrackSetPreferredTransform", "_AVCFAudioMixCreateMutable", "_AVCFAudioMixEffectGetTypeID",
	"_AVCFAudioMixGetInputParameters", "_AVCFAudioMixGetTypeID", "_AVCFAudioMixInputParametersAddEffect", "_AVCFAudioMixInputParametersCopyEffects",
	"_AVCFAudioMixInputParametersCreateMutableForCrossFadeWithTrack", "_AVCFAudioMixInputParametersCreateMutableWithTrack",
	"_AVCFAudioMixInputParametersGetAudioTapProcessor", "_AVCFAudioMixInputParametersGetAudioTimePitchAlgorithm", "_AVCFAudioMixInputParametersGetTypeID",
	"_AVCFAudioMixInputParametersGetVolumeRamp", "_AVCFAudioMixInputParametersGetVolumeRampWithMode", "_AVCFAudioMixInputParametersRemoveAllEffects",
	"_AVCFAudioMixInputParametersRemoveEffect", "_AVCFAudioMixInputParametersSetAudioTapProcessor",
	"_AVCFAudioMixInputParametersSetAudioTimePitchAlgorithm", "_AVCFAudioMixInputParametersSetVolume", "_AVCFAudioMixInputParametersSetVolumeRamp",
	"_AVCFAudioMixInputParametersSetVolumeRampWithMode", "_AVCFAudioMixProcessingEffectCopyDSPGraphText", "_AVCFAudioMixProcessingEffectCopyIdentifier",
	"_AVCFAudioMixProcessingEffectCopyParametersScheduled", "_AVCFAudioMixProcessingEffectCopyProperties",
	"_AVCFAudioMixProcessingEffectCreateWithDSPGraphTextAndScheduledParameterEvents", "_AVCFAudioMixProcessingEffectGetTypeID",
	"_AVCFAudioMixProcessingEffectParameterCopyAsDictionary", "_AVCFAudioMixProcessingEffectParameterMakeFromDictionary",
	"_AVCFAudioMixProcessingEffectScheduledParameterEventCreate", "_AVCFAudioMixProcessingEffectScheduledParameterEventCreateWithCFParameters",
	"_AVCFAudioMixProcessingEffectScheduledParameterEventGetTypeID", "_AVCFAudioMixSetInputParameters", "_AVCFAudioTimePitchAlgorithmIsValid",
	"_AVCFAudioTimePitchAlgorithmSpectral", "_AVCFAudioTimePitchAlgorithmTimeDomain", "_AVCFAudioTimePitchAlgorithmVarispeed", "_AVCFChannelLayoutKey",
	"_AVCFCompositionCreateMutable", "_AVCFCompositionGetTypeID", "_AVCFContentKeyRequestHLSMethodKey", "_AVCFContentKeyRequestProtocolVersionsKey",
	"_AVCFContentKeyRequestRandomDeviceIdentifierSeedKey", "_AVCFContentKeyRequestRetryReason_ReceivedObsoleteContentKey",
	"_AVCFContentKeyRequestRetryReason_ReceivedResponseWithExpiredLease", "_AVCFContentKeyRequestRetryReason_TimedOut",
	"_AVCFContentKeyRequestShouldRandomizeDeviceIdentifierKey", "_AVCFContentKeyRequest_CanProvidePersistableKey", "_AVCFContentKeyRequest_CopyError",
	"_AVCFContentKeyRequest_CopyIdentifier", "_AVCFContentKeyRequest_CopyOptions", "_AVCFContentKeyRequest_CreatePersistableKey",
	"_AVCFContentKeyRequest_GetStatus", "_AVCFContentKeyRequest_GetTypeID", "_AVCFContentKeyRequest_MakeKeyRequestData",
	"_AVCFContentKeyRequest_ProcessKeyResponse", "_AVCFContentKeyRequest_ProcessKeyResponseError",
	"_AVCFContentKeyRequest_RequiresValidationDataInSecureTokenKey", "_AVCFContentKeyRequest_RespondByRequestingPersistableKeyRequest",
	"_AVCFContentKeyResponse_CreateWithFairPlayKeyResponseData", "_AVCFContentKeyResponse_GetTypeID",
	"_AVCFContentKeySessionServerPlaybackContextOption_ProtocolVersions", "_AVCFContentKeySessionServerPlaybackContextOption_ServerChallenge",
	"_AVCFContentKeySession_AddRecipient", "_AVCFContentKeySession_CopyRecipients", "_AVCFContentKeySession_CreateWithCallbacks",
	"_AVCFContentKeySession_Expire", "_AVCFContentKeySession_GetCallbackQueue", "_AVCFContentKeySession_GetTypeID",
	"_AVCFContentKeySession_InvalidateAllPersistableKeys", "_AVCFContentKeySession_InvalidatePersistableKey",
	"_AVCFContentKeySession_MakeSecureTokenForExpirationDate", "_AVCFContentKeySession_ProcessKeyRequest", "_AVCFContentKeySession_RemoveRecipient",
	"_AVCFContentKeySession_RenewExpiringResponseData", "_AVCFCoordinatedPlaybackParticipant_CopyPlaybackSuspensionReasons",
	"_AVCFCoordinatedPlaybackParticipant_CopyUUID", "_AVCFCoordinatedPlaybackParticipant_GetTypeID", "_AVCFCoordinatedPlaybackParticipant_IsReadyToPlay",
	"_AVCFCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime", "_AVCFCoordinatedPlaybackSuspensionReason_AudioSessionInterrupted",
	"_AVCFCoordinatedPlaybackSuspensionReason_CoordinatedPlaybackNotPossible", "_AVCFCoordinatedPlaybackSuspensionReason_PlayingInterstitial",
	"_AVCFCoordinatedPlaybackSuspensionReason_StallRecovery", "_AVCFCoordinatedPlaybackSuspensionReason_UserActionRequired",
	"_AVCFCoordinatedPlaybackSuspension_CopyBeginDate", "_AVCFCoordinatedPlaybackSuspension_CopyReason", "_AVCFCoordinatedPlaybackSuspension_End",
	"_AVCFCoordinatedPlaybackSuspension_EndProposingNewTime", "_AVCFCoordinatedPlaybackSuspension_GetFigSuspension",
	"_AVCFCoordinatedPlaybackSuspension_GetTypeID", "_AVCFCreateLocalizedError", "_AVCFCreateLocalizedErrorWithUnderlyingOSStatus",
	"_AVCFDateRangeMetadataGroupCopyClassifyingLabel", "_AVCFDateRangeMetadataGroupCopyEndDate", "_AVCFDateRangeMetadataGroupCopyItems",
	"_AVCFDateRangeMetadataGroupCopyStartDate", "_AVCFDateRangeMetadataGroupCopyUniqueID", "_AVCFDateRangeMetadataGroupGetTypeID",
	"_AVCFExternalProtectionMonitorExternalProtectionStateChangedNotification", "_AVCFExternalProtectionMonitorGetExternalProtectionState",
	"_AVCFExternalProtectionMonitorGetSharedMonitor", "_AVCFFileType3GPP", "_AVCFFileTypeAIFC", "_AVCFFileTypeAIFF", "_AVCFFileTypeAMR",
	"_AVCFFileTypeAppleM4A", "_AVCFFileTypeAppleM4V", "_AVCFFileTypeCoreAudioFormat", "_AVCFFileTypeHEIF", "_AVCFFileTypeJPEG", "_AVCFFileTypeMPEG4",
	"_AVCFFileTypeProfileMPEG4AppleHLS", "_AVCFFileTypeProfileMPEG4CMAFCompliant", "_AVCFFileTypeQuickTimeMovie", "_AVCFFileTypeWAVE", "_AVCFFormatIDKey",
	"_AVCFInitializeProtectedContentPlaybackSupportAudioKey", "_AVCFInitializeProtectedContentPlaybackSupportExternalProtectionKey",
	"_AVCFInitializeProtectedContentPlaybackSupportStorageURLKey", "_AVCFInitializeProtectedContentPlaybackSupportVideoKey",
	"_AVCFLayerVideoGravityResize", "_AVCFLayerVideoGravityResizeAspect", "_AVCFLayerVideoGravityResizeAspectFill", "_AVCFLinearPCMBitDepthKey",
	"_AVCFLinearPCMIsBigEndianKey", "_AVCFLinearPCMIsFloatKey", "_AVCFLinearPCMIsNonInterleavedKey", "_AVCFLoggingIdentifier_Create",
	"_AVCFLoggingIdentifier_CreateDerivedIdentifier", "_AVCFLoggingIdentifier_CreateForAsset", "_AVCFLoggingIdentifier_CreateForPlayer",
	"_AVCFLoggingIdentifier_GetTypeID", "_AVCFLoggingIdentifier_Get_Name", "_AVCFLoggingIdentifier_Get_cName", "_AVCFMediaCharacteristicAudible",
	"_AVCFMediaCharacteristicBinauralForHeadphones", "_AVCFMediaCharacteristicContainsOnlyForcedSubtitles",
	"_AVCFMediaCharacteristicDescribesMusicAndSoundForAccessibility", "_AVCFMediaCharacteristicDescribesVideoForAccessibility",
	"_AVCFMediaCharacteristicDubbedTranslation", "_AVCFMediaCharacteristicEasyToRead", "_AVCFMediaCharacteristicEnhancesSpeechIntelligibility",
	"_AVCFMediaCharacteristicFrameBased", "_AVCFMediaCharacteristicHasLanguageDisplayNameAsName",
	"_AVCFMediaCharacteristicIndicatesNonRectilinearProjection", "_AVCFMediaCharacteristicIsAudioDownmix", "_AVCFMediaCharacteristicIsAuxiliaryContent",
	"_AVCFMediaCharacteristicIsMainProgramContent", "_AVCFMediaCharacteristicIsOriginalContent", "_AVCFMediaCharacteristicLanguageTranslation",
	"_AVCFMediaCharacteristicLegible", "_AVCFMediaCharacteristicTranscribesSpokenDialogForAccessibility", "_AVCFMediaCharacteristicVisual",
	"_AVCFMediaCharacteristicVoiceOverTranslation", "_AVCFMediaComputeCopySettingsForPreset", "_AVCFMediaComputeOperationIdx_Invalid",
	"_AVCFMediaComputeRequest_Cancel", "_AVCFMediaComputeRequest_CopyAsset", "_AVCFMediaComputeRequest_CopySyncFrameAlignedTimeRanges",
	"_AVCFMediaComputeRequest_Create", "_AVCFMediaComputeRequest_CreateWithAsset", "_AVCFMediaComputeRequest_GetPriority",
	"_AVCFMediaComputeRequest_GetProgress", "_AVCFMediaComputeRequest_GetState", "_AVCFMediaComputeRequest_GetTypeID", "_AVCFMediaComputeRequest_Resume",
	"_AVCFMediaComputeRequest_SetPriority", "_AVCFMediaComputeRequest_Start", "_AVCFMediaComputeRequest_Suspend",
	"_AVCFMediaCompute_CreateDestinationByteStream", "_AVCFMediaCompute_CreateIFrameDestinationByteStream", "_AVCFMediaCompute_CreateSourceByteStream",
	"_AVCFMediaSelectionCopyOptionsFromArrayFilteredAndSortedAccordingToPreferredLanguages", "_AVCFMediaSelectionCopyOptionsFromArrayWithLocale",
	"_AVCFMediaSelectionCopyOptionsFromArrayWithMediaCharacteristics", "_AVCFMediaSelectionCopyOptionsFromArrayWithoutMediaCharacteristics",
	"_AVCFMediaSelectionCopyPlayableOptionsFromArray", "_AVCFMediaSelectionCopySelectedMediaOptionInMediaSelectionGroup",
	"_AVCFMediaSelectionCreateMutableCopy", "_AVCFMediaSelectionCriteriaCreateFigDictionary", "_AVCFMediaSelectionCriteriaCreateWithFigDictionary",
	"_AVCFMediaSelectionCriteriaGetFigMediaCharacteristicWithMediaCharacteristic", "_AVCFMediaSelectionGetTypeID",
	"_AVCFMediaSelectionGroupAllowsEmptySelection", "_AVCFMediaSelectionGroupCreateWithAssetAndDictionary", "_AVCFMediaSelectionGroupGetDefaultOption",
	"_AVCFMediaSelectionGroupGetOptionWithPropertyList", "_AVCFMediaSelectionGroupGetOptions", "_AVCFMediaSelectionGroupGetTypeID",
	"_AVCFMediaSelectionMediaSelectionCriteriaCanBeAppliedAutomatically", "_AVCFMediaSelectionOptionCopyAvailableMetadataFormats",
	"_AVCFMediaSelectionOptionCopyCommonMetadata", "_AVCFMediaSelectionOptionCopyDisplayNameWithLocale", "_AVCFMediaSelectionOptionCopyLocale",
	"_AVCFMediaSelectionOptionCopyMediaSubTypes", "_AVCFMediaSelectionOptionCopyMetadataForFormat", "_AVCFMediaSelectionOptionCopyPropertyList",
	"_AVCFMediaSelectionOptionGetAssociatedOptionInGroup", "_AVCFMediaSelectionOptionGetExtendedLanguageTag", "_AVCFMediaSelectionOptionGetFallbackIDs",
	"_AVCFMediaSelectionOptionGetMediaCharacteristics", "_AVCFMediaSelectionOptionGetMediaType", "_AVCFMediaSelectionOptionGetOptionID",
	"_AVCFMediaSelectionOptionGetTypeID", "_AVCFMediaSelectionOptionHasMediaCharacteristic", "_AVCFMediaSelectionOptionIsPlayable",
	"_AVCFMediaSelectionSelectMediaOptionInMediaSelectionGroup", "_AVCFMediaTypeAudio", "_AVCFMediaTypeClosedCaption", "_AVCFMediaTypeMetadata",
	"_AVCFMediaTypeMuxed", "_AVCFMediaTypeSubtitle", "_AVCFMediaTypeText", "_AVCFMediaTypeTimecode", "_AVCFMediaTypeTimedMetadata", "_AVCFMediaTypeVideo",
	"_AVCFMetadata3GPUserDataKeyAuthor", "_AVCFMetadata3GPUserDataKeyCopyright", "_AVCFMetadata3GPUserDataKeyDescription",
	"_AVCFMetadata3GPUserDataKeyGenre", "_AVCFMetadata3GPUserDataKeyLocation", "_AVCFMetadata3GPUserDataKeyPerformer",
	"_AVCFMetadata3GPUserDataKeyRecordingYear", "_AVCFMetadata3GPUserDataKeyThumbnail", "_AVCFMetadata3GPUserDataKeyTitle",
	"_AVCFMetadataCommonKeyAlbumName", "_AVCFMetadataCommonKeyArtist", "_AVCFMetadataCommonKeyArtwork", "_AVCFMetadataCommonKeyAuthor",
	"_AVCFMetadataCommonKeyContributor", "_AVCFMetadataCommonKeyCopyrights", "_AVCFMetadataCommonKeyCreationDate", "_AVCFMetadataCommonKeyCreator",
	"_AVCFMetadataCommonKeyDescription", "_AVCFMetadataCommonKeyFormat", "_AVCFMetadataCommonKeyIdentifier", "_AVCFMetadataCommonKeyLanguage",
	"_AVCFMetadataCommonKeyLastModifiedDate", "_AVCFMetadataCommonKeyLocation", "_AVCFMetadataCommonKeyMake", "_AVCFMetadataCommonKeyModel",
	"_AVCFMetadataCommonKeyPublisher", "_AVCFMetadataCommonKeyRelation", "_AVCFMetadataCommonKeySoftware", "_AVCFMetadataCommonKeySource",
	"_AVCFMetadataCommonKeySubject", "_AVCFMetadataCommonKeyTitle", "_AVCFMetadataCommonKeyType", "_AVCFMetadataExtraAttributeBaseURIKey",
	"_AVCFMetadataExtraAttributeDataTypeKey", "_AVCFMetadataExtraAttributeHREFKey", "_AVCFMetadataExtraAttributeValueURIKey",
	"_AVCFMetadataFormatHLSMetadata", "_AVCFMetadataFormatID3Metadata", "_AVCFMetadataFormatISOUserData", "_AVCFMetadataFormatQuickTimeMetadata",
	"_AVCFMetadataFormatQuickTimeUserData", "_AVCFMetadataFormatiTunesMetadata", "_AVCFMetadataID3MetadataKeyAlbumSortOrder",
	"_AVCFMetadataID3MetadataKeyAlbumTitle", "_AVCFMetadataID3MetadataKeyAttachedPicture", "_AVCFMetadataID3MetadataKeyAudioEncryption",
	"_AVCFMetadataID3MetadataKeyAudioSeekPointIndex", "_AVCFMetadataID3MetadataKeyBand", "_AVCFMetadataID3MetadataKeyBeatsPerMinute",
	"_AVCFMetadataID3MetadataKeyComments", "_AVCFMetadataID3MetadataKeyCommercialInformation", "_AVCFMetadataID3MetadataKeyCommerical",
	"_AVCFMetadataID3MetadataKeyComposer", "_AVCFMetadataID3MetadataKeyConductor", "_AVCFMetadataID3MetadataKeyContentGroupDescription",
	"_AVCFMetadataID3MetadataKeyContentType", "_AVCFMetadataID3MetadataKeyCopyright", "_AVCFMetadataID3MetadataKeyCopyrightInformation",
	"_AVCFMetadataID3MetadataKeyDate", "_AVCFMetadataID3MetadataKeyEncodedBy", "_AVCFMetadataID3MetadataKeyEncodedWith",
	"_AVCFMetadataID3MetadataKeyEncodingTime", "_AVCFMetadataID3MetadataKeyEncryption", "_AVCFMetadataID3MetadataKeyEqualization",
	"_AVCFMetadataID3MetadataKeyEqualization2", "_AVCFMetadataID3MetadataKeyEventTimingCodes", "_AVCFMetadataID3MetadataKeyFileOwner",
	"_AVCFMetadataID3MetadataKeyFileType", "_AVCFMetadataID3MetadataKeyGeneralEncapsulatedObject", "_AVCFMetadataID3MetadataKeyGroupIdentifier",
	"_AVCFMetadataID3MetadataKeyInitialKey", "_AVCFMetadataID3MetadataKeyInternationalStandardRecordingCode",
	"_AVCFMetadataID3MetadataKeyInternetRadioStationName", "_AVCFMetadataID3MetadataKeyInternetRadioStationOwner",
	"_AVCFMetadataID3MetadataKeyInvolvedPeopleList_v23", "_AVCFMetadataID3MetadataKeyInvolvedPeopleList_v24", "_AVCFMetadataID3MetadataKeyLanguage",
	"_AVCFMetadataID3MetadataKeyLeadPerformer", "_AVCFMetadataID3MetadataKeyLength", "_AVCFMetadataID3MetadataKeyLink",
	"_AVCFMetadataID3MetadataKeyLyricist", "_AVCFMetadataID3MetadataKeyMPEGLocationLookupTable", "_AVCFMetadataID3MetadataKeyMediaType",
	"_AVCFMetadataID3MetadataKeyModifiedBy", "_AVCFMetadataID3MetadataKeyMood", "_AVCFMetadataID3MetadataKeyMusicCDIdentifier",
	"_AVCFMetadataID3MetadataKeyMusicianCreditsList", "_AVCFMetadataID3MetadataKeyOfficialArtistWebpage",
	"_AVCFMetadataID3MetadataKeyOfficialAudioFileWebpage", "_AVCFMetadataID3MetadataKeyOfficialAudioSourceWebpage",
	"_AVCFMetadataID3MetadataKeyOfficialInternetRadioStationHomepage", "_AVCFMetadataID3MetadataKeyOfficialPublisherWebpage",
	"_AVCFMetadataID3MetadataKeyOriginalAlbumTitle", "_AVCFMetadataID3MetadataKeyOriginalArtist", "_AVCFMetadataID3MetadataKeyOriginalFilename",
	"_AVCFMetadataID3MetadataKeyOriginalLyricist", "_AVCFMetadataID3MetadataKeyOriginalReleaseTime", "_AVCFMetadataID3MetadataKeyOriginalReleaseYear",
	"_AVCFMetadataID3MetadataKeyOwnership", "_AVCFMetadataID3MetadataKeyPartOfASet", "_AVCFMetadataID3MetadataKeyPayment",
	"_AVCFMetadataID3MetadataKeyPerformerSortOrder", "_AVCFMetadataID3MetadataKeyPlayCounter", "_AVCFMetadataID3MetadataKeyPlaylistDelay",
	"_AVCFMetadataID3MetadataKeyPopularimeter", "_AVCFMetadataID3MetadataKeyPositionSynchronization", "_AVCFMetadataID3MetadataKeyPrivate",
	"_AVCFMetadataID3MetadataKeyProducedNotice", "_AVCFMetadataID3MetadataKeyPublisher", "_AVCFMetadataID3MetadataKeyRecommendedBufferSize",
	"_AVCFMetadataID3MetadataKeyRecordingDates", "_AVCFMetadataID3MetadataKeyRecordingTime", "_AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment",
	"_AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment2", "_AVCFMetadataID3MetadataKeyReleaseTime", "_AVCFMetadataID3MetadataKeyReverb",
	"_AVCFMetadataID3MetadataKeySeek", "_AVCFMetadataID3MetadataKeySetSubtitle", "_AVCFMetadataID3MetadataKeySignature", "_AVCFMetadataID3MetadataKeySize",
	"_AVCFMetadataID3MetadataKeySubTitle", "_AVCFMetadataID3MetadataKeySynchronizedLyric", "_AVCFMetadataID3MetadataKeySynchronizedTempoCodes",
	"_AVCFMetadataID3MetadataKeyTaggingTime", "_AVCFMetadataID3MetadataKeyTermsOfUse", "_AVCFMetadataID3MetadataKeyTime",
	"_AVCFMetadataID3MetadataKeyTitleDescription", "_AVCFMetadataID3MetadataKeyTitleSortOrder", "_AVCFMetadataID3MetadataKeyTrackNumber",
	"_AVCFMetadataID3MetadataKeyUniqueFileIdentifier", "_AVCFMetadataID3MetadataKeyUnsynchronizedLyric", "_AVCFMetadataID3MetadataKeyUserText",
	"_AVCFMetadataID3MetadataKeyUserURL", "_AVCFMetadataID3MetadataKeyYear", "_AVCFMetadataISOUserDataKeyCopyright",
	"_AVCFMetadataISOUserDataKeyTaggedCharacteristic", "_AVCFMetadataItemCancelLoading", "_AVCFMetadataItemCopyCommonKey", "_AVCFMetadataItemCopyDataType",
	"_AVCFMetadataItemCopyDataTypeNameSpace", "_AVCFMetadataItemCopyDataValue", "_AVCFMetadataItemCopyDateValue", "_AVCFMetadataItemCopyExtraAttributes",
	"_AVCFMetadataItemCopyItemsFilteredByMetadataItemFilter", "_AVCFMetadataItemCopyItemsWithKeyAndKeySpace", "_AVCFMetadataItemCopyItemsWithLocale",
	"_AVCFMetadataItemCopyKey", "_AVCFMetadataItemCopyKeySpace", "_AVCFMetadataItemCopyLocale", "_AVCFMetadataItemCopyNumberValue",
	"_AVCFMetadataItemCopyStringValue", "_AVCFMetadataItemCopyValue", "_AVCFMetadataItemCreateMutable", "_AVCFMetadataItemCreateMutableCopy",
	"_AVCFMetadataItemFilterCreateForSharing", "_AVCFMetadataItemFilterGetTypeID", "_AVCFMetadataItemGetDuration",
	"_AVCFMetadataItemGetStatusOfValueForProperty", "_AVCFMetadataItemGetTime", "_AVCFMetadataItemGetTypeID",
	"_AVCFMetadataItemLoadValuesAsynchronouslyForProperties", "_AVCFMetadataItemPropertyDataValue", "_AVCFMetadataItemPropertyDateValue",
	"_AVCFMetadataItemPropertyExtraAttributes", "_AVCFMetadataItemPropertyNumberValue", "_AVCFMetadataItemPropertyStringValue",
	"_AVCFMetadataItemPropertyValue", "_AVCFMetadataItemSetDuration", "_AVCFMetadataItemSetExtraAttributes", "_AVCFMetadataItemSetKey",
	"_AVCFMetadataItemSetKeySpace", "_AVCFMetadataItemSetLocale", "_AVCFMetadataItemSetTime", "_AVCFMetadataItemSetValue", "_AVCFMetadataKeySpaceCommon",
	"_AVCFMetadataKeySpaceID3", "_AVCFMetadataKeySpaceISOUserData", "_AVCFMetadataKeySpaceM3U8", "_AVCFMetadataKeySpaceQuickTimeMetadata",
	"_AVCFMetadataKeySpaceQuickTimeUserData", "_AVCFMetadataKeySpaceiTunes", "_AVCFMetadataM3U8MetadataKeyName", "_AVCFMetadataQuickTimeMetadataKeyAlbum",
	"_AVCFMetadataQuickTimeMetadataKeyArranger", "_AVCFMetadataQuickTimeMetadataKeyArtist", "_AVCFMetadataQuickTimeMetadataKeyArtwork",
	"_AVCFMetadataQuickTimeMetadataKeyAuthor", "_AVCFMetadataQuickTimeMetadataKeyCameraFrameReadoutTime",
	"_AVCFMetadataQuickTimeMetadataKeyCameraIdentifier", "_AVCFMetadataQuickTimeMetadataKeyComment", "_AVCFMetadataQuickTimeMetadataKeyComposer",
	"_AVCFMetadataQuickTimeMetadataKeyContentIdentifier", "_AVCFMetadataQuickTimeMetadataKeyCopyright", "_AVCFMetadataQuickTimeMetadataKeyCreationDate",
	"_AVCFMetadataQuickTimeMetadataKeyCredits", "_AVCFMetadataQuickTimeMetadataKeyDescription", "_AVCFMetadataQuickTimeMetadataKeyDirector",
	"_AVCFMetadataQuickTimeMetadataKeyDisplayName", "_AVCFMetadataQuickTimeMetadataKeyEncodedBy", "_AVCFMetadataQuickTimeMetadataKeyGenre",
	"_AVCFMetadataQuickTimeMetadataKeyInformation", "_AVCFMetadataQuickTimeMetadataKeyKeywords", "_AVCFMetadataQuickTimeMetadataKeyLocationISO6709",
	"_AVCFMetadataQuickTimeMetadataKeyMake", "_AVCFMetadataQuickTimeMetadataKeyModel", "_AVCFMetadataQuickTimeMetadataKeyOriginalArtist",
	"_AVCFMetadataQuickTimeMetadataKeyPerformer", "_AVCFMetadataQuickTimeMetadataKeyPhonogramRights", "_AVCFMetadataQuickTimeMetadataKeyProducer",
	"_AVCFMetadataQuickTimeMetadataKeyPublisher", "_AVCFMetadataQuickTimeMetadataKeySoftware", "_AVCFMetadataQuickTimeMetadataKeyYear",
	"_AVCFMetadataQuickTimeMetadataKeyiXML", "_AVCFMetadataQuickTimeUserDataKeyAlbum", "_AVCFMetadataQuickTimeUserDataKeyArranger",
	"_AVCFMetadataQuickTimeUserDataKeyArtist", "_AVCFMetadataQuickTimeUserDataKeyAuthor", "_AVCFMetadataQuickTimeUserDataKeyChapter",
	"_AVCFMetadataQuickTimeUserDataKeyClassicTrackName", "_AVCFMetadataQuickTimeUserDataKeyComment", "_AVCFMetadataQuickTimeUserDataKeyComposer",
	"_AVCFMetadataQuickTimeUserDataKeyCopyright", "_AVCFMetadataQuickTimeUserDataKeyCreationDate", "_AVCFMetadataQuickTimeUserDataKeyCredits",
	"_AVCFMetadataQuickTimeUserDataKeyDescription", "_AVCFMetadataQuickTimeUserDataKeyDirector", "_AVCFMetadataQuickTimeUserDataKeyDisclaimer",
	"_AVCFMetadataQuickTimeUserDataKeyEncodedBy", "_AVCFMetadataQuickTimeUserDataKeyFullName", "_AVCFMetadataQuickTimeUserDataKeyGenre",
	"_AVCFMetadataQuickTimeUserDataKeyHostComputer", "_AVCFMetadataQuickTimeUserDataKeyInformation", "_AVCFMetadataQuickTimeUserDataKeyKeywords",
	"_AVCFMetadataQuickTimeUserDataKeyLocationISO6709", "_AVCFMetadataQuickTimeUserDataKeyMake", "_AVCFMetadataQuickTimeUserDataKeyModel",
	"_AVCFMetadataQuickTimeUserDataKeyOriginalArtist", "_AVCFMetadataQuickTimeUserDataKeyOriginalFormat",
	"_AVCFMetadataQuickTimeUserDataKeyOriginalSource", "_AVCFMetadataQuickTimeUserDataKeyPerformers", "_AVCFMetadataQuickTimeUserDataKeyPhonogramRights",
	"_AVCFMetadataQuickTimeUserDataKeyProducer", "_AVCFMetadataQuickTimeUserDataKeyProduct", "_AVCFMetadataQuickTimeUserDataKeyPublisher",
	"_AVCFMetadataQuickTimeUserDataKeySoftware", "_AVCFMetadataQuickTimeUserDataKeySpecialPlaybackRequirements",
	"_AVCFMetadataQuickTimeUserDataKeyTaggedCharacteristic", "_AVCFMetadataQuickTimeUserDataKeyTrack", "_AVCFMetadataQuickTimeUserDataKeyTrackName",
	"_AVCFMetadataQuickTimeUserDataKeyURLLink", "_AVCFMetadataQuickTimeUserDataKeyWarning", "_AVCFMetadataQuickTimeUserDataKeyWriter",
	"_AVCFMetadataiTunesMetadataKeyAccountKind", "_AVCFMetadataiTunesMetadataKeyAcknowledgement", "_AVCFMetadataiTunesMetadataKeyAlbum",
	"_AVCFMetadataiTunesMetadataKeyAlbumArtist", "_AVCFMetadataiTunesMetadataKeyAppleID", "_AVCFMetadataiTunesMetadataKeyArranger",
	"_AVCFMetadataiTunesMetadataKeyArtDirector", "_AVCFMetadataiTunesMetadataKeyArtist", "_AVCFMetadataiTunesMetadataKeyArtistID",
	"_AVCFMetadataiTunesMetadataKeyAuthor", "_AVCFMetadataiTunesMetadataKeyBeatsPerMin", "_AVCFMetadataiTunesMetadataKeyComposer",
	"_AVCFMetadataiTunesMetadataKeyConductor", "_AVCFMetadataiTunesMetadataKeyContentRating", "_AVCFMetadataiTunesMetadataKeyCopyright",
	"_AVCFMetadataiTunesMetadataKeyCoverArt", "_AVCFMetadataiTunesMetadataKeyCredits", "_AVCFMetadataiTunesMetadataKeyDescription",
	"_AVCFMetadataiTunesMetadataKeyDirector", "_AVCFMetadataiTunesMetadataKeyDiscCompilation", "_AVCFMetadataiTunesMetadataKeyDiscNumber",
	"_AVCFMetadataiTunesMetadataKeyEQ", "_AVCFMetadataiTunesMetadataKeyEncodedBy", "_AVCFMetadataiTunesMetadataKeyEncodingTool",
	"_AVCFMetadataiTunesMetadataKeyExecProducer", "_AVCFMetadataiTunesMetadataKeyGenreID", "_AVCFMetadataiTunesMetadataKeyGrouping",
	"_AVCFMetadataiTunesMetadataKeyLinerNotes", "_AVCFMetadataiTunesMetadataKeyLyrics", "_AVCFMetadataiTunesMetadataKeyOnlineExtras",
	"_AVCFMetadataiTunesMetadataKeyOriginalArtist", "_AVCFMetadataiTunesMetadataKeyPerformer", "_AVCFMetadataiTunesMetadataKeyPhonogramRights",
	"_AVCFMetadataiTunesMetadataKeyPlaylistID", "_AVCFMetadataiTunesMetadataKeyPredefinedGenre", "_AVCFMetadataiTunesMetadataKeyProducer",
	"_AVCFMetadataiTunesMetadataKeyPublisher", "_AVCFMetadataiTunesMetadataKeyRecordCompany", "_AVCFMetadataiTunesMetadataKeyReleaseDate",
	"_AVCFMetadataiTunesMetadataKeySoloist", "_AVCFMetadataiTunesMetadataKeySongID", "_AVCFMetadataiTunesMetadataKeySongName",
	"_AVCFMetadataiTunesMetadataKeySoundEngineer", "_AVCFMetadataiTunesMetadataKeyThanks", "_AVCFMetadataiTunesMetadataKeyTrackNumber",
	"_AVCFMetadataiTunesMetadataKeyTrackSubTitle", "_AVCFMetadataiTunesMetadataKeyUserComment", "_AVCFMetadataiTunesMetadataKeyUserGenre",
	"_AVCFMutableCompositionInsertTimeRange", "_AVCFMutableCompositionScaleTimeRange", "_AVCFMutableMetadataItemGetTypeID", "_AVCFNumberOfChannelsKey",
	"_AVCFPlaybackCoordinationParticipantStateKeyCoordinatingStart", "_AVCFPlaybackCoordinationParticipantStateKeyCurrentItemIdentifier",
	"_AVCFPlaybackCoordinationParticipantStateKeyExpectedEndTime", "_AVCFPlaybackCoordinationParticipantStateKeyNextItemIdentifier",
	"_AVCFPlaybackCoordinationParticipantStateKeyProtocolVersion", "_AVCFPlaybackCoordinationParticipantStateKeyReadyToSetNonZeroRate",
	"_AVCFPlaybackCoordinationParticipantStateKeySuspensionReasons", "_AVCFPlaybackCoordinationParticipantStateKeyUUID",
	"_AVCFPlaybackCoordinationTransportControlStateKeyIsAuthoritative", "_AVCFPlaybackCoordinationTransportControlStateKeyItemIdentifier",
	"_AVCFPlaybackCoordinationTransportControlStateKeyItemTime", "_AVCFPlaybackCoordinationTransportControlStateKeyLamportTimestamp",
	"_AVCFPlaybackCoordinationTransportControlStateKeyNetworkTime", "_AVCFPlaybackCoordinationTransportControlStateKeyOriginatorUUID",
	"_AVCFPlaybackCoordinationTransportControlStateKeyPrerollRate", "_AVCFPlaybackCoordinationTransportControlStateKeyRate",
	"_AVCFPlaybackCoordinationTransportControlStateKeySeekPrecision", "_AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyCommand",
	"_AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyParticipantUUID", "_AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyRate",
	"_AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyTime", "_AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectNotification",
	"_AVCFPlaybackCoordinatorPlaybackObjectCommandSetRate", "_AVCFPlaybackCoordinatorPlaybackObjectCommandSetRateAndTime",
	"_AVCFPlaybackCoordinatorPlaybackObjectCommandSetTime", "_AVCFPlaybackCoordinator_CopyOtherPlaybackParticipants",
	"_AVCFPlaybackCoordinator_CopyPlaybackSuspensionReasons", "_AVCFPlaybackCoordinator_CopySuspensionReasonsThatTriggerWaiting",
	"_AVCFPlaybackCoordinator_CopyTrackedTransportControlState", "_AVCFPlaybackCoordinator_CreateSuspensionForReason",
	"_AVCFPlaybackCoordinator_ExpectedItemTime", "_AVCFPlaybackCoordinator_GetMedium_Callbacks",
	"_AVCFPlaybackCoordinator_GetParticipantLimitForWaitingOutSuspensions", "_AVCFPlaybackCoordinator_GetPauseSnapsToMediaTimeOfOriginator",
	"_AVCFPlaybackCoordinator_GetTypeID", "_AVCFPlaybackCoordinator_HandleNewParticipantStateDictionary",
	"_AVCFPlaybackCoordinator_HandleNewTransportControlState", "_AVCFPlaybackCoordinator_HandleRemovalOfParticipant",
	"_AVCFPlaybackCoordinator_HandleReplacementParticipantStateDictionaries", "_AVCFPlaybackCoordinator_OtherParticipantsDidChangeNotification",
	"_AVCFPlaybackCoordinator_SetMedium_Callbacks", "_AVCFPlaybackCoordinator_SetParticipantLimitForWaitingOutSuspensions",
	"_AVCFPlaybackCoordinator_SetPauseSnapsToMediaTimeOfOriginator", "_AVCFPlaybackCoordinator_SetSuspensionReasonsThatTriggerWaiting",
	"_AVCFPlaybackCoordinator_SuspensionReasonsDidChangeNotification", "_AVCFPlayerAddLayer", "_AVCFPlayerAllowsAirPlayVideoWhileExternalScreenIsActive",
	"_AVCFPlayerAppliesMediaSelectionCriteriaAutomatically", "_AVCFPlayerAppliesMediaSelectionCriteriaAutomaticallyKey",
	"_AVCFPlayerAudioSessionModeDefault", "_AVCFPlayerAudioSessionModeMoviePlayback", "_AVCFPlayerCanOverlapPlaybackBetweenPlayerItems",
	"_AVCFPlayerCanOverlapPlaybackConditionsDidChangeNotification", "_AVCFPlayerCopyAudioDeviceUID", "_AVCFPlayerCopyCurrentItem",
	"_AVCFPlayerCopyDisplaysUsedForPlayback", "_AVCFPlayerCopyMediaSelectionCriteriaForMediaCharacteristic", "_AVCFPlayerCopyMultichannelAudioStrategy",
	"_AVCFPlayerCopyPerformanceDictionary", "_AVCFPlayerCreateBoundaryTimeObserverForTimes", "_AVCFPlayerCreatePeriodicTimeObserverForInterval",
	"_AVCFPlayerCreateWithPlayerItemAndOptions", "_AVCFPlayerCreateWithURLAndOptions", "_AVCFPlayerCurrentItemDidChangeAdvancementAfterErrorReason",
	"_AVCFPlayerCurrentItemDidChangeAdvancementAtItemEndTimeReason", "_AVCFPlayerCurrentItemDidChangeAdvancementForOverlappedPlaybackReason",
	"_AVCFPlayerCurrentItemDidChangeEnqueueingReason", "_AVCFPlayerCurrentItemDidChangeReasonKey", "_AVCFPlayerCurrentItemDidChangeRemovalReason",
	"_AVCFPlayerCurrentItemDidChangeUnknownReason", "_AVCFPlayerCurrentPlayerItemChangedNotification", "_AVCFPlayerEligibleForHDRPlayback",
	"_AVCFPlayerEnableHardwareAcceleratedVideoDecoderKey", "_AVCFPlayerGetActionAtItemEnd", "_AVCFPlayerGetAirPlayLocalPlaybackVolume",
	"_AVCFPlayerGetAllowsLegibleFallbackForAllAudibleMediaSelections", "_AVCFPlayerGetAudioSessionPlaybackMode", "_AVCFPlayerGetCurrentTime",
	"_AVCFPlayerGetExternalPlaybackInterstitialSchedulingStrategy", "_AVCFPlayerGetExternalProtectionStatus", "_AVCFPlayerGetNotificationQueue",
	"_AVCFPlayerGetPreventDisplaySleepDuringVideoPlayback", "_AVCFPlayerGetRate", "_AVCFPlayerGetStatus",
	"_AVCFPlayerGetSupportsAdvanceTimeForOverlappedPlayback", "_AVCFPlayerGetTypeID", "_AVCFPlayerGetVolume",
	"_AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncNotification", "_AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged",
	"_AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey", "_AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged",
	"_AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged", "_AVCFPlayerInterstitialEventJoinCue", "_AVCFPlayerInterstitialEventLeaveCue",
	"_AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey",
	"_AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey",
	"_AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification",
	"_AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey", "_AVCFPlayerInterstitialEventMonitorCurrentEventDidChangeNotification",
	"_AVCFPlayerInterstitialEventMonitorEventsDidChangeNotification", "_AVCFPlayerInterstitialEventMonitor_Copy_CurrentEvent",
	"_AVCFPlayerInterstitialEventMonitor_Copy_Events", "_AVCFPlayerInterstitialEventMonitor_Copy_InterstitialPlayer",
	"_AVCFPlayerInterstitialEventMonitor_Copy_PrimaryPlayer", "_AVCFPlayerInterstitialEventMonitor_Create",
	"_AVCFPlayerInterstitialEventMonitor_GetTypeID", "_AVCFPlayerInterstitialEventNoCue", "_AVCFPlayerInterstitialEvent_Copy_AssetListResponse",
	"_AVCFPlayerInterstitialEvent_Copy_Cue", "_AVCFPlayerInterstitialEvent_Copy_Date", "_AVCFPlayerInterstitialEvent_Copy_PrimaryItem",
	"_AVCFPlayerInterstitialEvent_Copy_UserDefinedAttributes", "_AVCFPlayerInterstitialEvent_GetTypeID",
	"_AVCFPlayerInterstitialEvent_Get_AlignsResumptionWithPrimarySegmentBoundary",
	"_AVCFPlayerInterstitialEvent_Get_AlignsStartWithPrimarySegmentBoundary", "_AVCFPlayerInterstitialEvent_Get_ContentMayVary",
	"_AVCFPlayerInterstitialEvent_Get_PlayoutLimit", "_AVCFPlayerInterstitialEvent_Get_Restrictions", "_AVCFPlayerInterstitialEvent_Get_ResumptionOffset",
	"_AVCFPlayerInterstitialEvent_Get_SupplementsPrimaryContent", "_AVCFPlayerInterstitialEvent_Get_Time",
	"_AVCFPlayerInterstitialEvent_Get_TimelineOccupancy", "_AVCFPlayerInterstitialEvent_Get_WillPlayOnce", "_AVCFPlayerIsAirPlayLocalPlaybackEnabled",
	"_AVCFPlayerIsAirPlayVideoActiveDidChangeNotification", "_AVCFPlayerIsAirPlayVideoAllowed",
	"_AVCFPlayerIsAirPlayVideoAllowedWhileExternalScreenIsActive", "_AVCFPlayerIsClosedCaptionDisplayEnabled",
	"_AVCFPlayerIsExclusiveAudioDevicePassthroughActive", "_AVCFPlayerIsExternalPlaybackActive", "_AVCFPlayerIsMuted",
	"_AVCFPlayerIsMutedChangedNotification", "_AVCFPlayerItemAddOutput", "_AVCFPlayerItemAudibleDRMInfoGroupID",
	"_AVCFPlayerItemBecameCurrentNotification", "_AVCFPlayerItemCancelPendingSeeks", "_AVCFPlayerItemCopyCurrentDate",
	"_AVCFPlayerItemCopyCurrentStableVariantID", "_AVCFPlayerItemCopyFigPlaybackItem", "_AVCFPlayerItemCopyGaplessInfo",
	"_AVCFPlayerItemCopyLoadedTimeRanges", "_AVCFPlayerItemCopyLoudnessInfo", "_AVCFPlayerItemCopyMediaKind", "_AVCFPlayerItemCopyOutputs",
	"_AVCFPlayerItemCopySeekableTimeRanges", "_AVCFPlayerItemCopySpeedRamp", "_AVCFPlayerItemCopyTemplatePlayerItem", "_AVCFPlayerItemCopyTimedMetadata",
	"_AVCFPlayerItemCopyTracks", "_AVCFPlayerItemCreateWithAsset", "_AVCFPlayerItemCreateWithURL", "_AVCFPlayerItemDidPlayToEndTimeNotification",
	"_AVCFPlayerItemDurationChangedNotification", "_AVCFPlayerItemDurationParameter", "_AVCFPlayerItemDurationProperty",
	"_AVCFPlayerItemExternalProtectionRequiredForPlaybackChanged", "_AVCFPlayerItemFailedToBecomeReadyForInspectionErrorKey",
	"_AVCFPlayerItemFailedToBecomeReadyForInspectionNotification", "_AVCFPlayerItemFailedToBecomeReadyForPlaybackErrorKey",
	"_AVCFPlayerItemFailedToBecomeReadyForPlaybackNotification", "_AVCFPlayerItemFailedToPlayToEndTimeErrorKey",
	"_AVCFPlayerItemFailedToPlayToEndTimeNotification", "_AVCFPlayerItemGaplessInfoDurationInFramesKey",
	"_AVCFPlayerItemGaplessInfoEncodingDelayInFramesKey", "_AVCFPlayerItemGaplessInfoEncodingDrainInFramesKey",
	"_AVCFPlayerItemGaplessInfoHeuristicInfoKey", "_AVCFPlayerItemGaplessInfoLastPacketsResyncKey", "_AVCFPlayerItemGetAdvanceTimeForOverlappedPlayback",
	"_AVCFPlayerItemGetAllowedAudioSpatializationFormats", "_AVCFPlayerItemGetAsset", "_AVCFPlayerItemGetAudioMix", "_AVCFPlayerItemGetAudioTapProcessor",
	"_AVCFPlayerItemGetAutomaticallyHandlesInterstitialEvents", "_AVCFPlayerItemGetCurrentTime", "_AVCFPlayerItemGetDuration",
	"_AVCFPlayerItemGetForwardPlaybackEndTime", "_AVCFPlayerItemGetMaximumTimePlayedToSinceLastSeek", "_AVCFPlayerItemGetPreferredMaximumAudioSampleRate",
	"_AVCFPlayerItemGetPresentationSize", "_AVCFPlayerItemGetRequiredExternalProtectionMethod", "_AVCFPlayerItemGetResolutionCap",
	"_AVCFPlayerItemGetReversePlaybackEndTime", "_AVCFPlayerItemGetSelectedMediaOptionInMediaSelectionGroup",
	"_AVCFPlayerItemGetSelectedTrackIDInTrackGroup", "_AVCFPlayerItemGetSpeedRampAdjustabilityMargin", "_AVCFPlayerItemGetStatus",
	"_AVCFPlayerItemGetTypeID", "_AVCFPlayerItemGetVariantIndex", "_AVCFPlayerItemGetVariantPreferences",
	"_AVCFPlayerItemIntegratedTimelineInspection_Copy_CurrentDate", "_AVCFPlayerItemIntegratedTimelineInspection_Get_CurrentTime",
	"_AVCFPlayerItemIntegratedTimelineSnapshot_Copy_CurrentSegment", "_AVCFPlayerItemIntegratedTimelineSnapshot_Copy_Segments",
	"_AVCFPlayerItemIntegratedTimelineSnapshot_Get_Duration", "_AVCFPlayerItemIntegratedTimelineSnapshot_Get_TypeID",
	"_AVCFPlayerItemIntegratedTimelineSnapshot_MapTimeToSegmentAtSegmentOffset", "_AVCFPlayerItemIntegratedTimelineSnapshot_TypeCast",
	"_AVCFPlayerItemIntegratedTimeline_Copy_CurrentSnapshot", "_AVCFPlayerItemIntegratedTimeline_Get_TypeID",
	"_AVCFPlayerItemIntegratedTimeline_SeekToDate", "_AVCFPlayerItemIntegratedTimeline_SeekToTime", "_AVCFPlayerItemIntegratedTimeline_TypeCast",
	"_AVCFPlayerItemIsApplicationAuthorizedForPlayback", "_AVCFPlayerItemIsAudioDynamicRangeCompressionEnabled",
	"_AVCFPlayerItemIsAuthorizationRequiredForPlayback", "_AVCFPlayerItemIsContentAuthorizedForPlayback",
	"_AVCFPlayerItemIsNonForcedSubtitleDisplayEnabled", "_AVCFPlayerItemIsPlaybackBufferEmpty", "_AVCFPlayerItemIsPlaybackBufferEmptyChangedNotification",
	"_AVCFPlayerItemIsPlaybackBufferFull", "_AVCFPlayerItemIsPlaybackBufferFullChangedNotification", "_AVCFPlayerItemIsPlaybackLikelyToKeepUp",
	"_AVCFPlayerItemIsPlaybackLikelyToKeepUpChangedNotification", "_AVCFPlayerItemIsRenderingSpatialAudio",
	"_AVCFPlayerItemLegibleOutputCopyTextStylingResolution", "_AVCFPlayerItemLegibleOutputCreateWithMediaSubtypesForNativeRepresentation",
	"_AVCFPlayerItemLegibleOutputGetAdvanceIntervalForCallbackInvocation", "_AVCFPlayerItemLegibleOutputGetTypeID",
	"_AVCFPlayerItemLegibleOutputSetAdvanceIntervalForCallbackInvocation", "_AVCFPlayerItemLegibleOutputSetCallbacks",
	"_AVCFPlayerItemLegibleOutputSetTextStylingResolution", "_AVCFPlayerItemLegibleOutputTextStylingResolutionDefault",
	"_AVCFPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly", "_AVCFPlayerItemLoadedTimeRangesChangedNotification",
	"_AVCFPlayerItemMakeReadyForInspection", "_AVCFPlayerItemMediaSelectionDidChangeNotification", "_AVCFPlayerItemMetadataCollectorAttachToPlayerItem",
	"_AVCFPlayerItemMetadataCollectorCreateWithClassifyingLabelsAndCallbacks", "_AVCFPlayerItemMetadataCollectorDetachFromPlayerItem",
	"_AVCFPlayerItemMetadataCollectorGetTypeID", "_AVCFPlayerItemOutputGetSuppressPlayerRendering", "_AVCFPlayerItemOutputItemTimeForHostTime",
	"_AVCFPlayerItemOutputItemTimeForHostUpTime", "_AVCFPlayerItemOutputSetSuppressPlayerRendering",
	"_AVCFPlayerItemOverlappedPlaybackDidCompleteNotification", "_AVCFPlayerItemOverlappedPlaybackWillBeginNotification",
	"_AVCFPlayerItemPlayerAppliesAutomaticMediaSelectionToGroup", "_AVCFPlayerItemPlayerAttachedNotification",
	"_AVCFPlayerItemPrefersOfflinePlayableVariants", "_AVCFPlayerItemPresentationSizeChangedNotification", "_AVCFPlayerItemPresentationSizeParameter",
	"_AVCFPlayerItemPresentationSizeProperty", "_AVCFPlayerItemRemoveOutput", "_AVCFPlayerItemRestrictsAutomaticMediaSelectionToAvailableOfflineOptions",
	"_AVCFPlayerItemSeekDidCancelNotification", "_AVCFPlayerItemSeekDidCompleteNotification", "_AVCFPlayerItemSeekToDateWithCompletionCallback",
	"_AVCFPlayerItemSeekToTime", "_AVCFPlayerItemSeekToTimeWithCompletionCallback", "_AVCFPlayerItemSeekToTimeWithTolerance",
	"_AVCFPlayerItemSeekToTimeWithToleranceAndCompletionCallback", "_AVCFPlayerItemSeekableTimeRangesChangedNotification",
	"_AVCFPlayerItemSegment_Copy_InterstitialEvent", "_AVCFPlayerItemSegment_Copy_LoadedTimeRanges", "_AVCFPlayerItemSegment_Copy_StartDate",
	"_AVCFPlayerItemSegment_Get_TimeMapping", "_AVCFPlayerItemSegment_Get_Type", "_AVCFPlayerItemSegment_Get_TypeID",
	"_AVCFPlayerItemSelectMediaOptionAutomaticallyInMediaSelectionGroup", "_AVCFPlayerItemSelectMediaOptionInMediaSelectionGroup",
	"_AVCFPlayerItemSelectTrackWithIDInTrackGroup", "_AVCFPlayerItemSetAdvanceTimeForOverlappedPlayback",
	"_AVCFPlayerItemSetAllowedAudioSpatializationFormats", "_AVCFPlayerItemSetAudioDynamicRangeCompressionEnabled", "_AVCFPlayerItemSetAudioMix",
	"_AVCFPlayerItemSetAudioTapProcessor", "_AVCFPlayerItemSetAutomaticallyHandlesInterstitialEvents", "_AVCFPlayerItemSetForwardPlaybackEndTime",
	"_AVCFPlayerItemSetGaplessInfo", "_AVCFPlayerItemSetLoudnessInfo", "_AVCFPlayerItemSetMediaKind", "_AVCFPlayerItemSetNonForcedSubtitleDisplayEnabled",
	"_AVCFPlayerItemSetPreferredMaximumAudioSampleRate", "_AVCFPlayerItemSetPrefersOfflinePlayableVariants", "_AVCFPlayerItemSetResolutionCap",
	"_AVCFPlayerItemSetRestrictsAutomaticMediaSelectionToAvailableOfflineOptions", "_AVCFPlayerItemSetReversePlaybackEndTime",
	"_AVCFPlayerItemSetServiceIdentifier", "_AVCFPlayerItemSetShouldOptimizeForExclusivePlayback", "_AVCFPlayerItemSetSpeedRamp",
	"_AVCFPlayerItemSetVariantIndex", "_AVCFPlayerItemSetVariantPreferences", "_AVCFPlayerItemShouldOptimizeForExclusivePlayback",
	"_AVCFPlayerItemSpatialAudioRenderingDidChangeNotification", "_AVCFPlayerItemStartedPlaybackNotification", "_AVCFPlayerItemStatusChangedNotification",
	"_AVCFPlayerItemStatusParameter", "_AVCFPlayerItemStepByCount", "_AVCFPlayerItemStoppedBeingCurrentNotification",
	"_AVCFPlayerItemTimeJumpedNotification", "_AVCFPlayerItemTimeJumpedOriginatingParticipantKey", "_AVCFPlayerItemTimedMetadataChangedNotification",
	"_AVCFPlayerItemTrackCopyAssetTrack", "_AVCFPlayerItemTrackCopyFallbackTrack", "_AVCFPlayerItemTrackCopyLoudnessInfo",
	"_AVCFPlayerItemTrackEmploysExclusiveAudioDevicePassthrough", "_AVCFPlayerItemTrackGetTypeID", "_AVCFPlayerItemTrackIsEnabled",
	"_AVCFPlayerItemTrackSetEnabled", "_AVCFPlayerItemTrackSetLoudnessInfo", "_AVCFPlayerItemTracksChangedNotification", "_AVCFPlayerItemTracksParameter",
	"_AVCFPlayerItemTracksProperty", "_AVCFPlayerItemWasRemovedFromPlayQueueNotification", "_AVCFPlayerItem_Copy_IntegratedTimeline",
	"_AVCFPlayerLayerCopyCALayer", "_AVCFPlayerLayerCopyHDRPreference", "_AVCFPlayerLayerCopyPlayer", "_AVCFPlayerLayerCreateWithAVCFPlayer",
	"_AVCFPlayerLayerGetClosedCaptionLayer", "_AVCFPlayerLayerGetTypeID", "_AVCFPlayerLayerIsReadyForDisplay",
	"_AVCFPlayerLayerIsReadyForDisplayChangedNotification", "_AVCFPlayerLayerIsReadyForDisplayStatus", "_AVCFPlayerLayerSetFrame",
	"_AVCFPlayerLayerSetHDRPreference", "_AVCFPlayerLayerSetPlayer", "_AVCFPlayerMediaSelectionCriteriaKey",
	"_AVCFPlayerMediaSelectionCriteriaPreferredCharacteristicsKey", "_AVCFPlayerMediaSelectionCriteriaPreferredLanguagesKey",
	"_AVCFPlayerMediaSelectionCriteriaPremiumCharacteristicsKey", "_AVCFPlayerMediaSelectionCriteriaPrincipalCharacteristicsKey",
	"_AVCFPlayerMultichannelAudioStrategy_MatchMultichannelTrackPreferenceToAudioDevice",
	"_AVCFPlayerMultichannelAudioStrategy_PreferAC3ViaExclusivePassthrough", "_AVCFPlayerMultichannelAudioStrategy_PreferExclusivePassthrough",
	"_AVCFPlayerMultichannelAudioStrategy_PreferStereo", "_AVCFPlayerObserverGetTypeID", "_AVCFPlayerOptionKey_LoggingIdentifier",
	"_AVCFPlayerOptionKey_SupportsAdvanceTimeForOverlappedPlayback", "_AVCFPlayerOptionKey_SupportsSpeedRamps", "_AVCFPlayerPause", "_AVCFPlayerPlay",
	"_AVCFPlayerPlaybackCoordinator_CopyPlaybackCoordinator", "_AVCFPlayerPlaybackCoordinator_CopyPlayer", "_AVCFPlayerPlaybackCoordinator_GetCallbacks",
	"_AVCFPlayerPlaybackCoordinator_GetTypeID", "_AVCFPlayerPlaybackCoordinator_SetCallbacks", "_AVCFPlayerPlaybackWasInterruptedNotification",
	"_AVCFPlayerRateChangedNotification", "_AVCFPlayerRateDidChangeOriginatingParticipantKey", "_AVCFPlayerRemoveLayer", "_AVCFPlayerRemoveObserver",
	"_AVCFPlayerReplaceCurrentItem", "_AVCFPlayerSeekToTime", "_AVCFPlayerSeekToTimeWithCompletionCallback", "_AVCFPlayerSeekToTimeWithTolerance",
	"_AVCFPlayerSeekToTimeWithToleranceAndCompletionCallback", "_AVCFPlayerSetActionAtItemEnd", "_AVCFPlayerSetAirPlayLocalPlaybackEnabled",
	"_AVCFPlayerSetAirPlayLocalPlaybackVolume", "_AVCFPlayerSetAllowsAirPlayVideo", "_AVCFPlayerSetAllowsLegibleFallbackForAllAudibleMediaSelections",
	"_AVCFPlayerSetAppliesMediaSelectionCriteriaAutomatically", "_AVCFPlayerSetAudioDeviceUID", "_AVCFPlayerSetAudioSessionPlaybackMode",
	"_AVCFPlayerSetClientEnforcedExternalProtectionMethod", "_AVCFPlayerSetClosedCaptionDisplayEnabled", "_AVCFPlayerSetDisplaysUsedForPlayback",
	"_AVCFPlayerSetExternalPlaybackInterstitialSchedulingStrategy", "_AVCFPlayerSetExternalPlaybackRoutingContext",
	"_AVCFPlayerSetLegibleFallbackMediaSelectionCriteria", "_AVCFPlayerSetMediaSelectionCriteriaForMediaCharacteristic",
	"_AVCFPlayerSetMultichannelAudioStrategy", "_AVCFPlayerSetMuted",
	"_AVCFPlayerSetPremiumCharacteristicsOverrideForDefaultMediaSelectionCriteriaForCharacteristic",
	"_AVCFPlayerSetPreventDisplaySleepDuringVideoPlayback", "_AVCFPlayerSetRate", "_AVCFPlayerSetVolume", "_AVCFPlayerStatusChangedNotification",
	"_AVCFPlayerSupportsSpeedRamps", "_AVCFPlayerVolumeChangedNotification", "_AVCFPlayer_FigPlayerProperty_Rate",
	"_AVCFPropertyListForProxyCreationOption_ReduceMetadataForPhotoLibrary", "_AVCFProtectedContentProviderCommon",
	"_AVCFProtectedContentProviderFairPlay", "_AVCFQueuePlayerAdvanceToNextItem", "_AVCFQueuePlayerCanInsertItem", "_AVCFQueuePlayerCopyCurrentItems",
	"_AVCFQueuePlayerCreateWithPlayerItemsAndOptions", "_AVCFQueuePlayerGetTypeID", "_AVCFQueuePlayerInsertItem", "_AVCFQueuePlayerRemoveAllItems",
	"_AVCFQueuePlayerRemoveItem", "_AVCFRewriteMetadata", "_AVCFSampleRateKey", "_AVCFScheduledAudioParametersCopyAudioVolumeCurve",
	"_AVCFScheduledAudioParametersCreateMutable", "_AVCFScheduledAudioParametersGetTypeID", "_AVCFScheduledAudioParametersGetVolumeRamp",
	"_AVCFScheduledAudioParametersGetVolumeRampWithMode", "_AVCFScheduledAudioParametersSetVolume", "_AVCFScheduledAudioParametersSetVolumeRamp",
	"_AVCFScheduledAudioParametersSetVolumeRampWithMode", "_AVCFStreamDataParserGetStatusCopyError", "_AVCFStreamDataParser_AppendStreamData",
	"_AVCFStreamDataParser_CopyAsset", "_AVCFStreamDataParser_CreateWithCallbacks", "_AVCFStreamDataParser_GetShouldProvideMediaDataForTrackID",
	"_AVCFStreamDataParser_GetTypeID", "_AVCFStreamDataParser_ProvidePendingMediaData", "_AVCFStreamDataParser_SetShouldProvideMediaDataForTrackID",
	"_AVCFStreamingKeyDeliveryContentKeyType", "_AVCFStreamingKeyDeliveryPersistentContentKeyType", "_AVCFSubtitleLayerCopyCALayer",
	"_AVCFSubtitleLayerCopyPlayer", "_AVCFSubtitleLayerCreateWithAVCFPlayer", "_AVCFSubtitleLayerGetTypeID", "_AVCFSubtitleLayerSetPlayer",
	"_AVCFTimedMetadataGroupCopyItems", "_AVCFTimedMetadataGroupGetTimeRange", "_AVCFTimedMetadataGroupGetTypeID", "_AVCFTrackGroupCopyTrackIDs",
	"_AVCFTrackGroupGetTypeID", "_AVCFURLAssetAlternativeConfigurationContentProviderKey", "_AVCFURLAssetAlternativeConfigurationMediaIdentifierKey",
	"_AVCFURLAssetAlternativeConfigurationOptionsKey", "_AVCFURLAssetAlternativeConfigurationServiceIdentifierKey",
	"_AVCFURLAssetAlternativeConfigurationServiceInformationKey", "_AVCFURLAssetAlternativeConfigurationServiceInformationSessionIDKey",
	"_AVCFURLAssetAlternativeConfigurationStorefrontIDKey", "_AVCFURLAssetAlternativeConfigurationiTunesServiceMonitoringKey", "_AVCFURLAssetCacheKey",
	"_AVCFURLAssetCopyAllMediaSelections", "_AVCFURLAssetCopyAssetCache", "_AVCFURLAssetCopyAudiovisualMIMETypes", "_AVCFURLAssetCopyCreationOptions",
	"_AVCFURLAssetCopyPreferredMediaSelection", "_AVCFURLAssetCopyURL", "_AVCFURLAssetCreateWithURLAndOptions", "_AVCFURLAssetDownloadDestinationURLKey",
	"_AVCFURLAssetGetResourceLoader", "_AVCFURLAssetHeaderFieldsKey", "_AVCFURLAssetInheritURIQueryComponentFromReferencingURIKey",
	"_AVCFURLAssetInitialPreloadedPlaylistKey", "_AVCFURLAssetIsPlayableExtendedMIMEType", "_AVCFURLAssetOptionKey_LoggingIdentifier",
	"_AVCFURLAssetPlayabilityValidationPropertyListKey", "_AVCFURLAssetPreferPreciseDurationAndTimingKey", "_AVCFURLAssetPrimarySessionIdentifierKey",
	"_AVCFURLAssetProtectedContentSupportStorageURLKey", "_AVCFURLAssetPurchaseBundleKey", "_AVCFURLAssetReferenceRestrictionsKey",
	"_AVCFURLAssetResolvedURLKey", "_AVCFURLAssetShouldMatchDataInCacheByURLPathComponentOnlyKey",
	"_AVCFURLAssetShouldMatchDataInCacheByURLWithoutQueryComponentKey", "_AVCFURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey",
	"_AVCFURLAssetiTunesStoreContentAlternateContentInfoAssetURLStringKey", "_AVCFURLAssetiTunesStoreContentAlternateContentInfoKey",
	"_AVCFURLAssetiTunesStoreContentDSIDKey", "_AVCFURLAssetiTunesStoreContentDownloadParametersKey",
	"_AVCFURLAssetiTunesStoreContentHLSAssetURLStringKey", "_AVCFURLAssetiTunesStoreContentIDKey", "_AVCFURLAssetiTunesStoreContentInfoKey",
	"_AVCFURLAssetiTunesStoreContentPurchasedMediaKindKey", "_AVCFURLAssetiTunesStoreContentRentalIDKey", "_AVCFURLAssetiTunesStoreContentTypeKey",
	"_AVCFURLAssetiTunesStoreContentUserAgentKey", "_AVCFVideoFrameRateConversionAlgorithmFast", "_AVCFVideoFrameRateConversionAlgorithmPrecise",
	"_AVCInstallLocalizationEngine", "_AVFoundationCFBundleIdentifier", "_AVFoundationCFErrorDomain", "_OBJC_CLASS_$_AVCFInternalPlayerLayer",
	"_OBJC_CLASS_$_AVCFInternalSubtitleLayer", "_OBJC_CLASS_$_AVCInternalHUDLayer", "_OBJC_METACLASS_$_AVCFInternalPlayerLayer",
	"_OBJC_METACLASS_$_AVCFInternalSubtitleLayer", "_OBJC_METACLASS_$_AVCInternalHUDLayer",
	"__AVCFInitializeRetainedProtectedContentPlaybackSupportSessionAsynchronouslyForProviderWithOptions",
	"__AVCFPlayerItemCopyApplicationAuthorizationChallenge", "__AVCFPlayerItemCopyApplicationAuthorizationChallengeProvider",
	"__AVCFPlayerItemCopyRentalExpirationDate", "__AVCFPlayerItemCopyRentalPlaybackExpirationDate", "__AVCFPlayerItemCopyRentalPlaybackStartedDate",
	"__AVCFPlayerItemCopyRentalStartDate", "__AVCFPlayerItemIsExternalProtectionRequiredForPlayback", "__AVCFPlayerItemIsRental",
	"__AVCFPlayerItemIsRentalPlaybackStarted", "__AVCFPlayerItemSetApplicationAuthorizationChallengeResponse",
	"__AVCFUninitializeProtectedContentPlaybackSupportSession", "_coordinatedPlaybackSuspension_GetFigSuspension", "_event_Copy_InternalTemplateItems",
	"_gWaitTimeForFrameColorConvertSecs", "_gnMaxSlicesForColorConvert", "_gnMinSliceHeightForColorConvert", "_kAIGRequestKey_RequestID",
	"_kAVCFAssetExportSessionDesc", "_kAVCFAssetProxyVersionNumber", "_kAVCFMediaComputeOperationType_Repackage",
	"_kAVCFMediaComputeOperationType_Transcode", "_kAVCFMediaComputeOperation_Preset_DTP_1280", "_kAVCFMediaComputeOperation_Preset_DTP_1920",
	"_kAVCFMediaComputeOperation_Preset_DTP_3840", "_kAVCFMediaComputeOperation_Preset_DTP_480", "_kAVCFMediaComputeOperation_Preset_DTP_640",
	"_kAVCFMediaComputeOperation_Preset_DTP_960", "_kAVCFMediaComputeOperation_Preset_HEIF_Medium", "_kAVCFMediaComputeOperation_Preset_ICPLAux",
	"_kAVCFMediaComputeOperation_Preset_ICPLAuxHD", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_1080",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_1080WithHDR", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_126",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_126WithHDR", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiView",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiViewWithHDR", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_1440_1440_MultiView",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_1440p", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiView",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiViewWithHDR", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1920_MultiView",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_2160", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_2160WithHDR",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_480", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_480WithHDR",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_480p", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_720",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_720WithHDR", "_kAVCFMediaComputeOperation_Preset_IFrameTrack_960_960_MultiView",
	"_kAVCFMediaComputeOperation_Preset_IFrameTrack_960p", "_kAVCFMediaComputeOperation_Preset_JPEG_Medium", "_kAVCFMediaComputeOperation_Preset_Original",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1280_720", "_kAVCFMediaComputeOperation_Preset_fMP4_1280_720WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120", "_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60", "_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiView", "_kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiViewWithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1440_1440", "_kAVCFMediaComputeOperation_Preset_fMP4_1440_1440_MultiView",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080", "_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120", "_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60", "_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiView", "_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHigh",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHighWithHDR", "_kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewWithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_1920_1920_MultiView", "_kAVCFMediaComputeOperation_Preset_fMP4_3840_2160",
	"_kAVCFMediaComputeOperation_Preset_fMP4_3840_2160WithHDR", "_kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60",
	"_kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60WithHDR", "_kAVCFMediaComputeOperation_Preset_fMP4_480_480",
	"_kAVCFMediaComputeOperation_Preset_fMP4_640_360", "_kAVCFMediaComputeOperation_Preset_fMP4_640_360WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_640_360_60", "_kAVCFMediaComputeOperation_Preset_fMP4_640_360_60WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_640_360_60_720pBitrate", "_kAVCFMediaComputeOperation_Preset_fMP4_640_360_720pBitrate",
	"_kAVCFMediaComputeOperation_Preset_fMP4_854_480", "_kAVCFMediaComputeOperation_Preset_fMP4_854_480WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_854_480_60", "_kAVCFMediaComputeOperation_Preset_fMP4_854_480_60WithHDR",
	"_kAVCFMediaComputeOperation_Preset_fMP4_854_480_60_720pBitrate", "_kAVCFMediaComputeOperation_Preset_fMP4_854_480_720pBitrate",
	"_kAVCFMediaComputeOperation_Preset_fMP4_960_960", "_kAVCFMediaComputeOperation_Preset_fMP4_960_960_MultiView",
	"_kAVCFMediaComputeOperation_Repackage_AudioFormat", "_kAVCFMediaComputeOperation_Repackage_fMP4Segment",
	"_kAVCFMediaComputeRequest_Option_LogSuffix_Key", "_kAVCFMediaComputeRequest_Option_OmitSceneLuminanceTrack",
	"_kAVCFMediaComputeRequest_Option_fMP4ExpectedTargetDuration", "_kAVCFMediaComputeRequest_Option_fMP4RequestMaximunResolutionPreset",
	"_kAVCFMediaComputeRequest_RecoverableError_Key", "_kAVCFMediaComputeSettingsKey_DTP", "_kAVCFMediaComputeSettingsKey_Height",
	"_kAVCFMediaComputeSettingsKey_IFrameTrack", "_kAVCFMediaComputeSettingsKey_MaxFrameRate", "_kAVCFMediaComputeSettingsKey_MultiView",
	"_kAVCFMediaComputeSettingsKey_SDR", "_kAVCFMediaComputeSettingsKey_VideoAverageBitRate", "_kAVCFMediaComputeSettingsKey_Width",
	"_kAVCFPlayerInterstitialEventMonitorVTable", "_kAVCFPlayerInterstitialEventVTable", "_kAVCFPlayerItemIntegratedTimelineSnapshotVTable",
	"_kAVCFPlayerItemIntegratedTimelineVTable", "_kAVCFPlayerItemLegibleOutputDesc", "_kAVCFPlayerItemSegmentVTable", "_kPlayerItemITLSeekID_Invalid",
	"_loggingIdentifier_Create", "_sMonitorNotificationsCount", "_sTimelineNotificationsCount", "_urlAsset_copyURL",
	"_urlAsset_getSelectionGroupForMediaCharacteristic",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"AVCFApplicationAuthorizationChallengeProviderFairPlay", "8AA5E026-6533-437C-9751-B1E738A9929E"},
	{"AVCFApplicationAuthorizationChallengeProviderNone", "ApplicationAuthorizationChallengeProviderNone"},
	{"AVCFAssetAssociatedSubtitlesTrackReferencesKey", "sbtl"},
	{"AVCFAssetConsolidateTrackFallbacksWithinMediaSelectionOptionsKey", "AVCFAssetConsolidateTrackFallbacksWithinMediaSelectionOptionsKey"},
	{"AVCFAssetDownloadCompleteFailedNotification", "AVCFAssetDownloadCompleteFailedNotification"},
	{"AVCFAssetDownloadCompleteNotificationErrorKey", "AVCFAssetDownloadCompleteNotificationErrorKey"},
	{"AVCFAssetDownloadCompleteSuccessNotification", "AVCFAssetDownloadCompleteSuccessNotification"},
	{"AVCFAssetDownloadSessionAllowHighDynamicRangeKey", "AVCFAssetDownloadSessionAllowHighDynamicRangeKey"},
	{"AVCFAssetDownloadSessionCurrentLoadedTimeRangesKey", "AVCFAssetDownloadSessionCurrentLoadedTimeRangesKey"},
	{"AVCFAssetDownloadSessionDidResolveMediaSelectionNotification", "AVCFAssetDownloadSessionDidResolveMediaSelectionNotification"},
	{"AVCFAssetDownloadSessionDownloadFailedNotification", "AVCFAssetDownloadSessionDownloadFailedNotification"},
	{"AVCFAssetDownloadSessionDownloadInterstitials", "AVCFAssetDownloadSessionDownloadInterstitials"},
	{"AVCFAssetDownloadSessionDownloadSucceededNotification", "AVCFAssetDownloadSessionDownloadSucceededNotification"},
	{"AVCFAssetDownloadSessionInterstitialMediaSelectionCriteria", "AVCFAssetDownloadSessionInterstitialMediaSelectionCriteria"},
	{"AVCFAssetDownloadSessionLoadedTimeRangesChangedNotification", "AVCFAssetDownloadSessionLoadedTimeRangesChangedNotification"},
	{"AVCFAssetDownloadSessionMaximumAudioSampleRateKey", "AVCFAssetDownloadSessionMaximumAudioSampleRateKey"},
	{"AVCFAssetDownloadSessionMediaSelectionKey", "AVCFAssetDownloadSessionMediaSelectionKey"},
	{"AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelKey", "AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelKey"},
	{"AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelOnlyKey", "AVCFAssetDownloadSessionMediaSelectionPrefersMultichannelOnlyKey"},
	{"AVCFAssetDownloadSessionMinimumRequiredMediaBitrateKey", "AVCFAssetDownloadSessionMinimumRequiredMediaBitrateKey"},
	{"AVCFAssetDownloadSessionMinimumRequiredPresentationSizeKey", "AVCFAssetDownloadSessionMinimumRequiredPresentationSizeKey"},
	{"AVCFAssetDownloadSessionNewlyLoadedTimeRangeKey", "AVCFAssetDownloadSessionNewlyLoadedTimeRangeKey"},
	{"AVCFAssetDownloadSessionPrefersLosslessAudioKey", "AVCFAssetDownloadSessionPrefersLosslessAudioKey"},
	{"AVCFAssetDownloadSessionPrefersMostCompatibleRendition", "AVCFAssetDownloadSessionPrefersMostCompatibleRendition"},
	{"AVCFAssetDownloadTaskMediaSelectionPrefersMultichannelForMostPreferredLanguageOnlyKey", "AVCFAssetDownloadTaskMediaSelectionPrefersMultichannelForMostPreferredLanguageOnlyKey"},
	{"AVCFAssetDownloadTaskMediaSelectionsForMultichannelKey", "AVCFAssetDownloadTaskMediaSelectionsForMultichannelKey"},
	{"AVCFAssetDownloadTaskMinimumRequiredMediaBitrateForHEVCKey", "AVCFAssetDownloadTaskMinimumRequiredMediaBitrateForHEVCKey"},
	{"AVCFAssetExportPresetAppleM4V1080pHD", "AVCFAssetExportPresetAppleM4V1080pHD"},
	{"AVCFAssetExportPresetAppleM4V720pHD", "AVCFAssetExportPresetAppleM4V720pHD"},
	{"AVCFAssetExportPresetAppleM4VAppleTV", "AVCFAssetExportPresetAppleM4VAppleTV"},
	{"AVCFAssetExportPresetAppleM4VAppleTVHiRes", "AVCFAssetExportPresetAppleM4VAppleTVHiRes"},
	{"AVCFAssetExportPresetAppleM4ViPod", "AVCFAssetExportPresetAppleM4ViPod"}, {"AVCFAssetExportPresetFastStart", "AVCFAssetExportPresetFastStart"},
	{"AVCFAssetExportPresetICPL", "AVCFAssetExportPresetICPL"}, {"AVCFAssetExportPresetICPLAux", "AVCFAssetExportPresetICPLAux"},
	{"AVCFAssetExportPresetICPLAuxHD", "AVCFAssetExportPresetICPLAuxHD"}, {"AVCFAssetExportPresetICPLHD", "AVCFAssetExportPresetICPLHD"},
	{"AVCFAssetExportPresetPassthrough", "AVCFAssetExportPresetPassthrough"}, {"AVCFAssetExportPresetPhotoStream", "AVCFAssetExportPresetPhotoStream"},
	{"AVCFAssetExportPresetPhotoStreamHD", "AVCFAssetExportPresetPhotoStreamHD"}, {"AVCFAssetForcedOnlySubtitlesTrackReferencesKey", "forc"},
	{"AVCFAssetImageGeneratorApertureModeCleanAperture", "CleanAperture"}, {"AVCFAssetImageGeneratorApertureModeEncodedPixels", "EncodedPixels"},
	{"AVCFAssetImageGeneratorApertureModeProductionAperture", "ProductionAperture"},
	{"AVCFAssetPropertyAvailableChapterLocales", "AvailableChapterLocales"},
	{"AVCFAssetPropertyAvailableMediaCharacteristicsWithMediaSelectionOptions", "AvailableMediaCharacteristicsWithMediaSelectionOptions"},
	{"AVCFAssetPropertyAvailableMetadataFormats", "AvailableMetadataFormats"},
	{"AVCFAssetPropertyAvailableVideoDynamicRanges", "AvailableVideoDynamicRanges"}, {"AVCFAssetPropertyCommonMetadata", "CommonMetadata"},
	{"AVCFAssetPropertyDuration", "Duration"}, {"AVCFAssetPropertyHasCompressedMovieAtom", "HasCompressedMovieAtom"},
	{"AVCFAssetPropertyHasProtectedContent", "HasProtectedContent"}, {"AVCFAssetPropertyLyrics", "Lyrics"},
	{"AVCFAssetPropertyMaximumVideoResolution", "MaximumVideoResolution"}, {"AVCFAssetPropertyNaturalSize", "NaturalSize"},
	{"AVCFAssetPropertyPlayable", "Playable"}, {"AVCFAssetPropertyPreferredRate", "PreferredRate"},
	{"AVCFAssetPropertyPreferredTransform", "PreferredTransform"}, {"AVCFAssetPropertyResolvedURL", "ResolvedContent"},
	{"AVCFAssetPropertyTracks", "Tracks"},
	{"AVCFAssetReaderTrackOutput_ReferenceSampleExtraction", "AVCFAssetReaderTrackOutput_ReferenceSampleExtraction"},
	{"AVCFAssetTrackPropertyAsset", "TrackAsset"}, {"AVCFAssetTrackPropertyAssociatedSubtitleTrack", "TrackAssociatedSubtitleTrack"},
	{"AVCFAssetTrackPropertyAvailableMetadataFormats", "TrackAvailableMetadataFormats"}, {"AVCFAssetTrackPropertyCommonMetadata", "TrackCommonMetadata"},
	{"AVCFAssetTrackPropertyContainsMixedSubtitles", "TrackContainsMixedSubtitles"},
	{"AVCFAssetTrackPropertyContainsOnlyForcedSubtitles", "TrackContainsOnlyForcedSubtitles"}, {"AVCFAssetTrackPropertyEnabled", "TrackEnabled"},
	{"AVCFAssetTrackPropertyEstimatedDataRate", "TrackEstimatedDataRate"},
	{"AVCFAssetTrackPropertyExcludedFromAutoselectionInTrackGroup", "TrackExcludedFromAutoselectionInTrackGroup"},
	{"AVCFAssetTrackPropertyExtendedLanguageTag", "TrackExtendedLanguageTag"}, {"AVCFAssetTrackPropertyFallbackTrack", "TrackFallbackTrack"},
	{"AVCFAssetTrackPropertyFormatDescriptions", "TrackFormatDescriptions"},
	{"AVCFAssetTrackPropertyFrameReorderingRequired", "TrackFrameReorderingRequired"}, {"AVCFAssetTrackPropertyLanguageCode", "TrackLanguageCode"},
	{"AVCFAssetTrackPropertyLayer", "TrackLayer"}, {"AVCFAssetTrackPropertyLocale", "TrackLocale"}, {"AVCFAssetTrackPropertyMediaType", "TrackMediaType"},
	{"AVCFAssetTrackPropertyNaturalSize", "TrackNaturalSize"}, {"AVCFAssetTrackPropertyNaturalTimeScale", "TrackNaturalTimeScale"},
	{"AVCFAssetTrackPropertyNominalFrameRate", "TrackNominalFrameRate"},
	{"AVCFAssetTrackPropertyPairedForcedOnlySubtitlesTrack", "TrackPairedForcedOnlySubtitlesTrack"}, {"AVCFAssetTrackPropertyPlayable", "TrackPlayable"},
	{"AVCFAssetTrackPropertyPreferredTransform", "TrackPreferredTransform"}, {"AVCFAssetTrackPropertyPreferredVolume", "TrackPreferredVolume"},
	{"AVCFAssetTrackPropertySegments", "TrackSegments"}, {"AVCFAssetTrackPropertySelfContained", "TrackSelfContained"},
	{"AVCFAssetTrackPropertyTimeRange", "TrackTimeRange"}, {"AVCFAssetTrackPropertyTotalSampleDataLength", "TrackTotalSampleDataLength"},
	{"AVCFAssetTrackPropertyTrackID", "TrackID"}, {"AVCFAudioTimePitchAlgorithmSpectral", "Spectral"},
	{"AVCFAudioTimePitchAlgorithmTimeDomain", "TimeDomain"}, {"AVCFAudioTimePitchAlgorithmVarispeed", "Varispeed"},
	{"AVCFChannelLayoutKey", "AVCFChannelLayoutKey"}, {"AVCFContentKeyRequestHLSMethodKey", "HLSMethodKey"},
	{"AVCFContentKeyRequestProtocolVersionsKey", "ProtocolVersionsKey"},
	{"AVCFContentKeyRequestRandomDeviceIdentifierSeedKey", "RandomDeviceIdentifierSeedKey"},
	{"AVCFContentKeyRequestRetryReason_ReceivedObsoleteContentKey", "ReceivedObsoleteContentKey"},
	{"AVCFContentKeyRequestRetryReason_ReceivedResponseWithExpiredLease", "ReceivedResponseWithExpiredLease"},
	{"AVCFContentKeyRequestRetryReason_TimedOut", "TimedOut"},
	{"AVCFContentKeyRequestShouldRandomizeDeviceIdentifierKey", "ShouldRandomizeDeviceIdentifierKey"},
	{"AVCFContentKeyRequest_RequiresValidationDataInSecureTokenKey", "RequiresValidationDataInSecureTokenKey"},
	{"AVCFContentKeySessionServerPlaybackContextOption_ProtocolVersions", "ProtocolVersions"},
	{"AVCFContentKeySessionServerPlaybackContextOption_ServerChallenge", "ServerChallenge"},
	{"AVCFCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime", "AVCFCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime"},
	{"AVCFCoordinatedPlaybackSuspensionReason_AudioSessionInterrupted", "AVCFCoordinatedPlaybackSuspensionReason_AudioSessionInterrupted"},
	{"AVCFCoordinatedPlaybackSuspensionReason_CoordinatedPlaybackNotPossible", "AVCFCoordinatedPlaybackSuspensionReason_CoordinatedPlaybackNotPossible"},
	{"AVCFCoordinatedPlaybackSuspensionReason_PlayingInterstitial", "AVCFCoordinatedPlaybackSuspensionReason_PlayingInterstitial"},
	{"AVCFCoordinatedPlaybackSuspensionReason_StallRecovery", "AVCFCoordinatedPlaybackSuspensionReason_StallRecovery"},
	{"AVCFCoordinatedPlaybackSuspensionReason_UserActionRequired", "AVCFCoordinatedPlaybackSuspensionReason_UserActionRequired"},
	{"AVCFExternalProtectionMonitorExternalProtectionStateChangedNotification", "AVCFExternalProtectionMonitorExternalProtectionStateChangedNotification"},
	{"AVCFFileType3GPP", "public.3gpp"}, {"AVCFFileTypeAIFC", "public.aifc-audio"}, {"AVCFFileTypeAIFF", "public.aiff-audio"},
	{"AVCFFileTypeAMR", "org.3gpp.adaptive-multi-rate-audio"}, {"AVCFFileTypeAppleM4A", "com.apple.m4a-audio"},
	{"AVCFFileTypeAppleM4V", "com.apple.m4v-video"}, {"AVCFFileTypeCoreAudioFormat", "com.apple.coreaudio-format"}, {"AVCFFileTypeHEIF", "public.heif"},
	{"AVCFFileTypeJPEG", "public.jpeg"}, {"AVCFFileTypeMPEG4", "public.mpeg-4"}, {"AVCFFileTypeProfileMPEG4AppleHLS", "MPEG4AppleHLS"},
	{"AVCFFileTypeProfileMPEG4CMAFCompliant", "MPEG4CMAFCompliant"}, {"AVCFFileTypeQuickTimeMovie", "com.apple.quicktime-movie"},
	{"AVCFFileTypeWAVE", "com.microsoft.waveform-audio"}, {"AVCFFormatIDKey", "AVCFFormatIDKey"},
	{"AVCFInitializeProtectedContentPlaybackSupportAudioKey", "AVCFInitializeProtectedContentPlaybackSupportAudioKey"},
	{"AVCFInitializeProtectedContentPlaybackSupportExternalProtectionKey", "AVInitializeProtectedContentPlaybackSupportExternalProtectionKey"},
	{"AVCFInitializeProtectedContentPlaybackSupportStorageURLKey", "AVCFInitializeProtectedContentPlaybackSupportStorageURLKey"},
	{"AVCFInitializeProtectedContentPlaybackSupportVideoKey", "AVCFInitializeProtectedContentPlaybackSupportVideoKey"},
	{"AVCFLayerVideoGravityResize", "AVCFLayerVideoGravityResize"}, {"AVCFLayerVideoGravityResizeAspect", "AVCFLayerVideoGravityResizeAspect"},
	{"AVCFLayerVideoGravityResizeAspectFill", "AVCFLayerVideoGravityResizeAspectFill"}, {"AVCFLinearPCMBitDepthKey", "AVCFLinearPCMBitDepthKey"},
	{"AVCFLinearPCMIsBigEndianKey", "AVCFLinearPCMIsBigEndianKey"}, {"AVCFLinearPCMIsFloatKey", "AVCFLinearPCMIsFloatKey"},
	{"AVCFLinearPCMIsNonInterleavedKey", "AVCFLinearPCMIsNonInterleaved"}, {"AVCFMediaCharacteristicAudible", "AVCFMediaCharacteristicAudible"},
	{"AVCFMediaCharacteristicBinauralForHeadphones", "public.binaural-for-headphones"},
	{"AVCFMediaCharacteristicContainsOnlyForcedSubtitles", "public.subtitles.forced-only"},
	{"AVCFMediaCharacteristicDescribesMusicAndSoundForAccessibility", "public.accessibility.describes-music-and-sound"},
	{"AVCFMediaCharacteristicDescribesVideoForAccessibility", "public.accessibility.describes-video"},
	{"AVCFMediaCharacteristicDubbedTranslation", "public.translation.dubbed"}, {"AVCFMediaCharacteristicEasyToRead", "public.easy-to-read"},
	{"AVCFMediaCharacteristicEnhancesSpeechIntelligibility", "public.accessibility.enhances-speech-intelligibility"},
	{"AVCFMediaCharacteristicFrameBased", "AVCFMediaCharacteristicFrameBased"},
	{"AVCFMediaCharacteristicHasLanguageDisplayNameAsName", "com.apple.has-language-display-name-as-name"},
	{"AVCFMediaCharacteristicIndicatesNonRectilinearProjection", "public.indicates-non-rectilinear-projection"},
	{"AVCFMediaCharacteristicIsAudioDownmix", "public.downmix"}, {"AVCFMediaCharacteristicIsAuxiliaryContent", "public.auxiliary-content"},
	{"AVCFMediaCharacteristicIsMainProgramContent", "public.main-program-content"},
	{"AVCFMediaCharacteristicIsOriginalContent", "public.original-content"}, {"AVCFMediaCharacteristicLanguageTranslation", "public.translation"},
	{"AVCFMediaCharacteristicLegible", "AVCFMediaCharacteristicLegible"},
	{"AVCFMediaCharacteristicTranscribesSpokenDialogForAccessibility", "public.accessibility.transcribes-spoken-dialog"},
	{"AVCFMediaCharacteristicVisual", "AVCFMediaCharacteristicVisual"}, {"AVCFMediaCharacteristicVoiceOverTranslation", "public.translation.voice-over"},
	{"AVCFMediaTypeAudio", "soun"}, {"AVCFMediaTypeClosedCaption", "clcp"}, {"AVCFMediaTypeMetadata", "meta"}, {"AVCFMediaTypeMuxed", "muxx"},
	{"AVCFMediaTypeSubtitle", "sbtl"}, {"AVCFMediaTypeText", "text"}, {"AVCFMediaTypeTimecode", "tmcd"}, {"AVCFMediaTypeTimedMetadata", "tmet"},
	{"AVCFMediaTypeVideo", "vide"}, {"AVCFMetadata3GPUserDataKeyAuthor", "auth"}, {"AVCFMetadata3GPUserDataKeyCopyright", "cprt"},
	{"AVCFMetadata3GPUserDataKeyDescription", "dscp"}, {"AVCFMetadata3GPUserDataKeyGenre", "gnre"}, {"AVCFMetadata3GPUserDataKeyLocation", "loci"},
	{"AVCFMetadata3GPUserDataKeyPerformer", "perf"}, {"AVCFMetadata3GPUserDataKeyRecordingYear", "yrrc"}, {"AVCFMetadata3GPUserDataKeyThumbnail", "thmb"},
	{"AVCFMetadata3GPUserDataKeyTitle", "titl"}, {"AVCFMetadataCommonKeyAlbumName", "albumName"}, {"AVCFMetadataCommonKeyArtist", "artist"},
	{"AVCFMetadataCommonKeyArtwork", "artwork"}, {"AVCFMetadataCommonKeyAuthor", "author"}, {"AVCFMetadataCommonKeyContributor", "contributor"},
	{"AVCFMetadataCommonKeyCopyrights", "copyrights"}, {"AVCFMetadataCommonKeyCreationDate", "creationDate"}, {"AVCFMetadataCommonKeyCreator", "creator"},
	{"AVCFMetadataCommonKeyDescription", "description"}, {"AVCFMetadataCommonKeyFormat", "format"}, {"AVCFMetadataCommonKeyIdentifier", "identifier"},
	{"AVCFMetadataCommonKeyLanguage", "language"}, {"AVCFMetadataCommonKeyLastModifiedDate", "lastModifiedDate"},
	{"AVCFMetadataCommonKeyLocation", "location"}, {"AVCFMetadataCommonKeyMake", "make"}, {"AVCFMetadataCommonKeyModel", "model"},
	{"AVCFMetadataCommonKeyPublisher", "publisher"}, {"AVCFMetadataCommonKeyRelation", "relation"}, {"AVCFMetadataCommonKeySoftware", "software"},
	{"AVCFMetadataCommonKeySource", "source"}, {"AVCFMetadataCommonKeySubject", "subject"}, {"AVCFMetadataCommonKeyTitle", "title"},
	{"AVCFMetadataCommonKeyType", "type"}, {"AVCFMetadataExtraAttributeBaseURIKey", "baseURL"}, {"AVCFMetadataExtraAttributeDataTypeKey", "dataType"},
	{"AVCFMetadataExtraAttributeHREFKey", "HREF"}, {"AVCFMetadataExtraAttributeValueURIKey", "URL"},
	{"AVCFMetadataFormatHLSMetadata", "com.apple.quicktime.HLS"}, {"AVCFMetadataFormatID3Metadata", "org.id3"},
	{"AVCFMetadataFormatISOUserData", "org.mp4ra"}, {"AVCFMetadataFormatQuickTimeMetadata", "com.apple.quicktime.mdta"},
	{"AVCFMetadataFormatQuickTimeUserData", "com.apple.quicktime.udta"}, {"AVCFMetadataFormatiTunesMetadata", "com.apple.itunes"},
	{"AVCFMetadataID3MetadataKeyAlbumSortOrder", "TSOA"}, {"AVCFMetadataID3MetadataKeyAlbumTitle", "TALB"},
	{"AVCFMetadataID3MetadataKeyAttachedPicture", "APIC"}, {"AVCFMetadataID3MetadataKeyAudioEncryption", "AENC"},
	{"AVCFMetadataID3MetadataKeyAudioSeekPointIndex", "ASPI"}, {"AVCFMetadataID3MetadataKeyBand", "TPE2"},
	{"AVCFMetadataID3MetadataKeyBeatsPerMinute", "TBPM"}, {"AVCFMetadataID3MetadataKeyComments", "COMM"},
	{"AVCFMetadataID3MetadataKeyCommercialInformation", "WCOM"}, {"AVCFMetadataID3MetadataKeyCommerical", "COMR"},
	{"AVCFMetadataID3MetadataKeyComposer", "TCOM"}, {"AVCFMetadataID3MetadataKeyConductor", "TPE3"},
	{"AVCFMetadataID3MetadataKeyContentGroupDescription", "TIT1"}, {"AVCFMetadataID3MetadataKeyContentType", "TCON"},
	{"AVCFMetadataID3MetadataKeyCopyright", "TCOP"}, {"AVCFMetadataID3MetadataKeyCopyrightInformation", "WCOP"},
	{"AVCFMetadataID3MetadataKeyDate", "TDAT"}, {"AVCFMetadataID3MetadataKeyEncodedBy", "TENC"}, {"AVCFMetadataID3MetadataKeyEncodedWith", "TSSE"},
	{"AVCFMetadataID3MetadataKeyEncodingTime", "TDEN"}, {"AVCFMetadataID3MetadataKeyEncryption", "ENCR"},
	{"AVCFMetadataID3MetadataKeyEqualization", "EQUA"}, {"AVCFMetadataID3MetadataKeyEqualization2", "EQU2"},
	{"AVCFMetadataID3MetadataKeyEventTimingCodes", "ETCO"}, {"AVCFMetadataID3MetadataKeyFileOwner", "TOWN"},
	{"AVCFMetadataID3MetadataKeyFileType", "TFLT"}, {"AVCFMetadataID3MetadataKeyGeneralEncapsulatedObject", "GEOB"},
	{"AVCFMetadataID3MetadataKeyGroupIdentifier", "GRID"}, {"AVCFMetadataID3MetadataKeyInitialKey", "TKEY"},
	{"AVCFMetadataID3MetadataKeyInternationalStandardRecordingCode", "TSRC"}, {"AVCFMetadataID3MetadataKeyInternetRadioStationName", "TRSN"},
	{"AVCFMetadataID3MetadataKeyInternetRadioStationOwner", "TRSO"}, {"AVCFMetadataID3MetadataKeyInvolvedPeopleList_v23", "IPLS"},
	{"AVCFMetadataID3MetadataKeyInvolvedPeopleList_v24", "TIPL"}, {"AVCFMetadataID3MetadataKeyLanguage", "TLAN"},
	{"AVCFMetadataID3MetadataKeyLeadPerformer", "TPE1"}, {"AVCFMetadataID3MetadataKeyLength", "TLEN"}, {"AVCFMetadataID3MetadataKeyLink", "LINK"},
	{"AVCFMetadataID3MetadataKeyLyricist", "TEXT"}, {"AVCFMetadataID3MetadataKeyMPEGLocationLookupTable", "MLLT"},
	{"AVCFMetadataID3MetadataKeyMediaType", "TMED"}, {"AVCFMetadataID3MetadataKeyModifiedBy", "TPE4"}, {"AVCFMetadataID3MetadataKeyMood", "TMOO"},
	{"AVCFMetadataID3MetadataKeyMusicCDIdentifier", "MCDI"}, {"AVCFMetadataID3MetadataKeyMusicianCreditsList", "TMCL"},
	{"AVCFMetadataID3MetadataKeyOfficialArtistWebpage", "WOAR"}, {"AVCFMetadataID3MetadataKeyOfficialAudioFileWebpage", "WOAF"},
	{"AVCFMetadataID3MetadataKeyOfficialAudioSourceWebpage", "WOAS"}, {"AVCFMetadataID3MetadataKeyOfficialInternetRadioStationHomepage", "WORS"},
	{"AVCFMetadataID3MetadataKeyOfficialPublisherWebpage", "WPUB"}, {"AVCFMetadataID3MetadataKeyOriginalAlbumTitle", "TOAL"},
	{"AVCFMetadataID3MetadataKeyOriginalArtist", "TOPE"}, {"AVCFMetadataID3MetadataKeyOriginalFilename", "TOFN"},
	{"AVCFMetadataID3MetadataKeyOriginalLyricist", "TOLY"}, {"AVCFMetadataID3MetadataKeyOriginalReleaseTime", "TDOR"},
	{"AVCFMetadataID3MetadataKeyOriginalReleaseYear", "TORY"}, {"AVCFMetadataID3MetadataKeyOwnership", "OWNE"},
	{"AVCFMetadataID3MetadataKeyPartOfASet", "TPOS"}, {"AVCFMetadataID3MetadataKeyPayment", "WPAY"},
	{"AVCFMetadataID3MetadataKeyPerformerSortOrder", "TSOP"}, {"AVCFMetadataID3MetadataKeyPlayCounter", "PCNT"},
	{"AVCFMetadataID3MetadataKeyPlaylistDelay", "TDLY"}, {"AVCFMetadataID3MetadataKeyPopularimeter", "POPM"},
	{"AVCFMetadataID3MetadataKeyPositionSynchronization", "POSS"}, {"AVCFMetadataID3MetadataKeyPrivate", "PRIV"},
	{"AVCFMetadataID3MetadataKeyProducedNotice", "TPRO"}, {"AVCFMetadataID3MetadataKeyPublisher", "TPUB"},
	{"AVCFMetadataID3MetadataKeyRecommendedBufferSize", "RBUF"}, {"AVCFMetadataID3MetadataKeyRecordingDates", "TRDA"},
	{"AVCFMetadataID3MetadataKeyRecordingTime", "TDRC"}, {"AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment", "RVAD"},
	{"AVCFMetadataID3MetadataKeyRelativeVolumeAdjustment2", "RVA2"}, {"AVCFMetadataID3MetadataKeyReleaseTime", "TDRL"},
	{"AVCFMetadataID3MetadataKeyReverb", "RVRB"}, {"AVCFMetadataID3MetadataKeySeek", "SEEK"}, {"AVCFMetadataID3MetadataKeySetSubtitle", "TSST"},
	{"AVCFMetadataID3MetadataKeySignature", "SIGN"}, {"AVCFMetadataID3MetadataKeySize", "TSIZ"}, {"AVCFMetadataID3MetadataKeySubTitle", "TIT3"},
	{"AVCFMetadataID3MetadataKeySynchronizedLyric", "SYLT"}, {"AVCFMetadataID3MetadataKeySynchronizedTempoCodes", "SYTC"},
	{"AVCFMetadataID3MetadataKeyTaggingTime", "TDTG"}, {"AVCFMetadataID3MetadataKeyTermsOfUse", "USER"}, {"AVCFMetadataID3MetadataKeyTime", "TIME"},
	{"AVCFMetadataID3MetadataKeyTitleDescription", "TIT2"}, {"AVCFMetadataID3MetadataKeyTitleSortOrder", "TSOT"},
	{"AVCFMetadataID3MetadataKeyTrackNumber", "TRCK"}, {"AVCFMetadataID3MetadataKeyUniqueFileIdentifier", "UFID"},
	{"AVCFMetadataID3MetadataKeyUnsynchronizedLyric", "USLT"}, {"AVCFMetadataID3MetadataKeyUserText", "TXXX"},
	{"AVCFMetadataID3MetadataKeyUserURL", "WXXX"}, {"AVCFMetadataID3MetadataKeyYear", "TYER"}, {"AVCFMetadataISOUserDataKeyCopyright", "cprt"},
	{"AVCFMetadataISOUserDataKeyTaggedCharacteristic", "tagc"}, {"AVCFMetadataItemPropertyDataValue", "DataValue"},
	{"AVCFMetadataItemPropertyDateValue", "DateValue"}, {"AVCFMetadataItemPropertyExtraAttributes", "ExtraAttributes"},
	{"AVCFMetadataItemPropertyNumberValue", "NumberValue"}, {"AVCFMetadataItemPropertyStringValue", "StringValue"},
	{"AVCFMetadataItemPropertyValue", "Value"}, {"AVCFMetadataKeySpaceCommon", "comn"}, {"AVCFMetadataKeySpaceID3", "org.id3"},
	{"AVCFMetadataKeySpaceISOUserData", "uiso"}, {"AVCFMetadataKeySpaceM3U8", "m3u8"}, {"AVCFMetadataKeySpaceQuickTimeMetadata", "mdta"},
	{"AVCFMetadataKeySpaceQuickTimeUserData", "udta"}, {"AVCFMetadataKeySpaceiTunes", "itsk"}, {"AVCFMetadataM3U8MetadataKeyName", "NAME"},
	{"AVCFMetadataQuickTimeMetadataKeyAlbum", "com.apple.quicktime.album"}, {"AVCFMetadataQuickTimeMetadataKeyArranger", "com.apple.quicktime.arranger"},
	{"AVCFMetadataQuickTimeMetadataKeyArtist", "com.apple.quicktime.artist"}, {"AVCFMetadataQuickTimeMetadataKeyArtwork", "com.apple.quicktime.artwork"},
	{"AVCFMetadataQuickTimeMetadataKeyAuthor", "com.apple.quicktime.author"},
	{"AVCFMetadataQuickTimeMetadataKeyCameraFrameReadoutTime", "com.apple.quicktime.camera.framereadouttimeinmicroseconds"},
	{"AVCFMetadataQuickTimeMetadataKeyCameraIdentifier", "com.apple.quicktime.camera.identifier"},
	{"AVCFMetadataQuickTimeMetadataKeyComment", "com.apple.quicktime.comment"},
	{"AVCFMetadataQuickTimeMetadataKeyComposer", "com.apple.quicktime.composer"},
	{"AVCFMetadataQuickTimeMetadataKeyContentIdentifier", "com.apple.quicktime.content.identifier"},
	{"AVCFMetadataQuickTimeMetadataKeyCopyright", "com.apple.quicktime.copyright"},
	{"AVCFMetadataQuickTimeMetadataKeyCreationDate", "com.apple.quicktime.creationdate"},
	{"AVCFMetadataQuickTimeMetadataKeyCredits", "com.apple.quicktime.credits"},
	{"AVCFMetadataQuickTimeMetadataKeyDescription", "com.apple.quicktime.description"},
	{"AVCFMetadataQuickTimeMetadataKeyDirector", "com.apple.quicktime.director"},
	{"AVCFMetadataQuickTimeMetadataKeyDisplayName", "com.apple.quicktime.displayname"},
	{"AVCFMetadataQuickTimeMetadataKeyEncodedBy", "com.apple.quicktime.encodedby"}, {"AVCFMetadataQuickTimeMetadataKeyGenre", "com.apple.quicktime.genre"},
	{"AVCFMetadataQuickTimeMetadataKeyInformation", "com.apple.quicktime.information"},
	{"AVCFMetadataQuickTimeMetadataKeyKeywords", "com.apple.quicktime.keywords"},
	{"AVCFMetadataQuickTimeMetadataKeyLocationISO6709", "com.apple.quicktime.location.ISO6709"},
	{"AVCFMetadataQuickTimeMetadataKeyMake", "com.apple.quicktime.make"}, {"AVCFMetadataQuickTimeMetadataKeyModel", "com.apple.quicktime.model"},
	{"AVCFMetadataQuickTimeMetadataKeyOriginalArtist", "com.apple.quicktime.originalartist"},
	{"AVCFMetadataQuickTimeMetadataKeyPerformer", "com.apple.quicktime.performer"},
	{"AVCFMetadataQuickTimeMetadataKeyPhonogramRights", "com.apple.quicktime.phonogramrights"},
	{"AVCFMetadataQuickTimeMetadataKeyProducer", "com.apple.quicktime.producer"},
	{"AVCFMetadataQuickTimeMetadataKeyPublisher", "com.apple.quicktime.publisher"},
	{"AVCFMetadataQuickTimeMetadataKeySoftware", "com.apple.quicktime.software"}, {"AVCFMetadataQuickTimeMetadataKeyYear", "com.apple.quicktime.year"},
	{"AVCFMetadataQuickTimeMetadataKeyiXML", "info.ixml.xml"}, {"AVCFMetadataQuickTimeUserDataKeyAlbum", "@alb"},
	{"AVCFMetadataQuickTimeUserDataKeyArranger", "@arg"}, {"AVCFMetadataQuickTimeUserDataKeyArtist", "@ART"},
	{"AVCFMetadataQuickTimeUserDataKeyAuthor", "@aut"}, {"AVCFMetadataQuickTimeUserDataKeyChapter", "@chp"},
	{"AVCFMetadataQuickTimeUserDataKeyClassicTrackName", "name"}, {"AVCFMetadataQuickTimeUserDataKeyComment", "@cmt"},
	{"AVCFMetadataQuickTimeUserDataKeyComposer", "@com"}, {"AVCFMetadataQuickTimeUserDataKeyCopyright", "@cpy"},
	{"AVCFMetadataQuickTimeUserDataKeyCreationDate", "@day"}, {"AVCFMetadataQuickTimeUserDataKeyCredits", "@src"},
	{"AVCFMetadataQuickTimeUserDataKeyDescription", "@des"}, {"AVCFMetadataQuickTimeUserDataKeyDirector", "@dir"},
	{"AVCFMetadataQuickTimeUserDataKeyDisclaimer", "@dis"}, {"AVCFMetadataQuickTimeUserDataKeyEncodedBy", "@enc"},
	{"AVCFMetadataQuickTimeUserDataKeyFullName", "@nam"}, {"AVCFMetadataQuickTimeUserDataKeyGenre", "@gen"},
	{"AVCFMetadataQuickTimeUserDataKeyHostComputer", "@hst"}, {"AVCFMetadataQuickTimeUserDataKeyInformation", "@inf"},
	{"AVCFMetadataQuickTimeUserDataKeyKeywords", "@key"}, {"AVCFMetadataQuickTimeUserDataKeyLocationISO6709", "@xyz"},
	{"AVCFMetadataQuickTimeUserDataKeyMake", "@mak"}, {"AVCFMetadataQuickTimeUserDataKeyModel", "@mod"},
	{"AVCFMetadataQuickTimeUserDataKeyOriginalArtist", "@ope"}, {"AVCFMetadataQuickTimeUserDataKeyOriginalFormat", "@fmt"},
	{"AVCFMetadataQuickTimeUserDataKeyOriginalSource", "@src"}, {"AVCFMetadataQuickTimeUserDataKeyPerformers", "@prf"},
	{"AVCFMetadataQuickTimeUserDataKeyPhonogramRights", "@phg"}, {"AVCFMetadataQuickTimeUserDataKeyProducer", "@prd"},
	{"AVCFMetadataQuickTimeUserDataKeyProduct", "@PRD"}, {"AVCFMetadataQuickTimeUserDataKeyPublisher", "@pub"},
	{"AVCFMetadataQuickTimeUserDataKeySoftware", "@swr"}, {"AVCFMetadataQuickTimeUserDataKeySpecialPlaybackRequirements", "@req"},
	{"AVCFMetadataQuickTimeUserDataKeyTaggedCharacteristic", "tagc"}, {"AVCFMetadataQuickTimeUserDataKeyTrack", "@trk"},
	{"AVCFMetadataQuickTimeUserDataKeyTrackName", "tnam"}, {"AVCFMetadataQuickTimeUserDataKeyURLLink", "@url"},
	{"AVCFMetadataQuickTimeUserDataKeyWarning", "@wrn"}, {"AVCFMetadataQuickTimeUserDataKeyWriter", "@wrt"},
	{"AVCFMetadataiTunesMetadataKeyAccountKind", "akID"}, {"AVCFMetadataiTunesMetadataKeyAcknowledgement", "@cak"},
	{"AVCFMetadataiTunesMetadataKeyAlbum", "@alb"}, {"AVCFMetadataiTunesMetadataKeyAlbumArtist", "aART"}, {"AVCFMetadataiTunesMetadataKeyAppleID", "apID"},
	{"AVCFMetadataiTunesMetadataKeyArranger", "@arg"}, {"AVCFMetadataiTunesMetadataKeyArtDirector", "@ard"},
	{"AVCFMetadataiTunesMetadataKeyArtist", "@ART"}, {"AVCFMetadataiTunesMetadataKeyArtistID", "atID"}, {"AVCFMetadataiTunesMetadataKeyAuthor", "@aut"},
	{"AVCFMetadataiTunesMetadataKeyBeatsPerMin", "tmpo"}, {"AVCFMetadataiTunesMetadataKeyComposer", "@wrt"},
	{"AVCFMetadataiTunesMetadataKeyConductor", "@con"}, {"AVCFMetadataiTunesMetadataKeyContentRating", "rtng"},
	{"AVCFMetadataiTunesMetadataKeyCopyright", "cprt"}, {"AVCFMetadataiTunesMetadataKeyCoverArt", "covr"},
	{"AVCFMetadataiTunesMetadataKeyCredits", "@src"}, {"AVCFMetadataiTunesMetadataKeyDescription", "@des"},
	{"AVCFMetadataiTunesMetadataKeyDirector", "@dir"}, {"AVCFMetadataiTunesMetadataKeyDiscCompilation", "cpil"},
	{"AVCFMetadataiTunesMetadataKeyDiscNumber", "disk"}, {"AVCFMetadataiTunesMetadataKeyEQ", "@equ"}, {"AVCFMetadataiTunesMetadataKeyEncodedBy", "@enc"},
	{"AVCFMetadataiTunesMetadataKeyEncodingTool", "@too"}, {"AVCFMetadataiTunesMetadataKeyExecProducer", "@xpd"},
	{"AVCFMetadataiTunesMetadataKeyGenreID", "geID"}, {"AVCFMetadataiTunesMetadataKeyGrouping", "grup"},
	{"AVCFMetadataiTunesMetadataKeyLinerNotes", "@lnt"}, {"AVCFMetadataiTunesMetadataKeyLyrics", "@lyr"},
	{"AVCFMetadataiTunesMetadataKeyOnlineExtras", "@url"}, {"AVCFMetadataiTunesMetadataKeyOriginalArtist", "@ope"},
	{"AVCFMetadataiTunesMetadataKeyPerformer", "@prf"}, {"AVCFMetadataiTunesMetadataKeyPhonogramRights", "@phg"},
	{"AVCFMetadataiTunesMetadataKeyPlaylistID", "plID"}, {"AVCFMetadataiTunesMetadataKeyPredefinedGenre", "gnre"},
	{"AVCFMetadataiTunesMetadataKeyProducer", "@prd"}, {"AVCFMetadataiTunesMetadataKeyPublisher", "@pub"},
	{"AVCFMetadataiTunesMetadataKeyRecordCompany", "@mak"}, {"AVCFMetadataiTunesMetadataKeyReleaseDate", "@day"},
	{"AVCFMetadataiTunesMetadataKeySoloist", "@sol"}, {"AVCFMetadataiTunesMetadataKeySongID", "cnID"}, {"AVCFMetadataiTunesMetadataKeySongName", "@nam"},
	{"AVCFMetadataiTunesMetadataKeySoundEngineer", "@sne"}, {"AVCFMetadataiTunesMetadataKeyThanks", "@thx"},
	{"AVCFMetadataiTunesMetadataKeyTrackNumber", "trkn"}, {"AVCFMetadataiTunesMetadataKeyTrackSubTitle", "@st3"},
	{"AVCFMetadataiTunesMetadataKeyUserComment", "@cmt"}, {"AVCFMetadataiTunesMetadataKeyUserGenre", "@gen"},
	{"AVCFNumberOfChannelsKey", "AVCFNumberOfChannelsKey"}, {"AVCFPlaybackCoordinationParticipantStateKeyCoordinatingStart", "CoordinatingStart"},
	{"AVCFPlaybackCoordinationParticipantStateKeyCurrentItemIdentifier", "CurrentIdentifier"},
	{"AVCFPlaybackCoordinationParticipantStateKeyExpectedEndTime", "ExpectedEndTime"},
	{"AVCFPlaybackCoordinationParticipantStateKeyNextItemIdentifier", "NextIdentifier"},
	{"AVCFPlaybackCoordinationParticipantStateKeyProtocolVersion", "ProtocolVersion"},
	{"AVCFPlaybackCoordinationParticipantStateKeyReadyToSetNonZeroRate", "ReadyToSetNonZeroRate"},
	{"AVCFPlaybackCoordinationParticipantStateKeySuspensionReasons", "SuspensionReasons"}, {"AVCFPlaybackCoordinationParticipantStateKeyUUID", "UUID"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyIsAuthoritative", "IsAuthoritative"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyItemIdentifier", "Identifier"}, {"AVCFPlaybackCoordinationTransportControlStateKeyItemTime", "Time"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyLamportTimestamp", "LamportTimestamp"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyNetworkTime", "NetworkTime"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyOriginatorUUID", "OriginatorUUID"},
	{"AVCFPlaybackCoordinationTransportControlStateKeyPrerollRate", "PrerollRate"}, {"AVCFPlaybackCoordinationTransportControlStateKeyRate", "Rate"},
	{"AVCFPlaybackCoordinationTransportControlStateKeySeekPrecision", "SeekPrecision"},
	{"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyCommand", "AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyCommand"},
	{"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyParticipantUUID", "AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyParticipantUUID"},
	{"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyRate", "AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyRate"},
	{"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyTime", "AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectKeyTime"},
	{"AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectNotification", "AVCFPlaybackCoordinatorDidIssueCommandToPlaybackObjectNotification"},
	{"AVCFPlaybackCoordinatorPlaybackObjectCommandSetRate", "AVCFPlaybackCoordinatorPlaybackObjectCommandSetRate"},
	{"AVCFPlaybackCoordinatorPlaybackObjectCommandSetRateAndTime", "AVCFPlaybackCoordinatorPlaybackObjectCommandSetRateAndTime"},
	{"AVCFPlaybackCoordinatorPlaybackObjectCommandSetTime", "AVCFPlaybackCoordinatorPlaybackObjectCommandSetTime"},
	{"AVCFPlaybackCoordinator_OtherParticipantsDidChangeNotification", "AVCFPlaybackCoordinator_OtherParticipantsDidChangeNotification"},
	{"AVCFPlaybackCoordinator_SuspensionReasonsDidChangeNotification", "AVCFPlaybackCoordinator_SuspensionReasonsDidChangeNotification"},
	{"AVCFPlayerAppliesMediaSelectionCriteriaAutomaticallyKey", "AVCFPlayerAppliesMediaSelectionCriteriaAutomaticallyKey"},
	{"AVCFPlayerAudioSessionModeDefault", "AVCFPlayerAudioSessionModeDefault"},
	{"AVCFPlayerAudioSessionModeMoviePlayback", "AVCFPlayerAudioSessionModeMoviePlayback"},
	{"AVCFPlayerCanOverlapPlaybackConditionsDidChangeNotification", "AVCFPlayerCanOverlapPlaybackConditionsDidChangeNotification"},
	{"AVCFPlayerCurrentItemDidChangeAdvancementAfterErrorReason", "ReasonAdvanceDueToError"},
	{"AVCFPlayerCurrentItemDidChangeAdvancementAtItemEndTimeReason", "ReasonAdvanceAtEnd"},
	{"AVCFPlayerCurrentItemDidChangeAdvancementForOverlappedPlaybackReason", "ReasonAdvanceForOverlappedPlayback"},
	{"AVCFPlayerCurrentItemDidChangeEnqueueingReason", "ReasonAddToPlayQueue"},
	{"AVCFPlayerCurrentItemDidChangeReasonKey", "ReasonForCurrentItemDidChange"},
	{"AVCFPlayerCurrentItemDidChangeRemovalReason", "ReasonRemoveFromPlayqueue"}, {"AVCFPlayerCurrentItemDidChangeUnknownReason", "ReasonUnknown"},
	{"AVCFPlayerCurrentPlayerItemChangedNotification", "AVCFPlayerCurrentPlayerItemChangedNotification"},
	{"AVCFPlayerEnableHardwareAcceleratedVideoDecoderKey", "AVCFPlayerEnableHardwareAcceleratedVideoDecoderKey"},
	{"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncNotification", "AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncNotification"},
	{"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged", "AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged"},
	{"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey", "AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey"},
	{"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged", "AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged"},
	{"AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged", "AVCFPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged"},
	{"AVCFPlayerInterstitialEventJoinCue", "AVCFPlayerInterstitialEventJoinCue"},
	{"AVCFPlayerInterstitialEventLeaveCue", "AVCFPlayerInterstitialEventLeaveCue"},
	{"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey", "AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey"},
	{"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey", "AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey"},
	{"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification", "AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification"},
	{"AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey", "AVCFPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey"},
	{"AVCFPlayerInterstitialEventMonitorCurrentEventDidChangeNotification", "AVCFPlayerInterstitialEventMonitorCurrentEventDidChangeNotification"},
	{"AVCFPlayerInterstitialEventMonitorEventsDidChangeNotification", "AVCFPlayerInterstitialEventMonitorEventsDidChangeNotification"},
	{"AVCFPlayerInterstitialEventNoCue", "AVCFPlayerInterstitialEventNoCue"},
	{"AVCFPlayerIsAirPlayVideoActiveDidChangeNotification", "AVCFPlayerIsAirPlayVideoActiveDidChangeNotification"},
	{"AVCFPlayerIsMutedChangedNotification", "AVCFPlayerIsMutedChangedNotification"},
	{"AVCFPlayerItemAudibleDRMInfoGroupID", "AVCFPlayerItemAudibleDRMInfoGroupID"},
	{"AVCFPlayerItemBecameCurrentNotification", "AVCFPlayerItemBecameCurrentNotification"},
	{"AVCFPlayerItemDidPlayToEndTimeNotification", "AVCFPlayerItemDidPlayToEndTimeNotification"},
	{"AVCFPlayerItemDurationChangedNotification", "AVCFPlayerItemDurationChangedNotification"}, {"AVCFPlayerItemDurationParameter", "CurrentDuration"},
	{"AVCFPlayerItemDurationProperty", "AVCFPlayerItemDuration"},
	{"AVCFPlayerItemExternalProtectionRequiredForPlaybackChanged", "AVCFPlayerItemExternalProtectionRequiredForPlaybackChanged"},
	{"AVCFPlayerItemFailedToBecomeReadyForInspectionErrorKey", "AVCFPlayerItemFailedToBecomeReadyForInspectionErrorKey"},
	{"AVCFPlayerItemFailedToBecomeReadyForInspectionNotification", "AVCFPlayerItemFailedToBecomeReadyForInspectionNotification"},
	{"AVCFPlayerItemFailedToBecomeReadyForPlaybackErrorKey", "AVCFPlayerItemFailedToBecomeReadyForPlaybackErrorKey"},
	{"AVCFPlayerItemFailedToBecomeReadyForPlaybackNotification", "AVCFPlayerItemFailedToBecomeReadyForPlaybackNotification"},
	{"AVCFPlayerItemFailedToPlayToEndTimeErrorKey", "AVCFPlayerItemFailedToPlayToEndTimeErrorKey"},
	{"AVCFPlayerItemFailedToPlayToEndTimeNotification", "AVCFPlayerItemFailedToPlayToEndTimeNotification"},
	{"AVCFPlayerItemGaplessInfoDurationInFramesKey", "AVCFPlayerItemGaplessInfoDurationInFramesKey"},
	{"AVCFPlayerItemGaplessInfoEncodingDelayInFramesKey", "AVCFPlayerItemGaplessInfoEncodingDelayInFramesKey"},
	{"AVCFPlayerItemGaplessInfoEncodingDrainInFramesKey", "AVCFPlayerItemGaplessInfoEncodingDrainInFramesKey"},
	{"AVCFPlayerItemGaplessInfoHeuristicInfoKey", "AVCFPlayerItemGaplessInfoHeuristicInfoKey"},
	{"AVCFPlayerItemGaplessInfoLastPacketsResyncKey", "AVCFPlayerItemGaplessInfoLastPacketsResyncKey"},
	{"AVCFPlayerItemIsPlaybackBufferEmptyChangedNotification", "AVCFPlayerItemIsPlaybackBufferEmptyChangedNotification"},
	{"AVCFPlayerItemIsPlaybackBufferFullChangedNotification", "AVCFPlayerItemIsPlaybackBufferFullChangedNotification"},
	{"AVCFPlayerItemIsPlaybackLikelyToKeepUpChangedNotification", "AVCFPlayerItemIsPlaybackLikelyToKeepUpChangedNotification"},
	{"AVCFPlayerItemLegibleOutputTextStylingResolutionDefault", "AVCFPlayerItemLegibleOutputTextStylingResolutionDefault"},
	{"AVCFPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly", "AVCFPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly"},
	{"AVCFPlayerItemLoadedTimeRangesChangedNotification", "AVCFPlayerItemLoadedTimeRangesChangedNotification"},
	{"AVCFPlayerItemMediaSelectionDidChangeNotification", "AVCFPlayerItemMediaSelectionDidChangeNotification"},
	{"AVCFPlayerItemOverlappedPlaybackDidCompleteNotification", "AVCFPlayerItemOverlappedPlaybackDidCompleteNotification"},
	{"AVCFPlayerItemOverlappedPlaybackWillBeginNotification", "AVCFPlayerItemOverlappedPlaybackWillBeginNotification"},
	{"AVCFPlayerItemPlayerAttachedNotification", "AVCFPlayerItemPlayerAttachedNotification"},
	{"AVCFPlayerItemPresentationSizeChangedNotification", "AVCFPlayerItemPresentationSizeChangedNotification"},
	{"AVCFPlayerItemPresentationSizeParameter", "CurrentDimensions"}, {"AVCFPlayerItemPresentationSizeProperty", "AVCFPlayerItemPresentationSize"},
	{"AVCFPlayerItemSeekDidCancelNotification", "AVCFPlayerItemSeekDidCancelNotification"},
	{"AVCFPlayerItemSeekDidCompleteNotification", "AVCFPlayerItemSeekDidCompleteNotification"},
	{"AVCFPlayerItemSeekableTimeRangesChangedNotification", "AVCFPlayerItemSeekableTimeRangesChangedNotification"},
	{"AVCFPlayerItemSpatialAudioRenderingDidChangeNotification", "AVCFPlayerItemSpatialAudioRenderingDidChangeNotification"},
	{"AVCFPlayerItemStartedPlaybackNotification", "AVCFPlayerItemStartedPlaybackNotification"},
	{"AVCFPlayerItemStatusChangedNotification", "AVCFPlayerItemStatusChangedNotification"}, {"AVCFPlayerItemStatusParameter", "CurrentStatus"},
	{"AVCFPlayerItemStoppedBeingCurrentNotification", "AVCFPlayerItemStoppedBeingCurrentNotification"},
	{"AVCFPlayerItemTimeJumpedNotification", "AVCFPlayerItemTimeJumpedNotification"},
	{"AVCFPlayerItemTimeJumpedOriginatingParticipantKey", "AVCFPlayerItemTimeJumpedOriginatingParticipantKey"},
	{"AVCFPlayerItemTimedMetadataChangedNotification", "AVCFPlayerItemTimedMetadataChangedNotification"},
	{"AVCFPlayerItemTracksChangedNotification", "AVCFPlayerItemTracksChangedNotification"}, {"AVCFPlayerItemTracksParameter", "CurrentTrackIDArray"},
	{"AVCFPlayerItemTracksProperty", "AVCFPlayerItemTracks"},
	{"AVCFPlayerItemWasRemovedFromPlayQueueNotification", "AVCFPlayerItemWasRemovedFromPlayQueueNotification"},
	{"AVCFPlayerLayerIsReadyForDisplayChangedNotification", "AVCFPlayerLayerIsReadyForDisplayChangedNotification"},
	{"AVCFPlayerLayerIsReadyForDisplayStatus", "AVCFPlayerLayerIsReadyForDisplayStatus"},
	{"AVCFPlayerMediaSelectionCriteriaKey", "AVCFPlayerMediaSelectionCriteriaKey"},
	{"AVCFPlayerMediaSelectionCriteriaPreferredCharacteristicsKey", "AVCFPlayerMediaSelectionCriteriaPreferredCharacteristicsKey"},
	{"AVCFPlayerMediaSelectionCriteriaPreferredLanguagesKey", "AVCFPlayerMediaSelectionCriteriaPreferredLanguagesKey"},
	{"AVCFPlayerMediaSelectionCriteriaPremiumCharacteristicsKey", "AVCFPlayerMediaSelectionCriteriaPremiumCharacteristicsKey"},
	{"AVCFPlayerMediaSelectionCriteriaPrincipalCharacteristicsKey", "AVCFPlayerMediaSelectionCriteriaPrincipalCharacteristicsKey"},
	{"AVCFPlayerMultichannelAudioStrategy_MatchMultichannelTrackPreferenceToAudioDevice", "AVCFPlayerMultichannelAudioStrategy_MatchMultichannelTrackPreferenceToAudioDevice"},
	{"AVCFPlayerMultichannelAudioStrategy_PreferAC3ViaExclusivePassthrough", "AVCFPlayerMultichannelAudioStrategy_PreferAC3ViaExclusivePassthrough"},
	{"AVCFPlayerMultichannelAudioStrategy_PreferExclusivePassthrough", "AVCFPlayerMultichannelAudioStrategy_PreferExclusivePassthrough"},
	{"AVCFPlayerMultichannelAudioStrategy_PreferStereo", "AVCFPlayerMultichannelAudioStrategy_PreferStereo"},
	{"AVCFPlayerOptionKey_LoggingIdentifier", "AVCFPlayerOptionKey_LoggingIdentifier"},
	{"AVCFPlayerOptionKey_SupportsAdvanceTimeForOverlappedPlayback", "AVCFPlayerOptionKey_SupportsAdvanceTimeForOverlappedPlayback"},
	{"AVCFPlayerOptionKey_SupportsSpeedRamps", "AVCFPlayerOptionKey_SupportsSpeedRamps"},
	{"AVCFPlayerPlaybackWasInterruptedNotification", "AVCFPlayerPlaybackWasInterruptedNotification"},
	{"AVCFPlayerRateChangedNotification", "AVCFPlayerRateChangedNotification"},
	{"AVCFPlayerRateDidChangeOriginatingParticipantKey", "AVCFPlayerRateDidChangeOriginatingParticipantKey"},
	{"AVCFPlayerStatusChangedNotification", "AVCFPlayerStatusChangedNotification"},
	{"AVCFPlayerVolumeChangedNotification", "AVCFPlayerVolumeChangedNotification"},
	{"AVCFPlayer_FigPlayerProperty_Rate", "AVCFPlayer_FigPlayerProperty_Rate"},
	{"AVCFPropertyListForProxyCreationOption_ReduceMetadataForPhotoLibrary", "AVCFPropertyListForProxyCreationOption_ReduceMetadataForPhotoLibrary"},
	{"AVCFProtectedContentProviderCommon", "AVCFProtectedContentProviderCommon"},
	{"AVCFProtectedContentProviderFairPlay", "AVCFProtectedContentProviderFairPlay"}, {"AVCFSampleRateKey", "AVCFSampleRateKey"},
	{"AVCFStreamingKeyDeliveryContentKeyType", "com.apple.streamingkeydelivery.contentkey"},
	{"AVCFStreamingKeyDeliveryPersistentContentKeyType", "com.apple.streamingkeydelivery.persistentcontentkey"},
	{"AVCFURLAssetAlternativeConfigurationContentProviderKey", "ContentProvider"},
	{"AVCFURLAssetAlternativeConfigurationMediaIdentifierKey", "MediaIdentifier"},
	{"AVCFURLAssetAlternativeConfigurationOptionsKey", "AVCFURLAssetAlternativeConfigurationOptionsKey"},
	{"AVCFURLAssetAlternativeConfigurationServiceIdentifierKey", "ServiceIdentifier"},
	{"AVCFURLAssetAlternativeConfigurationServiceInformationKey", "ServiceInformationKey"},
	{"AVCFURLAssetAlternativeConfigurationServiceInformationSessionIDKey", "QOSSessionID"},
	{"AVCFURLAssetAlternativeConfigurationStorefrontIDKey", "StorefrontID"},
	{"AVCFURLAssetAlternativeConfigurationiTunesServiceMonitoringKey", "iTunesServiceMonitoringKey"}, {"AVCFURLAssetCacheKey", "AVCFURLAssetCacheKey"},
	{"AVCFURLAssetDownloadDestinationURLKey", "AssetDownloadDestinationURLKey"}, {"AVCFURLAssetHeaderFieldsKey", "AVCFURLAssetHeaderFieldsKey"},
	{"AVCFURLAssetInheritURIQueryComponentFromReferencingURIKey", "AVCFURLAssetInheritURIQueryComponentFromReferencingURIKey"},
	{"AVCFURLAssetInitialPreloadedPlaylistKey", "AVCFURLAssetInitialPreloadedPlaylistKey"},
	{"AVCFURLAssetOptionKey_LoggingIdentifier", "LoggingIdentifier"},
	{"AVCFURLAssetPlayabilityValidationPropertyListKey", "AssetPlayabilityValidationPropertyList"},
	{"AVCFURLAssetPreferPreciseDurationAndTimingKey", "AssetPreferPreciseDurationAndTiming"},
	{"AVCFURLAssetPrimarySessionIdentifierKey", "AVCFURLAssetPrimarySessionIdentifierKey"},
	{"AVCFURLAssetProtectedContentSupportStorageURLKey", "AssetProtectedContentSupportStorageURLKey"},
	{"AVCFURLAssetPurchaseBundleKey", "AssetPurchaseBundleKey"}, {"AVCFURLAssetReferenceRestrictionsKey", "AssetReferenceRestrictionsKey"},
	{"AVCFURLAssetResolvedURLKey", "AssetResolvedURLKey"},
	{"AVCFURLAssetShouldMatchDataInCacheByURLPathComponentOnlyKey", "AVCFURLAssetShouldMatchDataInCacheByURLPathComponentOnlyKey"},
	{"AVCFURLAssetShouldMatchDataInCacheByURLWithoutQueryComponentKey", "AVCFURLAssetShouldMatchDataInCacheByURLWithoutQueryComponentKey"},
	{"AVCFURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey", "AVCFURLAssetShouldPrepareToOptimizeForExclusivePlaybackKey"},
	{"AVCFURLAssetiTunesStoreContentAlternateContentInfoAssetURLStringKey", "AVCFURLAssetiTunesStoreContentAlternateContentInfoAssetURLStringKey"},
	{"AVCFURLAssetiTunesStoreContentAlternateContentInfoKey", "AVCFURLAssetiTunesStoreContentAlternateContentInfoKey"},
	{"AVCFURLAssetiTunesStoreContentDSIDKey", "AVCFURLAssetiTunesStoreContentDSIDKey"},
	{"AVCFURLAssetiTunesStoreContentDownloadParametersKey", "AVCFURLAssetiTunesStoreContentDownloadParametersKey"},
	{"AVCFURLAssetiTunesStoreContentHLSAssetURLStringKey", "AVCFURLAssetiTunesStoreContentHLSAssetURLStringKey"},
	{"AVCFURLAssetiTunesStoreContentIDKey", "AVCFURLAssetiTunesStoreContentIDKey"},
	{"AVCFURLAssetiTunesStoreContentInfoKey", "AVCFURLAssetiTunesStoreContentInfoKey"},
	{"AVCFURLAssetiTunesStoreContentPurchasedMediaKindKey", "AVCFURLAssetiTunesStoreContentPurchasedMediaKindKey"},
	{"AVCFURLAssetiTunesStoreContentRentalIDKey", "AVCFURLAssetiTunesStoreContentRentalIDKey"},
	{"AVCFURLAssetiTunesStoreContentTypeKey", "AVCFURLAssetiTunesStoreContentTypeKey"},
	{"AVCFURLAssetiTunesStoreContentUserAgentKey", "AVCFURLAssetiTunesStoreContentUserAgentKey"},
	{"AVCFVideoFrameRateConversionAlgorithmFast", "AVCFVideoFrameRateConversionAlgorithmFast"},
	{"AVCFVideoFrameRateConversionAlgorithmPrecise", "AVCFVideoFrameRateConversionAlgorithmPrecise"},
	{"AVFoundationCFBundleIdentifier", "com.apple.avfoundationcf"}, {"AVFoundationCFErrorDomain", "AVFoundationCFErrorDomain"},
	{"kAIGRequestKey_RequestID", "RequestID"}, {"kAVCFMediaComputeOperationType_Repackage", "kAVCFMediaComputeOperationType_Repackage"},
	{"kAVCFMediaComputeOperationType_Transcode", "kAVCFMediaComputeOperationType_Transcode"},
	{"kAVCFMediaComputeOperation_Preset_DTP_1280", "kAVCFMediaComputeOperation_Preset_DTP_1280"},
	{"kAVCFMediaComputeOperation_Preset_DTP_1920", "kAVCFMediaComputeOperation_Preset_DTP_1920"},
	{"kAVCFMediaComputeOperation_Preset_DTP_3840", "kAVCFMediaComputeOperation_Preset_DTP_3840"},
	{"kAVCFMediaComputeOperation_Preset_DTP_480", "kAVCFMediaComputeOperation_Preset_DTP_480"},
	{"kAVCFMediaComputeOperation_Preset_DTP_640", "kAVCFMediaComputeOperation_Preset_DTP_640"},
	{"kAVCFMediaComputeOperation_Preset_DTP_960", "kAVCFMediaComputeOperation_Preset_DTP_960"},
	{"kAVCFMediaComputeOperation_Preset_HEIF_Medium", "kAVCFMediaComputeOperation_Preset_HEIF_Medium"},
	{"kAVCFMediaComputeOperation_Preset_ICPLAux", "kAVCFMediaComputeOperation_Preset_ICPLAux"},
	{"kAVCFMediaComputeOperation_Preset_ICPLAuxHD", "kAVCFMediaComputeOperation_Preset_ICPLAuxHD"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1080", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1080"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1080WithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1080WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_126", "kAVCFMediaComputeOperation_Preset_IFrameTrack_126"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_126WithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_126WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiView", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiViewWithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1280_720_MultiViewWithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1440_1440_MultiView", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1440_1440_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1440p", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1440p"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiView", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiViewWithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1080_MultiViewWithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1920_MultiView", "kAVCFMediaComputeOperation_Preset_IFrameTrack_1920_1920_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_2160", "kAVCFMediaComputeOperation_Preset_IFrameTrack_2160"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_2160WithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_2160WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_480", "kAVCFMediaComputeOperation_Preset_IFrameTrack_480"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_480WithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_480WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_480p", "kAVCFMediaComputeOperation_Preset_IFrameTrack_480p"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_720", "kAVCFMediaComputeOperation_Preset_IFrameTrack_720"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_720WithHDR", "kAVCFMediaComputeOperation_Preset_IFrameTrack_720WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_960_960_MultiView", "kAVCFMediaComputeOperation_Preset_IFrameTrack_960_960_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_IFrameTrack_960p", "kAVCFMediaComputeOperation_Preset_IFrameTrack_960p"},
	{"kAVCFMediaComputeOperation_Preset_JPEG_Medium", "kAVCFMediaComputeOperation_Preset_JPEG_Medium"},
	{"kAVCFMediaComputeOperation_Preset_Original", "kAVCFMediaComputeOperation_Preset_Original"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_120WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_60WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiView", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiViewWithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1280_720_MultiViewWithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1440_1440", "kAVCFMediaComputeOperation_Preset_fMP4_1440_1440"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1440_1440_MultiView", "kAVCFMediaComputeOperation_Preset_fMP4_1440_1440_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_120WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_60WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiView", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHigh", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHigh"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHighWithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewHighWithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewWithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1080_MultiViewWithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_1920_1920_MultiView", "kAVCFMediaComputeOperation_Preset_fMP4_1920_1920_MultiView"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160", "kAVCFMediaComputeOperation_Preset_fMP4_3840_2160"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_3840_2160WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60", "kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_3840_2160_60WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_480_480", "kAVCFMediaComputeOperation_Preset_fMP4_480_480"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360", "kAVCFMediaComputeOperation_Preset_fMP4_640_360"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_640_360WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60", "kAVCFMediaComputeOperation_Preset_fMP4_640_360_60"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_640_360_60WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360_60_720pBitrate", "kAVCFMediaComputeOperation_Preset_fMP4_640_360_60_720pBitrate"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_640_360_720pBitrate", "kAVCFMediaComputeOperation_Preset_fMP4_640_360_720pBitrate"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480", "kAVCFMediaComputeOperation_Preset_fMP4_854_480"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_854_480WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60", "kAVCFMediaComputeOperation_Preset_fMP4_854_480_60"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60WithHDR", "kAVCFMediaComputeOperation_Preset_fMP4_854_480_60WithHDR"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480_60_720pBitrate", "kAVCFMediaComputeOperation_Preset_fMP4_854_480_60_720pBitrate"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_854_480_720pBitrate", "kAVCFMediaComputeOperation_Preset_fMP4_854_480_720pBitrate"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_960_960", "kAVCFMediaComputeOperation_Preset_fMP4_960_960"},
	{"kAVCFMediaComputeOperation_Preset_fMP4_960_960_MultiView", "kAVCFMediaComputeOperation_Preset_fMP4_960_960_MultiView"},
	{"kAVCFMediaComputeOperation_Repackage_AudioFormat", "kAVCFMediaComputeOperation_Repackage_AudioFormat"},
	{"kAVCFMediaComputeOperation_Repackage_fMP4Segment", "kAVCFMediaComputeOperation_Repackage_fMP4Segment"},
	{"kAVCFMediaComputeRequest_Option_LogSuffix_Key", "kAVCFMediaComputeRequest_Option_LogSuffix_Key"},
	{"kAVCFMediaComputeRequest_Option_OmitSceneLuminanceTrack", "kAVCFMediaComputeRequest_Option_OmitSceneLuminanceTrack"},
	{"kAVCFMediaComputeRequest_Option_fMP4ExpectedTargetDuration", "kAVCFMediaComputeRequest_Option_fMP4ExpectedTargetDuration"},
	{"kAVCFMediaComputeRequest_Option_fMP4RequestMaximunResolutionPreset", "kAVCFMediaComputeRequest_Option_fMP4RequestMaximunResolutionPreset"},
	{"kAVCFMediaComputeRequest_RecoverableError_Key", "kAVCFMediaComputeRequest_RecoverableError_Key"},
	{"kAVCFMediaComputeSettingsKey_DTP", "kAVCFMediaComputeSettingsKey_DTP"},
	{"kAVCFMediaComputeSettingsKey_Height", "kAVCFMediaComputeSettingsKey_Height"},
	{"kAVCFMediaComputeSettingsKey_IFrameTrack", "kAVCFMediaComputeSettingsKey_IFrameTrack"},
	{"kAVCFMediaComputeSettingsKey_MaxFrameRate", "kAVCFMediaComputeSettingsKey_MaxFrameRate"},
	{"kAVCFMediaComputeSettingsKey_MultiView", "kAVCFMediaComputeSettingsKey_MultiView"},
	{"kAVCFMediaComputeSettingsKey_SDR", "kAVCFMediaComputeSettingsKey_SDR"},
	{"kAVCFMediaComputeSettingsKey_VideoAverageBitRate", "kAVCFMediaComputeSettingsKey_VideoAverageBitRate"},
	{"kAVCFMediaComputeSettingsKey_Width", "kAVCFMediaComputeSettingsKey_Width"},
};

static const char *const kFunctions[] = {
	"AVCFAggregateAssetDownloadSessionCopyError", "AVCFAggregateAssetDownloadSessionCopyLoadedTimeRangesForMediaSelection",
	"AVCFAggregateAssetDownloadSessionCreateWithAsset", "AVCFAggregateAssetDownloadSessionGetDownloadStatus", "AVCFAggregateAssetDownloadSessionGetTypeID",
	"AVCFAggregateAssetDownloadSessionLoadMetadata", "AVCFAggregateAssetDownloadSessionPause", "AVCFAggregateAssetDownloadSessionStart",
	"AVCFAggregateAssetDownloadSessionStop", "AVCFAssetCacheCopyAllKeys", "AVCFAssetCacheCopyDefaultCache",
	"AVCFAssetCacheCopyMediaSelectionOptionsInMediaSelectionGroup", "AVCFAssetCacheCopyURL", "AVCFAssetCacheCreateWithAsset",
	"AVCFAssetCacheCreateWithURL", "AVCFAssetCacheGetCurrentSize", "AVCFAssetCacheGetMaxEntrySize", "AVCFAssetCacheGetMaxSize",
	"AVCFAssetCacheGetSizeOfEntryForKey", "AVCFAssetCacheGetTypeID", "AVCFAssetCacheIsPlayableOffline", "AVCFAssetCacheRemoveEntryForKey",
	"AVCFAssetCacheSetMaxEntrySize", "AVCFAssetCacheSetMaxSize", "AVCFAssetCancelLoading", "AVCFAssetCopyAssetTrackWithTrackID",
	"AVCFAssetCopyAssetTracks", "AVCFAssetCopyAudioAlternatesTrackGroup", "AVCFAssetCopyAvailableChapterLocales",
	"AVCFAssetCopyAvailableMediaCharacteristicsWithMediaSelectionOptions", "AVCFAssetCopyAvailableMetadataFormats",
	"AVCFAssetCopyAvailableVideoDynamicRanges", "AVCFAssetCopyChapterMetadataGroupsWithTitleLocale", "AVCFAssetCopyCommonMetadata",
	"AVCFAssetCopyCreationDate", "AVCFAssetCopyLyrics", "AVCFAssetCopyMetadataForFormat", "AVCFAssetCopyPropertyListForProxy", "AVCFAssetCopyResolvedURL",
	"AVCFAssetCopySubtitleAlternatesTrackGroup", "AVCFAssetCopyTrackGroups", "AVCFAssetCopyTracksWithMediaCharacteristic",
	"AVCFAssetCopyTracksWithMediaType", "AVCFAssetCreatePropertyListForProxyWithOptions", "AVCFAssetCreateProxyWithPropertyList",
	"AVCFAssetCreateWithByteStreamAndOptions", "AVCFAssetExportSessionCancelExport", "AVCFAssetExportSessionCopyError",
	"AVCFAssetExportSessionCopyMetadata", "AVCFAssetExportSessionCopyMetadataItemFilter", "AVCFAssetExportSessionCopyOutputFileType",
	"AVCFAssetExportSessionCopyOutputURL", "AVCFAssetExportSessionCopyPresetName", "AVCFAssetExportSessionCopySupportedFileTypes",
	"AVCFAssetExportSessionCreateWithAssetAndPreset", "AVCFAssetExportSessionExportAsynchronouslyWithCompletionCallback",
	"AVCFAssetExportSessionGetAudioMix", "AVCFAssetExportSessionGetClassID", "AVCFAssetExportSessionGetProgress", "AVCFAssetExportSessionGetStatus",
	"AVCFAssetExportSessionGetTimeRange", "AVCFAssetExportSessionGetTypeID", "AVCFAssetExportSessionGetVideoFrameRateConversionAlgorithm",
	"AVCFAssetExportSessionSetAudioMix", "AVCFAssetExportSessionSetMetadata", "AVCFAssetExportSessionSetMetadataItemFilter",
	"AVCFAssetExportSessionSetOutputFileType", "AVCFAssetExportSessionSetOutputURL", "AVCFAssetExportSessionSetTimeRange",
	"AVCFAssetExportSessionSetUsesHardwareVideoEncoderIfAvailable", "AVCFAssetExportSessionSetVideoFrameRateConversionAlgorithm",
	"AVCFAssetExportSessionUsesHardwareVideoEncoderIfAvailable", "AVCFAssetGetDuration", "AVCFAssetGetMaximumVideoResolution", "AVCFAssetGetNaturalSize",
	"AVCFAssetGetPreferredRate", "AVCFAssetGetPreferredTransform", "AVCFAssetGetSelectionGroupForMediaCharacteristic",
	"AVCFAssetGetStatusOfValueForProperty", "AVCFAssetGetTypeID", "AVCFAssetHasCompressedMovieAtom", "AVCFAssetHasProtectedContent",
	"AVCFAssetImageGeneratorAppliesPreferredTrackTransform", "AVCFAssetImageGeneratorCancelAllCGImageGeneration",
	"AVCFAssetImageGeneratorCopyCGImageAtTime", "AVCFAssetImageGeneratorCreateWithAsset", "AVCFAssetImageGeneratorGenerateCGImagesAsynchronouslyForTimes",
	"AVCFAssetImageGeneratorGetApertureMode", "AVCFAssetImageGeneratorGetMaximumSize", "AVCFAssetImageGeneratorGetRequestedTimeToleranceAfter",
	"AVCFAssetImageGeneratorGetRequestedTimeToleranceBefore", "AVCFAssetImageGeneratorGetTypeID", "AVCFAssetImageGeneratorSetApertureMode",
	"AVCFAssetImageGeneratorSetAppliesPreferredTrackTransform", "AVCFAssetImageGeneratorSetMaximumSize",
	"AVCFAssetImageGeneratorSetRequestedTimeToleranceAfter", "AVCFAssetImageGeneratorSetRequestedTimeToleranceBefore", "AVCFAssetIsExportable",
	"AVCFAssetIsPlayable", "AVCFAssetIsProxy", "AVCFAssetIsReadable", "AVCFAssetLoadValuesAsynchronouslyForProperties",
	"AVCFAssetProvidesPreciseDurationAndTiming", "AVCFAssetReaderAddOutput", "AVCFAssetReaderAudioMixOutputCreateWithOutputSettings",
	"AVCFAssetReaderCanAddOutput", "AVCFAssetReaderCancelReading", "AVCFAssetReaderCopyAsset", "AVCFAssetReaderCopyError", "AVCFAssetReaderCopyOutputs",
	"AVCFAssetReaderCreateWithAsset", "AVCFAssetReaderGetStatus", "AVCFAssetReaderGetTimeRange", "AVCFAssetReaderGetTypeID",
	"AVCFAssetReaderOutputCopyMediaType", "AVCFAssetReaderOutputCopyNextSampleBuffer", "AVCFAssetReaderOutputCopyOutputSettings",
	"AVCFAssetReaderOutputCopyTrack", "AVCFAssetReaderOutputCopyTracks", "AVCFAssetReaderOutputGetTypeID", "AVCFAssetReaderSetTimeRange",
	"AVCFAssetReaderStartReading", "AVCFAssetReaderTrackOutputCreateWithOutputSettings", "AVCFAssetResourceLoaderGetCallbackQueue",
	"AVCFAssetResourceLoaderGetTypeID", "AVCFAssetResourceLoaderSetCallbacks", "AVCFAssetResourceLoadingRequestCopyRenewalDate",
	"AVCFAssetResourceLoadingRequestCreateStreamingContentKeyRequestDataForApp", "AVCFAssetResourceLoadingRequestFinishLoadingWithError",
	"AVCFAssetResourceLoadingRequestFinishLoadingWithResponse", "AVCFAssetResourceLoadingRequestGetTypeID", "AVCFAssetResourceLoadingRequestGetURLRequest",
	"AVCFAssetResourceLoadingRequestIsFinished", "AVCFAssetResourceLoadingRequestSetRenewalDate", "AVCFAssetShouldPrepareToOptimizeForExclusivePlayback",
	"AVCFAssetTrackCopyAsset", "AVCFAssetTrackCopyAvailableMetadataFormats", "AVCFAssetTrackCopyCommonMetadata", "AVCFAssetTrackCopyExtendedLanguageTag",
	"AVCFAssetTrackCopyFormatDescriptions", "AVCFAssetTrackCopyLanguageCode", "AVCFAssetTrackCopyMetadataForFormat", "AVCFAssetTrackGetEstimatedDataRate",
	"AVCFAssetTrackGetMediaType", "AVCFAssetTrackGetNaturalSize", "AVCFAssetTrackGetNaturalTimeScale", "AVCFAssetTrackGetNominalFrameRate",
	"AVCFAssetTrackGetNonDroppableFrameRate", "AVCFAssetTrackGetPreferredTransform", "AVCFAssetTrackGetStatusOfValueForProperty",
	"AVCFAssetTrackGetTimeRange", "AVCFAssetTrackGetTotalSampleDataLength", "AVCFAssetTrackGetTrackID", "AVCFAssetTrackGetUneditedSampleCount",
	"AVCFAssetTrackGroupCreateWithAssetAndTrackIDs", "AVCFAssetTrackHasMediaCharacteristic", "AVCFAssetTrackIsEnabled",
	"AVCFAssetTrackIsExcludedFromAutoselectionInTrackGroup", "AVCFAssetTrackIsFrameReorderingRequired", "AVCFAssetTrackIsPlayable",
	"AVCFAssetTrackIsSelfContained", "AVCFAssetTrackLoadValuesAsynchronouslyForProperties", "AVCFAssetTrackSetPreferredTransform",
	"AVCFAudioMixCreateMutable", "AVCFAudioMixEffectGetTypeID", "AVCFAudioMixGetInputParameters", "AVCFAudioMixGetTypeID",
	"AVCFAudioMixInputParametersAddEffect", "AVCFAudioMixInputParametersCopyEffects", "AVCFAudioMixInputParametersCreateMutableForCrossFadeWithTrack",
	"AVCFAudioMixInputParametersCreateMutableWithTrack", "AVCFAudioMixInputParametersGetAudioTapProcessor",
	"AVCFAudioMixInputParametersGetAudioTimePitchAlgorithm", "AVCFAudioMixInputParametersGetTypeID", "AVCFAudioMixInputParametersGetVolumeRamp",
	"AVCFAudioMixInputParametersGetVolumeRampWithMode", "AVCFAudioMixInputParametersRemoveAllEffects", "AVCFAudioMixInputParametersRemoveEffect",
	"AVCFAudioMixInputParametersSetAudioTapProcessor", "AVCFAudioMixInputParametersSetAudioTimePitchAlgorithm", "AVCFAudioMixInputParametersSetVolume",
	"AVCFAudioMixInputParametersSetVolumeRamp", "AVCFAudioMixInputParametersSetVolumeRampWithMode", "AVCFAudioMixProcessingEffectCopyDSPGraphText",
	"AVCFAudioMixProcessingEffectCopyIdentifier", "AVCFAudioMixProcessingEffectCopyParametersScheduled", "AVCFAudioMixProcessingEffectCopyProperties",
	"AVCFAudioMixProcessingEffectCreateWithDSPGraphTextAndScheduledParameterEvents", "AVCFAudioMixProcessingEffectGetTypeID",
	"AVCFAudioMixProcessingEffectParameterCopyAsDictionary", "AVCFAudioMixProcessingEffectParameterMakeFromDictionary",
	"AVCFAudioMixProcessingEffectScheduledParameterEventCreate", "AVCFAudioMixProcessingEffectScheduledParameterEventCreateWithCFParameters",
	"AVCFAudioMixProcessingEffectScheduledParameterEventGetTypeID", "AVCFAudioMixSetInputParameters", "AVCFAudioTimePitchAlgorithmIsValid",
	"AVCFCompositionCreateMutable", "AVCFCompositionGetTypeID", "AVCFContentKeyRequest_CanProvidePersistableKey", "AVCFContentKeyRequest_CopyError",
	"AVCFContentKeyRequest_CopyIdentifier", "AVCFContentKeyRequest_CopyOptions", "AVCFContentKeyRequest_CreatePersistableKey",
	"AVCFContentKeyRequest_GetStatus", "AVCFContentKeyRequest_GetTypeID", "AVCFContentKeyRequest_MakeKeyRequestData",
	"AVCFContentKeyRequest_ProcessKeyResponse", "AVCFContentKeyRequest_ProcessKeyResponseError",
	"AVCFContentKeyRequest_RespondByRequestingPersistableKeyRequest", "AVCFContentKeyResponse_CreateWithFairPlayKeyResponseData",
	"AVCFContentKeyResponse_GetTypeID", "AVCFContentKeySession_AddRecipient", "AVCFContentKeySession_CopyRecipients",
	"AVCFContentKeySession_CreateWithCallbacks", "AVCFContentKeySession_Expire", "AVCFContentKeySession_GetCallbackQueue",
	"AVCFContentKeySession_GetTypeID", "AVCFContentKeySession_InvalidateAllPersistableKeys", "AVCFContentKeySession_InvalidatePersistableKey",
	"AVCFContentKeySession_MakeSecureTokenForExpirationDate", "AVCFContentKeySession_ProcessKeyRequest", "AVCFContentKeySession_RemoveRecipient",
	"AVCFContentKeySession_RenewExpiringResponseData", "AVCFCoordinatedPlaybackParticipant_CopyPlaybackSuspensionReasons",
	"AVCFCoordinatedPlaybackParticipant_CopyUUID", "AVCFCoordinatedPlaybackParticipant_GetTypeID", "AVCFCoordinatedPlaybackParticipant_IsReadyToPlay",
	"AVCFCoordinatedPlaybackSuspension_CopyBeginDate", "AVCFCoordinatedPlaybackSuspension_CopyReason", "AVCFCoordinatedPlaybackSuspension_End",
	"AVCFCoordinatedPlaybackSuspension_EndProposingNewTime", "AVCFCoordinatedPlaybackSuspension_GetFigSuspension",
	"AVCFCoordinatedPlaybackSuspension_GetTypeID", "AVCFCreateLocalizedError", "AVCFCreateLocalizedErrorWithUnderlyingOSStatus",
	"AVCFDateRangeMetadataGroupCopyClassifyingLabel", "AVCFDateRangeMetadataGroupCopyEndDate", "AVCFDateRangeMetadataGroupCopyItems",
	"AVCFDateRangeMetadataGroupCopyStartDate", "AVCFDateRangeMetadataGroupCopyUniqueID", "AVCFDateRangeMetadataGroupGetTypeID",
	"AVCFExternalProtectionMonitorGetExternalProtectionState", "AVCFExternalProtectionMonitorGetSharedMonitor", "AVCFLoggingIdentifier_Create",
	"AVCFLoggingIdentifier_CreateDerivedIdentifier", "AVCFLoggingIdentifier_CreateForAsset", "AVCFLoggingIdentifier_CreateForPlayer",
	"AVCFLoggingIdentifier_GetTypeID", "AVCFLoggingIdentifier_Get_Name", "AVCFLoggingIdentifier_Get_cName", "AVCFMediaComputeCopySettingsForPreset",
	"AVCFMediaComputeRequest_Cancel", "AVCFMediaComputeRequest_CopyAsset", "AVCFMediaComputeRequest_CopySyncFrameAlignedTimeRanges",
	"AVCFMediaComputeRequest_Create", "AVCFMediaComputeRequest_CreateWithAsset", "AVCFMediaComputeRequest_GetPriority",
	"AVCFMediaComputeRequest_GetProgress", "AVCFMediaComputeRequest_GetState", "AVCFMediaComputeRequest_GetTypeID", "AVCFMediaComputeRequest_Resume",
	"AVCFMediaComputeRequest_SetPriority", "AVCFMediaComputeRequest_Start", "AVCFMediaComputeRequest_Suspend",
	"AVCFMediaCompute_CreateDestinationByteStream", "AVCFMediaCompute_CreateIFrameDestinationByteStream", "AVCFMediaCompute_CreateSourceByteStream",
	"AVCFMediaSelectionCopyOptionsFromArrayFilteredAndSortedAccordingToPreferredLanguages", "AVCFMediaSelectionCopyOptionsFromArrayWithLocale",
	"AVCFMediaSelectionCopyOptionsFromArrayWithMediaCharacteristics", "AVCFMediaSelectionCopyOptionsFromArrayWithoutMediaCharacteristics",
	"AVCFMediaSelectionCopyPlayableOptionsFromArray", "AVCFMediaSelectionCopySelectedMediaOptionInMediaSelectionGroup",
	"AVCFMediaSelectionCreateMutableCopy", "AVCFMediaSelectionCriteriaCreateFigDictionary", "AVCFMediaSelectionCriteriaCreateWithFigDictionary",
	"AVCFMediaSelectionCriteriaGetFigMediaCharacteristicWithMediaCharacteristic", "AVCFMediaSelectionGetTypeID",
	"AVCFMediaSelectionGroupAllowsEmptySelection", "AVCFMediaSelectionGroupCreateWithAssetAndDictionary", "AVCFMediaSelectionGroupGetDefaultOption",
	"AVCFMediaSelectionGroupGetOptionWithPropertyList", "AVCFMediaSelectionGroupGetOptions", "AVCFMediaSelectionGroupGetTypeID",
	"AVCFMediaSelectionMediaSelectionCriteriaCanBeAppliedAutomatically", "AVCFMediaSelectionOptionCopyAvailableMetadataFormats",
	"AVCFMediaSelectionOptionCopyCommonMetadata", "AVCFMediaSelectionOptionCopyDisplayNameWithLocale", "AVCFMediaSelectionOptionCopyLocale",
	"AVCFMediaSelectionOptionCopyMediaSubTypes", "AVCFMediaSelectionOptionCopyMetadataForFormat", "AVCFMediaSelectionOptionCopyPropertyList",
	"AVCFMediaSelectionOptionGetAssociatedOptionInGroup", "AVCFMediaSelectionOptionGetExtendedLanguageTag", "AVCFMediaSelectionOptionGetFallbackIDs",
	"AVCFMediaSelectionOptionGetMediaCharacteristics", "AVCFMediaSelectionOptionGetMediaType", "AVCFMediaSelectionOptionGetOptionID",
	"AVCFMediaSelectionOptionGetTypeID", "AVCFMediaSelectionOptionHasMediaCharacteristic", "AVCFMediaSelectionOptionIsPlayable",
	"AVCFMediaSelectionSelectMediaOptionInMediaSelectionGroup", "AVCFMetadataItemCancelLoading", "AVCFMetadataItemCopyCommonKey",
	"AVCFMetadataItemCopyDataType", "AVCFMetadataItemCopyDataTypeNameSpace", "AVCFMetadataItemCopyDataValue", "AVCFMetadataItemCopyDateValue",
	"AVCFMetadataItemCopyExtraAttributes", "AVCFMetadataItemCopyItemsFilteredByMetadataItemFilter", "AVCFMetadataItemCopyItemsWithKeyAndKeySpace",
	"AVCFMetadataItemCopyItemsWithLocale", "AVCFMetadataItemCopyKey", "AVCFMetadataItemCopyKeySpace", "AVCFMetadataItemCopyLocale",
	"AVCFMetadataItemCopyNumberValue", "AVCFMetadataItemCopyStringValue", "AVCFMetadataItemCopyValue", "AVCFMetadataItemCreateMutable",
	"AVCFMetadataItemCreateMutableCopy", "AVCFMetadataItemFilterCreateForSharing", "AVCFMetadataItemFilterGetTypeID", "AVCFMetadataItemGetDuration",
	"AVCFMetadataItemGetStatusOfValueForProperty", "AVCFMetadataItemGetTime", "AVCFMetadataItemGetTypeID",
	"AVCFMetadataItemLoadValuesAsynchronouslyForProperties", "AVCFMetadataItemSetDuration", "AVCFMetadataItemSetExtraAttributes", "AVCFMetadataItemSetKey",
	"AVCFMetadataItemSetKeySpace", "AVCFMetadataItemSetLocale", "AVCFMetadataItemSetTime", "AVCFMetadataItemSetValue",
	"AVCFMutableCompositionInsertTimeRange", "AVCFMutableCompositionScaleTimeRange", "AVCFMutableMetadataItemGetTypeID",
	"AVCFPlaybackCoordinator_CopyOtherPlaybackParticipants", "AVCFPlaybackCoordinator_CopyPlaybackSuspensionReasons",
	"AVCFPlaybackCoordinator_CopySuspensionReasonsThatTriggerWaiting", "AVCFPlaybackCoordinator_CopyTrackedTransportControlState",
	"AVCFPlaybackCoordinator_CreateSuspensionForReason", "AVCFPlaybackCoordinator_ExpectedItemTime", "AVCFPlaybackCoordinator_GetMedium_Callbacks",
	"AVCFPlaybackCoordinator_GetParticipantLimitForWaitingOutSuspensions", "AVCFPlaybackCoordinator_GetPauseSnapsToMediaTimeOfOriginator",
	"AVCFPlaybackCoordinator_GetTypeID", "AVCFPlaybackCoordinator_HandleNewParticipantStateDictionary",
	"AVCFPlaybackCoordinator_HandleNewTransportControlState", "AVCFPlaybackCoordinator_HandleRemovalOfParticipant",
	"AVCFPlaybackCoordinator_HandleReplacementParticipantStateDictionaries", "AVCFPlaybackCoordinator_SetMedium_Callbacks",
	"AVCFPlaybackCoordinator_SetParticipantLimitForWaitingOutSuspensions", "AVCFPlaybackCoordinator_SetPauseSnapsToMediaTimeOfOriginator",
	"AVCFPlaybackCoordinator_SetSuspensionReasonsThatTriggerWaiting", "AVCFPlayerAddLayer", "AVCFPlayerAllowsAirPlayVideoWhileExternalScreenIsActive",
	"AVCFPlayerAppliesMediaSelectionCriteriaAutomatically", "AVCFPlayerCanOverlapPlaybackBetweenPlayerItems", "AVCFPlayerCopyAudioDeviceUID",
	"AVCFPlayerCopyCurrentItem", "AVCFPlayerCopyDisplaysUsedForPlayback", "AVCFPlayerCopyMediaSelectionCriteriaForMediaCharacteristic",
	"AVCFPlayerCopyMultichannelAudioStrategy", "AVCFPlayerCopyPerformanceDictionary", "AVCFPlayerCreateBoundaryTimeObserverForTimes",
	"AVCFPlayerCreatePeriodicTimeObserverForInterval", "AVCFPlayerCreateWithPlayerItemAndOptions", "AVCFPlayerCreateWithURLAndOptions",
	"AVCFPlayerEligibleForHDRPlayback", "AVCFPlayerGetActionAtItemEnd", "AVCFPlayerGetAirPlayLocalPlaybackVolume",
	"AVCFPlayerGetAllowsLegibleFallbackForAllAudibleMediaSelections", "AVCFPlayerGetAudioSessionPlaybackMode", "AVCFPlayerGetCurrentTime",
	"AVCFPlayerGetExternalPlaybackInterstitialSchedulingStrategy", "AVCFPlayerGetExternalProtectionStatus", "AVCFPlayerGetNotificationQueue",
	"AVCFPlayerGetPreventDisplaySleepDuringVideoPlayback", "AVCFPlayerGetRate", "AVCFPlayerGetStatus",
	"AVCFPlayerGetSupportsAdvanceTimeForOverlappedPlayback", "AVCFPlayerGetTypeID", "AVCFPlayerGetVolume",
	"AVCFPlayerInterstitialEventMonitor_Copy_CurrentEvent", "AVCFPlayerInterstitialEventMonitor_Copy_Events",
	"AVCFPlayerInterstitialEventMonitor_Copy_InterstitialPlayer", "AVCFPlayerInterstitialEventMonitor_Copy_PrimaryPlayer",
	"AVCFPlayerInterstitialEventMonitor_Create", "AVCFPlayerInterstitialEventMonitor_GetTypeID", "AVCFPlayerInterstitialEvent_Copy_AssetListResponse",
	"AVCFPlayerInterstitialEvent_Copy_Cue", "AVCFPlayerInterstitialEvent_Copy_Date", "AVCFPlayerInterstitialEvent_Copy_PrimaryItem",
	"AVCFPlayerInterstitialEvent_Copy_UserDefinedAttributes", "AVCFPlayerInterstitialEvent_GetTypeID",
	"AVCFPlayerInterstitialEvent_Get_AlignsResumptionWithPrimarySegmentBoundary", "AVCFPlayerInterstitialEvent_Get_AlignsStartWithPrimarySegmentBoundary",
	"AVCFPlayerInterstitialEvent_Get_ContentMayVary", "AVCFPlayerInterstitialEvent_Get_PlayoutLimit", "AVCFPlayerInterstitialEvent_Get_Restrictions",
	"AVCFPlayerInterstitialEvent_Get_ResumptionOffset", "AVCFPlayerInterstitialEvent_Get_SupplementsPrimaryContent",
	"AVCFPlayerInterstitialEvent_Get_Time", "AVCFPlayerInterstitialEvent_Get_TimelineOccupancy", "AVCFPlayerInterstitialEvent_Get_WillPlayOnce",
	"AVCFPlayerIsAirPlayLocalPlaybackEnabled", "AVCFPlayerIsAirPlayVideoAllowed", "AVCFPlayerIsAirPlayVideoAllowedWhileExternalScreenIsActive",
	"AVCFPlayerIsClosedCaptionDisplayEnabled", "AVCFPlayerIsExclusiveAudioDevicePassthroughActive", "AVCFPlayerIsExternalPlaybackActive",
	"AVCFPlayerIsMuted", "AVCFPlayerItemAddOutput", "AVCFPlayerItemCancelPendingSeeks", "AVCFPlayerItemCopyCurrentDate",
	"AVCFPlayerItemCopyCurrentStableVariantID", "AVCFPlayerItemCopyFigPlaybackItem", "AVCFPlayerItemCopyGaplessInfo", "AVCFPlayerItemCopyLoadedTimeRanges",
	"AVCFPlayerItemCopyLoudnessInfo", "AVCFPlayerItemCopyMediaKind", "AVCFPlayerItemCopyOutputs", "AVCFPlayerItemCopySeekableTimeRanges",
	"AVCFPlayerItemCopySpeedRamp", "AVCFPlayerItemCopyTemplatePlayerItem", "AVCFPlayerItemCopyTimedMetadata", "AVCFPlayerItemCopyTracks",
	"AVCFPlayerItemCreateWithAsset", "AVCFPlayerItemCreateWithURL", "AVCFPlayerItemGetAdvanceTimeForOverlappedPlayback",
	"AVCFPlayerItemGetAllowedAudioSpatializationFormats", "AVCFPlayerItemGetAsset", "AVCFPlayerItemGetAudioMix", "AVCFPlayerItemGetAudioTapProcessor",
	"AVCFPlayerItemGetAutomaticallyHandlesInterstitialEvents", "AVCFPlayerItemGetCurrentTime", "AVCFPlayerItemGetDuration",
	"AVCFPlayerItemGetForwardPlaybackEndTime", "AVCFPlayerItemGetMaximumTimePlayedToSinceLastSeek", "AVCFPlayerItemGetPreferredMaximumAudioSampleRate",
	"AVCFPlayerItemGetPresentationSize", "AVCFPlayerItemGetRequiredExternalProtectionMethod", "AVCFPlayerItemGetResolutionCap",
	"AVCFPlayerItemGetReversePlaybackEndTime", "AVCFPlayerItemGetSelectedMediaOptionInMediaSelectionGroup", "AVCFPlayerItemGetSelectedTrackIDInTrackGroup",
	"AVCFPlayerItemGetSpeedRampAdjustabilityMargin", "AVCFPlayerItemGetStatus", "AVCFPlayerItemGetTypeID", "AVCFPlayerItemGetVariantIndex",
	"AVCFPlayerItemGetVariantPreferences", "AVCFPlayerItemIntegratedTimelineInspection_Copy_CurrentDate",
	"AVCFPlayerItemIntegratedTimelineInspection_Get_CurrentTime", "AVCFPlayerItemIntegratedTimelineSnapshot_Copy_CurrentSegment",
	"AVCFPlayerItemIntegratedTimelineSnapshot_Copy_Segments", "AVCFPlayerItemIntegratedTimelineSnapshot_Get_Duration",
	"AVCFPlayerItemIntegratedTimelineSnapshot_Get_TypeID", "AVCFPlayerItemIntegratedTimelineSnapshot_MapTimeToSegmentAtSegmentOffset",
	"AVCFPlayerItemIntegratedTimelineSnapshot_TypeCast", "AVCFPlayerItemIntegratedTimeline_Copy_CurrentSnapshot",
	"AVCFPlayerItemIntegratedTimeline_Get_TypeID", "AVCFPlayerItemIntegratedTimeline_SeekToDate", "AVCFPlayerItemIntegratedTimeline_SeekToTime",
	"AVCFPlayerItemIntegratedTimeline_TypeCast", "AVCFPlayerItemIsApplicationAuthorizedForPlayback", "AVCFPlayerItemIsAudioDynamicRangeCompressionEnabled",
	"AVCFPlayerItemIsAuthorizationRequiredForPlayback", "AVCFPlayerItemIsContentAuthorizedForPlayback", "AVCFPlayerItemIsNonForcedSubtitleDisplayEnabled",
	"AVCFPlayerItemIsPlaybackBufferEmpty", "AVCFPlayerItemIsPlaybackBufferFull", "AVCFPlayerItemIsPlaybackLikelyToKeepUp",
	"AVCFPlayerItemIsRenderingSpatialAudio", "AVCFPlayerItemLegibleOutputCopyTextStylingResolution",
	"AVCFPlayerItemLegibleOutputCreateWithMediaSubtypesForNativeRepresentation", "AVCFPlayerItemLegibleOutputGetAdvanceIntervalForCallbackInvocation",
	"AVCFPlayerItemLegibleOutputGetTypeID", "AVCFPlayerItemLegibleOutputSetAdvanceIntervalForCallbackInvocation",
	"AVCFPlayerItemLegibleOutputSetCallbacks", "AVCFPlayerItemLegibleOutputSetTextStylingResolution", "AVCFPlayerItemMakeReadyForInspection",
	"AVCFPlayerItemMetadataCollectorAttachToPlayerItem", "AVCFPlayerItemMetadataCollectorCreateWithClassifyingLabelsAndCallbacks",
	"AVCFPlayerItemMetadataCollectorDetachFromPlayerItem", "AVCFPlayerItemMetadataCollectorGetTypeID", "AVCFPlayerItemOutputGetSuppressPlayerRendering",
	"AVCFPlayerItemOutputItemTimeForHostTime", "AVCFPlayerItemOutputItemTimeForHostUpTime", "AVCFPlayerItemOutputSetSuppressPlayerRendering",
	"AVCFPlayerItemPlayerAppliesAutomaticMediaSelectionToGroup", "AVCFPlayerItemPrefersOfflinePlayableVariants", "AVCFPlayerItemRemoveOutput",
	"AVCFPlayerItemRestrictsAutomaticMediaSelectionToAvailableOfflineOptions", "AVCFPlayerItemSeekToDateWithCompletionCallback",
	"AVCFPlayerItemSeekToTime", "AVCFPlayerItemSeekToTimeWithCompletionCallback", "AVCFPlayerItemSeekToTimeWithTolerance",
	"AVCFPlayerItemSeekToTimeWithToleranceAndCompletionCallback", "AVCFPlayerItemSegment_Copy_InterstitialEvent",
	"AVCFPlayerItemSegment_Copy_LoadedTimeRanges", "AVCFPlayerItemSegment_Copy_StartDate", "AVCFPlayerItemSegment_Get_TimeMapping",
	"AVCFPlayerItemSegment_Get_Type", "AVCFPlayerItemSegment_Get_TypeID", "AVCFPlayerItemSelectMediaOptionAutomaticallyInMediaSelectionGroup",
	"AVCFPlayerItemSelectMediaOptionInMediaSelectionGroup", "AVCFPlayerItemSelectTrackWithIDInTrackGroup",
	"AVCFPlayerItemSetAdvanceTimeForOverlappedPlayback", "AVCFPlayerItemSetAllowedAudioSpatializationFormats",
	"AVCFPlayerItemSetAudioDynamicRangeCompressionEnabled", "AVCFPlayerItemSetAudioMix", "AVCFPlayerItemSetAudioTapProcessor",
	"AVCFPlayerItemSetAutomaticallyHandlesInterstitialEvents", "AVCFPlayerItemSetForwardPlaybackEndTime", "AVCFPlayerItemSetGaplessInfo",
	"AVCFPlayerItemSetLoudnessInfo", "AVCFPlayerItemSetMediaKind", "AVCFPlayerItemSetNonForcedSubtitleDisplayEnabled",
	"AVCFPlayerItemSetPreferredMaximumAudioSampleRate", "AVCFPlayerItemSetPrefersOfflinePlayableVariants", "AVCFPlayerItemSetResolutionCap",
	"AVCFPlayerItemSetRestrictsAutomaticMediaSelectionToAvailableOfflineOptions", "AVCFPlayerItemSetReversePlaybackEndTime",
	"AVCFPlayerItemSetServiceIdentifier", "AVCFPlayerItemSetShouldOptimizeForExclusivePlayback", "AVCFPlayerItemSetSpeedRamp",
	"AVCFPlayerItemSetVariantIndex", "AVCFPlayerItemSetVariantPreferences", "AVCFPlayerItemShouldOptimizeForExclusivePlayback",
	"AVCFPlayerItemStepByCount", "AVCFPlayerItemTrackCopyAssetTrack", "AVCFPlayerItemTrackCopyFallbackTrack", "AVCFPlayerItemTrackCopyLoudnessInfo",
	"AVCFPlayerItemTrackEmploysExclusiveAudioDevicePassthrough", "AVCFPlayerItemTrackGetTypeID", "AVCFPlayerItemTrackIsEnabled",
	"AVCFPlayerItemTrackSetEnabled", "AVCFPlayerItemTrackSetLoudnessInfo", "AVCFPlayerItem_Copy_IntegratedTimeline", "AVCFPlayerLayerCopyCALayer",
	"AVCFPlayerLayerCopyHDRPreference", "AVCFPlayerLayerCopyPlayer", "AVCFPlayerLayerCreateWithAVCFPlayer", "AVCFPlayerLayerGetClosedCaptionLayer",
	"AVCFPlayerLayerGetTypeID", "AVCFPlayerLayerIsReadyForDisplay", "AVCFPlayerLayerSetFrame", "AVCFPlayerLayerSetHDRPreference",
	"AVCFPlayerLayerSetPlayer", "AVCFPlayerObserverGetTypeID", "AVCFPlayerPause", "AVCFPlayerPlay",
	"AVCFPlayerPlaybackCoordinator_CopyPlaybackCoordinator", "AVCFPlayerPlaybackCoordinator_CopyPlayer", "AVCFPlayerPlaybackCoordinator_GetCallbacks",
	"AVCFPlayerPlaybackCoordinator_GetTypeID", "AVCFPlayerPlaybackCoordinator_SetCallbacks", "AVCFPlayerRemoveLayer", "AVCFPlayerRemoveObserver",
	"AVCFPlayerReplaceCurrentItem", "AVCFPlayerSeekToTime", "AVCFPlayerSeekToTimeWithCompletionCallback", "AVCFPlayerSeekToTimeWithTolerance",
	"AVCFPlayerSeekToTimeWithToleranceAndCompletionCallback", "AVCFPlayerSetActionAtItemEnd", "AVCFPlayerSetAirPlayLocalPlaybackEnabled",
	"AVCFPlayerSetAirPlayLocalPlaybackVolume", "AVCFPlayerSetAllowsAirPlayVideo", "AVCFPlayerSetAllowsLegibleFallbackForAllAudibleMediaSelections",
	"AVCFPlayerSetAppliesMediaSelectionCriteriaAutomatically", "AVCFPlayerSetAudioDeviceUID", "AVCFPlayerSetAudioSessionPlaybackMode",
	"AVCFPlayerSetClientEnforcedExternalProtectionMethod", "AVCFPlayerSetClosedCaptionDisplayEnabled", "AVCFPlayerSetDisplaysUsedForPlayback",
	"AVCFPlayerSetExternalPlaybackInterstitialSchedulingStrategy", "AVCFPlayerSetExternalPlaybackRoutingContext",
	"AVCFPlayerSetLegibleFallbackMediaSelectionCriteria", "AVCFPlayerSetMediaSelectionCriteriaForMediaCharacteristic",
	"AVCFPlayerSetMultichannelAudioStrategy", "AVCFPlayerSetMuted",
	"AVCFPlayerSetPremiumCharacteristicsOverrideForDefaultMediaSelectionCriteriaForCharacteristic", "AVCFPlayerSetPreventDisplaySleepDuringVideoPlayback",
	"AVCFPlayerSetRate", "AVCFPlayerSetVolume", "AVCFPlayerSupportsSpeedRamps", "AVCFQueuePlayerAdvanceToNextItem", "AVCFQueuePlayerCanInsertItem",
	"AVCFQueuePlayerCopyCurrentItems", "AVCFQueuePlayerCreateWithPlayerItemsAndOptions", "AVCFQueuePlayerGetTypeID", "AVCFQueuePlayerInsertItem",
	"AVCFQueuePlayerRemoveAllItems", "AVCFQueuePlayerRemoveItem", "AVCFRewriteMetadata", "AVCFScheduledAudioParametersCopyAudioVolumeCurve",
	"AVCFScheduledAudioParametersCreateMutable", "AVCFScheduledAudioParametersGetTypeID", "AVCFScheduledAudioParametersGetVolumeRamp",
	"AVCFScheduledAudioParametersGetVolumeRampWithMode", "AVCFScheduledAudioParametersSetVolume", "AVCFScheduledAudioParametersSetVolumeRamp",
	"AVCFScheduledAudioParametersSetVolumeRampWithMode", "AVCFStreamDataParserGetStatusCopyError", "AVCFStreamDataParser_AppendStreamData",
	"AVCFStreamDataParser_CopyAsset", "AVCFStreamDataParser_CreateWithCallbacks", "AVCFStreamDataParser_GetShouldProvideMediaDataForTrackID",
	"AVCFStreamDataParser_GetTypeID", "AVCFStreamDataParser_ProvidePendingMediaData", "AVCFStreamDataParser_SetShouldProvideMediaDataForTrackID",
	"AVCFSubtitleLayerCopyCALayer", "AVCFSubtitleLayerCopyPlayer", "AVCFSubtitleLayerCreateWithAVCFPlayer", "AVCFSubtitleLayerGetTypeID",
	"AVCFSubtitleLayerSetPlayer", "AVCFTimedMetadataGroupCopyItems", "AVCFTimedMetadataGroupGetTimeRange", "AVCFTimedMetadataGroupGetTypeID",
	"AVCFTrackGroupCopyTrackIDs", "AVCFTrackGroupGetTypeID", "AVCFURLAssetCopyAllMediaSelections", "AVCFURLAssetCopyAssetCache",
	"AVCFURLAssetCopyAudiovisualMIMETypes", "AVCFURLAssetCopyCreationOptions", "AVCFURLAssetCopyPreferredMediaSelection", "AVCFURLAssetCopyURL",
	"AVCFURLAssetCreateWithURLAndOptions", "AVCFURLAssetGetResourceLoader", "AVCFURLAssetIsPlayableExtendedMIMEType", "AVCInstallLocalizationEngine",
	"_AVCFInitializeRetainedProtectedContentPlaybackSupportSessionAsynchronouslyForProviderWithOptions",
	"_AVCFPlayerItemCopyApplicationAuthorizationChallenge", "_AVCFPlayerItemCopyApplicationAuthorizationChallengeProvider",
	"_AVCFPlayerItemCopyRentalExpirationDate", "_AVCFPlayerItemCopyRentalPlaybackExpirationDate", "_AVCFPlayerItemCopyRentalPlaybackStartedDate",
	"_AVCFPlayerItemCopyRentalStartDate", "_AVCFPlayerItemIsExternalProtectionRequiredForPlayback", "_AVCFPlayerItemIsRental",
	"_AVCFPlayerItemIsRentalPlaybackStarted", "_AVCFPlayerItemSetApplicationAuthorizationChallengeResponse",
	"_AVCFUninitializeProtectedContentPlaybackSupportSession", "coordinatedPlaybackSuspension_GetFigSuspension", "event_Copy_InternalTemplateItems",
	"loggingIdentifier_Create", "urlAsset_copyURL", "urlAsset_getSelectionGroupForMediaCharacteristic",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 3,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/MediaToolbox.framework/") && ends_with(nm, "/MediaToolbox")) ++has_ext;
				else if (strstr(nm, "/QuartzCore.framework/") && ends_with(nm, "/QuartzCore")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"AVCFInternalPlayerLayer", "FigBaseCALayer"},
	{"AVCFInternalSubtitleLayer", "CALayer"},
	{"AVCInternalHUDLayer", "CATextLayer"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"avcfPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"avcfPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"avcfPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"avcfPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"avcfClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"avcfClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"avcfClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"avcfClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL avfoundationcf_test: %d\n", f); return 1; }
		printf("PASS: avfoundationcf_test\n");
		return 0;
	}
}
