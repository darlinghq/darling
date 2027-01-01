/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <MediaPlaybackCore/MediaPlaybackCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "MediaPlaybackCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

MEDIAPLAYBACKCORE_EXPORT NSString * const MPCAssistantErrorDomain = @"MPAssistantErrorDomain";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCAssistantMediaRemoteSendCommandErrorCodeUserInfoKey = @"MediaRemoteSendCommandErrorCode";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCAssistantMediaRemoteSendCommandErrorDomain = @"MPCAssistantMediaRemoteSendCommandErrorDomain";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCAssistantXSchemeURLErrorDomain = @"MPCAssistantXSchemeURLError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCEnginePlayerErrorDomain = @"MPCEnginePlayerError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCErrorDomain = @"MPCError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCErrorUserInfoKeyLeaseStatus = @"MPCErrorUserInfoKeyLeaseStatus";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCErrorUserInfoKeyMetricsDictionary = @"MPCErrorUserInfoKeyMetricsDictionary";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCErrorUserInfoKeyStoreDialogDictionary = @"MPCErrorUserInfoKeyStoreDialogDictionary";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCExternalContentErrorDomain = @"MPCExternalContentError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCJinglePlayActivityReportingControllerDidFlushEventsNotification = @"MPCJinglePlayActivityReportingControllerDidFlushEventsNotification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent = @"MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent = @"MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCModelRadioQueueFeederErrorDomain = @"MPCModelRadioQueueFeederError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCModelStorePlaybackItemsRequestClientIdentifierMusic = @"com.apple.Music";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCMusicBehaviorErrorDomain = @"MPCMusicBehaviorError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCMusicPlaybackContextSharePlayErrorDomain = @"MPCMusicPlaybackContextSharePlayError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCMusicSharePlayBehaviorErrorDomain = @"MPCMusicSharePlayBehaviorError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCNowPlayingContentItemUserInfoKeyIsPreview = @"preview";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityReportingControllerDidFlushEventsNotification = @"MPCJinglePlayActivityReportingControllerDidFlushEventsNotification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent = @"MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent = @"MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndEventEndTimeKey = @"MPCPlayActivityUtilitiesPlayEndEventEndTimeKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndEventIsNaturalTransitionKey = @"MPCPlayActivityUtilitiesPlayEndEventIsNaturalTransitionKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndEventSharedSessionIdKey = @"MPCPlayActivityUtilitiesPlayEndEventSharedSessionIdKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndEventSharedSessionParticipantCountKey = @"MPCPlayActivityUtilitiesPlayEndEventSharedSessionParticipantCountKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndEventStartTimeKey = @"MPCPlayActivityUtilitiesPlayEndEventStartTimeKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayEndNotification = @"MPCPlayActivityUtilitiesPlayEndNotification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayActivityUtilitiesPlayStartNotification = @"MPCPlayActivityUtilitiesPlayStartNotification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyActive = @"active";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyDelegated = @"delegated";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyDeviceHouseholdIdentifier = @"household-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyExplicitContentAllowed = @"explicit-allowed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyMusicSubscriptionStatus = @"subscription-status";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyPrivateListeningEnabled = @"private-listening-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyStoreAccountIdentifier = @"store-account-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAccountMetadataKeyStoreFrontIdentifier = @"store-front-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAudioRouteMetadataKeyDescription = @"route-description";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventAudioRouteMetadataKeyIsAirPlay = @"route-is-airplay";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyIsCollaborativePlaylist = @"container-is-collaborative-playlist";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyIsPlaylistFolder = @"container-is-playlist-folder";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyPlaylistVersionHash = @"container-playlist-version-hash";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyRadioStationSubtype = @"container-radio-subtype";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyRadioStationType = @"container-radio-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventContainerMetadataKeyTitle = @"container-title";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyApplicationBundleIdentifier = @"application-bundle-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyApplicationName = @"application-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyApplicationVersion = @"application-version";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyDeviceModel = @"device-model";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyDeviceName = @"device-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyDeviceSoftwareVariant = @"device-software-variant";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyFocusModePrivateListeningEnabled = @"focus-mode-private-listening-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemBuild = @"system-build";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemName = @"system-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemVersion = @"system-version";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventDeviceMetadataKeyPrivateListeningEnabled = @"private-listening-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetCacheAge = @"item-asset-cache-age";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetEndpointType = @"item-asset-endpoint-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetLocation = @"item-asset-location";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetProtectionType = @"item-asset-protection-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetSource = @"item-asset-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetType = @"item-asset-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetURL = @"item-asset-url";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentDeploymentID = @"experiment-deployment-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentID = @"experiment-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentTreatmentID = @"experiment-treatment-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOfflinePlaybackKeys = @"item-asset-has-offline-keys";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOnlinePlaybackKeys = @"item-asset-has-online-keys";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyIsDelegatedPlayback = @"item-asset-is-delegated-playback";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyIsSubscriptionContent = @"item-asset-is-subscription-content";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetLoadInfoKeyPlayerItemIdentifier = @"player-item-identifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyExplanation = @"audio-asset-type-selection-explanation";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyJustification = @"audio-asset-type-selection-justification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormat = @"active-format";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormatJustification = @"active-format-justification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyAlternateFormats = @"alternate-formats";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyPreferredTiers = @"preferred-tiers";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyRoute = @"route";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatMetadataKeyTargetFormat = @"target-format";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyExplanation = @"audio-format-selection-explanation";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyFormat = @"audio-format-selection-format";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyJustification = @"audio-format-selection-justification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyArtistUploaded = @"item-artist-uploaded";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyDiscNumber = @"disc-number";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyDuration = @"item-duration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyEndBoundary = @"item-end-boundary";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyExplicitTreatment = @"explicit-treatment";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyHasVideo = @"item-has-video";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyInitialPosition = @"item-initial-position";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPlaceholderItem = @"item-is-placeholder";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastAssetURL = @"podcast-asset-url";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastContentGUID = @"podcast-content-guid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastFeedURL = @"podcast-feed-url";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastIsSubscribable = @"podcast-subscribable";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastItemType = @"podcast-item-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastMediaType = @"podcast-media-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastMusicSubscriptionInformation = @"podcast-music-subscription-information";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastNewsSubscriptionInformation = @"podcast-news-subscription-information";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastPageContext = @"podcast-page-context";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastPlaybackSettingsSource = @"podcast-playback-setting-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastPreferredRate = @"podcast-preferred-rate";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastPriceType = @"podcast-price-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastStoreID = @"podcast-store-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyPodcastSubscriptionState = @"podcast-subscription-state";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyRequiresMusicPlayActivity = @"requires-mpaf";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyStartBoundary = @"item-start-boundary";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyStartItem = @"item-is-start-item";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyTitle = @"item-title";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyTrackNumber = @"track-number";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventItemMetadataKeyUsesBookmarking = @"uses-bookmarking";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAVPlayerItemIdentifier = @"av-player-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAVPlayerItemPerformanceMetrics = @"av-player-item-performance-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAccountIdentifier = @"account-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAccountMetadata = @"account-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAccountRectificationPreviousAccountIdentifier = @"previous-account-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAccountRectificationQueueSectionIdentifier = @"rectification-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAccountRectificationReason = @"rectification-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAudioRenderingMode = @"audio-rendering-mode";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAudioRoute = @"audio-route";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAudioRouteMetadata = @"route-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyAudioRouteShouldPause = @"route-should-pause";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyBlocksPlayback = @"blocks-playback";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerHasIndeterminateDuration = @"container-indeterminate-duration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerIdentifiers = @"container-ids";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerKind = @"container-kind";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerMetadata = @"container-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerNestedContainer = @"nested-container";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyContainerQueueSectionIdentifier = @"queue-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyErrorForResolution = @"error-for-resolution";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyErrorResolutionType = @"resolution-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyEventTimeOffset = @"event-time-offset";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyHLSMetadataWaitTime = @"hls-metadata-wait-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyIncomingItemQueueItemIdentifier = @"incoming-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyIncomingItemQueueSectionIdentifier = @"incoming-item-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyInterruptProcessName = @"interrupt-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyInterruptShouldResume = @"interrupt-should-resume";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAVMetricEventData = @"item-avmetric-event-data";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAVMetricEventName = @"item-avmetric-event-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetLoadError = @"asset-load-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetLoadInfo = @"asset-load-info";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyCachedResponse = @"key-cached-response";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyDescriptor = @"asset-skd";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestError = @"key-request-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestOptions = @"key-request-options";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAudioAssetTypeSelectionMetadata = @"item-audio-asset-type-selection-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAudioFormatMetadata = @"item-audio-format-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemAudioFormatSelectionMetadata = @"item-audio-format-selection-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemConfiguredEQ = @"item-configured-eq";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemConfiguredLoudnessInfo = @"item-configured-loudness";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemConfiguredSoundCheckVolumeNormalization = @"item-configured-sc-vol-normalization";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemDidPlayToEnd = @"item-did-play-to-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemEndPosition = @"item-end-position";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemExpectedStartPosition = @"item-expected-start-position";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemIdentifiers = @"item-ids";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemKind = @"item-kind";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemMetadata = @"item-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemPositionJumpIdentifier = @"item-jump-identifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemPositionJumpIsUserInitiated = @"item-jump-user-initiated";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemQueueItemIdentifier = @"queue-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemQueueSectionIdentifier = @"queue-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRTCServiceIdentifier = @"rtc-service-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRadioTrackInformation = @"radio-track-info";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRate = @"item-rate";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRateChangeParticipantID = @"item-rate-change-participant-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRateChangePosition = @"item-rate-change-position";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRateChangeReason = @"item-rate-change-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemRateChangeSource = @"item-rate-change-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemStartPosition = @"item-start-position";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemStreamEndQueueItemIdentifier = @"item-end-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemStreamIdentifier = @"item-stream-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemStreamStartQueueItemIdentifier = @"item-start-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTimedMetadata = @"item-timed-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionAverageRate = @"transition-average-rate";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionCancellationReason = @"transition-cancellation-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemSourceTime = @"transition-incoming-item-source-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemTargetTime = @"transition-incoming-item-target-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemSourceTime = @"transition-outgoing-item-source-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemTargetTime = @"transition-outgoing-item-target-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionParameters = @"transition-parameters";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionProvided = @"transition-provided";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyItemTransitionType = @"transition-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkConstrained = @"network-constrained";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkExpensive = @"network-expensive";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkHighQuality = @"network-high-quality";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkMetrics = @"network-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkOperationReason = @"network-operation-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkOperationType = @"network-operation-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkReachabilityPredictions = @"network-reachability-predictions";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkRequestContextInfo = @"network-request-context-info";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkRequestID = @"network-request-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkRequestInitiator = @"network-request-initiator";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkRequestName = @"network-request-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkRequestURL = @"network-request-url";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkResponseHeaders = @"network-response-headers";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkResponseStatusCode = @"network-response-status-code";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkServerReachability = @"network-reachability";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkSignalInfo = @"network-signal-info";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkSignalStrength = @"network-signal-strength";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkTaskError = @"network-task-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkTaskID = @"network-task-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyNetworkType = @"network-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueItemIdentifier = @"outgoing-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueSectionIdentifier = @"outgoing-item-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPerformanceMetrics = @"perf-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlaybackBehaviorMetadata = @"playback-behavior-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlayerIdentifier = @"player-identifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlayerItemReportingIdentifier = @"player-item-reporting-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlayerItems = @"player-items";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlayerOperation = @"player-operation";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyPlayerOperationReason = @"player-operation-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQOSToolkitMetrics = @"qos-toolkit-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueAccountIdentifier = @"account-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueAdjustedStartItemIdentifiers = @"queue-adjusted-start-item-ids";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueItemIdentifier = @"queue-item-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueLoadError = @"queue-load-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueuePrivateListeningSource = @"private-listening-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueRTCServiceIdentifier = @"queue-rtc-service-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueReportingMetadata = @"queue-reporting-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueSectionIdentifier = @"queue-section-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueSectionItemCount = @"queue-section-item-count";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyQueueStartItemIdentifiers = @"queue-start-item-ids";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyReloadCurrentItemError = @"reload-current-item-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyReloadCurrentItemReason = @"reload-current-item-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandAssociatedParticipantID = @"remote-control-associated-participant-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandIdentifier = @"remote-control-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandInternalStatus = @"remote-control-internal-status";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandOptions = @"remote-control-options";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueData = @"remote-control-queue-data";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueImmediatePlayback = @"remote-control-queue-start";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandSource = @"remote-control-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandStatus = @"remote-control-status";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommandType = @"remote-control-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyRemoteControlCommands = @"remote-control-commands";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationAVTime = @"session-activation-av-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationActivated = @"session-activation-activated";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationAttempts = @"session-activation-attempts";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationClientTime = @"session-activation-client-time";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationCommandID = @"session-activation-command-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationError = @"session-activation-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionActivationID = @"session-activation-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionBehaviorType = @"behavior-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionDeviceMetadata = @"device-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionEnhanceDialogue = @"enhance-dialogue";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionIdentifier = @"session-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionMigrationError = @"session-migration-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionRestorationError = @"session-restoration-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySessionReuseReason = @"session-reuse-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionEventReason = @"shared-session-event-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionEventRouteType = @"shared-session-event-route-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionIdentifier = @"shared-session-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionIsReconnect = @"shared-session-is-reconnect";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionOriginatingParticipant = @"originating-participant";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionQueueParticipants = @"participants";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionSynchronizationError = @"shared-sync-error";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySharedSessionType = @"shared-session-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeySupportsVocalAttenuation = @"supports-vocal-attenuation";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyTimeControlStatus = @"time-control-status";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyTimeControlStatusReason = @"time-control-status-reason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationAvailable = @"vocal-attenuation-available";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationConfigured = @"vocal-attenuation-configured";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationEnabled = @"vocal-attenuation-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationGlitches = @"vocal-attenuation-statistics-glitches";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationMax = @"vocal-attenuation-statistics-max";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationMean = @"vocal-attenuation-statistics-mean";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationProcessingDelay = @"vocal-attenuation-processing-delay";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationSamples = @"vocal-attenuation-statistics-samples";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationStandardDeviation = @"vocal-attenuation-statistics-stdev";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPayloadKeyVocalAttenuationThermalLevel = @"vocal-attenuation-statistics-thermal";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyAutoplayMode = @"autoplay-mode";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyCrossfadeDuration = @"crossfade-duration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyRepeatType = @"repeat-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyShuffleType = @"shuffle-type";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionSettingsSource = @"transition-settings-source";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionStyle = @"transition-style";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionsEnabled = @"transitions-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyUserTransitionPreference = @"user-transition-preference";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationBundleIdentifier = @"application-bundle-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationVersion = @"application-version";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyFeatureName = @"feature-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyPlaybackContextClassName = @"playback-context-class-name";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyPrivateListeningEnabled = @"private-listening-enabled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyQueueGroupingID = @"queue-grouping-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeyRecommendationData = @"reco-data";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeySiriReferenceIdentifier = @"siri-ref-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventQueueReportingMetadataKeySiriWHAMetrics = @"siri-wha-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeAccountBegin = @"account-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeAccountRectification = @"account-rectification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeAccountUpdate = @"account-update";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeApplicationBackground = @"application-background";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeApplicationForeground = @"application-foreground";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeApplicationTermination = @"application-termination";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeAudioRenderingModeChanged = @"audio-rendering-mode-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeAudioRouteChanged = @"audio-route-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeContainerBegin = @"container-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeContainerEnd = @"container-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeDeviceChanged = @"device-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeErrorResolution = @"error-resolution";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeInterruptBegin = @"interrupt-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeInterruptEnd = @"interrupt-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAVMetric = @"item-avmetric";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAssetLoadBegin = @"asset-load-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAssetLoadEnd = @"asset-load-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestBegin = @"item-key-request-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestEnd = @"item-key-request-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAudioAssetSelection = @"asset-selection";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAudioFormatChanged = @"audio-format-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemAudioFormatSelection = @"audio-format-selection";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemBegin = @"item-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemBufferFinish = @"item-buffer-finish";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemBufferReady = @"item-buffer-ready";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemBufferStall = @"item-buffer-stall";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemConfigurationBegin = @"item-configuration-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemConfigurationEnd = @"item-configuration-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemEnd = @"item-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemFailedToPlayToEnd = @"item-failed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemFirstAudioFrameRender = @"item-first-audio-frame";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemFirstVideoFrameRender = @"item-first-video-frame";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemHLSStreamBegin = @"item-hls-stream-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemHLSStreamEnd = @"item-hls-stream-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemHLSTimedMetadataBegin = @"item-hls-timed-metadata-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemHLSTimedMetadataEnd = @"item-hls-timed-metadata-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemPause = @"item-pause";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemPlaceholderBegin = @"item-placeholder-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemPlaceholderEnd = @"item-placeholder-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemPositionJump = @"item-position-jump";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemPositionTick = @"item-position-tick";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemRateChanged = @"item-rate-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemReadyForMetrics = @"item-ready-for-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemReadyToPlay = @"item-ready-to-play";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemResume = @"item-resume";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTimedMetadataPing = @"item-timed-metadata-ping";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTransitionCancelled = @"item-transition-cancelled";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTransitionCreated = @"item-transition-created";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTransitionDidEnd = @"transition-did-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTransitionDidReachPivotPoint = @"transition-did-reach-pivot-point";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemTransitionWillStart = @"transition-will-start";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemUpdate = @"item-update";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeItemVocalAttenuationChanged = @"item-vocal-attenuation-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeMediaServicesLost = @"media-server-died";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeMediaServicesPurge = @"media-server-purge";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeMediaServicesReset = @"media-server-reset";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkOperation = @"network-operation";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkReachabilityChanged = @"network-reachability-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkReachabilityPredictions = @"network-reachability-predictions";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTaskBegin = @"network-task-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTaskEnd = @"network-task-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTaskMetrics = @"network-task-metrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTaskResponse = @"network-task-response";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTaskResume = @"network-task-resume";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeNetworkTypeChanged = @"network-type-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeOverlappedPlaybackDidEnd = @"overlapped-playback-did-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeOverlappedPlaybackWillStart = @"overlapped-playback-will-start";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePerformanceReport = @"perf-report";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePlaybackBehaviorChanged = @"playback-behavior-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePlayerOperationBegin = @"player-operation-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePlayerOperationEnd = @"player-operation-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePolicyEnforcementBegin = @"policy-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypePolicyEnforcementEnd = @"policy-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeQueueAdd = @"queue-add";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeQueueLoadBegin = @"queue-load-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeQueueLoadEnd = @"queue-load-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeReloadCurrentItemBegin = @"reload-current-item-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeReloadCurrentItemEnd = @"reload-current-item-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeRemoteControlCommandBegin = @"remote-control-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeRemoteControlCommandDelivered = @"remote-control-delivered";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeRemoteControlCommandEnd = @"remote-control-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeRemoteControlCommandTimeout = @"remote-control-timeout";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeRemoteControlCommandsChanged = @"remote-control-commands-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionActivationBegin = @"session-activation-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionActivationEnd = @"session-activation-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionBegin = @"session-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionChanged = @"session-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionEnd = @"session-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionMigrateBegin = @"session-migrate-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionMigrateEnd = @"session-migrate-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionReset = @"session-reset";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionRestoreBegin = @"session-restore-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionRestoreEnd = @"session-restore-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionReuse = @"session-reuse";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSessionWillBegin = @"session-will-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSharedSessionBegin = @"shared-session-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSharedSessionEnd = @"shared-session-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSharedSessionParticipantsChanged = @"shared-session-participants-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSharedSessionSynchronizationBegin = @"shared-session-synchronization-begin";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeSharedSessionSynchronizationEnd = @"shared-session-synchronization-end";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeTimeControlStatusChanged = @"time-control-status-changed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineEventTypeVocalAttenuationSessionStatistics = @"vocal-attenuation-statistics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineFirstAudioFrameDateKey = @"MPCPlaybackEngineFirstAudioFrameDateKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineFirstAudioFrameNotification = @"MPCPlaybackEngineFirstAudioFrameNotification";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackEngineInternalErrorDomain = @"MPCPlaybackEngineInternalError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlaybackSessionManagerErrorDomain = @"MPCPlaybackSessionManagerError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerCommandDialogActionTitlePlayOnlyForMe = @"MPC_PLAY_ONLY_FOR_ME";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerEnqueueErrorDomain = @"MPCPlayerEnqueueError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerRequestErrorDomain = @"MPCPlayerRequestError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerResponseTracklistDisplaySectionAutoPlayItems = @"MPCPlayerResponseTracklistDisplaySectionAutoPlayItems";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerResponseTracklistDisplaySectionNextItems = @"MPCPlayerResponseTracklistDisplaySectionNextItems";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerResponseTracklistDisplaySectionPlayingItem = @"MPCPlayerResponseTracklistDisplaySectionPlayingItem";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerResponseTracklistDisplaySectionPreviousItems = @"MPCPlayerResponseTracklistDisplaySectionPreviousItems";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPlayerResponseTracklistDisplaySectionUpNextItems = @"MPCPlayerResponseTracklistDisplaySectionUpNextItems";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCPodcastsBehaviorErrorDomain = @"MPCPodcastsBehaviorError";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCQueueControllerBehaviorMusicDialogOptionActionClearQueue = @"clearQueue";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCQueueControllerBehaviorMusicDialogOptionSelectedActionKey = @"selectedAction";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetOriginLibrary = @"library";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetOriginRadio = @"radio";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetOriginSubscription = @"subscription";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetOriginUnknown = @"originUnknown";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeHLS = @"hls";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeMovie = @"movie";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeMusicVideo = @"musicVideo";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypePlaylistEntry = @"playlistEntry";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeSong = @"song";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeTVEpisode = @"tvEpisode";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCAssetTypeUnknown = @"typeUnknown";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonEndSession = @"endSession";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonFail = @"fail";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonNatural = @"natural";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonPlayItemInQueue = @"select-song";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonSkip = @"skip";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCItemEndReasonUnknown = @"unknown";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCMediaIdentifierKeyAdamID = @"adamid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCMediaIdentifierKeyAssetAdamID = @"aadamid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCMediaIdentifierKeyPurchasedAdamID = @"padamid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCMediaIdentifierKeySubscriptionAdamID = @"sadamid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyAccountStorefrontID = @"StorefrontID";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyAnalyticSignature = @"analyticSignature";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyAssetLoadDuration = @"createAssetDuration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyAssetPreloaded = @"assetPreloaded";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyCommandSendTime = @"commandSendTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyErrorCode = @"errorCode";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyErrorDomain = @"errorDomain";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyErrorForResolution = @"errorResolution";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyErrorJSON = @"errorJSON";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyErrorResolutionType = @"errorResolutionType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyEventDate = @"date";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyEventTimeFormatted = @"formattedTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyEventType = @"event";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyFinalNetworkType = @"finalNetworkType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialItemLoadDuration = @"initialItemLoadDuration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialItemPreloaded = @"initialItemPreloaded";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialNetworkType = @"initialNetworkType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialQueueFeatureName = @"initialQueueFeatureName";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialQueueLoadDuration = @"initialQueueLoadDuration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialQueuePreloaded = @"initialQueuePreloaded";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyInitialQueueType = @"initialQueueType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadAssetURLScheme = @"urlScheme";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadAudioType = @"audioType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadBagWaitTime = @"bagWaitTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadCommandEvents = @"assetLoadCommandEvents";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadConfigurationHLSMetadataTime = @"itemConfigHLSWaitTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadConfigurationWaitTime = @"itemConfigWaitTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadEndpointType = @"endpointType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadHasOfflinePlaybackKeys = @"hasOfflineKeys";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadHasOnlinePlaybackKeys = @"hasOnlineKeys";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadHostName = @"ContentHostname";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadInfoSource = @"assetInfoSource";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadIsDelegatedPlayback = @"isDelegated";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadIsSubscriptionContent = @"isSubscription";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadLeaseWaitTime = @"leaseWaitTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadMediaRedownloadWaitTime = @"redownloadTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadReadyToPlayWaitTime = @"readyToPlayTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadSubscriptionLoadWaitTime = @"subscriptionWaitTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetLoadSuzeLeaseWaitTime = @"suzeLeaseTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemAssetType = @"assetType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemEndReason = @"endReason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemIsCurrent = @"isCurrentItem";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemIsHLS = @"isHLS";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemKeyStartItem = @"queueStartItem";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemQueueSize = @"itemQueueSize";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyItemSessionStartItem = @"sessionStartItem";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyMediaIdentifier = @"MediaIdentifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyNetworkChangeCount = @"networkChangeCount";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyNetworkType = @"networkType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyPerceivedPlayStartTime = @"perceivedPlayStartTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyPlayerItemReportingID = @"playerItemReportingID";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyPreviousItemAssetType = @"previousItemAssetType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyPreviousItemEndReason = @"previousItemEndReason";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQOSToolkitMetrics = @"qosToolkitMetrics";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueEndpoint = @"queueEndpoint";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueIdentifier = @"queueIdentifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueIsInitial = @"initialQueue";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueLoadDuration = @"queueLoadDuration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueLoadNetworkingWaitTime = @"queueLoadNetworkTime";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueSize = @"items";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueSourceBundleID = @"queueBundleID";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyQueueType = @"queueType";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyServiceName = @"serviceName";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeySessionIdentifier = @"sessionIdentifier";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeySessionItemsFailed = @"itemsFailed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeySessionItemsPlayed = @"itemsPlayed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeySessionQueuesAdded = @"queuesAdded";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeySessionQueuesFailed = @"queuesFailed";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCPayloadKeyStateRestoration = @"stateRestoration";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCRadioIdentifierKeyStationEventID = @"raidev";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRTCRadioIdentifierKeyStationStringID = @"raid";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRemoteCommandEventOptionPauseFadeoutDurationKey = @"MPCRemoteCommandEventOptionPauseFadeoutDurationKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRemoteCommandEventOptionShouldPlayInsertedContent = @"MPCRemoteCommandEventOptionShouldPlayInsertedContent";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCRemoteCommandEventOptionSkipImmediatelyKey = @"MPCRemoteCommandEventOptionSkipImmediatelyKey";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCScriptedLooperErrorDomain = @"MPCScriptedLooperErrorDomain";
MEDIAPLAYBACKCORE_EXPORT NSString * const MPCSuntoryErrorDomain = @"MPCSuntoryError";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyApplicationSourceVersion = @"application-source-version";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyApplicationUUID = @"application-uuid";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyDeviceGUID = @"device-guid";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyInternalCarry = @"internal-carry";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyMediaFrameworks = @"media-frameworks";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventDeviceMetadataKeyUserAgent = @"user-agent";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventPayloadKeyQueueDelegatedAccountIdentifier = @"queue-delegated-account-id";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventPayloadKeyQueueDelegatedAccountMetadata = @"queue-delegated-account-metadata";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventPayloadKeyQueueDescription = @"queue-description";
MEDIAPLAYBACKCORE_EXPORT NSString * const _MPCPlaybackEngineEventQueueReportingMetadataKeyDelegatedDeviceMetadata = @"device-metadata";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define MEDIAPLAYBACKCORE_STUB_FN(fn) MEDIAPLAYBACKCORE_EXPORT void *fn(void) { return NULL; }
MEDIAPLAYBACKCORE_STUB_FN(MPCAssistantCreateError)
MEDIAPLAYBACKCORE_STUB_FN(MPCAssistantCreateSendCommandError)
MEDIAPLAYBACKCORE_STUB_FN(MPCAssistantErrorIsInformational)
MEDIAPLAYBACKCORE_STUB_FN(MPCAssistantWatchIsConnectedToCompanion)
MEDIAPLAYBACKCORE_STUB_FN(MPCAssistantWrapError)
MEDIAPLAYBACKCORE_STUB_FN(MPCHashedDSIDFromDSID)
MEDIAPLAYBACKCORE_STUB_FN(MPCMediaLibraryForUniqueID)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventGetMonotonicTime)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventMonotonicTimeConvertCMTimebase)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventMonotonicTimeConvertNSDate)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventMonotonicTimeGetAbsoluteTimeWithOffset)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventMonotonicTimeWithHostTime)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventPayloadFromPayloadJSON)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlaybackEngineEventPayloadJSONFromPayload)
MEDIAPLAYBACKCORE_STUB_FN(MPCPlayerAudioFormatRenderingModeFrom)
MEDIAPLAYBACKCORE_STUB_FN(MPCQueueControllerBehaviorMusicIdentifierComponentsFromContentItemID)
MEDIAPLAYBACKCORE_STUB_FN(MPCRadioPlaybackErrorGetCategory)
MEDIAPLAYBACKCORE_STUB_FN(MPCRemoteCommandDescriptionCopy)
MEDIAPLAYBACKCORE_STUB_FN(MPCSceneLastFrame)
MEDIAPLAYBACKCORE_STUB_FN(NSStringComponentsFromMPCPlayerAudioFormatTierPreference)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromAVFoundationErrorDomainCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCAssistantXSchemeURLErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCEnginePlayerErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCExternalContentErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCModelRadioQueueFeederErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCMusicBehaviorErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCMusicPlaybackContextSharePlayErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCMusicSharePlayBehaviorErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlaybackEngineInternalErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlaybackSessionManagerErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerAudioFormatJustification)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerAudioFormatRenderingMode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerAudioFormatTier)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerAudioRouteType)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerEnqueueErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPlayerRequestErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCPodcastsBehaviorErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(NSStringFromMPCSuntoryErrorCode)
MEDIAPLAYBACKCORE_STUB_FN(_MPCCreateIdentifiersForOpaqueID)
MEDIAPLAYBACKCORE_STUB_FN(_MPCDescribePS)
MEDIAPLAYBACKCORE_STUB_FN(_MPCDescribeQC)
#undef MEDIAPLAYBACKCORE_STUB_FN

static inline void MediaPlaybackCoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define MEDIAPLAYBACKCORE_FWD_CLASS(Cls) \
	MEDIAPLAYBACKCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { MediaPlaybackCoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { \
		MediaPlaybackCoreForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
	@end

MEDIAPLAYBACKCORE_FWD_CLASS(AudioQualityPreferenceConfigurationObserver)
MEDIAPLAYBACKCORE_FWD_CLASS(MFAudioSessionConfiguration)
MEDIAPLAYBACKCORE_FWD_CLASS(MFDescription)
MEDIAPLAYBACKCORE_FWD_CLASS(MFPlaybackStackControllerImplementation)
MEDIAPLAYBACKCORE_FWD_CLASS(MFPodcastsPlaybackDefaults)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantAvailability)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantCommand)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantConnection)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantContext)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantDiscovery)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantEncodings)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantGetVolume)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantPause)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantRemoteControlDestination)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantSendCommand)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantSendCommandResult)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantSetVolume)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAudioAssetTypeSelection)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAudioAssetTypeSelector)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAudioSpectrumAnalyzer)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAudioSpectrumObserver)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCCriticalSectionManager)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCFairPlayPerformanceController)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCFuture)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCLyricsReportingController)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCMediaRemoteController)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCMediaRemoteControllerPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCModelPlaybackIntentTracklistToken)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCModelRadioContentReference)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCModelRadioStationBuilder)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCModelRadioStationTrackGenericObjectBuilder)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCModelStorePlaybackItemsRequestAccumulation)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPassthroughAudioDeviceObserver)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackAccount)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackAccountManager)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackEngine)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackEngineEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackEngineEventStream)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackIntent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlaybackSharedListeningProperties)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerAudioFormat)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerAudioFormatSelection)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerAudioRoute)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerChangeRequest)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerCommandDialog)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerCommandDialogAction)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerCommandRequest)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerCommandStatus)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerLanguageOptionGroup)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerPath)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerPathCache)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerRequest)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerResponseItem)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerResponseParticipant)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerResponseSection)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPlayerResponseTracklist)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPodcastPlaybackPositionEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPodcastsDefaultsHelper)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCPodcastsPlaybackIntentDataSource)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCProcessAudioTap)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCQueueController)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCQueueControllerBehaviorMusicIdentifierComponents)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCQueueControllerEdit)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCRadioPlaybackIntentTracklistToken)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCReportingIdentityProperties)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCReportingLyricsViewEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCScene)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSceneCollection)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCScriptedLooper)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCScriptedSceneCollectionParser)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningCustomEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningEventParticipant)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningPlaybackEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentAdded)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentPlayedNow)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentRemoved)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentReordered)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentReplaced)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventContentUpdatedMessage)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningQueueEventPlaybackModeChanged)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningReactionEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCSharedListeningSessionEvent)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCMediaRemoteDetective)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCMediaRemotePublisher_Swift)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCModelStorePlaybackItemsRequestAccumulator_Legacy)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCPlayerCommand)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCPodcastsPlaybackRateHelper)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCQueueControllerBehaviorMusic)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCQueueControllerBehaviorMusicDataSourceState)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCSleepTimerController)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantCustomDataPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantEndpointContext)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantMutableRemoteControlDestination)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantQueryPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantRadioPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantStoreTracklistPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCAssistantXSchemeURLPlaybackQueue)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCDebugCommand)
MEDIAPLAYBACKCORE_FWD_CLASS(MPCQueueControllerExternalSyncEdit)
MEDIAPLAYBACKCORE_FWD_CLASS(_MPCQueueControllerDataSourceState)

#undef MEDIAPLAYBACKCORE_FWD_CLASS
