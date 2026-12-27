// CFLAGS: -Isrc/private-frameworks/GameCenterFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework GameCenterFoundation -framework GameKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for GameCenterFoundation.framework (MRC). */

#if !defined(__LP64__)
#error "gamecenterfoundation.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <GameCenterFoundation/GameCenterFoundation.h>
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
#error "gamecenterfoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/GameCenterFoundation.framework/Versions/A/GameCenterFoundation";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_GCUITester", "_GKAMSGameLayerDashboardAchievements", "_GKAMSGameLayerDashboardArcade", "_GKAMSGameLayerDashboardChallenges",
	"_GKAMSGameLayerDashboardLeaderboardChicletTapped", "_GKAMSGameLayerDashboardLeaderboardScores", "_GKAMSGameLayerDashboardLocalPlayerProfile",
	"_GKAMSGameLayerDashboardLocalPlayerProfileContext", "_GKAMSGameLayerDashboardMainScreen", "_GKAMSGameLayerDashboardMainScreenContext",
	"_GKAbsoluteTimeAsWhenString", "_GKAbsoluteTimeAsWhenStringWithOptions", "_GKAcceptGameInviteNotification", "_GKAcceptedGameInviteFromThisFriend",
	"_GKAcceptedGameInviteFromThisFriendKey", "_GKAcceptedGameInviteNotification", "_GKAcceptedTurnBasedGameEventNotification",
	"_GKAccountHasPrivacySettingsKey", "_GKAccountIsDefaultNicknameKey", "_GKAccountPrivacyNoticeVersionKey", "_GKAccountPropertyContactsLastUpdated",
	"_GKAccountsDaemonIdentifier", "_GKAccountsOfTypeGameCenter", "_GKAchievementsThrottleThreshold",
	"_GKActivityFeedMarkdownURLFormulationPathComponentAchievement", "_GKActivityFeedMarkdownURLFormulationPathComponentDashboard",
	"_GKActivityFeedMarkdownURLFormulationPathComponentGame", "_GKActivityFeedMarkdownURLFormulationPathComponentGameAvatar",
	"_GKActivityFeedMarkdownURLFormulationPathComponentLeaderboard", "_GKActivityFeedMarkdownURLFormulationPathComponentPlayer",
	"_GKActivityFeedMarkdownURLFormulationPathComponentPlayerAvatar", "_GKActivityFeedMarkdownURLFormulationQueryActivityId",
	"_GKActivityFeedMarkdownURLFormulationQueryActivityType", "_GKActivityFeedMarkdownURLFormulationQueryAdamId",
	"_GKActivityFeedMarkdownURLFormulationQueryBundleId", "_GKActivityFeedMarkdownURLFormulationQueryIds",
	"_GKActivityFeedMarkdownURLFormulationQueryName", "_GKActivityFeedMarkdownURLFormulationQueryPlayerId",
	"_GKActivityFeedMarkdownURLFormulationQueryWidgetFamily", "_GKActivityLayoutTypeMilestone", "_GKActivityLayoutTypeNormal",
	"_GKActivityLeaderboardTypeFriends", "_GKActivityLeaderboardTypeGlobal", "_GKActivityMetricsTypeAchievement", "_GKActivityMetricsTypeFriend",
	"_GKActivityMetricsTypeGameWithPlayers", "_GKActivityMetricsTypePlayerWithGame", "_GKActivityMetricsTypeScore", "_GKActivityMetricsTypeScores",
	"_GKActivitySharingRepromptLimit", "_GKActivitySharingRepromptMinDaysBetween", "_GKActivityTypeAchievement", "_GKActivityTypeFriend",
	"_GKActivityTypeGameWithPlayers", "_GKActivityTypePlayerWithGame", "_GKActivityTypeScore", "_GKActivityTypeScores", "_GKAddFriendFromFriendList",
	"_GKAddFriendFromLeaderboard", "_GKAddFriendFromSettings", "_GKAliasKey", "_GKAnonymousGuestPlayerIDSeparator", "_GKAnonymousPlayerID",
	"_GKAppDataKey", "_GKAppLaunchTime", "_GKAppLevelSignInBannerLimit", "_GKAppLevelSignInSheetLimit", "_GKAppStoreBinaryIdentifier",
	"_GKAppStoreDaemonIdentifier", "_GKAppStoreGameUISample", "_GKAppStoreIdentifier", "_GKAppStoreKitIdentifier",
	"_GKAppStoreProductPageExtensionIdentifier", "_GKAppStoreSuscribePageExtensionIdentifier", "_GKAppStoreWidgetIdentifier", "_GKAppleAccountSetupTool",
	"_GKAppleIDKey", "_GKAppleIDSettings", "_GKAppleIDSetupDaemon", "_GKApplicationLinkedOnOrAfter", "_GKApplicationStateDisplayIDKey",
	"_GKApplicationStateKey", "_GKApplicationStatePIDKey", "_GKApplicationsChangeNotificationName", "_GKArcadeIdentifier", "_GKArcadeProductFamilyId",
	"_GKArcadeTopShelfExtensionIdentifier", "_GKArcadeWidgetIdentifier", "_GKAtomicCompareAndSwap32", "_GKAtomicCompareAndSwap32Barrier",
	"_GKAtomicCompareAndSwapPtrBarrier", "_GKAtomicDecrement32", "_GKAtomicDecrement32Barrier", "_GKAtomicIncrement32", "_GKAtomicIncrement32Barrier",
	"_GKAuthenticateAlertKey", "_GKAuthenticateAlertMessageKey", "_GKAuthenticateAlertTitleKey", "_GKAuthenticateExtensionIdentifier",
	"_GKAuthenticateResponseTime", "_GKAuthorizeAccountURLKey", "_GKAutoMatchPlayerID", "_GKAutomatchedTogether", "_GKAutomatchedTogetherKey",
	"_GKAvatarCacheSubdirectoryPrefix", "_GKAvatarSubdirectoryNameForPlayerID", "_GKAvatarTypeKey", "_GKBagKey", "_GKBagKeyChallengeApprovedGames",
	"_GKBagKeyGamesFriendsPlayed", "_GKBagKeyGetAchievement", "_GKBagKeyGetAllowFriendListAccessForAllGames", "_GKBagKeyGetFindFriendsMetadata",
	"_GKBagKeyGetFriendIDs", "_GKBagKeyGetFriendInvitationMailbox", "_GKBagKeyGetGamesPlayed", "_GKBagKeyGetLeaderboard",
	"_GKBagKeyGetPerGameFriendPlayerIDs", "_GKBagKeyGetPerGameSettings", "_GKBagKeySetPerGameSettings", "_GKBagKeyWidgetDrawerActivityLivePreview",
	"_GKBagKeyWidgetDrawerActivityTTL", "_GKBlacklistedContactIdKey", "_GKBlacklistedGroupIdKey", "_GKBundleIDKey", "_GKBundleShortVersionKey",
	"_GKBundleVersionKey", "_GKCacheInvialidationKey", "_GKCacheInvialidationStoreBagKey", "_GKCancelledGameInviteNotification",
	"_GKChallengeIssueExtensionIdentifier", "_GKChangePasswordURLKey", "_GKClientDataKey", "_GKConnectingDevicesTime",
	"_GKContactViewViewServiceIdentifier", "_GKContactsAssociationIDKey", "_GKContactsIntegrationConsentAllowed", "_GKContactsIntegrationConsentDenied",
	"_GKContactsIntegrationConsentKey", "_GKContactsIntegrationConsentUndetermined", "_GKContactsIntegrationErrorDomain", "_GKContactsUIIdentifier",
	"_GKContactsUITesterIdentifier", "_GKContactsViewServiceIdentifier", "_GKContextChallenge", "_GKContextFriendsGames", "_GKContextInvite",
	"_GKContextLocalGames", "_GKContextTopGames", "_GKCopresenceCoreIdentifier", "_GKCopyLocalizedApplicationNameForDisplayIdentifier",
	"_GKCurrentEnvironmentKey", "_GKCurrentTimestamp", "_GKDTServiceHubIdentifier", "_GKDaemonIdentifier", "_GKDashboardAchievementDetail",
	"_GKDashboardAchievementList", "_GKDashboardChallengeChicletNeedsUpdate", "_GKDashboardChallengeDetail", "_GKDashboardChallengeList",
	"_GKDashboardFriendScoreDetail", "_GKDashboardFriendsOnScoreList", "_GKDashboardLeaderboardList", "_GKDashboardMeScoreDetail",
	"_GKDashboardNeedsToDismiss", "_GKDashboardOthersScoreDetail", "_GKDashboardRankOnFriendScoreDetail", "_GKDashboardRankOnMeScoreDetail",
	"_GKDashboardRankOnOthersScoreDetail", "_GKDashboardRankOnShareFriendScore", "_GKDashboardRankOnShareMeScore", "_GKDashboardScoreList",
	"_GKDashboardShareAchievement", "_GKDashboardShareFriendScore", "_GKDashboardShareMeScore", "_GKDateAsWhenString", "_GKDeclineGameInviteNotification",
	"_GKDeclineReasonKey", "_GKDeclinedCannotConnect", "_GKDeclinedDoNotDisturb", "_GKDeclinedIncompatibleGame", "_GKDeclinedIncompatibleTransport",
	"_GKDeclinedNoAnswer", "_GKDeclinedUnknown", "_GKDeclinedUser", "_GKDefaultAliasKey", "_GKDefaultContainer", "_GKDefaultIForgotURL",
	"_GKDeniedPlayerIdKey", "_GKDiagnosticExtensionIdentifier", "_GKEditAccountURLKey", "_GKEmailAddressesKey", "_GKEmailKey", "_GKEnvironmentKey",
	"_GKErrorInvalidRecipient", "_GKErrorMessageKey", "_GKErrorUnderlyingErrors", "_GKExchangeDataMaximumSize", "_GKExchangeMaxPerPlayer",
	"_GKExchangeTimeoutDefault", "_GKExchangeTimeoutNone", "_GKFindGamesKey", "_GKFindableKey", "_GKFormatNetworkStringWithArguments",
	"_GKFormattedStringFromInteger", "_GKFormattedStringFromPercentInteger", "_GKFormattedStringWithGroupingFromInteger", "_GKFrameworkVersionDescription",
	"_GKFriendBiDirectionalKey", "_GKFriendInviteViewedByReceiver", "_GKFriendLevelKey", "_GKFriendPlayedNearby", "_GKFriendPlayedNearbyKey",
	"_GKFriendPlayedWith", "_GKFriendPlayedWithKey", "_GKFriendRequestAccepted", "_GKFriendRequestCancelSending", "_GKFriendRequestCancelled",
	"_GKFriendRequestCannotSendError", "_GKFriendRequestCreated", "_GKFriendRequestExpiredError", "_GKFriendRequestExtensionIdentifier",
	"_GKFriendRequestFailSending", "_GKFriendRequestGroupRecipientError", "_GKFriendRequestOpenSettings", "_GKFriendRequestPurpleBuddyAccount",
	"_GKFriendRequestPushAcceptorID", "_GKFriendRequestPushCount", "_GKFriendRequestPushHandle", "_GKFriendRequestPushMessage",
	"_GKFriendRequestPushOriginatorEmail", "_GKFriendRequestPushOriginatorID", "_GKFriendRequestPushRecipient", "_GKFriendRequestPushRecipientKind",
	"_GKFriendRequestPushRequestID", "_GKFriendRequestRecipientNameKey", "_GKFriendRequestRecipientNameKindKey", "_GKFriendRequestRestrictedError",
	"_GKFriendRequestSent", "_GKFriendRequestTimestamp", "_GKFriendRequestURL", "_GKFriendRequestURLContactID", "_GKFriendRequestURLFriendCode",
	"_GKFriendRequestURLRequestState", "_GKFriendRequestURLSenderAlias", "_GKFriendRequestURLSenderHandle", "_GKFriendRequestURLSenderPlayerID",
	"_GKFriendRequestURLVersionNumber", "_GKFriendRequestURLZippedData", "_GKFriendRequestsBannerPercentAllowed", "_GKFriendSupportPageURL",
	"_GKFriendTypeAll", "_GKFriendTypeBiDirectional", "_GKFriendingViaPushEnabled", "_GKFullscreenSignInSheetCooldown", "_GKFullscreenSignInSheetEnabled",
	"_GKFullscreenSignInSheetInitialLimit", "_GKFullscreenSignInSheetLimit", "_GKFullscreenSignInSheetMinTimeBetween", "_GKGKTester2Identifier",
	"_GKGKTester2OldIdentifier", "_GKGameActivityDeliveredNotificationName", "_GKGameCenterBundleVersion", "_GKGameCenterDarwinTestIdentifier",
	"_GKGameCenterDashboardIdentifier", "_GKGameCenterFoundationBundle", "_GKGameCenterHUDActivityProcessIdentifier",
	"_GKGameCenterHostingContainerIdentifier", "_GKGameCenterIdentifier", "_GKGameCenterMessageExtensionIdentifier", "_GKGameCenterNotificationsBundle",
	"_GKGameCenterOverlayProcessIdentifier", "_GKGameCenterRemoteAlertIdentifier", "_GKGameCenterRemoteAlertViewControllerClassName",
	"_GKGameCenterTodayWidgetIdentifier", "_GKGameCenterToolIdentifier", "_GKGameCenterUICoreFrameworkBundle", "_GKGameCenterUIFrameworkBundle",
	"_GKGameCenterUIServiceBundle", "_GKGameCenterUIServiceIdentifier", "_GKGameControllerDaemonIdentifier", "_GKGameDescriptorKey", "_GKGameGenreID",
	"_GKGameInstalledGamesDidChangeNotification", "_GKGameKitBundle", "_GKGameKitTesterIdentifier", "_GKGameLayerDashboardAchievements",
	"_GKGameLayerDashboardAchievementsDeepLink", "_GKGameLayerDashboardAggrigateChicletTap", "_GKGameLayerDashboardArcade",
	"_GKGameLayerDashboardChallenges", "_GKGameLayerDashboardChallengesDeepLink", "_GKGameLayerDashboardLeaderboardChicletTapped",
	"_GKGameLayerDashboardLeaderboardScores", "_GKGameLayerDashboardLeaderboardSets", "_GKGameLayerDashboardLeaderboards",
	"_GKGameLayerDashboardLeaderboardsDeepLink", "_GKGameLayerDashboardLocalPlayerProfile", "_GKGameLayerDashboardMainScreen",
	"_GKGameLayerDashboardOccurrenceChangedToCurrent", "_GKGameLayerDashboardOccurrenceChangedToPrevious",
	"_GKGameLayerDashboardPlayerScopeChangedToFriends", "_GKGameLayerDashboardPlayerScopeChangedToGlobal",
	"_GKGameLayerDashboardPlayerScopeChangedToRecents", "_GKGameLayerDashboardProfileDeepLink", "_GKGameLayerDashboardScoresDeepLink",
	"_GKGameLayerDashboardScoresViewPlayerChallenged", "_GKGameLayerDashboardScoresViewPlayerProfileViewed", "_GKGameLayerDashboardScoresViewScoreShared",
	"_GKGameLayerDashboardScoresViewScrolledToTop", "_GKGameLayerDashboardTimeScopeChangedToAllTime", "_GKGameLayerDashboardTimeScopeChangedToToday",
	"_GKGameLayerDashboardTimeScopeChangedToWeek", "_GKGameLayerDashboardTimeSpentOnAchievementsScreen", "_GKGameLayerDashboardTimeSpentOnArcadeScreen",
	"_GKGameLayerDashboardTimeSpentOnChallengesScreen", "_GKGameLayerDashboardTimeSpentOnLeaderboardsScreen", "_GKGameLayerDashboardTimeSpentOnMainScreen",
	"_GKGameLayerDashboardTimeSpentOnPlayerProfileScreen", "_GKGameMetadataKey", "_GKGameOverlayUIIdentifier", "_GKGameOverlayViewServiceIdentifier",
	"_GKGamePlatformFromDyldPlatform", "_GKGamePlayerIDKey", "_GKGameSessionErrorDomain", "_GKGameTrampolineIdentifier",
	"_GKGamesAppChallengesExtensionIdentifier", "_GKGamesAppIdentifier", "_GKGamesCLIIdentifier", "_GKGetBundlePathForIdentifier",
	"_GKGetGamesPlayedDescriptorsWithinSecondsKey", "_GKGetGamesPlayedMetadataWithinSecondsKey", "_GKGetLocalizedStringFromTableInBundle",
	"_GKGetPreferredLanguage", "_GKGetProtocolVersionString", "_GKGlobalFriendListAccessAllowed", "_GKGlobalFriendListAccessDenied",
	"_GKGlobalFriendListAccessKey", "_GKGlobalFriendListAccessUndetermined", "_GKGroupActivityData", "_GKGroupActivityEligibilityChanges",
	"_GKGroupActivityPlayerToInviteNotification", "_GKHTTPShouldUsePipelining", "_GKHideFriendRecommendationSendContactsButtonKey",
	"_GKIDSLookupPushSenderCloudID", "_GKIForgotURLKey", "_GKIMDPersistenceIdentifier", "_GKImageCachePathForSubdirectoryAndFilename",
	"_GKImageCachePathForURL", "_GKImageCacheRoot", "_GKImageURLKeyForSize", "_GKImageURLKeyForSizeAndScale", "_GKImportFriendsKey",
	"_GKInfoPlistKeyFriendsAPIUsageDescription", "_GKInitiatedGameInviteToThisFriend", "_GKInitiatedGameInviteToThisFriendKey", "_GKInsecureCacheRoot",
	"_GKInternalErrorDomain", "_GKInternalTurnBasedGameEventNotification", "_GKInternetAccountsIdentifier", "_GKInvitableKey", "_GKInviteAccepted",
	"_GKInviteAdamIDKey", "_GKInviteArchivedParticipantInfoKey", "_GKInviteCDXTicketIDKey", "_GKInviteCompatibleShortVersionsKey",
	"_GKInviteCompatibleVersionsKey", "_GKInviteFlowAirDropPlayer", "_GKInviteFlowCancelAutomatching", "_GKInviteFlowComposeCancel",
	"_GKInviteFlowConnectingCancel", "_GKInviteFlowContactsPlayer", "_GKInviteFlowDetailAdd", "_GKInviteFlowDetailCancel", "_GKInviteFlowDetailSelection",
	"_GKInviteFlowFastStartCouldNotBeUsed", "_GKInviteFlowFastStartUsed", "_GKInviteFlowFriendPlayer", "_GKInviteFlowGameSupportsFastStart",
	"_GKInviteFlowInitialCancel", "_GKInviteFlowInviteFriends", "_GKInviteFlowLaunchPickerToInviteAdditionalPlayers", "_GKInviteFlowMessageBasedInvites",
	"_GKInviteFlowNearByPlayer", "_GKInviteFlowPlayNow", "_GKInviteFlowPushedBasedInvites", "_GKInviteFlowRTGameFailed",
	"_GKInviteFlowRTInviteeConnectionTime", "_GKInviteFlowRTNoOfInvitees", "_GKInviteFlowRemoveInvitedPlayer", "_GKInviteFlowSendMessage",
	"_GKInviteFlowStart", "_GKInviteFlowTypedInContacts", "_GKInviteGameIDKey", "_GKInviteGameParticipantsKey", "_GKInviteGameVersionKey",
	"_GKInviteIDKey", "_GKInviteIsFromMessageKey", "_GKInviteIsFromNearbyKey", "_GKInviteIsReinvite", "_GKInviteLobbyParticipantsKey",
	"_GKInviteMessageAbsoluteDataURLPrefix", "_GKInviteMessageKey", "_GKInviteOriginatorPlayerKey", "_GKInvitePeerBlobKey", "_GKInvitePeerNATIPKey",
	"_GKInvitePeerNATTypeKey", "_GKInvitePeerPseudonym", "_GKInviteProtocolName", "_GKInviteSelfTicketIDKey", "_GKInviteSessionIDKey",
	"_GKInviteeUILaunchTime", "_GKIsArcadeSubscriberKey", "_GKIsChallengeable", "_GKIsFriendKey", "_GKLastPlayedBundleIDKey",
	"_GKLastPlayedBundleVersionKey", "_GKLastPlayedGameIDKey", "_GKLastPlayedTimeKey", "_GKLastProtocolVersionUsedKey", "_GKLastSeenTimestamp",
	"_GKLeaderboardTimeScopeKey", "_GKLoginAppInit", "_GKLoginSignIn", "_GKLoginSignOut", "_GKLookupKeyProfileGameCenterLink",
	"_GKMacOSPreferencesExtensionIdentifier", "_GKMarkdownURLFormulationPathComponentASCLaunchTrampoline", "_GKMarkdownURLFormulationQueryLocalizedName",
	"_GKMarkdownURLFormulationQueryOpenInGamesUI", "_GKMarkdownURLFormulationQueryTopic", "_GKMarkdownURLFormulationQueryWidgetId",
	"_GKMarkdownURLFormulationQueryWidgetSize", "_GKMatchClientDataKey", "_GKMatchPushTokenKey", "_GKMatchmakerExtensionIdentifier",
	"_GKMatchmakerMatchID", "_GKMatchmakerMatchRID", "_GKMatchmakerProtocolName", "_GKMatchmakerQRAllocationDelay", "_GKMaxGameStateSizeTurnBased",
	"_GKMaxPlayersHosted", "_GKMaxPlayersP2P", "_GKMaxPlayersTurnBased", "_GKMaxRecentPlayersCount", "_GKMaxRecentPlayersTime", "_GKMessageInviteInitiate",
	"_GKMessageInviteProcessingTime", "_GKMessagesIndentifier", "_GKMetricsEventApp", "_GKMetricsEventImpressions", "_GKMetricsEventMatchFailed",
	"_GKMetricsEventPage", "_GKMetricsEventPageContext", "_GKMetricsEventPageId", "_GKMetricsEventPageType", "_GKMetricsEventRefApp",
	"_GKMetricsEventType", "_GKMetricsMAFLogEventLevelKey", "_GKMetricsThrottlePercent", "_GKMetricsValuesChangedNotification",
	"_GKMobileAddressBookIdentifier", "_GKMobilePhoneIdentifier", "_GKMobileSMSIdentifier", "_GKMoltresChallengesExtensionIdentifier",
	"_GKMoltresIdentifier", "_GKMultiplayerCancelTimeDelayInSeconds", "_GKMultiplayerContext", "_GKMultiplayerFriendSelectionImpression",
	"_GKMultiplayerLobbyImpression", "_GKMultiplayerMainLandingImpression", "_GKMuseBuddyIdentifier", "_GKNearbyDataReceivedNotification",
	"_GKNearbyEnabledKey", "_GKNearbyInviteInitiate", "_GKNearbyPlayerFoundNotification", "_GKNearbyPlayerLostNotification", "_GKNetworkRequestCount",
	"_GKNetworkRequestFailure", "_GKNewsAppIdentifier", "_GKNewsGameCenterTesterIdentifier", "_GKNumberOfAchievementPointsKey",
	"_GKNumberOfAchievementsKey", "_GKNumberOfFriendsInCommonKey", "_GKNumberOfFriendsKey", "_GKNumberOfGamesInCommonKey", "_GKNumberOfGamesPlayedKey",
	"_GKOSLoggers", "_GKOptedOutOfGameCenter", "_GKParticipantIndexKey", "_GKParticipantStatusAllTrace", "_GKParticipantStatusFailureTrace",
	"_GKParticipantStatusKey", "_GKPhotoPendingKey", "_GKPhotoURLsKey", "_GKPhotosChangedKey", "_GKPickerAddCustomMessage", "_GKPickerExpandPlayerGroup",
	"_GKPickerGameCenterGroupSelected", "_GKPickerMessageGroupSelected", "_GKPickerNearbyPlayerSelected", "_GKPickerSearchBarClicked",
	"_GKPickerSearchForPlayers", "_GKPickerSelectPlayersFromSearchResults", "_GKPineboardIdentifier", "_GKPlayerAuthenticationDidChangeNotificationName",
	"_GKPlayerCacheInternalDisplayName", "_GKPlayerDescriptorKey", "_GKPlayerDidAuthenticateNewPlayerIDKey",
	"_GKPlayerDidAuthenticateNotificationKeyPlayersSignedIn", "_GKPlayerDidAuthenticateNotificationKeyPlayersSignedOut",
	"_GKPlayerDidAuthenticateOldPlayerIDKey", "_GKPlayerDidChangeNotificationName", "_GKPlayerIDHashAddKey", "_GKPlayerIDHashModKey", "_GKPlayerIDKey",
	"_GKPlayerIDNoLongerAvailable", "_GKPlayerProfileAchievementsByGameClicked", "_GKPlayerProfileAddFriendsClicked",
	"_GKPlayerProfileContactsIntegrationConsentToggled", "_GKPlayerProfileFriendListAccessClicked", "_GKPlayerProfileFriendRequstsClicked",
	"_GKPlayerProfileFriendsAPICheckAuthorizationStatusCalled", "_GKPlayerProfileFriendsAPIDeveloperAccessRestricted",
	"_GKPlayerProfileFriendsAPIGlobalAccessToggled", "_GKPlayerProfileFriendsAPIIndividualAccessToggled",
	"_GKPlayerProfileFriendsAPILoadFriendsListCalled", "_GKPlayerProfileFriendsAPILoadFriendsListCount", "_GKPlayerProfileFriendsListClicked",
	"_GKPlayerProfileNearbyPlayersButtonToggled", "_GKPlayerProfilePrivacyAndSettingsClicked", "_GKPlayerProfilePrivacyChoiceSelected",
	"_GKPlayerProfileRecentlyPlayedWithClicked", "_GKPlayerProfileSettingsClicked", "_GKPlayerProfileSignInButtonClicked",
	"_GKPlayerProfileSignOutButtonClicked", "_GKPlayerProfileVisitFromOrigin", "_GKPlayerStatusKey", "_GKPlayersToInviteNotification",
	"_GKPredicatePrefix", "_GKPreferencesIdentifier", "_GKPrimaryCredentialDidChangeNotification", "_GKPrivacySettingsAchievementsKey",
	"_GKPrivacySettingsFriendsKey", "_GKPrivacySettingsGamesPlayedKey", "_GKPrivacySettingsKey", "_GKProcessLevelSignInPromptLimit",
	"_GKProgramaticInviteTime", "_GKPropertyListAchievementsCanReplayKey", "_GKPropertyListAchievementsEarnedDescriptionKey",
	"_GKPropertyListAchievementsHiddenUntilSubmittedKey", "_GKPropertyListAchievementsIconImageNameKey", "_GKPropertyListAchievementsIdentifierAliasesKey",
	"_GKPropertyListAchievementsIdentifierKey", "_GKPropertyListAchievementsKey", "_GKPropertyListAchievementsMaximumPointsKey",
	"_GKPropertyListAchievementsNameKey", "_GKPropertyListAchievementsUnearnedDescriptionKey", "_GKPropertyListContainerIdentifierKey",
	"_GKPropertyListDashboardImagesKey", "_GKPropertyListDashboardImagesLogoImageNameKey", "_GKPropertyListLeaderboardDefaultIdentifierKey",
	"_GKPropertyListLeaderboardSetsIconImageNameKey", "_GKPropertyListLeaderboardSetsIdentifierAliasesKey", "_GKPropertyListLeaderboardSetsIdentifierKey",
	"_GKPropertyListLeaderboardSetsKey", "_GKPropertyListLeaderboardSetsLeaderboardsKey",
	"_GKPropertyListLeaderboardSetsLeaderboardsLeaderboardIdentifierKey", "_GKPropertyListLeaderboardSetsLeaderboardsNameKey",
	"_GKPropertyListLeaderboardSetsNameKey", "_GKPropertyListLeaderboardSetsPosterImageNameKey", "_GKPropertyListLeaderboardsCombinesLeaderboardsKey",
	"_GKPropertyListLeaderboardsCombinesLeaderboardsLeaderboardIdentifierKey", "_GKPropertyListLeaderboardsIconImageNameKey",
	"_GKPropertyListLeaderboardsIdentifierAliasesKey", "_GKPropertyListLeaderboardsIdentifierKey", "_GKPropertyListLeaderboardsKey",
	"_GKPropertyListLeaderboardsNameKey", "_GKPropertyListLeaderboardsPosterImageNameKey", "_GKPropertyListLeaderboardsScoreFormatStringKey",
	"_GKPropertyListLeaderboardsScoreMaximumValueKey", "_GKPropertyListLeaderboardsScoreMinimumValueKey",
	"_GKPropertyListLeaderboardsScoreSortOrderHighToLowKey", "_GKPropertyListLeaderboardsScoreSortOrderKey",
	"_GKPropertyListLeaderboardsScoreSortOrderLowToHighKey", "_GKPropertyListLeaderboardsScoreSubmissionTypeBestKey",
	"_GKPropertyListLeaderboardsScoreSubmissionTypeKey", "_GKPropertyListLeaderboardsScoreSubmissionTypeMostRecentKey",
	"_GKPropertyListLeaderboardsScoreValueFormatIntegerKey", "_GKPropertyListLeaderboardsScoreValueFormatKey",
	"_GKPropertyListLeaderboardsScoreValueFormatMoneyKey", "_GKPropertyListLeaderboardsScoreValueFormatTimeKey",
	"_GKPropertyListMultiplayerCompatibleGamesBundleIdentifierKey", "_GKPropertyListMultiplayerCompatibleGamesBundleVersionsKey",
	"_GKPropertyListMultiplayerCompatibleGamesKey", "_GKPropertyListPropertyListVersionKey", "_GKPurpleBuddyIdentifier", "_GKPushCommandKey",
	"_GKPushDataKey", "_GKPushEnvironmentKey", "_GKPushFriendsAuthorizationStatus", "_GKPushFriendsAuthorizationStatusAuthorized",
	"_GKPushFriendsAuthorizationStatusDenied", "_GKPushFriendsAuthorizationStatusNotDetermined", "_GKPushFriendsAuthorizationStatusRemoved",
	"_GKPushInviteInitiate", "_GKPushProtocolKey", "_GKPushReceiverID", "_GKPushTokenKey", "_GKQueryParamsBagKey", "_GKRTAllConnectionAttempt",
	"_GKRTAllMatchSuccess", "_GKRTAllMatchTotal", "_GKRTAutoMatchSuccess", "_GKRTAutoMatchTotal", "_GKRTConnectionSuccessP2P",
	"_GKRTConnectionSuccessRelay", "_GKRTIndirectMatchSuccess", "_GKRTIndirectMatchTotal", "_GKRTMessageBasedMatchSuccess", "_GKRTMessageBasedMatchTotal",
	"_GKRTNearbyMatchSuccess", "_GKRTNearbyMatchTotal", "_GKRTPushBasedMatchSuccess", "_GKRTPushBasedMatchTotal", "_GKRealtimeMatchFromAPI",
	"_GKRealtimeMatchFromGameCenterUI", "_GKRealtimeMatchPersistenceTime", "_GKReceiverTappedViewPlayerProfileButton", "_GKRefreshDataTypeAsString",
	"_GKRefreshSeedKey", "_GKRelayNotification", "_GKRemoteAlertDeeplinkAchievementsIdsKey", "_GKRemoteAlertDeeplinkActionAchievementsValue",
	"_GKRemoteAlertDeeplinkActionActivityIdValue", "_GKRemoteAlertDeeplinkActionActivityTypeKey", "_GKRemoteAlertDeeplinkActionIdentifierKey",
	"_GKRemoteAlertDeeplinkActionKey", "_GKRemoteAlertDeeplinkActionLeaderboardValue", "_GKRemoteAlertDeeplinkActionNameKey",
	"_GKRemoteAlertDeeplinkActionPlayerProfileValue", "_GKRemoteAlertDeeplinkActionSystemSettingsValue", "_GKRemoteAlertDeeplinkActionWidgetFamilyKey",
	"_GKRemoteAlertDeeplinkActionWidgetIdKey", "_GKRemoteAlertDeeplinkGameAdamIdKey", "_GKRemoteAlertDeeplinkGameBundleIdentifierKey",
	"_GKRemoteAlertDeeplinkPlayerIdentifierKey", "_GKRemoteAlertUserInfoBypassPreAuthenticationKey", "_GKRemoteAlertUserInfoDashboardLaunchContextKey",
	"_GKRemoteAlertUserInfoDeeplinkKey", "_GKRemoteAlertUserInfoHostPIDKey", "_GKRemoteAlertUserInfoSerializedGameKey",
	"_GKRemoteUIAuthorizeAccountURLKey", "_GKRemoteUIChangePasswordURLKey", "_GKRemoteUIEditAccountURLKey", "_GKRemoteUIGCTermsURLKey",
	"_GKRemoteUILinkAccountsURLKey", "_GKRemoteUIReportProblemURLKey", "_GKReportProblemURLKey", "_GKReporterAMSAccessPointButtonTapped",
	"_GKReporterAccessPointAchievementHighlightTapped", "_GKReporterAccessPointButtonTapped", "_GKReporterAccessPointDisabled",
	"_GKReporterAccessPointEnabled", "_GKReporterAccessPointForYouHighlightTapped", "_GKReporterAccessPointHighlightTapped",
	"_GKReporterAccessPointLeaderboardHighlightTapped", "_GKReporterAccessPointShowHighlightsDisabled", "_GKReporterAccessPointShowHighlightsEnabled",
	"_GKReporterCSTopic", "_GKReporterChallengeAbort", "_GKReporterChallengeIssue", "_GKReporterClientPerformanceTopic",
	"_GKReporterDomainArcadeDashboard", "_GKReporterDomainArcadeForYouTapped", "_GKReporterDomainArcadeNewArcadeGamesTapped",
	"_GKReporterDomainArcadeOpenInTheAppStoreTapped", "_GKReporterDomainArcadeSeeAllFriendsPlayingTapped", "_GKReporterDomainChallenge",
	"_GKReporterDomainDashboard", "_GKReporterDomainDashboardAccessPoint", "_GKReporterDomainFriendRequestInbox",
	"_GKReporterDomainFriendRequestInboxAccept", "_GKReporterDomainFriendRequestInboxContactsSwitchOff",
	"_GKReporterDomainFriendRequestInboxContactsSwitchOn", "_GKReporterDomainFriendRequestInboxDecline",
	"_GKReporterDomainFriendRequestInboxFriendRequestCount", "_GKReporterDomainGameControllerSupport", "_GKReporterDomainGameDetail",
	"_GKReporterDomainGameLayerDashboard", "_GKReporterDomainImprovedFriendingUIInteractions", "_GKReporterDomainInvite", "_GKReporterDomainInviteFlow",
	"_GKReporterDomainInviteInitiateType", "_GKReporterDomainInviteNearbyResponse", "_GKReporterDomainInviteParticipantStatusUpdate",
	"_GKReporterDomainInviteReceivedTime", "_GKReporterDomainLogin", "_GKReporterDomainManualFriending", "_GKReporterDomainMatch",
	"_GKReporterDomainMultiplayerContactSelected", "_GKReporterDomainMultiplayerFriendSelected", "_GKReporterDomainMultiplayerNearbySelected",
	"_GKReporterDomainMultiplayerPlayerSelectionDashboard", "_GKReporterDomainMultiplayerRecentlyPlayedWithSelected", "_GKReporterDomainNetworkRequests",
	"_GKReporterDomainOnboardingEvent", "_GKReporterDomainPlayerAuthentication", "_GKReporterDomainPlayerProfileDashboard", "_GKReporterDomainPushCount",
	"_GKReporterDomainRTMultiplayerConnectionResult", "_GKReporterDomainRTMultiplayerConnectionType", "_GKReporterDomainRelay",
	"_GKReporterDomainSettings", "_GKReporterDomainTurnBased", "_GKReporterGCPerformanceTopic", "_GKReporterGameControllerConnected",
	"_GKReporterGameControllerUsedInGameLayer", "_GKReporterGameControllerUsedToShowDashboard", "_GKReporterGameDetailShowStorePage",
	"_GKReporterGameMetadata", "_GKReporterGamesMappingTopic", "_GKReporterHighlightedAccessPointDisplayed", "_GKReporterInviteAcceptApp",
	"_GKReporterInviteAcceptNearby", "_GKReporterInviteAcceptUser", "_GKReporterInviteCancel", "_GKReporterInviteCancelNearby",
	"_GKReporterInviteDeclineCantConnect", "_GKReporterInviteDeclineDoNotDisturb", "_GKReporterInviteDeclineIncompatibleGame",
	"_GKReporterInviteDeclineIncompatibleTransport", "_GKReporterInviteDeclineNearby", "_GKReporterInviteDeclineNoAnswer", "_GKReporterInviteDeclineUser",
	"_GKReporterInviteFail", "_GKReporterInviteInitiate", "_GKReporterInviteInitiateNearby", "_GKReporterInviteUninvite", "_GKReporterKeyAdamID",
	"_GKReporterKeyBundleID", "_GKReporterKeyButton", "_GKReporterKeyChiclet", "_GKReporterKeyCount", "_GKReporterKeyEventType",
	"_GKReporterKeyFriendCount", "_GKReporterKeyFriendsPlayedThisGame", "_GKReporterKeyInboxFriendRequestCount", "_GKReporterKeyInviteeCount",
	"_GKReporterKeyReplayCount", "_GKReporterKeyScoreRank", "_GKReporterKeyTimeSpan", "_GKReporterMatchAdd", "_GKReporterMatchAddHosted",
	"_GKReporterMatchCancel", "_GKReporterMatchConnect", "_GKReporterMatchConnectionFail", "_GKReporterMatchDisconnect", "_GKReporterMatchFail",
	"_GKReporterMatchFind", "_GKReporterMatchFindHosted", "_GKReporterMatchQuery", "_GKReporterMatchQueryGroup", "_GKReporterMatchQueryQueue",
	"_GKReporterMatchVoiceChatInitilized", "_GKReporterMultiplayerActivityTopic", "_GKReporterOnboardingAvatarDeleted",
	"_GKReporterOnboardingAvatarEditingCancelled", "_GKReporterOnboardingAvatarTapped", "_GKReporterOnboardingAvatarUpdated",
	"_GKReporterOnboardingCompleted", "_GKReporterOnboardingContactsIntegrationConsentAccepted", "_GKReporterOnboardingContactsIntegrationConsentBack",
	"_GKReporterOnboardingContactsIntegrationConsentDisplayed", "_GKReporterOnboardingContactsIntegrationConsentOptInNavigated",
	"_GKReporterOnboardingContactsIntegrationConsentOptOutNavigated", "_GKReporterOnboardingContactsIntegrationConsentServerError",
	"_GKReporterOnboardingContactsIntegrationConsentSkipped", "_GKReporterOnboardingDefaultNicknameChanged", "_GKReporterOnboardingDuration",
	"_GKReporterOnboardingErrorUpdatingAvatar", "_GKReporterOnboardingFriendSuggestionsAcknowledged", "_GKReporterOnboardingNicknameEditingCancelled",
	"_GKReporterOnboardingNicknameTapped", "_GKReporterOnboardingNicknameUpdatedSuccessfully", "_GKReporterOnboardingNotNowPressed",
	"_GKReporterOnboardingPersonalizationAcknowledged", "_GKReporterOnboardingPersonalizationDismissed", "_GKReporterOnboardingPersonalizationImpression",
	"_GKReporterOnboardingPersonalizationNavigated", "_GKReporterOnboardingPrivacyAcknowledged", "_GKReporterOnboardingPrivacyLinkTapped",
	"_GKReporterOnboardingSignOutCanceled", "_GKReporterOnboardingSignOutTapped", "_GKReporterOnboardingSignedOut", "_GKReporterOnboardingTerminated",
	"_GKReporterOnboardingWelcomeImpression", "_GKReporterOnboardingWelcomeNavigated", "_GKReporterOnboardingWhatsNewImpression",
	"_GKReporterOnboardingWhatsNewNavigated", "_GKReporterPlayerAuthenticationAuthKitInvocation", "_GKReporterPlayerAuthenticationDRMResponseTime",
	"_GKReporterPlayerAuthenticationDeviceOffline", "_GKReporterPlayerAuthenticationElapsedTime", "_GKReporterPlayerAuthenticationElapsedTimeWithUI",
	"_GKReporterPlayerAuthenticationFailure", "_GKReporterPlayerAuthenticationGreenBuddyInvocation", "_GKReporterPlayerAuthenticationLoginCancel",
	"_GKReporterPlayerAuthenticationPlayerAuthenticated", "_GKReporterPlayerAuthenticationStart", "_GKReporterPushCountAll",
	"_GKReporterPushCountChallengeCompleted", "_GKReporterPushCountChallengeReceived", "_GKReporterPushCountInviteAccept",
	"_GKReporterPushCountInviteCancel", "_GKReporterPushCountInviteDecline", "_GKReporterPushCountInviteInitiate", "_GKReporterPushCountMatchmaking",
	"_GKReporterPushCountProfileUpdate", "_GKReporterPushCountRelay", "_GKReporterPushCountSessions", "_GKReporterPushCountSessionsInvite",
	"_GKReporterPushCountSessionsMessage", "_GKReporterPushCountTurnBased", "_GKReporterPushCountTurnBasedClear", "_GKReporterPushCountTurnBasedCompleted",
	"_GKReporterPushCountTurnBasedExchangeCanceled", "_GKReporterPushCountTurnBasedExchangeCompleted", "_GKReporterPushCountTurnBasedExchangeRequested",
	"_GKReporterPushCountTurnBasedInitiate", "_GKReporterPushCountTurnBasedMatchChanged", "_GKReporterPushCountTurnBasedReminder",
	"_GKReporterPushCountTurnBasedTurn", "_GKReporterPushCountTurnBasedTurnCount", "_GKReporterRelayCancel", "_GKReporterRelayInitiate",
	"_GKReporterRelayUpdate", "_GKReporterSettingsFriendList", "_GKReporterSettingsFriendListLoadTime", "_GKReporterSettingsGameCenterProfile",
	"_GKReporterSettingsProfilePrivacy", "_GKReporterSettingsProfilePrivacyFrom", "_GKReporterSettingsProfilePrivacyTo", "_GKReporterSettingsRemoveFriend",
	"_GKReporterTurnBasedAccept", "_GKReporterTurnBasedDecline", "_GKReporterTurnBasedMatchAccept", "_GKReporterTurnBasedMatchDecline",
	"_GKReporterTurnBasedMatchFind", "_GKReporterTurnBasedShowMatch", "_GKRequestStatusKey", "_GKSandboxedKey",
	"_GKSavedGameDocumentConflictStateChangedNotification", "_GKSavedGameDocumentModifiedNotification", "_GKScoresThrottleThreshold",
	"_GKSenderTappedViewPlayerProfileButton", "_GKServerErrorDomain", "_GKServerHostedKey", "_GKServerPlatformStringMacOS", "_GKServerPlatformStringTVOS",
	"_GKServerPlatformStringWatchOS", "_GKServerPlatformStringiOS", "_GKServerPlatformStringxrOS", "_GKServerStatusCode", "_GKServiceLastUpdateTimestamp",
	"_GKSessionErrorDomain", "_GKSessionRateLimiting", "_GKSetMatchRequestRecipientsNotification", "_GKSetPreferredLanguage", "_GKSetupAccountURLKey",
	"_GKShimGameServicesIntegrationTests", "_GKSignInBannerCooldown", "_GKSignInBannerEnabled", "_GKSignInBannerInitialLimit", "_GKSignInBannerLimit",
	"_GKSignInBannerMinTimeBetween", "_GKSpecialActivityTypeAddFriends", "_GKSpringboardIdentifier", "_GKStackTraceWithFrameLimit", "_GKStashStackTrace",
	"_GKStashedStackTrace", "_GKSuggestedTransportVersionKey", "_GKSuggestedTransportVersionPushShortKey", "_GKSupportDataRoot", "_GKSupportLogRoot",
	"_GKSupportedTransportVersionsKey", "_GKSupportsFriendingViaPushForIDS", "_GKSupportsMultiplayerActivities", "_GKTTRBulletinKeyRadarID",
	"_GKTTRBulletinKeyRequesterPlayerAlias", "_GKTTRBulletinKeySubtitle", "_GKTTRBulletinKeyType", "_GKTTRBulletinKeyURL", "_GKTVAppStoreIdentifier",
	"_GKTVAppStoreTopShelfExtensionIdentifier", "_GKTVSettingsIdentifier", "_GKTeamPlayerIDKey", "_GKTotalInviteReceivedTime",
	"_GKTransportAddedGameParticipantsKey", "_GKTransportAddedLobbyParticipantsKey", "_GKTransportPlayerIDKey", "_GKTransportPlayerTokenMapKey",
	"_GKTransportPseudonymKey", "_GKTransportRemovedGameParticipantsKey", "_GKTransportRemovedLobbyParticipantsKey", "_GKTurnBasedGameDataCacheRoot",
	"_GKTurnBasedMatchmakerExtensionIdentifier", "_GKTurnTimeoutDefault", "_GKTurnTimeoutNone", "_GKUISetRemote", "_GKURLComponentAcceptFriendRequest",
	"_GKURLComponentChangePassword", "_GKURLComponentCreateAccount", "_GKURLComponentEditAccount", "_GKURLComponentFriendRequest",
	"_GKURLComponentFriends", "_GKURLComponentGame", "_GKURLComponentGameCenterScheme", "_GKURLComponentGames", "_GKURLComponentHTTPSScheme",
	"_GKURLComponentHTTPScheme", "_GKURLComponentHostProduction", "_GKURLComponentHostTD1Internal", "_GKURLComponentHostTD2Internal",
	"_GKURLComponentHostTD3Internal", "_GKURLComponentHostTD4Internal", "_GKURLComponentITMSGCSScheme", "_GKURLComponentITMSGCScheme", "_GKURLComponentMe",
	"_GKURLComponentPlayer", "_GKURLComponentRecommendations", "_GKURLComponentRequests", "_GKURLComponentSignIn", "_GKURLComponentStore",
	"_GKURLComponentVerifyAccount", "_GKUnderageKey", "_GKUniqueTestCachePath", "_GKUnknownPlayerID", "_GKUpdateGameInviteNotification", "_GKVerifiedKey",
	"_GKViewFriendListButtonTapped", "_GKViewFriendProfileButtonTapped", "_GKVoiceChatServiceErrorDomain", "_GKWidgetExtensionIdentifier",
	"_GKWidgetIdentifier", "_GKXCTestInternalAngel", "_OBJC_CLASS_$_DefaultGKViceroyNATObserver", "_OBJC_CLASS_$_DefaultGKVoiceChatService",
	"_OBJC_CLASS_$_GKAPIReporter", "_OBJC_CLASS_$_GKAccountServiceInterface", "_OBJC_CLASS_$_GKAccountServicePrivateInterface",
	"_OBJC_CLASS_$_GKAchievementChallenge", "_OBJC_CLASS_$_GKAchievementChallengeInternal", "_OBJC_CLASS_$_GKAchievementDescription",
	"_OBJC_CLASS_$_GKAchievementDescriptionInternal", "_OBJC_CLASS_$_GKAchievementInternal", "_OBJC_CLASS_$_GKAchievementLeaderboardScoreRangeRequest",
	"_OBJC_CLASS_$_GKAchievementThatAFriendHasInternal", "_OBJC_CLASS_$_GKActivity", "_OBJC_CLASS_$_GKAnonymousGuestPlayerInternal",
	"_OBJC_CLASS_$_GKAnonymousPlayerInternal", "_OBJC_CLASS_$_GKAppMetadata", "_OBJC_CLASS_$_GKApplicationNotificationNames",
	"_OBJC_CLASS_$_GKApplicationProxy", "_OBJC_CLASS_$_GKApplicationWorkspace", "_OBJC_CLASS_$_GKArtworkMetadata",
	"_OBJC_CLASS_$_GKAuthenticateCredential", "_OBJC_CLASS_$_GKAuthenticateResponse", "_OBJC_CLASS_$_GKAuthenticationMachine",
	"_OBJC_CLASS_$_GKAutomatchPlayerInternal", "_OBJC_CLASS_$_GKAvatarArtwork", "_OBJC_CLASS_$_GKBaseLeaderboardChallengeInternal",
	"_OBJC_CLASS_$_GKBasePlayer", "_OBJC_CLASS_$_GKBulletinServiceInterface", "_OBJC_CLASS_$_GKBulletinServicePrivateInterface",
	"_OBJC_CLASS_$_GKChallenge", "_OBJC_CLASS_$_GKChallengeEventHandler", "_OBJC_CLASS_$_GKChallengeInternal", "_OBJC_CLASS_$_GKChallengeServiceInterface",
	"_OBJC_CLASS_$_GKChallengeServicePrivateInterface", "_OBJC_CLASS_$_GKClientInterface", "_OBJC_CLASS_$_GKClientPreferencesSupport",
	"_OBJC_CLASS_$_GKCloudPlayer", "_OBJC_CLASS_$_GKCompatibilityEntryInternal", "_OBJC_CLASS_$_GKCompositeTransport", "_OBJC_CLASS_$_GKConcernInternal",
	"_OBJC_CLASS_$_GKContactRelationshipResult", "_OBJC_CLASS_$_GKContactsIntegrationCohortState", "_OBJC_CLASS_$_GKContactsIntegrationControllerSettings",
	"_OBJC_CLASS_$_GKContactsIntegrationIDSUpdateIntervalState", "_OBJC_CLASS_$_GKContactsIntegrationState",
	"_OBJC_CLASS_$_GKContactsIntegrationUserSettings", "_OBJC_CLASS_$_GKContentPropertyList", "_OBJC_CLASS_$_GKCredentialRenewalInfo",
	"_OBJC_CLASS_$_GKDaemonInterface", "_OBJC_CLASS_$_GKDaemonProxy", "_OBJC_CLASS_$_GKDelayOperation", "_OBJC_CLASS_$_GKDevice",
	"_OBJC_CLASS_$_GKDispatchGroup", "_OBJC_CLASS_$_GKEntitledContextProvider", "_OBJC_CLASS_$_GKEventEmitter", "_OBJC_CLASS_$_GKFamiliarPlayerInternal",
	"_OBJC_CLASS_$_GKFastSyncTransport", "_OBJC_CLASS_$_GKFriendActivityInternal", "_OBJC_CLASS_$_GKFriendCodeDetailInternal",
	"_OBJC_CLASS_$_GKFriendInviteActivityEvent", "_OBJC_CLASS_$_GKFriendPlayerInternal", "_OBJC_CLASS_$_GKFriendRecommendationInternal",
	"_OBJC_CLASS_$_GKFriendRequestInternal", "_OBJC_CLASS_$_GKFriendRequestURLModel", "_OBJC_CLASS_$_GKFriendServiceInterface",
	"_OBJC_CLASS_$_GKFriendServicePrivateInterface", "_OBJC_CLASS_$_GKGame", "_OBJC_CLASS_$_GKGameActivityEventHandler", "_OBJC_CLASS_$_GKGameDescriptor",
	"_OBJC_CLASS_$_GKGameGenre", "_OBJC_CLASS_$_GKGameHighlightInternal", "_OBJC_CLASS_$_GKGameInternal",
	"_OBJC_CLASS_$_GKGameKitDirectoryServicePrivateInterface", "_OBJC_CLASS_$_GKGameMatch", "_OBJC_CLASS_$_GKGameModeBannerConfig",
	"_OBJC_CLASS_$_GKGameRecord", "_OBJC_CLASS_$_GKGameRecordInternal", "_OBJC_CLASS_$_GKGameServiceInterface",
	"_OBJC_CLASS_$_GKGameServicePrivateInterface", "_OBJC_CLASS_$_GKGameSession", "_OBJC_CLASS_$_GKGameSettingsInternal",
	"_OBJC_CLASS_$_GKGameStatServiceInterface", "_OBJC_CLASS_$_GKGameStatServicePrivateInterface", "_OBJC_CLASS_$_GKGameSummaryInternal",
	"_OBJC_CLASS_$_GKImageRestrictions", "_OBJC_CLASS_$_GKInstallMetadata", "_OBJC_CLASS_$_GKInternalRepresentation", "_OBJC_CLASS_$_GKInvite",
	"_OBJC_CLASS_$_GKInviteAcceptResponse", "_OBJC_CLASS_$_GKInviteInitiateResponse", "_OBJC_CLASS_$_GKInviteInternal",
	"_OBJC_CLASS_$_GKInviteMessageSupport", "_OBJC_CLASS_$_GKLeaderboard", "_OBJC_CLASS_$_GKLeaderboardChallengeActiveInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeActivePageInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeBundleAndCountInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeComparisonInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeCompletedSummaryInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeDetailsInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeDetailsPageInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeInviteInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeInvitePageInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeInviteStatusInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeInviteeInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeInviteeStatusInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeParticipantInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeParticipantSummaryInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengePlayerAndCountInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeSummaryInternal",
	"_OBJC_CLASS_$_GKLeaderboardChallengeWinComparisonInternal", "_OBJC_CLASS_$_GKLeaderboardChallengeWinComparisonPageInternal",
	"_OBJC_CLASS_$_GKLeaderboardEntry", "_OBJC_CLASS_$_GKLeaderboardEntryInternal", "_OBJC_CLASS_$_GKLeaderboardInternal",
	"_OBJC_CLASS_$_GKLeaderboardScore", "_OBJC_CLASS_$_GKLeaderboardScorePlayersRequest", "_OBJC_CLASS_$_GKLeaderboardScoreRangeRequest",
	"_OBJC_CLASS_$_GKLeaderboardScoreRequest", "_OBJC_CLASS_$_GKLeaderboardSet", "_OBJC_CLASS_$_GKLeaderboardSetInternal",
	"_OBJC_CLASS_$_GKLeaderboardSummary", "_OBJC_CLASS_$_GKLeaderboardSummaryInternal", "_OBJC_CLASS_$_GKLimitedPresentationConfig",
	"_OBJC_CLASS_$_GKLimitedPresentationContext", "_OBJC_CLASS_$_GKLimitedPresentationManager", "_OBJC_CLASS_$_GKLocalPlayerInternal",
	"_OBJC_CLASS_$_GKLocalizedAchievementDescription", "_OBJC_CLASS_$_GKMatch", "_OBJC_CLASS_$_GKMatchBackgroundAssertionManager",
	"_OBJC_CLASS_$_GKMatchEvent", "_OBJC_CLASS_$_GKMatchEventQueue", "_OBJC_CLASS_$_GKMatchPacket", "_OBJC_CLASS_$_GKMatchRequestInternal",
	"_OBJC_CLASS_$_GKMatchResponse", "_OBJC_CLASS_$_GKMatchedPlayers", "_OBJC_CLASS_$_GKMatchmaker", "_OBJC_CLASS_$_GKMessageInboxEntryInternal",
	"_OBJC_CLASS_$_GKMetricsReportingSessionDelegate", "_OBJC_CLASS_$_GKMultiplayerActivityReporter", "_OBJC_CLASS_$_GKMultiplayerDaemonProxyHelper",
	"_OBJC_CLASS_$_GKMultiplayerGroupInternal", "_OBJC_CLASS_$_GKMultiplayerServiceInterface", "_OBJC_CLASS_$_GKMultiplayerServicePrivateInterface",
	"_OBJC_CLASS_$_GKNearbyDevice", "_OBJC_CLASS_$_GKObserverTrampoline", "_OBJC_CLASS_$_GKOperationQueue", "_OBJC_CLASS_$_GKPlayerActivityInternal",
	"_OBJC_CLASS_$_GKPlayerActivityItemInternal", "_OBJC_CLASS_$_GKPlayerActivityRelationshipAchievement",
	"_OBJC_CLASS_$_GKPlayerActivityRelationshipBase", "_OBJC_CLASS_$_GKPlayerActivityRelationshipGame", "_OBJC_CLASS_$_GKPlayerActivityRelationshipIcon",
	"_OBJC_CLASS_$_GKPlayerActivityRelationshipLeaderboard", "_OBJC_CLASS_$_GKPlayerActivityRelationshipLeaderboardScore",
	"_OBJC_CLASS_$_GKPlayerActivityRelationshipPlayer", "_OBJC_CLASS_$_GKPlayerActivityRelationships", "_OBJC_CLASS_$_GKPlayerActivitySectionInternal",
	"_OBJC_CLASS_$_GKPlayerActivitySpecialItemInternal", "_OBJC_CLASS_$_GKPlayerCredential", "_OBJC_CLASS_$_GKPlayerCredentialController",
	"_OBJC_CLASS_$_GKPlayerEmailInternal", "_OBJC_CLASS_$_GKPlayerInternal", "_OBJC_CLASS_$_GKPlayerInternalOnboarding", "_OBJC_CLASS_$_GKPreferences",
	"_OBJC_CLASS_$_GKPrivacyContentVersion", "_OBJC_CLASS_$_GKProfileServiceInterface", "_OBJC_CLASS_$_GKProfileServicePrivateInterface",
	"_OBJC_CLASS_$_GKReachability", "_OBJC_CLASS_$_GKRecentMatchInternal", "_OBJC_CLASS_$_GKRecoveryAttempter", "_OBJC_CLASS_$_GKRecurrenceRule",
	"_OBJC_CLASS_$_GKReporter", "_OBJC_CLASS_$_GKRequestIdentifier", "_OBJC_CLASS_$_GKSaveAccountResult", "_OBJC_CLASS_$_GKSavedGame",
	"_OBJC_CLASS_$_GKSavedGameDocument", "_OBJC_CLASS_$_GKSavedGameManager", "_OBJC_CLASS_$_GKScopedIDs", "_OBJC_CLASS_$_GKScopedIdManager",
	"_OBJC_CLASS_$_GKScore", "_OBJC_CLASS_$_GKScoreChallenge", "_OBJC_CLASS_$_GKScoreChallengeInternal", "_OBJC_CLASS_$_GKScoreInternal",
	"_OBJC_CLASS_$_GKScoreParser", "_OBJC_CLASS_$_GKServiceInterface", "_OBJC_CLASS_$_GKServiceProxy", "_OBJC_CLASS_$_GKSession",
	"_OBJC_CLASS_$_GKSignInOriginManager", "_OBJC_CLASS_$_GKSignInVisibilityConfig", "_OBJC_CLASS_$_GKSignInVisibilityManager",
	"_OBJC_CLASS_$_GKSpecialPlayerInternal", "_OBJC_CLASS_$_GKSupportedTransport", "_OBJC_CLASS_$_GKTTRLogRequestInfo",
	"_OBJC_CLASS_$_GKTTRMultiplayerParticipant", "_OBJC_CLASS_$_GKTextModerator", "_OBJC_CLASS_$_GKThreadsafeDictionary",
	"_OBJC_CLASS_$_GKTransportContext", "_OBJC_CLASS_$_GKTransportMonitor", "_OBJC_CLASS_$_GKTransportMonitorPlayerStat",
	"_OBJC_CLASS_$_GKTransportMonitorStat", "_OBJC_CLASS_$_GKTransportParticipant", "_OBJC_CLASS_$_GKTurnBasedEventHandler",
	"_OBJC_CLASS_$_GKTurnBasedExchange", "_OBJC_CLASS_$_GKTurnBasedExchangeInternal", "_OBJC_CLASS_$_GKTurnBasedExchangeReply",
	"_OBJC_CLASS_$_GKTurnBasedExchangeReplyInternal", "_OBJC_CLASS_$_GKTurnBasedMatchInternal", "_OBJC_CLASS_$_GKTurnBasedParticipantInternal",
	"_OBJC_CLASS_$_GKTurnBasedServiceInterface", "_OBJC_CLASS_$_GKTurnBasedServicePrivateInterface", "_OBJC_CLASS_$_GKUnauthenticatedPlayerInternal",
	"_OBJC_CLASS_$_GKUnknownPlayerInternal", "_OBJC_CLASS_$_GKUpdateGroup", "_OBJC_CLASS_$_GKUpdateGroupNotifier", "_OBJC_CLASS_$_GKUpdateInviteInfo",
	"_OBJC_CLASS_$_GKUtilityServiceInterface", "_OBJC_CLASS_$_GKUtilityServicePrivateInterface", "_OBJC_CLASS_$_GKUtils",
	"_OBJC_CLASS_$_GKViceroyBluetoothSupport", "_OBJC_CLASS_$_GKViceroyLeaderElector", "_OBJC_CLASS_$_GKViceroyNATConfiguration",
	"_OBJC_CLASS_$_GKViceroyNATObserverFactory", "_OBJC_CLASS_$_GKViceroyNATTypeHelper", "_OBJC_CLASS_$_GKViceroyNearbyDiscovery",
	"_OBJC_CLASS_$_GKViceroyRelay", "_OBJC_CLASS_$_GKViceroySession", "_OBJC_CLASS_$_GKViceroyTransport", "_OBJC_CLASS_$_GKViceroyVoiceChat",
	"_OBJC_CLASS_$_GKViceroyVoiceChatServiceFactory", "_OBJC_CLASS_$_GKVoiceChat", "_OBJC_CLASS_$_GKVoiceChatService",
	"_OBJC_CLASS_$_NoopGKViceroyNATObserver", "_OBJC_CLASS_$_NoopGKVoiceChatService", "_OBJC_CLASS_$__GKIncompletePlayer", "_OBJC_CLASS_$__GKStateMachine",
	"_OBJC_CLASS_$__GKURLRequestDictionaryKey", "_OBJC_CLASS_$__TtC20GameCenterFoundation19GCFLocalizedStrings",
	"_OBJC_CLASS_$__TtC20GameCenterFoundation22ExponentialBackoffTask", "_OBJC_CLASS_$__TtC20GameCenterFoundation22GKGroupActivityManager",
	"_OBJC_CLASS_$__TtC20GameCenterFoundation23GCFLocalizedStringsDict", "_OBJC_CLASS_$__TtC20GameCenterFoundation23GKDaemonProxySignposter",
	"_OBJC_METACLASS_$_DefaultGKViceroyNATObserver", "_OBJC_METACLASS_$_DefaultGKVoiceChatService", "_OBJC_METACLASS_$_GKAPIReporter",
	"_OBJC_METACLASS_$_GKAccountServiceInterface", "_OBJC_METACLASS_$_GKAccountServicePrivateInterface", "_OBJC_METACLASS_$_GKAchievementChallenge",
	"_OBJC_METACLASS_$_GKAchievementChallengeInternal", "_OBJC_METACLASS_$_GKAchievementDescription", "_OBJC_METACLASS_$_GKAchievementDescriptionInternal",
	"_OBJC_METACLASS_$_GKAchievementInternal", "_OBJC_METACLASS_$_GKAchievementLeaderboardScoreRangeRequest",
	"_OBJC_METACLASS_$_GKAchievementThatAFriendHasInternal", "_OBJC_METACLASS_$_GKActivity", "_OBJC_METACLASS_$_GKAnonymousGuestPlayerInternal",
	"_OBJC_METACLASS_$_GKAnonymousPlayerInternal", "_OBJC_METACLASS_$_GKAppMetadata", "_OBJC_METACLASS_$_GKApplicationNotificationNames",
	"_OBJC_METACLASS_$_GKApplicationProxy", "_OBJC_METACLASS_$_GKApplicationWorkspace", "_OBJC_METACLASS_$_GKArtworkMetadata",
	"_OBJC_METACLASS_$_GKAuthenticateCredential", "_OBJC_METACLASS_$_GKAuthenticateResponse", "_OBJC_METACLASS_$_GKAuthenticationMachine",
	"_OBJC_METACLASS_$_GKAutomatchPlayerInternal", "_OBJC_METACLASS_$_GKAvatarArtwork", "_OBJC_METACLASS_$_GKBaseLeaderboardChallengeInternal",
	"_OBJC_METACLASS_$_GKBasePlayer", "_OBJC_METACLASS_$_GKBulletinServiceInterface", "_OBJC_METACLASS_$_GKBulletinServicePrivateInterface",
	"_OBJC_METACLASS_$_GKChallenge", "_OBJC_METACLASS_$_GKChallengeEventHandler", "_OBJC_METACLASS_$_GKChallengeInternal",
	"_OBJC_METACLASS_$_GKChallengeServiceInterface", "_OBJC_METACLASS_$_GKChallengeServicePrivateInterface", "_OBJC_METACLASS_$_GKClientInterface",
	"_OBJC_METACLASS_$_GKClientPreferencesSupport", "_OBJC_METACLASS_$_GKCloudPlayer", "_OBJC_METACLASS_$_GKCompatibilityEntryInternal",
	"_OBJC_METACLASS_$_GKCompositeTransport", "_OBJC_METACLASS_$_GKConcernInternal", "_OBJC_METACLASS_$_GKContactRelationshipResult",
	"_OBJC_METACLASS_$_GKContactsIntegrationCohortState", "_OBJC_METACLASS_$_GKContactsIntegrationControllerSettings",
	"_OBJC_METACLASS_$_GKContactsIntegrationIDSUpdateIntervalState", "_OBJC_METACLASS_$_GKContactsIntegrationState",
	"_OBJC_METACLASS_$_GKContactsIntegrationUserSettings", "_OBJC_METACLASS_$_GKContentPropertyList", "_OBJC_METACLASS_$_GKCredentialRenewalInfo",
	"_OBJC_METACLASS_$_GKDaemonInterface", "_OBJC_METACLASS_$_GKDaemonProxy", "_OBJC_METACLASS_$_GKDelayOperation", "_OBJC_METACLASS_$_GKDevice",
	"_OBJC_METACLASS_$_GKDispatchGroup", "_OBJC_METACLASS_$_GKEntitledContextProvider", "_OBJC_METACLASS_$_GKEventEmitter",
	"_OBJC_METACLASS_$_GKFamiliarPlayerInternal", "_OBJC_METACLASS_$_GKFastSyncTransport", "_OBJC_METACLASS_$_GKFriendActivityInternal",
	"_OBJC_METACLASS_$_GKFriendCodeDetailInternal", "_OBJC_METACLASS_$_GKFriendInviteActivityEvent", "_OBJC_METACLASS_$_GKFriendPlayerInternal",
	"_OBJC_METACLASS_$_GKFriendRecommendationInternal", "_OBJC_METACLASS_$_GKFriendRequestInternal", "_OBJC_METACLASS_$_GKFriendRequestURLModel",
	"_OBJC_METACLASS_$_GKFriendServiceInterface", "_OBJC_METACLASS_$_GKFriendServicePrivateInterface", "_OBJC_METACLASS_$_GKGame",
	"_OBJC_METACLASS_$_GKGameActivityEventHandler", "_OBJC_METACLASS_$_GKGameDescriptor", "_OBJC_METACLASS_$_GKGameGenre",
	"_OBJC_METACLASS_$_GKGameHighlightInternal", "_OBJC_METACLASS_$_GKGameInternal", "_OBJC_METACLASS_$_GKGameKitDirectoryServicePrivateInterface",
	"_OBJC_METACLASS_$_GKGameMatch", "_OBJC_METACLASS_$_GKGameModeBannerConfig", "_OBJC_METACLASS_$_GKGameRecord",
	"_OBJC_METACLASS_$_GKGameRecordInternal", "_OBJC_METACLASS_$_GKGameServiceInterface", "_OBJC_METACLASS_$_GKGameServicePrivateInterface",
	"_OBJC_METACLASS_$_GKGameSession", "_OBJC_METACLASS_$_GKGameSettingsInternal", "_OBJC_METACLASS_$_GKGameStatServiceInterface",
	"_OBJC_METACLASS_$_GKGameStatServicePrivateInterface", "_OBJC_METACLASS_$_GKGameSummaryInternal", "_OBJC_METACLASS_$_GKImageRestrictions",
	"_OBJC_METACLASS_$_GKInstallMetadata", "_OBJC_METACLASS_$_GKInternalRepresentation", "_OBJC_METACLASS_$_GKInvite",
	"_OBJC_METACLASS_$_GKInviteAcceptResponse", "_OBJC_METACLASS_$_GKInviteInitiateResponse", "_OBJC_METACLASS_$_GKInviteInternal",
	"_OBJC_METACLASS_$_GKInviteMessageSupport", "_OBJC_METACLASS_$_GKLeaderboard", "_OBJC_METACLASS_$_GKLeaderboardChallengeActiveInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeActivePageInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeBundleAndCountInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeComparisonInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeCompletedSummaryInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeDetailsInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeDetailsPageInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeInviteInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeInvitePageInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeInviteStatusInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeInviteeInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeInviteeStatusInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeParticipantInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeParticipantSummaryInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengePlayerAndCountInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeSummaryInternal",
	"_OBJC_METACLASS_$_GKLeaderboardChallengeWinComparisonInternal", "_OBJC_METACLASS_$_GKLeaderboardChallengeWinComparisonPageInternal",
	"_OBJC_METACLASS_$_GKLeaderboardEntry", "_OBJC_METACLASS_$_GKLeaderboardEntryInternal", "_OBJC_METACLASS_$_GKLeaderboardInternal",
	"_OBJC_METACLASS_$_GKLeaderboardScore", "_OBJC_METACLASS_$_GKLeaderboardScorePlayersRequest", "_OBJC_METACLASS_$_GKLeaderboardScoreRangeRequest",
	"_OBJC_METACLASS_$_GKLeaderboardScoreRequest", "_OBJC_METACLASS_$_GKLeaderboardSet", "_OBJC_METACLASS_$_GKLeaderboardSetInternal",
	"_OBJC_METACLASS_$_GKLeaderboardSummary", "_OBJC_METACLASS_$_GKLeaderboardSummaryInternal", "_OBJC_METACLASS_$_GKLimitedPresentationConfig",
	"_OBJC_METACLASS_$_GKLimitedPresentationContext", "_OBJC_METACLASS_$_GKLimitedPresentationManager", "_OBJC_METACLASS_$_GKLocalPlayerInternal",
	"_OBJC_METACLASS_$_GKLocalizedAchievementDescription", "_OBJC_METACLASS_$_GKMatch", "_OBJC_METACLASS_$_GKMatchBackgroundAssertionManager",
	"_OBJC_METACLASS_$_GKMatchEvent", "_OBJC_METACLASS_$_GKMatchEventQueue", "_OBJC_METACLASS_$_GKMatchPacket", "_OBJC_METACLASS_$_GKMatchRequestInternal",
	"_OBJC_METACLASS_$_GKMatchResponse", "_OBJC_METACLASS_$_GKMatchedPlayers", "_OBJC_METACLASS_$_GKMatchmaker",
	"_OBJC_METACLASS_$_GKMessageInboxEntryInternal", "_OBJC_METACLASS_$_GKMetricsReportingSessionDelegate",
	"_OBJC_METACLASS_$_GKMultiplayerActivityReporter", "_OBJC_METACLASS_$_GKMultiplayerDaemonProxyHelper", "_OBJC_METACLASS_$_GKMultiplayerGroupInternal",
	"_OBJC_METACLASS_$_GKMultiplayerServiceInterface", "_OBJC_METACLASS_$_GKMultiplayerServicePrivateInterface", "_OBJC_METACLASS_$_GKNearbyDevice",
	"_OBJC_METACLASS_$_GKObserverTrampoline", "_OBJC_METACLASS_$_GKOperationQueue", "_OBJC_METACLASS_$_GKPlayerActivityInternal",
	"_OBJC_METACLASS_$_GKPlayerActivityItemInternal", "_OBJC_METACLASS_$_GKPlayerActivityRelationshipAchievement",
	"_OBJC_METACLASS_$_GKPlayerActivityRelationshipBase", "_OBJC_METACLASS_$_GKPlayerActivityRelationshipGame",
	"_OBJC_METACLASS_$_GKPlayerActivityRelationshipIcon", "_OBJC_METACLASS_$_GKPlayerActivityRelationshipLeaderboard",
	"_OBJC_METACLASS_$_GKPlayerActivityRelationshipLeaderboardScore", "_OBJC_METACLASS_$_GKPlayerActivityRelationshipPlayer",
	"_OBJC_METACLASS_$_GKPlayerActivityRelationships", "_OBJC_METACLASS_$_GKPlayerActivitySectionInternal",
	"_OBJC_METACLASS_$_GKPlayerActivitySpecialItemInternal", "_OBJC_METACLASS_$_GKPlayerCredential", "_OBJC_METACLASS_$_GKPlayerCredentialController",
	"_OBJC_METACLASS_$_GKPlayerEmailInternal", "_OBJC_METACLASS_$_GKPlayerInternal", "_OBJC_METACLASS_$_GKPlayerInternalOnboarding",
	"_OBJC_METACLASS_$_GKPreferences", "_OBJC_METACLASS_$_GKPrivacyContentVersion", "_OBJC_METACLASS_$_GKProfileServiceInterface",
	"_OBJC_METACLASS_$_GKProfileServicePrivateInterface", "_OBJC_METACLASS_$_GKReachability", "_OBJC_METACLASS_$_GKRecentMatchInternal",
	"_OBJC_METACLASS_$_GKRecoveryAttempter", "_OBJC_METACLASS_$_GKRecurrenceRule", "_OBJC_METACLASS_$_GKReporter", "_OBJC_METACLASS_$_GKRequestIdentifier",
	"_OBJC_METACLASS_$_GKSaveAccountResult", "_OBJC_METACLASS_$_GKSavedGame", "_OBJC_METACLASS_$_GKSavedGameDocument",
	"_OBJC_METACLASS_$_GKSavedGameManager", "_OBJC_METACLASS_$_GKScopedIDs", "_OBJC_METACLASS_$_GKScopedIdManager", "_OBJC_METACLASS_$_GKScore",
	"_OBJC_METACLASS_$_GKScoreChallenge", "_OBJC_METACLASS_$_GKScoreChallengeInternal", "_OBJC_METACLASS_$_GKScoreInternal",
	"_OBJC_METACLASS_$_GKScoreParser", "_OBJC_METACLASS_$_GKServiceInterface", "_OBJC_METACLASS_$_GKServiceProxy", "_OBJC_METACLASS_$_GKSession",
	"_OBJC_METACLASS_$_GKSignInOriginManager", "_OBJC_METACLASS_$_GKSignInVisibilityConfig", "_OBJC_METACLASS_$_GKSignInVisibilityManager",
	"_OBJC_METACLASS_$_GKSpecialPlayerInternal", "_OBJC_METACLASS_$_GKSupportedTransport", "_OBJC_METACLASS_$_GKTTRLogRequestInfo",
	"_OBJC_METACLASS_$_GKTTRMultiplayerParticipant", "_OBJC_METACLASS_$_GKTextModerator", "_OBJC_METACLASS_$_GKThreadsafeDictionary",
	"_OBJC_METACLASS_$_GKTransportContext", "_OBJC_METACLASS_$_GKTransportMonitor", "_OBJC_METACLASS_$_GKTransportMonitorPlayerStat",
	"_OBJC_METACLASS_$_GKTransportMonitorStat", "_OBJC_METACLASS_$_GKTransportParticipant", "_OBJC_METACLASS_$_GKTurnBasedEventHandler",
	"_OBJC_METACLASS_$_GKTurnBasedExchange", "_OBJC_METACLASS_$_GKTurnBasedExchangeInternal", "_OBJC_METACLASS_$_GKTurnBasedExchangeReply",
	"_OBJC_METACLASS_$_GKTurnBasedExchangeReplyInternal", "_OBJC_METACLASS_$_GKTurnBasedMatchInternal", "_OBJC_METACLASS_$_GKTurnBasedParticipantInternal",
	"_OBJC_METACLASS_$_GKTurnBasedServiceInterface", "_OBJC_METACLASS_$_GKTurnBasedServicePrivateInterface",
	"_OBJC_METACLASS_$_GKUnauthenticatedPlayerInternal", "_OBJC_METACLASS_$_GKUnknownPlayerInternal", "_OBJC_METACLASS_$_GKUpdateGroup",
	"_OBJC_METACLASS_$_GKUpdateGroupNotifier", "_OBJC_METACLASS_$_GKUpdateInviteInfo", "_OBJC_METACLASS_$_GKUtilityServiceInterface",
	"_OBJC_METACLASS_$_GKUtilityServicePrivateInterface", "_OBJC_METACLASS_$_GKUtils", "_OBJC_METACLASS_$_GKViceroyBluetoothSupport",
	"_OBJC_METACLASS_$_GKViceroyLeaderElector", "_OBJC_METACLASS_$_GKViceroyNATConfiguration", "_OBJC_METACLASS_$_GKViceroyNATObserverFactory",
	"_OBJC_METACLASS_$_GKViceroyNATTypeHelper", "_OBJC_METACLASS_$_GKViceroyNearbyDiscovery", "_OBJC_METACLASS_$_GKViceroyRelay",
	"_OBJC_METACLASS_$_GKViceroySession", "_OBJC_METACLASS_$_GKViceroyTransport", "_OBJC_METACLASS_$_GKViceroyVoiceChat",
	"_OBJC_METACLASS_$_GKViceroyVoiceChatServiceFactory", "_OBJC_METACLASS_$_GKVoiceChat", "_OBJC_METACLASS_$_GKVoiceChatService",
	"_OBJC_METACLASS_$_NoopGKViceroyNATObserver", "_OBJC_METACLASS_$_NoopGKVoiceChatService", "_OBJC_METACLASS_$__GKIncompletePlayer",
	"_OBJC_METACLASS_$__GKStateMachine", "_OBJC_METACLASS_$__GKURLRequestDictionaryKey",
	"_OBJC_METACLASS_$__TtC20GameCenterFoundation19GCFLocalizedStrings", "_OBJC_METACLASS_$__TtC20GameCenterFoundation22ExponentialBackoffTask",
	"_OBJC_METACLASS_$__TtC20GameCenterFoundation22GKGroupActivityManager", "_OBJC_METACLASS_$__TtC20GameCenterFoundation23GCFLocalizedStringsDict",
	"_OBJC_METACLASS_$__TtC20GameCenterFoundation23GKDaemonProxySignposter", "__GKIsRemoteUI", "__gkBeautifyVariableName", "__gkMarkFileAsPurgeable",
	"__gkTabStringForTabLevel", "__gkUnicodifyDescription", "__hash", "_gkEnsureDirectory", "_gk_dispatch_as_group", "_gk_dispatch_debounce",
	"_gk_dispatch_group_do", "_headerChecksum", "_kGKArgumentIndexesCopied", "_os_log_GKAccount", "_os_log_GKAccountError", "_os_log_GKActivityFeed",
	"_os_log_GKCache", "_os_log_GKCollectionView", "_os_log_GKContacts", "_os_log_GKDaemon", "_os_log_GKDeveloper", "_os_log_GKDispatch",
	"_os_log_GKError", "_os_log_GKFastSync", "_os_log_GKFriending", "_os_log_GKGeneral", "_os_log_GKHTTP", "_os_log_GKHosted", "_os_log_GKLRUCache",
	"_os_log_GKLibrary", "_os_log_GKMatch", "_os_log_GKOnboarding", "_os_log_GKPerf", "_os_log_GKReactions", "_os_log_GKTrace", "_packetTypeFromMode",
	"_sOSLogCategories",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"GCUITester", "com.iosframeworksqa.GCUITester"}, {"GKAMSGameLayerDashboardAchievements", "achievementsLanding"},
	{"GKAMSGameLayerDashboardArcade", "arcadeLanding"}, {"GKAMSGameLayerDashboardChallenges", "challengesLanding"},
	{"GKAMSGameLayerDashboardLeaderboardChicletTapped", "leaderboardLanding"}, {"GKAMSGameLayerDashboardLeaderboardScores", "scoreDetail"},
	{"GKAMSGameLayerDashboardLocalPlayerProfile", "profileLanding"}, {"GKAMSGameLayerDashboardLocalPlayerProfileContext", "Profile"},
	{"GKAMSGameLayerDashboardMainScreen", "dashLanding"}, {"GKAMSGameLayerDashboardMainScreenContext", "Dashboard"},
	{"GKAcceptGameInviteNotification", "GKInviteeAcceptedGameInvite"}, {"GKAcceptedGameInviteFromThisFriend", "acceptedGameInvitation"},
	{"GKAcceptedGameInviteFromThisFriendKey", "accepted-game-invitation"}, {"GKAcceptedGameInviteNotification", "GKAcceptedGameInvite"},
	{"GKAcceptedTurnBasedGameEventNotification", "GKAcceptedTurnBasedGameEvent"}, {"GKAccountHasPrivacySettingsKey", "has-privacy-settings"},
	{"GKAccountIsDefaultNicknameKey", "is-default-nickname"}, {"GKAccountPrivacyNoticeVersionKey", "privacy-notice-version"},
	{"GKAccountPropertyContactsLastUpdated", "GKContactsLastUpdated"}, {"GKAccountsDaemonIdentifier", "com.apple.accountsd"},
	{"GKAccountsOfTypeGameCenter", "com.apple.account.GameCenter"}, {"GKAchievementsThrottleThreshold", "gk-achievements-throttle-threshold"},
	{"GKActivityFeedMarkdownURLFormulationPathComponentAchievement", "achievement"},
	{"GKActivityFeedMarkdownURLFormulationPathComponentDashboard", "dashboard"}, {"GKActivityFeedMarkdownURLFormulationPathComponentGame", "game"},
	{"GKActivityFeedMarkdownURLFormulationPathComponentGameAvatar", "gameAvatar"},
	{"GKActivityFeedMarkdownURLFormulationPathComponentLeaderboard", "leaderboard"}, {"GKActivityFeedMarkdownURLFormulationPathComponentPlayer", "player"},
	{"GKActivityFeedMarkdownURLFormulationPathComponentPlayerAvatar", "playerAvatar"},
	{"GKActivityFeedMarkdownURLFormulationQueryActivityId", "activityId"}, {"GKActivityFeedMarkdownURLFormulationQueryActivityType", "activityType"},
	{"GKActivityFeedMarkdownURLFormulationQueryAdamId", "adamId"}, {"GKActivityFeedMarkdownURLFormulationQueryBundleId", "bundleId"},
	{"GKActivityFeedMarkdownURLFormulationQueryIds", "ids"}, {"GKActivityFeedMarkdownURLFormulationQueryName", "name"},
	{"GKActivityFeedMarkdownURLFormulationQueryPlayerId", "playerId"}, {"GKActivityFeedMarkdownURLFormulationQueryWidgetFamily", "widgetFamily"},
	{"GKActivityLayoutTypeMilestone", "MILESTONE"}, {"GKActivityLayoutTypeNormal", "NORMAL"}, {"GKActivityLeaderboardTypeFriends", "FRIENDS"},
	{"GKActivityLeaderboardTypeGlobal", "GLOBAL"}, {"GKActivityMetricsTypeAchievement", "achievement"}, {"GKActivityMetricsTypeFriend", "newFriend"},
	{"GKActivityMetricsTypeGameWithPlayers", "multiFriendStartedPlaying"}, {"GKActivityMetricsTypePlayerWithGame", "friendStartedPlaying"},
	{"GKActivityMetricsTypeScore", "leaderboard"}, {"GKActivityMetricsTypeScores", "leaderboard"},
	{"GKActivitySharingRepromptLimit", "gk-activity-sharing-reprompt-limit"},
	{"GKActivitySharingRepromptMinDaysBetween", "gk-activity-sharing-reprompt-min-days-between"}, {"GKActivityTypeAchievement", "ACHIEVEMENT"},
	{"GKActivityTypeFriend", "FRIEND"}, {"GKActivityTypeGameWithPlayers", "GAME_WITH_PLAYERS"}, {"GKActivityTypePlayerWithGame", "PLAYER_WITH_GAME"},
	{"GKActivityTypeScore", "SCORE"}, {"GKActivityTypeScores", "SCORES"}, {"GKAddFriendFromFriendList", "GKAddFriendFromFriendList"},
	{"GKAddFriendFromLeaderboard", "GKAddFriendFromLeaderboard"}, {"GKAddFriendFromSettings", "GKAddFriendFromSettings"}, {"GKAliasKey", "alias"},
	{"GKAnonymousGuestPlayerIDSeparator", "_"}, {"GKAnonymousPlayerID", "AnonymousID"}, {"GKAppDataKey", "a"}, {"GKAppLaunchTime", "GKAppLaunchTime"},
	{"GKAppLevelSignInBannerLimit", "gk-app-level-sign-in-banner-limit"}, {"GKAppLevelSignInSheetLimit", "gk-app-level-sign-in-sheet-limit"},
	{"GKAppStoreBinaryIdentifier", "App Store"}, {"GKAppStoreDaemonIdentifier", "com.apple.appstored"},
	{"GKAppStoreGameUISample", "com.apple.GameUISample"}, {"GKAppStoreIdentifier", "com.apple.AppStore"},
	{"GKAppStoreKitIdentifier", "com.apple.AppStoreKit"}, {"GKAppStoreProductPageExtensionIdentifier", "com.apple.AppStore.ProductPageExtension"},
	{"GKAppStoreSuscribePageExtensionIdentifier", "com.apple.AppStore.SubscribePageExtension"},
	{"GKAppStoreWidgetIdentifier", "com.apple.AppStore.Widgets"}, {"GKAppleAccountSetupTool", "com.apple.internal.appleAccountSetupTool"},
	{"GKAppleIDKey", "apple-id"}, {"GKAppleIDSettings", "com.apple.systempreferences.AppleIDSettings"},
	{"GKAppleIDSetupDaemon", "com.apple.appleidsetupd"}, {"GKApplicationStateDisplayIDKey", "GKApplicationStateDisplayIDKey"},
	{"GKApplicationStateKey", "GKApplicationStateKey"}, {"GKApplicationStatePIDKey", "GKApplicationStatePIDKey"},
	{"GKApplicationsChangeNotificationName", "com.apple.LaunchServices.ApplicationsChanged"}, {"GKArcadeIdentifier", "com.apple.Arcade"},
	{"GKArcadeProductFamilyId", "arcade-iap-family-id"}, {"GKArcadeTopShelfExtensionIdentifier", "com.apple.Arcade.ArcadeTopShelfExtension"},
	{"GKArcadeWidgetIdentifier", "com.apple.Arcade.Widgets"}, {"GKAuthenticateAlertKey", "alert"}, {"GKAuthenticateAlertMessageKey", "message"},
	{"GKAuthenticateAlertTitleKey", "title"}, {"GKAuthenticateExtensionIdentifier", "com.apple.GameCenterUI.GameCenterAuthenticateExtension"},
	{"GKAuthenticateResponseTime", "GKAuthenticateResponseTime"}, {"GKAuthorizeAccountURLKey", "gk-account-authorize-v2"},
	{"GKAutoMatchPlayerID", "AutoMatchID"}, {"GKAutomatchedTogether", "automatchedTogether"}, {"GKAutomatchedTogetherKey", "automatched-together"},
	{"GKAvatarCacheSubdirectoryPrefix", "avatars__"}, {"GKAvatarTypeKey", "avatar-type"}, {"GKBagKey", "GKBagKey"},
	{"GKBagKeyChallengeApprovedGames", "gk-challenge-allow-games"}, {"GKBagKeyGamesFriendsPlayed", "gk-get-games-friends-played"},
	{"GKBagKeyGetAchievement", "gk-get-achievement"}, {"GKBagKeyGetAllowFriendListAccessForAllGames", "gk-get-allow-friend-list-access-for-all-games"},
	{"GKBagKeyGetFindFriendsMetadata", "gk-find-friends-meta"}, {"GKBagKeyGetFriendIDs", "gk-get-friend-player-ids"},
	{"GKBagKeyGetFriendInvitationMailbox", "gk-get-friend-invitation-mailbox"}, {"GKBagKeyGetGamesPlayed", "gk-get-games-played-descriptor"},
	{"GKBagKeyGetLeaderboard", "gk-get-leaderboard"}, {"GKBagKeyGetPerGameFriendPlayerIDs", "gk-get-per-game-friend-player-ids"},
	{"GKBagKeyGetPerGameSettings", "gk-get-per-game-settings"}, {"GKBagKeySetPerGameSettings", "gk-set-per-game-settings"},
	{"GKBagKeyWidgetDrawerActivityLivePreview", "gk-widget-drawer-activity-live-preview-pct"},
	{"GKBagKeyWidgetDrawerActivityTTL", "gk-widget-drawer-activity-ttl-secs"}, {"GKBlacklistedContactIdKey", "GKBlacklistedContactIdKey"},
	{"GKBlacklistedGroupIdKey", "GKBlacklistedGroupIdKey"}, {"GKBundleIDKey", "x-gk-bundle-id"}, {"GKBundleShortVersionKey", "x-gk-short-bundle-version"},
	{"GKBundleVersionKey", "x-gk-bundle-version"}, {"GKCacheInvialidationKey", "ci"}, {"GKCacheInvialidationStoreBagKey", "bk"},
	{"GKCancelledGameInviteNotification", "GKInviterCancelledGameInvite"},
	{"GKChallengeIssueExtensionIdentifier", "com.apple.GameCenterUI.GameCenterChallengeIssueExtension"},
	{"GKChangePasswordURLKey", "gk-change-password-page-v2"}, {"GKClientDataKey", "x"}, {"GKConnectingDevicesTime", "GKConnectingDevicesTime"},
	{"GKContactViewViewServiceIdentifier", "com.apple.ContactsUI.ContactViewViewService"}, {"GKContactsAssociationIDKey", "contact-association-id"},
	{"GKContactsIntegrationConsentAllowed", "allowed"}, {"GKContactsIntegrationConsentDenied", "denied"},
	{"GKContactsIntegrationConsentKey", "allow-contact-lookup"}, {"GKContactsIntegrationConsentUndetermined", "undetermined"},
	{"GKContactsIntegrationErrorDomain", "GKContactsIntegrationErrorDomain"}, {"GKContactsUIIdentifier", "com.apple.ContactsUI"},
	{"GKContactsUITesterIdentifier", "com.iosframeworksqa.GKContactsUITester"},
	{"GKContactsViewServiceIdentifier", "com.apple.ContactsUI.ContactsViewService"}, {"GKContextChallenge", "challenges"},
	{"GKContextFriendsGames", "friends-games"}, {"GKContextInvite", "invite"}, {"GKContextLocalGames", "player-games"}, {"GKContextTopGames", "top-games"},
	{"GKCopresenceCoreIdentifier", "com.apple.CopresenceCore"}, {"GKCurrentEnvironmentKey", "GKActiveEnvironmentKeyV2"},
	{"GKDTServiceHubIdentifier", "com.apple.DTServiceHub"}, {"GKDaemonIdentifier", "com.apple.gamed"},
	{"GKDashboardAchievementDetail", "AchievementDetail"}, {"GKDashboardAchievementList", "AchievementList"},
	{"GKDashboardChallengeChicletNeedsUpdate", "GKDashboardChallengeChicletNeedsUpdate"}, {"GKDashboardChallengeDetail", "ChallengeDetail"},
	{"GKDashboardChallengeList", "ChallengeList"}, {"GKDashboardFriendScoreDetail", "FriendScoreDetail"},
	{"GKDashboardFriendsOnScoreList", "FriendsOnScoreList"}, {"GKDashboardLeaderboardList", "LeaderboardList"},
	{"GKDashboardMeScoreDetail", "MeScoreDetail"}, {"GKDashboardNeedsToDismiss", "GKDashboardNeedsToDismiss"},
	{"GKDashboardOthersScoreDetail", "OthersScoreDetail"}, {"GKDashboardRankOnFriendScoreDetail", "RankOnFriendScoreDetail"},
	{"GKDashboardRankOnMeScoreDetail", "RankOnMeScoreDetail"}, {"GKDashboardRankOnOthersScoreDetail", "RankOnOthersScoreDetail"},
	{"GKDashboardRankOnShareFriendScore", "RankOnShareFriendScore"}, {"GKDashboardRankOnShareMeScore", "RankOnShareMeScore"},
	{"GKDashboardScoreList", "ScoreList"}, {"GKDashboardShareAchievement", "ShareAchievement"}, {"GKDashboardShareFriendScore", "ShareFriendScore"},
	{"GKDashboardShareMeScore", "ShareMeScore"}, {"GKDeclineGameInviteNotification", "GKInviteeDeclinedGameInvite"}, {"GKDeclineReasonKey", "y"},
	{"GKDeclinedCannotConnect", "GKDeclinedCannotConnect"}, {"GKDeclinedDoNotDisturb", "GKDeclinedDoNotDisturb"},
	{"GKDeclinedIncompatibleGame", "GKDeclinedIncompatible"}, {"GKDeclinedIncompatibleTransport", "GKDeclinedIncompatibleTransport"},
	{"GKDeclinedNoAnswer", "GKDeclinedNoAnswer"}, {"GKDeclinedUnknown", "GKDeclinedUnknown"}, {"GKDeclinedUser", "GKDeclinedUser"},
	{"GKDefaultAliasKey", "default-alias"}, {"GKDefaultContainer", "GameKitDefaultContainerID"}, {"GKDefaultIForgotURL", "https://iforgot.apple.com"},
	{"GKDeniedPlayerIdKey", "GKDeniedPlayerIdKey"}, {"GKDiagnosticExtensionIdentifier", "com.apple.GameCenterDiagnosticExtension"},
	{"GKEditAccountURLKey", "gk-account-edit-page-v2"}, {"GKEmailAddressesKey", "email-addresses"}, {"GKEmailKey", "email-address"},
	{"GKEnvironmentKey", "env"}, {"GKErrorInvalidRecipient", "GKErrorInvalidRecipient"}, {"GKErrorMessageKey", "message"},
	{"GKErrorUnderlyingErrors", "GKErrorUnderlyingErrors"}, {"GKExchangeDataMaximumSize", "gk-tb-max-exch-data-size-bytes"},
	{"GKExchangeMaxPerPlayer", "gk-tb-max-exch-per-player"}, {"GKFindGamesKey", "gk-find-games-mac-v3"}, {"GKFindableKey", "findable"},
	{"GKFriendBiDirectionalKey", "bi-directional"}, {"GKFriendInviteViewedByReceiver", "GKFriendInviteViewedByReceiver"},
	{"GKFriendLevelKey", "friend-level"}, {"GKFriendPlayedNearby", "playedNearby"}, {"GKFriendPlayedNearbyKey", "played-nearby"},
	{"GKFriendPlayedWith", "playedWith"}, {"GKFriendPlayedWithKey", "played-with"}, {"GKFriendRequestAccepted", "GKFriendRequestAccepted"},
	{"GKFriendRequestCancelSending", "GKFriendRequestCancelSending"}, {"GKFriendRequestCancelled", "GKFriendRequestCancelled"},
	{"GKFriendRequestCannotSendError", "GKFriendRequestCannotSendError"}, {"GKFriendRequestCreated", "GKFriendRequestCreated"},
	{"GKFriendRequestExpiredError", "GKFriendRequestExpiredError"},
	{"GKFriendRequestExtensionIdentifier", "com.apple.GameCenterUI.GameCenterFriendRequestExtension"},
	{"GKFriendRequestFailSending", "GKFriendRequestFailSending"}, {"GKFriendRequestGroupRecipientError", "GKFriendRequestGroupRecipientError"},
	{"GKFriendRequestOpenSettings", "GKFriendRequestOpenSettings"}, {"GKFriendRequestPurpleBuddyAccount", "pb"}, {"GKFriendRequestPushAcceptorID", "ai"},
	{"GKFriendRequestPushCount", "rc"}, {"GKFriendRequestPushHandle", "h"}, {"GKFriendRequestPushMessage", "om"},
	{"GKFriendRequestPushOriginatorEmail", "oe"}, {"GKFriendRequestPushOriginatorID", "oi"}, {"GKFriendRequestPushRecipient", "r"},
	{"GKFriendRequestPushRecipientKind", "rk"}, {"GKFriendRequestPushRequestID", "r"},
	{"GKFriendRequestRecipientNameKey", "GKFriendRequestRecipientNameKey"}, {"GKFriendRequestRecipientNameKindKey", "GKFriendRequestRecipientNameKindKey"},
	{"GKFriendRequestRestrictedError", "GKFriendRequestRestrictedError"}, {"GKFriendRequestSent", "GKFriendRequestSent"},
	{"GKFriendRequestTimestamp", "ts"}, {"GKFriendRequestURL", "url"}, {"GKFriendRequestURLContactID", "cid"}, {"GKFriendRequestURLFriendCode", "fc"},
	{"GKFriendRequestURLRequestState", "rqs"}, {"GKFriendRequestURLSenderAlias", "pn"}, {"GKFriendRequestURLSenderHandle", "sh"},
	{"GKFriendRequestURLSenderPlayerID", "pid"}, {"GKFriendRequestURLVersionNumber", "vn"}, {"GKFriendRequestURLZippedData", "zd"},
	{"GKFriendRequestsBannerPercentAllowed", "gk-friend-requests-banner-percent-allowed"}, {"GKFriendSupportPageURL", "gk-friends-fallback"},
	{"GKFriendTypeAll", "all"}, {"GKFriendTypeBiDirectional", "biDirectional"}, {"GKFriendingViaPushEnabled", "gk-friending-via-push-enabled"},
	{"GKFullscreenSignInSheetCooldown", "gk-fullscreen-signin-cooldown-seconds"}, {"GKFullscreenSignInSheetEnabled", "gk-fullscreen-signin-enabled"},
	{"GKFullscreenSignInSheetInitialLimit", "gk-fullscreen-signin-initial-limit"}, {"GKFullscreenSignInSheetLimit", "gk-fullscreen-signin-limit"},
	{"GKFullscreenSignInSheetMinTimeBetween", "gk-fullscreen-signin-min-time-between-seconds"}, {"GKGKTester2Identifier", "com.apple.gamekit.GKTester2"},
	{"GKGKTester2OldIdentifier", "com.iosframeworksqa.GKTester2"}, {"GKGameActivityDeliveredNotificationName", "GKGameActivityDelivered"},
	{"GKGameCenterBundleVersion", "3.0"}, {"GKGameCenterDarwinTestIdentifier", "darwinTest"},
	{"GKGameCenterDashboardIdentifier", "com.apple.GameCenterUI.GameCenterDashboardExtension"},
	{"GKGameCenterHUDActivityProcessIdentifier", "com.apple.RealityHUD"},
	{"GKGameCenterHostingContainerIdentifier", "com.apple.GameCenterUI.GameCenterHostingContainer"}, {"GKGameCenterIdentifier", "com.apple.gamecenter"},
	{"GKGameCenterMessageExtensionIdentifier", "com.apple.gamecenter.GameCenterUIService.GameCenterMessageExtension"},
	{"GKGameCenterOverlayProcessIdentifier", "com.apple.GameCenterOverlay"}, {"GKGameCenterRemoteAlertIdentifier", "com.apple.GameCenterRemoteAlert"},
	{"GKGameCenterRemoteAlertViewControllerClassName", "GKRemoteAlertViewController"},
	{"GKGameCenterTodayWidgetIdentifier", "com.apple.gamecenter.TodayWidget"}, {"GKGameCenterToolIdentifier", "com.apple.gamecenterctl"},
	{"GKGameCenterUIServiceIdentifier", "com.apple.gamecenter.GameCenterUIService"},
	{"GKGameControllerDaemonIdentifier", "com.apple.GameController.gamecontrollerd"}, {"GKGameDescriptorKey", "game-descriptor"},
	{"GKGameGenreID", "6014"}, {"GKGameInstalledGamesDidChangeNotification", "GKGameInstalledGamesDidChangeNotification"},
	{"GKGameKitTesterIdentifier", "com.iosframeworksqa.GameKitTester"}, {"GKGameLayerDashboardAchievements", "Achievements"},
	{"GKGameLayerDashboardAchievementsDeepLink", "DeepLinkToAchievements"}, {"GKGameLayerDashboardAggrigateChicletTap", "AggrigateDashboardChicletTap"},
	{"GKGameLayerDashboardArcade", "Arcade"}, {"GKGameLayerDashboardChallenges", "Challenges"},
	{"GKGameLayerDashboardChallengesDeepLink", "DeepLinkToChallenges"}, {"GKGameLayerDashboardLeaderboardChicletTapped", "LeaderboardChicletTapped"},
	{"GKGameLayerDashboardLeaderboardScores", "LeaderboardScores"}, {"GKGameLayerDashboardLeaderboardSets", "LeaderboardSets"},
	{"GKGameLayerDashboardLeaderboards", "Leaderboards"}, {"GKGameLayerDashboardLeaderboardsDeepLink", "DeepLinkToLeaderboards"},
	{"GKGameLayerDashboardLocalPlayerProfile", "LocalPlayerProfile"}, {"GKGameLayerDashboardMainScreen", "MainDashboardScreen"},
	{"GKGameLayerDashboardOccurrenceChangedToCurrent", "OccurrenceChangedToCurrent"},
	{"GKGameLayerDashboardOccurrenceChangedToPrevious", "OccurrenceChangedToPrevious"},
	{"GKGameLayerDashboardPlayerScopeChangedToFriends", "PlayerScopeChangedToFriends"},
	{"GKGameLayerDashboardPlayerScopeChangedToGlobal", "PlayerScopeChangedToGlobal"},
	{"GKGameLayerDashboardPlayerScopeChangedToRecents", "PlayerScopeChangedToRecents"}, {"GKGameLayerDashboardProfileDeepLink", "DeepLinkToProfile"},
	{"GKGameLayerDashboardScoresDeepLink", "DeepLinkToLeaderboardScores"},
	{"GKGameLayerDashboardScoresViewPlayerChallenged", "ScoresViewPlayerChallenged"},
	{"GKGameLayerDashboardScoresViewPlayerProfileViewed", "ScoresViewPlayerProfileViewed"},
	{"GKGameLayerDashboardScoresViewScoreShared", "ScoresViewScoreShared"}, {"GKGameLayerDashboardScoresViewScrolledToTop", "ScoresViewScrolledToTop"},
	{"GKGameLayerDashboardTimeScopeChangedToAllTime", "TimeScopeChangedToAllTime"},
	{"GKGameLayerDashboardTimeScopeChangedToToday", "TimeScopeChangedToToday"}, {"GKGameLayerDashboardTimeScopeChangedToWeek", "TimeScopeChangedToWeek"},
	{"GKGameLayerDashboardTimeSpentOnAchievementsScreen", "TimeSpentOnAchievementsScreen"},
	{"GKGameLayerDashboardTimeSpentOnArcadeScreen", "TimeSpentOnArcadeScreen"},
	{"GKGameLayerDashboardTimeSpentOnChallengesScreen", "TimeSpentOnChallengesScreen"},
	{"GKGameLayerDashboardTimeSpentOnLeaderboardsScreen", "TimeSpentOnLeaderboardsScreen"},
	{"GKGameLayerDashboardTimeSpentOnMainScreen", "TimeSpentOnMainScreen"},
	{"GKGameLayerDashboardTimeSpentOnPlayerProfileScreen", "TimeSpentOnPlayerProfileScreen"}, {"GKGameMetadataKey", "gameMetadata"},
	{"GKGameOverlayUIIdentifier", "com.apple.GameOverlayUI"}, {"GKGameOverlayViewServiceIdentifier", "com.apple.GameOverlayViewService"},
	{"GKGamePlayerIDKey", "game-scoped-player-id"}, {"GKGameSessionErrorDomain", "GKGameSessionErrorDomain"},
	{"GKGameTrampolineIdentifier", "com.apple.GameTrampoline"}, {"GKGamesAppChallengesExtensionIdentifier", "com.apple.games.ChallengesMessageExtension"},
	{"GKGamesAppIdentifier", "com.apple.games"}, {"GKGamesCLIIdentifier", "com.apple.games-cli"},
	{"GKGetGamesPlayedDescriptorsWithinSecondsKey", "gk-get-games-played-descriptors-within-secs"},
	{"GKGetGamesPlayedMetadataWithinSecondsKey", "gk-get-games-played-metadata-within-secs"}, {"GKGlobalFriendListAccessAllowed", "allowed"},
	{"GKGlobalFriendListAccessDenied", "denied"}, {"GKGlobalFriendListAccessKey", "allow-friends-api"},
	{"GKGlobalFriendListAccessUndetermined", "undetermined"}, {"GKGroupActivityData", "GKGroupActivityData"},
	{"GKGroupActivityEligibilityChanges", "GKGroupActivityEligibilityChanges"},
	{"GKGroupActivityPlayerToInviteNotification", "GKGroupActivityPlayerToInviteNotification"}, {"GKHTTPShouldUsePipelining", "GKHTTPShouldUsePipelining"},
	{"GKHideFriendRecommendationSendContactsButtonKey", "gk-disable-send-contacts"}, {"GKIDSLookupPushSenderCloudID", "SenderiCloudID"},
	{"GKIForgotURLKey", "ds-iforgot-url"}, {"GKIMDPersistenceIdentifier", "com.apple.imdpersistence.IMDPersistenceAgent"},
	{"GKImportFriendsKey", "gk-profile-friend-finder"}, {"GKInfoPlistKeyFriendsAPIUsageDescription", "NSGKFriendListUsageDescription"},
	{"GKInitiatedGameInviteToThisFriend", "initiatedGameInvitation"}, {"GKInitiatedGameInviteToThisFriendKey", "initiated-game-invitation"},
	{"GKInternalErrorDomain", "GKInternalErrorDomain"}, {"GKInternalTurnBasedGameEventNotification", "GKInternalTurnBasedGameEvent"},
	{"GKInternetAccountsIdentifier", "com.apple.preferences.internetaccounts.remoteservice"}, {"GKInvitableKey", "is-player-invitable"},
	{"GKInviteAccepted", "GKInviteAccepted"}, {"GKInviteAdamIDKey", "a"}, {"GKInviteArchivedParticipantInfoKey", "ap"},
	{"GKInviteCDXTicketIDKey", "cdx-ticket"}, {"GKInviteCompatibleShortVersionsKey", "C"}, {"GKInviteCompatibleVersionsKey", "c"},
	{"GKInviteFlowAirDropPlayer", "SelectAirDropPlayer"}, {"GKInviteFlowCancelAutomatching", "CancelAutomatching"},
	{"GKInviteFlowComposeCancel", "ComposeCancel"}, {"GKInviteFlowConnectingCancel", "ConnectingCancel"},
	{"GKInviteFlowContactsPlayer", "SelectContactPlayer"}, {"GKInviteFlowDetailAdd", "DetailAdd"}, {"GKInviteFlowDetailCancel", "DetailCancel"},
	{"GKInviteFlowDetailSelection", "DetailSelection"}, {"GKInviteFlowFastStartCouldNotBeUsed", "FastStartCouldNotBeUsed"},
	{"GKInviteFlowFastStartUsed", "FastStartUsed"}, {"GKInviteFlowFriendPlayer", "SelectFriendPlayer"},
	{"GKInviteFlowGameSupportsFastStart", "GameSupportsFastStart"}, {"GKInviteFlowInitialCancel", "InitialCancel"},
	{"GKInviteFlowInviteFriends", "InviteFriends"}, {"GKInviteFlowLaunchPickerToInviteAdditionalPlayers", "LaunchPickerToInviteAdditionalPlayers"},
	{"GKInviteFlowMessageBasedInvites", "MessageBasedInvites"}, {"GKInviteFlowNearByPlayer", "SelectNearByPlayer"}, {"GKInviteFlowPlayNow", "PlayNow"},
	{"GKInviteFlowPushedBasedInvites", "PushedBasedInvites"}, {"GKInviteFlowRTGameFailed", "RTGameFailed"},
	{"GKInviteFlowRTInviteeConnectionTime", "RTInviteeConnectionTime"}, {"GKInviteFlowRTNoOfInvitees", "RTNoOfInvitees"},
	{"GKInviteFlowRemoveInvitedPlayer", "RemoveInvitedPlayer"}, {"GKInviteFlowSendMessage", "SendMessage"}, {"GKInviteFlowStart", "Start"},
	{"GKInviteFlowTypedInContacts", "TypedInContact"}, {"GKInviteGameIDKey", "i"}, {"GKInviteGameParticipantsKey", "gp"}, {"GKInviteGameVersionKey", "v"},
	{"GKInviteIDKey", "invite-id"}, {"GKInviteIsFromMessageKey", "is-messages-invite"}, {"GKInviteIsFromNearbyKey", "nm"},
	{"GKInviteIsReinvite", "isReinvite"}, {"GKInviteLobbyParticipantsKey", "lp"}, {"GKInviteMessageAbsoluteDataURLPrefix", ""},
	{"GKInviteMessageKey", "message"}, {"GKInviteOriginatorPlayerKey", "originatorPlayer"}, {"GKInvitePeerBlobKey", "B"}, {"GKInvitePeerNATIPKey", "A"},
	{"GKInvitePeerNATTypeKey", "N"}, {"GKInvitePeerPseudonym", "pps"}, {"GKInviteProtocolName", "I"}, {"GKInviteSelfTicketIDKey", "self-ticket"},
	{"GKInviteSessionIDKey", "sid"}, {"GKInviteeUILaunchTime", "GKInviteeUILaunchTime"}, {"GKIsArcadeSubscriberKey", "is-arcade-subscriber"},
	{"GKIsChallengeable", "is-challengeable"}, {"GKIsFriendKey", "is-friend"}, {"GKLastPlayedBundleIDKey", "bundle-id"},
	{"GKLastPlayedBundleVersionKey", "bundle-version"}, {"GKLastPlayedGameIDKey", "last-played-adam-id"}, {"GKLastPlayedTimeKey", "last-played-timestamp"},
	{"GKLastProtocolVersionUsedKey", "GKLastProtocolVersionUsedKeyV2"}, {"GKLastSeenTimestamp", "last-seen-timestamp"},
	{"GKLeaderboardTimeScopeKey", "GKLeaderboardTimeScopeKey"}, {"GKLoginAppInit", "appInit"}, {"GKLoginSignIn", "signIn"}, {"GKLoginSignOut", "signOut"},
	{"GKLookupKeyProfileGameCenterLink", "gamecenter-link"}, {"GKMacOSPreferencesExtensionIdentifier", "com.apple.Game-Center-Settings.extension"},
	{"GKMarkdownURLFormulationPathComponentASCLaunchTrampoline", "asctrampoline"}, {"GKMarkdownURLFormulationQueryLocalizedName", "name"},
	{"GKMarkdownURLFormulationQueryOpenInGamesUI", "openInGamesUI"}, {"GKMarkdownURLFormulationQueryTopic", "topic"},
	{"GKMarkdownURLFormulationQueryWidgetId", "widgetId"}, {"GKMarkdownURLFormulationQueryWidgetSize", "widgetSize"},
	{"GKMatchClientDataKey", "client-data"}, {"GKMatchPushTokenKey", "push-token"},
	{"GKMatchmakerExtensionIdentifier", "com.apple.GameCenterUI.GameCenterMatchmakerExtension"}, {"GKMatchmakerMatchID", "matchID"},
	{"GKMatchmakerMatchRID", "match-rid"}, {"GKMatchmakerProtocolName", "M"}, {"GKMatchmakerQRAllocationDelay", "gk-qr-allocation-delay-base-ms"},
	{"GKMaxGameStateSizeTurnBased", "gk-tb-max-game-state-size-bytes"}, {"GKMaxPlayersHosted", "gk-max-players-hosted"},
	{"GKMaxPlayersP2P", "gk-max-players-p2p"}, {"GKMaxPlayersTurnBased", "gk-max-players-turn-based"},
	{"GKMaxRecentPlayersCount", "gk-recent-match-count"}, {"GKMaxRecentPlayersTime", "gk-recent-match-time-limit-seconds"},
	{"GKMessageInviteInitiate", "GKMessageInviteInitiate"}, {"GKMessageInviteProcessingTime", "GKMessageInviteProcessingTime"},
	{"GKMessagesIndentifier", "com.apple.Messages"}, {"GKMetricsEventApp", "app"}, {"GKMetricsEventImpressions", "impressions"},
	{"GKMetricsEventMatchFailed", "failure"}, {"GKMetricsEventPage", "page"}, {"GKMetricsEventPageContext", "pageContext"},
	{"GKMetricsEventPageId", "pageId"}, {"GKMetricsEventPageType", "pageType"}, {"GKMetricsEventRefApp", "refApp"}, {"GKMetricsEventType", "eventType"},
	{"GKMetricsMAFLogEventLevelKey", "gk-metrics-maf-log-level"}, {"GKMetricsThrottlePercent", "gk-metrics-pct"},
	{"GKMetricsValuesChangedNotification", "GKMetricsValuesChangedNotification"}, {"GKMobileAddressBookIdentifier", "com.apple.MobileAddressBook"},
	{"GKMobilePhoneIdentifier", "com.apple.mobilephone"}, {"GKMobileSMSIdentifier", "com.apple.MobileSMS"},
	{"GKMoltresChallengesExtensionIdentifier", "com.apple.moltres.ChallengesMessageExtension"}, {"GKMoltresIdentifier", "com.apple.moltres"},
	{"GKMultiplayerContext", "Multiplayer"}, {"GKMultiplayerFriendSelectionImpression", "friendSelection"}, {"GKMultiplayerLobbyImpression", "lobby"},
	{"GKMultiplayerMainLandingImpression", "multiplayerLanding"}, {"GKMuseBuddyIdentifier", "com.apple.MuseBuddy"},
	{"GKNearbyDataReceivedNotification", "GKNearbyDataReceivedNotification"}, {"GKNearbyEnabledKey", "is-invitable"},
	{"GKNearbyInviteInitiate", "GKNearbyInviteInitiate"}, {"GKNearbyPlayerFoundNotification", "GKNearbyPlayerFoundNotification"},
	{"GKNearbyPlayerLostNotification", "GKNearbyPlayerLostNotification"}, {"GKNetworkRequestCount", "GKNetworkRequestCount"},
	{"GKNetworkRequestFailure", "GKNetworkRequestFailure"}, {"GKNewsAppIdentifier", "com.apple.news"},
	{"GKNewsGameCenterTesterIdentifier", "com.apple.news.gamecentertest"}, {"GKNumberOfAchievementPointsKey", "achievement-points"},
	{"GKNumberOfAchievementsKey", "num-achievements"}, {"GKNumberOfFriendsInCommonKey", "num-common-friends"}, {"GKNumberOfFriendsKey", "num-friends"},
	{"GKNumberOfGamesInCommonKey", "num-common-games"}, {"GKNumberOfGamesPlayedKey", "num-games-played"},
	{"GKOptedOutOfGameCenter", "GKOptedOutOfGameCenter"}, {"GKParticipantIndexKey", "participant-index"}, {"GKParticipantStatusAllTrace", "AllTrace"},
	{"GKParticipantStatusFailureTrace", "FailureTrace"}, {"GKParticipantStatusKey", "participant-status"}, {"GKPhotoPendingKey", "pending-image-approval"},
	{"GKPhotoURLsKey", "image-urls"}, {"GKPhotosChangedKey", "GKPhotosChangedKey"}, {"GKPickerAddCustomMessage", "AddCustomMessage"},
	{"GKPickerExpandPlayerGroup", "ExpandPlayerGroup"}, {"GKPickerGameCenterGroupSelected", "GameCenterGroupSelected"},
	{"GKPickerMessageGroupSelected", "MessageGroupSelected"}, {"GKPickerNearbyPlayerSelected", "NearbyPlayerSelected"},
	{"GKPickerSearchBarClicked", "GKPickerSearchBarClicked"}, {"GKPickerSearchForPlayers", "SearchForPlayers"},
	{"GKPickerSelectPlayersFromSearchResults", "SelectPlayersFromSearchResults"}, {"GKPineboardIdentifier", "com.apple.PineBoard"},
	{"GKPlayerAuthenticationDidChangeNotificationName", "GKPlayerAuthenticationDidChangeNotificationName"},
	{"GKPlayerCacheInternalDisplayName", "Saved Players"}, {"GKPlayerDescriptorKey", "player-descriptor"},
	{"GKPlayerDidAuthenticateNewPlayerIDKey", "GKPlayerDidAuthenticateNewPlayerID"},
	{"GKPlayerDidAuthenticateNotificationKeyPlayersSignedIn", "GKPlayersSignedIn"},
	{"GKPlayerDidAuthenticateNotificationKeyPlayersSignedOut", "GKPlayersSignedOut"},
	{"GKPlayerDidAuthenticateOldPlayerIDKey", "GKPlayerDidAuthenticateOldPlayerID"},
	{"GKPlayerDidChangeNotificationName", "GKPlayerDidChangeNotificationName"}, {"GKPlayerIDHashAddKey", "gk-player-id-hash-add"},
	{"GKPlayerIDHashModKey", "gk-player-id-hash-mod"}, {"GKPlayerIDKey", "player-id"}, {"GKPlayerIDNoLongerAvailable", "playerID is no longer available"},
	{"GKPlayerProfileAchievementsByGameClicked", "AchievementsByGameClicked"}, {"GKPlayerProfileAddFriendsClicked", "AddFriendsClicked"},
	{"GKPlayerProfileContactsIntegrationConsentToggled", "ContactsIntegrationConsentToggled"},
	{"GKPlayerProfileFriendListAccessClicked", "ProfileFriendListAccessClicked"}, {"GKPlayerProfileFriendRequstsClicked", "FriendRequestsClicked"},
	{"GKPlayerProfileFriendsAPICheckAuthorizationStatusCalled", "FriendsAPICheckAuthorizationStatusCalled"},
	{"GKPlayerProfileFriendsAPIDeveloperAccessRestricted", "FriendsAPIDeveloperAccessRestricted"},
	{"GKPlayerProfileFriendsAPIGlobalAccessToggled", "FriendsAPIGlobalAccessToggled"},
	{"GKPlayerProfileFriendsAPIIndividualAccessToggled", "FriendsAPIIndividualAppAccessToggled"},
	{"GKPlayerProfileFriendsAPILoadFriendsListCalled", "FriendsAPILoadFriendsListCalled"},
	{"GKPlayerProfileFriendsAPILoadFriendsListCount", "FriendsAPILoadFriendsListCount"}, {"GKPlayerProfileFriendsListClicked", "FriendsListClicked"},
	{"GKPlayerProfileNearbyPlayersButtonToggled", "NearbyPlayersButtonToggled"},
	{"GKPlayerProfilePrivacyAndSettingsClicked", "ProfilePrivacyAndSettingsClicked"},
	{"GKPlayerProfilePrivacyChoiceSelected", "ProfilePrivacyChoiceSelected"}, {"GKPlayerProfileRecentlyPlayedWithClicked", "RecentlyPlayedWithClicked"},
	{"GKPlayerProfileSettingsClicked", "ProfileSettingsClicked"}, {"GKPlayerProfileSignInButtonClicked", "SignInButtonClicked"},
	{"GKPlayerProfileSignOutButtonClicked", "SignOutButtonClicked"}, {"GKPlayerProfileVisitFromOrigin", "ProfileVisitFromOrigin"},
	{"GKPlayerStatusKey", "player-status"}, {"GKPlayersToInviteNotification", "GKPlayersToInviteNotification"}, {"GKPredicatePrefix", "#predicate"},
	{"GKPreferencesIdentifier", "com.apple.systempreferences"}, {"GKPrimaryCredentialDidChangeNotification", "GKPrimaryCredentialDidChangeNotification"},
	{"GKPrivacySettingsAchievementsKey", "achievements"}, {"GKPrivacySettingsFriendsKey", "friends"}, {"GKPrivacySettingsGamesPlayedKey", "games-played"},
	{"GKPrivacySettingsKey", "privacy-settings"}, {"GKProcessLevelSignInPromptLimit", "gk-process-level-sign-in-prompt-limit"},
	{"GKProgramaticInviteTime", "GKProgramaticInviteTime"}, {"GKPropertyListAchievementsCanReplayKey", "canReplay"},
	{"GKPropertyListAchievementsEarnedDescriptionKey", "earnedDescriptionKey"},
	{"GKPropertyListAchievementsHiddenUntilSubmittedKey", "hiddenUntilSubmitted"}, {"GKPropertyListAchievementsIconImageNameKey", "iconImageName"},
	{"GKPropertyListAchievementsIdentifierAliasesKey", "identifierAliases"}, {"GKPropertyListAchievementsIdentifierKey", "identifier"},
	{"GKPropertyListAchievementsKey", "GKAchievements"}, {"GKPropertyListAchievementsMaximumPointsKey", "maximumPoints"},
	{"GKPropertyListAchievementsNameKey", "nameKey"}, {"GKPropertyListAchievementsUnearnedDescriptionKey", "unearnedDescriptionKey"},
	{"GKPropertyListContainerIdentifierKey", "GKContainerIdentifier"}, {"GKPropertyListDashboardImagesKey", "GKDashboardImages"},
	{"GKPropertyListDashboardImagesLogoImageNameKey", "logoImageName"},
	{"GKPropertyListLeaderboardDefaultIdentifierKey", "GKLeaderboardDefaultIdentifier"},
	{"GKPropertyListLeaderboardSetsIconImageNameKey", "iconImageName"}, {"GKPropertyListLeaderboardSetsIdentifierAliasesKey", "identifierAliases"},
	{"GKPropertyListLeaderboardSetsIdentifierKey", "identifier"}, {"GKPropertyListLeaderboardSetsKey", "GKLeaderboardSets"},
	{"GKPropertyListLeaderboardSetsLeaderboardsKey", "leaderboards"},
	{"GKPropertyListLeaderboardSetsLeaderboardsLeaderboardIdentifierKey", "leaderboardIdentifier"},
	{"GKPropertyListLeaderboardSetsLeaderboardsNameKey", "nameKey"}, {"GKPropertyListLeaderboardSetsNameKey", "nameKey"},
	{"GKPropertyListLeaderboardSetsPosterImageNameKey", "posterImageName"}, {"GKPropertyListLeaderboardsCombinesLeaderboardsKey", "combinesLeaderboards"},
	{"GKPropertyListLeaderboardsCombinesLeaderboardsLeaderboardIdentifierKey", "leaderboardIdentifier"},
	{"GKPropertyListLeaderboardsIconImageNameKey", "iconImageName"}, {"GKPropertyListLeaderboardsIdentifierAliasesKey", "identifierAliases"},
	{"GKPropertyListLeaderboardsIdentifierKey", "identifier"}, {"GKPropertyListLeaderboardsKey", "GKLeaderboards"},
	{"GKPropertyListLeaderboardsNameKey", "nameKey"}, {"GKPropertyListLeaderboardsPosterImageNameKey", "posterImageName"},
	{"GKPropertyListLeaderboardsScoreFormatStringKey", "scoreFormatStringKey"}, {"GKPropertyListLeaderboardsScoreMaximumValueKey", "scoreMaximumValue"},
	{"GKPropertyListLeaderboardsScoreMinimumValueKey", "scoreMinimumValue"}, {"GKPropertyListLeaderboardsScoreSortOrderHighToLowKey", "highToLow"},
	{"GKPropertyListLeaderboardsScoreSortOrderKey", "scoreSortOrder"}, {"GKPropertyListLeaderboardsScoreSortOrderLowToHighKey", "lowToHigh"},
	{"GKPropertyListLeaderboardsScoreSubmissionTypeBestKey", "best"}, {"GKPropertyListLeaderboardsScoreSubmissionTypeKey", "scoreSubmissionType"},
	{"GKPropertyListLeaderboardsScoreSubmissionTypeMostRecentKey", "mostRecent"}, {"GKPropertyListLeaderboardsScoreValueFormatIntegerKey", "integer"},
	{"GKPropertyListLeaderboardsScoreValueFormatKey", "scoreValueFormat"}, {"GKPropertyListLeaderboardsScoreValueFormatMoneyKey", "money"},
	{"GKPropertyListLeaderboardsScoreValueFormatTimeKey", "time"}, {"GKPropertyListMultiplayerCompatibleGamesBundleIdentifierKey", "bundleIdentifier"},
	{"GKPropertyListMultiplayerCompatibleGamesBundleVersionsKey", "bundleVersions"},
	{"GKPropertyListMultiplayerCompatibleGamesKey", "GKMultiplayerCompatibleGames"}, {"GKPropertyListPropertyListVersionKey", "GKPropertyListVersion"},
	{"GKPurpleBuddyIdentifier", "com.apple.purplebuddy"}, {"GKPushCommandKey", "c"}, {"GKPushDataKey", "d"},
	{"GKPushEnvironmentKey", "GKPushEnvironmentKeyV2"}, {"GKPushFriendsAuthorizationStatus", "fa"}, {"GKPushInviteInitiate", "GKPushInviteInitiate"},
	{"GKPushProtocolKey", "a"}, {"GKPushReceiverID", "ri"}, {"GKPushTokenKey", "GKPushTokenKeyV2"},
	{"GKQueryParamsBagKey", "gk-store-url-query-params-v3"}, {"GKRTAllConnectionAttempt", "realtime.allConnectionAttempt"},
	{"GKRTAllMatchSuccess", "realtime.allMatchSuccess"}, {"GKRTAllMatchTotal", "realtime.allMatchTotal"},
	{"GKRTAutoMatchSuccess", "realtime.autoMatchSuccess"}, {"GKRTAutoMatchTotal", "realtime.autoMatchTotal"},
	{"GKRTConnectionSuccessP2P", "realtime.p2pSuccess"}, {"GKRTConnectionSuccessRelay", "realtime.relaySuccess"},
	{"GKRTIndirectMatchSuccess", "realtime.indirectMatchSuccess"}, {"GKRTIndirectMatchTotal", "realtime.indirectMatchTotal"},
	{"GKRTMessageBasedMatchSuccess", "realtime.messageBasedMatchSuccess"}, {"GKRTMessageBasedMatchTotal", "realtime.messageBasedMatchTotal"},
	{"GKRTNearbyMatchSuccess", "realtime.nearbyMatchSuccess"}, {"GKRTNearbyMatchTotal", "realtime.nearbyMatchTotal"},
	{"GKRTPushBasedMatchSuccess", "realtime.pushBasedMatchSuccess"}, {"GKRTPushBasedMatchTotal", "realtime.pushBasedMatchTotal"},
	{"GKRealtimeMatchFromAPI", "realtime.matchFromAPI"}, {"GKRealtimeMatchFromGameCenterUI", "realtime.matchFromGameCenterUI"},
	{"GKRealtimeMatchPersistenceTime", "GKRealtimeMatchPersistenceTime"},
	{"GKReceiverTappedViewPlayerProfileButton", "GKReceiverTappedViewPlayerProfileButton"}, {"GKRefreshSeedKey", "GKRefreshSeedKey"},
	{"GKRelayNotification", "GKRelayPushNotification"}, {"GKRemoteAlertDeeplinkAchievementsIdsKey", "deep-link-achievements-ids"},
	{"GKRemoteAlertDeeplinkActionAchievementsValue", "deep-link-achievements"}, {"GKRemoteAlertDeeplinkActionActivityIdValue", "deep-link-activity-id"},
	{"GKRemoteAlertDeeplinkActionActivityTypeKey", "deep-link-activity-type"}, {"GKRemoteAlertDeeplinkActionIdentifierKey", "deep-link-action-identifier"},
	{"GKRemoteAlertDeeplinkActionKey", "deep-link-action"}, {"GKRemoteAlertDeeplinkActionLeaderboardValue", "deep-link-leaderboard"},
	{"GKRemoteAlertDeeplinkActionNameKey", "deep-link-action-name"}, {"GKRemoteAlertDeeplinkActionPlayerProfileValue", "deep-link-player-profile"},
	{"GKRemoteAlertDeeplinkActionSystemSettingsValue", "deep-link-system-settings"},
	{"GKRemoteAlertDeeplinkActionWidgetFamilyKey", "deep-link-widget-family"}, {"GKRemoteAlertDeeplinkActionWidgetIdKey", "deep-link-widget-id"},
	{"GKRemoteAlertDeeplinkGameAdamIdKey", "deep-link-adamId"}, {"GKRemoteAlertDeeplinkGameBundleIdentifierKey", "deep-link-game-identifier"},
	{"GKRemoteAlertDeeplinkPlayerIdentifierKey", "deep-link-player-identifier"},
	{"GKRemoteAlertUserInfoBypassPreAuthenticationKey", "bypass-pre-authentication"},
	{"GKRemoteAlertUserInfoDashboardLaunchContextKey", "dashboard-launch-context"}, {"GKRemoteAlertUserInfoDeeplinkKey", "deeplink"},
	{"GKRemoteAlertUserInfoHostPIDKey", "host-pid"}, {"GKRemoteAlertUserInfoSerializedGameKey", "serialized-game"},
	{"GKRemoteUIAuthorizeAccountURLKey", "gk-account-authorize-ui"}, {"GKRemoteUIChangePasswordURLKey", "gk-password-change-ui"},
	{"GKRemoteUIEditAccountURLKey", "gk-profile-edit-ui"}, {"GKRemoteUIGCTermsURLKey", "gk-terms-url-ui"},
	{"GKRemoteUILinkAccountsURLKey", "gk-link-accounts-ui"}, {"GKRemoteUIReportProblemURLKey", "gk-report-concern-ui"},
	{"GKReportProblemURLKey", "gk-report-concern-page-v2"}, {"GKReporterAMSAccessPointButtonTapped", "accessPoint"},
	{"GKReporterAccessPointAchievementHighlightTapped", "AccessPointAchievementHighlightTapped"},
	{"GKReporterAccessPointButtonTapped", "AccessPointButtonTapped"}, {"GKReporterAccessPointDisabled", "AccessPointDisabled"},
	{"GKReporterAccessPointEnabled", "AccessPointEnabled"}, {"GKReporterAccessPointForYouHighlightTapped", "AccessPointForYouHighlightTapped"},
	{"GKReporterAccessPointHighlightTapped", "HighlightedAccessPointTapped"},
	{"GKReporterAccessPointLeaderboardHighlightTapped", "AccessPointLeaderboardHighlightTapped"},
	{"GKReporterAccessPointShowHighlightsDisabled", "AccessPointShowHighlightsDisabled"},
	{"GKReporterAccessPointShowHighlightsEnabled", "AccessPointShowHighlightsEnabled"}, {"GKReporterCSTopic", "xp_amp_gc_cs"},
	{"GKReporterChallengeAbort", "abort"}, {"GKReporterChallengeIssue", "issue"}, {"GKReporterClientPerformanceTopic", "xp_amp_clientperf"},
	{"GKReporterDomainArcadeDashboard", "com.apple.GameKit.ArcadeDashboard"}, {"GKReporterDomainArcadeForYouTapped", "ForYouTapped"},
	{"GKReporterDomainArcadeNewArcadeGamesTapped", "NewArcadeGamesTapped"}, {"GKReporterDomainArcadeOpenInTheAppStoreTapped", "OpenInTheAppStoreTapped"},
	{"GKReporterDomainArcadeSeeAllFriendsPlayingTapped", "SeeAllFriendsPlayingTapped"}, {"GKReporterDomainChallenge", "com.apple.GameKit.challenge"},
	{"GKReporterDomainDashboard", "com.apple.GameKit.Dashboard"}, {"GKReporterDomainDashboardAccessPoint", "com.apple.GameKit.AccessPoint"},
	{"GKReporterDomainFriendRequestInbox", "com.apple.GameKit.FriendRequestInbox"},
	{"GKReporterDomainFriendRequestInboxAccept", "GKReporterDomainFriendRequestInboxAccept"},
	{"GKReporterDomainFriendRequestInboxContactsSwitchOff", "GKReporterDomainFriendRequestInboxContactsSwitchOff"},
	{"GKReporterDomainFriendRequestInboxContactsSwitchOn", "GKReporterDomainFriendRequestInboxContactsSwitchOn"},
	{"GKReporterDomainFriendRequestInboxDecline", "GKReporterDomainFriendRequestInboxDecline"},
	{"GKReporterDomainFriendRequestInboxFriendRequestCount", "GKReporterDomainFriendRequestInboxFriendRequestCount"},
	{"GKReporterDomainGameControllerSupport", "com.apple.GameKit.GameControllerSupport"}, {"GKReporterDomainGameDetail", "com.apple.GameKit.gameDetail"},
	{"GKReporterDomainGameLayerDashboard", "com.apple.GameKit.GameLayerDashboard"},
	{"GKReporterDomainImprovedFriendingUIInteractions", "com.apple.GameKit.ImprovedFriendingUIInteractions"},
	{"GKReporterDomainInvite", "com.apple.GameKit.invite"}, {"GKReporterDomainInviteFlow", "com.apple.GameKit.InviteFlow"},
	{"GKReporterDomainInviteInitiateType", "com.apple.GameKit.Invite.InitiateType"},
	{"GKReporterDomainInviteNearbyResponse", "com.apple.GameKit.Invite.NearbyResponse"},
	{"GKReporterDomainInviteParticipantStatusUpdate", "com.apple.GameKit.Invite.ParticipantStatusUpdate"},
	{"GKReporterDomainInviteReceivedTime", "com.apple.GameKit.Invite.ReceivedTime"}, {"GKReporterDomainLogin", "com.apple.GameKit.login"},
	{"GKReporterDomainManualFriending", "com.apple.GameKit.ManualFriending"}, {"GKReporterDomainMatch", "com.apple.GameKit.match"},
	{"GKReporterDomainMultiplayerContactSelected", "ContactSelected"}, {"GKReporterDomainMultiplayerFriendSelected", "FriendSelected"},
	{"GKReporterDomainMultiplayerNearbySelected", "NearbySelected"},
	{"GKReporterDomainMultiplayerPlayerSelectionDashboard", "com.apple.GameKit.MultiplayerPlayerSelection"},
	{"GKReporterDomainMultiplayerRecentlyPlayedWithSelected", "RecentlyPlayedWithInvited"},
	{"GKReporterDomainNetworkRequests", "com.apple.GameKit.Network.Requests"}, {"GKReporterDomainOnboardingEvent", "com.apple.GameKit.Onboarding"},
	{"GKReporterDomainPlayerAuthentication", "com.apple.GameKit.PlayerAuthentication"},
	{"GKReporterDomainPlayerProfileDashboard", "com.apple.GameKit.PlayerProfileDashboard"}, {"GKReporterDomainPushCount", "com.apple.GameKit.pushCount"},
	{"GKReporterDomainRTMultiplayerConnectionResult", "com.apple.GameKit.multiplayer.realtime.connectionResult"},
	{"GKReporterDomainRTMultiplayerConnectionType", "com.apple.GameKit.multiplayer.realtime.connectionType"},
	{"GKReporterDomainRelay", "com.apple.GameKit.relay"}, {"GKReporterDomainSettings", "com.apple.GameKit.Settings"},
	{"GKReporterDomainTurnBased", "com.apple.GameKit.turnBased"}, {"GKReporterGCPerformanceTopic", "xp_ase_gc_perf"},
	{"GKReporterGameControllerConnected", "GameControllerConnected"}, {"GKReporterGameControllerUsedInGameLayer", "GameControllerUsedInGameLayer"},
	{"GKReporterGameControllerUsedToShowDashboard", "GameControllerUsedToShowDashboard"}, {"GKReporterGameDetailShowStorePage", "showStorePage"},
	{"GKReporterGameMetadata", "com.apple.GameKit.GameMetadata"}, {"GKReporterGamesMappingTopic", "xp_ase_games_mapping"},
	{"GKReporterHighlightedAccessPointDisplayed", "HighlightedAccessPointDisplayed"}, {"GKReporterInviteAcceptApp", "accept.app"},
	{"GKReporterInviteAcceptNearby", "accept.nearby"}, {"GKReporterInviteAcceptUser", "accept.user"}, {"GKReporterInviteCancel", "cancel"},
	{"GKReporterInviteCancelNearby", "cancel.nearby"}, {"GKReporterInviteDeclineCantConnect", "decline.cantConnect"},
	{"GKReporterInviteDeclineDoNotDisturb", "decline.doNotDisturb"}, {"GKReporterInviteDeclineIncompatibleGame", "decline.incompatible"},
	{"GKReporterInviteDeclineIncompatibleTransport", "decline.incompatibleTransport"}, {"GKReporterInviteDeclineNearby", "decline.nearby"},
	{"GKReporterInviteDeclineNoAnswer", "decline.noAnswer"}, {"GKReporterInviteDeclineUser", "decline.user"}, {"GKReporterInviteFail", "fail"},
	{"GKReporterInviteInitiate", "initiate"}, {"GKReporterInviteInitiateNearby", "initiate.nearby"}, {"GKReporterInviteUninvite", "uninvite"},
	{"GKReporterKeyAdamID", "adamID"}, {"GKReporterKeyBundleID", "bundleID"}, {"GKReporterKeyButton", "button"}, {"GKReporterKeyChiclet", "chiclet"},
	{"GKReporterKeyCount", "count"}, {"GKReporterKeyEventType", "eventType"}, {"GKReporterKeyFriendCount", "friendCount"},
	{"GKReporterKeyFriendsPlayedThisGame", "friendsPlayedThisGame"}, {"GKReporterKeyInboxFriendRequestCount", "inboxFriendRequestCount"},
	{"GKReporterKeyInviteeCount", "inviteeCount"}, {"GKReporterKeyReplayCount", "replayCount"}, {"GKReporterKeyScoreRank", "scoreRank"},
	{"GKReporterKeyTimeSpan", "timeSpan"}, {"GKReporterMatchAdd", "add"}, {"GKReporterMatchAddHosted", "addHosted"}, {"GKReporterMatchCancel", "cancel"},
	{"GKReporterMatchConnect", "connect"}, {"GKReporterMatchConnectionFail", "connectionFail"}, {"GKReporterMatchDisconnect", "disconnect"},
	{"GKReporterMatchFail", "fail"}, {"GKReporterMatchFind", "find"}, {"GKReporterMatchFindHosted", "findHosted"}, {"GKReporterMatchQuery", "query"},
	{"GKReporterMatchQueryGroup", "queryGroup"}, {"GKReporterMatchQueryQueue", "queryQueue"}, {"GKReporterMatchVoiceChatInitilized", "voiceChatInit"},
	{"GKReporterMultiplayerActivityTopic", "xp_amp_gc_maf"}, {"GKReporterOnboardingAvatarDeleted", "AvatarDeleted"},
	{"GKReporterOnboardingAvatarEditingCancelled", "AvatarEditingCancelled"}, {"GKReporterOnboardingAvatarTapped", "AvatarTapped"},
	{"GKReporterOnboardingAvatarUpdated", "AvatarUpdated"}, {"GKReporterOnboardingCompleted", "Completed"},
	{"GKReporterOnboardingContactsIntegrationConsentAccepted", "ContactsIntegrationConsentAccepted"},
	{"GKReporterOnboardingContactsIntegrationConsentBack", "ContactsIntegrationConsentBack"},
	{"GKReporterOnboardingContactsIntegrationConsentDisplayed", "ContactsIntegrationConsentImpression"},
	{"GKReporterOnboardingContactsIntegrationConsentOptInNavigated", "ContactsIntegrationConsentOptInNavigated"},
	{"GKReporterOnboardingContactsIntegrationConsentOptOutNavigated", "ContactsIntegrationConsentOptOutNavigated"},
	{"GKReporterOnboardingContactsIntegrationConsentServerError", "ContactsIntegrationConsentServerError"},
	{"GKReporterOnboardingContactsIntegrationConsentSkipped", "ContactsIntegrationConsentSkipped"},
	{"GKReporterOnboardingDefaultNicknameChanged", "DefaultNicknameChanged"}, {"GKReporterOnboardingDuration", "Duration"},
	{"GKReporterOnboardingErrorUpdatingAvatar", "ErrorWhileUpdatingAvatar"},
	{"GKReporterOnboardingFriendSuggestionsAcknowledged", "FriendSuggestionsAcknowledged"},
	{"GKReporterOnboardingNicknameEditingCancelled", "NicknameEditingCancelled"}, {"GKReporterOnboardingNicknameTapped", "NicknameTapped"},
	{"GKReporterOnboardingNicknameUpdatedSuccessfully", "NicknameUpdated"}, {"GKReporterOnboardingNotNowPressed", "NotNowPressed"},
	{"GKReporterOnboardingPersonalizationAcknowledged", "PersonalizationAcknowledged"},
	{"GKReporterOnboardingPersonalizationDismissed", "PersonalizationDismissed"},
	{"GKReporterOnboardingPersonalizationImpression", "PersonalizationImpression"},
	{"GKReporterOnboardingPersonalizationNavigated", "PersonalizationNavigated"}, {"GKReporterOnboardingPrivacyAcknowledged", "PrivacyAcknowledged"},
	{"GKReporterOnboardingPrivacyLinkTapped", "PrivacyLinkTapped"}, {"GKReporterOnboardingSignOutCanceled", "SignOutCanceled"},
	{"GKReporterOnboardingSignOutTapped", "SignOutTapped"}, {"GKReporterOnboardingSignedOut", "SignedOut"},
	{"GKReporterOnboardingTerminated", "Terminated"}, {"GKReporterOnboardingWelcomeImpression", "WelcomeImpression"},
	{"GKReporterOnboardingWelcomeNavigated", "WelcomeNavigated"}, {"GKReporterOnboardingWhatsNewImpression", "WhatsNewImpression"},
	{"GKReporterOnboardingWhatsNewNavigated", "WhatsNewNavigated"}, {"GKReporterPlayerAuthenticationAuthKitInvocation", "AuthKitInvocation"},
	{"GKReporterPlayerAuthenticationDRMResponseTime", "DRMResponseTime"}, {"GKReporterPlayerAuthenticationDeviceOffline", "DeviceOffline"},
	{"GKReporterPlayerAuthenticationElapsedTime", "ElapsedTime"}, {"GKReporterPlayerAuthenticationElapsedTimeWithUI", "ElapsedTimeWithUI"},
	{"GKReporterPlayerAuthenticationFailure", "Failure"}, {"GKReporterPlayerAuthenticationGreenBuddyInvocation", "GreenBuddyInvocation"},
	{"GKReporterPlayerAuthenticationLoginCancel", "LoginCancel"}, {"GKReporterPlayerAuthenticationPlayerAuthenticated", "PlayerAuthenticated"},
	{"GKReporterPlayerAuthenticationStart", "Start"}, {"GKReporterPushCountAll", "all"}, {"GKReporterPushCountChallengeCompleted", "challenge.completed"},
	{"GKReporterPushCountChallengeReceived", "challenge.received"}, {"GKReporterPushCountInviteAccept", "invite.accept"},
	{"GKReporterPushCountInviteCancel", "invite.cancel"}, {"GKReporterPushCountInviteDecline", "invite.decline"},
	{"GKReporterPushCountInviteInitiate", "invite.initiate"}, {"GKReporterPushCountMatchmaking", "matchmaking"},
	{"GKReporterPushCountProfileUpdate", "profileUpdate"}, {"GKReporterPushCountRelay", "pushCount.relay"}, {"GKReporterPushCountSessions", "session"},
	{"GKReporterPushCountSessionsInvite", "session.invite"}, {"GKReporterPushCountSessionsMessage", "session.message"},
	{"GKReporterPushCountTurnBased", "turnBased"}, {"GKReporterPushCountTurnBasedClear", "turnBased.clear"},
	{"GKReporterPushCountTurnBasedCompleted", "turnBased.completed"}, {"GKReporterPushCountTurnBasedExchangeCanceled", "turnBased.exchangeCanceled"},
	{"GKReporterPushCountTurnBasedExchangeCompleted", "turnBased.exchangeCompleted"},
	{"GKReporterPushCountTurnBasedExchangeRequested", "turnBased.exchangedRequested"}, {"GKReporterPushCountTurnBasedInitiate", "turnBased.initiate"},
	{"GKReporterPushCountTurnBasedMatchChanged", "turnBased.matchChanged"}, {"GKReporterPushCountTurnBasedReminder", "turnBased.reminder"},
	{"GKReporterPushCountTurnBasedTurn", "turnBased.turn"}, {"GKReporterPushCountTurnBasedTurnCount", "turnBased.turnCount"},
	{"GKReporterRelayCancel", "cancel"}, {"GKReporterRelayInitiate", "initiate"}, {"GKReporterRelayUpdate", "update"},
	{"GKReporterSettingsFriendList", "GKSettingsFriendList"}, {"GKReporterSettingsFriendListLoadTime", "GKSettingsFriendListLoadTime"},
	{"GKReporterSettingsGameCenterProfile", "GKSettingsGameCenterProfile"}, {"GKReporterSettingsProfilePrivacy", "GKSettingsProfilePrivacy"},
	{"GKReporterSettingsProfilePrivacyFrom", "GKSettingsProfilePrivacyFrom"}, {"GKReporterSettingsProfilePrivacyTo", "GKSettingsProfilePrivacyTo"},
	{"GKReporterSettingsRemoveFriend", "GKSettingsRemoveFriend"}, {"GKReporterTurnBasedAccept", "accept"}, {"GKReporterTurnBasedDecline", "decline"},
	{"GKReporterTurnBasedMatchAccept", "matchAccept"}, {"GKReporterTurnBasedMatchDecline", "matchDecline"}, {"GKReporterTurnBasedMatchFind", "matchFind"},
	{"GKReporterTurnBasedShowMatch", "showMatch"}, {"GKRequestStatusKey", "status"}, {"GKSandboxedKey", "sandboxed"},
	{"GKSavedGameDocumentConflictStateChangedNotification", "GKSavedGameDocumentConflictStateChangedNotification"},
	{"GKSavedGameDocumentModifiedNotification", "GKSavedGameDocumentModifiedNotification"}, {"GKScoresThrottleThreshold", "gk-scores-throttle-threshold"},
	{"GKSenderTappedViewPlayerProfileButton", "GKSenderTappedViewPlayerProfileButton"}, {"GKServerErrorDomain", "GKServerErrorDomain"},
	{"GKServerHostedKey", "server-based"}, {"GKServerPlatformStringMacOS", "macos"}, {"GKServerPlatformStringTVOS", "appletvos"},
	{"GKServerPlatformStringWatchOS", "watchos"}, {"GKServerPlatformStringiOS", "ios"}, {"GKServerPlatformStringxrOS", "xros"},
	{"GKServerStatusCode", "GKServerStatusCode"}, {"GKServiceLastUpdateTimestamp", "last-updated"},
	{"GKSessionErrorDomain", "com.apple.gamekit.GKSessionErrorDomain"}, {"GKSessionRateLimiting", "gk-gksession-rate-limiting"},
	{"GKSetMatchRequestRecipientsNotification", "GKSetMatchRequestRecipientsNotification"}, {"GKSetupAccountURLKey", "gk-account-create-page-v2"},
	{"GKShimGameServicesIntegrationTests", "com.apple.ShimGameServicesIntegrationTests.xctrunner"},
	{"GKSignInBannerCooldown", "gk-banner-signin-cooldown-seconds"}, {"GKSignInBannerEnabled", "gk-banner-signin-enabled"},
	{"GKSignInBannerInitialLimit", "gk-banner-signin-initial-limit"}, {"GKSignInBannerLimit", "gk-banner-signin-limit"},
	{"GKSignInBannerMinTimeBetween", "gk-banner-signin-min-time-between-seconds"}, {"GKSpecialActivityTypeAddFriends", "ADD_FRIENDS"},
	{"GKSpringboardIdentifier", "com.apple.springboard"}, {"GKSuggestedTransportVersionKey", "suggested-transport-version"},
	{"GKSuggestedTransportVersionPushShortKey", "stv"}, {"GKSupportedTransportVersionsKey", "supported-transport-versions"},
	{"GKSupportsMultiplayerActivities", "supports-multiplayer-activities"}, {"GKTTRBulletinKeyRadarID", "radar-id"},
	{"GKTTRBulletinKeyRequesterPlayerAlias", "requester-alias"}, {"GKTTRBulletinKeySubtitle", "subtitle"}, {"GKTTRBulletinKeyType", "ttr-type"},
	{"GKTTRBulletinKeyURL", "ttr-url"}, {"GKTVAppStoreIdentifier", "com.apple.TVAppStore"},
	{"GKTVAppStoreTopShelfExtensionIdentifier", "com.apple.TVAppStore.AppStoreTopShelfExtension"}, {"GKTVSettingsIdentifier", "com.apple.TVSettings"},
	{"GKTeamPlayerIDKey", "team-scoped-player-id"}, {"GKTotalInviteReceivedTime", "GKTotalInviteReceivedTime"},
	{"GKTransportAddedGameParticipantsKey", "addedGameParticipants"}, {"GKTransportAddedLobbyParticipantsKey", "addedLobbyParticipants"},
	{"GKTransportPlayerIDKey", "pid"}, {"GKTransportPlayerTokenMapKey", "ptm"}, {"GKTransportPseudonymKey", "ps"},
	{"GKTransportRemovedGameParticipantsKey", "removedGameParticipants"}, {"GKTransportRemovedLobbyParticipantsKey", "removedLobbyParticipants"},
	{"GKTurnBasedMatchmakerExtensionIdentifier", "com.apple.GameCenterUI.GameCenterTurnBasedMatchmakerExtension"},
	{"GKURLComponentAcceptFriendRequest", "acceptFriendRequest"}, {"GKURLComponentChangePassword", "changePassword"},
	{"GKURLComponentCreateAccount", "createAccount"}, {"GKURLComponentEditAccount", "editAccount"}, {"GKURLComponentFriendRequest", "friendRequest"},
	{"GKURLComponentFriends", "friends"}, {"GKURLComponentGame", "game"}, {"GKURLComponentGameCenterScheme", "gamecenter"},
	{"GKURLComponentGames", "games"}, {"GKURLComponentHTTPSScheme", "https"}, {"GKURLComponentHTTPScheme", "http"},
	{"GKURLComponentHostProduction", "static.gc.apple.com"}, {"GKURLComponentHostTD1Internal", "td1.apple.com"},
	{"GKURLComponentHostTD2Internal", "td2.apple.com"}, {"GKURLComponentHostTD3Internal", "td3.apple.com"},
	{"GKURLComponentHostTD4Internal", "td4.apple.com"}, {"GKURLComponentITMSGCSScheme", "itms-gcs"}, {"GKURLComponentITMSGCScheme", "itms-gc"},
	{"GKURLComponentMe", "me"}, {"GKURLComponentPlayer", "player"}, {"GKURLComponentRecommendations", "recommendations"},
	{"GKURLComponentRequests", "requests"}, {"GKURLComponentSignIn", "signIn"}, {"GKURLComponentStore", "games/store"},
	{"GKURLComponentVerifyAccount", "verifyAccount"}, {"GKUnderageKey", "is-child"}, {"GKUnknownPlayerID", "UnknownID"},
	{"GKUpdateGameInviteNotification", "GKUpdateGameInviteNotification"}, {"GKVerifiedKey", "verified"},
	{"GKViewFriendListButtonTapped", "GKViewFriendListButtonTapped"}, {"GKViewFriendProfileButtonTapped", "GKViewFriendProfileButtonTapped"},
	{"GKVoiceChatServiceErrorDomain", "GKVoiceChatServiceErrorDomain"}, {"GKWidgetExtensionIdentifier", "com.apple.gamecenter.widgets.extension"},
	{"GKWidgetIdentifier", "com.apple.gamecenter.widgets"}, {"GKXCTestInternalAngel", "com.apple.internal.xctestinternalangel"},
	{"kGKArgumentIndexesCopied", "kGKArgumentIndexesCopied"},
};

static const char *const kFunctions[] = {
	"GKAbsoluteTimeAsWhenString", "GKAbsoluteTimeAsWhenStringWithOptions", "GKApplicationLinkedOnOrAfter", "GKAtomicCompareAndSwap32",
	"GKAtomicCompareAndSwap32Barrier", "GKAtomicCompareAndSwapPtrBarrier", "GKAtomicDecrement32", "GKAtomicDecrement32Barrier", "GKAtomicIncrement32",
	"GKAtomicIncrement32Barrier", "GKAvatarSubdirectoryNameForPlayerID", "GKCopyLocalizedApplicationNameForDisplayIdentifier", "GKCurrentTimestamp",
	"GKDateAsWhenString", "GKFormatNetworkStringWithArguments", "GKFormattedStringFromInteger", "GKFormattedStringFromPercentInteger",
	"GKFormattedStringWithGroupingFromInteger", "GKFrameworkVersionDescription", "GKGameCenterFoundationBundle", "GKGameCenterNotificationsBundle",
	"GKGameCenterUICoreFrameworkBundle", "GKGameCenterUIFrameworkBundle", "GKGameCenterUIServiceBundle", "GKGameKitBundle",
	"GKGamePlatformFromDyldPlatform", "GKGetBundlePathForIdentifier", "GKGetLocalizedStringFromTableInBundle", "GKGetPreferredLanguage",
	"GKGetProtocolVersionString", "GKImageCachePathForSubdirectoryAndFilename", "GKImageCachePathForURL", "GKImageCacheRoot", "GKImageURLKeyForSize",
	"GKImageURLKeyForSizeAndScale", "GKInsecureCacheRoot", "GKOSLoggers", "GKRefreshDataTypeAsString", "GKSetPreferredLanguage",
	"GKStackTraceWithFrameLimit", "GKStashStackTrace", "GKStashedStackTrace", "GKSupportDataRoot", "GKSupportLogRoot", "GKSupportsFriendingViaPushForIDS",
	"GKTurnBasedGameDataCacheRoot", "GKUISetRemote", "GKUniqueTestCachePath", "_gkBeautifyVariableName", "_gkMarkFileAsPurgeable",
	"_gkTabStringForTabLevel", "_gkUnicodifyDescription", "_hash", "gkEnsureDirectory", "gk_dispatch_as_group", "gk_dispatch_debounce",
	"gk_dispatch_group_do", "headerChecksum", "packetTypeFromMode",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 242,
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
				else if (strstr(nm, "/GameKit.framework/") && ends_with(nm, "/GameKit")) ++has_ext;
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
	{"GKAccountServiceInterface", "GKServiceInterface"},
	{"GKAccountServicePrivateInterface", "GKServiceInterface"},
	{"GKAchievementChallenge", "GKChallenge"},
	{"GKAchievementChallengeInternal", "GKChallengeInternal"},
	{"GKAchievementDescriptionInternal", "GKAchievementInternal"},
	{"GKAchievementInternal", "GKInternalRepresentation"},
	{"GKAchievementLeaderboardScoreRangeRequest", "GKLeaderboardScoreRangeRequest"},
	{"GKAchievementThatAFriendHasInternal", "GKInternalRepresentation"},
	{"GKAnonymousGuestPlayerInternal", "GKPlayerInternal"},
	{"GKAnonymousPlayerInternal", "GKSpecialPlayerInternal"},
	{"GKAppMetadata", "GKInternalRepresentation"},
	{"GKArtworkMetadata", "GKInternalRepresentation"},
	{"GKAuthenticateCredential", "GKInternalRepresentation"},
	{"GKAuthenticateResponse", "GKInternalRepresentation"},
	{"GKAutomatchPlayerInternal", "GKSpecialPlayerInternal"},
	{"GKAvatarArtwork", "GKInternalRepresentation"},
	{"GKBaseLeaderboardChallengeInternal", "GKInternalRepresentation"},
	{"GKBulletinServiceInterface", "GKServiceInterface"},
	{"GKBulletinServicePrivateInterface", "GKServiceInterface"},
	{"GKChallengeInternal", "GKInternalRepresentation"},
	{"GKChallengeServiceInterface", "GKServiceInterface"},
	{"GKChallengeServicePrivateInterface", "GKServiceInterface"},
	{"GKClientInterface", "NSXPCInterface"},
	{"GKCloudPlayer", "GKBasePlayer"},
	{"GKCompatibilityEntryInternal", "GKInternalRepresentation"},
	{"GKConcernInternal", "GKInternalRepresentation"},
	{"GKContactRelationshipResult", "GKInternalRepresentation"},
	{"GKContactsIntegrationCohortState", "GKInternalRepresentation"},
	{"GKContactsIntegrationControllerSettings", "GKInternalRepresentation"},
	{"GKContactsIntegrationIDSUpdateIntervalState", "GKInternalRepresentation"},
	{"GKContactsIntegrationState", "GKInternalRepresentation"},
	{"GKDaemonInterface", "NSXPCInterface"},
	{"GKDaemonProxy", "GKServiceProxy"},
	{"GKDelayOperation", "NSOperation"},
	{"GKFamiliarPlayerInternal", "GKPlayerInternal"},
	{"GKFriendActivityInternal", "GKInternalRepresentation"},
	{"GKFriendCodeDetailInternal", "GKInternalRepresentation"},
	{"GKFriendPlayerInternal", "GKFamiliarPlayerInternal"},
	{"GKFriendRecommendationInternal", "GKFamiliarPlayerInternal"},
	{"GKFriendRequestInternal", "GKFamiliarPlayerInternal"},
	{"GKFriendServiceInterface", "GKServiceInterface"},
	{"GKFriendServicePrivateInterface", "GKServiceInterface"},
	{"GKGameDescriptor", "GKInternalRepresentation"},
	{"GKGameGenre", "GKInternalRepresentation"},
	{"GKGameHighlightInternal", "GKInternalRepresentation"},
	{"GKGameInternal", "GKGameDescriptor"},
	{"GKGameKitDirectoryServicePrivateInterface", "GKServiceInterface"},
	{"GKGameRecord", "GKGame"},
	{"GKGameRecordInternal", "GKGameInternal"},
	{"GKGameServiceInterface", "GKServiceInterface"},
	{"GKGameServicePrivateInterface", "GKServiceInterface"},
	{"GKGameSettingsInternal", "GKInternalRepresentation"},
	{"GKGameStatServiceInterface", "GKServiceInterface"},
	{"GKGameStatServicePrivateInterface", "GKServiceInterface"},
	{"GKGameSummaryInternal", "GKInternalRepresentation"},
	{"GKInstallMetadata", "GKInternalRepresentation"},
	{"GKInviteAcceptResponse", "GKInternalRepresentation"},
	{"GKInviteInitiateResponse", "GKInternalRepresentation"},
	{"GKInviteInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeActiveInternal", "GKLeaderboardChallengeDetailsInternal"},
	{"GKLeaderboardChallengeActivePageInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeBundleAndCountInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeComparisonInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeCompletedSummaryInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeDetailsInternal", "GKBaseLeaderboardChallengeInternal"},
	{"GKLeaderboardChallengeDetailsPageInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeInternal", "GKBaseLeaderboardChallengeInternal"},
	{"GKLeaderboardChallengeInviteInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeInvitePageInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeInviteStatusInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeInviteeInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeInviteeStatusInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeParticipantInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeParticipantSummaryInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengePlayerAndCountInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeSummaryInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeWinComparisonInternal", "GKInternalRepresentation"},
	{"GKLeaderboardChallengeWinComparisonPageInternal", "GKInternalRepresentation"},
	{"GKLeaderboardEntryInternal", "GKInternalRepresentation"},
	{"GKLeaderboardInternal", "GKInternalRepresentation"},
	{"GKLeaderboardScorePlayersRequest", "GKLeaderboardScoreRequest"},
	{"GKLeaderboardScoreRangeRequest", "GKLeaderboardScoreRequest"},
	{"GKLeaderboardSetInternal", "GKInternalRepresentation"},
	{"GKLeaderboardSummaryInternal", "GKInternalRepresentation"},
	{"GKLocalPlayerInternal", "GKFriendPlayerInternal"},
	{"GKLocalizedAchievementDescription", "GKAchievementDescription"},
	{"GKMatchRequestInternal", "GKInternalRepresentation"},
	{"GKMatchResponse", "GKInternalRepresentation"},
	{"GKMessageInboxEntryInternal", "GKInternalRepresentation"},
	{"GKMultiplayerGroupInternal", "GKInternalRepresentation"},
	{"GKMultiplayerServiceInterface", "GKServiceInterface"},
	{"GKMultiplayerServicePrivateInterface", "GKServiceInterface"},
	{"GKOperationQueue", "NSOperationQueue"},
	{"GKPlayerActivityInternal", "GKInternalRepresentation"},
	{"GKPlayerActivityItemInternal", "GKInternalRepresentation"},
	{"GKPlayerActivityRelationshipAchievement", "GKPlayerActivityRelationshipBase"},
	{"GKPlayerActivityRelationshipBase", "GKInternalRepresentation"},
	{"GKPlayerActivityRelationshipGame", "GKPlayerActivityRelationshipBase"},
	{"GKPlayerActivityRelationshipIcon", "GKInternalRepresentation"},
	{"GKPlayerActivityRelationshipLeaderboard", "GKPlayerActivityRelationshipBase"},
	{"GKPlayerActivityRelationshipLeaderboardScore", "GKInternalRepresentation"},
	{"GKPlayerActivityRelationshipPlayer", "GKPlayerActivityRelationshipBase"},
	{"GKPlayerActivityRelationships", "GKInternalRepresentation"},
	{"GKPlayerActivitySectionInternal", "GKInternalRepresentation"},
	{"GKPlayerActivitySpecialItemInternal", "GKInternalRepresentation"},
	{"GKPlayerCredential", "GKInternalRepresentation"},
	{"GKPlayerEmailInternal", "GKInternalRepresentation"},
	{"GKPlayerInternal", "GKInternalRepresentation"},
	{"GKProfileServiceInterface", "GKServiceInterface"},
	{"GKProfileServicePrivateInterface", "GKServiceInterface"},
	{"GKRecentMatchInternal", "GKInternalRepresentation"},
	{"GKScopedIDs", "GKInternalRepresentation"},
	{"GKScoreChallenge", "GKChallenge"},
	{"GKScoreChallengeInternal", "GKChallengeInternal"},
	{"GKScoreInternal", "GKInternalRepresentation"},
	{"GKSpecialPlayerInternal", "GKPlayerInternal"},
	{"GKSupportedTransport", "GKInternalRepresentation"},
	{"GKTTRLogRequestInfo", "GKInternalRepresentation"},
	{"GKTTRMultiplayerParticipant", "GKInternalRepresentation"},
	{"GKTransportContext", "GKInternalRepresentation"},
	{"GKTransportParticipant", "GKInternalRepresentation"},
	{"GKTurnBasedExchangeInternal", "GKInternalRepresentation"},
	{"GKTurnBasedExchangeReplyInternal", "GKInternalRepresentation"},
	{"GKTurnBasedMatchInternal", "GKInternalRepresentation"},
	{"GKTurnBasedParticipantInternal", "GKInternalRepresentation"},
	{"GKTurnBasedServiceInterface", "GKServiceInterface"},
	{"GKTurnBasedServicePrivateInterface", "GKServiceInterface"},
	{"GKUnauthenticatedPlayerInternal", "GKLocalPlayerInternal"},
	{"GKUnknownPlayerInternal", "GKSpecialPlayerInternal"},
	{"GKUpdateInviteInfo", "GKInternalRepresentation"},
	{"GKUtilityServiceInterface", "GKServiceInterface"},
	{"GKUtilityServicePrivateInterface", "GKServiceInterface"},
	{"GKViceroySession", "GKSession"},
	{"_GKIncompletePlayer", "GKPlayer"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"gcfPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"gcfPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"gcfPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"gcfPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"gcfClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"gcfClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"gcfClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"gcfClosedInstIndSel"), 0, name);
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
		if (GKTurnTimeoutDefault != 604800.0 || GKTurnTimeoutNone != 0.0 || GKExchangeTimeoutDefault != 604800.0 || GKExchangeTimeoutNone != 0.0) { fprintf(stderr, "FAIL timeouts\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL gamecenterfoundation_test: %d\n", f); return 1; }
		printf("PASS: gamecenterfoundation_test\n");
		return 0;
	}
}
