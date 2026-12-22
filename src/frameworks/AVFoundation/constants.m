/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Foundation/NSString.h>
#import <AVFoundation/AVFoundation.h>

NSString *const AVAssetExportPresetHighestQuality = @"AVAssetExportPresetHighestQuality";
NSString *const AVAssetExportPresetMediumQuality = @"AVAssetExportPresetMediumQuality";
NSString *const AVAssetExportPresetLowQuality = @"AVAssetExportPresetLowQuality";
// The documentation gives no string value for this preset; macOS 26.7.3 and 10.14.4 report the symbol
// name, as for the three presets above (black-box observation).
// Test: tests/src/avfoundation_constants.m
NSString *const AVAssetExportPresetAppleM4A = @"AVAssetExportPresetAppleM4A";
// The documentation gives no string value for this preset; macOS 26.7.3 and 10.14.4 report the symbol name, as for
// AVAssetExportPresetAppleM4A and the three quality presets above (black-box observation).
// Test: tests/src/avfoundation_constants.m
NSString *const AVAssetExportPresetAppleM4V720pHD = @"AVAssetExportPresetAppleM4V720pHD";
NSString *const AVCaptureDeviceWasConnectedNotification = @"AVCaptureDeviceWasConnectedNotification";
NSString *const AVCaptureDeviceWasDisconnectedNotification = @"AVCaptureDeviceWasDisconnectedNotification";
NSString *const AVCaptureSessionDidStartRunningNotification = @"AVCaptureSessionDidStartRunningNotification";
NSString *const AVCaptureSessionDidStopRunningNotification = @"AVCaptureSessionDidStopRunningNotification";
NSString *const AVCaptureSessionErrorKey = @"AVCaptureSessionErrorKey";

// The strings are the ones Apple's library holds (macOS 26.6.2, 25G83),
// read with dlsym inside Darling.
// Test: tests/src/avfoundation_capture_constants.m
// A number, read the same way.
const CFTimeInterval AVCoreAnimationBeginTimeAtZero = 1e-100;

NSString * const AVAssetChapterMetadataGroupsDidChangeNotification = @"AVAssetChapterMetadataGroupsDidChangeNotification";
NSString * const AVAssetContainsFragmentsDidChangeNotification = @"AVAssetContainsFragmentsDidChangeNotification";
NSString * const AVAssetDurationDidChangeNotification = @"AVAssetDurationDidChangeNotification";
NSString * const AVAssetMediaSelectionGroupsDidChangeNotification = @"AVAssetMediaSelectionGroupsDidChangeNotification";
NSString * const AVAssetTrackSegmentsDidChangeNotification = @"AVAssetTrackSegmentsDidChangeNotification";
NSString * const AVAssetTrackTimeRangeDidChangeNotification = @"AVAssetTrackTimeRangeDidChangeNotification";
NSString * const AVAssetTrackTrackAssociationsDidChangeNotification = @"AVAssetTrackTrackAssociationsDidChangeNotification";
NSString * const AVAssetWasDefragmentedNotification = @"AVAssetWasDefragmentedNotification";
NSString * const AVAssetDownloadTaskMediaSelectionKey = @"AVAssetDownloadTaskMediaSelectionKey";
NSString * const AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey = @"AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey";
NSString * const AVAssetDownloadTaskMinimumRequiredMediaBitrateKey = @"AVAssetDownloadTaskMinimumRequiredMediaBitrateKey";
NSString * const AVAssetDownloadTaskMinimumRequiredPresentationSizeKey = @"AVAssetDownloadTaskMinimumRequiredPresentationSizeKey";
NSString * const AVAssetDownloadTaskPrefersHDRKey = @"AVAssetDownloadTaskPrefersHDRKey";
NSString * const AVAssetDownloadTaskPrefersLosslessAudioKey = @"AVAssetDownloadTaskPrefersLosslessAudioKey";
AVAssetDownloadedAssetEvictionPriority const AVAssetDownloadedAssetEvictionPriorityDefault = @"default";
AVAssetDownloadedAssetEvictionPriority const AVAssetDownloadedAssetEvictionPriorityImportant = @"important";
NSString * const AVAssetResourceLoadingRequestStreamingContentKeyRequestRequiresPersistentKey = @"StreamingContentKeyRequestRequiresPersistentKey";
NSString * const AVFragmentedMovieContainsMovieFragmentsDidChangeNotification = @"AVFragmentedMovieContainsMovieFragmentsDidChangeNotification";
NSString * const AVFragmentedMovieDurationDidChangeNotification = @"AVFragmentedMovieDurationDidChangeNotification";
NSString * const AVFragmentedMovieWasDefragmentedNotification = @"AVFragmentedMovieWasDefragmentedNotification";
NSString * const AVFragmentedMovieTrackSegmentsDidChangeNotification = @"AVFragmentedMovieTrackSegmentsDidChangeNotification";
NSString * const AVFragmentedMovieTrackTimeRangeDidChangeNotification = @"AVFragmentedMovieTrackTimeRangeDidChangeNotification";
NSString * const AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification = @"AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification";
NSString * const AVMovieReferenceRestrictionsKey = @"AVMovieReferenceRestrictionsKey";
NSString * const AVMovieShouldSupportAliasDataReferencesKey = @"AVMovieShouldSupportAliasDataReferencesKey";
AVTrackAssociationType const AVTrackAssociationTypeAudioFallback = @"fall";
AVTrackAssociationType const AVTrackAssociationTypeChapterList = @"chap";
AVTrackAssociationType const AVTrackAssociationTypeForcedSubtitlesOnly = @"forc";
AVTrackAssociationType const AVTrackAssociationTypeMetadataReferent = @"cdsc";
AVTrackAssociationType const AVTrackAssociationTypeRenderMetadataSource = @"rndr";
AVTrackAssociationType const AVTrackAssociationTypeSelectionFollower = @"folw";
AVTrackAssociationType const AVTrackAssociationTypeTimecode = @"tmcd";
NSString * const AVURLAssetAllowsCellularAccessKey = @"AVURLAssetAllowsCellularAccessKey";
NSString * const AVURLAssetAllowsConstrainedNetworkAccessKey = @"AVURLAssetAllowsConstrainedNetworkAccessKey";
NSString * const AVURLAssetAllowsExpensiveNetworkAccessKey = @"AVURLAssetAllowsExpensiveNetworkAccessKey";
NSString * const AVURLAssetHTTPCookiesKey = @"AVURLAssetHTTPCookiesKey";
NSString * const AVURLAssetHTTPUserAgentKey = @"AVURLAssetHTTPUserAgentKey";
NSString * const AVURLAssetOverrideMIMETypeKey = @"AVURLAssetOutOfBandMIMETypeKey";
NSString * const AVURLAssetPrimarySessionIdentifierKey = @"AVURLAssetPrimarySessionIdentifierKey";
NSString * const AVURLAssetReferenceRestrictionsKey = @"AVURLAssetReferenceRestrictionsKey";
NSString * const AVURLAssetShouldSupportAliasDataReferencesKey = @"AVURLAssetShouldSupportAliasDataReferencesKey";
NSString * const AVURLAssetURLRequestAttributionKey = @"AVURLAssetURLRequestAttributionKey";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonAudioSessionInterrupted = @"AVCoordinatedPlaybackSuspensionReasonAudioSessionInterrupted";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonCoordinatedPlaybackNotPossible = @"AVCoordinatedPlaybackSuspensionReasonCoordinatedPlaybackNotPossible";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonPlayingInterstitial = @"AVCoordinatedPlaybackSuspensionReasonPlayingInterstitial";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonStallRecovery = @"AVCoordinatedPlaybackSuspensionReasonStallRecovery";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonUserActionRequired = @"AVCoordinatedPlaybackSuspensionReasonUserActionRequired";
AVCoordinatedPlaybackSuspensionReason const AVCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime = @"AVCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime";
NSNotificationName const AVPlaybackCoordinatorOtherParticipantsDidChangeNotification = @"AVPlaybackCoordinatorOtherParticipantsDidChangeNotification";
NSNotificationName const AVPlaybackCoordinatorSuspensionReasonsDidChangeNotification = @"AVPlaybackCoordinatorSuspensionReasonsDidChangeNotification";
AVPlayerInterstitialEventCue const AVPlayerInterstitialEventJoinCue = @"EventJoinCue";
AVPlayerInterstitialEventCue const AVPlayerInterstitialEventLeaveCue = @"EventLeaveCue";
NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey = @"AssetListResponseStatusDidChangeErrorKey";
NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey = @"AssetListResponseStatusDidChangeEventKey";
NSNotificationName const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification = @"AssetListResponseStatusDidChangeNotification";
NSString * const AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey = @"AssetListResponseStatusDidChangeStatusKey";
NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventDidChangeNotification = @"CurrentEventDidChangeNotification";
NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeEventKey = @"CurrentEventSkippableStateDidChangeEventKey";
NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeNotification = @"CurrentEventSkippableStateDidChange";
NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeSkipControlLabelKey = @"CurrentEventSkippableStateDidChangeSkipControlLabelKey";
NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeStateKey = @"CurrentEventSkippableStateDidChangeStateKey";
NSString * const AVPlayerInterstitialEventMonitorCurrentEventSkippedEventKey = @"CurrentEventSkippedEventKey";
NSNotificationName const AVPlayerInterstitialEventMonitorCurrentEventSkippedNotification = @"CurrentEventSkipped";
NSNotificationName const AVPlayerInterstitialEventMonitorEventsDidChangeNotification = @"EventsDidChangeNotification";
NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishDidPlayEntireEventKey = @"InterstitialEventDidFinishDidPlayEntireEventKey";
NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishEventKey = @"InterstitialEventDidFinishEventKey";
NSNotificationName const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishNotification = @"InterstitialEventDidFinish";
NSString * const AVPlayerInterstitialEventMonitorInterstitialEventDidFinishPlayoutTimeKey = @"InterstitialEventDidFinishPlayoutTimeKey";
NSString * const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledErrorKey = @"InterstitialEventWasUnscheduleErrorKey";
NSString * const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledEventKey = @"InterstitialEventWasUnscheduleEventKey";
NSNotificationName const AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledNotification = @"InterstitialEventWasUnscheduled";
NSNotificationName const AVPlayerInterstitialEventMonitorScheduleRequestCompletedNotification = @"InterstitialScheduleRequestCompleted";
NSString * const AVPlayerInterstitialEventMonitorScheduleRequestErrorKey = @"InterstitialScheduleRequestCompletedErrorKey";
NSString * const AVPlayerInterstitialEventMonitorScheduleRequestIdentifierKey = @"InterstitialScheduleRequestCompletedIdentifierKey";
NSString * const AVPlayerInterstitialEventMonitorScheduleRequestResponseKey = @"InterstitialScheduleRequestCompletedResponseKey";
AVPlayerInterstitialEventCue const AVPlayerInterstitialEventNoCue = @"EventNoCue";
NSNotificationName const AVPlayerRateDidChangeNotification = @"AVPlayerRateDidChangeNotification";
NSString * const AVPlayerRateDidChangeOriginatingParticipantKey = @"AVPlayerRateDidChangeOriginatingParticipantKey";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonAppBackgrounded = @"AVPlayerRateDidChangeReasonAppBackgrounded";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonAudioSessionInterrupted = @"AVPlayerRateDidChangeReasonAudioSessionInterrupted";
NSString * const AVPlayerRateDidChangeReasonKey = @"AVPlayerRateDidChangeReasonKey";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonPlayheadReachedLiveEdge = @"AVPlayerRateDidChangeReasonPlayheadReachedLiveEdge";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonReversePlaybackReachedStartOfSeekableRange = @"AVPlayerRateDidChangeReasonReversePlaybackReachedStartOfSeekableRange";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonSetRateCalled = @"AVPlayerRateDidChangeReasonSetRateCalled";
AVPlayerRateDidChangeReason const AVPlayerRateDidChangeReasonSetRateFailed = @"AVPlayerRateDidChangeReasonSetRateFailed";
AVPlayerWaitingReason const AVPlayerWaitingDuringInterstitialEventReason = @"AVPlayerWaitingDuringInterstitialEventReason";
AVPlayerWaitingReason const AVPlayerWaitingForCoordinatedPlaybackReason = @"AVPlayerWaitingForCoordinatedPlaybackReason";
NSNotificationName const AVPlayerIntegratedTimelineSnapshotsOutOfSyncNotification = @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncNotification";
AVPlayerIntegratedTimelineSnapshotsOutOfSyncReason const AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged = @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged";
NSString * const AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey = @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey";
AVPlayerIntegratedTimelineSnapshotsOutOfSyncReason const AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged = @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged";
AVPlayerIntegratedTimelineSnapshotsOutOfSyncReason const AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged = @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged";
NSNotificationName const AVPlayerItemRecommendedTimeOffsetFromLiveDidChangeNotification = @"AVPlayerItemRecommendedTimeOffsetFromLiveDidChangeNotification";
NSString * const AVPlayerItemTimeJumpedOriginatingParticipantKey = @"AVPlayerItemTimeJumpedOriginatingParticipantKey";
AVPlayerItemLegibleOutputTextStylingResolution const AVPlayerItemLegibleOutputTextStylingResolutionDefault = @"AVPlayerItemLegibleOutputTextStylingResolutionDefault";
AVPlayerItemLegibleOutputTextStylingResolution const AVPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly = @"AVPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly";
NSString * const AVPlayerItemTrackVideoFieldModeDeinterlaceFields = @"AVPlayerItemTrackVideoFieldModeDeinterlaceFields";
NSNotificationName const AVCaptureInputPortFormatDescriptionDidChangeNotification = @"AVCaptureInputPortFormatDescriptionDidChangeNotification";
AVCaptureReactionType const AVCaptureReactionTypeBalloons = @"ReactionBalloons";
AVCaptureReactionType const AVCaptureReactionTypeConfetti = @"ReactionConfetti";
AVCaptureReactionType const AVCaptureReactionTypeFireworks = @"ReactionFireworks";
AVCaptureReactionType const AVCaptureReactionTypeHeart = @"ReactionHeart";
AVCaptureReactionType const AVCaptureReactionTypeLasers = @"ReactionLasers";
AVCaptureReactionType const AVCaptureReactionTypeRain = @"ReactionRain";
AVCaptureReactionType const AVCaptureReactionTypeThumbsDown = @"ReactionThumbsDown";
AVCaptureReactionType const AVCaptureReactionTypeThumbsUp = @"ReactionThumbsUp";
AVCaptureSceneMonitoringStatus const AVCaptureSceneMonitoringStatusNotEnoughLight = @"AVCaptureSceneMonitoringStatusNotEnoughLight";
AVSpatialCaptureDiscomfortReason const AVSpatialCaptureDiscomfortReasonNotEnoughLight = @"AVSpatialCaptureDiscomfortReasonNotEnoughLight";
AVSpatialCaptureDiscomfortReason const AVSpatialCaptureDiscomfortReasonSubjectTooClose = @"AVSpatialCaptureDiscomfortReasonSubjectTooClose";
NSNotificationName const AVCaptureSessionInterruptionEndedNotification = @"AVCaptureSessionInterruptionEndedNotification";
NSNotificationName const AVCaptureSessionWasInterruptedNotification = @"AVCaptureSessionWasInterruptedNotification";
NSString * const AVContentKeyRequestProtocolVersionsKey = @"ProtocolVersionsKey";
NSString * const AVContentKeyRequestRandomDeviceIdentifierSeedKey = @"RandomDeviceIdentifierSeedKey";
NSString * const AVContentKeyRequestRequiresValidationDataInSecureTokenKey = @"RequiresValidationDataInSecureTokenKey";
AVContentKeyRequestRetryReason const AVContentKeyRequestRetryReasonReceivedObsoleteContentKey = @"ReceivedObsoleteKeyResponse";
AVContentKeyRequestRetryReason const AVContentKeyRequestRetryReasonReceivedResponseWithExpiredLease = @"ReceivedKeyResponseWithExpiredLease";
AVContentKeyRequestRetryReason const AVContentKeyRequestRetryReasonTimedOut = @"ReceivedKeyResponseAfterSPCTimedOut";
NSString * const AVContentKeyRequestShouldRandomizeDeviceIdentifierKey = @"ShouldRandomizeDeviceIdentifierKey";
AVContentKeySessionServerPlaybackContextOption const AVContentKeySessionServerPlaybackContextOptionProtocolVersions = @"ProtocolVersionsKey";
AVContentKeySessionServerPlaybackContextOption const AVContentKeySessionServerPlaybackContextOptionServerChallenge = @"ServerChallenge";
AVContentKeySystem const AVContentKeySystemAuthorizationToken = @"AuthorizationTokenSystem";
AVContentKeySystem const AVContentKeySystemClearKey = @"ClearKeySystem";
AVContentKeySystem const AVContentKeySystemFairPlayStreaming = @"FairPlayStreaming";
NSString * const AVStreamingKeyDeliveryContentKeyType = @"com.apple.streamingkeydelivery.contentkey";
NSString * const AVStreamingKeyDeliveryPersistentContentKeyType = @"com.apple.streamingkeydelivery.persistentcontentkey";
NSNotificationName const AVSampleBufferDisplayLayerOutputObscuredDueToInsufficientExternalProtectionDidChangeNotification = @"AVSampleBufferDisplayLayerOutputObscuredDueToInsufficientExternalProtectionDidChangeNotification";
NSNotificationName const AVSampleBufferDisplayLayerReadyForDisplayDidChangeNotification = @"AVSampleBufferDisplayLayerReadyForDisplayDidChangeNotification";
NSNotificationName const AVSampleBufferVideoRendererDidFailToDecodeNotification = @"AVSampleBufferVideoRendererDidFailToDecodeNotification";
NSString * const AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey = @"AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey";
NSNotificationName const AVSampleBufferVideoRendererRequiresFlushToResumeDecodingDidChangeNotification = @"AVSampleBufferVideoRendererRequiresFlushToResumeDecodingDidChangeNotification";

NSString *const AVCaptureSessionRuntimeErrorNotification = @"AVCaptureSessionRuntimeErrorNotification";
NSString *const AVChannelLayoutKey = @"AVChannelLayoutKey";
NSString *const AVErrorDeviceKey = @"AVErrorDeviceKey";
NSString *const AVErrorFileSizeKey = @"AVErrorFileSizeKey";
NSString *const AVErrorMediaSubTypeKey = @"AVErrorMediaSubTypeKey";
NSString *const AVErrorMediaTypeKey = @"AVErrorMediaTypeKey";
NSString *const AVErrorTimeKey = @"AVErrorTimeKey";
NSString *const AVErrorPIDKey = @"AVErrorPIDKey";
NSString *const AVErrorRecordingSuccessfullyFinishedKey = @"AVErrorRecordingSuccessfullyFinishedKey";
NSString *const AVErrorPresentationTimeStampKey = @"AVErrorPresentationTimeStampKey";
NSString *const AVErrorPersistentTrackIDKey = @"AVErrorPersistentTrackIDKey";
NSString *const AVErrorFileTypeKey = @"AVErrorFileTypeKey";
NSString *const AVFormatIDKey = @"AVFormatIDKey";
NSString *const AVLinearPCMBitDepthKey = @"AVLinearPCMBitDepthKey";
NSString *const AVLinearPCMIsBigEndianKey = @"AVLinearPCMIsBigEndianKey";
NSString *const AVLinearPCMIsFloatKey = @"AVLinearPCMIsFloatKey";
NSString *const AVLinearPCMIsNonInterleaved = @"AVLinearPCMIsNonInterleaved";
NSString *const AVNumberOfChannelsKey = @"AVNumberOfChannelsKey";
NSString *const AVPlayerItemDidPlayToEndTimeNotification = @"AVPlayerItemDidPlayToEndTimeNotification";
NSString *const AVPlayerItemFailedToPlayToEndTimeNotification = @"AVPlayerItemFailedToPlayToEndTimeNotification";
NSString *const AVPlayerItemPlaybackStalledNotification = @"AVPlayerItemPlaybackStalledNotification";
NSString *const AVPlayerWaitingToMinimizeStallsReason = @"AVPlayerWaitingToMinimizeStallsReason";
NSString *const AVPlayerWaitingWhileEvaluatingBufferingRateReason = @"AVPlayerWaitingWhileEvaluatingBufferingRateReason";
NSString *const AVPlayerWaitingWithNoItemToPlayReason = @"AVPlayerWaitingWithNoItemToPlayReason";
NSString *const AVPlayerItemTimeJumpedNotification = @"AVPlayerItemTimeJumpedNotification";
NSNotificationName const AVSampleBufferAudioRendererWasFlushedAutomaticallyNotification = @"AVSampleBufferAudioRendererWasFlushedAutomaticallyNotification";
NSString *const AVSampleRateKey = @"AVSampleRateKey";
NSString *const AVURLAssetPreferPreciseDurationAndTimingKey = @"AVURLAssetPreferPreciseDurationAndTimingKey";
// The header gives no string value; the symbol name is used, as for the keys above.
// Test: tests/src/avf_gaps.m
NSString *const AVURLAssetShouldParseExternalSphericalTagsKey = @"AVURLAssetShouldParseExternalSphericalTagsKey";
NSString *const AVVideoAverageBitRateKey = @"AverageBitRate";
NSString *const AVVideoCodecAppleProRes422 = @"apcn";
NSString *const AVVideoCodecAppleProRes4444 = @"ap4h";
NSString *const AVVideoCodecH264 = @"avc1";
NSString *const AVVideoCodecHEVC = @"hvc1";
NSString *const AVVideoCodecJPEG = @"jpeg";
NSString *const AVVideoCodecKey = @"AVVideoCodecKey";
NSString *const AVVideoCodecTypeJPEG = @"jpeg";
NSString *const AVVideoCodecTypeAppleProRes422HQ = @"apch";
NSString *const AVVideoCodecTypeAppleProRes422LT = @"apcs";
NSString *const AVVideoCodecTypeAppleProRes422Proxy = @"apco";
NSString *const AVVideoTransferFunction_IEC_sRGB = @"IEC_sRGB";
NSString *const AVVideoTransferFunction_Linear = @"Linear";
NSString *const AVAssetImageGeneratorDynamicRangePolicyMatchSource = @"MatchSource";
// GUESS (not in the public headers, not observed): the string values, taken from the symbol names.
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeCleanAperture = @"AVAssetImageGeneratorApertureModeCleanAperture";
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeProductionAperture = @"AVAssetImageGeneratorApertureModeProductionAperture";
AVAssetImageGeneratorApertureMode const AVAssetImageGeneratorApertureModeEncodedPixels = @"AVAssetImageGeneratorApertureModeEncodedPixels";
NSString *const AVVideoCompressionPropertiesKey = @"AVVideoCompressionPropertiesKey";
NSString *const AVVideoHeightKey = @"AVVideoHeightKey";
NSString *const AVVideoMaxKeyFrameIntervalKey = @"MaxKeyFrameInterval";
// Matches the encoder setting reported by macOS 26.7.3.
NSString *const AVVideoExpectedSourceFrameRateKey = @"ExpectedFrameRate";
NSString *const AVVideoWidthKey = @"AVVideoWidthKey";

// Video output settings keys and values written by AVAssetWriterInput clients.
// Values observed on macOS 26.1 (Build 25B78) via black-box inspection.
// Test: tests/src/avfoundation_video_settings.m
NSString *const AVVideoCodecTypeH264 = @"avc1";
NSString *const AVVideoCodecTypeHEVC = @"hvc1";
NSString *const AVVideoCodecTypeAppleProRes422 = @"apcn";
NSString *const AVVideoCodecTypeAppleProRes4444 = @"ap4h";
NSString *const AVVideoProfileLevelKey = @"ProfileLevel";
NSString *const AVVideoProfileLevelH264HighAutoLevel = @"H264_High_AutoLevel";
NSString *const AVVideoAllowFrameReorderingKey = @"AllowFrameReordering";
NSString *const AVVideoColorPropertiesKey = @"AVVideoColorPropertiesKey";
NSString *const AVVideoColorPrimariesKey = @"ColorPrimaries";
NSString *const AVVideoColorPrimaries_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoColorPrimaries_EBU_3213 = @"EBU_3213";
NSString *const AVVideoColorPrimaries_SMPTE_C = @"SMPTE_C";
NSString *const AVVideoColorPrimaries_P3_D65 = @"P3_D65";
NSString *const AVVideoColorPrimaries_ITU_R_2020 = @"ITU_R_2020";
NSString *const AVVideoTransferFunctionKey = @"TransferFunction";
NSString *const AVVideoTransferFunction_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoTransferFunction_SMPTE_240M_1995 = @"SMPTE_240M_1995";
NSString *const AVVideoTransferFunction_SMPTE_ST_2084_PQ = @"SMPTE_ST_2084_PQ";
NSString *const AVVideoTransferFunction_ITU_R_2100_HLG = @"ITU_R_2100_HLG";
NSString *const AVVideoYCbCrMatrixKey = @"YCbCrMatrix";
NSString *const AVVideoYCbCrMatrix_ITU_R_709_2 = @"ITU_R_709_2";
NSString *const AVVideoYCbCrMatrix_ITU_R_601_4 = @"ITU_R_601_4";
NSString *const AVVideoYCbCrMatrix_SMPTE_240M_1995 = @"SMPTE_240M_1995";
NSString *const AVVideoYCbCrMatrix_ITU_R_2020 = @"ITU_R_2020";
NSString *const AVVideoPixelAspectRatioKey = @"AVVideoPixelAspectRatioKey";
NSString *const AVVideoPixelAspectRatioHorizontalSpacingKey = @"AVVideoPixelAspectRatioHorizontalSpacingKey";
NSString *const AVVideoPixelAspectRatioVerticalSpacingKey = @"AVVideoPixelAspectRatioVerticalSpacingKey";
NSString *const AVVideoCleanApertureKey = @"AVVideoCleanApertureKey";
NSString *const AVVideoCleanApertureWidthKey = @"AVVideoCleanApertureWidthKey";
NSString *const AVVideoCleanApertureHeightKey = @"AVVideoCleanApertureHeightKey";
NSString *const AVVideoCleanApertureHorizontalOffsetKey = @"AVVideoCleanApertureHorizontalOffsetKey";
NSString *const AVVideoCleanApertureVerticalOffsetKey = @"AVVideoCleanApertureVerticalOffsetKey";
NSString *const AVAssetExportPresetPassthrough = @"AVAssetExportPresetPassthrough";

NSString *const AVVideoScalingModeKey = @"AVVideoScalingModeKey";
NSString *const AVVideoScalingModeResizeAspectFill = @"AVVideoScalingModeResizeAspectFill";

const AVCaptureSessionPreset AVCaptureSessionPreset3840x2160 = @"AVCaptureSessionPreset3840x2160";
const AVCaptureSessionPreset AVCaptureSessionPreset1920x1080 = @"AVCaptureSessionPreset1920x1080";
const AVCaptureSessionPreset AVCaptureSessionPreset1280x720 = @"AVCaptureSessionPreset1280x720";
const AVCaptureSessionPreset AVCaptureSessionPreset960x540 = @"AVCaptureSessionPreset960x540";
const AVCaptureSessionPreset AVCaptureSessionPreset640x480 = @"AVCaptureSessionPreset640x480";
const AVCaptureSessionPreset AVCaptureSessionPreset352x288 = @"AVCaptureSessionPreset352x288";
const AVCaptureSessionPreset AVCaptureSessionPreset320x240 = @"AVCaptureSessionPreset320x240";
const AVCaptureSessionPreset AVCaptureSessionPresetiFrame1280x720 = @"AVCaptureSessionPresetiFrame1280x720";
const AVCaptureSessionPreset AVCaptureSessionPresetiFrame960x540 = @"AVCaptureSessionPresetiFrame960x540";
const AVCaptureSessionPreset AVCaptureSessionPresetHigh = @"AVCaptureSessionPresetHigh";
const AVCaptureSessionPreset AVCaptureSessionPresetLow = @"AVCaptureSessionPresetLow";
const AVCaptureSessionPreset AVCaptureSessionPresetMedium = @"AVCaptureSessionPresetMedium";

const NSErrorDomain AVFoundationErrorDomain = @"AVFoundationErrorDomain";

const AVFileType AVFileTypeMPEG4 = @"public.mpeg-4";
const AVFileType AVFileTypeQuickTimeMovie = @"com.apple.quicktime-movie";
const AVFileType AVFileTypeQuickTimeAudio = @"com.apple.quicktime-audio";
const AVFileType AVFileTypeAppleM4V = @"com.apple.m4v-video";
const AVFileType AVFileTypeAppleM4A = @"com.apple.m4a-audio";
const AVFileType AVFileType3GPP = @"public.3gpp";
const AVFileType AVFileType3GPP2 = @"public.3gpp2";
const AVFileType AVFileTypeCoreAudioFormat = @"com.apple.coreaudio-format";
const AVFileType AVFileTypeWAVE = @"com.microsoft.waveform-audio";
const AVFileType AVFileTypeAIFF = @"public.aiff-audio";
const AVFileType AVFileTypeAIFC = @"public.aifc-audio";
const AVFileType AVFileTypeAMR = @"org.3gpp.adaptive-multi-rate-audio";
const AVFileType AVFileTypeMPEGLayer3 = @"public.mp3";
const AVFileType AVFileTypeSunAU = @"public.au-audio";
const AVFileType AVFileTypeAC3 = @"public.ac3-audio";
const AVFileType AVFileTypeEnhancedAC3 = @"public.enhanced-ac3-audio";
const AVFileType AVFileTypeJPEG = @"public.jpeg";
const AVFileType AVFileTypeDNG = @"com.adobe.raw-image";
const AVFileType AVFileTypeHEIC = @"public.heic";
const AVFileType AVFileTypeAVCI = @"public.avci";
const AVFileType AVFileTypeHEIF = @"public.heif";
const AVFileType AVFileTypeTIFF = @"public.tiff";
const AVFileType AVFileTypeAppleiTT = @"com.apple.itunes-timed-text";
const AVFileType AVFileTypeSCC = @"com.scenarist.closed-caption";
const AVFileType AVFileTypeAHAP = @"public.haptics-content";
const AVFileType AVFileTypeDICOM = @"org.nema.dicom";

const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmTimeDomain = @"TimeDomain";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmSpectral = @"Spectral";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmVarispeed = @"Varispeed";
const AVAudioTimePitchAlgorithm AVAudioTimePitchAlgorithmLowQualityZeroLatency = @"LowQualityZeroLatency";

const AVLayerVideoGravity AVLayerVideoGravityResize = @"AVLayerVideoGravityResize";
const AVLayerVideoGravity AVLayerVideoGravityResizeAspect = @"AVLayerVideoGravityResizeAspect";
const AVLayerVideoGravity AVLayerVideoGravityResizeAspectFill = @"AVLayerVideoGravityResizeAspectFill";

const AVMediaType AVMediaTypeAudio = @"soun";
const AVMediaType AVMediaTypeMuxed = @"muxx";
const AVMediaType AVMediaTypeVideo = @"vide";
const AVMediaType AVMediaTypeTimecode = @"tmcd";
const AVMediaType AVMediaTypeMetadata = @"meta";

NSString *const AVMediaCharacteristicVisual = @"AVMediaCharacteristicVisual";
NSString *const AVMediaCharacteristicAudible = @"AVMediaCharacteristicAudible";

// The documentation gives no string value for this key space. macOS 26.7.3 and 10.14.4 report the
// four-character code "comn", like the sibling key spaces (black-box observation; the symbol name is
// not the value). Test: tests/src/avfoundation_constants.m
const AVMetadataKeySpace AVMetadataKeySpaceCommon = @"comn";

const AVMetadataKey AVMetadataCommonKeyAlbumName = @"albumName";
const AVMetadataKey AVMetadataCommonKeyArtist = @"artist";
const AVMetadataKey AVMetadataCommonKeyArtwork = @"artwork";
const AVMetadataKey AVMetadataCommonKeyDescription = @"description";
const AVMetadataKey AVMetadataCommonKeyTitle = @"title";

const AVMetadataKey AVMetadataID3MetadataKeyUserURL = @"WXXX";

// QuickTime four-character identifiers reported by macOS 26.7.3.
const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeUserData = @"udta";

// Values observed through the public symbols on macOS 26.7.3 (black-box observation). The QuickTime metadata key
// space is the format's four-character code; the content identifier key is the documented reverse-DNS key name.
// AVAppleMakerNote_AssetIdentifier is private: it is the string "17" there. Test: tests/first-launch-closure-private-names.m
const AVMetadataKeySpace AVMetadataKeySpaceQuickTimeMetadata = @"mdta";
const AVMetadataKey AVMetadataQuickTimeMetadataKeyContentIdentifier = @"com.apple.quicktime.content.identifier";
NSString *const AVAppleMakerNote_AssetIdentifier = @"17";

// Public documentation names the ISO user data format by its registry "org.mp4ra"; the key space value
// "uiso" is the prefix of the item identifiers (uncertain: not probed on macOS). Test: tests/src/avfoundation_asset_metadata.m
const AVMetadataKeySpace AVMetadataKeySpaceISOUserData = @"uiso";
const AVMetadataFormat AVMetadataFormatISOUserData = @"org.mp4ra";
const AVMetadataKey AVMetadataQuickTimeUserDataKeyTaggedCharacteristic = @"tagc";

const AVCaptureSessionPreset AVCaptureSessionPresetPhoto = @"AVCaptureSessionPresetPhoto";

NSString *const AVCaptureDeviceTypeBuiltInWideAngleCamera = @"AVCaptureDeviceTypeBuiltInWideAngleCamera";
NSString *const AVCaptureDeviceTypeBuiltInTelephotoCamera = @"AVCaptureDeviceTypeBuiltInTelephotoCamera";
NSString *const AVCaptureDeviceTypeBuiltInUltraWideCamera = @"AVCaptureDeviceTypeBuiltInUltraWideCamera";
NSString *const AVCaptureDeviceTypeBuiltInDualCamera = @"AVCaptureDeviceTypeBuiltInDualCamera";
NSString *const AVCaptureDeviceTypeBuiltInDualWideCamera = @"AVCaptureDeviceTypeBuiltInDualWideCamera";
NSString *const AVCaptureDeviceTypeBuiltInTripleCamera = @"AVCaptureDeviceTypeBuiltInTripleCamera";
NSString *const AVCaptureDeviceTypeBuiltInTrueDepthCamera = @"AVCaptureDeviceTypeBuiltInTrueDepthCamera";
NSString *const AVCaptureDeviceTypeBuiltInLiDARDepthCamera = @"AVCaptureDeviceTypeBuiltInLiDARDepthCamera";
NSString *const AVCaptureDeviceTypeBuiltInMicrophone = @"AVCaptureDeviceTypeMicrophone";
NSString *const AVCaptureDeviceTypeMicrophone = @"AVCaptureDeviceTypeMicrophone";
NSString *const AVCaptureDeviceTypeExternalUnknown = @"AVCaptureDeviceTypeExternal";
NSString *const AVCaptureDeviceTypeExternal = @"AVCaptureDeviceTypeExternal";
NSString *const AVCaptureDeviceTypeContinuityCamera = @"AVCaptureDeviceTypeContinuityCamera";
NSString *const AVCaptureDeviceTypeDeskViewCamera = @"AVCaptureDeviceTypeDeskViewCamera";

@interface AVCaptureDeviceDiscoverySession : NSObject
@end
@implementation AVCaptureDeviceDiscoverySession
+ (id) discoverySessionWithDeviceTypes: (id) types mediaType: (id) mediaType position: (NSInteger) pos {
    return [[[self alloc] init] autorelease];
}
- (NSArray *) devices {
    return [NSArray array];
}
@end

@interface AVCapturePhotoOutput : NSObject
@end
@implementation AVCapturePhotoOutput
@end

@interface AVCapturePhotoSettings : NSObject
@end
@implementation AVCapturePhotoSettings
+ (id) photoSettings {
    return [[[self alloc] init] autorelease];
}
@end
