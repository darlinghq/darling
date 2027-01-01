/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef WATCHLISTKIT_H
#define WATCHLISTKIT_H

#import <Foundation/Foundation.h>

#ifndef WATCHLISTKIT_EXPORT
#define WATCHLISTKIT_EXPORT __attribute__((visibility("default")))
#endif

WATCHLISTKIT_EXPORT extern NSString * const TVASTVAppGroupSharedContainer;
WATCHLISTKIT_EXPORT extern NSString * const TVAppExtensionBundleID;
WATCHLISTKIT_EXPORT extern NSString * const TVProductPageExtensionBundleID;
WATCHLISTKIT_EXPORT extern NSString * const VideosAppAppearanceOptionDark;
WATCHLISTKIT_EXPORT extern NSString * const VideosAppAppearanceOptionLight;
WATCHLISTKIT_EXPORT extern NSString * const VideosAppAppearanceOptionSystem;
WATCHLISTKIT_EXPORT extern NSString * const VideosDownloadQualityValueBestQuality;
WATCHLISTKIT_EXPORT extern NSString * const VideosDownloadQualityValueGoodQuality;
WATCHLISTKIT_EXPORT extern NSString * const VideosLanguagesAutoSentinelValue;
WATCHLISTKIT_EXPORT extern NSString * const VideosPlaybackQualityValueBestQuality;
WATCHLISTKIT_EXPORT extern NSString * const VideosPlaybackQualityValueGoodQuality;
WATCHLISTKIT_EXPORT extern NSString * const VideosPreferencesDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKAccountMonitorAccountDidChange;
WATCHLISTKIT_EXPORT extern NSString * const WLKAccountMontiorStoreFrontDidChange;
WATCHLISTKIT_EXPORT extern NSString * const WLKAddToUpNextRequestErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppInstallerErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryDidChangeNotificationInstalledChangesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryDidChangeNotificationSubscribedChangesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryDidChangeNotificationSubscriptionInfoChangesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryDidChangeNotificationTestChangesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryKeyInstalled;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryKeyNonConforming;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryKeySubscribed;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryKeySubscriptionInfo;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryKeyTest;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppLibraryTVAppDidInstallNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyBundleIdentifier;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyIsAppStoreVendable;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyIsBeta;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyIsEntitled;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyIsSystem;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyItemID;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeySubscriptionInfo;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeySupportsTVApp;
WATCHLISTKIT_EXPORT extern NSString * const WLKAppProxyKeyVersion;
WATCHLISTKIT_EXPORT extern NSString * const WLKArrayAdditionsKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKArrayDeletionsKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAutoPlayIsWaitingForConnectionCacheStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAutoPlayNextEpisodeCacheStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKAutoPlayRecommendedItemsCacheStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKBackgroundUpdateRequestedNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKCanonicalContainerResponseSeasonKeySeasonID;
WATCHLISTKIT_EXPORT extern NSString * const WLKCanonicalContainerResponseSeasonKeyiTunesID;
WATCHLISTKIT_EXPORT extern NSString * const WLKCanonicalPlayablesRequestProfileSheet;
WATCHLISTKIT_EXPORT extern NSString * const WLKChannelDetailsKeyRateLimitBurstKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKChannelDetailsKeyRateLimitRateKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKChannelUtilitiesChannelIDiTunes;
WATCHLISTKIT_EXPORT extern NSString * const WLKChannelsRequestOperationEndpoint;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyActiveUser;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyRRKVP;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyRoot;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyTimestamp;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyUTSC;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationStorageKeyVPPAState;
WATCHLISTKIT_EXPORT extern NSString * const WLKConfigurationUTSKDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKContinueWatchingRequestDidCompleteNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKDefaultsDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKDidReportPlaybackDistributedNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKDidReportPlaybackDistributedNotificationUserInfoDataKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKEntitlementPlaybackReport;
WATCHLISTKIT_EXPORT extern NSString * const WLKEntitlementSuppression;
WATCHLISTKIT_EXPORT extern NSString * const WLKEntitlementWatchList;
WATCHLISTKIT_EXPORT extern NSString * const WLKErrorCodeCancelledDescription;
WATCHLISTKIT_EXPORT extern NSString * const WLKErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKGDPRPrivacyIdentifier;
WATCHLISTKIT_EXPORT extern NSString * const WLKHeaderKeyCorrelationKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKHeaderKeyResponseTime;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationKeyLatitude;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationKeyLongitude;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationKeySecondsSinceEpoch;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationManagerAuthorizationStatusDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationManagerLocationDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKLocationManagerNotificationUserInfoStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKMediaAPIClientIdentifier;
WATCHLISTKIT_EXPORT extern NSString * const WLKMediaAPIClientVersion;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyDetails;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyEventType;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyItscg;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyItsct;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyMarketingCampaignGroup;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyMarketingCampaignToken;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyMetrics;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyNotificationId;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsBadgeActionKeyNotificationType;
WATCHLISTKIT_EXPORT extern NSString * const WLKMetricsNotificationsReportingTopic;
WATCHLISTKIT_EXPORT extern NSString * const WLKModelContextKeyCanonicalID;
WATCHLISTKIT_EXPORT extern NSString * const WLKModelContextKeyChannels;
WATCHLISTKIT_EXPORT extern NSString * const WLKMovieClipAssetFlavorVideoHD1080p;
WATCHLISTKIT_EXPORT extern NSString * const WLKMovieClipAssetFlavorVideoHD720p;
WATCHLISTKIT_EXPORT extern NSString * const WLKMovieClipAssetFlavorVideoSD;
WATCHLISTKIT_EXPORT extern NSString * const WLKMovieClipAssetFlavorVideoSD480p;
WATCHLISTKIT_EXPORT extern NSString * const WLKMySportsCacheFavoritesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKMySportsCacheFavoritesLastModifiedDateKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKMySportsCacheOnboardingStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKMySportsCacheOnboardingStatusLastModifiedDateKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationActionMetricsDefaultsKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationBadgeIdentifierDefaultsKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationListOfODJBadges;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsBadgingIdentifierDefaultValue;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyActionMetrics;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyActionURL;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyAppearance;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyBannerOnly;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyBody;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyButtonType;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyCategory;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyExpirationDate;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyFooter;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyIdentifier;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyImageData;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyInterruptionLevel;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyIsSession;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyMetrics;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyNotificationSubType;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeySound;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeySource;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeySymbolName;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyThreadID;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyTimeout;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyTitle;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyType;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsKeyUserInfo;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReason;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonActivation;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonDeclinedByUser;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonDisabled;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonDismissed;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonFailedToPresent;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonInterrupted;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonSession;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonSystemEvent;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsOnActionKeyReasonTimedOut;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsSoundDefaultValue;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsSoundSilent;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsUserDefaultsKeyBadgeIdentifiers;
WATCHLISTKIT_EXPORT extern NSString * const WLKNotificationsUserDefaultsKeyBadgingSystemMigrated;
WATCHLISTKIT_EXPORT extern NSString * const WLKOfferManagerErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKOfferManagerKeyBadgeId;
WATCHLISTKIT_EXPORT extern NSString * const WLKPlayablePunchoutUrlKeyOpen;
WATCHLISTKIT_EXPORT extern NSString * const WLKPlayablePunchoutUrlKeyPlay;
WATCHLISTKIT_EXPORT extern NSString * const WLKPostPlayAutoPlayErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKPostPlayAutoPlayRecommendedItemsSettingChangedNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKPostPlayAutoPlaySettingChangedNotificationErrorKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKPostPlayAutoPlaySettingChangedNotificationStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKPrewarmSubscriptionDataDidComplete;
WATCHLISTKIT_EXPORT extern NSString * const WLKPrewarmSubscriptionDataNotificationErrorKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKReachabilityMonitorReachabilityDidChange;
WATCHLISTKIT_EXPORT extern NSString * const WLKReachabilityMonitorWifiDidChange;
WATCHLISTKIT_EXPORT extern NSString * const WLKRemoveFavoriteRequestErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKRestrictionsDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestContentTypeEpisode;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestContentTypeMovie;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestContentTypeSeason;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestContentTypeShow;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestOptionCanonicalID;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestOptionContentType;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestOptionLocale;
WATCHLISTKIT_EXPORT extern NSString * const WLKSearchWatchListRequestOptionTitle;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyApplicationProperties;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyEnvironmentHash;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyExpirationDate;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFavoritesSyncEnabled;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeatures;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesLOH;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesNLSBubbleTip;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesSeasonTitles;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesSports;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesSportsFavorites;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesTopShelf;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyFeaturesUNW;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyPlayActivityURL;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRequiredKVPDefault;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRequiredKVPURL;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRequiredKeyValuePairs;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRequiredParamsType;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRequiredRequestKVPMap;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyResponse;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyRoutes;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeySearchReportConcern;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyUTSK;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyUTSKProperties;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyUserProperties;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyVPPA;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyVPPASessionDurationV3;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerConfigurationResponseKeyVPPAStateV3;
WATCHLISTKIT_EXPORT extern NSString * const WLKServerRouteKeyRequiredKVPDefault;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsClearPlayHistoryNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsPreferencesKeyLastSyncDate;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyApps;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsChannelID;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsCreated;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsEnabled;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsExternalID;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsModified;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyAppsRemoveCmd;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyDeleteCmd;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyForceUpdateCmd;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyOptedIn;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyResetAccountCmd;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyToken;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeyiOSMigrated;
WATCHLISTKIT_EXPORT extern NSString * const WLKSettingsSyncObjectKeytvOSMigrated;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestContentTypeEpisode;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestContentTypeMovie;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestContentTypeSeason;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestContentTypeShow;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestOptionCanonicalID;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestOptionContentType;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestOptionLocale;
WATCHLISTKIT_EXPORT extern NSString * const WLKSiriSearchRequestOptionTitle;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteErrorDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteImageKeyMasterArtLogo;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteImageKeyTeamLogo;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncCompletionNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncCompletionNotificationErrorKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncCompletionNotificationFavoritesKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncSettingChangedNotification;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncSettingChangedNotificationErrorKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKSportsFavoritesNewsAppCallerID;
WATCHLISTKIT_EXPORT extern NSString * const WLKStoreOfferPeriodTypeDay;
WATCHLISTKIT_EXPORT extern NSString * const WLKStoreOfferPeriodTypeMonth;
WATCHLISTKIT_EXPORT extern NSString * const WLKStoreOfferPeriodTypeYear;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataKeyAccount;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataKeyFamily;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataKeySubscription;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyAdamID;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyEligibility;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyExpirationDate;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyIsActive;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyType;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyTypeChannel;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionDataSubsKeyTypeTVPlus;
WATCHLISTKIT_EXPORT extern NSString * const WLKSubscriptionStoreSubscriptionDataDidChange;
WATCHLISTKIT_EXPORT extern NSString * const WLKTVAppGroupSharedContainer;
WATCHLISTKIT_EXPORT extern NSString * const WLKTVDomain;
WATCHLISTKIT_EXPORT extern NSString * const WLKUserSettingsResponseKeyBrandSidebarSettingsIsHidden;
WATCHLISTKIT_EXPORT extern NSString * const WLKUserSettingsResponseKeyBrandSidebarSettingsIsPinned;
WATCHLISTKIT_EXPORT extern NSString * const WLKViewServiceAccountNameKey;
WATCHLISTKIT_EXPORT extern NSString * const WLKViewServiceAppBundlesKey;
WATCHLISTKIT_EXPORT extern NSString * const _CoderKeyBackingDictionary;
WATCHLISTKIT_EXPORT extern NSString * const _DeltaKeyChanges;
WATCHLISTKIT_EXPORT extern NSString * const _DeltaKeyExpiration;
WATCHLISTKIT_EXPORT extern NSString * const _DeltaKeyImages;
WATCHLISTKIT_EXPORT extern NSString * const _DeltaKeyTimeStamp;
WATCHLISTKIT_EXPORT extern NSString * const _DeltaKeyWidgetImages;
WATCHLISTKIT_EXPORT extern NSString * const _WLKOfferPeriodKeyDuration;
WATCHLISTKIT_EXPORT extern NSString * const _WLKOfferPeriodKeyType;
WATCHLISTKIT_EXPORT extern NSString * const _WLKSmootEntitlementKey;
WATCHLISTKIT_EXPORT extern NSString * const _WLKSupportsTVInfoPlistKey;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatform;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformCompanion;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformMac;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformPad;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformPadExtension;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformPhone;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformPhoneExtension;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformTV;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformVision;
WATCHLISTKIT_EXPORT extern NSString * const _WLKUserEnvironmentPlatformWatch;
WATCHLISTKIT_EXPORT extern NSString * const _wlk_VSActiveSubscriptionsDidChangeNotification;
WATCHLISTKIT_EXPORT extern NSString * const kBagAcknowledgePrivacyLink;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyFederatedPunchoutExtensionTTL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyFederatedPunchoutResumeTimeEpsilon;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyFederatedPunchoutTTL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyGetWatchListSettings;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMescalCertificateURL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMescalSetupURL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMescalSignedActions;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMescalSignedRequests;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMescalSignedResponses;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMetrics;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyMetricsURL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyPushNotificationsEnvironment;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeySubscriptionStatusEndpointURL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeySubscriptionStatusMaxAgeInSeconds;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyTrustedDomains;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchEnabledNotificationTypes;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchInitConfigGetURLLengthLimit;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchLocationEnabled;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchMaxLocalSettingsAgeSeconds;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchNowPlayingEnabled;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchNowSportsEnabled;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchRoutesInitConfigPath;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchRoutesInitConfigPathV3;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUVSearchUtsApiBaseURL;
WATCHLISTKIT_EXPORT extern NSString * const kBagKeyUpdateWatchListSettings;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteria;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaAlertSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaAlertStyle;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaAuthorizationStatus;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaBadgeSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaCarPlaySetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaCriticalAlertSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaDirectMessagesSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaDisplayScheduledTime;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaExplicitEnabled;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaGroupingSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaLockScreenSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaNotificationCenterSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaProvidesAppNotificationSettings;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaScheduledDeliverySetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaShowPreviewsSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaSoundSetting;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaSubsections;
WATCHLISTKIT_EXPORT extern NSString * const kMetricsEventKeyCriteriaTimeSensitiveSetting;
WATCHLISTKIT_EXPORT extern NSString * const kServerConfigurationUTSKExpiredHeaderKey;
WATCHLISTKIT_EXPORT extern NSString * const kServerConfigurationUTSKHeaderKey;
WATCHLISTKIT_EXPORT extern NSString * const kWelcomeVideoKeyPath;

/* GUESS: signatures unknown. */
WATCHLISTKIT_EXPORT void *TVASDefaultSupportPath(void);
WATCHLISTKIT_EXPORT void *WLKAPIVersion(void);
WATCHLISTKIT_EXPORT void *WLKAPIVersionOverride(void);
WATCHLISTKIT_EXPORT void *WLKAppProxyDictionaryForDemoBundleID(void);
WATCHLISTKIT_EXPORT void *WLKAppProxyDictionaryForLSApplicationRecord(void);
WATCHLISTKIT_EXPORT void *WLKAppProxyForLSApplicationRecord(void);
WATCHLISTKIT_EXPORT void *WLKAppVisibilityLogObject(void);
WATCHLISTKIT_EXPORT void *WLKBaseURLOverride(void);
WATCHLISTKIT_EXPORT void *WLKBaseURLReturningError(void);
WATCHLISTKIT_EXPORT void *WLKBulletinTimeoutOverride(void);
WATCHLISTKIT_EXPORT void *WLKCancelledError(void);
WATCHLISTKIT_EXPORT void *WLKCancelledErrorWithUnderlyingError(void);
WATCHLISTKIT_EXPORT void *WLKCheckAuthentication(void);
WATCHLISTKIT_EXPORT void *WLKConnectionClientInterface(void);
WATCHLISTKIT_EXPORT void *WLKConnectionServerInterface(void);
WATCHLISTKIT_EXPORT void *WLKCurrentAPIVersion(void);
WATCHLISTKIT_EXPORT void *WLKCurrentProtocolVersion(void);
WATCHLISTKIT_EXPORT void *WLKDefaultSupportPath(void);
WATCHLISTKIT_EXPORT void *WLKError(void);
WATCHLISTKIT_EXPORT void *WLKFetchBaseURLWithCompletion(void);
WATCHLISTKIT_EXPORT void *WLKFetchIsBubbleTipEnabled(void);
WATCHLISTKIT_EXPORT void *WLKFetchIsSportsEnabled(void);
WATCHLISTKIT_EXPORT void *WLKFetchIsSportsFavoritesEnabled(void);
WATCHLISTKIT_EXPORT void *WLKFetchNotificationCategories(void);
WATCHLISTKIT_EXPORT void *WLKFetchNowPlayingEnabled(void);
WATCHLISTKIT_EXPORT void *WLKFetchNowPlayingEnabledReturningError(void);
WATCHLISTKIT_EXPORT void *WLKFetchPrivacyAcknowledgementURLWithCompletionHandler(void);
WATCHLISTKIT_EXPORT void *WLKHTTPStatusCodeForAMSError(void);
WATCHLISTKIT_EXPORT void *WLKIgnoreHTTPCacheOverride(void);
WATCHLISTKIT_EXPORT void *WLKIsDaemon(void);
WATCHLISTKIT_EXPORT void *WLKIsLocationEnabled(void);
WATCHLISTKIT_EXPORT void *WLKIsNLSBubbleTipEnabled(void);
WATCHLISTKIT_EXPORT void *WLKIsNLSBubbleTipEnabledInCache(void);
WATCHLISTKIT_EXPORT void *WLKIsNewsApp(void);
WATCHLISTKIT_EXPORT void *WLKIsRegulatedSKU(void);
WATCHLISTKIT_EXPORT void *WLKIsRunningTest(void);
WATCHLISTKIT_EXPORT void *WLKIsSandboxed(void);
WATCHLISTKIT_EXPORT void *WLKIsSportsEnabled(void);
WATCHLISTKIT_EXPORT void *WLKIsSportsFavoritesEnabled(void);
WATCHLISTKIT_EXPORT void *WLKIsTVApp(void);
WATCHLISTKIT_EXPORT void *WLKIsTVAppEnabled(void);
WATCHLISTKIT_EXPORT void *WLKIsTool(void);
WATCHLISTKIT_EXPORT void *WLKIsWatchlisttool(void);
WATCHLISTKIT_EXPORT void *WLKLaunchOptionsForPlayback(void);
WATCHLISTKIT_EXPORT void *WLKLocationEnabledOverride(void);
WATCHLISTKIT_EXPORT void *WLKNetworkSignpostLogObject(void);
WATCHLISTKIT_EXPORT void *WLKNetworkingLogObject(void);
WATCHLISTKIT_EXPORT void *WLKNewsAppBundleID(void);
WATCHLISTKIT_EXPORT void *WLKPlaybackTrackingLogObject(void);
WATCHLISTKIT_EXPORT void *WLKPlistClasses(void);
WATCHLISTKIT_EXPORT void *WLKPostPlayAutoPlayCheckHasActiveAccount(void);
WATCHLISTKIT_EXPORT void *WLKProtocolVersion(void);
WATCHLISTKIT_EXPORT void *WLKProtocolVersionOverride(void);
WATCHLISTKIT_EXPORT void *WLKPushNotificationsLogObject(void);
WATCHLISTKIT_EXPORT void *WLKRequireNonNilParameter(void);
WATCHLISTKIT_EXPORT void *WLKRequireParameterIsKindOfClass(void);
WATCHLISTKIT_EXPORT void *WLKRestrictionsCountryCode(void);
WATCHLISTKIT_EXPORT void *WLKRestrictionsMaximumEffectiveAppRanking(void);
WATCHLISTKIT_EXPORT void *WLKRestrictionsMaximumEffectiveMovieRanking(void);
WATCHLISTKIT_EXPORT void *WLKRestrictionsMaximumEffectiveTVShowRanking(void);
WATCHLISTKIT_EXPORT void *WLKRetryOnBackgroundTimeOutJSOverride(void);
WATCHLISTKIT_EXPORT void *WLKShouldRunInProcess(void);
WATCHLISTKIT_EXPORT void *WLKSiriActionsLogObject(void);
WATCHLISTKIT_EXPORT void *WLKSportsEnabledOverride(void);
WATCHLISTKIT_EXPORT void *WLKSportsFavoritesEnabledOverride(void);
WATCHLISTKIT_EXPORT void *WLKStartupSignpostLogObject(void);
WATCHLISTKIT_EXPORT void *WLKSubscriptionIdentifierForBundleID(void);
WATCHLISTKIT_EXPORT void *WLKSubscriptionSyncLogObject(void);
WATCHLISTKIT_EXPORT void *WLKSystemLogObject(void);
WATCHLISTKIT_EXPORT void *WLKSystemSettingsDebugOverride(void);
WATCHLISTKIT_EXPORT void *WLKTVAppBundleID(void);
WATCHLISTKIT_EXPORT void *WLKTVAppEnabledOverride(void);
WATCHLISTKIT_EXPORT void *WLKXPCSafeErrorFromError(void);
WATCHLISTKIT_EXPORT void *_iTunesPreferenceForKey(void);
WATCHLISTKIT_EXPORT void *_isStagingProfileInstalled(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
WATCHLISTKIT_EXPORT extern const void *WLKAggressiveNetworkRequestTimeout;
WATCHLISTKIT_EXPORT extern const void *WLKDefaultNetworkRequestTimeout;
WATCHLISTKIT_EXPORT extern const void *WLKDurationIndefinite;
WATCHLISTKIT_EXPORT extern const void *WLKDurationUnknown;
WATCHLISTKIT_EXPORT extern const void *WLKNetworkRequestOptionsUseSharedCache;
WATCHLISTKIT_EXPORT extern const void *WLKStoredConfigurationDidChangeDispatchNotification;
WATCHLISTKIT_EXPORT extern const void *_PrewarmSemaphoreTimeout;
WATCHLISTKIT_EXPORT extern const void *_TemporalTolerance;
WATCHLISTKIT_EXPORT extern const void *_WLKAppLibraryDidChangeNotification;
WATCHLISTKIT_EXPORT extern const void *_WLKChannelUtilitesDataShouldRefreshInternal;
WATCHLISTKIT_EXPORT extern const void *_WLKPostPlayAutoPlayNextEpisodeStatusChangedCrossProcessNotification;
WATCHLISTKIT_EXPORT extern const void *_WLKPostPlayAutoPlayRecommendedItemsStatusChangedCrossProcessNotification;
WATCHLISTKIT_EXPORT extern const void *_WLKSportsFavoriteCacheSyncNotification;
WATCHLISTKIT_EXPORT extern const void *_WLKSportsFavoriteOptInStatusChangedNotification;
WATCHLISTKIT_EXPORT extern const void *_WLKSubscriptionStoreSubscriptionDataDidChangeInternal;
WATCHLISTKIT_EXPORT extern const void *_WLKSystemSubscriptionPID;
WATCHLISTKIT_EXPORT extern const void *__WLKLocationManagerLocationDidChangeNotification;
WATCHLISTKIT_EXPORT extern const void *__WLKPreferencesDidChangeNotification;
WATCHLISTKIT_EXPORT extern const void *__WLKSettingsDidChangeNotification;
WATCHLISTKIT_EXPORT extern const void *__initLock;
WATCHLISTKIT_EXPORT extern const void *kWLKInternalSubsystem;
WATCHLISTKIT_EXPORT extern const void *subscriptionSyncInProgress;

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
WATCHLISTKIT_EXPORT extern const double WatchListKitVersionNumber;
WATCHLISTKIT_EXPORT extern const unsigned char WatchListKitVersionString[];

WATCHLISTKIT_EXPORT @interface WLKAMSMediaProxy : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAccountMonitor : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAdamIDToCanonicalIDResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppInstaller : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppLibrary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppProxy : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppSettings : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAppSettingsFacade : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKArtworkVariant : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKArtworkVariantListing : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBackgroundUpdateController : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBadgingUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentMetadata : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentRequestResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKBrowseItem : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCache : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesSiriResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannel : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelDetails : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKChannelsResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKComingSoonInfo : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConfigurationManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConfigurationRequest : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKConsentServiceReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContentRating : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinuationMetadataBase : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingCollection : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDebouncingQueue : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDecoratedPlaybackSummary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKDictionaryResponseProcessor : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKEvent : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKExternalMediaContentManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFavorite : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFeature : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFeatureEnablement : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFederatedAnalyticsReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKFederatedPunchout : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKGenre : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLaunchConfiguration : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLocale : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLocationManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKLookupBasedInstallable : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMescal : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClip : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClipAsset : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKMovieClipPreviewArtwork : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestReauthCoordinator : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKNotificationCenter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOfferListing : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOfferManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKOnboarding : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityMetadata : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayEvent : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayable : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlayableUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlaybackReporter : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPlaybackSummary : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlayCache : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlayManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlaySettings : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPostPlayAutoPlayToggleInterface : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPrewarming : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKProcessInfo : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKPushNotificationMetricsManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKReachabilityMonitor : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKRequest : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKRestrictionsObserver : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKRottenTomatoesRating : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSanitizer : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSchedule : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSearchWatchListResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKServerConfigurationResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKServerRoute : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSettingsAMSBagTracker : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSettingsCloudUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSettingsLanguageUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSettingsStore : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSharedFileStorage : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSiriBestPlayablesResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSiriSearchResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportImageDetails : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavorite : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavoriteCache : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavoriteFactory : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavoriteManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavoriteResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKStoreOffer : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKStoreOfferPeriod : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKStoredConfiguration : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKStoredConfigurationManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSubscriptionData : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSubscriptionStore : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKSystemPreferencesStore : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKTransactionScope : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKURLBagUtilities : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKURLRequestProperties : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKURLSessionManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUpNextDelta : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUpNextDeltaStore : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUpNextItemCollection : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUpNextWidgetCacheManager : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUserEnvironment : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKUserSettings : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKVideo : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKVideoAsset : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKWatchListModificationResponse : NSObject @end
WATCHLISTKIT_EXPORT @interface _WLKAppInstallSession : NSObject @end
WATCHLISTKIT_EXPORT @interface WLKAddToUpNextRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKAsyncOperation : NSOperation @end
WATCHLISTKIT_EXPORT @interface WLKBasicEpisodeMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicMovieMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicSeasonMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicShowMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKBasicSportingEventMetadata : WLKBasicContentMetadata @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKContinuationMetadata : WLKContinuationMetadataBase @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKDeltaContinuationMetadata : WLKContinuationMetadataBase @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKPlayHistoryRemoveRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKRemoveFavoriteRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKSearchWatchListRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKSiriBestPlayablesRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKSiriSearchRequest : WLKRequest @end
WATCHLISTKIT_EXPORT @interface WLKSortedKeyDictionary : NSDictionary @end
WATCHLISTKIT_EXPORT @interface WLKNetworkRequestOperation : WLKAsyncOperation @end
WATCHLISTKIT_EXPORT @interface WLKSettingsModificationRequestOperation : WLKNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSettingsRequestOperation : WLKNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSubscriptionDataRequestOperation : WLKNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKUTSNetworkRequestOperation : WLKNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKAdamIDToCanonicalIDRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKBasicContentRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalPlayablesSiriRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKChannelLookupOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKChannelsRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKContentPlayRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKContinueWatchingRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesModificationRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKFavoritesRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKMarkAsWatchedRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateEBSOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateLiveOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayActivityDecorateVODOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKPlayHistoryRemoveRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKRemoveFromPlayHistoryRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSearchWatchListRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSiriBestPlayableForStatsIDsOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSiriSearchRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKSportsFavoriteRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKTopShelfNetworkOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKTopShelfRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKTopShelfUpNextRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKUTSNetworkRequestWrappingOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKUpNextWidgetRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKUserSettingsRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKWatchListModificationRequestOperation : WLKUTSNetworkRequestOperation @end
WATCHLISTKIT_EXPORT @interface WLKCanonicalContainerRequestOperation : WLKCanonicalPlayablesRequestOperation @end

#endif
