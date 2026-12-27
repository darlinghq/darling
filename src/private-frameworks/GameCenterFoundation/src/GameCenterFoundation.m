/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <GameCenterFoundation/GameCenterFoundation.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "GameCenterFoundation.m must be compiled with MRC (-fno-objc-arc)"
#endif

GAMECENTERFOUNDATION_EXPORT NSString * const GCUITester = @"com.iosframeworksqa.GCUITester";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardAchievements = @"achievementsLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardArcade = @"arcadeLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardChallenges = @"challengesLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardLeaderboardChicletTapped = @"leaderboardLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardLeaderboardScores = @"scoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardLocalPlayerProfile = @"profileLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardLocalPlayerProfileContext = @"Profile";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardMainScreen = @"dashLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAMSGameLayerDashboardMainScreenContext = @"Dashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAcceptGameInviteNotification = @"GKInviteeAcceptedGameInvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAcceptedGameInviteFromThisFriend = @"acceptedGameInvitation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAcceptedGameInviteFromThisFriendKey = @"accepted-game-invitation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAcceptedGameInviteNotification = @"GKAcceptedGameInvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAcceptedTurnBasedGameEventNotification = @"GKAcceptedTurnBasedGameEvent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountHasPrivacySettingsKey = @"has-privacy-settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountIsDefaultNicknameKey = @"is-default-nickname";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountPrivacyNoticeVersionKey = @"privacy-notice-version";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountPropertyContactsLastUpdated = @"GKContactsLastUpdated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountsDaemonIdentifier = @"com.apple.accountsd";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAccountsOfTypeGameCenter = @"com.apple.account.GameCenter";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAchievementsThrottleThreshold = @"gk-achievements-throttle-threshold";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentAchievement = @"achievement";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentDashboard = @"dashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentGame = @"game";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentGameAvatar = @"gameAvatar";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentLeaderboard = @"leaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentPlayer = @"player";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationPathComponentPlayerAvatar = @"playerAvatar";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryActivityId = @"activityId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryActivityType = @"activityType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryAdamId = @"adamId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryBundleId = @"bundleId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryIds = @"ids";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryName = @"name";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryPlayerId = @"playerId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityFeedMarkdownURLFormulationQueryWidgetFamily = @"widgetFamily";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityLayoutTypeMilestone = @"MILESTONE";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityLayoutTypeNormal = @"NORMAL";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityLeaderboardTypeFriends = @"FRIENDS";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityLeaderboardTypeGlobal = @"GLOBAL";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypeAchievement = @"achievement";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypeFriend = @"newFriend";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypeGameWithPlayers = @"multiFriendStartedPlaying";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypePlayerWithGame = @"friendStartedPlaying";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypeScore = @"leaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityMetricsTypeScores = @"leaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivitySharingRepromptLimit = @"gk-activity-sharing-reprompt-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivitySharingRepromptMinDaysBetween = @"gk-activity-sharing-reprompt-min-days-between";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypeAchievement = @"ACHIEVEMENT";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypeFriend = @"FRIEND";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypeGameWithPlayers = @"GAME_WITH_PLAYERS";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypePlayerWithGame = @"PLAYER_WITH_GAME";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypeScore = @"SCORE";
GAMECENTERFOUNDATION_EXPORT NSString * const GKActivityTypeScores = @"SCORES";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAddFriendFromFriendList = @"GKAddFriendFromFriendList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAddFriendFromLeaderboard = @"GKAddFriendFromLeaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAddFriendFromSettings = @"GKAddFriendFromSettings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAliasKey = @"alias";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAnonymousGuestPlayerIDSeparator = @"_";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAnonymousPlayerID = @"AnonymousID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppDataKey = @"a";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppLaunchTime = @"GKAppLaunchTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppLevelSignInBannerLimit = @"gk-app-level-sign-in-banner-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppLevelSignInSheetLimit = @"gk-app-level-sign-in-sheet-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreBinaryIdentifier = @"App Store";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreDaemonIdentifier = @"com.apple.appstored";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreGameUISample = @"com.apple.GameUISample";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreIdentifier = @"com.apple.AppStore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreKitIdentifier = @"com.apple.AppStoreKit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreProductPageExtensionIdentifier = @"com.apple.AppStore.ProductPageExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreSuscribePageExtensionIdentifier = @"com.apple.AppStore.SubscribePageExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppStoreWidgetIdentifier = @"com.apple.AppStore.Widgets";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppleAccountSetupTool = @"com.apple.internal.appleAccountSetupTool";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppleIDKey = @"apple-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppleIDSettings = @"com.apple.systempreferences.AppleIDSettings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAppleIDSetupDaemon = @"com.apple.appleidsetupd";
GAMECENTERFOUNDATION_EXPORT NSString * const GKApplicationStateDisplayIDKey = @"GKApplicationStateDisplayIDKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKApplicationStateKey = @"GKApplicationStateKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKApplicationStatePIDKey = @"GKApplicationStatePIDKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKApplicationsChangeNotificationName = @"com.apple.LaunchServices.ApplicationsChanged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKArcadeIdentifier = @"com.apple.Arcade";
GAMECENTERFOUNDATION_EXPORT NSString * const GKArcadeProductFamilyId = @"arcade-iap-family-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKArcadeTopShelfExtensionIdentifier = @"com.apple.Arcade.ArcadeTopShelfExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKArcadeWidgetIdentifier = @"com.apple.Arcade.Widgets";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthenticateAlertKey = @"alert";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthenticateAlertMessageKey = @"message";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthenticateAlertTitleKey = @"title";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthenticateExtensionIdentifier = @"com.apple.GameCenterUI.GameCenterAuthenticateExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthenticateResponseTime = @"GKAuthenticateResponseTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAuthorizeAccountURLKey = @"gk-account-authorize-v2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAutoMatchPlayerID = @"AutoMatchID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAutomatchedTogether = @"automatchedTogether";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAutomatchedTogetherKey = @"automatched-together";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAvatarCacheSubdirectoryPrefix = @"avatars__";
GAMECENTERFOUNDATION_EXPORT NSString * const GKAvatarTypeKey = @"avatar-type";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKey = @"GKBagKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyChallengeApprovedGames = @"gk-challenge-allow-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGamesFriendsPlayed = @"gk-get-games-friends-played";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetAchievement = @"gk-get-achievement";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetAllowFriendListAccessForAllGames = @"gk-get-allow-friend-list-access-for-all-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetFindFriendsMetadata = @"gk-find-friends-meta";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetFriendIDs = @"gk-get-friend-player-ids";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetFriendInvitationMailbox = @"gk-get-friend-invitation-mailbox";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetGamesPlayed = @"gk-get-games-played-descriptor";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetLeaderboard = @"gk-get-leaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetPerGameFriendPlayerIDs = @"gk-get-per-game-friend-player-ids";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyGetPerGameSettings = @"gk-get-per-game-settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeySetPerGameSettings = @"gk-set-per-game-settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyWidgetDrawerActivityLivePreview = @"gk-widget-drawer-activity-live-preview-pct";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBagKeyWidgetDrawerActivityTTL = @"gk-widget-drawer-activity-ttl-secs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBlacklistedContactIdKey = @"GKBlacklistedContactIdKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBlacklistedGroupIdKey = @"GKBlacklistedGroupIdKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBundleIDKey = @"x-gk-bundle-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBundleShortVersionKey = @"x-gk-short-bundle-version";
GAMECENTERFOUNDATION_EXPORT NSString * const GKBundleVersionKey = @"x-gk-bundle-version";
GAMECENTERFOUNDATION_EXPORT NSString * const GKCacheInvialidationKey = @"ci";
GAMECENTERFOUNDATION_EXPORT NSString * const GKCacheInvialidationStoreBagKey = @"bk";
GAMECENTERFOUNDATION_EXPORT NSString * const GKCancelledGameInviteNotification = @"GKInviterCancelledGameInvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKChallengeIssueExtensionIdentifier = @"com.apple.GameCenterUI.GameCenterChallengeIssueExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKChangePasswordURLKey = @"gk-change-password-page-v2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKClientDataKey = @"x";
GAMECENTERFOUNDATION_EXPORT NSString * const GKConnectingDevicesTime = @"GKConnectingDevicesTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactViewViewServiceIdentifier = @"com.apple.ContactsUI.ContactViewViewService";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsAssociationIDKey = @"contact-association-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsIntegrationConsentAllowed = @"allowed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsIntegrationConsentDenied = @"denied";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsIntegrationConsentKey = @"allow-contact-lookup";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsIntegrationConsentUndetermined = @"undetermined";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsIntegrationErrorDomain = @"GKContactsIntegrationErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsUIIdentifier = @"com.apple.ContactsUI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsUITesterIdentifier = @"com.iosframeworksqa.GKContactsUITester";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContactsViewServiceIdentifier = @"com.apple.ContactsUI.ContactsViewService";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContextChallenge = @"challenges";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContextFriendsGames = @"friends-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContextInvite = @"invite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContextLocalGames = @"player-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKContextTopGames = @"top-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKCopresenceCoreIdentifier = @"com.apple.CopresenceCore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKCurrentEnvironmentKey = @"GKActiveEnvironmentKeyV2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDTServiceHubIdentifier = @"com.apple.DTServiceHub";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDaemonIdentifier = @"com.apple.gamed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardAchievementDetail = @"AchievementDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardAchievementList = @"AchievementList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardChallengeChicletNeedsUpdate = @"GKDashboardChallengeChicletNeedsUpdate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardChallengeDetail = @"ChallengeDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardChallengeList = @"ChallengeList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardFriendScoreDetail = @"FriendScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardFriendsOnScoreList = @"FriendsOnScoreList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardLeaderboardList = @"LeaderboardList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardMeScoreDetail = @"MeScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardNeedsToDismiss = @"GKDashboardNeedsToDismiss";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardOthersScoreDetail = @"OthersScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardRankOnFriendScoreDetail = @"RankOnFriendScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardRankOnMeScoreDetail = @"RankOnMeScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardRankOnOthersScoreDetail = @"RankOnOthersScoreDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardRankOnShareFriendScore = @"RankOnShareFriendScore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardRankOnShareMeScore = @"RankOnShareMeScore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardScoreList = @"ScoreList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardShareAchievement = @"ShareAchievement";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardShareFriendScore = @"ShareFriendScore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDashboardShareMeScore = @"ShareMeScore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclineGameInviteNotification = @"GKInviteeDeclinedGameInvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclineReasonKey = @"y";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedCannotConnect = @"GKDeclinedCannotConnect";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedDoNotDisturb = @"GKDeclinedDoNotDisturb";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedIncompatibleGame = @"GKDeclinedIncompatible";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedIncompatibleTransport = @"GKDeclinedIncompatibleTransport";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedNoAnswer = @"GKDeclinedNoAnswer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedUnknown = @"GKDeclinedUnknown";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeclinedUser = @"GKDeclinedUser";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDefaultAliasKey = @"default-alias";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDefaultContainer = @"GameKitDefaultContainerID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDefaultIForgotURL = @"https://iforgot.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDeniedPlayerIdKey = @"GKDeniedPlayerIdKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKDiagnosticExtensionIdentifier = @"com.apple.GameCenterDiagnosticExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKEditAccountURLKey = @"gk-account-edit-page-v2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKEmailAddressesKey = @"email-addresses";
GAMECENTERFOUNDATION_EXPORT NSString * const GKEmailKey = @"email-address";
GAMECENTERFOUNDATION_EXPORT NSString * const GKEnvironmentKey = @"env";
GAMECENTERFOUNDATION_EXPORT NSString * const GKErrorInvalidRecipient = @"GKErrorInvalidRecipient";
GAMECENTERFOUNDATION_EXPORT NSString * const GKErrorMessageKey = @"message";
GAMECENTERFOUNDATION_EXPORT NSString * const GKErrorUnderlyingErrors = @"GKErrorUnderlyingErrors";
GAMECENTERFOUNDATION_EXPORT NSString * const GKExchangeDataMaximumSize = @"gk-tb-max-exch-data-size-bytes";
GAMECENTERFOUNDATION_EXPORT NSString * const GKExchangeMaxPerPlayer = @"gk-tb-max-exch-per-player";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFindGamesKey = @"gk-find-games-mac-v3";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFindableKey = @"findable";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendBiDirectionalKey = @"bi-directional";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendInviteViewedByReceiver = @"GKFriendInviteViewedByReceiver";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendLevelKey = @"friend-level";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendPlayedNearby = @"playedNearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendPlayedNearbyKey = @"played-nearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendPlayedWith = @"playedWith";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendPlayedWithKey = @"played-with";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestAccepted = @"GKFriendRequestAccepted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestCancelSending = @"GKFriendRequestCancelSending";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestCancelled = @"GKFriendRequestCancelled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestCannotSendError = @"GKFriendRequestCannotSendError";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestCreated = @"GKFriendRequestCreated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestExpiredError = @"GKFriendRequestExpiredError";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestExtensionIdentifier = @"com.apple.GameCenterUI.GameCenterFriendRequestExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestFailSending = @"GKFriendRequestFailSending";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestGroupRecipientError = @"GKFriendRequestGroupRecipientError";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestOpenSettings = @"GKFriendRequestOpenSettings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPurpleBuddyAccount = @"pb";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushAcceptorID = @"ai";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushCount = @"rc";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushHandle = @"h";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushMessage = @"om";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushOriginatorEmail = @"oe";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushOriginatorID = @"oi";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushRecipient = @"r";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushRecipientKind = @"rk";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestPushRequestID = @"r";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestRecipientNameKey = @"GKFriendRequestRecipientNameKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestRecipientNameKindKey = @"GKFriendRequestRecipientNameKindKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestRestrictedError = @"GKFriendRequestRestrictedError";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestSent = @"GKFriendRequestSent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestTimestamp = @"ts";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURL = @"url";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLContactID = @"cid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLFriendCode = @"fc";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLRequestState = @"rqs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLSenderAlias = @"pn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLSenderHandle = @"sh";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLSenderPlayerID = @"pid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLVersionNumber = @"vn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestURLZippedData = @"zd";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendRequestsBannerPercentAllowed = @"gk-friend-requests-banner-percent-allowed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendSupportPageURL = @"gk-friends-fallback";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendTypeAll = @"all";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendTypeBiDirectional = @"biDirectional";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFriendingViaPushEnabled = @"gk-friending-via-push-enabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFullscreenSignInSheetCooldown = @"gk-fullscreen-signin-cooldown-seconds";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFullscreenSignInSheetEnabled = @"gk-fullscreen-signin-enabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFullscreenSignInSheetInitialLimit = @"gk-fullscreen-signin-initial-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFullscreenSignInSheetLimit = @"gk-fullscreen-signin-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKFullscreenSignInSheetMinTimeBetween = @"gk-fullscreen-signin-min-time-between-seconds";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGKTester2Identifier = @"com.apple.gamekit.GKTester2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGKTester2OldIdentifier = @"com.iosframeworksqa.GKTester2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameActivityDeliveredNotificationName = @"GKGameActivityDelivered";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterBundleVersion = @"3.0";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterDarwinTestIdentifier = @"darwinTest";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterDashboardIdentifier = @"com.apple.GameCenterUI.GameCenterDashboardExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterHUDActivityProcessIdentifier = @"com.apple.RealityHUD";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterHostingContainerIdentifier = @"com.apple.GameCenterUI.GameCenterHostingContainer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterIdentifier = @"com.apple.gamecenter";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterMessageExtensionIdentifier = @"com.apple.gamecenter.GameCenterUIService.GameCenterMessageExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterOverlayProcessIdentifier = @"com.apple.GameCenterOverlay";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterRemoteAlertIdentifier = @"com.apple.GameCenterRemoteAlert";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterRemoteAlertViewControllerClassName = @"GKRemoteAlertViewController";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterTodayWidgetIdentifier = @"com.apple.gamecenter.TodayWidget";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterToolIdentifier = @"com.apple.gamecenterctl";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameCenterUIServiceIdentifier = @"com.apple.gamecenter.GameCenterUIService";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameControllerDaemonIdentifier = @"com.apple.GameController.gamecontrollerd";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameDescriptorKey = @"game-descriptor";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameGenreID = @"6014";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameInstalledGamesDidChangeNotification = @"GKGameInstalledGamesDidChangeNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameKitTesterIdentifier = @"com.iosframeworksqa.GameKitTester";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardAchievements = @"Achievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardAchievementsDeepLink = @"DeepLinkToAchievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardAggrigateChicletTap = @"AggrigateDashboardChicletTap";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardArcade = @"Arcade";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardChallenges = @"Challenges";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardChallengesDeepLink = @"DeepLinkToChallenges";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLeaderboardChicletTapped = @"LeaderboardChicletTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLeaderboardScores = @"LeaderboardScores";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLeaderboardSets = @"LeaderboardSets";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLeaderboards = @"Leaderboards";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLeaderboardsDeepLink = @"DeepLinkToLeaderboards";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardLocalPlayerProfile = @"LocalPlayerProfile";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardMainScreen = @"MainDashboardScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardOccurrenceChangedToCurrent = @"OccurrenceChangedToCurrent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardOccurrenceChangedToPrevious = @"OccurrenceChangedToPrevious";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardPlayerScopeChangedToFriends = @"PlayerScopeChangedToFriends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardPlayerScopeChangedToGlobal = @"PlayerScopeChangedToGlobal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardPlayerScopeChangedToRecents = @"PlayerScopeChangedToRecents";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardProfileDeepLink = @"DeepLinkToProfile";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardScoresDeepLink = @"DeepLinkToLeaderboardScores";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardScoresViewPlayerChallenged = @"ScoresViewPlayerChallenged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardScoresViewPlayerProfileViewed = @"ScoresViewPlayerProfileViewed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardScoresViewScoreShared = @"ScoresViewScoreShared";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardScoresViewScrolledToTop = @"ScoresViewScrolledToTop";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeScopeChangedToAllTime = @"TimeScopeChangedToAllTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeScopeChangedToToday = @"TimeScopeChangedToToday";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeScopeChangedToWeek = @"TimeScopeChangedToWeek";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnAchievementsScreen = @"TimeSpentOnAchievementsScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnArcadeScreen = @"TimeSpentOnArcadeScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnChallengesScreen = @"TimeSpentOnChallengesScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnLeaderboardsScreen = @"TimeSpentOnLeaderboardsScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnMainScreen = @"TimeSpentOnMainScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameLayerDashboardTimeSpentOnPlayerProfileScreen = @"TimeSpentOnPlayerProfileScreen";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameMetadataKey = @"gameMetadata";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameOverlayUIIdentifier = @"com.apple.GameOverlayUI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameOverlayViewServiceIdentifier = @"com.apple.GameOverlayViewService";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGamePlayerIDKey = @"game-scoped-player-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameSessionErrorDomain = @"GKGameSessionErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGameTrampolineIdentifier = @"com.apple.GameTrampoline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGamesAppChallengesExtensionIdentifier = @"com.apple.games.ChallengesMessageExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGamesAppIdentifier = @"com.apple.games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGamesCLIIdentifier = @"com.apple.games-cli";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGetGamesPlayedDescriptorsWithinSecondsKey = @"gk-get-games-played-descriptors-within-secs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGetGamesPlayedMetadataWithinSecondsKey = @"gk-get-games-played-metadata-within-secs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGlobalFriendListAccessAllowed = @"allowed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGlobalFriendListAccessDenied = @"denied";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGlobalFriendListAccessKey = @"allow-friends-api";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGlobalFriendListAccessUndetermined = @"undetermined";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGroupActivityData = @"GKGroupActivityData";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGroupActivityEligibilityChanges = @"GKGroupActivityEligibilityChanges";
GAMECENTERFOUNDATION_EXPORT NSString * const GKGroupActivityPlayerToInviteNotification = @"GKGroupActivityPlayerToInviteNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKHTTPShouldUsePipelining = @"GKHTTPShouldUsePipelining";
GAMECENTERFOUNDATION_EXPORT NSString * const GKHideFriendRecommendationSendContactsButtonKey = @"gk-disable-send-contacts";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIDSLookupPushSenderCloudID = @"SenderiCloudID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIForgotURLKey = @"ds-iforgot-url";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIMDPersistenceIdentifier = @"com.apple.imdpersistence.IMDPersistenceAgent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKImportFriendsKey = @"gk-profile-friend-finder";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInfoPlistKeyFriendsAPIUsageDescription = @"NSGKFriendListUsageDescription";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInitiatedGameInviteToThisFriend = @"initiatedGameInvitation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInitiatedGameInviteToThisFriendKey = @"initiated-game-invitation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInternalErrorDomain = @"GKInternalErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInternalTurnBasedGameEventNotification = @"GKInternalTurnBasedGameEvent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInternetAccountsIdentifier = @"com.apple.preferences.internetaccounts.remoteservice";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInvitableKey = @"is-player-invitable";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteAccepted = @"GKInviteAccepted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteAdamIDKey = @"a";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteArchivedParticipantInfoKey = @"ap";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteCDXTicketIDKey = @"cdx-ticket";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteCompatibleShortVersionsKey = @"C";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteCompatibleVersionsKey = @"c";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowAirDropPlayer = @"SelectAirDropPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowCancelAutomatching = @"CancelAutomatching";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowComposeCancel = @"ComposeCancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowConnectingCancel = @"ConnectingCancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowContactsPlayer = @"SelectContactPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowDetailAdd = @"DetailAdd";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowDetailCancel = @"DetailCancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowDetailSelection = @"DetailSelection";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowFastStartCouldNotBeUsed = @"FastStartCouldNotBeUsed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowFastStartUsed = @"FastStartUsed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowFriendPlayer = @"SelectFriendPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowGameSupportsFastStart = @"GameSupportsFastStart";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowInitialCancel = @"InitialCancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowInviteFriends = @"InviteFriends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowLaunchPickerToInviteAdditionalPlayers = @"LaunchPickerToInviteAdditionalPlayers";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowMessageBasedInvites = @"MessageBasedInvites";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowNearByPlayer = @"SelectNearByPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowPlayNow = @"PlayNow";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowPushedBasedInvites = @"PushedBasedInvites";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowRTGameFailed = @"RTGameFailed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowRTInviteeConnectionTime = @"RTInviteeConnectionTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowRTNoOfInvitees = @"RTNoOfInvitees";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowRemoveInvitedPlayer = @"RemoveInvitedPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowSendMessage = @"SendMessage";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowStart = @"Start";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteFlowTypedInContacts = @"TypedInContact";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteGameIDKey = @"i";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteGameParticipantsKey = @"gp";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteGameVersionKey = @"v";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteIDKey = @"invite-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteIsFromMessageKey = @"is-messages-invite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteIsFromNearbyKey = @"nm";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteIsReinvite = @"isReinvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteLobbyParticipantsKey = @"lp";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteMessageAbsoluteDataURLPrefix = @"";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteMessageKey = @"message";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteOriginatorPlayerKey = @"originatorPlayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInvitePeerBlobKey = @"B";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInvitePeerNATIPKey = @"A";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInvitePeerNATTypeKey = @"N";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInvitePeerPseudonym = @"pps";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteProtocolName = @"I";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteSelfTicketIDKey = @"self-ticket";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteSessionIDKey = @"sid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKInviteeUILaunchTime = @"GKInviteeUILaunchTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIsArcadeSubscriberKey = @"is-arcade-subscriber";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIsChallengeable = @"is-challengeable";
GAMECENTERFOUNDATION_EXPORT NSString * const GKIsFriendKey = @"is-friend";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastPlayedBundleIDKey = @"bundle-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastPlayedBundleVersionKey = @"bundle-version";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastPlayedGameIDKey = @"last-played-adam-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastPlayedTimeKey = @"last-played-timestamp";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastProtocolVersionUsedKey = @"GKLastProtocolVersionUsedKeyV2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLastSeenTimestamp = @"last-seen-timestamp";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLeaderboardTimeScopeKey = @"GKLeaderboardTimeScopeKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLoginAppInit = @"appInit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLoginSignIn = @"signIn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLoginSignOut = @"signOut";
GAMECENTERFOUNDATION_EXPORT NSString * const GKLookupKeyProfileGameCenterLink = @"gamecenter-link";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMacOSPreferencesExtensionIdentifier = @"com.apple.Game-Center-Settings.extension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationPathComponentASCLaunchTrampoline = @"asctrampoline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationQueryLocalizedName = @"name";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationQueryOpenInGamesUI = @"openInGamesUI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationQueryTopic = @"topic";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationQueryWidgetId = @"widgetId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMarkdownURLFormulationQueryWidgetSize = @"widgetSize";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchClientDataKey = @"client-data";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchPushTokenKey = @"push-token";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchmakerExtensionIdentifier = @"com.apple.GameCenterUI.GameCenterMatchmakerExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchmakerMatchID = @"matchID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchmakerMatchRID = @"match-rid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchmakerProtocolName = @"M";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMatchmakerQRAllocationDelay = @"gk-qr-allocation-delay-base-ms";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxGameStateSizeTurnBased = @"gk-tb-max-game-state-size-bytes";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxPlayersHosted = @"gk-max-players-hosted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxPlayersP2P = @"gk-max-players-p2p";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxPlayersTurnBased = @"gk-max-players-turn-based";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxRecentPlayersCount = @"gk-recent-match-count";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMaxRecentPlayersTime = @"gk-recent-match-time-limit-seconds";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMessageInviteInitiate = @"GKMessageInviteInitiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMessageInviteProcessingTime = @"GKMessageInviteProcessingTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMessagesIndentifier = @"com.apple.Messages";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventApp = @"app";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventImpressions = @"impressions";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventMatchFailed = @"failure";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventPage = @"page";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventPageContext = @"pageContext";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventPageId = @"pageId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventPageType = @"pageType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventRefApp = @"refApp";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsEventType = @"eventType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsMAFLogEventLevelKey = @"gk-metrics-maf-log-level";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsThrottlePercent = @"gk-metrics-pct";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMetricsValuesChangedNotification = @"GKMetricsValuesChangedNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMobileAddressBookIdentifier = @"com.apple.MobileAddressBook";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMobilePhoneIdentifier = @"com.apple.mobilephone";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMobileSMSIdentifier = @"com.apple.MobileSMS";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMoltresChallengesExtensionIdentifier = @"com.apple.moltres.ChallengesMessageExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMoltresIdentifier = @"com.apple.moltres";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMultiplayerContext = @"Multiplayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMultiplayerFriendSelectionImpression = @"friendSelection";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMultiplayerLobbyImpression = @"lobby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMultiplayerMainLandingImpression = @"multiplayerLanding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKMuseBuddyIdentifier = @"com.apple.MuseBuddy";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNearbyDataReceivedNotification = @"GKNearbyDataReceivedNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNearbyEnabledKey = @"is-invitable";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNearbyInviteInitiate = @"GKNearbyInviteInitiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNearbyPlayerFoundNotification = @"GKNearbyPlayerFoundNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNearbyPlayerLostNotification = @"GKNearbyPlayerLostNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNetworkRequestCount = @"GKNetworkRequestCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNetworkRequestFailure = @"GKNetworkRequestFailure";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNewsAppIdentifier = @"com.apple.news";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNewsGameCenterTesterIdentifier = @"com.apple.news.gamecentertest";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfAchievementPointsKey = @"achievement-points";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfAchievementsKey = @"num-achievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfFriendsInCommonKey = @"num-common-friends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfFriendsKey = @"num-friends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfGamesInCommonKey = @"num-common-games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKNumberOfGamesPlayedKey = @"num-games-played";
GAMECENTERFOUNDATION_EXPORT NSString * const GKOptedOutOfGameCenter = @"GKOptedOutOfGameCenter";
GAMECENTERFOUNDATION_EXPORT NSString * const GKParticipantIndexKey = @"participant-index";
GAMECENTERFOUNDATION_EXPORT NSString * const GKParticipantStatusAllTrace = @"AllTrace";
GAMECENTERFOUNDATION_EXPORT NSString * const GKParticipantStatusFailureTrace = @"FailureTrace";
GAMECENTERFOUNDATION_EXPORT NSString * const GKParticipantStatusKey = @"participant-status";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPhotoPendingKey = @"pending-image-approval";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPhotoURLsKey = @"image-urls";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPhotosChangedKey = @"GKPhotosChangedKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerAddCustomMessage = @"AddCustomMessage";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerExpandPlayerGroup = @"ExpandPlayerGroup";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerGameCenterGroupSelected = @"GameCenterGroupSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerMessageGroupSelected = @"MessageGroupSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerNearbyPlayerSelected = @"NearbyPlayerSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerSearchBarClicked = @"GKPickerSearchBarClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerSearchForPlayers = @"SearchForPlayers";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPickerSelectPlayersFromSearchResults = @"SelectPlayersFromSearchResults";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPineboardIdentifier = @"com.apple.PineBoard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerAuthenticationDidChangeNotificationName = @"GKPlayerAuthenticationDidChangeNotificationName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerCacheInternalDisplayName = @"Saved Players";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDescriptorKey = @"player-descriptor";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDidAuthenticateNewPlayerIDKey = @"GKPlayerDidAuthenticateNewPlayerID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDidAuthenticateNotificationKeyPlayersSignedIn = @"GKPlayersSignedIn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDidAuthenticateNotificationKeyPlayersSignedOut = @"GKPlayersSignedOut";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDidAuthenticateOldPlayerIDKey = @"GKPlayerDidAuthenticateOldPlayerID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerDidChangeNotificationName = @"GKPlayerDidChangeNotificationName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerIDHashAddKey = @"gk-player-id-hash-add";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerIDHashModKey = @"gk-player-id-hash-mod";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerIDKey = @"player-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerIDNoLongerAvailable = @"playerID is no longer available";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileAchievementsByGameClicked = @"AchievementsByGameClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileAddFriendsClicked = @"AddFriendsClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileContactsIntegrationConsentToggled = @"ContactsIntegrationConsentToggled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendListAccessClicked = @"ProfileFriendListAccessClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendRequstsClicked = @"FriendRequestsClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPICheckAuthorizationStatusCalled = @"FriendsAPICheckAuthorizationStatusCalled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPIDeveloperAccessRestricted = @"FriendsAPIDeveloperAccessRestricted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPIGlobalAccessToggled = @"FriendsAPIGlobalAccessToggled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPIIndividualAccessToggled = @"FriendsAPIIndividualAppAccessToggled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPILoadFriendsListCalled = @"FriendsAPILoadFriendsListCalled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsAPILoadFriendsListCount = @"FriendsAPILoadFriendsListCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileFriendsListClicked = @"FriendsListClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileNearbyPlayersButtonToggled = @"NearbyPlayersButtonToggled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfilePrivacyAndSettingsClicked = @"ProfilePrivacyAndSettingsClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfilePrivacyChoiceSelected = @"ProfilePrivacyChoiceSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileRecentlyPlayedWithClicked = @"RecentlyPlayedWithClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileSettingsClicked = @"ProfileSettingsClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileSignInButtonClicked = @"SignInButtonClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileSignOutButtonClicked = @"SignOutButtonClicked";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerProfileVisitFromOrigin = @"ProfileVisitFromOrigin";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayerStatusKey = @"player-status";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPlayersToInviteNotification = @"GKPlayersToInviteNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPredicatePrefix = @"#predicate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPreferencesIdentifier = @"com.apple.systempreferences";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPrimaryCredentialDidChangeNotification = @"GKPrimaryCredentialDidChangeNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPrivacySettingsAchievementsKey = @"achievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPrivacySettingsFriendsKey = @"friends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPrivacySettingsGamesPlayedKey = @"games-played";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPrivacySettingsKey = @"privacy-settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKProcessLevelSignInPromptLimit = @"gk-process-level-sign-in-prompt-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKProgramaticInviteTime = @"GKProgramaticInviteTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsCanReplayKey = @"canReplay";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsEarnedDescriptionKey = @"earnedDescriptionKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsHiddenUntilSubmittedKey = @"hiddenUntilSubmitted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsIconImageNameKey = @"iconImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsIdentifierAliasesKey = @"identifierAliases";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsIdentifierKey = @"identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsKey = @"GKAchievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsMaximumPointsKey = @"maximumPoints";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsNameKey = @"nameKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListAchievementsUnearnedDescriptionKey = @"unearnedDescriptionKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListContainerIdentifierKey = @"GKContainerIdentifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListDashboardImagesKey = @"GKDashboardImages";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListDashboardImagesLogoImageNameKey = @"logoImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardDefaultIdentifierKey = @"GKLeaderboardDefaultIdentifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsIconImageNameKey = @"iconImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsIdentifierAliasesKey = @"identifierAliases";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsIdentifierKey = @"identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsKey = @"GKLeaderboardSets";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsLeaderboardsKey = @"leaderboards";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsLeaderboardsLeaderboardIdentifierKey = @"leaderboardIdentifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsLeaderboardsNameKey = @"nameKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsNameKey = @"nameKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardSetsPosterImageNameKey = @"posterImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsCombinesLeaderboardsKey = @"combinesLeaderboards";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsCombinesLeaderboardsLeaderboardIdentifierKey = @"leaderboardIdentifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsIconImageNameKey = @"iconImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsIdentifierAliasesKey = @"identifierAliases";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsIdentifierKey = @"identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsKey = @"GKLeaderboards";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsNameKey = @"nameKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsPosterImageNameKey = @"posterImageName";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreFormatStringKey = @"scoreFormatStringKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreMaximumValueKey = @"scoreMaximumValue";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreMinimumValueKey = @"scoreMinimumValue";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSortOrderHighToLowKey = @"highToLow";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSortOrderKey = @"scoreSortOrder";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSortOrderLowToHighKey = @"lowToHigh";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSubmissionTypeBestKey = @"best";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSubmissionTypeKey = @"scoreSubmissionType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreSubmissionTypeMostRecentKey = @"mostRecent";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreValueFormatIntegerKey = @"integer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreValueFormatKey = @"scoreValueFormat";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreValueFormatMoneyKey = @"money";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListLeaderboardsScoreValueFormatTimeKey = @"time";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListMultiplayerCompatibleGamesBundleIdentifierKey = @"bundleIdentifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListMultiplayerCompatibleGamesBundleVersionsKey = @"bundleVersions";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListMultiplayerCompatibleGamesKey = @"GKMultiplayerCompatibleGames";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPropertyListPropertyListVersionKey = @"GKPropertyListVersion";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPurpleBuddyIdentifier = @"com.apple.purplebuddy";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushCommandKey = @"c";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushDataKey = @"d";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushEnvironmentKey = @"GKPushEnvironmentKeyV2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushFriendsAuthorizationStatus = @"fa";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushInviteInitiate = @"GKPushInviteInitiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushProtocolKey = @"a";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushReceiverID = @"ri";
GAMECENTERFOUNDATION_EXPORT NSString * const GKPushTokenKey = @"GKPushTokenKeyV2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKQueryParamsBagKey = @"gk-store-url-query-params-v3";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTAllConnectionAttempt = @"realtime.allConnectionAttempt";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTAllMatchSuccess = @"realtime.allMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTAllMatchTotal = @"realtime.allMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTAutoMatchSuccess = @"realtime.autoMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTAutoMatchTotal = @"realtime.autoMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTConnectionSuccessP2P = @"realtime.p2pSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTConnectionSuccessRelay = @"realtime.relaySuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTIndirectMatchSuccess = @"realtime.indirectMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTIndirectMatchTotal = @"realtime.indirectMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTMessageBasedMatchSuccess = @"realtime.messageBasedMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTMessageBasedMatchTotal = @"realtime.messageBasedMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTNearbyMatchSuccess = @"realtime.nearbyMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTNearbyMatchTotal = @"realtime.nearbyMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTPushBasedMatchSuccess = @"realtime.pushBasedMatchSuccess";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRTPushBasedMatchTotal = @"realtime.pushBasedMatchTotal";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRealtimeMatchFromAPI = @"realtime.matchFromAPI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRealtimeMatchFromGameCenterUI = @"realtime.matchFromGameCenterUI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRealtimeMatchPersistenceTime = @"GKRealtimeMatchPersistenceTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReceiverTappedViewPlayerProfileButton = @"GKReceiverTappedViewPlayerProfileButton";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRefreshSeedKey = @"GKRefreshSeedKey";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRelayNotification = @"GKRelayPushNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkAchievementsIdsKey = @"deep-link-achievements-ids";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionAchievementsValue = @"deep-link-achievements";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionActivityIdValue = @"deep-link-activity-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionActivityTypeKey = @"deep-link-activity-type";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionIdentifierKey = @"deep-link-action-identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionKey = @"deep-link-action";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionLeaderboardValue = @"deep-link-leaderboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionNameKey = @"deep-link-action-name";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionPlayerProfileValue = @"deep-link-player-profile";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionSystemSettingsValue = @"deep-link-system-settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionWidgetFamilyKey = @"deep-link-widget-family";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkActionWidgetIdKey = @"deep-link-widget-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkGameAdamIdKey = @"deep-link-adamId";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkGameBundleIdentifierKey = @"deep-link-game-identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertDeeplinkPlayerIdentifierKey = @"deep-link-player-identifier";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertUserInfoBypassPreAuthenticationKey = @"bypass-pre-authentication";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertUserInfoDashboardLaunchContextKey = @"dashboard-launch-context";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertUserInfoDeeplinkKey = @"deeplink";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertUserInfoHostPIDKey = @"host-pid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteAlertUserInfoSerializedGameKey = @"serialized-game";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUIAuthorizeAccountURLKey = @"gk-account-authorize-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUIChangePasswordURLKey = @"gk-password-change-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUIEditAccountURLKey = @"gk-profile-edit-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUIGCTermsURLKey = @"gk-terms-url-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUILinkAccountsURLKey = @"gk-link-accounts-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRemoteUIReportProblemURLKey = @"gk-report-concern-ui";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReportProblemURLKey = @"gk-report-concern-page-v2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAMSAccessPointButtonTapped = @"accessPoint";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointAchievementHighlightTapped = @"AccessPointAchievementHighlightTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointButtonTapped = @"AccessPointButtonTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointDisabled = @"AccessPointDisabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointEnabled = @"AccessPointEnabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointForYouHighlightTapped = @"AccessPointForYouHighlightTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointHighlightTapped = @"HighlightedAccessPointTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointLeaderboardHighlightTapped = @"AccessPointLeaderboardHighlightTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointShowHighlightsDisabled = @"AccessPointShowHighlightsDisabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterAccessPointShowHighlightsEnabled = @"AccessPointShowHighlightsEnabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterCSTopic = @"xp_amp_gc_cs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterChallengeAbort = @"abort";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterChallengeIssue = @"issue";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterClientPerformanceTopic = @"xp_amp_clientperf";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainArcadeDashboard = @"com.apple.GameKit.ArcadeDashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainArcadeForYouTapped = @"ForYouTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainArcadeNewArcadeGamesTapped = @"NewArcadeGamesTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainArcadeOpenInTheAppStoreTapped = @"OpenInTheAppStoreTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainArcadeSeeAllFriendsPlayingTapped = @"SeeAllFriendsPlayingTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainChallenge = @"com.apple.GameKit.challenge";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainDashboard = @"com.apple.GameKit.Dashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainDashboardAccessPoint = @"com.apple.GameKit.AccessPoint";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInbox = @"com.apple.GameKit.FriendRequestInbox";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInboxAccept = @"GKReporterDomainFriendRequestInboxAccept";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInboxContactsSwitchOff = @"GKReporterDomainFriendRequestInboxContactsSwitchOff";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInboxContactsSwitchOn = @"GKReporterDomainFriendRequestInboxContactsSwitchOn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInboxDecline = @"GKReporterDomainFriendRequestInboxDecline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainFriendRequestInboxFriendRequestCount = @"GKReporterDomainFriendRequestInboxFriendRequestCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainGameControllerSupport = @"com.apple.GameKit.GameControllerSupport";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainGameDetail = @"com.apple.GameKit.gameDetail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainGameLayerDashboard = @"com.apple.GameKit.GameLayerDashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainImprovedFriendingUIInteractions = @"com.apple.GameKit.ImprovedFriendingUIInteractions";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInvite = @"com.apple.GameKit.invite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInviteFlow = @"com.apple.GameKit.InviteFlow";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInviteInitiateType = @"com.apple.GameKit.Invite.InitiateType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInviteNearbyResponse = @"com.apple.GameKit.Invite.NearbyResponse";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInviteParticipantStatusUpdate = @"com.apple.GameKit.Invite.ParticipantStatusUpdate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainInviteReceivedTime = @"com.apple.GameKit.Invite.ReceivedTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainLogin = @"com.apple.GameKit.login";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainManualFriending = @"com.apple.GameKit.ManualFriending";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMatch = @"com.apple.GameKit.match";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMultiplayerContactSelected = @"ContactSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMultiplayerFriendSelected = @"FriendSelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMultiplayerNearbySelected = @"NearbySelected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMultiplayerPlayerSelectionDashboard = @"com.apple.GameKit.MultiplayerPlayerSelection";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainMultiplayerRecentlyPlayedWithSelected = @"RecentlyPlayedWithInvited";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainNetworkRequests = @"com.apple.GameKit.Network.Requests";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainOnboardingEvent = @"com.apple.GameKit.Onboarding";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainPlayerAuthentication = @"com.apple.GameKit.PlayerAuthentication";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainPlayerProfileDashboard = @"com.apple.GameKit.PlayerProfileDashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainPushCount = @"com.apple.GameKit.pushCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainRTMultiplayerConnectionResult = @"com.apple.GameKit.multiplayer.realtime.connectionResult";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainRTMultiplayerConnectionType = @"com.apple.GameKit.multiplayer.realtime.connectionType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainRelay = @"com.apple.GameKit.relay";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainSettings = @"com.apple.GameKit.Settings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterDomainTurnBased = @"com.apple.GameKit.turnBased";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGCPerformanceTopic = @"xp_ase_gc_perf";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGameControllerConnected = @"GameControllerConnected";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGameControllerUsedInGameLayer = @"GameControllerUsedInGameLayer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGameControllerUsedToShowDashboard = @"GameControllerUsedToShowDashboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGameDetailShowStorePage = @"showStorePage";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGameMetadata = @"com.apple.GameKit.GameMetadata";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterGamesMappingTopic = @"xp_ase_games_mapping";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterHighlightedAccessPointDisplayed = @"HighlightedAccessPointDisplayed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteAcceptApp = @"accept.app";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteAcceptNearby = @"accept.nearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteAcceptUser = @"accept.user";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteCancel = @"cancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteCancelNearby = @"cancel.nearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineCantConnect = @"decline.cantConnect";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineDoNotDisturb = @"decline.doNotDisturb";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineIncompatibleGame = @"decline.incompatible";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineIncompatibleTransport = @"decline.incompatibleTransport";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineNearby = @"decline.nearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineNoAnswer = @"decline.noAnswer";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteDeclineUser = @"decline.user";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteFail = @"fail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteInitiate = @"initiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteInitiateNearby = @"initiate.nearby";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterInviteUninvite = @"uninvite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyAdamID = @"adamID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyBundleID = @"bundleID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyButton = @"button";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyChiclet = @"chiclet";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyCount = @"count";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyEventType = @"eventType";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyFriendCount = @"friendCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyFriendsPlayedThisGame = @"friendsPlayedThisGame";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyInboxFriendRequestCount = @"inboxFriendRequestCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyInviteeCount = @"inviteeCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyReplayCount = @"replayCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyScoreRank = @"scoreRank";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterKeyTimeSpan = @"timeSpan";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchAdd = @"add";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchAddHosted = @"addHosted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchCancel = @"cancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchConnect = @"connect";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchConnectionFail = @"connectionFail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchDisconnect = @"disconnect";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchFail = @"fail";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchFind = @"find";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchFindHosted = @"findHosted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchQuery = @"query";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchQueryGroup = @"queryGroup";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchQueryQueue = @"queryQueue";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMatchVoiceChatInitilized = @"voiceChatInit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterMultiplayerActivityTopic = @"xp_amp_gc_maf";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingAvatarDeleted = @"AvatarDeleted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingAvatarEditingCancelled = @"AvatarEditingCancelled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingAvatarTapped = @"AvatarTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingAvatarUpdated = @"AvatarUpdated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingCompleted = @"Completed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentAccepted = @"ContactsIntegrationConsentAccepted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentBack = @"ContactsIntegrationConsentBack";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentDisplayed = @"ContactsIntegrationConsentImpression";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentOptInNavigated = @"ContactsIntegrationConsentOptInNavigated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentOptOutNavigated = @"ContactsIntegrationConsentOptOutNavigated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentServerError = @"ContactsIntegrationConsentServerError";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingContactsIntegrationConsentSkipped = @"ContactsIntegrationConsentSkipped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingDefaultNicknameChanged = @"DefaultNicknameChanged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingDuration = @"Duration";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingErrorUpdatingAvatar = @"ErrorWhileUpdatingAvatar";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingFriendSuggestionsAcknowledged = @"FriendSuggestionsAcknowledged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingNicknameEditingCancelled = @"NicknameEditingCancelled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingNicknameTapped = @"NicknameTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingNicknameUpdatedSuccessfully = @"NicknameUpdated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingNotNowPressed = @"NotNowPressed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPersonalizationAcknowledged = @"PersonalizationAcknowledged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPersonalizationDismissed = @"PersonalizationDismissed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPersonalizationImpression = @"PersonalizationImpression";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPersonalizationNavigated = @"PersonalizationNavigated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPrivacyAcknowledged = @"PrivacyAcknowledged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingPrivacyLinkTapped = @"PrivacyLinkTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingSignOutCanceled = @"SignOutCanceled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingSignOutTapped = @"SignOutTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingSignedOut = @"SignedOut";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingTerminated = @"Terminated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingWelcomeImpression = @"WelcomeImpression";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingWelcomeNavigated = @"WelcomeNavigated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingWhatsNewImpression = @"WhatsNewImpression";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterOnboardingWhatsNewNavigated = @"WhatsNewNavigated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationAuthKitInvocation = @"AuthKitInvocation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationDRMResponseTime = @"DRMResponseTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationDeviceOffline = @"DeviceOffline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationElapsedTime = @"ElapsedTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationElapsedTimeWithUI = @"ElapsedTimeWithUI";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationFailure = @"Failure";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationGreenBuddyInvocation = @"GreenBuddyInvocation";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationLoginCancel = @"LoginCancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationPlayerAuthenticated = @"PlayerAuthenticated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPlayerAuthenticationStart = @"Start";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountAll = @"all";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountChallengeCompleted = @"challenge.completed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountChallengeReceived = @"challenge.received";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountInviteAccept = @"invite.accept";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountInviteCancel = @"invite.cancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountInviteDecline = @"invite.decline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountInviteInitiate = @"invite.initiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountMatchmaking = @"matchmaking";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountProfileUpdate = @"profileUpdate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountRelay = @"pushCount.relay";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountSessions = @"session";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountSessionsInvite = @"session.invite";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountSessionsMessage = @"session.message";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBased = @"turnBased";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedClear = @"turnBased.clear";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedCompleted = @"turnBased.completed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedExchangeCanceled = @"turnBased.exchangeCanceled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedExchangeCompleted = @"turnBased.exchangeCompleted";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedExchangeRequested = @"turnBased.exchangedRequested";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedInitiate = @"turnBased.initiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedMatchChanged = @"turnBased.matchChanged";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedReminder = @"turnBased.reminder";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedTurn = @"turnBased.turn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterPushCountTurnBasedTurnCount = @"turnBased.turnCount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterRelayCancel = @"cancel";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterRelayInitiate = @"initiate";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterRelayUpdate = @"update";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsFriendList = @"GKSettingsFriendList";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsFriendListLoadTime = @"GKSettingsFriendListLoadTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsGameCenterProfile = @"GKSettingsGameCenterProfile";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsProfilePrivacy = @"GKSettingsProfilePrivacy";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsProfilePrivacyFrom = @"GKSettingsProfilePrivacyFrom";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsProfilePrivacyTo = @"GKSettingsProfilePrivacyTo";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterSettingsRemoveFriend = @"GKSettingsRemoveFriend";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedAccept = @"accept";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedDecline = @"decline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedMatchAccept = @"matchAccept";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedMatchDecline = @"matchDecline";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedMatchFind = @"matchFind";
GAMECENTERFOUNDATION_EXPORT NSString * const GKReporterTurnBasedShowMatch = @"showMatch";
GAMECENTERFOUNDATION_EXPORT NSString * const GKRequestStatusKey = @"status";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSandboxedKey = @"sandboxed";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSavedGameDocumentConflictStateChangedNotification = @"GKSavedGameDocumentConflictStateChangedNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSavedGameDocumentModifiedNotification = @"GKSavedGameDocumentModifiedNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKScoresThrottleThreshold = @"gk-scores-throttle-threshold";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSenderTappedViewPlayerProfileButton = @"GKSenderTappedViewPlayerProfileButton";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerErrorDomain = @"GKServerErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerHostedKey = @"server-based";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerPlatformStringMacOS = @"macos";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerPlatformStringTVOS = @"appletvos";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerPlatformStringWatchOS = @"watchos";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerPlatformStringiOS = @"ios";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerPlatformStringxrOS = @"xros";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServerStatusCode = @"GKServerStatusCode";
GAMECENTERFOUNDATION_EXPORT NSString * const GKServiceLastUpdateTimestamp = @"last-updated";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSessionErrorDomain = @"com.apple.gamekit.GKSessionErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSessionRateLimiting = @"gk-gksession-rate-limiting";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSetMatchRequestRecipientsNotification = @"GKSetMatchRequestRecipientsNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSetupAccountURLKey = @"gk-account-create-page-v2";
GAMECENTERFOUNDATION_EXPORT NSString * const GKShimGameServicesIntegrationTests = @"com.apple.ShimGameServicesIntegrationTests.xctrunner";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSignInBannerCooldown = @"gk-banner-signin-cooldown-seconds";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSignInBannerEnabled = @"gk-banner-signin-enabled";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSignInBannerInitialLimit = @"gk-banner-signin-initial-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSignInBannerLimit = @"gk-banner-signin-limit";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSignInBannerMinTimeBetween = @"gk-banner-signin-min-time-between-seconds";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSpecialActivityTypeAddFriends = @"ADD_FRIENDS";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSpringboardIdentifier = @"com.apple.springboard";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSuggestedTransportVersionKey = @"suggested-transport-version";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSuggestedTransportVersionPushShortKey = @"stv";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSupportedTransportVersionsKey = @"supported-transport-versions";
GAMECENTERFOUNDATION_EXPORT NSString * const GKSupportsMultiplayerActivities = @"supports-multiplayer-activities";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTTRBulletinKeyRadarID = @"radar-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTTRBulletinKeyRequesterPlayerAlias = @"requester-alias";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTTRBulletinKeySubtitle = @"subtitle";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTTRBulletinKeyType = @"ttr-type";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTTRBulletinKeyURL = @"ttr-url";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTVAppStoreIdentifier = @"com.apple.TVAppStore";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTVAppStoreTopShelfExtensionIdentifier = @"com.apple.TVAppStore.AppStoreTopShelfExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTVSettingsIdentifier = @"com.apple.TVSettings";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTeamPlayerIDKey = @"team-scoped-player-id";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTotalInviteReceivedTime = @"GKTotalInviteReceivedTime";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportAddedGameParticipantsKey = @"addedGameParticipants";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportAddedLobbyParticipantsKey = @"addedLobbyParticipants";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportPlayerIDKey = @"pid";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportPlayerTokenMapKey = @"ptm";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportPseudonymKey = @"ps";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportRemovedGameParticipantsKey = @"removedGameParticipants";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTransportRemovedLobbyParticipantsKey = @"removedLobbyParticipants";
GAMECENTERFOUNDATION_EXPORT NSString * const GKTurnBasedMatchmakerExtensionIdentifier = @"com.apple.GameCenterUI.GameCenterTurnBasedMatchmakerExtension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentAcceptFriendRequest = @"acceptFriendRequest";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentChangePassword = @"changePassword";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentCreateAccount = @"createAccount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentEditAccount = @"editAccount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentFriendRequest = @"friendRequest";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentFriends = @"friends";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentGame = @"game";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentGameCenterScheme = @"gamecenter";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentGames = @"games";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHTTPSScheme = @"https";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHTTPScheme = @"http";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHostProduction = @"static.gc.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHostTD1Internal = @"td1.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHostTD2Internal = @"td2.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHostTD3Internal = @"td3.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentHostTD4Internal = @"td4.apple.com";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentITMSGCSScheme = @"itms-gcs";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentITMSGCScheme = @"itms-gc";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentMe = @"me";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentPlayer = @"player";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentRecommendations = @"recommendations";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentRequests = @"requests";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentSignIn = @"signIn";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentStore = @"games/store";
GAMECENTERFOUNDATION_EXPORT NSString * const GKURLComponentVerifyAccount = @"verifyAccount";
GAMECENTERFOUNDATION_EXPORT NSString * const GKUnderageKey = @"is-child";
GAMECENTERFOUNDATION_EXPORT NSString * const GKUnknownPlayerID = @"UnknownID";
GAMECENTERFOUNDATION_EXPORT NSString * const GKUpdateGameInviteNotification = @"GKUpdateGameInviteNotification";
GAMECENTERFOUNDATION_EXPORT NSString * const GKVerifiedKey = @"verified";
GAMECENTERFOUNDATION_EXPORT NSString * const GKViewFriendListButtonTapped = @"GKViewFriendListButtonTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKViewFriendProfileButtonTapped = @"GKViewFriendProfileButtonTapped";
GAMECENTERFOUNDATION_EXPORT NSString * const GKVoiceChatServiceErrorDomain = @"GKVoiceChatServiceErrorDomain";
GAMECENTERFOUNDATION_EXPORT NSString * const GKWidgetExtensionIdentifier = @"com.apple.gamecenter.widgets.extension";
GAMECENTERFOUNDATION_EXPORT NSString * const GKWidgetIdentifier = @"com.apple.gamecenter.widgets";
GAMECENTERFOUNDATION_EXPORT NSString * const GKXCTestInternalAngel = @"com.apple.internal.xctestinternalangel";
GAMECENTERFOUNDATION_EXPORT NSString * const kGKArgumentIndexesCopied = @"kGKArgumentIndexesCopied";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define GAMECENTERFOUNDATION_STUB_FN(fn) GAMECENTERFOUNDATION_EXPORT void *fn(void) { return NULL; }
GAMECENTERFOUNDATION_STUB_FN(GKAbsoluteTimeAsWhenString)
GAMECENTERFOUNDATION_STUB_FN(GKAbsoluteTimeAsWhenStringWithOptions)
GAMECENTERFOUNDATION_STUB_FN(GKApplicationLinkedOnOrAfter)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicCompareAndSwap32)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicCompareAndSwap32Barrier)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicCompareAndSwapPtrBarrier)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicDecrement32)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicDecrement32Barrier)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicIncrement32)
GAMECENTERFOUNDATION_STUB_FN(GKAtomicIncrement32Barrier)
GAMECENTERFOUNDATION_STUB_FN(GKAvatarSubdirectoryNameForPlayerID)
GAMECENTERFOUNDATION_STUB_FN(GKCopyLocalizedApplicationNameForDisplayIdentifier)
GAMECENTERFOUNDATION_STUB_FN(GKCurrentTimestamp)
GAMECENTERFOUNDATION_STUB_FN(GKDateAsWhenString)
GAMECENTERFOUNDATION_STUB_FN(GKFormatNetworkStringWithArguments)
GAMECENTERFOUNDATION_STUB_FN(GKFormattedStringFromInteger)
GAMECENTERFOUNDATION_STUB_FN(GKFormattedStringFromPercentInteger)
GAMECENTERFOUNDATION_STUB_FN(GKFormattedStringWithGroupingFromInteger)
GAMECENTERFOUNDATION_STUB_FN(GKFrameworkVersionDescription)
GAMECENTERFOUNDATION_STUB_FN(GKGameCenterFoundationBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGameCenterNotificationsBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGameCenterUICoreFrameworkBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGameCenterUIFrameworkBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGameCenterUIServiceBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGameKitBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGamePlatformFromDyldPlatform)
GAMECENTERFOUNDATION_STUB_FN(GKGetBundlePathForIdentifier)
GAMECENTERFOUNDATION_STUB_FN(GKGetLocalizedStringFromTableInBundle)
GAMECENTERFOUNDATION_STUB_FN(GKGetPreferredLanguage)
GAMECENTERFOUNDATION_STUB_FN(GKGetProtocolVersionString)
GAMECENTERFOUNDATION_STUB_FN(GKImageCachePathForSubdirectoryAndFilename)
GAMECENTERFOUNDATION_STUB_FN(GKImageCachePathForURL)
GAMECENTERFOUNDATION_STUB_FN(GKImageCacheRoot)
GAMECENTERFOUNDATION_STUB_FN(GKImageURLKeyForSize)
GAMECENTERFOUNDATION_STUB_FN(GKImageURLKeyForSizeAndScale)
GAMECENTERFOUNDATION_STUB_FN(GKInsecureCacheRoot)
GAMECENTERFOUNDATION_STUB_FN(GKOSLoggers)
GAMECENTERFOUNDATION_STUB_FN(GKRefreshDataTypeAsString)
GAMECENTERFOUNDATION_STUB_FN(GKSetPreferredLanguage)
GAMECENTERFOUNDATION_STUB_FN(GKStackTraceWithFrameLimit)
GAMECENTERFOUNDATION_STUB_FN(GKStashStackTrace)
GAMECENTERFOUNDATION_STUB_FN(GKStashedStackTrace)
GAMECENTERFOUNDATION_STUB_FN(GKSupportDataRoot)
GAMECENTERFOUNDATION_STUB_FN(GKSupportLogRoot)
GAMECENTERFOUNDATION_STUB_FN(GKSupportsFriendingViaPushForIDS)
GAMECENTERFOUNDATION_STUB_FN(GKTurnBasedGameDataCacheRoot)
GAMECENTERFOUNDATION_STUB_FN(GKUISetRemote)
GAMECENTERFOUNDATION_STUB_FN(GKUniqueTestCachePath)
GAMECENTERFOUNDATION_STUB_FN(_gkBeautifyVariableName)
GAMECENTERFOUNDATION_STUB_FN(_gkMarkFileAsPurgeable)
GAMECENTERFOUNDATION_STUB_FN(_gkTabStringForTabLevel)
GAMECENTERFOUNDATION_STUB_FN(_gkUnicodifyDescription)
GAMECENTERFOUNDATION_STUB_FN(_hash)
GAMECENTERFOUNDATION_STUB_FN(gkEnsureDirectory)
GAMECENTERFOUNDATION_STUB_FN(gk_dispatch_as_group)
GAMECENTERFOUNDATION_STUB_FN(gk_dispatch_debounce)
GAMECENTERFOUNDATION_STUB_FN(gk_dispatch_group_do)
GAMECENTERFOUNDATION_STUB_FN(headerChecksum)
GAMECENTERFOUNDATION_STUB_FN(packetTypeFromMode)
#undef GAMECENTERFOUNDATION_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
GAMECENTERFOUNDATION_EXPORT const double GKExchangeTimeoutDefault = 604800.0;
GAMECENTERFOUNDATION_EXPORT const double GKExchangeTimeoutNone = 0.0;
GAMECENTERFOUNDATION_EXPORT const void *GKMultiplayerCancelTimeDelayInSeconds = NULL;
GAMECENTERFOUNDATION_EXPORT const void *GKPushFriendsAuthorizationStatusAuthorized = NULL;
GAMECENTERFOUNDATION_EXPORT const void *GKPushFriendsAuthorizationStatusDenied = NULL;
GAMECENTERFOUNDATION_EXPORT const void *GKPushFriendsAuthorizationStatusNotDetermined = NULL;
GAMECENTERFOUNDATION_EXPORT const void *GKPushFriendsAuthorizationStatusRemoved = NULL;
GAMECENTERFOUNDATION_EXPORT const double GKTurnTimeoutDefault = 604800.0;
GAMECENTERFOUNDATION_EXPORT const double GKTurnTimeoutNone = 0.0;
GAMECENTERFOUNDATION_EXPORT const void *_GKIsRemoteUI = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKAccount = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKAccountError = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKActivityFeed = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKCache = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKCollectionView = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKContacts = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKDaemon = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKDeveloper = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKDispatch = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKError = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKFastSync = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKFriending = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKGeneral = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKHTTP = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKHosted = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKLRUCache = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKLibrary = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKMatch = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKOnboarding = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKPerf = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKReactions = NULL;
GAMECENTERFOUNDATION_EXPORT const void *os_log_GKTrace = NULL;
GAMECENTERFOUNDATION_EXPORT const void *sOSLogCategories = NULL;

static inline void GameCenterFoundationForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define GAMECENTERFOUNDATION_FWD_CLASS(Cls) \
	GAMECENTERFOUNDATION_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { GameCenterFoundationForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { GameCenterFoundationForwardInvocation(self, inv); } \
	@end

GAMECENTERFOUNDATION_FWD_CLASS(DefaultGKViceroyNATObserver)
GAMECENTERFOUNDATION_FWD_CLASS(DefaultGKVoiceChatService)
GAMECENTERFOUNDATION_FWD_CLASS(GKAPIReporter)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementDescription)
GAMECENTERFOUNDATION_FWD_CLASS(GKActivity)
GAMECENTERFOUNDATION_FWD_CLASS(GKApplicationNotificationNames)
GAMECENTERFOUNDATION_FWD_CLASS(GKApplicationProxy)
GAMECENTERFOUNDATION_FWD_CLASS(GKApplicationWorkspace)
GAMECENTERFOUNDATION_FWD_CLASS(GKAuthenticationMachine)
GAMECENTERFOUNDATION_FWD_CLASS(GKBasePlayer)
GAMECENTERFOUNDATION_FWD_CLASS(GKChallenge)
GAMECENTERFOUNDATION_FWD_CLASS(GKChallengeEventHandler)
GAMECENTERFOUNDATION_FWD_CLASS(GKClientPreferencesSupport)
GAMECENTERFOUNDATION_FWD_CLASS(GKCompositeTransport)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactsIntegrationUserSettings)
GAMECENTERFOUNDATION_FWD_CLASS(GKContentPropertyList)
GAMECENTERFOUNDATION_FWD_CLASS(GKCredentialRenewalInfo)
GAMECENTERFOUNDATION_FWD_CLASS(GKDevice)
GAMECENTERFOUNDATION_FWD_CLASS(GKDispatchGroup)
GAMECENTERFOUNDATION_FWD_CLASS(GKEntitledContextProvider)
GAMECENTERFOUNDATION_FWD_CLASS(GKEventEmitter)
GAMECENTERFOUNDATION_FWD_CLASS(GKFastSyncTransport)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendInviteActivityEvent)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendRequestURLModel)
GAMECENTERFOUNDATION_FWD_CLASS(GKGame)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameActivityEventHandler)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameMatch)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameModeBannerConfig)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameSession)
GAMECENTERFOUNDATION_FWD_CLASS(GKImageRestrictions)
GAMECENTERFOUNDATION_FWD_CLASS(GKInternalRepresentation)
GAMECENTERFOUNDATION_FWD_CLASS(GKInvite)
GAMECENTERFOUNDATION_FWD_CLASS(GKInviteMessageSupport)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboard)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardEntry)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardScore)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardScoreRequest)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardSet)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardSummary)
GAMECENTERFOUNDATION_FWD_CLASS(GKLimitedPresentationConfig)
GAMECENTERFOUNDATION_FWD_CLASS(GKLimitedPresentationContext)
GAMECENTERFOUNDATION_FWD_CLASS(GKLimitedPresentationManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatch)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchBackgroundAssertionManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchEvent)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchEventQueue)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchPacket)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchedPlayers)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchmaker)
GAMECENTERFOUNDATION_FWD_CLASS(GKMetricsReportingSessionDelegate)
GAMECENTERFOUNDATION_FWD_CLASS(GKMultiplayerActivityReporter)
GAMECENTERFOUNDATION_FWD_CLASS(GKMultiplayerDaemonProxyHelper)
GAMECENTERFOUNDATION_FWD_CLASS(GKNearbyDevice)
GAMECENTERFOUNDATION_FWD_CLASS(GKObserverTrampoline)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerCredentialController)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerInternalOnboarding)
GAMECENTERFOUNDATION_FWD_CLASS(GKPreferences)
GAMECENTERFOUNDATION_FWD_CLASS(GKPrivacyContentVersion)
GAMECENTERFOUNDATION_FWD_CLASS(GKReachability)
GAMECENTERFOUNDATION_FWD_CLASS(GKRecoveryAttempter)
GAMECENTERFOUNDATION_FWD_CLASS(GKRecurrenceRule)
GAMECENTERFOUNDATION_FWD_CLASS(GKReporter)
GAMECENTERFOUNDATION_FWD_CLASS(GKRequestIdentifier)
GAMECENTERFOUNDATION_FWD_CLASS(GKSaveAccountResult)
GAMECENTERFOUNDATION_FWD_CLASS(GKSavedGame)
GAMECENTERFOUNDATION_FWD_CLASS(GKSavedGameDocument)
GAMECENTERFOUNDATION_FWD_CLASS(GKSavedGameManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKScopedIdManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKScore)
GAMECENTERFOUNDATION_FWD_CLASS(GKScoreParser)
GAMECENTERFOUNDATION_FWD_CLASS(GKServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKServiceProxy)
GAMECENTERFOUNDATION_FWD_CLASS(GKSession)
GAMECENTERFOUNDATION_FWD_CLASS(GKSignInOriginManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKSignInVisibilityConfig)
GAMECENTERFOUNDATION_FWD_CLASS(GKSignInVisibilityManager)
GAMECENTERFOUNDATION_FWD_CLASS(GKTextModerator)
GAMECENTERFOUNDATION_FWD_CLASS(GKThreadsafeDictionary)
GAMECENTERFOUNDATION_FWD_CLASS(GKTransportMonitor)
GAMECENTERFOUNDATION_FWD_CLASS(GKTransportMonitorPlayerStat)
GAMECENTERFOUNDATION_FWD_CLASS(GKTransportMonitorStat)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedEventHandler)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedExchange)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedExchangeReply)
GAMECENTERFOUNDATION_FWD_CLASS(GKUpdateGroup)
GAMECENTERFOUNDATION_FWD_CLASS(GKUpdateGroupNotifier)
GAMECENTERFOUNDATION_FWD_CLASS(GKUtils)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyBluetoothSupport)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyLeaderElector)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyNATConfiguration)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyNATObserverFactory)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyNATTypeHelper)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyNearbyDiscovery)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyRelay)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyTransport)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyVoiceChat)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroyVoiceChatServiceFactory)
GAMECENTERFOUNDATION_FWD_CLASS(GKVoiceChat)
GAMECENTERFOUNDATION_FWD_CLASS(GKVoiceChatService)
GAMECENTERFOUNDATION_FWD_CLASS(NoopGKViceroyNATObserver)
GAMECENTERFOUNDATION_FWD_CLASS(NoopGKVoiceChatService)
GAMECENTERFOUNDATION_FWD_CLASS(_GKStateMachine)
GAMECENTERFOUNDATION_FWD_CLASS(_GKURLRequestDictionaryKey)
GAMECENTERFOUNDATION_FWD_CLASS(_TtC20GameCenterFoundation19GCFLocalizedStrings)
GAMECENTERFOUNDATION_FWD_CLASS(_TtC20GameCenterFoundation22ExponentialBackoffTask)
GAMECENTERFOUNDATION_FWD_CLASS(_TtC20GameCenterFoundation22GKGroupActivityManager)
GAMECENTERFOUNDATION_FWD_CLASS(_TtC20GameCenterFoundation23GCFLocalizedStringsDict)
GAMECENTERFOUNDATION_FWD_CLASS(_TtC20GameCenterFoundation23GKDaemonProxySignposter)
GAMECENTERFOUNDATION_FWD_CLASS(GKAccountServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKAccountServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementChallenge)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementThatAFriendHasInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAppMetadata)
GAMECENTERFOUNDATION_FWD_CLASS(GKArtworkMetadata)
GAMECENTERFOUNDATION_FWD_CLASS(GKAuthenticateCredential)
GAMECENTERFOUNDATION_FWD_CLASS(GKAuthenticateResponse)
GAMECENTERFOUNDATION_FWD_CLASS(GKAvatarArtwork)
GAMECENTERFOUNDATION_FWD_CLASS(GKBaseLeaderboardChallengeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKBulletinServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKBulletinServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKChallengeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKChallengeServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKChallengeServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKClientInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKCloudPlayer)
GAMECENTERFOUNDATION_FWD_CLASS(GKCompatibilityEntryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKConcernInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactRelationshipResult)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactsIntegrationCohortState)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactsIntegrationControllerSettings)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactsIntegrationIDSUpdateIntervalState)
GAMECENTERFOUNDATION_FWD_CLASS(GKContactsIntegrationState)
GAMECENTERFOUNDATION_FWD_CLASS(GKDaemonInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKDaemonProxy)
GAMECENTERFOUNDATION_FWD_CLASS(GKDelayOperation)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendActivityInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendCodeDetailInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameDescriptor)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameGenre)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameHighlightInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameKitDirectoryServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameRecord)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameSettingsInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameStatServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameStatServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameSummaryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKInstallMetadata)
GAMECENTERFOUNDATION_FWD_CLASS(GKInviteAcceptResponse)
GAMECENTERFOUNDATION_FWD_CLASS(GKInviteInitiateResponse)
GAMECENTERFOUNDATION_FWD_CLASS(GKInviteInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeActivePageInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeBundleAndCountInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeComparisonInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeCompletedSummaryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeDetailsPageInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInviteInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInvitePageInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInviteStatusInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInviteeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInviteeStatusInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeParticipantInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeParticipantSummaryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengePlayerAndCountInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeSummaryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeWinComparisonInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeWinComparisonPageInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardEntryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardScorePlayersRequest)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardScoreRangeRequest)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardSetInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardSummaryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLocalizedAchievementDescription)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchRequestInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKMatchResponse)
GAMECENTERFOUNDATION_FWD_CLASS(GKMessageInboxEntryInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKMultiplayerGroupInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKMultiplayerServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKMultiplayerServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKOperationQueue)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityItemInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipBase)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipIcon)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipLeaderboardScore)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationships)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivitySectionInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivitySpecialItemInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerCredential)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerEmailInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKProfileServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKProfileServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKRecentMatchInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKScopedIDs)
GAMECENTERFOUNDATION_FWD_CLASS(GKScoreChallenge)
GAMECENTERFOUNDATION_FWD_CLASS(GKScoreInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKSupportedTransport)
GAMECENTERFOUNDATION_FWD_CLASS(GKTTRLogRequestInfo)
GAMECENTERFOUNDATION_FWD_CLASS(GKTTRMultiplayerParticipant)
GAMECENTERFOUNDATION_FWD_CLASS(GKTransportContext)
GAMECENTERFOUNDATION_FWD_CLASS(GKTransportParticipant)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedExchangeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedExchangeReplyInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedMatchInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedParticipantInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKTurnBasedServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKUpdateInviteInfo)
GAMECENTERFOUNDATION_FWD_CLASS(GKUtilityServiceInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKUtilityServicePrivateInterface)
GAMECENTERFOUNDATION_FWD_CLASS(GKViceroySession)
GAMECENTERFOUNDATION_FWD_CLASS(_GKIncompletePlayer)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementChallengeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementDescriptionInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAchievementLeaderboardScoreRangeRequest)
GAMECENTERFOUNDATION_FWD_CLASS(GKAnonymousGuestPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFamiliarPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeDetailsInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipAchievement)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipGame)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipLeaderboard)
GAMECENTERFOUNDATION_FWD_CLASS(GKPlayerActivityRelationshipPlayer)
GAMECENTERFOUNDATION_FWD_CLASS(GKScoreChallengeInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKSpecialPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAnonymousPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKAutomatchPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendRecommendationInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKFriendRequestInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKGameRecordInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLeaderboardChallengeActiveInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKUnknownPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKLocalPlayerInternal)
GAMECENTERFOUNDATION_FWD_CLASS(GKUnauthenticatedPlayerInternal)

#undef GAMECENTERFOUNDATION_FWD_CLASS
