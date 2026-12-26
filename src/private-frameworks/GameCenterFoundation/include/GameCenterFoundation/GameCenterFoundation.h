/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef GAMECENTERFOUNDATION_H
#define GAMECENTERFOUNDATION_H

#import <Foundation/Foundation.h>

#ifndef GAMECENTERFOUNDATION_EXPORT
#define GAMECENTERFOUNDATION_EXPORT __attribute__((visibility("default")))
#endif

GAMECENTERFOUNDATION_EXPORT @interface DefaultGKViceroyNATObserver : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface DefaultGKVoiceChatService : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKAPIReporter : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementDescription : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKActivity : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKApplicationNotificationNames : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKApplicationProxy : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKApplicationWorkspace : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKAuthenticationMachine : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKBasePlayer : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKChallenge : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKChallengeEventHandler : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKClientPreferencesSupport : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKCompositeTransport : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactsIntegrationUserSettings : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKContentPropertyList : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKCredentialRenewalInfo : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKDevice : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKDispatchGroup : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKEntitledContextProvider : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKEventEmitter : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKFastSyncTransport : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendInviteActivityEvent : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendRequestURLModel : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKGame : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameActivityEventHandler : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameMatch : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameModeBannerConfig : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameSession : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKInternalRepresentation : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKLeaderboardScoreRequest : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKServiceInterface : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKServiceProxy : NSObject @end
GAMECENTERFOUNDATION_EXPORT @interface GKAccountServiceInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKAccountServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementChallenge : GKChallenge @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementThatAFriendHasInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAppMetadata : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKArtworkMetadata : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAuthenticateCredential : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAuthenticateResponse : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAvatarArtwork : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKBaseLeaderboardChallengeInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKBulletinServiceInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKBulletinServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKChallengeInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKChallengeServiceInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKChallengeServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKClientInterface : NSXPCInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKCloudPlayer : GKBasePlayer @end
GAMECENTERFOUNDATION_EXPORT @interface GKCompatibilityEntryInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKConcernInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactRelationshipResult : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactsIntegrationCohortState : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactsIntegrationControllerSettings : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactsIntegrationIDSUpdateIntervalState : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKContactsIntegrationState : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKDaemonInterface : NSXPCInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKDaemonProxy : GKServiceProxy @end
GAMECENTERFOUNDATION_EXPORT @interface GKDelayOperation : NSOperation @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendActivityInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendCodeDetailInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendServiceInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameDescriptor : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameGenre : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameHighlightInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameKitDirectoryServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameRecord : GKGame @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameServiceInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameServicePrivateInterface : GKServiceInterface @end
GAMECENTERFOUNDATION_EXPORT @interface GKLeaderboardScoreRangeRequest : GKLeaderboardScoreRequest @end
GAMECENTERFOUNDATION_EXPORT @interface GKPlayerInternal : GKInternalRepresentation @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementChallengeInternal : GKChallengeInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementDescriptionInternal : GKAchievementInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKAchievementLeaderboardScoreRangeRequest : GKLeaderboardScoreRangeRequest @end
GAMECENTERFOUNDATION_EXPORT @interface GKAnonymousGuestPlayerInternal : GKPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKFamiliarPlayerInternal : GKPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameInternal : GKGameDescriptor @end
GAMECENTERFOUNDATION_EXPORT @interface GKSpecialPlayerInternal : GKPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKAnonymousPlayerInternal : GKSpecialPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKAutomatchPlayerInternal : GKSpecialPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendPlayerInternal : GKFamiliarPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendRecommendationInternal : GKFamiliarPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKFriendRequestInternal : GKFamiliarPlayerInternal @end
GAMECENTERFOUNDATION_EXPORT @interface GKGameRecordInternal : GKGameInternal @end

#endif
