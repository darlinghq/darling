/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef MEDIAPLAYBACKCORE_H
#define MEDIAPLAYBACKCORE_H

#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>

#ifndef MEDIAPLAYBACKCORE_EXPORT
#define MEDIAPLAYBACKCORE_EXPORT __attribute__((visibility("default")))
#endif

MEDIAPLAYBACKCORE_EXPORT @interface AudioQualityPreferenceConfigurationObserver : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MFAudioSessionConfiguration : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MFDescription : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MFPlaybackStackControllerImplementation : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MFPodcastsPlaybackDefaults : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantAvailability : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantCommand : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantConnection : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantContext : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantDiscovery : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantEncodings : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantGetVolume : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantPause : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantPlaybackQueue : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantRemoteControlDestination : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantSendCommand : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantSendCommandResult : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantSetVolume : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAudioAssetTypeSelection : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAudioAssetTypeSelector : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAudioSpectrumAnalyzer : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAudioSpectrumObserver : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCCriticalSectionManager : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCFairPlayPerformanceController : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCFuture : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCLyricsReportingController : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCMediaRemoteController : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCMediaRemoteControllerPlaybackQueue : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCModelPlaybackIntentTracklistToken : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCModelRadioContentReference : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCModelRadioStationBuilder : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCModelRadioStationTrackGenericObjectBuilder : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCModelStorePlaybackItemsRequestAccumulation : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPassthroughAudioDeviceObserver : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackAccount : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackAccountManager : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackEngine : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackEngineEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackEngineEventStream : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackIntent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlaybackSharedListeningProperties : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerAudioFormat : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerAudioFormatSelection : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerAudioRoute : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerChangeRequest : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerCommandDialog : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerCommandDialogAction : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerCommandRequest : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerCommandStatus : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerLanguageOptionGroup : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerPath : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerPathCache : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerRequest : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerResponseItem : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerResponseParticipant : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerResponseSection : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPlayerResponseTracklist : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPodcastPlaybackPositionEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPodcastsDefaultsHelper : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCPodcastsPlaybackIntentDataSource : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCProcessAudioTap : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCQueueController : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCQueueControllerBehaviorMusicIdentifierComponents : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCQueueControllerEdit : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCRadioPlaybackIntentTracklistToken : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCReportingIdentityProperties : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCReportingLyricsViewEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCScene : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSceneCollection : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCScriptedLooper : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCScriptedSceneCollectionParser : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningCustomEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningEventParticipant : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningPlaybackEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentAdded : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentPlayedNow : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentRemoved : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentReordered : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentReplaced : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventContentUpdatedMessage : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningQueueEventPlaybackModeChanged : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningReactionEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCSharedListeningSessionEvent : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCMediaRemoteDetective : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCMediaRemotePublisher_Swift : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCModelStorePlaybackItemsRequestAccumulator_Legacy : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCPlayerCommand : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCPodcastsPlaybackRateHelper : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCQueueControllerBehaviorMusic : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCQueueControllerBehaviorMusicDataSourceState : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCSleepTimerController : NSObject @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantCustomDataPlaybackQueue : MPCAssistantPlaybackQueue @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantEndpointContext : MPCAssistantContext @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantMutableRemoteControlDestination : MPCAssistantRemoteControlDestination @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantQueryPlaybackQueue : MPCAssistantPlaybackQueue @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantRadioPlaybackQueue : MPCAssistantPlaybackQueue @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantStoreTracklistPlaybackQueue : MPCAssistantPlaybackQueue @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCAssistantXSchemeURLPlaybackQueue : MPCAssistantPlaybackQueue @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCDebugCommand : MPRemoteCommand @end
MEDIAPLAYBACKCORE_EXPORT @interface MPCQueueControllerExternalSyncEdit : MPCQueueControllerEdit @end
MEDIAPLAYBACKCORE_EXPORT @interface _MPCQueueControllerDataSourceState : _MPCQueueControllerBehaviorMusicDataSourceState @end

#endif
