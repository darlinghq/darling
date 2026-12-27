// CFLAGS: -Isrc/private-frameworks/MediaPlaybackCore/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework MediaPlaybackCore -framework MediaPlayer -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for MediaPlaybackCore.framework (MRC). */

#if !defined(__LP64__)
#error "mediaplaybackcore.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <MediaPlaybackCore/MediaPlaybackCore.h>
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
#error "mediaplaybackcore.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/MediaPlaybackCore.framework/Versions/A/MediaPlaybackCore";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_MPCAssistantErrorDomain", "_MPCAssistantMediaRemoteSendCommandErrorCodeUserInfoKey", "_MPCAssistantMediaRemoteSendCommandErrorDomain",
	"_MPCAssistantXSchemeURLErrorDomain", "_MPCEnginePlayerErrorDomain", "_MPCErrorDomain", "_MPCErrorUserInfoKeyLeaseStatus",
	"_MPCErrorUserInfoKeyMetricsDictionary", "_MPCErrorUserInfoKeyStoreDialogDictionary", "_MPCExternalContentErrorDomain",
	"_MPCJinglePlayActivityReportingControllerDidFlushEventsNotification",
	"_MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent",
	"_MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent", "_MPCModelRadioQueueFeederErrorDomain",
	"_MPCModelStorePlaybackItemsRequestClientIdentifierMusic", "_MPCMusicBehaviorErrorDomain", "_MPCMusicPlaybackContextSharePlayErrorDomain",
	"_MPCMusicSharePlayBehaviorErrorDomain", "_MPCNowPlayingContentItemUserInfoKeyIsPreview",
	"_MPCPlayActivityReportingControllerDidFlushEventsNotification", "_MPCPlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent",
	"_MPCPlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent", "_MPCPlayActivityUtilitiesPlayEndEventEndTimeKey",
	"_MPCPlayActivityUtilitiesPlayEndEventIsNaturalTransitionKey", "_MPCPlayActivityUtilitiesPlayEndEventSharedSessionIdKey",
	"_MPCPlayActivityUtilitiesPlayEndEventSharedSessionParticipantCountKey", "_MPCPlayActivityUtilitiesPlayEndEventStartTimeKey",
	"_MPCPlayActivityUtilitiesPlayEndNotification", "_MPCPlayActivityUtilitiesPlayStartNotification", "_MPCPlaybackEngineEventAccountMetadataKeyActive",
	"_MPCPlaybackEngineEventAccountMetadataKeyDelegated", "_MPCPlaybackEngineEventAccountMetadataKeyDeviceHouseholdIdentifier",
	"_MPCPlaybackEngineEventAccountMetadataKeyExplicitContentAllowed", "_MPCPlaybackEngineEventAccountMetadataKeyMusicSubscriptionStatus",
	"_MPCPlaybackEngineEventAccountMetadataKeyPrivateListeningEnabled", "_MPCPlaybackEngineEventAccountMetadataKeyStoreAccountIdentifier",
	"_MPCPlaybackEngineEventAccountMetadataKeyStoreFrontIdentifier", "_MPCPlaybackEngineEventAudioRouteMetadataKeyDescription",
	"_MPCPlaybackEngineEventAudioRouteMetadataKeyIsAirPlay", "_MPCPlaybackEngineEventContainerMetadataKeyIsCollaborativePlaylist",
	"_MPCPlaybackEngineEventContainerMetadataKeyIsPlaylistFolder", "_MPCPlaybackEngineEventContainerMetadataKeyPlaylistVersionHash",
	"_MPCPlaybackEngineEventContainerMetadataKeyRadioStationSubtype", "_MPCPlaybackEngineEventContainerMetadataKeyRadioStationType",
	"_MPCPlaybackEngineEventContainerMetadataKeyTitle", "_MPCPlaybackEngineEventDeviceMetadataKeyApplicationBundleIdentifier",
	"_MPCPlaybackEngineEventDeviceMetadataKeyApplicationName", "_MPCPlaybackEngineEventDeviceMetadataKeyApplicationVersion",
	"_MPCPlaybackEngineEventDeviceMetadataKeyDeviceModel", "_MPCPlaybackEngineEventDeviceMetadataKeyDeviceName",
	"_MPCPlaybackEngineEventDeviceMetadataKeyDeviceSoftwareVariant", "_MPCPlaybackEngineEventDeviceMetadataKeyFocusModePrivateListeningEnabled",
	"_MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemBuild", "_MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemName",
	"_MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemVersion", "_MPCPlaybackEngineEventDeviceMetadataKeyPrivateListeningEnabled",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetCacheAge", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetEndpointType",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetLocation", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetProtectionType",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetSource", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetType",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetURL", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentDeploymentID",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentID", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentTreatmentID",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOfflinePlaybackKeys", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOnlinePlaybackKeys",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyIsDelegatedPlayback", "_MPCPlaybackEngineEventItemAssetLoadInfoKeyIsSubscriptionContent",
	"_MPCPlaybackEngineEventItemAssetLoadInfoKeyPlayerItemIdentifier", "_MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyExplanation",
	"_MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyJustification", "_MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormat",
	"_MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormatJustification", "_MPCPlaybackEngineEventItemAudioFormatMetadataKeyAlternateFormats",
	"_MPCPlaybackEngineEventItemAudioFormatMetadataKeyPreferredTiers", "_MPCPlaybackEngineEventItemAudioFormatMetadataKeyRoute",
	"_MPCPlaybackEngineEventItemAudioFormatMetadataKeyTargetFormat", "_MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyExplanation",
	"_MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyFormat", "_MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyJustification",
	"_MPCPlaybackEngineEventItemMetadataKeyArtistUploaded", "_MPCPlaybackEngineEventItemMetadataKeyDiscNumber",
	"_MPCPlaybackEngineEventItemMetadataKeyDuration", "_MPCPlaybackEngineEventItemMetadataKeyEndBoundary",
	"_MPCPlaybackEngineEventItemMetadataKeyExplicitTreatment", "_MPCPlaybackEngineEventItemMetadataKeyHasVideo",
	"_MPCPlaybackEngineEventItemMetadataKeyInitialPosition", "_MPCPlaybackEngineEventItemMetadataKeyPlaceholderItem",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastAssetURL", "_MPCPlaybackEngineEventItemMetadataKeyPodcastContentGUID",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastFeedURL", "_MPCPlaybackEngineEventItemMetadataKeyPodcastIsSubscribable",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastItemType", "_MPCPlaybackEngineEventItemMetadataKeyPodcastMediaType",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastMusicSubscriptionInformation",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastNewsSubscriptionInformation", "_MPCPlaybackEngineEventItemMetadataKeyPodcastPageContext",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastPlaybackSettingsSource", "_MPCPlaybackEngineEventItemMetadataKeyPodcastPreferredRate",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastPriceType", "_MPCPlaybackEngineEventItemMetadataKeyPodcastStoreID",
	"_MPCPlaybackEngineEventItemMetadataKeyPodcastSubscriptionState", "_MPCPlaybackEngineEventItemMetadataKeyRequiresMusicPlayActivity",
	"_MPCPlaybackEngineEventItemMetadataKeyStartBoundary", "_MPCPlaybackEngineEventItemMetadataKeyStartItem",
	"_MPCPlaybackEngineEventItemMetadataKeyTitle", "_MPCPlaybackEngineEventItemMetadataKeyTrackNumber",
	"_MPCPlaybackEngineEventItemMetadataKeyUsesBookmarking", "_MPCPlaybackEngineEventPayloadKeyAVPlayerItemIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyAVPlayerItemPerformanceMetrics", "_MPCPlaybackEngineEventPayloadKeyAccountIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyAccountMetadata", "_MPCPlaybackEngineEventPayloadKeyAccountRectificationPreviousAccountIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyAccountRectificationQueueSectionIdentifier", "_MPCPlaybackEngineEventPayloadKeyAccountRectificationReason",
	"_MPCPlaybackEngineEventPayloadKeyAudioRenderingMode", "_MPCPlaybackEngineEventPayloadKeyAudioRoute",
	"_MPCPlaybackEngineEventPayloadKeyAudioRouteMetadata", "_MPCPlaybackEngineEventPayloadKeyAudioRouteShouldPause",
	"_MPCPlaybackEngineEventPayloadKeyBlocksPlayback", "_MPCPlaybackEngineEventPayloadKeyContainerHasIndeterminateDuration",
	"_MPCPlaybackEngineEventPayloadKeyContainerIdentifiers", "_MPCPlaybackEngineEventPayloadKeyContainerKind",
	"_MPCPlaybackEngineEventPayloadKeyContainerMetadata", "_MPCPlaybackEngineEventPayloadKeyContainerNestedContainer",
	"_MPCPlaybackEngineEventPayloadKeyContainerQueueSectionIdentifier", "_MPCPlaybackEngineEventPayloadKeyErrorForResolution",
	"_MPCPlaybackEngineEventPayloadKeyErrorResolutionType", "_MPCPlaybackEngineEventPayloadKeyEventTimeOffset",
	"_MPCPlaybackEngineEventPayloadKeyHLSMetadataWaitTime", "_MPCPlaybackEngineEventPayloadKeyIncomingItemQueueItemIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyIncomingItemQueueSectionIdentifier", "_MPCPlaybackEngineEventPayloadKeyInterruptProcessName",
	"_MPCPlaybackEngineEventPayloadKeyInterruptShouldResume", "_MPCPlaybackEngineEventPayloadKeyItemAVMetricEventData",
	"_MPCPlaybackEngineEventPayloadKeyItemAVMetricEventName", "_MPCPlaybackEngineEventPayloadKeyItemAssetLoadError",
	"_MPCPlaybackEngineEventPayloadKeyItemAssetLoadInfo", "_MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyCachedResponse",
	"_MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyDescriptor", "_MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestError",
	"_MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestOptions", "_MPCPlaybackEngineEventPayloadKeyItemAudioAssetTypeSelectionMetadata",
	"_MPCPlaybackEngineEventPayloadKeyItemAudioFormatMetadata", "_MPCPlaybackEngineEventPayloadKeyItemAudioFormatSelectionMetadata",
	"_MPCPlaybackEngineEventPayloadKeyItemConfiguredEQ", "_MPCPlaybackEngineEventPayloadKeyItemConfiguredLoudnessInfo",
	"_MPCPlaybackEngineEventPayloadKeyItemConfiguredSoundCheckVolumeNormalization", "_MPCPlaybackEngineEventPayloadKeyItemDidPlayToEnd",
	"_MPCPlaybackEngineEventPayloadKeyItemEndPosition", "_MPCPlaybackEngineEventPayloadKeyItemExpectedStartPosition",
	"_MPCPlaybackEngineEventPayloadKeyItemIdentifiers", "_MPCPlaybackEngineEventPayloadKeyItemKind", "_MPCPlaybackEngineEventPayloadKeyItemMetadata",
	"_MPCPlaybackEngineEventPayloadKeyItemPositionJumpIdentifier", "_MPCPlaybackEngineEventPayloadKeyItemPositionJumpIsUserInitiated",
	"_MPCPlaybackEngineEventPayloadKeyItemQueueItemIdentifier", "_MPCPlaybackEngineEventPayloadKeyItemQueueSectionIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyItemRTCServiceIdentifier", "_MPCPlaybackEngineEventPayloadKeyItemRadioTrackInformation",
	"_MPCPlaybackEngineEventPayloadKeyItemRate", "_MPCPlaybackEngineEventPayloadKeyItemRateChangeParticipantID",
	"_MPCPlaybackEngineEventPayloadKeyItemRateChangePosition", "_MPCPlaybackEngineEventPayloadKeyItemRateChangeReason",
	"_MPCPlaybackEngineEventPayloadKeyItemRateChangeSource", "_MPCPlaybackEngineEventPayloadKeyItemStartPosition",
	"_MPCPlaybackEngineEventPayloadKeyItemStreamEndQueueItemIdentifier", "_MPCPlaybackEngineEventPayloadKeyItemStreamIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyItemStreamStartQueueItemIdentifier", "_MPCPlaybackEngineEventPayloadKeyItemTimedMetadata",
	"_MPCPlaybackEngineEventPayloadKeyItemTransitionAverageRate", "_MPCPlaybackEngineEventPayloadKeyItemTransitionCancellationReason",
	"_MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemSourceTime", "_MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemTargetTime",
	"_MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemSourceTime", "_MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemTargetTime",
	"_MPCPlaybackEngineEventPayloadKeyItemTransitionParameters", "_MPCPlaybackEngineEventPayloadKeyItemTransitionProvided",
	"_MPCPlaybackEngineEventPayloadKeyItemTransitionType", "_MPCPlaybackEngineEventPayloadKeyNetworkConstrained",
	"_MPCPlaybackEngineEventPayloadKeyNetworkExpensive", "_MPCPlaybackEngineEventPayloadKeyNetworkHighQuality",
	"_MPCPlaybackEngineEventPayloadKeyNetworkMetrics", "_MPCPlaybackEngineEventPayloadKeyNetworkOperationReason",
	"_MPCPlaybackEngineEventPayloadKeyNetworkOperationType", "_MPCPlaybackEngineEventPayloadKeyNetworkReachabilityPredictions",
	"_MPCPlaybackEngineEventPayloadKeyNetworkRequestContextInfo", "_MPCPlaybackEngineEventPayloadKeyNetworkRequestID",
	"_MPCPlaybackEngineEventPayloadKeyNetworkRequestInitiator", "_MPCPlaybackEngineEventPayloadKeyNetworkRequestName",
	"_MPCPlaybackEngineEventPayloadKeyNetworkRequestURL", "_MPCPlaybackEngineEventPayloadKeyNetworkResponseHeaders",
	"_MPCPlaybackEngineEventPayloadKeyNetworkResponseStatusCode", "_MPCPlaybackEngineEventPayloadKeyNetworkServerReachability",
	"_MPCPlaybackEngineEventPayloadKeyNetworkSignalInfo", "_MPCPlaybackEngineEventPayloadKeyNetworkSignalStrength",
	"_MPCPlaybackEngineEventPayloadKeyNetworkTaskError", "_MPCPlaybackEngineEventPayloadKeyNetworkTaskID", "_MPCPlaybackEngineEventPayloadKeyNetworkType",
	"_MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueItemIdentifier", "_MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueSectionIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyPerformanceMetrics", "_MPCPlaybackEngineEventPayloadKeyPlaybackBehaviorMetadata",
	"_MPCPlaybackEngineEventPayloadKeyPlayerIdentifier", "_MPCPlaybackEngineEventPayloadKeyPlayerItemReportingIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyPlayerItems", "_MPCPlaybackEngineEventPayloadKeyPlayerOperation",
	"_MPCPlaybackEngineEventPayloadKeyPlayerOperationReason", "_MPCPlaybackEngineEventPayloadKeyQOSToolkitMetrics",
	"_MPCPlaybackEngineEventPayloadKeyQueueAccountIdentifier", "_MPCPlaybackEngineEventPayloadKeyQueueAdjustedStartItemIdentifiers",
	"_MPCPlaybackEngineEventPayloadKeyQueueItemIdentifier", "_MPCPlaybackEngineEventPayloadKeyQueueLoadError",
	"_MPCPlaybackEngineEventPayloadKeyQueuePrivateListeningSource", "_MPCPlaybackEngineEventPayloadKeyQueueRTCServiceIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyQueueReportingMetadata", "_MPCPlaybackEngineEventPayloadKeyQueueSectionIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyQueueSectionItemCount", "_MPCPlaybackEngineEventPayloadKeyQueueStartItemIdentifiers",
	"_MPCPlaybackEngineEventPayloadKeyReloadCurrentItemError", "_MPCPlaybackEngineEventPayloadKeyReloadCurrentItemReason",
	"_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandAssociatedParticipantID", "_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandIdentifier",
	"_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandInternalStatus", "_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandOptions",
	"_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueData", "_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueImmediatePlayback",
	"_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandSource", "_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandStatus",
	"_MPCPlaybackEngineEventPayloadKeyRemoteControlCommandType", "_MPCPlaybackEngineEventPayloadKeyRemoteControlCommands",
	"_MPCPlaybackEngineEventPayloadKeySessionActivationAVTime", "_MPCPlaybackEngineEventPayloadKeySessionActivationActivated",
	"_MPCPlaybackEngineEventPayloadKeySessionActivationAttempts", "_MPCPlaybackEngineEventPayloadKeySessionActivationClientTime",
	"_MPCPlaybackEngineEventPayloadKeySessionActivationCommandID", "_MPCPlaybackEngineEventPayloadKeySessionActivationError",
	"_MPCPlaybackEngineEventPayloadKeySessionActivationID", "_MPCPlaybackEngineEventPayloadKeySessionBehaviorType",
	"_MPCPlaybackEngineEventPayloadKeySessionDeviceMetadata", "_MPCPlaybackEngineEventPayloadKeySessionEnhanceDialogue",
	"_MPCPlaybackEngineEventPayloadKeySessionIdentifier", "_MPCPlaybackEngineEventPayloadKeySessionMigrationError",
	"_MPCPlaybackEngineEventPayloadKeySessionRestorationError", "_MPCPlaybackEngineEventPayloadKeySessionReuseReason",
	"_MPCPlaybackEngineEventPayloadKeySharedSessionEventReason", "_MPCPlaybackEngineEventPayloadKeySharedSessionEventRouteType",
	"_MPCPlaybackEngineEventPayloadKeySharedSessionIdentifier", "_MPCPlaybackEngineEventPayloadKeySharedSessionIsReconnect",
	"_MPCPlaybackEngineEventPayloadKeySharedSessionOriginatingParticipant", "_MPCPlaybackEngineEventPayloadKeySharedSessionQueueParticipants",
	"_MPCPlaybackEngineEventPayloadKeySharedSessionSynchronizationError", "_MPCPlaybackEngineEventPayloadKeySharedSessionType",
	"_MPCPlaybackEngineEventPayloadKeySupportsVocalAttenuation", "_MPCPlaybackEngineEventPayloadKeyTimeControlStatus",
	"_MPCPlaybackEngineEventPayloadKeyTimeControlStatusReason", "_MPCPlaybackEngineEventPayloadKeyVocalAttenuationAvailable",
	"_MPCPlaybackEngineEventPayloadKeyVocalAttenuationConfigured", "_MPCPlaybackEngineEventPayloadKeyVocalAttenuationEnabled",
	"_MPCPlaybackEngineEventPayloadKeyVocalAttenuationGlitches", "_MPCPlaybackEngineEventPayloadKeyVocalAttenuationMax",
	"_MPCPlaybackEngineEventPayloadKeyVocalAttenuationMean", "_MPCPlaybackEngineEventPayloadKeyVocalAttenuationProcessingDelay",
	"_MPCPlaybackEngineEventPayloadKeyVocalAttenuationSamples", "_MPCPlaybackEngineEventPayloadKeyVocalAttenuationStandardDeviation",
	"_MPCPlaybackEngineEventPayloadKeyVocalAttenuationThermalLevel", "_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyAutoplayMode",
	"_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyCrossfadeDuration", "_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyRepeatType",
	"_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyShuffleType", "_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionSettingsSource",
	"_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionStyle", "_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionsEnabled",
	"_MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyUserTransitionPreference",
	"_MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationBundleIdentifier", "_MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationVersion",
	"_MPCPlaybackEngineEventQueueReportingMetadataKeyFeatureName", "_MPCPlaybackEngineEventQueueReportingMetadataKeyPlaybackContextClassName",
	"_MPCPlaybackEngineEventQueueReportingMetadataKeyPrivateListeningEnabled", "_MPCPlaybackEngineEventQueueReportingMetadataKeyQueueGroupingID",
	"_MPCPlaybackEngineEventQueueReportingMetadataKeyRecommendationData", "_MPCPlaybackEngineEventQueueReportingMetadataKeySiriReferenceIdentifier",
	"_MPCPlaybackEngineEventQueueReportingMetadataKeySiriWHAMetrics", "_MPCPlaybackEngineEventTypeAccountBegin",
	"_MPCPlaybackEngineEventTypeAccountRectification", "_MPCPlaybackEngineEventTypeAccountUpdate", "_MPCPlaybackEngineEventTypeApplicationBackground",
	"_MPCPlaybackEngineEventTypeApplicationForeground", "_MPCPlaybackEngineEventTypeApplicationTermination",
	"_MPCPlaybackEngineEventTypeAudioRenderingModeChanged", "_MPCPlaybackEngineEventTypeAudioRouteChanged", "_MPCPlaybackEngineEventTypeContainerBegin",
	"_MPCPlaybackEngineEventTypeContainerEnd", "_MPCPlaybackEngineEventTypeDeviceChanged", "_MPCPlaybackEngineEventTypeErrorResolution",
	"_MPCPlaybackEngineEventTypeInterruptBegin", "_MPCPlaybackEngineEventTypeInterruptEnd", "_MPCPlaybackEngineEventTypeItemAVMetric",
	"_MPCPlaybackEngineEventTypeItemAssetLoadBegin", "_MPCPlaybackEngineEventTypeItemAssetLoadEnd",
	"_MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestBegin", "_MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestEnd",
	"_MPCPlaybackEngineEventTypeItemAudioAssetSelection", "_MPCPlaybackEngineEventTypeItemAudioFormatChanged",
	"_MPCPlaybackEngineEventTypeItemAudioFormatSelection", "_MPCPlaybackEngineEventTypeItemBegin", "_MPCPlaybackEngineEventTypeItemBufferFinish",
	"_MPCPlaybackEngineEventTypeItemBufferReady", "_MPCPlaybackEngineEventTypeItemBufferStall", "_MPCPlaybackEngineEventTypeItemConfigurationBegin",
	"_MPCPlaybackEngineEventTypeItemConfigurationEnd", "_MPCPlaybackEngineEventTypeItemEnd", "_MPCPlaybackEngineEventTypeItemFailedToPlayToEnd",
	"_MPCPlaybackEngineEventTypeItemFirstAudioFrameRender", "_MPCPlaybackEngineEventTypeItemFirstVideoFrameRender",
	"_MPCPlaybackEngineEventTypeItemHLSStreamBegin", "_MPCPlaybackEngineEventTypeItemHLSStreamEnd", "_MPCPlaybackEngineEventTypeItemHLSTimedMetadataBegin",
	"_OBJC_CLASS_$_AudioQualityPreferenceConfigurationObserver", "_OBJC_CLASS_$_MFAudioSessionConfiguration", "_OBJC_CLASS_$_MFDescription",
	"_OBJC_CLASS_$_MFPlaybackStackControllerImplementation", "_OBJC_CLASS_$_MFPodcastsPlaybackDefaults", "_OBJC_CLASS_$_MPCAssistantAvailability",
	"_OBJC_CLASS_$_MPCAssistantCommand", "_OBJC_CLASS_$_MPCAssistantConnection", "_OBJC_CLASS_$_MPCAssistantContext",
	"_OBJC_CLASS_$_MPCAssistantCustomDataPlaybackQueue", "_OBJC_CLASS_$_MPCAssistantDiscovery", "_OBJC_CLASS_$_MPCAssistantEncodings",
	"_OBJC_CLASS_$_MPCAssistantEndpointContext", "_OBJC_CLASS_$_MPCAssistantGetVolume", "_OBJC_CLASS_$_MPCAssistantMutableRemoteControlDestination",
	"_OBJC_CLASS_$_MPCAssistantPause", "_OBJC_CLASS_$_MPCAssistantPlaybackQueue", "_OBJC_CLASS_$_MPCAssistantQueryPlaybackQueue",
	"_OBJC_CLASS_$_MPCAssistantRadioPlaybackQueue", "_OBJC_CLASS_$_MPCAssistantRemoteControlDestination", "_OBJC_CLASS_$_MPCAssistantSendCommand",
	"_OBJC_CLASS_$_MPCAssistantSendCommandResult", "_OBJC_CLASS_$_MPCAssistantSetVolume", "_OBJC_CLASS_$_MPCAssistantStoreTracklistPlaybackQueue",
	"_OBJC_CLASS_$_MPCAssistantXSchemeURLPlaybackQueue", "_OBJC_CLASS_$_MPCAudioAssetTypeSelection", "_OBJC_CLASS_$_MPCAudioAssetTypeSelector",
	"_OBJC_CLASS_$_MPCAudioSpectrumAnalyzer", "_OBJC_CLASS_$_MPCAudioSpectrumObserver", "_OBJC_CLASS_$_MPCCriticalSectionManager",
	"_OBJC_CLASS_$_MPCDebugCommand", "_OBJC_CLASS_$_MPCFairPlayPerformanceController", "_OBJC_CLASS_$_MPCFuture",
	"_OBJC_CLASS_$_MPCLyricsReportingController", "_OBJC_CLASS_$_MPCMediaRemoteController", "_OBJC_CLASS_$_MPCMediaRemoteControllerPlaybackQueue",
	"_OBJC_CLASS_$_MPCModelPlaybackIntentTracklistToken", "_OBJC_CLASS_$_MPCModelRadioContentReference", "_OBJC_CLASS_$_MPCModelRadioStationBuilder",
	"_OBJC_CLASS_$_MPCModelRadioStationTrackGenericObjectBuilder", "_OBJC_CLASS_$_MPCModelStorePlaybackItemsRequestAccumulation",
	"_OBJC_CLASS_$_MPCPassthroughAudioDeviceObserver", "_OBJC_CLASS_$_MPCPlaybackAccount", "_OBJC_CLASS_$_MPCPlaybackAccountManager",
	"_OBJC_CLASS_$_MPCPlaybackEngine", "_OBJC_CLASS_$_MPCPlaybackEngineEvent", "_OBJC_CLASS_$_MPCPlaybackEngineEventStream",
	"_OBJC_CLASS_$_MPCPlaybackIntent", "_OBJC_CLASS_$_MPCPlaybackSharedListeningProperties", "_OBJC_CLASS_$_MPCPlayerAudioFormat",
	"_OBJC_CLASS_$_MPCPlayerAudioFormatSelection", "_OBJC_CLASS_$_MPCPlayerAudioRoute", "_OBJC_CLASS_$_MPCPlayerChangeRequest",
	"_OBJC_CLASS_$_MPCPlayerCommandDialog", "_OBJC_CLASS_$_MPCPlayerCommandDialogAction", "_OBJC_CLASS_$_MPCPlayerCommandRequest",
	"_OBJC_CLASS_$_MPCPlayerCommandStatus", "_OBJC_CLASS_$_MPCPlayerLanguageOptionGroup", "_OBJC_CLASS_$_MPCPlayerPath",
	"_OBJC_CLASS_$_MPCPlayerPathCache", "_OBJC_CLASS_$_MPCPlayerRequest", "_OBJC_CLASS_$_MPCPlayerResponseItem",
	"_OBJC_CLASS_$_MPCPlayerResponseParticipant", "_OBJC_CLASS_$_MPCPlayerResponseSection", "_OBJC_CLASS_$_MPCPlayerResponseTracklist",
	"_OBJC_CLASS_$_MPCPodcastPlaybackPositionEvent", "_OBJC_CLASS_$_MPCPodcastsDefaultsHelper", "_OBJC_CLASS_$_MPCPodcastsPlaybackIntentDataSource",
	"_OBJC_CLASS_$_MPCProcessAudioTap", "_OBJC_CLASS_$_MPCQueueController", "_OBJC_CLASS_$_MPCQueueControllerBehaviorMusicIdentifierComponents",
	"_OBJC_CLASS_$_MPCQueueControllerEdit", "_OBJC_CLASS_$_MPCQueueControllerExternalSyncEdit", "_OBJC_CLASS_$_MPCRadioPlaybackIntentTracklistToken",
	"_OBJC_CLASS_$_MPCReportingIdentityProperties", "_OBJC_CLASS_$_MPCReportingLyricsViewEvent", "_OBJC_CLASS_$_MPCScene",
	"_OBJC_CLASS_$_MPCSceneCollection", "_OBJC_CLASS_$_MPCScriptedLooper", "_OBJC_CLASS_$_MPCScriptedSceneCollectionParser",
	"_OBJC_CLASS_$_MPCSharedListeningCustomEvent", "_OBJC_CLASS_$_MPCSharedListeningEvent", "_OBJC_CLASS_$_MPCSharedListeningEventParticipant",
	"_OBJC_CLASS_$_MPCSharedListeningPlaybackEvent", "_OBJC_CLASS_$_MPCSharedListeningQueueEvent",
	"_OBJC_CLASS_$_MPCSharedListeningQueueEventContentAdded", "_OBJC_CLASS_$_MPCSharedListeningQueueEventContentPlayedNow",
	"_OBJC_CLASS_$_MPCSharedListeningQueueEventContentRemoved", "_OBJC_CLASS_$_MPCSharedListeningQueueEventContentReordered",
	"_OBJC_CLASS_$_MPCSharedListeningQueueEventContentReplaced", "_OBJC_CLASS_$_MPCSharedListeningQueueEventContentUpdatedMessage",
	"_OBJC_CLASS_$_MPCSharedListeningQueueEventPlaybackModeChanged", "_OBJC_CLASS_$_MPCSharedListeningReactionEvent",
	"_OBJC_CLASS_$_MPCSharedListeningSessionEvent", "_OBJC_CLASS_$__MPCMediaRemoteDetective", "_OBJC_CLASS_$__MPCMediaRemotePublisher_Swift",
	"_OBJC_CLASS_$__MPCModelStorePlaybackItemsRequestAccumulator_Legacy", "_OBJC_CLASS_$__MPCPlayerCommand",
	"_OBJC_CLASS_$__MPCPodcastsPlaybackRateHelper", "_OBJC_CLASS_$__MPCQueueControllerBehaviorMusic",
	"_OBJC_CLASS_$__MPCQueueControllerBehaviorMusicDataSourceState", "_OBJC_CLASS_$__MPCQueueControllerDataSourceState",
	"_OBJC_CLASS_$__MPCSleepTimerController", "_OBJC_METACLASS_$_AudioQualityPreferenceConfigurationObserver",
	"_OBJC_METACLASS_$_MFAudioSessionConfiguration", "_OBJC_METACLASS_$_MFDescription", "_OBJC_METACLASS_$_MFPlaybackStackControllerImplementation",
	"_OBJC_METACLASS_$_MFPodcastsPlaybackDefaults", "_OBJC_METACLASS_$_MPCAssistantAvailability", "_OBJC_METACLASS_$_MPCAssistantCommand",
	"_OBJC_METACLASS_$_MPCAssistantConnection", "_OBJC_METACLASS_$_MPCAssistantContext", "_OBJC_METACLASS_$_MPCAssistantCustomDataPlaybackQueue",
	"_OBJC_METACLASS_$_MPCAssistantDiscovery", "_OBJC_METACLASS_$_MPCAssistantEncodings", "_OBJC_METACLASS_$_MPCAssistantEndpointContext",
	"_OBJC_METACLASS_$_MPCAssistantGetVolume", "_OBJC_METACLASS_$_MPCAssistantMutableRemoteControlDestination", "_OBJC_METACLASS_$_MPCAssistantPause",
	"_OBJC_METACLASS_$_MPCAssistantPlaybackQueue", "_OBJC_METACLASS_$_MPCAssistantQueryPlaybackQueue", "_OBJC_METACLASS_$_MPCAssistantRadioPlaybackQueue",
	"_OBJC_METACLASS_$_MPCAssistantRemoteControlDestination", "_OBJC_METACLASS_$_MPCAssistantSendCommand",
	"_OBJC_METACLASS_$_MPCAssistantSendCommandResult", "_OBJC_METACLASS_$_MPCAssistantSetVolume",
	"_OBJC_METACLASS_$_MPCAssistantStoreTracklistPlaybackQueue", "_OBJC_METACLASS_$_MPCAssistantXSchemeURLPlaybackQueue",
	"_OBJC_METACLASS_$_MPCAudioAssetTypeSelection", "_OBJC_METACLASS_$_MPCAudioAssetTypeSelector", "_OBJC_METACLASS_$_MPCAudioSpectrumAnalyzer",
	"_OBJC_METACLASS_$_MPCAudioSpectrumObserver", "_OBJC_METACLASS_$_MPCCriticalSectionManager", "_OBJC_METACLASS_$_MPCDebugCommand",
	"_OBJC_METACLASS_$_MPCFairPlayPerformanceController", "_OBJC_METACLASS_$_MPCFuture", "_OBJC_METACLASS_$_MPCLyricsReportingController",
	"_OBJC_METACLASS_$_MPCMediaRemoteController", "_OBJC_METACLASS_$_MPCMediaRemoteControllerPlaybackQueue",
	"_OBJC_METACLASS_$_MPCModelPlaybackIntentTracklistToken", "_OBJC_METACLASS_$_MPCModelRadioContentReference",
	"_OBJC_METACLASS_$_MPCModelRadioStationBuilder", "_OBJC_METACLASS_$_MPCModelRadioStationTrackGenericObjectBuilder",
	"_OBJC_METACLASS_$_MPCModelStorePlaybackItemsRequestAccumulation", "_OBJC_METACLASS_$_MPCPassthroughAudioDeviceObserver",
	"_OBJC_METACLASS_$_MPCPlaybackAccount", "_OBJC_METACLASS_$_MPCPlaybackAccountManager", "_OBJC_METACLASS_$_MPCPlaybackEngine",
	"_OBJC_METACLASS_$_MPCPlaybackEngineEvent", "_OBJC_METACLASS_$_MPCPlaybackEngineEventStream", "_OBJC_METACLASS_$_MPCPlaybackIntent",
	"_OBJC_METACLASS_$_MPCPlaybackSharedListeningProperties", "_OBJC_METACLASS_$_MPCPlayerAudioFormat", "_OBJC_METACLASS_$_MPCPlayerAudioFormatSelection",
	"_OBJC_METACLASS_$_MPCPlayerAudioRoute", "_OBJC_METACLASS_$_MPCPlayerChangeRequest", "_OBJC_METACLASS_$_MPCPlayerCommandDialog",
	"_OBJC_METACLASS_$_MPCPlayerCommandDialogAction", "_OBJC_METACLASS_$_MPCPlayerCommandRequest", "_OBJC_METACLASS_$_MPCPlayerCommandStatus",
	"_OBJC_METACLASS_$_MPCPlayerLanguageOptionGroup", "_OBJC_METACLASS_$_MPCPlayerPath", "_OBJC_METACLASS_$_MPCPlayerPathCache",
	"_OBJC_METACLASS_$_MPCPlayerRequest", "_OBJC_METACLASS_$_MPCPlayerResponseItem", "_OBJC_METACLASS_$_MPCPlayerResponseParticipant",
	"_OBJC_METACLASS_$_MPCPlayerResponseSection", "_OBJC_METACLASS_$_MPCPlayerResponseTracklist", "_OBJC_METACLASS_$_MPCPodcastPlaybackPositionEvent",
	"_OBJC_METACLASS_$_MPCPodcastsDefaultsHelper", "_OBJC_METACLASS_$_MPCPodcastsPlaybackIntentDataSource", "_OBJC_METACLASS_$_MPCProcessAudioTap",
	"_OBJC_METACLASS_$_MPCQueueController", "_OBJC_METACLASS_$_MPCQueueControllerBehaviorMusicIdentifierComponents",
	"_OBJC_METACLASS_$_MPCQueueControllerEdit", "_OBJC_METACLASS_$_MPCQueueControllerExternalSyncEdit",
	"_OBJC_METACLASS_$_MPCRadioPlaybackIntentTracklistToken", "_OBJC_METACLASS_$_MPCReportingIdentityProperties",
	"_OBJC_METACLASS_$_MPCReportingLyricsViewEvent", "_OBJC_METACLASS_$_MPCScene", "_OBJC_METACLASS_$_MPCSceneCollection",
	"_OBJC_METACLASS_$_MPCScriptedLooper", "_OBJC_METACLASS_$_MPCScriptedSceneCollectionParser", "_OBJC_METACLASS_$_MPCSharedListeningCustomEvent",
	"_OBJC_METACLASS_$_MPCSharedListeningEvent", "_OBJC_METACLASS_$_MPCSharedListeningEventParticipant",
	"_OBJC_METACLASS_$_MPCSharedListeningPlaybackEvent", "_OBJC_METACLASS_$_MPCSharedListeningQueueEvent",
	"_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentAdded", "_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentPlayedNow",
	"_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentRemoved", "_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentReordered",
	"_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentReplaced", "_OBJC_METACLASS_$_MPCSharedListeningQueueEventContentUpdatedMessage",
	"_OBJC_METACLASS_$_MPCSharedListeningQueueEventPlaybackModeChanged", "_OBJC_METACLASS_$_MPCSharedListeningReactionEvent",
	"_OBJC_METACLASS_$_MPCSharedListeningSessionEvent", "_OBJC_METACLASS_$__MPCMediaRemoteDetective", "_OBJC_METACLASS_$__MPCMediaRemotePublisher_Swift",
	"_OBJC_METACLASS_$__MPCModelStorePlaybackItemsRequestAccumulator_Legacy", "_OBJC_METACLASS_$__MPCPlayerCommand",
	"_OBJC_METACLASS_$__MPCPodcastsPlaybackRateHelper", "_OBJC_METACLASS_$__MPCQueueControllerBehaviorMusic",
	"_OBJC_METACLASS_$__MPCQueueControllerBehaviorMusicDataSourceState", "_OBJC_METACLASS_$__MPCQueueControllerDataSourceState",
	"_OBJC_METACLASS_$__MPCSleepTimerController",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"MPCAssistantErrorDomain", "MPAssistantErrorDomain"}, {"MPCAssistantMediaRemoteSendCommandErrorCodeUserInfoKey", "MediaRemoteSendCommandErrorCode"},
	{"MPCAssistantMediaRemoteSendCommandErrorDomain", "MPCAssistantMediaRemoteSendCommandErrorDomain"},
	{"MPCAssistantXSchemeURLErrorDomain", "MPCAssistantXSchemeURLError"}, {"MPCEnginePlayerErrorDomain", "MPCEnginePlayerError"},
	{"MPCErrorDomain", "MPCError"}, {"MPCErrorUserInfoKeyLeaseStatus", "MPCErrorUserInfoKeyLeaseStatus"},
	{"MPCErrorUserInfoKeyMetricsDictionary", "MPCErrorUserInfoKeyMetricsDictionary"},
	{"MPCErrorUserInfoKeyStoreDialogDictionary", "MPCErrorUserInfoKeyStoreDialogDictionary"}, {"MPCExternalContentErrorDomain", "MPCExternalContentError"},
	{"MPCJinglePlayActivityReportingControllerDidFlushEventsNotification", "MPCJinglePlayActivityReportingControllerDidFlushEventsNotification"},
	{"MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent", "MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent"},
	{"MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent", "MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent"},
	{"MPCModelRadioQueueFeederErrorDomain", "MPCModelRadioQueueFeederError"},
	{"MPCModelStorePlaybackItemsRequestClientIdentifierMusic", "com.apple.Music"}, {"MPCMusicBehaviorErrorDomain", "MPCMusicBehaviorError"},
	{"MPCMusicPlaybackContextSharePlayErrorDomain", "MPCMusicPlaybackContextSharePlayError"},
	{"MPCMusicSharePlayBehaviorErrorDomain", "MPCMusicSharePlayBehaviorError"}, {"MPCNowPlayingContentItemUserInfoKeyIsPreview", "preview"},
	{"MPCPlayActivityReportingControllerDidFlushEventsNotification", "MPCJinglePlayActivityReportingControllerDidFlushEventsNotification"},
	{"MPCPlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent", "MPCJinglePlayActivityReportingControllerUserInfoDidIncludeRadioStationStartEvent"},
	{"MPCPlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent", "MPCJinglePlayActivityReportingControllerUserInfoKeyDidIncludeContainerChangeEvent"},
	{"MPCPlayActivityUtilitiesPlayEndEventEndTimeKey", "MPCPlayActivityUtilitiesPlayEndEventEndTimeKey"},
	{"MPCPlayActivityUtilitiesPlayEndEventIsNaturalTransitionKey", "MPCPlayActivityUtilitiesPlayEndEventIsNaturalTransitionKey"},
	{"MPCPlayActivityUtilitiesPlayEndEventSharedSessionIdKey", "MPCPlayActivityUtilitiesPlayEndEventSharedSessionIdKey"},
	{"MPCPlayActivityUtilitiesPlayEndEventSharedSessionParticipantCountKey", "MPCPlayActivityUtilitiesPlayEndEventSharedSessionParticipantCountKey"},
	{"MPCPlayActivityUtilitiesPlayEndEventStartTimeKey", "MPCPlayActivityUtilitiesPlayEndEventStartTimeKey"},
	{"MPCPlayActivityUtilitiesPlayEndNotification", "MPCPlayActivityUtilitiesPlayEndNotification"},
	{"MPCPlayActivityUtilitiesPlayStartNotification", "MPCPlayActivityUtilitiesPlayStartNotification"},
	{"MPCPlaybackEngineEventAccountMetadataKeyActive", "active"}, {"MPCPlaybackEngineEventAccountMetadataKeyDelegated", "delegated"},
	{"MPCPlaybackEngineEventAccountMetadataKeyDeviceHouseholdIdentifier", "household-id"},
	{"MPCPlaybackEngineEventAccountMetadataKeyExplicitContentAllowed", "explicit-allowed"},
	{"MPCPlaybackEngineEventAccountMetadataKeyMusicSubscriptionStatus", "subscription-status"},
	{"MPCPlaybackEngineEventAccountMetadataKeyPrivateListeningEnabled", "private-listening-enabled"},
	{"MPCPlaybackEngineEventAccountMetadataKeyStoreAccountIdentifier", "store-account-id"},
	{"MPCPlaybackEngineEventAccountMetadataKeyStoreFrontIdentifier", "store-front-id"},
	{"MPCPlaybackEngineEventAudioRouteMetadataKeyDescription", "route-description"},
	{"MPCPlaybackEngineEventAudioRouteMetadataKeyIsAirPlay", "route-is-airplay"},
	{"MPCPlaybackEngineEventContainerMetadataKeyIsCollaborativePlaylist", "container-is-collaborative-playlist"},
	{"MPCPlaybackEngineEventContainerMetadataKeyIsPlaylistFolder", "container-is-playlist-folder"},
	{"MPCPlaybackEngineEventContainerMetadataKeyPlaylistVersionHash", "container-playlist-version-hash"},
	{"MPCPlaybackEngineEventContainerMetadataKeyRadioStationSubtype", "container-radio-subtype"},
	{"MPCPlaybackEngineEventContainerMetadataKeyRadioStationType", "container-radio-type"},
	{"MPCPlaybackEngineEventContainerMetadataKeyTitle", "container-title"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyApplicationBundleIdentifier", "application-bundle-id"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyApplicationName", "application-name"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyApplicationVersion", "application-version"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyDeviceModel", "device-model"}, {"MPCPlaybackEngineEventDeviceMetadataKeyDeviceName", "device-name"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyDeviceSoftwareVariant", "device-software-variant"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyFocusModePrivateListeningEnabled", "focus-mode-private-listening-enabled"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemBuild", "system-build"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemName", "system-name"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyOperatingSystemVersion", "system-version"},
	{"MPCPlaybackEngineEventDeviceMetadataKeyPrivateListeningEnabled", "private-listening-enabled"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetCacheAge", "item-asset-cache-age"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetEndpointType", "item-asset-endpoint-type"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetLocation", "item-asset-location"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetProtectionType", "item-asset-protection-type"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetSource", "item-asset-source"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetType", "item-asset-type"}, {"MPCPlaybackEngineEventItemAssetLoadInfoKeyAssetURL", "item-asset-url"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentDeploymentID", "experiment-deployment-id"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentID", "experiment-id"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyExperimentTreatmentID", "experiment-treatment-id"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOfflinePlaybackKeys", "item-asset-has-offline-keys"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyHasOnlinePlaybackKeys", "item-asset-has-online-keys"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyIsDelegatedPlayback", "item-asset-is-delegated-playback"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyIsSubscriptionContent", "item-asset-is-subscription-content"},
	{"MPCPlaybackEngineEventItemAssetLoadInfoKeyPlayerItemIdentifier", "player-item-identifier"},
	{"MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyExplanation", "audio-asset-type-selection-explanation"},
	{"MPCPlaybackEngineEventItemAssetTypeSelectionMetadataKeyJustification", "audio-asset-type-selection-justification"},
	{"MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormat", "active-format"},
	{"MPCPlaybackEngineEventItemAudioFormatMetadataKeyActiveFormatJustification", "active-format-justification"},
	{"MPCPlaybackEngineEventItemAudioFormatMetadataKeyAlternateFormats", "alternate-formats"},
	{"MPCPlaybackEngineEventItemAudioFormatMetadataKeyPreferredTiers", "preferred-tiers"},
	{"MPCPlaybackEngineEventItemAudioFormatMetadataKeyRoute", "route"}, {"MPCPlaybackEngineEventItemAudioFormatMetadataKeyTargetFormat", "target-format"},
	{"MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyExplanation", "audio-format-selection-explanation"},
	{"MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyFormat", "audio-format-selection-format"},
	{"MPCPlaybackEngineEventItemAudioFormatSelectionMetadataKeyJustification", "audio-format-selection-justification"},
	{"MPCPlaybackEngineEventItemMetadataKeyArtistUploaded", "item-artist-uploaded"}, {"MPCPlaybackEngineEventItemMetadataKeyDiscNumber", "disc-number"},
	{"MPCPlaybackEngineEventItemMetadataKeyDuration", "item-duration"}, {"MPCPlaybackEngineEventItemMetadataKeyEndBoundary", "item-end-boundary"},
	{"MPCPlaybackEngineEventItemMetadataKeyExplicitTreatment", "explicit-treatment"}, {"MPCPlaybackEngineEventItemMetadataKeyHasVideo", "item-has-video"},
	{"MPCPlaybackEngineEventItemMetadataKeyInitialPosition", "item-initial-position"},
	{"MPCPlaybackEngineEventItemMetadataKeyPlaceholderItem", "item-is-placeholder"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastAssetURL", "podcast-asset-url"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastContentGUID", "podcast-content-guid"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastFeedURL", "podcast-feed-url"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastIsSubscribable", "podcast-subscribable"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastItemType", "podcast-item-type"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastMediaType", "podcast-media-type"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastMusicSubscriptionInformation", "podcast-music-subscription-information"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastNewsSubscriptionInformation", "podcast-news-subscription-information"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastPageContext", "podcast-page-context"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastPlaybackSettingsSource", "podcast-playback-setting-source"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastPreferredRate", "podcast-preferred-rate"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastPriceType", "podcast-price-type"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastStoreID", "podcast-store-id"},
	{"MPCPlaybackEngineEventItemMetadataKeyPodcastSubscriptionState", "podcast-subscription-state"},
	{"MPCPlaybackEngineEventItemMetadataKeyRequiresMusicPlayActivity", "requires-mpaf"},
	{"MPCPlaybackEngineEventItemMetadataKeyStartBoundary", "item-start-boundary"},
	{"MPCPlaybackEngineEventItemMetadataKeyStartItem", "item-is-start-item"}, {"MPCPlaybackEngineEventItemMetadataKeyTitle", "item-title"},
	{"MPCPlaybackEngineEventItemMetadataKeyTrackNumber", "track-number"}, {"MPCPlaybackEngineEventItemMetadataKeyUsesBookmarking", "uses-bookmarking"},
	{"MPCPlaybackEngineEventPayloadKeyAVPlayerItemIdentifier", "av-player-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyAVPlayerItemPerformanceMetrics", "av-player-item-performance-metrics"},
	{"MPCPlaybackEngineEventPayloadKeyAccountIdentifier", "account-id"}, {"MPCPlaybackEngineEventPayloadKeyAccountMetadata", "account-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyAccountRectificationPreviousAccountIdentifier", "previous-account-id"},
	{"MPCPlaybackEngineEventPayloadKeyAccountRectificationQueueSectionIdentifier", "rectification-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyAccountRectificationReason", "rectification-reason"},
	{"MPCPlaybackEngineEventPayloadKeyAudioRenderingMode", "audio-rendering-mode"}, {"MPCPlaybackEngineEventPayloadKeyAudioRoute", "audio-route"},
	{"MPCPlaybackEngineEventPayloadKeyAudioRouteMetadata", "route-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyAudioRouteShouldPause", "route-should-pause"}, {"MPCPlaybackEngineEventPayloadKeyBlocksPlayback", "blocks-playback"},
	{"MPCPlaybackEngineEventPayloadKeyContainerHasIndeterminateDuration", "container-indeterminate-duration"},
	{"MPCPlaybackEngineEventPayloadKeyContainerIdentifiers", "container-ids"}, {"MPCPlaybackEngineEventPayloadKeyContainerKind", "container-kind"},
	{"MPCPlaybackEngineEventPayloadKeyContainerMetadata", "container-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyContainerNestedContainer", "nested-container"},
	{"MPCPlaybackEngineEventPayloadKeyContainerQueueSectionIdentifier", "queue-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyErrorForResolution", "error-for-resolution"},
	{"MPCPlaybackEngineEventPayloadKeyErrorResolutionType", "resolution-type"}, {"MPCPlaybackEngineEventPayloadKeyEventTimeOffset", "event-time-offset"},
	{"MPCPlaybackEngineEventPayloadKeyHLSMetadataWaitTime", "hls-metadata-wait-time"},
	{"MPCPlaybackEngineEventPayloadKeyIncomingItemQueueItemIdentifier", "incoming-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyIncomingItemQueueSectionIdentifier", "incoming-item-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyInterruptProcessName", "interrupt-name"},
	{"MPCPlaybackEngineEventPayloadKeyInterruptShouldResume", "interrupt-should-resume"},
	{"MPCPlaybackEngineEventPayloadKeyItemAVMetricEventData", "item-avmetric-event-data"},
	{"MPCPlaybackEngineEventPayloadKeyItemAVMetricEventName", "item-avmetric-event-name"},
	{"MPCPlaybackEngineEventPayloadKeyItemAssetLoadError", "asset-load-error"}, {"MPCPlaybackEngineEventPayloadKeyItemAssetLoadInfo", "asset-load-info"},
	{"MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyCachedResponse", "key-cached-response"},
	{"MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyDescriptor", "asset-skd"},
	{"MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestError", "key-request-error"},
	{"MPCPlaybackEngineEventPayloadKeyItemAssetSecureKeyRequestOptions", "key-request-options"},
	{"MPCPlaybackEngineEventPayloadKeyItemAudioAssetTypeSelectionMetadata", "item-audio-asset-type-selection-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyItemAudioFormatMetadata", "item-audio-format-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyItemAudioFormatSelectionMetadata", "item-audio-format-selection-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyItemConfiguredEQ", "item-configured-eq"},
	{"MPCPlaybackEngineEventPayloadKeyItemConfiguredLoudnessInfo", "item-configured-loudness"},
	{"MPCPlaybackEngineEventPayloadKeyItemConfiguredSoundCheckVolumeNormalization", "item-configured-sc-vol-normalization"},
	{"MPCPlaybackEngineEventPayloadKeyItemDidPlayToEnd", "item-did-play-to-end"}, {"MPCPlaybackEngineEventPayloadKeyItemEndPosition", "item-end-position"},
	{"MPCPlaybackEngineEventPayloadKeyItemExpectedStartPosition", "item-expected-start-position"},
	{"MPCPlaybackEngineEventPayloadKeyItemIdentifiers", "item-ids"}, {"MPCPlaybackEngineEventPayloadKeyItemKind", "item-kind"},
	{"MPCPlaybackEngineEventPayloadKeyItemMetadata", "item-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyItemPositionJumpIdentifier", "item-jump-identifier"},
	{"MPCPlaybackEngineEventPayloadKeyItemPositionJumpIsUserInitiated", "item-jump-user-initiated"},
	{"MPCPlaybackEngineEventPayloadKeyItemQueueItemIdentifier", "queue-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemQueueSectionIdentifier", "queue-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemRTCServiceIdentifier", "rtc-service-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemRadioTrackInformation", "radio-track-info"}, {"MPCPlaybackEngineEventPayloadKeyItemRate", "item-rate"},
	{"MPCPlaybackEngineEventPayloadKeyItemRateChangeParticipantID", "item-rate-change-participant-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemRateChangePosition", "item-rate-change-position"},
	{"MPCPlaybackEngineEventPayloadKeyItemRateChangeReason", "item-rate-change-reason"},
	{"MPCPlaybackEngineEventPayloadKeyItemRateChangeSource", "item-rate-change-source"},
	{"MPCPlaybackEngineEventPayloadKeyItemStartPosition", "item-start-position"},
	{"MPCPlaybackEngineEventPayloadKeyItemStreamEndQueueItemIdentifier", "item-end-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemStreamIdentifier", "item-stream-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemStreamStartQueueItemIdentifier", "item-start-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyItemTimedMetadata", "item-timed-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionAverageRate", "transition-average-rate"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionCancellationReason", "transition-cancellation-reason"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemSourceTime", "transition-incoming-item-source-time"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionIncomingItemTargetTime", "transition-incoming-item-target-time"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemSourceTime", "transition-outgoing-item-source-time"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionOutgoingItemTargetTime", "transition-outgoing-item-target-time"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionParameters", "transition-parameters"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionProvided", "transition-provided"},
	{"MPCPlaybackEngineEventPayloadKeyItemTransitionType", "transition-type"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkConstrained", "network-constrained"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkExpensive", "network-expensive"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkHighQuality", "network-high-quality"}, {"MPCPlaybackEngineEventPayloadKeyNetworkMetrics", "network-metrics"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkOperationReason", "network-operation-reason"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkOperationType", "network-operation-type"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkReachabilityPredictions", "network-reachability-predictions"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkRequestContextInfo", "network-request-context-info"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkRequestID", "network-request-id"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkRequestInitiator", "network-request-initiator"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkRequestName", "network-request-name"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkRequestURL", "network-request-url"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkResponseHeaders", "network-response-headers"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkResponseStatusCode", "network-response-status-code"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkServerReachability", "network-reachability"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkSignalInfo", "network-signal-info"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkSignalStrength", "network-signal-strength"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkTaskError", "network-task-error"}, {"MPCPlaybackEngineEventPayloadKeyNetworkTaskID", "network-task-id"},
	{"MPCPlaybackEngineEventPayloadKeyNetworkType", "network-type"},
	{"MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueItemIdentifier", "outgoing-item-id"},
	{"MPCPlaybackEngineEventPayloadKeyOutgoingItemQueueSectionIdentifier", "outgoing-item-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyPerformanceMetrics", "perf-metrics"},
	{"MPCPlaybackEngineEventPayloadKeyPlaybackBehaviorMetadata", "playback-behavior-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyPlayerIdentifier", "player-identifier"},
	{"MPCPlaybackEngineEventPayloadKeyPlayerItemReportingIdentifier", "player-item-reporting-id"},
	{"MPCPlaybackEngineEventPayloadKeyPlayerItems", "player-items"}, {"MPCPlaybackEngineEventPayloadKeyPlayerOperation", "player-operation"},
	{"MPCPlaybackEngineEventPayloadKeyPlayerOperationReason", "player-operation-reason"},
	{"MPCPlaybackEngineEventPayloadKeyQOSToolkitMetrics", "qos-toolkit-metrics"}, {"MPCPlaybackEngineEventPayloadKeyQueueAccountIdentifier", "account-id"},
	{"MPCPlaybackEngineEventPayloadKeyQueueAdjustedStartItemIdentifiers", "queue-adjusted-start-item-ids"},
	{"MPCPlaybackEngineEventPayloadKeyQueueItemIdentifier", "queue-item-id"}, {"MPCPlaybackEngineEventPayloadKeyQueueLoadError", "queue-load-error"},
	{"MPCPlaybackEngineEventPayloadKeyQueuePrivateListeningSource", "private-listening-source"},
	{"MPCPlaybackEngineEventPayloadKeyQueueRTCServiceIdentifier", "queue-rtc-service-id"},
	{"MPCPlaybackEngineEventPayloadKeyQueueReportingMetadata", "queue-reporting-metadata"},
	{"MPCPlaybackEngineEventPayloadKeyQueueSectionIdentifier", "queue-section-id"},
	{"MPCPlaybackEngineEventPayloadKeyQueueSectionItemCount", "queue-section-item-count"},
	{"MPCPlaybackEngineEventPayloadKeyQueueStartItemIdentifiers", "queue-start-item-ids"},
	{"MPCPlaybackEngineEventPayloadKeyReloadCurrentItemError", "reload-current-item-error"},
	{"MPCPlaybackEngineEventPayloadKeyReloadCurrentItemReason", "reload-current-item-reason"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandAssociatedParticipantID", "remote-control-associated-participant-id"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandIdentifier", "remote-control-id"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandInternalStatus", "remote-control-internal-status"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandOptions", "remote-control-options"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueData", "remote-control-queue-data"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandQueueImmediatePlayback", "remote-control-queue-start"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandSource", "remote-control-source"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandStatus", "remote-control-status"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommandType", "remote-control-type"},
	{"MPCPlaybackEngineEventPayloadKeyRemoteControlCommands", "remote-control-commands"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationAVTime", "session-activation-av-time"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationActivated", "session-activation-activated"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationAttempts", "session-activation-attempts"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationClientTime", "session-activation-client-time"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationCommandID", "session-activation-command-id"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationError", "session-activation-error"},
	{"MPCPlaybackEngineEventPayloadKeySessionActivationID", "session-activation-id"},
	{"MPCPlaybackEngineEventPayloadKeySessionBehaviorType", "behavior-type"}, {"MPCPlaybackEngineEventPayloadKeySessionDeviceMetadata", "device-metadata"},
	{"MPCPlaybackEngineEventPayloadKeySessionEnhanceDialogue", "enhance-dialogue"}, {"MPCPlaybackEngineEventPayloadKeySessionIdentifier", "session-id"},
	{"MPCPlaybackEngineEventPayloadKeySessionMigrationError", "session-migration-error"},
	{"MPCPlaybackEngineEventPayloadKeySessionRestorationError", "session-restoration-error"},
	{"MPCPlaybackEngineEventPayloadKeySessionReuseReason", "session-reuse-reason"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionEventReason", "shared-session-event-reason"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionEventRouteType", "shared-session-event-route-type"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionIdentifier", "shared-session-id"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionIsReconnect", "shared-session-is-reconnect"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionOriginatingParticipant", "originating-participant"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionQueueParticipants", "participants"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionSynchronizationError", "shared-sync-error"},
	{"MPCPlaybackEngineEventPayloadKeySharedSessionType", "shared-session-type"},
	{"MPCPlaybackEngineEventPayloadKeySupportsVocalAttenuation", "supports-vocal-attenuation"},
	{"MPCPlaybackEngineEventPayloadKeyTimeControlStatus", "time-control-status"},
	{"MPCPlaybackEngineEventPayloadKeyTimeControlStatusReason", "time-control-status-reason"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationAvailable", "vocal-attenuation-available"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationConfigured", "vocal-attenuation-configured"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationEnabled", "vocal-attenuation-enabled"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationGlitches", "vocal-attenuation-statistics-glitches"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationMax", "vocal-attenuation-statistics-max"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationMean", "vocal-attenuation-statistics-mean"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationProcessingDelay", "vocal-attenuation-processing-delay"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationSamples", "vocal-attenuation-statistics-samples"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationStandardDeviation", "vocal-attenuation-statistics-stdev"},
	{"MPCPlaybackEngineEventPayloadKeyVocalAttenuationThermalLevel", "vocal-attenuation-statistics-thermal"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyAutoplayMode", "autoplay-mode"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyCrossfadeDuration", "crossfade-duration"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyRepeatType", "repeat-type"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyShuffleType", "shuffle-type"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionSettingsSource", "transition-settings-source"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionStyle", "transition-style"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyTransitionsEnabled", "transitions-enabled"},
	{"MPCPlaybackEngineEventPlaybackBehaviorMetadataKeyUserTransitionPreference", "user-transition-preference"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationBundleIdentifier", "application-bundle-id"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyApplicationVersion", "application-version"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyFeatureName", "feature-name"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyPlaybackContextClassName", "playback-context-class-name"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyPrivateListeningEnabled", "private-listening-enabled"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyQueueGroupingID", "queue-grouping-id"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeyRecommendationData", "reco-data"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeySiriReferenceIdentifier", "siri-ref-id"},
	{"MPCPlaybackEngineEventQueueReportingMetadataKeySiriWHAMetrics", "siri-wha-metrics"}, {"MPCPlaybackEngineEventTypeAccountBegin", "account-begin"},
	{"MPCPlaybackEngineEventTypeAccountRectification", "account-rectification"}, {"MPCPlaybackEngineEventTypeAccountUpdate", "account-update"},
	{"MPCPlaybackEngineEventTypeApplicationBackground", "application-background"},
	{"MPCPlaybackEngineEventTypeApplicationForeground", "application-foreground"},
	{"MPCPlaybackEngineEventTypeApplicationTermination", "application-termination"},
	{"MPCPlaybackEngineEventTypeAudioRenderingModeChanged", "audio-rendering-mode-changed"},
	{"MPCPlaybackEngineEventTypeAudioRouteChanged", "audio-route-changed"}, {"MPCPlaybackEngineEventTypeContainerBegin", "container-begin"},
	{"MPCPlaybackEngineEventTypeContainerEnd", "container-end"}, {"MPCPlaybackEngineEventTypeDeviceChanged", "device-changed"},
	{"MPCPlaybackEngineEventTypeErrorResolution", "error-resolution"}, {"MPCPlaybackEngineEventTypeInterruptBegin", "interrupt-begin"},
	{"MPCPlaybackEngineEventTypeInterruptEnd", "interrupt-end"}, {"MPCPlaybackEngineEventTypeItemAVMetric", "item-avmetric"},
	{"MPCPlaybackEngineEventTypeItemAssetLoadBegin", "asset-load-begin"}, {"MPCPlaybackEngineEventTypeItemAssetLoadEnd", "asset-load-end"},
	{"MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestBegin", "item-key-request-begin"},
	{"MPCPlaybackEngineEventTypeItemAssetSecureKeyRequestEnd", "item-key-request-end"},
	{"MPCPlaybackEngineEventTypeItemAudioAssetSelection", "asset-selection"}, {"MPCPlaybackEngineEventTypeItemAudioFormatChanged", "audio-format-changed"},
	{"MPCPlaybackEngineEventTypeItemAudioFormatSelection", "audio-format-selection"}, {"MPCPlaybackEngineEventTypeItemBegin", "item-begin"},
	{"MPCPlaybackEngineEventTypeItemBufferFinish", "item-buffer-finish"}, {"MPCPlaybackEngineEventTypeItemBufferReady", "item-buffer-ready"},
	{"MPCPlaybackEngineEventTypeItemBufferStall", "item-buffer-stall"}, {"MPCPlaybackEngineEventTypeItemConfigurationBegin", "item-configuration-begin"},
	{"MPCPlaybackEngineEventTypeItemConfigurationEnd", "item-configuration-end"}, {"MPCPlaybackEngineEventTypeItemEnd", "item-end"},
	{"MPCPlaybackEngineEventTypeItemFailedToPlayToEnd", "item-failed"}, {"MPCPlaybackEngineEventTypeItemFirstAudioFrameRender", "item-first-audio-frame"},
	{"MPCPlaybackEngineEventTypeItemFirstVideoFrameRender", "item-first-video-frame"},
	{"MPCPlaybackEngineEventTypeItemHLSStreamBegin", "item-hls-stream-begin"}, {"MPCPlaybackEngineEventTypeItemHLSStreamEnd", "item-hls-stream-end"},
	{"MPCPlaybackEngineEventTypeItemHLSTimedMetadataBegin", "item-hls-timed-metadata-begin"},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kClassCount = 103,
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
				else if (strstr(nm, "/MediaPlayer.framework/") && ends_with(nm, "/MediaPlayer")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
	{"MPCAssistantCustomDataPlaybackQueue", "MPCAssistantPlaybackQueue"},
	{"MPCAssistantEndpointContext", "MPCAssistantContext"},
	{"MPCAssistantMutableRemoteControlDestination", "MPCAssistantRemoteControlDestination"},
	{"MPCAssistantQueryPlaybackQueue", "MPCAssistantPlaybackQueue"},
	{"MPCAssistantRadioPlaybackQueue", "MPCAssistantPlaybackQueue"},
	{"MPCAssistantStoreTracklistPlaybackQueue", "MPCAssistantPlaybackQueue"},
	{"MPCAssistantXSchemeURLPlaybackQueue", "MPCAssistantPlaybackQueue"},
	{"MPCDebugCommand", "MPRemoteCommand"},
	{"MPCQueueControllerExternalSyncEdit", "MPCQueueControllerEdit"},
	{"_MPCQueueControllerDataSourceState", "_MPCQueueControllerBehaviorMusicDataSourceState"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"mpcPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"mpcPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"mpcPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"mpcPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"mpcClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"mpcClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"mpcClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"mpcClosedInstIndSel"), 0, name);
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
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL mediaplaybackcore_test: %d\n", f); return 1; }
		printf("PASS: mediaplaybackcore_test\n");
		return 0;
	}
}
