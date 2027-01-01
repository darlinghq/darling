/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <WatchListKit/WatchListKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "WatchListKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

WATCHLISTKIT_EXPORT NSString * const TVASTVAppGroupSharedContainer = @"group.tvappservices.container";
WATCHLISTKIT_EXPORT NSString * const TVAppExtensionBundleID = @"com.apple.VideosUI.TVAppExtension";
WATCHLISTKIT_EXPORT NSString * const TVProductPageExtensionBundleID = @"com.apple.VideosUI.TVProductPageExtension";
WATCHLISTKIT_EXPORT NSString * const VideosAppAppearanceOptionDark = @"DarkAppearanceOption";
WATCHLISTKIT_EXPORT NSString * const VideosAppAppearanceOptionLight = @"LightAppearanceOption";
WATCHLISTKIT_EXPORT NSString * const VideosAppAppearanceOptionSystem = @"SystemAppearanceOption";
WATCHLISTKIT_EXPORT NSString * const VideosDownloadQualityValueBestQuality = @"BestQualityDownload";
WATCHLISTKIT_EXPORT NSString * const VideosDownloadQualityValueGoodQuality = @"GoodQualityDownload";
WATCHLISTKIT_EXPORT NSString * const VideosLanguagesAutoSentinelValue = @"AUTO_SENTINEL_VALUE";
WATCHLISTKIT_EXPORT NSString * const VideosPlaybackQualityValueBestQuality = @"BestQuality";
WATCHLISTKIT_EXPORT NSString * const VideosPlaybackQualityValueGoodQuality = @"GoodQuality";
WATCHLISTKIT_EXPORT NSString * const VideosPreferencesDomain = @"com.apple.videos-preferences";
WATCHLISTKIT_EXPORT NSString * const WLKAccountMonitorAccountDidChange = @"WLKAccountMonitorAccountDidChange";
WATCHLISTKIT_EXPORT NSString * const WLKAccountMontiorStoreFrontDidChange = @"WLKAccountMontiorStoreFrontDidChange";
WATCHLISTKIT_EXPORT NSString * const WLKAddToUpNextRequestErrorDomain = @"WLKAddToUpNextRequestErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKAppInstallerErrorDomain = @"WLKAppInstallerErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryDidChangeNotification = @"WLKAppLibraryDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryDidChangeNotificationInstalledChangesKey = @"InstalledChanges";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryDidChangeNotificationSubscribedChangesKey = @"SubscribedChanges";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryDidChangeNotificationSubscriptionInfoChangesKey = @"SubscriptionInfoChanges";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryDidChangeNotificationTestChangesKey = @"TestChanges";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryKeyInstalled = @"Installed";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryKeyNonConforming = @"NonConforming";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryKeySubscribed = @"Subscribed";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryKeySubscriptionInfo = @"SubscriptionInfo";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryKeyTest = @"Test";
WATCHLISTKIT_EXPORT NSString * const WLKAppLibraryTVAppDidInstallNotification = @"WLKAppLibraryTVAppDidInstallNotification";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyBundleIdentifier = @"WLKAppProxy.bundleIdentifier";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyIsAppStoreVendable = @"WLKAppProxy.isAppStoreVendable";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyIsBeta = @"WLKAppProxy.isBeta";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyIsEntitled = @"WLKAppProxy.isEntitled";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyIsSystem = @"WLKAppProxy.isSystem";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyItemID = @"WLKAppProxy.itemID";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeySubscriptionInfo = @"WLKAppProxy.subscriptionInfo";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeySupportsTVApp = @"WLKAppProxy.supportsTVApp";
WATCHLISTKIT_EXPORT NSString * const WLKAppProxyKeyVersion = @"WLKAppProxy.version";
WATCHLISTKIT_EXPORT NSString * const WLKArrayAdditionsKey = @"additions";
WATCHLISTKIT_EXPORT NSString * const WLKArrayDeletionsKey = @"deletions";
WATCHLISTKIT_EXPORT NSString * const WLKAutoPlayIsWaitingForConnectionCacheStatusKey = @"auto-play-is-waiting-for-connection-status";
WATCHLISTKIT_EXPORT NSString * const WLKAutoPlayNextEpisodeCacheStatusKey = @"auto-play-next-episode-status";
WATCHLISTKIT_EXPORT NSString * const WLKAutoPlayRecommendedItemsCacheStatusKey = @"auto-play-recommended-items-status";
WATCHLISTKIT_EXPORT NSString * const WLKBackgroundUpdateRequestedNotification = @"WLKBackgroundUpdateRequestedNotification";
WATCHLISTKIT_EXPORT NSString * const WLKCanonicalContainerResponseSeasonKeySeasonID = @"seasonId";
WATCHLISTKIT_EXPORT NSString * const WLKCanonicalContainerResponseSeasonKeyiTunesID = @"itunesSeasonId";
WATCHLISTKIT_EXPORT NSString * const WLKCanonicalPlayablesRequestProfileSheet = @"sheet";
WATCHLISTKIT_EXPORT NSString * const WLKChannelDetailsKeyRateLimitBurstKey = @"burst";
WATCHLISTKIT_EXPORT NSString * const WLKChannelDetailsKeyRateLimitRateKey = @"rate";
WATCHLISTKIT_EXPORT NSString * const WLKChannelUtilitiesChannelIDiTunes = @"tvs.sbd.9001";
WATCHLISTKIT_EXPORT NSString * const WLKChannelsRequestOperationEndpoint = @"channels";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationDidChangeNotification = @"WLKServerConfigurationDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyActiveUser = @"activeUser";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyRRKVP = @"rrkvp";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyRoot = @"storedConfig";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyTimestamp = @"storedConfigTimestamp";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyUTSC = @"utsc";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationStorageKeyVPPAState = @"vppaState";
WATCHLISTKIT_EXPORT NSString * const WLKConfigurationUTSKDidChangeNotification = @"WLKServerConfigurationUTSKDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKContinueWatchingRequestDidCompleteNotification = @"WLKContinueWatchingRequestDidCompleteNotification";
WATCHLISTKIT_EXPORT NSString * const WLKDefaultsDomain = @"com.apple.WatchListKit";
WATCHLISTKIT_EXPORT NSString * const WLKDidReportPlaybackDistributedNotification = @"com.apple.WatchListKit.DidReportPlayback";
WATCHLISTKIT_EXPORT NSString * const WLKDidReportPlaybackDistributedNotificationUserInfoDataKey = @"DataString";
WATCHLISTKIT_EXPORT NSString * const WLKEntitlementPlaybackReport = @"com.apple.watchlist.private.playback-report";
WATCHLISTKIT_EXPORT NSString * const WLKEntitlementSuppression = @"com.apple.watchlist.private.suppression";
WATCHLISTKIT_EXPORT NSString * const WLKEntitlementWatchList = @"com.apple.watchlist.private";
WATCHLISTKIT_EXPORT NSString * const WLKErrorCodeCancelledDescription = @"cancelled";
WATCHLISTKIT_EXPORT NSString * const WLKErrorDomain = @"WLKErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKGDPRPrivacyIdentifier = @"com.apple.onboarding.tvapp";
WATCHLISTKIT_EXPORT NSString * const WLKHeaderKeyCorrelationKey = @"x-apple-jingle-correlation-key";
WATCHLISTKIT_EXPORT NSString * const WLKHeaderKeyResponseTime = @"x-apple-response-time";
WATCHLISTKIT_EXPORT NSString * const WLKLocationKeyLatitude = @"reducedPrecisionLatitudeString";
WATCHLISTKIT_EXPORT NSString * const WLKLocationKeyLongitude = @"reducedPrecisionLongitudeString";
WATCHLISTKIT_EXPORT NSString * const WLKLocationKeySecondsSinceEpoch = @"secondsSinceEpoch";
WATCHLISTKIT_EXPORT NSString * const WLKLocationManagerAuthorizationStatusDidChangeNotification = @"WLKLocationManagerAuthorizationStatusDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKLocationManagerLocationDidChangeNotification = @"WLKLocationManagerLocationDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKLocationManagerNotificationUserInfoStatusKey = @"status";
WATCHLISTKIT_EXPORT NSString * const WLKMediaAPIClientIdentifier = @"com.tv.videosui";
WATCHLISTKIT_EXPORT NSString * const WLKMediaAPIClientVersion = @"1";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyDetails = @"details";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyEventType = @"eventType";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyItscg = @"itscg";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyItsct = @"itsct";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyMarketingCampaignGroup = @"marketingCampaignGroup";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyMarketingCampaignToken = @"marketingCampaignToken";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyMetrics = @"metrics";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyNotificationId = @"notificationId";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsBadgeActionKeyNotificationType = @"notificationType";
WATCHLISTKIT_EXPORT NSString * const WLKMetricsNotificationsReportingTopic = @"xp_amp_notifications";
WATCHLISTKIT_EXPORT NSString * const WLKModelContextKeyCanonicalID = @"WLKModelContextKeyCanonicalID";
WATCHLISTKIT_EXPORT NSString * const WLKModelContextKeyChannels = @"WLKModelContextKeyChannels";
WATCHLISTKIT_EXPORT NSString * const WLKMovieClipAssetFlavorVideoHD1080p = @"1080pHdVideo";
WATCHLISTKIT_EXPORT NSString * const WLKMovieClipAssetFlavorVideoHD720p = @"720pHdVideo";
WATCHLISTKIT_EXPORT NSString * const WLKMovieClipAssetFlavorVideoSD = @"sdVideo";
WATCHLISTKIT_EXPORT NSString * const WLKMovieClipAssetFlavorVideoSD480p = @"sd480pVideo";
WATCHLISTKIT_EXPORT NSString * const WLKMySportsCacheFavoritesKey = @"my-sports-favorites";
WATCHLISTKIT_EXPORT NSString * const WLKMySportsCacheFavoritesLastModifiedDateKey = @"my-sports-favorites-last-modified-date";
WATCHLISTKIT_EXPORT NSString * const WLKMySportsCacheOnboardingStatusKey = @"my-sports-onboarding-status";
WATCHLISTKIT_EXPORT NSString * const WLKMySportsCacheOnboardingStatusLastModifiedDateKey = @"my-sports-onboarding-status-last-modified-date";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationActionMetricsDefaultsKey = @"actionMetrics";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationBadgeIdentifierDefaultsKey = @"badgeIdentifier";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationListOfODJBadges = @"listOfODJBadges";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsBadgingIdentifierDefaultValue = @"defaultTVAppBadgeId";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyActionMetrics = @"actionMetrics";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyActionURL = @"actionURL";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyAppearance = @"appearance";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyBannerOnly = @"bannerOnly";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyBody = @"body";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyButtonType = @"buttonType";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyCategory = @"category";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyExpirationDate = @"expirationDate";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyFooter = @"footer";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyIdentifier = @"identifier";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyImageData = @"imageData";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyInterruptionLevel = @"interruptionLevel";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyIsSession = @"isSession";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyMetrics = @"metrics";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyNotificationSubType = @"notificationSubType";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeySound = @"sound";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeySource = @"source";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeySymbolName = @"symbolName";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyThreadID = @"threadID";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyTimeout = @"timeout";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyTitle = @"title";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyType = @"type";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsKeyUserInfo = @"userInfo";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReason = @"reason";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonActivation = @"activation";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonDeclinedByUser = @"declinedByUser";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonDisabled = @"disabled";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonDismissed = @"dismissed";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonFailedToPresent = @"failedToPresent";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonInterrupted = @"interrupted";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonSession = @"session";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonSystemEvent = @"systemEvent";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsOnActionKeyReasonTimedOut = @"timedOut";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsSoundDefaultValue = @"default";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsSoundSilent = @"silent";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsUserDefaultsKeyBadgeIdentifiers = @"badgeIdentifiers";
WATCHLISTKIT_EXPORT NSString * const WLKNotificationsUserDefaultsKeyBadgingSystemMigrated = @"hasMigratedToNewBadgingSystem";
WATCHLISTKIT_EXPORT NSString * const WLKOfferManagerErrorDomain = @"WLKOfferManagerErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKOfferManagerKeyBadgeId = @"badgeId";
WATCHLISTKIT_EXPORT NSString * const WLKPlayablePunchoutUrlKeyOpen = @"open";
WATCHLISTKIT_EXPORT NSString * const WLKPlayablePunchoutUrlKeyPlay = @"play";
WATCHLISTKIT_EXPORT NSString * const WLKPostPlayAutoPlayErrorDomain = @"WLKPostPlayAutoPlayErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification = @"WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification";
WATCHLISTKIT_EXPORT NSString * const WLKPostPlayAutoPlayRecommendedItemsSettingChangedNotification = @"WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification";
WATCHLISTKIT_EXPORT NSString * const WLKPostPlayAutoPlaySettingChangedNotificationErrorKey = @"WLKPostPlayAutoPlaySettingChangedNotificationErrorKey";
WATCHLISTKIT_EXPORT NSString * const WLKPostPlayAutoPlaySettingChangedNotificationStatusKey = @"WLKPostPlayAutoPlaySettingChangedNotificationStatusKey";
WATCHLISTKIT_EXPORT NSString * const WLKPrewarmSubscriptionDataDidComplete = @"WLKPrewarmSubscriptionDataDidComplete";
WATCHLISTKIT_EXPORT NSString * const WLKPrewarmSubscriptionDataNotificationErrorKey = @"WLKPrewarmSubscriptionDataNotificationErrorKey";
WATCHLISTKIT_EXPORT NSString * const WLKReachabilityMonitorReachabilityDidChange = @"WLKReachabilityMonitorReachabilityDidChange";
WATCHLISTKIT_EXPORT NSString * const WLKReachabilityMonitorWifiDidChange = @"WLKReachabilityMonitorWifiDidChange";
WATCHLISTKIT_EXPORT NSString * const WLKRemoveFavoriteRequestErrorDomain = @"WLKAddFavoriteRequestErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKRestrictionsDidChangeNotification = @"WLKRestrictionsDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestContentTypeEpisode = @"Episode";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestContentTypeMovie = @"Movie";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestContentTypeSeason = @"Season";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestContentTypeShow = @"Show";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestOptionCanonicalID = @"canonicalId";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestOptionContentType = @"entityType";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestOptionLocale = @"locale";
WATCHLISTKIT_EXPORT NSString * const WLKSearchWatchListRequestOptionTitle = @"title";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyApplicationProperties = @"applicationProps";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyEnvironmentHash = @"environmentHash";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyExpirationDate = @"expirationDate";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFavoritesSyncEnabled = @"favoritesSyncEnabled";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeatures = @"featureEnablers";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesLOH = @"loh";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesNLSBubbleTip = @"naturalLanguageSearchEnabled";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesSeasonTitles = @"seasonTitles";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesSports = @"sports";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesSportsFavorites = @"sportsFavorites";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesTopShelf = @"topShelf";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyFeaturesUNW = @"unw";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyPlayActivityURL = @"activityRegistrationUrl";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRequiredKVPDefault = @"Default";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRequiredKVPURL = @"url";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRequiredKeyValuePairs = @"requiredRequestKeyValuePairs";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRequiredParamsType = @"requiredParamsType";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRequiredRequestKVPMap = @"requiredParamsMap";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyResponse = @"response";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyRoutes = @"routes";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeySearchReportConcern = @"searchReportConcernProps";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyUTSK = @"utsk";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyUTSKProperties = @"utskProps";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyUserProperties = @"userProps";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyVPPA = @"vppa";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyVPPASessionDurationV3 = @"sessionDurationInMillis";
WATCHLISTKIT_EXPORT NSString * const WLKServerConfigurationResponseKeyVPPAStateV3 = @"state";
WATCHLISTKIT_EXPORT NSString * const WLKServerRouteKeyRequiredKVPDefault = @"Default";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsClearPlayHistoryNotification = @"com.apple.TVWatchListSettings.clearPlayHistory";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsDidChangeNotification = @"WLKSettingsDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsPreferencesKeyLastSyncDate = @"WLKSettingsLastSyncDate";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyApps = @"watchListSettingsEntries";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsChannelID = @"searchBrandId";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsCreated = @"created";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsEnabled = @"enabled";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsExternalID = @"externalAccountId";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsModified = @"lastModified";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyAppsRemoveCmd = @"removeEntry";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyDeleteCmd = @"deleteHistory";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyForceUpdateCmd = @"forceUpdate";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyOptedIn = @"isOptedIn";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyResetAccountCmd = @"doResetAccount";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyToken = @"fromPushToken";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeyiOSMigrated = @"isIOSMigrated";
WATCHLISTKIT_EXPORT NSString * const WLKSettingsSyncObjectKeytvOSMigrated = @"isTvOSMigrated";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestContentTypeEpisode = @"Episode";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestContentTypeMovie = @"Movie";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestContentTypeSeason = @"Season";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestContentTypeShow = @"Show";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestOptionCanonicalID = @"canonicalId";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestOptionContentType = @"entityType";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestOptionLocale = @"locale";
WATCHLISTKIT_EXPORT NSString * const WLKSiriSearchRequestOptionTitle = @"title";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteErrorDomain = @"WLKSportsFavoriteErrorDomain";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteImageKeyMasterArtLogo = @"masterArtLogo";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteImageKeyTeamLogo = @"teamLogo";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncCompletionNotification = @"WLKSportsFavoriteSyncCompletionNotification";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncCompletionNotificationErrorKey = @"WLKSportsFavoriteSyncCompletionNotificationErrorKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncCompletionNotificationFavoritesKey = @"WLKSportsFavoriteSyncCompletionNotificationFavoritesKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey = @"WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncSettingChangedNotification = @"WLKSportsFavoriteSyncSettingChangedNotification";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncSettingChangedNotificationErrorKey = @"WLKSportsFavoriteSyncSettingChangedNotificationErrorKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey = @"WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey = @"WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey";
WATCHLISTKIT_EXPORT NSString * const WLKSportsFavoritesNewsAppCallerID = @"apple-news";
WATCHLISTKIT_EXPORT NSString * const WLKStoreOfferPeriodTypeDay = @"D";
WATCHLISTKIT_EXPORT NSString * const WLKStoreOfferPeriodTypeMonth = @"M";
WATCHLISTKIT_EXPORT NSString * const WLKStoreOfferPeriodTypeYear = @"Y";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataKeyAccount = @"account";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataKeyFamily = @"family";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataKeySubscription = @"subscriptions";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyAdamID = @"adamId";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyEligibility = @"eligibleOffer";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyExpirationDate = @"expireDate";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyIsActive = @"isActive";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyType = @"type";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyTypeChannel = @"TV_CHANNEL";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionDataSubsKeyTypeTVPlus = @"TV_PLUS";
WATCHLISTKIT_EXPORT NSString * const WLKSubscriptionStoreSubscriptionDataDidChange = @"WLKSubscriptionStoreSubscriptionDataDidChange";
WATCHLISTKIT_EXPORT NSString * const WLKTVAppGroupSharedContainer = @"group.com.apple.tv.sharedcontainer";
WATCHLISTKIT_EXPORT NSString * const WLKTVDomain = @"com.apple.tv";
WATCHLISTKIT_EXPORT NSString * const WLKUserSettingsResponseKeyBrandSidebarSettingsIsHidden = @"isHidden";
WATCHLISTKIT_EXPORT NSString * const WLKUserSettingsResponseKeyBrandSidebarSettingsIsPinned = @"isPinned";
WATCHLISTKIT_EXPORT NSString * const WLKViewServiceAccountNameKey = @"WLK.AccountName";
WATCHLISTKIT_EXPORT NSString * const WLKViewServiceAppBundlesKey = @"WLK.AppBundles";
WATCHLISTKIT_EXPORT NSString * const _CoderKeyBackingDictionary = @"upNextDelta";
WATCHLISTKIT_EXPORT NSString * const _DeltaKeyChanges = @"upNextChanges";
WATCHLISTKIT_EXPORT NSString * const _DeltaKeyExpiration = @"expiresAt";
WATCHLISTKIT_EXPORT NSString * const _DeltaKeyImages = @"images";
WATCHLISTKIT_EXPORT NSString * const _DeltaKeyTimeStamp = @"timestamp";
WATCHLISTKIT_EXPORT NSString * const _DeltaKeyWidgetImages = @"widgetImages";
WATCHLISTKIT_EXPORT NSString * const _WLKOfferPeriodKeyDuration = @"duration";
WATCHLISTKIT_EXPORT NSString * const _WLKOfferPeriodKeyType = @"type";
WATCHLISTKIT_EXPORT NSString * const _WLKSmootEntitlementKey = @"com.apple.smoot.subscriptionservice";
WATCHLISTKIT_EXPORT NSString * const _WLKSupportsTVInfoPlistKey = @"UISupportsTVApp";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatform = @"pfm";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformCompanion = @"vision-companion";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformMac = @"desktop";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformPad = @"ipad";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformPadExtension = @"iPad-extension";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformPhone = @"iphone";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformPhoneExtension = @"iPhone-extension";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformTV = @"atv";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformVision = @"vision";
WATCHLISTKIT_EXPORT NSString * const _WLKUserEnvironmentPlatformWatch = @"watch";
WATCHLISTKIT_EXPORT NSString * const _wlk_VSActiveSubscriptionsDidChangeNotification = @"VSActiveSubscriptionsDidChangeNotification";
WATCHLISTKIT_EXPORT NSString * const kBagAcknowledgePrivacyLink = @"privacyAcknowledgementUrl";
WATCHLISTKIT_EXPORT NSString * const kBagKeyFederatedPunchoutExtensionTTL = @"tvFederatedPunchoutExtensionTTL";
WATCHLISTKIT_EXPORT NSString * const kBagKeyFederatedPunchoutResumeTimeEpsilon = @"tvFederatedPunchoutResumeTimeEpsilon";
WATCHLISTKIT_EXPORT NSString * const kBagKeyFederatedPunchoutTTL = @"tvFederatedPunchoutTTL";
WATCHLISTKIT_EXPORT NSString * const kBagKeyGetWatchListSettings = @"get-watchlist-settings";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMescalCertificateURL = @"sign-sap-setup-cert";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMescalSetupURL = @"sign-sap-setup";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMescalSignedActions = @"signed-actions";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMescalSignedRequests = @"sign-sap-request";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMescalSignedResponses = @"sign-sap-response";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMetrics = @"metrics";
WATCHLISTKIT_EXPORT NSString * const kBagKeyMetricsURL = @"metrics/metricsUrl";
WATCHLISTKIT_EXPORT NSString * const kBagKeyPushNotificationsEnvironment = @"push-notifications/environment";
WATCHLISTKIT_EXPORT NSString * const kBagKeySubscriptionStatusEndpointURL = @"tvSubscriptionStatus";
WATCHLISTKIT_EXPORT NSString * const kBagKeySubscriptionStatusMaxAgeInSeconds = @"tvSubscriptionStatusMaxAgeInSeconds";
WATCHLISTKIT_EXPORT NSString * const kBagKeyTrustedDomains = @"trustedDomains";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchEnabledNotificationTypes = @"uvSearch/enabled-notification-types";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchInitConfigGetURLLengthLimit = @"uvSearch/init-config-get-url-length-limit";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchLocationEnabled = @"uvSearch/locationEnabled";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchMaxLocalSettingsAgeSeconds = @"uvSearch/max-local-settings-age-seconds";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchNowPlayingEnabled = @"uvSearch/nowplaying-enabled";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchNowSportsEnabled = @"uvSearch/sports-enabled";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchRoutesInitConfigPath = @"uvSearch/routes/init-config-path";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchRoutesInitConfigPathV3 = @"uvSearch/routes/configurations-v3-path";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUVSearchUtsApiBaseURL = @"uvSearch/uts-api-base-url";
WATCHLISTKIT_EXPORT NSString * const kBagKeyUpdateWatchListSettings = @"update-watchlist-settings";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteria = @"displayCriteria";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaAlertSetting = @"alertSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaAlertStyle = @"alertStyle";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaAuthorizationStatus = @"authorizationStatus";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaBadgeSetting = @"badgeSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaCarPlaySetting = @"carPlaySetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaCriticalAlertSetting = @"criticalAlertSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaDirectMessagesSetting = @"directMessagesSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaDisplayScheduledTime = @"displayScheduledTime";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaExplicitEnabled = @"explicitEnabled";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaGroupingSetting = @"groupingSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaLockScreenSetting = @"lockScreenSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaNotificationCenterSetting = @"notificationCenterSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaProvidesAppNotificationSettings = @"providesAppNotificationSettings";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaScheduledDeliverySetting = @"scheduledDeliverySetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaShowPreviewsSetting = @"showPreviewsSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaSoundSetting = @"soundSetting";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaSubsections = @"subsections";
WATCHLISTKIT_EXPORT NSString * const kMetricsEventKeyCriteriaTimeSensitiveSetting = @"timeSensitiveSetting";
WATCHLISTKIT_EXPORT NSString * const kServerConfigurationUTSKExpiredHeaderKey = @"X-Apple-utsk-expired";
WATCHLISTKIT_EXPORT NSString * const kServerConfigurationUTSKHeaderKey = @"X-Apple-utsk";
WATCHLISTKIT_EXPORT NSString * const kWelcomeVideoKeyPath = @"welcomeVideo.id";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define WATCHLISTKIT_STUB_FN(fn) WATCHLISTKIT_EXPORT void *fn(void) { return NULL; }
WATCHLISTKIT_STUB_FN(TVASDefaultSupportPath)
WATCHLISTKIT_STUB_FN(WLKAPIVersion)
WATCHLISTKIT_STUB_FN(WLKAPIVersionOverride)
WATCHLISTKIT_STUB_FN(WLKAppProxyDictionaryForDemoBundleID)
WATCHLISTKIT_STUB_FN(WLKAppProxyDictionaryForLSApplicationRecord)
WATCHLISTKIT_STUB_FN(WLKAppProxyForLSApplicationRecord)
WATCHLISTKIT_STUB_FN(WLKAppVisibilityLogObject)
WATCHLISTKIT_STUB_FN(WLKBaseURLOverride)
WATCHLISTKIT_STUB_FN(WLKBaseURLReturningError)
WATCHLISTKIT_STUB_FN(WLKBulletinTimeoutOverride)
WATCHLISTKIT_STUB_FN(WLKCancelledError)
WATCHLISTKIT_STUB_FN(WLKCancelledErrorWithUnderlyingError)
WATCHLISTKIT_STUB_FN(WLKCheckAuthentication)
WATCHLISTKIT_STUB_FN(WLKConnectionClientInterface)
WATCHLISTKIT_STUB_FN(WLKConnectionServerInterface)
WATCHLISTKIT_STUB_FN(WLKCurrentAPIVersion)
WATCHLISTKIT_STUB_FN(WLKCurrentProtocolVersion)
WATCHLISTKIT_STUB_FN(WLKDefaultSupportPath)
WATCHLISTKIT_STUB_FN(WLKError)
WATCHLISTKIT_STUB_FN(WLKFetchBaseURLWithCompletion)
WATCHLISTKIT_STUB_FN(WLKFetchIsBubbleTipEnabled)
WATCHLISTKIT_STUB_FN(WLKFetchIsSportsEnabled)
WATCHLISTKIT_STUB_FN(WLKFetchIsSportsFavoritesEnabled)
WATCHLISTKIT_STUB_FN(WLKFetchNotificationCategories)
WATCHLISTKIT_STUB_FN(WLKFetchNowPlayingEnabled)
WATCHLISTKIT_STUB_FN(WLKFetchNowPlayingEnabledReturningError)
WATCHLISTKIT_STUB_FN(WLKFetchPrivacyAcknowledgementURLWithCompletionHandler)
WATCHLISTKIT_STUB_FN(WLKHTTPStatusCodeForAMSError)
WATCHLISTKIT_STUB_FN(WLKIgnoreHTTPCacheOverride)
WATCHLISTKIT_STUB_FN(WLKIsDaemon)
WATCHLISTKIT_STUB_FN(WLKIsLocationEnabled)
WATCHLISTKIT_STUB_FN(WLKIsNLSBubbleTipEnabled)
WATCHLISTKIT_STUB_FN(WLKIsNLSBubbleTipEnabledInCache)
WATCHLISTKIT_STUB_FN(WLKIsNewsApp)
WATCHLISTKIT_STUB_FN(WLKIsRegulatedSKU)
WATCHLISTKIT_STUB_FN(WLKIsRunningTest)
WATCHLISTKIT_STUB_FN(WLKIsSandboxed)
WATCHLISTKIT_STUB_FN(WLKIsSportsEnabled)
WATCHLISTKIT_STUB_FN(WLKIsSportsFavoritesEnabled)
WATCHLISTKIT_STUB_FN(WLKIsTVApp)
WATCHLISTKIT_STUB_FN(WLKIsTVAppEnabled)
WATCHLISTKIT_STUB_FN(WLKIsTool)
WATCHLISTKIT_STUB_FN(WLKIsWatchlisttool)
WATCHLISTKIT_STUB_FN(WLKLaunchOptionsForPlayback)
WATCHLISTKIT_STUB_FN(WLKLocationEnabledOverride)
WATCHLISTKIT_STUB_FN(WLKNetworkSignpostLogObject)
WATCHLISTKIT_STUB_FN(WLKNetworkingLogObject)
WATCHLISTKIT_STUB_FN(WLKNewsAppBundleID)
WATCHLISTKIT_STUB_FN(WLKPlaybackTrackingLogObject)
WATCHLISTKIT_STUB_FN(WLKPlistClasses)
WATCHLISTKIT_STUB_FN(WLKPostPlayAutoPlayCheckHasActiveAccount)
WATCHLISTKIT_STUB_FN(WLKProtocolVersion)
WATCHLISTKIT_STUB_FN(WLKProtocolVersionOverride)
WATCHLISTKIT_STUB_FN(WLKPushNotificationsLogObject)
WATCHLISTKIT_STUB_FN(WLKRequireNonNilParameter)
WATCHLISTKIT_STUB_FN(WLKRequireParameterIsKindOfClass)
WATCHLISTKIT_STUB_FN(WLKRestrictionsCountryCode)
WATCHLISTKIT_STUB_FN(WLKRestrictionsMaximumEffectiveAppRanking)
WATCHLISTKIT_STUB_FN(WLKRestrictionsMaximumEffectiveMovieRanking)
WATCHLISTKIT_STUB_FN(WLKRestrictionsMaximumEffectiveTVShowRanking)
WATCHLISTKIT_STUB_FN(WLKRetryOnBackgroundTimeOutJSOverride)
WATCHLISTKIT_STUB_FN(WLKShouldRunInProcess)
WATCHLISTKIT_STUB_FN(WLKSiriActionsLogObject)
WATCHLISTKIT_STUB_FN(WLKSportsEnabledOverride)
WATCHLISTKIT_STUB_FN(WLKSportsFavoritesEnabledOverride)
WATCHLISTKIT_STUB_FN(WLKStartupSignpostLogObject)
WATCHLISTKIT_STUB_FN(WLKSubscriptionIdentifierForBundleID)
WATCHLISTKIT_STUB_FN(WLKSubscriptionSyncLogObject)
WATCHLISTKIT_STUB_FN(WLKSystemLogObject)
WATCHLISTKIT_STUB_FN(WLKSystemSettingsDebugOverride)
WATCHLISTKIT_STUB_FN(WLKTVAppBundleID)
WATCHLISTKIT_STUB_FN(WLKTVAppEnabledOverride)
WATCHLISTKIT_STUB_FN(WLKXPCSafeErrorFromError)
WATCHLISTKIT_STUB_FN(_iTunesPreferenceForKey)
WATCHLISTKIT_STUB_FN(_isStagingProfileInstalled)
#undef WATCHLISTKIT_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
WATCHLISTKIT_EXPORT const void *WLKAggressiveNetworkRequestTimeout = NULL;
WATCHLISTKIT_EXPORT const void *WLKDefaultNetworkRequestTimeout = NULL;
WATCHLISTKIT_EXPORT const void *WLKDurationIndefinite = NULL;
WATCHLISTKIT_EXPORT const void *WLKDurationUnknown = NULL;
WATCHLISTKIT_EXPORT const void *WLKNetworkRequestOptionsUseSharedCache = NULL;
WATCHLISTKIT_EXPORT const void *WLKStoredConfigurationDidChangeDispatchNotification = NULL;
WATCHLISTKIT_EXPORT const void *_PrewarmSemaphoreTimeout = NULL;
WATCHLISTKIT_EXPORT const void *_TemporalTolerance = NULL;
WATCHLISTKIT_EXPORT const void *_WLKAppLibraryDidChangeNotification = NULL;
WATCHLISTKIT_EXPORT const void *_WLKChannelUtilitesDataShouldRefreshInternal = NULL;
WATCHLISTKIT_EXPORT const void *_WLKPostPlayAutoPlayNextEpisodeStatusChangedCrossProcessNotification = NULL;
WATCHLISTKIT_EXPORT const void *_WLKPostPlayAutoPlayRecommendedItemsStatusChangedCrossProcessNotification = NULL;
WATCHLISTKIT_EXPORT const void *_WLKSportsFavoriteCacheSyncNotification = NULL;
WATCHLISTKIT_EXPORT const void *_WLKSportsFavoriteOptInStatusChangedNotification = NULL;
WATCHLISTKIT_EXPORT const void *_WLKSubscriptionStoreSubscriptionDataDidChangeInternal = NULL;
WATCHLISTKIT_EXPORT const void *_WLKSystemSubscriptionPID = NULL;
WATCHLISTKIT_EXPORT const void *__WLKLocationManagerLocationDidChangeNotification = NULL;
WATCHLISTKIT_EXPORT const void *__WLKPreferencesDidChangeNotification = NULL;
WATCHLISTKIT_EXPORT const void *__WLKSettingsDidChangeNotification = NULL;
WATCHLISTKIT_EXPORT const void *__initLock = NULL;
WATCHLISTKIT_EXPORT const void *kWLKInternalSubsystem = NULL;
WATCHLISTKIT_EXPORT const void *subscriptionSyncInProgress = NULL;

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
WATCHLISTKIT_EXPORT const double WatchListKitVersionNumber = 1.0;
WATCHLISTKIT_EXPORT const unsigned char WatchListKitVersionString[] = "1.0.0";

static inline void WatchListKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define WATCHLISTKIT_FWD_CLASS(Cls) \
	WATCHLISTKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { WatchListKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { WatchListKitForwardInvocation(self, inv); } \
	@end

WATCHLISTKIT_FWD_CLASS(WLKAMSMediaProxy)
WATCHLISTKIT_FWD_CLASS(WLKAccountMonitor)
WATCHLISTKIT_FWD_CLASS(WLKAdamIDToCanonicalIDResponse)
WATCHLISTKIT_FWD_CLASS(WLKAppInstaller)
WATCHLISTKIT_FWD_CLASS(WLKAppLibrary)
WATCHLISTKIT_FWD_CLASS(WLKAppProxy)
WATCHLISTKIT_FWD_CLASS(WLKAppSettings)
WATCHLISTKIT_FWD_CLASS(WLKAppSettingsFacade)
WATCHLISTKIT_FWD_CLASS(WLKArtworkVariant)
WATCHLISTKIT_FWD_CLASS(WLKArtworkVariantListing)
WATCHLISTKIT_FWD_CLASS(WLKBackgroundUpdateController)
WATCHLISTKIT_FWD_CLASS(WLKBadgingUtilities)
WATCHLISTKIT_FWD_CLASS(WLKBasicContentMetadata)
WATCHLISTKIT_FWD_CLASS(WLKBasicContentRequestResponse)
WATCHLISTKIT_FWD_CLASS(WLKBrowseItem)
WATCHLISTKIT_FWD_CLASS(WLKCache)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalContainerResponse)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalPlayablesResponse)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalPlayablesSiriResponse)
WATCHLISTKIT_FWD_CLASS(WLKChannel)
WATCHLISTKIT_FWD_CLASS(WLKChannelDetails)
WATCHLISTKIT_FWD_CLASS(WLKChannelManager)
WATCHLISTKIT_FWD_CLASS(WLKChannelResponse)
WATCHLISTKIT_FWD_CLASS(WLKChannelUtilities)
WATCHLISTKIT_FWD_CLASS(WLKChannelsResponse)
WATCHLISTKIT_FWD_CLASS(WLKComingSoonInfo)
WATCHLISTKIT_FWD_CLASS(WLKConfigurationManager)
WATCHLISTKIT_FWD_CLASS(WLKConfigurationRequest)
WATCHLISTKIT_FWD_CLASS(WLKConsentServiceReporter)
WATCHLISTKIT_FWD_CLASS(WLKContentPlayResponse)
WATCHLISTKIT_FWD_CLASS(WLKContentRating)
WATCHLISTKIT_FWD_CLASS(WLKContinuationMetadataBase)
WATCHLISTKIT_FWD_CLASS(WLKContinueWatchingCollection)
WATCHLISTKIT_FWD_CLASS(WLKContinueWatchingResponse)
WATCHLISTKIT_FWD_CLASS(WLKDebouncingQueue)
WATCHLISTKIT_FWD_CLASS(WLKDecoratedPlaybackSummary)
WATCHLISTKIT_FWD_CLASS(WLKDictionaryResponseProcessor)
WATCHLISTKIT_FWD_CLASS(WLKEvent)
WATCHLISTKIT_FWD_CLASS(WLKExternalMediaContentManager)
WATCHLISTKIT_FWD_CLASS(WLKFavorite)
WATCHLISTKIT_FWD_CLASS(WLKFeature)
WATCHLISTKIT_FWD_CLASS(WLKFeatureEnablement)
WATCHLISTKIT_FWD_CLASS(WLKFederatedAnalyticsReporter)
WATCHLISTKIT_FWD_CLASS(WLKFederatedPunchout)
WATCHLISTKIT_FWD_CLASS(WLKGenre)
WATCHLISTKIT_FWD_CLASS(WLKLaunchConfiguration)
WATCHLISTKIT_FWD_CLASS(WLKLocale)
WATCHLISTKIT_FWD_CLASS(WLKLocationManager)
WATCHLISTKIT_FWD_CLASS(WLKLookupBasedInstallable)
WATCHLISTKIT_FWD_CLASS(WLKMescal)
WATCHLISTKIT_FWD_CLASS(WLKMovieClip)
WATCHLISTKIT_FWD_CLASS(WLKMovieClipAsset)
WATCHLISTKIT_FWD_CLASS(WLKMovieClipPreviewArtwork)
WATCHLISTKIT_FWD_CLASS(WLKNetworkRequestReauthCoordinator)
WATCHLISTKIT_FWD_CLASS(WLKNetworkRequestUtilities)
WATCHLISTKIT_FWD_CLASS(WLKNotificationCenter)
WATCHLISTKIT_FWD_CLASS(WLKOfferListing)
WATCHLISTKIT_FWD_CLASS(WLKOfferManager)
WATCHLISTKIT_FWD_CLASS(WLKOnboarding)
WATCHLISTKIT_FWD_CLASS(WLKPlayActivityMetadata)
WATCHLISTKIT_FWD_CLASS(WLKPlayEvent)
WATCHLISTKIT_FWD_CLASS(WLKPlayable)
WATCHLISTKIT_FWD_CLASS(WLKPlayableUtilities)
WATCHLISTKIT_FWD_CLASS(WLKPlaybackReporter)
WATCHLISTKIT_FWD_CLASS(WLKPlaybackSummary)
WATCHLISTKIT_FWD_CLASS(WLKPostPlayAutoPlayCache)
WATCHLISTKIT_FWD_CLASS(WLKPostPlayAutoPlayManager)
WATCHLISTKIT_FWD_CLASS(WLKPostPlayAutoPlaySettings)
WATCHLISTKIT_FWD_CLASS(WLKPostPlayAutoPlayToggleInterface)
WATCHLISTKIT_FWD_CLASS(WLKPrewarming)
WATCHLISTKIT_FWD_CLASS(WLKProcessInfo)
WATCHLISTKIT_FWD_CLASS(WLKPushNotificationMetricsManager)
WATCHLISTKIT_FWD_CLASS(WLKReachabilityMonitor)
WATCHLISTKIT_FWD_CLASS(WLKRequest)
WATCHLISTKIT_FWD_CLASS(WLKRestrictionsObserver)
WATCHLISTKIT_FWD_CLASS(WLKRottenTomatoesRating)
WATCHLISTKIT_FWD_CLASS(WLKSanitizer)
WATCHLISTKIT_FWD_CLASS(WLKSchedule)
WATCHLISTKIT_FWD_CLASS(WLKSearchWatchListResponse)
WATCHLISTKIT_FWD_CLASS(WLKServerConfigurationResponse)
WATCHLISTKIT_FWD_CLASS(WLKServerRoute)
WATCHLISTKIT_FWD_CLASS(WLKSettingsAMSBagTracker)
WATCHLISTKIT_FWD_CLASS(WLKSettingsCloudUtilities)
WATCHLISTKIT_FWD_CLASS(WLKSettingsLanguageUtilities)
WATCHLISTKIT_FWD_CLASS(WLKSettingsStore)
WATCHLISTKIT_FWD_CLASS(WLKSharedFileStorage)
WATCHLISTKIT_FWD_CLASS(WLKSiriBestPlayablesResponse)
WATCHLISTKIT_FWD_CLASS(WLKSiriSearchResponse)
WATCHLISTKIT_FWD_CLASS(WLKSportImageDetails)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavorite)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavoriteCache)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavoriteFactory)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavoriteManager)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavoriteResponse)
WATCHLISTKIT_FWD_CLASS(WLKStoreOffer)
WATCHLISTKIT_FWD_CLASS(WLKStoreOfferPeriod)
WATCHLISTKIT_FWD_CLASS(WLKStoredConfiguration)
WATCHLISTKIT_FWD_CLASS(WLKStoredConfigurationManager)
WATCHLISTKIT_FWD_CLASS(WLKSubscriptionData)
WATCHLISTKIT_FWD_CLASS(WLKSubscriptionStore)
WATCHLISTKIT_FWD_CLASS(WLKSystemPreferencesStore)
WATCHLISTKIT_FWD_CLASS(WLKTransactionScope)
WATCHLISTKIT_FWD_CLASS(WLKURLBagUtilities)
WATCHLISTKIT_FWD_CLASS(WLKURLRequestProperties)
WATCHLISTKIT_FWD_CLASS(WLKURLSessionManager)
WATCHLISTKIT_FWD_CLASS(WLKUpNextDelta)
WATCHLISTKIT_FWD_CLASS(WLKUpNextDeltaStore)
WATCHLISTKIT_FWD_CLASS(WLKUpNextItemCollection)
WATCHLISTKIT_FWD_CLASS(WLKUpNextWidgetCacheManager)
WATCHLISTKIT_FWD_CLASS(WLKUserEnvironment)
WATCHLISTKIT_FWD_CLASS(WLKUserSettings)
WATCHLISTKIT_FWD_CLASS(WLKVideo)
WATCHLISTKIT_FWD_CLASS(WLKVideoAsset)
WATCHLISTKIT_FWD_CLASS(WLKWatchListModificationResponse)
WATCHLISTKIT_FWD_CLASS(_WLKAppInstallSession)
WATCHLISTKIT_FWD_CLASS(WLKAddToUpNextRequest)
WATCHLISTKIT_FWD_CLASS(WLKAsyncOperation)
WATCHLISTKIT_FWD_CLASS(WLKBasicEpisodeMetadata)
WATCHLISTKIT_FWD_CLASS(WLKBasicMovieMetadata)
WATCHLISTKIT_FWD_CLASS(WLKBasicSeasonMetadata)
WATCHLISTKIT_FWD_CLASS(WLKBasicShowMetadata)
WATCHLISTKIT_FWD_CLASS(WLKBasicSportingEventMetadata)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalContainerRequest)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalPlayablesRequest)
WATCHLISTKIT_FWD_CLASS(WLKContentPlayRequest)
WATCHLISTKIT_FWD_CLASS(WLKContinuationMetadata)
WATCHLISTKIT_FWD_CLASS(WLKContinueWatchingRequest)
WATCHLISTKIT_FWD_CLASS(WLKDeltaContinuationMetadata)
WATCHLISTKIT_FWD_CLASS(WLKFavoritesRequest)
WATCHLISTKIT_FWD_CLASS(WLKPlayHistoryRemoveRequest)
WATCHLISTKIT_FWD_CLASS(WLKRemoveFavoriteRequest)
WATCHLISTKIT_FWD_CLASS(WLKSearchWatchListRequest)
WATCHLISTKIT_FWD_CLASS(WLKSiriBestPlayablesRequest)
WATCHLISTKIT_FWD_CLASS(WLKSiriSearchRequest)
WATCHLISTKIT_FWD_CLASS(WLKSortedKeyDictionary)
WATCHLISTKIT_FWD_CLASS(WLKNetworkRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSettingsModificationRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSettingsRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSubscriptionDataRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKUTSNetworkRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKAdamIDToCanonicalIDRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKBasicContentRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalPlayablesRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalPlayablesSiriRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKChannelLookupOperation)
WATCHLISTKIT_FWD_CLASS(WLKChannelsRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKContentPlayRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKContinueWatchingRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKFavoritesModificationRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKFavoritesRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKMarkAsWatchedRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKPlayActivityDecorateEBSOperation)
WATCHLISTKIT_FWD_CLASS(WLKPlayActivityDecorateLiveOperation)
WATCHLISTKIT_FWD_CLASS(WLKPlayActivityDecorateVODOperation)
WATCHLISTKIT_FWD_CLASS(WLKPlayHistoryRemoveRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKRemoveFromPlayHistoryRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSearchWatchListRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSiriBestPlayableForStatsIDsOperation)
WATCHLISTKIT_FWD_CLASS(WLKSiriSearchRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKSportsFavoriteRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKTopShelfNetworkOperation)
WATCHLISTKIT_FWD_CLASS(WLKTopShelfRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKTopShelfUpNextRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKUTSNetworkRequestWrappingOperation)
WATCHLISTKIT_FWD_CLASS(WLKUpNextWidgetRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKUserSettingsRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKWatchListModificationRequestOperation)
WATCHLISTKIT_FWD_CLASS(WLKCanonicalContainerRequestOperation)

#undef WATCHLISTKIT_FWD_CLASS
