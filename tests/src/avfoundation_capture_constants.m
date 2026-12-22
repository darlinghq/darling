// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVFoundation constants: the strings and the number are the ones Apple's library
// holds (macOS 26.6.2, 25G83, read with dlsym inside Darling).
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(AVAssetChapterMetadataGroupsDidChangeNotification, @"AVAssetChapterMetadataGroupsDidChangeNotification")},
	{ROW(AVAssetContainsFragmentsDidChangeNotification, @"AVAssetContainsFragmentsDidChangeNotification")},
	{ROW(AVAssetDownloadTaskMediaSelectionKey, @"AVAssetDownloadTaskMediaSelectionKey")},
	{ROW(AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey, @"AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey")},
	{ROW(AVAssetDownloadTaskMinimumRequiredMediaBitrateKey, @"AVAssetDownloadTaskMinimumRequiredMediaBitrateKey")},
	{ROW(AVAssetDownloadTaskMinimumRequiredPresentationSizeKey, @"AVAssetDownloadTaskMinimumRequiredPresentationSizeKey")},
	{ROW(AVAssetDownloadTaskPrefersHDRKey, @"AVAssetDownloadTaskPrefersHDRKey")},
	{ROW(AVAssetDownloadTaskPrefersLosslessAudioKey, @"AVAssetDownloadTaskPrefersLosslessAudioKey")},
	{ROW(AVAssetDownloadedAssetEvictionPriorityDefault, @"default")},
	{ROW(AVAssetDownloadedAssetEvictionPriorityImportant, @"important")},
	{ROW(AVAssetDurationDidChangeNotification, @"AVAssetDurationDidChangeNotification")},
	{ROW(AVAssetMediaSelectionGroupsDidChangeNotification, @"AVAssetMediaSelectionGroupsDidChangeNotification")},
	{ROW(AVAssetResourceLoadingRequestStreamingContentKeyRequestRequiresPersistentKey, @"StreamingContentKeyRequestRequiresPersistentKey")},
	{ROW(AVAssetTrackSegmentsDidChangeNotification, @"AVAssetTrackSegmentsDidChangeNotification")},
	{ROW(AVAssetTrackTimeRangeDidChangeNotification, @"AVAssetTrackTimeRangeDidChangeNotification")},
	{ROW(AVAssetTrackTrackAssociationsDidChangeNotification, @"AVAssetTrackTrackAssociationsDidChangeNotification")},
	{ROW(AVAssetWasDefragmentedNotification, @"AVAssetWasDefragmentedNotification")},
	{ROW(AVFragmentedMovieContainsMovieFragmentsDidChangeNotification, @"AVFragmentedMovieContainsMovieFragmentsDidChangeNotification")},
	{ROW(AVFragmentedMovieDurationDidChangeNotification, @"AVFragmentedMovieDurationDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackSegmentsDidChangeNotification, @"AVFragmentedMovieTrackSegmentsDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackTimeRangeDidChangeNotification, @"AVFragmentedMovieTrackTimeRangeDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification, @"AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification")},
	{ROW(AVFragmentedMovieWasDefragmentedNotification, @"AVFragmentedMovieWasDefragmentedNotification")},
	{ROW(AVMovieReferenceRestrictionsKey, @"AVMovieReferenceRestrictionsKey")},
	{ROW(AVMovieShouldSupportAliasDataReferencesKey, @"AVMovieShouldSupportAliasDataReferencesKey")},
	{ROW(AVTrackAssociationTypeAudioFallback, @"fall")},
	{ROW(AVTrackAssociationTypeChapterList, @"chap")},
	{ROW(AVTrackAssociationTypeForcedSubtitlesOnly, @"forc")},
	{ROW(AVTrackAssociationTypeMetadataReferent, @"cdsc")},
	{ROW(AVTrackAssociationTypeRenderMetadataSource, @"rndr")},
	{ROW(AVTrackAssociationTypeSelectionFollower, @"folw")},
	{ROW(AVTrackAssociationTypeTimecode, @"tmcd")},
	{ROW(AVURLAssetAllowsCellularAccessKey, @"AVURLAssetAllowsCellularAccessKey")},
	{ROW(AVURLAssetAllowsConstrainedNetworkAccessKey, @"AVURLAssetAllowsConstrainedNetworkAccessKey")},
	{ROW(AVURLAssetAllowsExpensiveNetworkAccessKey, @"AVURLAssetAllowsExpensiveNetworkAccessKey")},
	{ROW(AVURLAssetHTTPCookiesKey, @"AVURLAssetHTTPCookiesKey")},
	{ROW(AVURLAssetHTTPUserAgentKey, @"AVURLAssetHTTPUserAgentKey")},
	{ROW(AVURLAssetOverrideMIMETypeKey, @"AVURLAssetOutOfBandMIMETypeKey")},
	{ROW(AVURLAssetPrimarySessionIdentifierKey, @"AVURLAssetPrimarySessionIdentifierKey")},
	{ROW(AVURLAssetReferenceRestrictionsKey, @"AVURLAssetReferenceRestrictionsKey")},
	{ROW(AVURLAssetShouldSupportAliasDataReferencesKey, @"AVURLAssetShouldSupportAliasDataReferencesKey")},
	{ROW(AVURLAssetURLRequestAttributionKey, @"AVURLAssetURLRequestAttributionKey")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonAudioSessionInterrupted, @"AVCoordinatedPlaybackSuspensionReasonAudioSessionInterrupted")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonCoordinatedPlaybackNotPossible, @"AVCoordinatedPlaybackSuspensionReasonCoordinatedPlaybackNotPossible")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonPlayingInterstitial, @"AVCoordinatedPlaybackSuspensionReasonPlayingInterstitial")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonStallRecovery, @"AVCoordinatedPlaybackSuspensionReasonStallRecovery")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonUserActionRequired, @"AVCoordinatedPlaybackSuspensionReasonUserActionRequired")},
	{ROW(AVCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime, @"AVCoordinatedPlaybackSuspensionReasonUserIsChangingCurrentTime")},
	{ROW(AVPlaybackCoordinatorOtherParticipantsDidChangeNotification, @"AVPlaybackCoordinatorOtherParticipantsDidChangeNotification")},
	{ROW(AVPlaybackCoordinatorSuspensionReasonsDidChangeNotification, @"AVPlaybackCoordinatorSuspensionReasonsDidChangeNotification")},
	{ROW(AVPlayerIntegratedTimelineSnapshotsOutOfSyncNotification, @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncNotification")},
	{ROW(AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged, @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonCurrentSegmentChanged")},
	{ROW(AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey, @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonKey")},
	{ROW(AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged, @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonLoadedTimeRangesChanged")},
	{ROW(AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged, @"AVPlayerIntegratedTimelineSnapshotsOutOfSyncReasonSegmentsChanged")},
	{ROW(AVPlayerInterstitialEventJoinCue, @"EventJoinCue")},
	{ROW(AVPlayerInterstitialEventLeaveCue, @"EventLeaveCue")},
	{ROW(AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeErrorKey, @"AssetListResponseStatusDidChangeErrorKey")},
	{ROW(AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeEventKey, @"AssetListResponseStatusDidChangeEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeNotification, @"AssetListResponseStatusDidChangeNotification")},
	{ROW(AVPlayerInterstitialEventMonitorAssetListResponseStatusDidChangeStatusKey, @"AssetListResponseStatusDidChangeStatusKey")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventDidChangeNotification, @"CurrentEventDidChangeNotification")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeEventKey, @"CurrentEventSkippableStateDidChangeEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeNotification, @"CurrentEventSkippableStateDidChange")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeSkipControlLabelKey, @"CurrentEventSkippableStateDidChangeSkipControlLabelKey")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippableStateDidChangeStateKey, @"CurrentEventSkippableStateDidChangeStateKey")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippedEventKey, @"CurrentEventSkippedEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorCurrentEventSkippedNotification, @"CurrentEventSkipped")},
	{ROW(AVPlayerInterstitialEventMonitorEventsDidChangeNotification, @"EventsDidChangeNotification")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventDidFinishDidPlayEntireEventKey, @"InterstitialEventDidFinishDidPlayEntireEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventDidFinishEventKey, @"InterstitialEventDidFinishEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventDidFinishNotification, @"InterstitialEventDidFinish")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventDidFinishPlayoutTimeKey, @"InterstitialEventDidFinishPlayoutTimeKey")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledErrorKey, @"InterstitialEventWasUnscheduleErrorKey")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledEventKey, @"InterstitialEventWasUnscheduleEventKey")},
	{ROW(AVPlayerInterstitialEventMonitorInterstitialEventWasUnscheduledNotification, @"InterstitialEventWasUnscheduled")},
	{ROW(AVPlayerInterstitialEventMonitorScheduleRequestCompletedNotification, @"InterstitialScheduleRequestCompleted")},
	{ROW(AVPlayerInterstitialEventMonitorScheduleRequestErrorKey, @"InterstitialScheduleRequestCompletedErrorKey")},
	{ROW(AVPlayerInterstitialEventMonitorScheduleRequestIdentifierKey, @"InterstitialScheduleRequestCompletedIdentifierKey")},
	{ROW(AVPlayerInterstitialEventMonitorScheduleRequestResponseKey, @"InterstitialScheduleRequestCompletedResponseKey")},
	{ROW(AVPlayerInterstitialEventNoCue, @"EventNoCue")},
	{ROW(AVPlayerItemLegibleOutputTextStylingResolutionDefault, @"AVPlayerItemLegibleOutputTextStylingResolutionDefault")},
	{ROW(AVPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly, @"AVPlayerItemLegibleOutputTextStylingResolutionSourceAndRulesOnly")},
	{ROW(AVPlayerItemRecommendedTimeOffsetFromLiveDidChangeNotification, @"AVPlayerItemRecommendedTimeOffsetFromLiveDidChangeNotification")},
	{ROW(AVPlayerItemTimeJumpedOriginatingParticipantKey, @"AVPlayerItemTimeJumpedOriginatingParticipantKey")},
	{ROW(AVPlayerItemTrackVideoFieldModeDeinterlaceFields, @"AVPlayerItemTrackVideoFieldModeDeinterlaceFields")},
	{ROW(AVPlayerRateDidChangeNotification, @"AVPlayerRateDidChangeNotification")},
	{ROW(AVPlayerRateDidChangeOriginatingParticipantKey, @"AVPlayerRateDidChangeOriginatingParticipantKey")},
	{ROW(AVPlayerRateDidChangeReasonAppBackgrounded, @"AVPlayerRateDidChangeReasonAppBackgrounded")},
	{ROW(AVPlayerRateDidChangeReasonAudioSessionInterrupted, @"AVPlayerRateDidChangeReasonAudioSessionInterrupted")},
	{ROW(AVPlayerRateDidChangeReasonKey, @"AVPlayerRateDidChangeReasonKey")},
	{ROW(AVPlayerRateDidChangeReasonPlayheadReachedLiveEdge, @"AVPlayerRateDidChangeReasonPlayheadReachedLiveEdge")},
	{ROW(AVPlayerRateDidChangeReasonReversePlaybackReachedStartOfSeekableRange, @"AVPlayerRateDidChangeReasonReversePlaybackReachedStartOfSeekableRange")},
	{ROW(AVPlayerRateDidChangeReasonSetRateCalled, @"AVPlayerRateDidChangeReasonSetRateCalled")},
	{ROW(AVPlayerRateDidChangeReasonSetRateFailed, @"AVPlayerRateDidChangeReasonSetRateFailed")},
	{ROW(AVPlayerWaitingDuringInterstitialEventReason, @"AVPlayerWaitingDuringInterstitialEventReason")},
	{ROW(AVPlayerWaitingForCoordinatedPlaybackReason, @"AVPlayerWaitingForCoordinatedPlaybackReason")},
	{ROW(AVCaptureInputPortFormatDescriptionDidChangeNotification, @"AVCaptureInputPortFormatDescriptionDidChangeNotification")},
	{ROW(AVCaptureReactionTypeBalloons, @"ReactionBalloons")},
	{ROW(AVCaptureReactionTypeConfetti, @"ReactionConfetti")},
	{ROW(AVCaptureReactionTypeFireworks, @"ReactionFireworks")},
	{ROW(AVCaptureReactionTypeHeart, @"ReactionHeart")},
	{ROW(AVCaptureReactionTypeLasers, @"ReactionLasers")},
	{ROW(AVCaptureReactionTypeRain, @"ReactionRain")},
	{ROW(AVCaptureReactionTypeThumbsDown, @"ReactionThumbsDown")},
	{ROW(AVCaptureReactionTypeThumbsUp, @"ReactionThumbsUp")},
	{ROW(AVCaptureSceneMonitoringStatusNotEnoughLight, @"AVCaptureSceneMonitoringStatusNotEnoughLight")},
	{ROW(AVCaptureSessionInterruptionEndedNotification, @"AVCaptureSessionInterruptionEndedNotification")},
	{ROW(AVCaptureSessionWasInterruptedNotification, @"AVCaptureSessionWasInterruptedNotification")},
	{ROW(AVSpatialCaptureDiscomfortReasonNotEnoughLight, @"AVSpatialCaptureDiscomfortReasonNotEnoughLight")},
	{ROW(AVSpatialCaptureDiscomfortReasonSubjectTooClose, @"AVSpatialCaptureDiscomfortReasonSubjectTooClose")},
	{ROW(AVContentKeyRequestProtocolVersionsKey, @"ProtocolVersionsKey")},
	{ROW(AVContentKeyRequestRandomDeviceIdentifierSeedKey, @"RandomDeviceIdentifierSeedKey")},
	{ROW(AVContentKeyRequestRequiresValidationDataInSecureTokenKey, @"RequiresValidationDataInSecureTokenKey")},
	{ROW(AVContentKeyRequestRetryReasonReceivedObsoleteContentKey, @"ReceivedObsoleteKeyResponse")},
	{ROW(AVContentKeyRequestRetryReasonReceivedResponseWithExpiredLease, @"ReceivedKeyResponseWithExpiredLease")},
	{ROW(AVContentKeyRequestRetryReasonTimedOut, @"ReceivedKeyResponseAfterSPCTimedOut")},
	{ROW(AVContentKeyRequestShouldRandomizeDeviceIdentifierKey, @"ShouldRandomizeDeviceIdentifierKey")},
	{ROW(AVContentKeySessionServerPlaybackContextOptionProtocolVersions, @"ProtocolVersionsKey")},
	{ROW(AVContentKeySessionServerPlaybackContextOptionServerChallenge, @"ServerChallenge")},
	{ROW(AVContentKeySystemAuthorizationToken, @"AuthorizationTokenSystem")},
	{ROW(AVContentKeySystemClearKey, @"ClearKeySystem")},
	{ROW(AVContentKeySystemFairPlayStreaming, @"FairPlayStreaming")},
	{ROW(AVStreamingKeyDeliveryContentKeyType, @"com.apple.streamingkeydelivery.contentkey")},
	{ROW(AVStreamingKeyDeliveryPersistentContentKeyType, @"com.apple.streamingkeydelivery.persistentcontentkey")},
	{ROW(AVSampleBufferDisplayLayerOutputObscuredDueToInsufficientExternalProtectionDidChangeNotification, @"AVSampleBufferDisplayLayerOutputObscuredDueToInsufficientExternalProtectionDidChangeNotification")},
	{ROW(AVSampleBufferDisplayLayerReadyForDisplayDidChangeNotification, @"AVSampleBufferDisplayLayerReadyForDisplayDidChangeNotification")},
	{ROW(AVSampleBufferVideoRendererDidFailToDecodeNotification, @"AVSampleBufferVideoRendererDidFailToDecodeNotification")},
	{ROW(AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey, @"AVSampleBufferVideoRendererDidFailToDecodeNotificationErrorKey")},
	{ROW(AVSampleBufferVideoRendererRequiresFlushToResumeDecodingDidChangeNotification, @"AVSampleBufferVideoRendererRequiresFlushToResumeDecodingDidChangeNotification")},
};

#define NUMBER_ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	const CFTimeInterval *constant;
	CFTimeInterval expected;
} numberRows[] = {
	{NUMBER_ROW(AVCoreAnimationBeginTimeAtZero, 1e-100)},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
		for (size_t i = 0; i < sizeof(numberRows) / sizeof(numberRows[0]); i++) {
			if (*numberRows[i].constant != numberRows[i].expected) {
				printf("FAIL: %s is %g, expected %g\n", numberRows[i].name, *numberRows[i].constant, numberRows[i].expected);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
