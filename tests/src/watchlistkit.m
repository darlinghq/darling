// CFLAGS: -Isrc/private-frameworks/WatchListKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework WatchListKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for WatchListKit.framework (MRC). */

#if !defined(__LP64__)
#error "watchlistkit.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <WatchListKit/WatchListKit.h>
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
#error "watchlistkit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/WatchListKit.framework/Versions/A/WatchListKit";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_OBJC_CLASS_$_WLKAMSMediaProxy", "_OBJC_CLASS_$_WLKAccountMonitor", "_OBJC_CLASS_$_WLKAdamIDToCanonicalIDRequestOperation",
	"_OBJC_CLASS_$_WLKAdamIDToCanonicalIDResponse", "_OBJC_CLASS_$_WLKAddToUpNextRequest", "_OBJC_CLASS_$_WLKAppInstaller", "_OBJC_CLASS_$_WLKAppLibrary",
	"_OBJC_CLASS_$_WLKAppProxy", "_OBJC_CLASS_$_WLKAppSettings", "_OBJC_CLASS_$_WLKAppSettingsFacade", "_OBJC_CLASS_$_WLKArtworkVariant",
	"_OBJC_CLASS_$_WLKArtworkVariantListing", "_OBJC_CLASS_$_WLKAsyncOperation", "_OBJC_CLASS_$_WLKBackgroundUpdateController",
	"_OBJC_CLASS_$_WLKBadgingUtilities", "_OBJC_CLASS_$_WLKBasicContentMetadata", "_OBJC_CLASS_$_WLKBasicContentRequestOperation",
	"_OBJC_CLASS_$_WLKBasicContentRequestResponse", "_OBJC_CLASS_$_WLKBasicEpisodeMetadata", "_OBJC_CLASS_$_WLKBasicMovieMetadata",
	"_OBJC_CLASS_$_WLKBasicSeasonMetadata", "_OBJC_CLASS_$_WLKBasicShowMetadata", "_OBJC_CLASS_$_WLKBasicSportingEventMetadata",
	"_OBJC_CLASS_$_WLKBrowseItem", "_OBJC_CLASS_$_WLKCache", "_OBJC_CLASS_$_WLKCanonicalContainerRequest",
	"_OBJC_CLASS_$_WLKCanonicalContainerRequestOperation", "_OBJC_CLASS_$_WLKCanonicalContainerResponse", "_OBJC_CLASS_$_WLKCanonicalPlayablesRequest",
	"_OBJC_CLASS_$_WLKCanonicalPlayablesRequestOperation", "_OBJC_CLASS_$_WLKCanonicalPlayablesResponse",
	"_OBJC_CLASS_$_WLKCanonicalPlayablesSiriRequestOperation", "_OBJC_CLASS_$_WLKCanonicalPlayablesSiriResponse", "_OBJC_CLASS_$_WLKChannel",
	"_OBJC_CLASS_$_WLKChannelDetails", "_OBJC_CLASS_$_WLKChannelLookupOperation", "_OBJC_CLASS_$_WLKChannelManager", "_OBJC_CLASS_$_WLKChannelResponse",
	"_OBJC_CLASS_$_WLKChannelUtilities", "_OBJC_CLASS_$_WLKChannelsRequestOperation", "_OBJC_CLASS_$_WLKChannelsResponse",
	"_OBJC_CLASS_$_WLKComingSoonInfo", "_OBJC_CLASS_$_WLKConfigurationManager", "_OBJC_CLASS_$_WLKConfigurationRequest",
	"_OBJC_CLASS_$_WLKConsentServiceReporter", "_OBJC_CLASS_$_WLKContentPlayRequest", "_OBJC_CLASS_$_WLKContentPlayRequestOperation",
	"_OBJC_CLASS_$_WLKContentPlayResponse", "_OBJC_CLASS_$_WLKContentRating", "_OBJC_CLASS_$_WLKContinuationMetadata",
	"_OBJC_CLASS_$_WLKContinuationMetadataBase", "_OBJC_CLASS_$_WLKContinueWatchingCollection", "_OBJC_CLASS_$_WLKContinueWatchingRequest",
	"_OBJC_CLASS_$_WLKContinueWatchingRequestOperation", "_OBJC_CLASS_$_WLKContinueWatchingResponse", "_OBJC_CLASS_$_WLKDebouncingQueue",
	"_OBJC_CLASS_$_WLKDecoratedPlaybackSummary", "_OBJC_CLASS_$_WLKDeltaContinuationMetadata", "_OBJC_CLASS_$_WLKDictionaryResponseProcessor",
	"_OBJC_CLASS_$_WLKEvent", "_OBJC_CLASS_$_WLKExternalMediaContentManager", "_OBJC_CLASS_$_WLKFavorite",
	"_OBJC_CLASS_$_WLKFavoritesModificationRequestOperation", "_OBJC_CLASS_$_WLKFavoritesRequest", "_OBJC_CLASS_$_WLKFavoritesRequestOperation",
	"_OBJC_CLASS_$_WLKFeature", "_OBJC_CLASS_$_WLKFeatureEnablement", "_OBJC_CLASS_$_WLKFederatedAnalyticsReporter", "_OBJC_CLASS_$_WLKFederatedPunchout",
	"_OBJC_CLASS_$_WLKGenre", "_OBJC_CLASS_$_WLKLaunchConfiguration", "_OBJC_CLASS_$_WLKLocale", "_OBJC_CLASS_$_WLKLocationManager",
	"_OBJC_CLASS_$_WLKLookupBasedInstallable", "_OBJC_CLASS_$_WLKMarkAsWatchedRequestOperation", "_OBJC_CLASS_$_WLKMescal", "_OBJC_CLASS_$_WLKMovieClip",
	"_OBJC_CLASS_$_WLKMovieClipAsset", "_OBJC_CLASS_$_WLKMovieClipPreviewArtwork", "_OBJC_CLASS_$_WLKNetworkRequestOperation",
	"_OBJC_CLASS_$_WLKNetworkRequestReauthCoordinator", "_OBJC_CLASS_$_WLKNetworkRequestUtilities", "_OBJC_CLASS_$_WLKNotificationCenter",
	"_OBJC_CLASS_$_WLKOfferListing", "_OBJC_CLASS_$_WLKOfferManager", "_OBJC_CLASS_$_WLKOnboarding", "_OBJC_CLASS_$_WLKPlayActivityDecorateEBSOperation",
	"_OBJC_CLASS_$_WLKPlayActivityDecorateLiveOperation", "_OBJC_CLASS_$_WLKPlayActivityDecorateVODOperation", "_OBJC_CLASS_$_WLKPlayActivityMetadata",
	"_OBJC_CLASS_$_WLKPlayEvent", "_OBJC_CLASS_$_WLKPlayHistoryRemoveRequest", "_OBJC_CLASS_$_WLKPlayHistoryRemoveRequestOperation",
	"_OBJC_CLASS_$_WLKPlayable", "_OBJC_CLASS_$_WLKPlayableUtilities", "_OBJC_CLASS_$_WLKPlaybackReporter", "_OBJC_CLASS_$_WLKPlaybackSummary",
	"_OBJC_CLASS_$_WLKPostPlayAutoPlayCache", "_OBJC_CLASS_$_WLKPostPlayAutoPlayManager", "_OBJC_CLASS_$_WLKPostPlayAutoPlaySettings",
	"_OBJC_CLASS_$_WLKPostPlayAutoPlayToggleInterface", "_OBJC_CLASS_$_WLKPrewarming", "_OBJC_CLASS_$_WLKProcessInfo",
	"_OBJC_CLASS_$_WLKPushNotificationMetricsManager", "_OBJC_CLASS_$_WLKReachabilityMonitor", "_OBJC_CLASS_$_WLKRemoveFavoriteRequest",
	"_OBJC_CLASS_$_WLKRemoveFromPlayHistoryRequestOperation", "_OBJC_CLASS_$_WLKRequest", "_OBJC_CLASS_$_WLKRestrictionsObserver",
	"_OBJC_CLASS_$_WLKRottenTomatoesRating", "_OBJC_CLASS_$_WLKSanitizer", "_OBJC_CLASS_$_WLKSchedule", "_OBJC_CLASS_$_WLKSearchWatchListRequest",
	"_OBJC_CLASS_$_WLKSearchWatchListRequestOperation", "_OBJC_CLASS_$_WLKSearchWatchListResponse", "_OBJC_CLASS_$_WLKServerConfigurationResponse",
	"_OBJC_CLASS_$_WLKServerRoute", "_OBJC_CLASS_$_WLKSettingsAMSBagTracker", "_OBJC_CLASS_$_WLKSettingsCloudUtilities",
	"_OBJC_CLASS_$_WLKSettingsLanguageUtilities", "_OBJC_CLASS_$_WLKSettingsModificationRequestOperation", "_OBJC_CLASS_$_WLKSettingsRequestOperation",
	"_OBJC_CLASS_$_WLKSettingsStore", "_OBJC_CLASS_$_WLKSharedFileStorage", "_OBJC_CLASS_$_WLKSiriBestPlayableForStatsIDsOperation",
	"_OBJC_CLASS_$_WLKSiriBestPlayablesRequest", "_OBJC_CLASS_$_WLKSiriBestPlayablesResponse", "_OBJC_CLASS_$_WLKSiriSearchRequest",
	"_OBJC_CLASS_$_WLKSiriSearchRequestOperation", "_OBJC_CLASS_$_WLKSiriSearchResponse", "_OBJC_CLASS_$_WLKSortedKeyDictionary",
	"_OBJC_CLASS_$_WLKSportImageDetails", "_OBJC_CLASS_$_WLKSportsFavorite", "_OBJC_CLASS_$_WLKSportsFavoriteCache",
	"_OBJC_CLASS_$_WLKSportsFavoriteFactory", "_OBJC_CLASS_$_WLKSportsFavoriteManager", "_OBJC_CLASS_$_WLKSportsFavoriteRequestOperation",
	"_OBJC_CLASS_$_WLKSportsFavoriteResponse", "_OBJC_CLASS_$_WLKStoreOffer", "_OBJC_CLASS_$_WLKStoreOfferPeriod", "_OBJC_CLASS_$_WLKStoredConfiguration",
	"_OBJC_CLASS_$_WLKStoredConfigurationManager", "_OBJC_CLASS_$_WLKSubscriptionData", "_OBJC_CLASS_$_WLKSubscriptionDataRequestOperation",
	"_OBJC_CLASS_$_WLKSubscriptionStore", "_OBJC_CLASS_$_WLKSystemPreferencesStore", "_OBJC_CLASS_$_WLKTopShelfNetworkOperation",
	"_OBJC_CLASS_$_WLKTopShelfRequestOperation", "_OBJC_CLASS_$_WLKTopShelfUpNextRequestOperation", "_OBJC_CLASS_$_WLKTransactionScope",
	"_OBJC_CLASS_$_WLKURLBagUtilities", "_OBJC_CLASS_$_WLKURLRequestProperties", "_OBJC_CLASS_$_WLKURLSessionManager",
	"_OBJC_CLASS_$_WLKUTSNetworkRequestOperation", "_OBJC_CLASS_$_WLKUTSNetworkRequestWrappingOperation", "_OBJC_CLASS_$_WLKUpNextDelta",
	"_OBJC_CLASS_$_WLKUpNextDeltaStore", "_OBJC_CLASS_$_WLKUpNextItemCollection", "_OBJC_CLASS_$_WLKUpNextWidgetCacheManager",
	"_OBJC_CLASS_$_WLKUpNextWidgetRequestOperation", "_OBJC_CLASS_$_WLKUserEnvironment", "_OBJC_CLASS_$_WLKUserSettings",
	"_OBJC_CLASS_$_WLKUserSettingsRequestOperation", "_OBJC_CLASS_$_WLKVideo", "_OBJC_CLASS_$_WLKVideoAsset",
	"_OBJC_CLASS_$_WLKWatchListModificationRequestOperation", "_OBJC_CLASS_$_WLKWatchListModificationResponse", "_OBJC_CLASS_$__WLKAppInstallSession",
	"_OBJC_METACLASS_$_WLKAMSMediaProxy", "_OBJC_METACLASS_$_WLKAccountMonitor", "_OBJC_METACLASS_$_WLKAdamIDToCanonicalIDRequestOperation",
	"_OBJC_METACLASS_$_WLKAdamIDToCanonicalIDResponse", "_OBJC_METACLASS_$_WLKAddToUpNextRequest", "_OBJC_METACLASS_$_WLKAppInstaller",
	"_OBJC_METACLASS_$_WLKAppLibrary", "_OBJC_METACLASS_$_WLKAppProxy", "_OBJC_METACLASS_$_WLKAppSettings", "_OBJC_METACLASS_$_WLKAppSettingsFacade",
	"_OBJC_METACLASS_$_WLKArtworkVariant", "_OBJC_METACLASS_$_WLKArtworkVariantListing", "_OBJC_METACLASS_$_WLKAsyncOperation",
	"_OBJC_METACLASS_$_WLKBackgroundUpdateController", "_OBJC_METACLASS_$_WLKBadgingUtilities", "_OBJC_METACLASS_$_WLKBasicContentMetadata",
	"_OBJC_METACLASS_$_WLKBasicContentRequestOperation", "_OBJC_METACLASS_$_WLKBasicContentRequestResponse", "_OBJC_METACLASS_$_WLKBasicEpisodeMetadata",
	"_OBJC_METACLASS_$_WLKBasicMovieMetadata", "_OBJC_METACLASS_$_WLKBasicSeasonMetadata", "_OBJC_METACLASS_$_WLKBasicShowMetadata",
	"_OBJC_METACLASS_$_WLKBasicSportingEventMetadata", "_OBJC_METACLASS_$_WLKBrowseItem", "_OBJC_METACLASS_$_WLKCache",
	"_OBJC_METACLASS_$_WLKCanonicalContainerRequest", "_OBJC_METACLASS_$_WLKCanonicalContainerRequestOperation",
	"_OBJC_METACLASS_$_WLKCanonicalContainerResponse", "_OBJC_METACLASS_$_WLKCanonicalPlayablesRequest",
	"_OBJC_METACLASS_$_WLKCanonicalPlayablesRequestOperation", "_OBJC_METACLASS_$_WLKCanonicalPlayablesResponse",
	"_OBJC_METACLASS_$_WLKCanonicalPlayablesSiriRequestOperation", "_OBJC_METACLASS_$_WLKCanonicalPlayablesSiriResponse", "_OBJC_METACLASS_$_WLKChannel",
	"_OBJC_METACLASS_$_WLKChannelDetails", "_OBJC_METACLASS_$_WLKChannelLookupOperation", "_OBJC_METACLASS_$_WLKChannelManager",
	"_OBJC_METACLASS_$_WLKChannelResponse", "_OBJC_METACLASS_$_WLKChannelUtilities", "_OBJC_METACLASS_$_WLKChannelsRequestOperation",
	"_OBJC_METACLASS_$_WLKChannelsResponse", "_OBJC_METACLASS_$_WLKComingSoonInfo", "_OBJC_METACLASS_$_WLKConfigurationManager",
	"_OBJC_METACLASS_$_WLKConfigurationRequest", "_OBJC_METACLASS_$_WLKConsentServiceReporter", "_OBJC_METACLASS_$_WLKContentPlayRequest",
	"_OBJC_METACLASS_$_WLKContentPlayRequestOperation", "_OBJC_METACLASS_$_WLKContentPlayResponse", "_OBJC_METACLASS_$_WLKContentRating",
	"_OBJC_METACLASS_$_WLKContinuationMetadata", "_OBJC_METACLASS_$_WLKContinuationMetadataBase", "_OBJC_METACLASS_$_WLKContinueWatchingCollection",
	"_OBJC_METACLASS_$_WLKContinueWatchingRequest", "_OBJC_METACLASS_$_WLKContinueWatchingRequestOperation",
	"_OBJC_METACLASS_$_WLKContinueWatchingResponse", "_OBJC_METACLASS_$_WLKDebouncingQueue", "_OBJC_METACLASS_$_WLKDecoratedPlaybackSummary",
	"_OBJC_METACLASS_$_WLKDeltaContinuationMetadata", "_OBJC_METACLASS_$_WLKDictionaryResponseProcessor", "_OBJC_METACLASS_$_WLKEvent",
	"_OBJC_METACLASS_$_WLKExternalMediaContentManager", "_OBJC_METACLASS_$_WLKFavorite", "_OBJC_METACLASS_$_WLKFavoritesModificationRequestOperation",
	"_OBJC_METACLASS_$_WLKFavoritesRequest", "_OBJC_METACLASS_$_WLKFavoritesRequestOperation", "_OBJC_METACLASS_$_WLKFeature",
	"_OBJC_METACLASS_$_WLKFeatureEnablement", "_OBJC_METACLASS_$_WLKFederatedAnalyticsReporter", "_OBJC_METACLASS_$_WLKFederatedPunchout",
	"_OBJC_METACLASS_$_WLKGenre", "_OBJC_METACLASS_$_WLKLaunchConfiguration", "_OBJC_METACLASS_$_WLKLocale", "_OBJC_METACLASS_$_WLKLocationManager",
	"_OBJC_METACLASS_$_WLKLookupBasedInstallable", "_OBJC_METACLASS_$_WLKMarkAsWatchedRequestOperation", "_OBJC_METACLASS_$_WLKMescal",
	"_OBJC_METACLASS_$_WLKMovieClip", "_OBJC_METACLASS_$_WLKMovieClipAsset", "_OBJC_METACLASS_$_WLKMovieClipPreviewArtwork",
	"_OBJC_METACLASS_$_WLKNetworkRequestOperation", "_OBJC_METACLASS_$_WLKNetworkRequestReauthCoordinator", "_OBJC_METACLASS_$_WLKNetworkRequestUtilities",
	"_OBJC_METACLASS_$_WLKNotificationCenter", "_OBJC_METACLASS_$_WLKOfferListing", "_OBJC_METACLASS_$_WLKOfferManager", "_OBJC_METACLASS_$_WLKOnboarding",
	"_OBJC_METACLASS_$_WLKPlayActivityDecorateEBSOperation", "_OBJC_METACLASS_$_WLKPlayActivityDecorateLiveOperation",
	"_OBJC_METACLASS_$_WLKPlayActivityDecorateVODOperation", "_OBJC_METACLASS_$_WLKPlayActivityMetadata", "_OBJC_METACLASS_$_WLKPlayEvent",
	"_OBJC_METACLASS_$_WLKPlayHistoryRemoveRequest", "_OBJC_METACLASS_$_WLKPlayHistoryRemoveRequestOperation", "_OBJC_METACLASS_$_WLKPlayable",
	"_OBJC_METACLASS_$_WLKPlayableUtilities", "_OBJC_METACLASS_$_WLKPlaybackReporter", "_OBJC_METACLASS_$_WLKPlaybackSummary",
	"_OBJC_METACLASS_$_WLKPostPlayAutoPlayCache", "_OBJC_METACLASS_$_WLKPostPlayAutoPlayManager", "_OBJC_METACLASS_$_WLKPostPlayAutoPlaySettings",
	"_OBJC_METACLASS_$_WLKPostPlayAutoPlayToggleInterface", "_OBJC_METACLASS_$_WLKPrewarming", "_OBJC_METACLASS_$_WLKProcessInfo",
	"_OBJC_METACLASS_$_WLKPushNotificationMetricsManager", "_OBJC_METACLASS_$_WLKReachabilityMonitor", "_OBJC_METACLASS_$_WLKRemoveFavoriteRequest",
	"_OBJC_METACLASS_$_WLKRemoveFromPlayHistoryRequestOperation", "_OBJC_METACLASS_$_WLKRequest", "_OBJC_METACLASS_$_WLKRestrictionsObserver",
	"_OBJC_METACLASS_$_WLKRottenTomatoesRating", "_OBJC_METACLASS_$_WLKSanitizer", "_OBJC_METACLASS_$_WLKSchedule",
	"_OBJC_METACLASS_$_WLKSearchWatchListRequest", "_OBJC_METACLASS_$_WLKSearchWatchListRequestOperation", "_OBJC_METACLASS_$_WLKSearchWatchListResponse",
	"_OBJC_METACLASS_$_WLKServerConfigurationResponse", "_OBJC_METACLASS_$_WLKServerRoute", "_OBJC_METACLASS_$_WLKSettingsAMSBagTracker",
	"_OBJC_METACLASS_$_WLKSettingsCloudUtilities", "_OBJC_METACLASS_$_WLKSettingsLanguageUtilities",
	"_OBJC_METACLASS_$_WLKSettingsModificationRequestOperation", "_OBJC_METACLASS_$_WLKSettingsRequestOperation", "_OBJC_METACLASS_$_WLKSettingsStore",
	"_OBJC_METACLASS_$_WLKSharedFileStorage", "_OBJC_METACLASS_$_WLKSiriBestPlayableForStatsIDsOperation", "_OBJC_METACLASS_$_WLKSiriBestPlayablesRequest",
	"_OBJC_METACLASS_$_WLKSiriBestPlayablesResponse", "_OBJC_METACLASS_$_WLKSiriSearchRequest", "_OBJC_METACLASS_$_WLKSiriSearchRequestOperation",
	"_OBJC_METACLASS_$_WLKSiriSearchResponse", "_OBJC_METACLASS_$_WLKSortedKeyDictionary", "_OBJC_METACLASS_$_WLKSportImageDetails",
	"_OBJC_METACLASS_$_WLKSportsFavorite", "_OBJC_METACLASS_$_WLKSportsFavoriteCache", "_OBJC_METACLASS_$_WLKSportsFavoriteFactory",
	"_OBJC_METACLASS_$_WLKSportsFavoriteManager", "_OBJC_METACLASS_$_WLKSportsFavoriteRequestOperation", "_OBJC_METACLASS_$_WLKSportsFavoriteResponse",
	"_OBJC_METACLASS_$_WLKStoreOffer", "_OBJC_METACLASS_$_WLKStoreOfferPeriod", "_OBJC_METACLASS_$_WLKStoredConfiguration",
	"_OBJC_METACLASS_$_WLKStoredConfigurationManager", "_OBJC_METACLASS_$_WLKSubscriptionData", "_OBJC_METACLASS_$_WLKSubscriptionDataRequestOperation",
	"_OBJC_METACLASS_$_WLKSubscriptionStore", "_OBJC_METACLASS_$_WLKSystemPreferencesStore", "_OBJC_METACLASS_$_WLKTopShelfNetworkOperation",
	"_OBJC_METACLASS_$_WLKTopShelfRequestOperation", "_OBJC_METACLASS_$_WLKTopShelfUpNextRequestOperation", "_OBJC_METACLASS_$_WLKTransactionScope",
	"_OBJC_METACLASS_$_WLKURLBagUtilities", "_OBJC_METACLASS_$_WLKURLRequestProperties", "_OBJC_METACLASS_$_WLKURLSessionManager",
	"_OBJC_METACLASS_$_WLKUTSNetworkRequestOperation", "_OBJC_METACLASS_$_WLKUTSNetworkRequestWrappingOperation", "_OBJC_METACLASS_$_WLKUpNextDelta",
	"_OBJC_METACLASS_$_WLKUpNextDeltaStore", "_OBJC_METACLASS_$_WLKUpNextItemCollection", "_OBJC_METACLASS_$_WLKUpNextWidgetCacheManager",
	"_OBJC_METACLASS_$_WLKUpNextWidgetRequestOperation", "_OBJC_METACLASS_$_WLKUserEnvironment", "_OBJC_METACLASS_$_WLKUserSettings",
	"_OBJC_METACLASS_$_WLKUserSettingsRequestOperation", "_OBJC_METACLASS_$_WLKVideo", "_OBJC_METACLASS_$_WLKVideoAsset",
	"_OBJC_METACLASS_$_WLKWatchListModificationRequestOperation", "_OBJC_METACLASS_$_WLKWatchListModificationResponse",
	"_OBJC_METACLASS_$__WLKAppInstallSession", "_TVASDefaultSupportPath", "_TVASTVAppGroupSharedContainer", "_TVAppExtensionBundleID",
	"_TVProductPageExtensionBundleID", "_VideosAppAppearanceOptionDark", "_VideosAppAppearanceOptionLight", "_VideosAppAppearanceOptionSystem",
	"_VideosDownloadQualityValueBestQuality", "_VideosDownloadQualityValueGoodQuality", "_VideosLanguagesAutoSentinelValue",
	"_VideosPlaybackQualityValueBestQuality", "_VideosPlaybackQualityValueGoodQuality", "_VideosPreferencesDomain", "_WLKAPIVersion",
	"_WLKAPIVersionOverride", "_WLKAccountMonitorAccountDidChange", "_WLKAccountMontiorStoreFrontDidChange", "_WLKAddToUpNextRequestErrorDomain",
	"_WLKAggressiveNetworkRequestTimeout", "_WLKAppInstallerErrorDomain", "_WLKAppLibraryDidChangeNotification",
	"_WLKAppLibraryDidChangeNotificationInstalledChangesKey", "_WLKAppLibraryDidChangeNotificationSubscribedChangesKey",
	"_WLKAppLibraryDidChangeNotificationSubscriptionInfoChangesKey", "_WLKAppLibraryDidChangeNotificationTestChangesKey", "_WLKAppLibraryKeyInstalled",
	"_WLKAppLibraryKeyNonConforming", "_WLKAppLibraryKeySubscribed", "_WLKAppLibraryKeySubscriptionInfo", "_WLKAppLibraryKeyTest",
	"_WLKAppLibraryTVAppDidInstallNotification", "_WLKAppProxyDictionaryForDemoBundleID", "_WLKAppProxyDictionaryForLSApplicationRecord",
	"_WLKAppProxyForLSApplicationRecord", "_WLKAppProxyKeyBundleIdentifier", "_WLKAppProxyKeyIsAppStoreVendable", "_WLKAppProxyKeyIsBeta",
	"_WLKAppProxyKeyIsEntitled", "_WLKAppProxyKeyIsSystem", "_WLKAppProxyKeyItemID", "_WLKAppProxyKeySubscriptionInfo", "_WLKAppProxyKeySupportsTVApp",
	"_WLKAppProxyKeyVersion", "_WLKAppVisibilityLogObject", "_WLKArrayAdditionsKey", "_WLKArrayDeletionsKey",
	"_WLKAutoPlayIsWaitingForConnectionCacheStatusKey", "_WLKAutoPlayNextEpisodeCacheStatusKey", "_WLKAutoPlayRecommendedItemsCacheStatusKey",
	"_WLKBackgroundUpdateRequestedNotification", "_WLKBaseURLOverride", "_WLKBaseURLReturningError", "_WLKBulletinTimeoutOverride", "_WLKCancelledError",
	"_WLKCancelledErrorWithUnderlyingError", "_WLKCanonicalContainerResponseSeasonKeySeasonID", "_WLKCanonicalContainerResponseSeasonKeyiTunesID",
	"_WLKCanonicalPlayablesRequestProfileSheet", "_WLKChannelDetailsKeyRateLimitBurstKey", "_WLKChannelDetailsKeyRateLimitRateKey",
	"_WLKChannelUtilitiesChannelIDiTunes", "_WLKChannelsRequestOperationEndpoint", "_WLKCheckAuthentication", "_WLKConfigurationDidChangeNotification",
	"_WLKConfigurationStorageKeyActiveUser", "_WLKConfigurationStorageKeyRRKVP", "_WLKConfigurationStorageKeyRoot", "_WLKConfigurationStorageKeyTimestamp",
	"_WLKConfigurationStorageKeyUTSC", "_WLKConfigurationStorageKeyVPPAState", "_WLKConfigurationUTSKDidChangeNotification",
	"_WLKConnectionClientInterface", "_WLKConnectionServerInterface", "_WLKContinueWatchingRequestDidCompleteNotification", "_WLKCurrentAPIVersion",
	"_WLKCurrentProtocolVersion", "_WLKDefaultNetworkRequestTimeout", "_WLKDefaultSupportPath", "_WLKDefaultsDomain",
	"_WLKDidReportPlaybackDistributedNotification", "_WLKDidReportPlaybackDistributedNotificationUserInfoDataKey", "_WLKDurationIndefinite",
	"_WLKDurationUnknown", "_WLKEntitlementPlaybackReport", "_WLKEntitlementSuppression", "_WLKEntitlementWatchList", "_WLKError",
	"_WLKErrorCodeCancelledDescription", "_WLKErrorDomain", "_WLKFetchBaseURLWithCompletion", "_WLKFetchIsBubbleTipEnabled", "_WLKFetchIsSportsEnabled",
	"_WLKFetchIsSportsFavoritesEnabled", "_WLKFetchNotificationCategories", "_WLKFetchNowPlayingEnabled", "_WLKFetchNowPlayingEnabledReturningError",
	"_WLKFetchPrivacyAcknowledgementURLWithCompletionHandler", "_WLKGDPRPrivacyIdentifier", "_WLKHTTPStatusCodeForAMSError", "_WLKHeaderKeyCorrelationKey",
	"_WLKHeaderKeyResponseTime", "_WLKIgnoreHTTPCacheOverride", "_WLKIsDaemon", "_WLKIsLocationEnabled", "_WLKIsNLSBubbleTipEnabled",
	"_WLKIsNLSBubbleTipEnabledInCache", "_WLKIsNewsApp", "_WLKIsRegulatedSKU", "_WLKIsRunningTest", "_WLKIsSandboxed", "_WLKIsSportsEnabled",
	"_WLKIsSportsFavoritesEnabled", "_WLKIsTVApp", "_WLKIsTVAppEnabled", "_WLKIsTool", "_WLKIsWatchlisttool", "_WLKLaunchOptionsForPlayback",
	"_WLKLocationEnabledOverride", "_WLKLocationKeyLatitude", "_WLKLocationKeyLongitude", "_WLKLocationKeySecondsSinceEpoch",
	"_WLKLocationManagerAuthorizationStatusDidChangeNotification", "_WLKLocationManagerLocationDidChangeNotification",
	"_WLKLocationManagerNotificationUserInfoStatusKey", "_WLKMediaAPIClientIdentifier", "_WLKMediaAPIClientVersion", "_WLKMetricsBadgeActionKeyDetails",
	"_WLKMetricsBadgeActionKeyEventType", "_WLKMetricsBadgeActionKeyItscg", "_WLKMetricsBadgeActionKeyItsct",
	"_WLKMetricsBadgeActionKeyMarketingCampaignGroup", "_WLKMetricsBadgeActionKeyMarketingCampaignToken", "_WLKMetricsBadgeActionKeyMetrics",
	"_WLKMetricsBadgeActionKeyNotificationId", "_WLKMetricsBadgeActionKeyNotificationType", "_WLKMetricsNotificationsReportingTopic",
	"_WLKModelContextKeyCanonicalID", "_WLKModelContextKeyChannels", "_WLKMovieClipAssetFlavorVideoHD1080p", "_WLKMovieClipAssetFlavorVideoHD720p",
	"_WLKMovieClipAssetFlavorVideoSD", "_WLKMovieClipAssetFlavorVideoSD480p", "_WLKMySportsCacheFavoritesKey",
	"_WLKMySportsCacheFavoritesLastModifiedDateKey", "_WLKMySportsCacheOnboardingStatusKey", "_WLKMySportsCacheOnboardingStatusLastModifiedDateKey",
	"_WLKNetworkRequestOptionsUseSharedCache", "_WLKNetworkSignpostLogObject", "_WLKNetworkingLogObject", "_WLKNewsAppBundleID",
	"_WLKNotificationActionMetricsDefaultsKey", "_WLKNotificationBadgeIdentifierDefaultsKey", "_WLKNotificationListOfODJBadges",
	"_WLKNotificationsBadgingIdentifierDefaultValue", "_WLKNotificationsKeyActionMetrics", "_WLKNotificationsKeyActionURL",
	"_WLKNotificationsKeyAppearance", "_WLKNotificationsKeyBannerOnly", "_WLKNotificationsKeyBody", "_WLKNotificationsKeyButtonType",
	"_WLKNotificationsKeyCategory", "_WLKNotificationsKeyExpirationDate", "_WLKNotificationsKeyFooter", "_WLKNotificationsKeyIdentifier",
	"_WLKNotificationsKeyImageData", "_WLKNotificationsKeyInterruptionLevel", "_WLKNotificationsKeyIsSession", "_WLKNotificationsKeyMetrics",
	"_WLKNotificationsKeyNotificationSubType", "_WLKNotificationsKeySound", "_WLKNotificationsKeySource", "_WLKNotificationsKeySymbolName",
	"_WLKNotificationsKeyThreadID", "_WLKNotificationsKeyTimeout", "_WLKNotificationsKeyTitle", "_WLKNotificationsKeyType", "_WLKNotificationsKeyUserInfo",
	"_WLKNotificationsOnActionKeyReason", "_WLKNotificationsOnActionKeyReasonActivation", "_WLKNotificationsOnActionKeyReasonDeclinedByUser",
	"_WLKNotificationsOnActionKeyReasonDisabled", "_WLKNotificationsOnActionKeyReasonDismissed", "_WLKNotificationsOnActionKeyReasonFailedToPresent",
	"_WLKNotificationsOnActionKeyReasonInterrupted", "_WLKNotificationsOnActionKeyReasonSession", "_WLKNotificationsOnActionKeyReasonSystemEvent",
	"_WLKNotificationsOnActionKeyReasonTimedOut", "_WLKNotificationsSoundDefaultValue", "_WLKNotificationsSoundSilent",
	"_WLKNotificationsUserDefaultsKeyBadgeIdentifiers", "_WLKNotificationsUserDefaultsKeyBadgingSystemMigrated", "_WLKOfferManagerErrorDomain",
	"_WLKOfferManagerKeyBadgeId", "_WLKPlayablePunchoutUrlKeyOpen", "_WLKPlayablePunchoutUrlKeyPlay", "_WLKPlaybackTrackingLogObject", "_WLKPlistClasses",
	"_WLKPostPlayAutoPlayCheckHasActiveAccount", "_WLKPostPlayAutoPlayErrorDomain", "_WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification",
	"_WLKPostPlayAutoPlayRecommendedItemsSettingChangedNotification", "_WLKPostPlayAutoPlaySettingChangedNotificationErrorKey",
	"_WLKPostPlayAutoPlaySettingChangedNotificationStatusKey", "_WLKPrewarmSubscriptionDataDidComplete", "_WLKPrewarmSubscriptionDataNotificationErrorKey",
	"_WLKProtocolVersion", "_WLKProtocolVersionOverride", "_WLKPushNotificationsLogObject", "_WLKReachabilityMonitorReachabilityDidChange",
	"_WLKReachabilityMonitorWifiDidChange", "_WLKRemoveFavoriteRequestErrorDomain", "_WLKRequireNonNilParameter", "_WLKRequireParameterIsKindOfClass",
	"_WLKRestrictionsCountryCode", "_WLKRestrictionsDidChangeNotification", "_WLKRestrictionsMaximumEffectiveAppRanking",
	"_WLKRestrictionsMaximumEffectiveMovieRanking", "_WLKRestrictionsMaximumEffectiveTVShowRanking", "_WLKRetryOnBackgroundTimeOutJSOverride",
	"_WLKSearchWatchListRequestContentTypeEpisode", "_WLKSearchWatchListRequestContentTypeMovie", "_WLKSearchWatchListRequestContentTypeSeason",
	"_WLKSearchWatchListRequestContentTypeShow", "_WLKSearchWatchListRequestOptionCanonicalID", "_WLKSearchWatchListRequestOptionContentType",
	"_WLKSearchWatchListRequestOptionLocale", "_WLKSearchWatchListRequestOptionTitle", "_WLKServerConfigurationResponseKeyApplicationProperties",
	"_WLKServerConfigurationResponseKeyEnvironmentHash", "_WLKServerConfigurationResponseKeyExpirationDate",
	"_WLKServerConfigurationResponseKeyFavoritesSyncEnabled", "_WLKServerConfigurationResponseKeyFeatures",
	"_WLKServerConfigurationResponseKeyFeaturesLOH", "_WLKServerConfigurationResponseKeyFeaturesNLSBubbleTip",
	"_WLKServerConfigurationResponseKeyFeaturesSeasonTitles", "_WLKServerConfigurationResponseKeyFeaturesSports",
	"_WLKServerConfigurationResponseKeyFeaturesSportsFavorites", "_WLKServerConfigurationResponseKeyFeaturesTopShelf",
	"_WLKServerConfigurationResponseKeyFeaturesUNW", "_WLKServerConfigurationResponseKeyPlayActivityURL",
	"_WLKServerConfigurationResponseKeyRequiredKVPDefault", "_WLKServerConfigurationResponseKeyRequiredKVPURL",
	"_WLKServerConfigurationResponseKeyRequiredKeyValuePairs", "_WLKServerConfigurationResponseKeyRequiredParamsType",
	"_WLKServerConfigurationResponseKeyRequiredRequestKVPMap", "_WLKServerConfigurationResponseKeyResponse", "_WLKServerConfigurationResponseKeyRoutes",
	"_WLKServerConfigurationResponseKeySearchReportConcern", "_WLKServerConfigurationResponseKeyUTSK", "_WLKServerConfigurationResponseKeyUTSKProperties",
	"_WLKServerConfigurationResponseKeyUserProperties", "_WLKServerConfigurationResponseKeyVPPA",
	"_WLKServerConfigurationResponseKeyVPPASessionDurationV3", "_WLKServerConfigurationResponseKeyVPPAStateV3", "_WLKServerRouteKeyRequiredKVPDefault",
	"_WLKSettingsClearPlayHistoryNotification", "_WLKSettingsDidChangeNotification", "_WLKSettingsPreferencesKeyLastSyncDate",
	"_WLKSettingsSyncObjectKeyApps", "_WLKSettingsSyncObjectKeyAppsChannelID", "_WLKSettingsSyncObjectKeyAppsCreated",
	"_WLKSettingsSyncObjectKeyAppsEnabled", "_WLKSettingsSyncObjectKeyAppsExternalID", "_WLKSettingsSyncObjectKeyAppsModified",
	"_WLKSettingsSyncObjectKeyAppsRemoveCmd", "_WLKSettingsSyncObjectKeyDeleteCmd", "_WLKSettingsSyncObjectKeyForceUpdateCmd",
	"_WLKSettingsSyncObjectKeyOptedIn", "_WLKSettingsSyncObjectKeyResetAccountCmd", "_WLKSettingsSyncObjectKeyToken",
	"_WLKSettingsSyncObjectKeyiOSMigrated", "_WLKSettingsSyncObjectKeytvOSMigrated", "_WLKShouldRunInProcess", "_WLKSiriActionsLogObject",
	"_WLKSiriSearchRequestContentTypeEpisode", "_WLKSiriSearchRequestContentTypeMovie", "_WLKSiriSearchRequestContentTypeSeason",
	"_WLKSiriSearchRequestContentTypeShow", "_WLKSiriSearchRequestOptionCanonicalID", "_WLKSiriSearchRequestOptionContentType",
	"_WLKSiriSearchRequestOptionLocale", "_WLKSiriSearchRequestOptionTitle", "_WLKSportsEnabledOverride", "_WLKSportsFavoriteErrorDomain",
	"_WLKSportsFavoriteImageKeyMasterArtLogo", "_WLKSportsFavoriteImageKeyTeamLogo", "_WLKSportsFavoriteSyncCompletionNotification",
	"_WLKSportsFavoriteSyncCompletionNotificationErrorKey", "_WLKSportsFavoriteSyncCompletionNotificationFavoritesKey",
	"_WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey", "_WLKSportsFavoriteSyncSettingChangedNotification",
	"_WLKSportsFavoriteSyncSettingChangedNotificationErrorKey", "_WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey",
	"_WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey", "_WLKSportsFavoritesEnabledOverride", "_WLKSportsFavoritesNewsAppCallerID",
	"_WLKStartupSignpostLogObject", "_WLKStoreOfferPeriodTypeDay", "_WLKStoreOfferPeriodTypeMonth", "_WLKStoreOfferPeriodTypeYear",
	"_WLKStoredConfigurationDidChangeDispatchNotification", "_WLKSubscriptionDataKeyAccount", "_WLKSubscriptionDataKeyFamily",
	"_WLKSubscriptionDataKeySubscription", "_WLKSubscriptionDataSubsKeyAdamID", "_WLKSubscriptionDataSubsKeyEligibility",
	"_WLKSubscriptionDataSubsKeyExpirationDate", "_WLKSubscriptionDataSubsKeyIsActive", "_WLKSubscriptionDataSubsKeyType",
	"_WLKSubscriptionDataSubsKeyTypeChannel", "_WLKSubscriptionDataSubsKeyTypeTVPlus", "_WLKSubscriptionIdentifierForBundleID",
	"_WLKSubscriptionStoreSubscriptionDataDidChange", "_WLKSubscriptionSyncLogObject", "_WLKSystemLogObject", "_WLKSystemSettingsDebugOverride",
	"_WLKTVAppBundleID", "_WLKTVAppEnabledOverride", "_WLKTVAppGroupSharedContainer", "_WLKTVDomain",
	"_WLKUserSettingsResponseKeyBrandSidebarSettingsIsHidden", "_WLKUserSettingsResponseKeyBrandSidebarSettingsIsPinned", "_WLKViewServiceAccountNameKey",
	"_WLKViewServiceAppBundlesKey", "_WLKXPCSafeErrorFromError", "_WatchListKitVersionNumber", "_WatchListKitVersionString", "__CoderKeyBackingDictionary",
	"__DeltaKeyChanges", "__DeltaKeyExpiration", "__DeltaKeyImages", "__DeltaKeyTimeStamp", "__DeltaKeyWidgetImages", "__PrewarmSemaphoreTimeout",
	"__TemporalTolerance", "__WLKAppLibraryDidChangeNotification", "__WLKChannelUtilitesDataShouldRefreshInternal", "__WLKOfferPeriodKeyDuration",
	"__WLKOfferPeriodKeyType", "__WLKPostPlayAutoPlayNextEpisodeStatusChangedCrossProcessNotification",
	"__WLKPostPlayAutoPlayRecommendedItemsStatusChangedCrossProcessNotification", "__WLKSmootEntitlementKey", "__WLKSportsFavoriteCacheSyncNotification",
	"__WLKSportsFavoriteOptInStatusChangedNotification", "__WLKSubscriptionStoreSubscriptionDataDidChangeInternal", "__WLKSupportsTVInfoPlistKey",
	"__WLKSystemSubscriptionPID", "__WLKUserEnvironmentPlatform", "__WLKUserEnvironmentPlatformCompanion", "__WLKUserEnvironmentPlatformMac",
	"__WLKUserEnvironmentPlatformPad", "__WLKUserEnvironmentPlatformPadExtension", "__WLKUserEnvironmentPlatformPhone",
	"__WLKUserEnvironmentPlatformPhoneExtension", "__WLKUserEnvironmentPlatformTV", "__WLKUserEnvironmentPlatformVision",
	"__WLKUserEnvironmentPlatformWatch", "___WLKLocationManagerLocationDidChangeNotification", "___WLKPreferencesDidChangeNotification",
	"___WLKSettingsDidChangeNotification", "___initLock", "__iTunesPreferenceForKey", "__isStagingProfileInstalled",
	"__wlk_VSActiveSubscriptionsDidChangeNotification", "_kBagAcknowledgePrivacyLink", "_kBagKeyFederatedPunchoutExtensionTTL",
	"_kBagKeyFederatedPunchoutResumeTimeEpsilon", "_kBagKeyFederatedPunchoutTTL", "_kBagKeyGetWatchListSettings", "_kBagKeyMescalCertificateURL",
	"_kBagKeyMescalSetupURL", "_kBagKeyMescalSignedActions", "_kBagKeyMescalSignedRequests", "_kBagKeyMescalSignedResponses", "_kBagKeyMetrics",
	"_kBagKeyMetricsURL", "_kBagKeyPushNotificationsEnvironment", "_kBagKeySubscriptionStatusEndpointURL", "_kBagKeySubscriptionStatusMaxAgeInSeconds",
	"_kBagKeyTrustedDomains", "_kBagKeyUVSearchEnabledNotificationTypes", "_kBagKeyUVSearchInitConfigGetURLLengthLimit", "_kBagKeyUVSearchLocationEnabled",
	"_kBagKeyUVSearchMaxLocalSettingsAgeSeconds", "_kBagKeyUVSearchNowPlayingEnabled", "_kBagKeyUVSearchNowSportsEnabled",
	"_kBagKeyUVSearchRoutesInitConfigPath", "_kBagKeyUVSearchRoutesInitConfigPathV3", "_kBagKeyUVSearchUtsApiBaseURL", "_kBagKeyUpdateWatchListSettings",
	"_kMetricsEventKeyCriteria", "_kMetricsEventKeyCriteriaAlertSetting", "_kMetricsEventKeyCriteriaAlertStyle",
	"_kMetricsEventKeyCriteriaAuthorizationStatus", "_kMetricsEventKeyCriteriaBadgeSetting", "_kMetricsEventKeyCriteriaCarPlaySetting",
	"_kMetricsEventKeyCriteriaCriticalAlertSetting", "_kMetricsEventKeyCriteriaDirectMessagesSetting", "_kMetricsEventKeyCriteriaDisplayScheduledTime",
	"_kMetricsEventKeyCriteriaExplicitEnabled", "_kMetricsEventKeyCriteriaGroupingSetting", "_kMetricsEventKeyCriteriaLockScreenSetting",
	"_kMetricsEventKeyCriteriaNotificationCenterSetting", "_kMetricsEventKeyCriteriaProvidesAppNotificationSettings",
	"_kMetricsEventKeyCriteriaScheduledDeliverySetting", "_kMetricsEventKeyCriteriaShowPreviewsSetting", "_kMetricsEventKeyCriteriaSoundSetting",
	"_kMetricsEventKeyCriteriaSubsections", "_kMetricsEventKeyCriteriaTimeSensitiveSetting", "_kServerConfigurationUTSKExpiredHeaderKey",
	"_kServerConfigurationUTSKHeaderKey", "_kWLKInternalSubsystem", "_kWelcomeVideoKeyPath", "_subscriptionSyncInProgress",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"TVASTVAppGroupSharedContainer", "group.tvappservices.container"}, {"TVAppExtensionBundleID", "com.apple.VideosUI.TVAppExtension"},
	{"TVProductPageExtensionBundleID", "com.apple.VideosUI.TVProductPageExtension"}, {"VideosAppAppearanceOptionDark", "DarkAppearanceOption"},
	{"VideosAppAppearanceOptionLight", "LightAppearanceOption"}, {"VideosAppAppearanceOptionSystem", "SystemAppearanceOption"},
	{"VideosDownloadQualityValueBestQuality", "BestQualityDownload"}, {"VideosDownloadQualityValueGoodQuality", "GoodQualityDownload"},
	{"VideosLanguagesAutoSentinelValue", "AUTO_SENTINEL_VALUE"}, {"VideosPlaybackQualityValueBestQuality", "BestQuality"},
	{"VideosPlaybackQualityValueGoodQuality", "GoodQuality"}, {"VideosPreferencesDomain", "com.apple.videos-preferences"},
	{"WLKAccountMonitorAccountDidChange", "WLKAccountMonitorAccountDidChange"},
	{"WLKAccountMontiorStoreFrontDidChange", "WLKAccountMontiorStoreFrontDidChange"},
	{"WLKAddToUpNextRequestErrorDomain", "WLKAddToUpNextRequestErrorDomain"}, {"WLKAppInstallerErrorDomain", "WLKAppInstallerErrorDomain"},
	{"WLKAppLibraryDidChangeNotification", "WLKAppLibraryDidChangeNotification"},
	{"WLKAppLibraryDidChangeNotificationInstalledChangesKey", "InstalledChanges"},
	{"WLKAppLibraryDidChangeNotificationSubscribedChangesKey", "SubscribedChanges"},
	{"WLKAppLibraryDidChangeNotificationSubscriptionInfoChangesKey", "SubscriptionInfoChanges"},
	{"WLKAppLibraryDidChangeNotificationTestChangesKey", "TestChanges"}, {"WLKAppLibraryKeyInstalled", "Installed"},
	{"WLKAppLibraryKeyNonConforming", "NonConforming"}, {"WLKAppLibraryKeySubscribed", "Subscribed"},
	{"WLKAppLibraryKeySubscriptionInfo", "SubscriptionInfo"}, {"WLKAppLibraryKeyTest", "Test"},
	{"WLKAppLibraryTVAppDidInstallNotification", "WLKAppLibraryTVAppDidInstallNotification"},
	{"WLKAppProxyKeyBundleIdentifier", "WLKAppProxy.bundleIdentifier"}, {"WLKAppProxyKeyIsAppStoreVendable", "WLKAppProxy.isAppStoreVendable"},
	{"WLKAppProxyKeyIsBeta", "WLKAppProxy.isBeta"}, {"WLKAppProxyKeyIsEntitled", "WLKAppProxy.isEntitled"},
	{"WLKAppProxyKeyIsSystem", "WLKAppProxy.isSystem"}, {"WLKAppProxyKeyItemID", "WLKAppProxy.itemID"},
	{"WLKAppProxyKeySubscriptionInfo", "WLKAppProxy.subscriptionInfo"}, {"WLKAppProxyKeySupportsTVApp", "WLKAppProxy.supportsTVApp"},
	{"WLKAppProxyKeyVersion", "WLKAppProxy.version"}, {"WLKArrayAdditionsKey", "additions"}, {"WLKArrayDeletionsKey", "deletions"},
	{"WLKAutoPlayIsWaitingForConnectionCacheStatusKey", "auto-play-is-waiting-for-connection-status"},
	{"WLKAutoPlayNextEpisodeCacheStatusKey", "auto-play-next-episode-status"},
	{"WLKAutoPlayRecommendedItemsCacheStatusKey", "auto-play-recommended-items-status"},
	{"WLKBackgroundUpdateRequestedNotification", "WLKBackgroundUpdateRequestedNotification"},
	{"WLKCanonicalContainerResponseSeasonKeySeasonID", "seasonId"}, {"WLKCanonicalContainerResponseSeasonKeyiTunesID", "itunesSeasonId"},
	{"WLKCanonicalPlayablesRequestProfileSheet", "sheet"}, {"WLKChannelDetailsKeyRateLimitBurstKey", "burst"},
	{"WLKChannelDetailsKeyRateLimitRateKey", "rate"}, {"WLKChannelUtilitiesChannelIDiTunes", "tvs.sbd.9001"},
	{"WLKChannelsRequestOperationEndpoint", "channels"}, {"WLKConfigurationDidChangeNotification", "WLKServerConfigurationDidChangeNotification"},
	{"WLKConfigurationStorageKeyActiveUser", "activeUser"}, {"WLKConfigurationStorageKeyRRKVP", "rrkvp"},
	{"WLKConfigurationStorageKeyRoot", "storedConfig"}, {"WLKConfigurationStorageKeyTimestamp", "storedConfigTimestamp"},
	{"WLKConfigurationStorageKeyUTSC", "utsc"}, {"WLKConfigurationStorageKeyVPPAState", "vppaState"},
	{"WLKConfigurationUTSKDidChangeNotification", "WLKServerConfigurationUTSKDidChangeNotification"},
	{"WLKContinueWatchingRequestDidCompleteNotification", "WLKContinueWatchingRequestDidCompleteNotification"},
	{"WLKDefaultsDomain", "com.apple.WatchListKit"}, {"WLKDidReportPlaybackDistributedNotification", "com.apple.WatchListKit.DidReportPlayback"},
	{"WLKDidReportPlaybackDistributedNotificationUserInfoDataKey", "DataString"},
	{"WLKEntitlementPlaybackReport", "com.apple.watchlist.private.playback-report"},
	{"WLKEntitlementSuppression", "com.apple.watchlist.private.suppression"}, {"WLKEntitlementWatchList", "com.apple.watchlist.private"},
	{"WLKErrorCodeCancelledDescription", "cancelled"}, {"WLKErrorDomain", "WLKErrorDomain"}, {"WLKGDPRPrivacyIdentifier", "com.apple.onboarding.tvapp"},
	{"WLKHeaderKeyCorrelationKey", "x-apple-jingle-correlation-key"}, {"WLKHeaderKeyResponseTime", "x-apple-response-time"},
	{"WLKLocationKeyLatitude", "reducedPrecisionLatitudeString"}, {"WLKLocationKeyLongitude", "reducedPrecisionLongitudeString"},
	{"WLKLocationKeySecondsSinceEpoch", "secondsSinceEpoch"},
	{"WLKLocationManagerAuthorizationStatusDidChangeNotification", "WLKLocationManagerAuthorizationStatusDidChangeNotification"},
	{"WLKLocationManagerLocationDidChangeNotification", "WLKLocationManagerLocationDidChangeNotification"},
	{"WLKLocationManagerNotificationUserInfoStatusKey", "status"}, {"WLKMediaAPIClientIdentifier", "com.tv.videosui"}, {"WLKMediaAPIClientVersion", "1"},
	{"WLKMetricsBadgeActionKeyDetails", "details"}, {"WLKMetricsBadgeActionKeyEventType", "eventType"}, {"WLKMetricsBadgeActionKeyItscg", "itscg"},
	{"WLKMetricsBadgeActionKeyItsct", "itsct"}, {"WLKMetricsBadgeActionKeyMarketingCampaignGroup", "marketingCampaignGroup"},
	{"WLKMetricsBadgeActionKeyMarketingCampaignToken", "marketingCampaignToken"}, {"WLKMetricsBadgeActionKeyMetrics", "metrics"},
	{"WLKMetricsBadgeActionKeyNotificationId", "notificationId"}, {"WLKMetricsBadgeActionKeyNotificationType", "notificationType"},
	{"WLKMetricsNotificationsReportingTopic", "xp_amp_notifications"}, {"WLKModelContextKeyCanonicalID", "WLKModelContextKeyCanonicalID"},
	{"WLKModelContextKeyChannels", "WLKModelContextKeyChannels"}, {"WLKMovieClipAssetFlavorVideoHD1080p", "1080pHdVideo"},
	{"WLKMovieClipAssetFlavorVideoHD720p", "720pHdVideo"}, {"WLKMovieClipAssetFlavorVideoSD", "sdVideo"},
	{"WLKMovieClipAssetFlavorVideoSD480p", "sd480pVideo"}, {"WLKMySportsCacheFavoritesKey", "my-sports-favorites"},
	{"WLKMySportsCacheFavoritesLastModifiedDateKey", "my-sports-favorites-last-modified-date"},
	{"WLKMySportsCacheOnboardingStatusKey", "my-sports-onboarding-status"},
	{"WLKMySportsCacheOnboardingStatusLastModifiedDateKey", "my-sports-onboarding-status-last-modified-date"},
	{"WLKNotificationActionMetricsDefaultsKey", "actionMetrics"}, {"WLKNotificationBadgeIdentifierDefaultsKey", "badgeIdentifier"},
	{"WLKNotificationListOfODJBadges", "listOfODJBadges"}, {"WLKNotificationsBadgingIdentifierDefaultValue", "defaultTVAppBadgeId"},
	{"WLKNotificationsKeyActionMetrics", "actionMetrics"}, {"WLKNotificationsKeyActionURL", "actionURL"}, {"WLKNotificationsKeyAppearance", "appearance"},
	{"WLKNotificationsKeyBannerOnly", "bannerOnly"}, {"WLKNotificationsKeyBody", "body"}, {"WLKNotificationsKeyButtonType", "buttonType"},
	{"WLKNotificationsKeyCategory", "category"}, {"WLKNotificationsKeyExpirationDate", "expirationDate"}, {"WLKNotificationsKeyFooter", "footer"},
	{"WLKNotificationsKeyIdentifier", "identifier"}, {"WLKNotificationsKeyImageData", "imageData"},
	{"WLKNotificationsKeyInterruptionLevel", "interruptionLevel"}, {"WLKNotificationsKeyIsSession", "isSession"},
	{"WLKNotificationsKeyMetrics", "metrics"}, {"WLKNotificationsKeyNotificationSubType", "notificationSubType"}, {"WLKNotificationsKeySound", "sound"},
	{"WLKNotificationsKeySource", "source"}, {"WLKNotificationsKeySymbolName", "symbolName"}, {"WLKNotificationsKeyThreadID", "threadID"},
	{"WLKNotificationsKeyTimeout", "timeout"}, {"WLKNotificationsKeyTitle", "title"}, {"WLKNotificationsKeyType", "type"},
	{"WLKNotificationsKeyUserInfo", "userInfo"}, {"WLKNotificationsOnActionKeyReason", "reason"},
	{"WLKNotificationsOnActionKeyReasonActivation", "activation"}, {"WLKNotificationsOnActionKeyReasonDeclinedByUser", "declinedByUser"},
	{"WLKNotificationsOnActionKeyReasonDisabled", "disabled"}, {"WLKNotificationsOnActionKeyReasonDismissed", "dismissed"},
	{"WLKNotificationsOnActionKeyReasonFailedToPresent", "failedToPresent"}, {"WLKNotificationsOnActionKeyReasonInterrupted", "interrupted"},
	{"WLKNotificationsOnActionKeyReasonSession", "session"}, {"WLKNotificationsOnActionKeyReasonSystemEvent", "systemEvent"},
	{"WLKNotificationsOnActionKeyReasonTimedOut", "timedOut"}, {"WLKNotificationsSoundDefaultValue", "default"}, {"WLKNotificationsSoundSilent", "silent"},
	{"WLKNotificationsUserDefaultsKeyBadgeIdentifiers", "badgeIdentifiers"},
	{"WLKNotificationsUserDefaultsKeyBadgingSystemMigrated", "hasMigratedToNewBadgingSystem"},
	{"WLKOfferManagerErrorDomain", "WLKOfferManagerErrorDomain"}, {"WLKOfferManagerKeyBadgeId", "badgeId"}, {"WLKPlayablePunchoutUrlKeyOpen", "open"},
	{"WLKPlayablePunchoutUrlKeyPlay", "play"}, {"WLKPostPlayAutoPlayErrorDomain", "WLKPostPlayAutoPlayErrorDomain"},
	{"WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification", "WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification"},
	{"WLKPostPlayAutoPlayRecommendedItemsSettingChangedNotification", "WLKPostPlayAutoPlayNextEpisodeSettingChangedNotification"},
	{"WLKPostPlayAutoPlaySettingChangedNotificationErrorKey", "WLKPostPlayAutoPlaySettingChangedNotificationErrorKey"},
	{"WLKPostPlayAutoPlaySettingChangedNotificationStatusKey", "WLKPostPlayAutoPlaySettingChangedNotificationStatusKey"},
	{"WLKPrewarmSubscriptionDataDidComplete", "WLKPrewarmSubscriptionDataDidComplete"},
	{"WLKPrewarmSubscriptionDataNotificationErrorKey", "WLKPrewarmSubscriptionDataNotificationErrorKey"},
	{"WLKReachabilityMonitorReachabilityDidChange", "WLKReachabilityMonitorReachabilityDidChange"},
	{"WLKReachabilityMonitorWifiDidChange", "WLKReachabilityMonitorWifiDidChange"},
	{"WLKRemoveFavoriteRequestErrorDomain", "WLKAddFavoriteRequestErrorDomain"},
	{"WLKRestrictionsDidChangeNotification", "WLKRestrictionsDidChangeNotification"}, {"WLKSearchWatchListRequestContentTypeEpisode", "Episode"},
	{"WLKSearchWatchListRequestContentTypeMovie", "Movie"}, {"WLKSearchWatchListRequestContentTypeSeason", "Season"},
	{"WLKSearchWatchListRequestContentTypeShow", "Show"}, {"WLKSearchWatchListRequestOptionCanonicalID", "canonicalId"},
	{"WLKSearchWatchListRequestOptionContentType", "entityType"}, {"WLKSearchWatchListRequestOptionLocale", "locale"},
	{"WLKSearchWatchListRequestOptionTitle", "title"}, {"WLKServerConfigurationResponseKeyApplicationProperties", "applicationProps"},
	{"WLKServerConfigurationResponseKeyEnvironmentHash", "environmentHash"}, {"WLKServerConfigurationResponseKeyExpirationDate", "expirationDate"},
	{"WLKServerConfigurationResponseKeyFavoritesSyncEnabled", "favoritesSyncEnabled"}, {"WLKServerConfigurationResponseKeyFeatures", "featureEnablers"},
	{"WLKServerConfigurationResponseKeyFeaturesLOH", "loh"}, {"WLKServerConfigurationResponseKeyFeaturesNLSBubbleTip", "naturalLanguageSearchEnabled"},
	{"WLKServerConfigurationResponseKeyFeaturesSeasonTitles", "seasonTitles"}, {"WLKServerConfigurationResponseKeyFeaturesSports", "sports"},
	{"WLKServerConfigurationResponseKeyFeaturesSportsFavorites", "sportsFavorites"}, {"WLKServerConfigurationResponseKeyFeaturesTopShelf", "topShelf"},
	{"WLKServerConfigurationResponseKeyFeaturesUNW", "unw"}, {"WLKServerConfigurationResponseKeyPlayActivityURL", "activityRegistrationUrl"},
	{"WLKServerConfigurationResponseKeyRequiredKVPDefault", "Default"}, {"WLKServerConfigurationResponseKeyRequiredKVPURL", "url"},
	{"WLKServerConfigurationResponseKeyRequiredKeyValuePairs", "requiredRequestKeyValuePairs"},
	{"WLKServerConfigurationResponseKeyRequiredParamsType", "requiredParamsType"},
	{"WLKServerConfigurationResponseKeyRequiredRequestKVPMap", "requiredParamsMap"}, {"WLKServerConfigurationResponseKeyResponse", "response"},
	{"WLKServerConfigurationResponseKeyRoutes", "routes"}, {"WLKServerConfigurationResponseKeySearchReportConcern", "searchReportConcernProps"},
	{"WLKServerConfigurationResponseKeyUTSK", "utsk"}, {"WLKServerConfigurationResponseKeyUTSKProperties", "utskProps"},
	{"WLKServerConfigurationResponseKeyUserProperties", "userProps"}, {"WLKServerConfigurationResponseKeyVPPA", "vppa"},
	{"WLKServerConfigurationResponseKeyVPPASessionDurationV3", "sessionDurationInMillis"}, {"WLKServerConfigurationResponseKeyVPPAStateV3", "state"},
	{"WLKServerRouteKeyRequiredKVPDefault", "Default"}, {"WLKSettingsClearPlayHistoryNotification", "com.apple.TVWatchListSettings.clearPlayHistory"},
	{"WLKSettingsDidChangeNotification", "WLKSettingsDidChangeNotification"}, {"WLKSettingsPreferencesKeyLastSyncDate", "WLKSettingsLastSyncDate"},
	{"WLKSettingsSyncObjectKeyApps", "watchListSettingsEntries"}, {"WLKSettingsSyncObjectKeyAppsChannelID", "searchBrandId"},
	{"WLKSettingsSyncObjectKeyAppsCreated", "created"}, {"WLKSettingsSyncObjectKeyAppsEnabled", "enabled"},
	{"WLKSettingsSyncObjectKeyAppsExternalID", "externalAccountId"}, {"WLKSettingsSyncObjectKeyAppsModified", "lastModified"},
	{"WLKSettingsSyncObjectKeyAppsRemoveCmd", "removeEntry"}, {"WLKSettingsSyncObjectKeyDeleteCmd", "deleteHistory"},
	{"WLKSettingsSyncObjectKeyForceUpdateCmd", "forceUpdate"}, {"WLKSettingsSyncObjectKeyOptedIn", "isOptedIn"},
	{"WLKSettingsSyncObjectKeyResetAccountCmd", "doResetAccount"}, {"WLKSettingsSyncObjectKeyToken", "fromPushToken"},
	{"WLKSettingsSyncObjectKeyiOSMigrated", "isIOSMigrated"}, {"WLKSettingsSyncObjectKeytvOSMigrated", "isTvOSMigrated"},
	{"WLKSiriSearchRequestContentTypeEpisode", "Episode"}, {"WLKSiriSearchRequestContentTypeMovie", "Movie"},
	{"WLKSiriSearchRequestContentTypeSeason", "Season"}, {"WLKSiriSearchRequestContentTypeShow", "Show"},
	{"WLKSiriSearchRequestOptionCanonicalID", "canonicalId"}, {"WLKSiriSearchRequestOptionContentType", "entityType"},
	{"WLKSiriSearchRequestOptionLocale", "locale"}, {"WLKSiriSearchRequestOptionTitle", "title"},
	{"WLKSportsFavoriteErrorDomain", "WLKSportsFavoriteErrorDomain"}, {"WLKSportsFavoriteImageKeyMasterArtLogo", "masterArtLogo"},
	{"WLKSportsFavoriteImageKeyTeamLogo", "teamLogo"}, {"WLKSportsFavoriteSyncCompletionNotification", "WLKSportsFavoriteSyncCompletionNotification"},
	{"WLKSportsFavoriteSyncCompletionNotificationErrorKey", "WLKSportsFavoriteSyncCompletionNotificationErrorKey"},
	{"WLKSportsFavoriteSyncCompletionNotificationFavoritesKey", "WLKSportsFavoriteSyncCompletionNotificationFavoritesKey"},
	{"WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey", "WLKSportsFavoriteSyncCompletionNotificationLastModifiedDateKey"},
	{"WLKSportsFavoriteSyncSettingChangedNotification", "WLKSportsFavoriteSyncSettingChangedNotification"},
	{"WLKSportsFavoriteSyncSettingChangedNotificationErrorKey", "WLKSportsFavoriteSyncSettingChangedNotificationErrorKey"},
	{"WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey", "WLKSportsFavoriteSyncSettingChangedNotificationLastModifiedDateKey"},
	{"WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey", "WLKSportsFavoriteSyncSettingChangedNotificationOnboardingStatusKey"},
	{"WLKSportsFavoritesNewsAppCallerID", "apple-news"}, {"WLKStoreOfferPeriodTypeDay", "D"}, {"WLKStoreOfferPeriodTypeMonth", "M"},
	{"WLKStoreOfferPeriodTypeYear", "Y"}, {"WLKSubscriptionDataKeyAccount", "account"}, {"WLKSubscriptionDataKeyFamily", "family"},
	{"WLKSubscriptionDataKeySubscription", "subscriptions"}, {"WLKSubscriptionDataSubsKeyAdamID", "adamId"},
	{"WLKSubscriptionDataSubsKeyEligibility", "eligibleOffer"}, {"WLKSubscriptionDataSubsKeyExpirationDate", "expireDate"},
	{"WLKSubscriptionDataSubsKeyIsActive", "isActive"}, {"WLKSubscriptionDataSubsKeyType", "type"},
	{"WLKSubscriptionDataSubsKeyTypeChannel", "TV_CHANNEL"}, {"WLKSubscriptionDataSubsKeyTypeTVPlus", "TV_PLUS"},
	{"WLKSubscriptionStoreSubscriptionDataDidChange", "WLKSubscriptionStoreSubscriptionDataDidChange"},
	{"WLKTVAppGroupSharedContainer", "group.com.apple.tv.sharedcontainer"}, {"WLKTVDomain", "com.apple.tv"},
	{"WLKUserSettingsResponseKeyBrandSidebarSettingsIsHidden", "isHidden"}, {"WLKUserSettingsResponseKeyBrandSidebarSettingsIsPinned", "isPinned"},
	{"WLKViewServiceAccountNameKey", "WLK.AccountName"}, {"WLKViewServiceAppBundlesKey", "WLK.AppBundles"}, {"_CoderKeyBackingDictionary", "upNextDelta"},
	{"_DeltaKeyChanges", "upNextChanges"}, {"_DeltaKeyExpiration", "expiresAt"}, {"_DeltaKeyImages", "images"}, {"_DeltaKeyTimeStamp", "timestamp"},
	{"_DeltaKeyWidgetImages", "widgetImages"}, {"_WLKOfferPeriodKeyDuration", "duration"}, {"_WLKOfferPeriodKeyType", "type"},
	{"_WLKSmootEntitlementKey", "com.apple.smoot.subscriptionservice"}, {"_WLKSupportsTVInfoPlistKey", "UISupportsTVApp"},
	{"_WLKUserEnvironmentPlatform", "pfm"}, {"_WLKUserEnvironmentPlatformCompanion", "vision-companion"}, {"_WLKUserEnvironmentPlatformMac", "desktop"},
	{"_WLKUserEnvironmentPlatformPad", "ipad"}, {"_WLKUserEnvironmentPlatformPadExtension", "iPad-extension"},
	{"_WLKUserEnvironmentPlatformPhone", "iphone"}, {"_WLKUserEnvironmentPlatformPhoneExtension", "iPhone-extension"},
	{"_WLKUserEnvironmentPlatformTV", "atv"}, {"_WLKUserEnvironmentPlatformVision", "vision"}, {"_WLKUserEnvironmentPlatformWatch", "watch"},
	{"_wlk_VSActiveSubscriptionsDidChangeNotification", "VSActiveSubscriptionsDidChangeNotification"},
	{"kBagAcknowledgePrivacyLink", "privacyAcknowledgementUrl"}, {"kBagKeyFederatedPunchoutExtensionTTL", "tvFederatedPunchoutExtensionTTL"},
	{"kBagKeyFederatedPunchoutResumeTimeEpsilon", "tvFederatedPunchoutResumeTimeEpsilon"}, {"kBagKeyFederatedPunchoutTTL", "tvFederatedPunchoutTTL"},
	{"kBagKeyGetWatchListSettings", "get-watchlist-settings"}, {"kBagKeyMescalCertificateURL", "sign-sap-setup-cert"},
	{"kBagKeyMescalSetupURL", "sign-sap-setup"}, {"kBagKeyMescalSignedActions", "signed-actions"}, {"kBagKeyMescalSignedRequests", "sign-sap-request"},
	{"kBagKeyMescalSignedResponses", "sign-sap-response"}, {"kBagKeyMetrics", "metrics"}, {"kBagKeyMetricsURL", "metrics/metricsUrl"},
	{"kBagKeyPushNotificationsEnvironment", "push-notifications/environment"}, {"kBagKeySubscriptionStatusEndpointURL", "tvSubscriptionStatus"},
	{"kBagKeySubscriptionStatusMaxAgeInSeconds", "tvSubscriptionStatusMaxAgeInSeconds"}, {"kBagKeyTrustedDomains", "trustedDomains"},
	{"kBagKeyUVSearchEnabledNotificationTypes", "uvSearch/enabled-notification-types"},
	{"kBagKeyUVSearchInitConfigGetURLLengthLimit", "uvSearch/init-config-get-url-length-limit"},
	{"kBagKeyUVSearchLocationEnabled", "uvSearch/locationEnabled"},
	{"kBagKeyUVSearchMaxLocalSettingsAgeSeconds", "uvSearch/max-local-settings-age-seconds"},
	{"kBagKeyUVSearchNowPlayingEnabled", "uvSearch/nowplaying-enabled"}, {"kBagKeyUVSearchNowSportsEnabled", "uvSearch/sports-enabled"},
	{"kBagKeyUVSearchRoutesInitConfigPath", "uvSearch/routes/init-config-path"},
	{"kBagKeyUVSearchRoutesInitConfigPathV3", "uvSearch/routes/configurations-v3-path"}, {"kBagKeyUVSearchUtsApiBaseURL", "uvSearch/uts-api-base-url"},
	{"kBagKeyUpdateWatchListSettings", "update-watchlist-settings"}, {"kMetricsEventKeyCriteria", "displayCriteria"},
	{"kMetricsEventKeyCriteriaAlertSetting", "alertSetting"}, {"kMetricsEventKeyCriteriaAlertStyle", "alertStyle"},
	{"kMetricsEventKeyCriteriaAuthorizationStatus", "authorizationStatus"}, {"kMetricsEventKeyCriteriaBadgeSetting", "badgeSetting"},
	{"kMetricsEventKeyCriteriaCarPlaySetting", "carPlaySetting"}, {"kMetricsEventKeyCriteriaCriticalAlertSetting", "criticalAlertSetting"},
	{"kMetricsEventKeyCriteriaDirectMessagesSetting", "directMessagesSetting"}, {"kMetricsEventKeyCriteriaDisplayScheduledTime", "displayScheduledTime"},
	{"kMetricsEventKeyCriteriaExplicitEnabled", "explicitEnabled"}, {"kMetricsEventKeyCriteriaGroupingSetting", "groupingSetting"},
	{"kMetricsEventKeyCriteriaLockScreenSetting", "lockScreenSetting"}, {"kMetricsEventKeyCriteriaNotificationCenterSetting", "notificationCenterSetting"},
	{"kMetricsEventKeyCriteriaProvidesAppNotificationSettings", "providesAppNotificationSettings"},
	{"kMetricsEventKeyCriteriaScheduledDeliverySetting", "scheduledDeliverySetting"},
	{"kMetricsEventKeyCriteriaShowPreviewsSetting", "showPreviewsSetting"}, {"kMetricsEventKeyCriteriaSoundSetting", "soundSetting"},
	{"kMetricsEventKeyCriteriaSubsections", "subsections"}, {"kMetricsEventKeyCriteriaTimeSensitiveSetting", "timeSensitiveSetting"},
	{"kServerConfigurationUTSKExpiredHeaderKey", "X-Apple-utsk-expired"}, {"kServerConfigurationUTSKHeaderKey", "X-Apple-utsk"},
	{"kWelcomeVideoKeyPath", "welcomeVideo.id"},
};

static const char *const kFunctions[] = {
	"TVASDefaultSupportPath", "WLKAPIVersion", "WLKAPIVersionOverride", "WLKAppProxyDictionaryForDemoBundleID",
	"WLKAppProxyDictionaryForLSApplicationRecord", "WLKAppProxyForLSApplicationRecord", "WLKAppVisibilityLogObject", "WLKBaseURLOverride",
	"WLKBaseURLReturningError", "WLKBulletinTimeoutOverride", "WLKCancelledError", "WLKCancelledErrorWithUnderlyingError", "WLKCheckAuthentication",
	"WLKConnectionClientInterface", "WLKConnectionServerInterface", "WLKCurrentAPIVersion", "WLKCurrentProtocolVersion", "WLKDefaultSupportPath",
	"WLKError", "WLKFetchBaseURLWithCompletion", "WLKFetchIsBubbleTipEnabled", "WLKFetchIsSportsEnabled", "WLKFetchIsSportsFavoritesEnabled",
	"WLKFetchNotificationCategories", "WLKFetchNowPlayingEnabled", "WLKFetchNowPlayingEnabledReturningError",
	"WLKFetchPrivacyAcknowledgementURLWithCompletionHandler", "WLKHTTPStatusCodeForAMSError", "WLKIgnoreHTTPCacheOverride", "WLKIsDaemon",
	"WLKIsLocationEnabled", "WLKIsNLSBubbleTipEnabled", "WLKIsNLSBubbleTipEnabledInCache", "WLKIsNewsApp", "WLKIsRegulatedSKU", "WLKIsRunningTest",
	"WLKIsSandboxed", "WLKIsSportsEnabled", "WLKIsSportsFavoritesEnabled", "WLKIsTVApp", "WLKIsTVAppEnabled", "WLKIsTool", "WLKIsWatchlisttool",
	"WLKLaunchOptionsForPlayback", "WLKLocationEnabledOverride", "WLKNetworkSignpostLogObject", "WLKNetworkingLogObject", "WLKNewsAppBundleID",
	"WLKPlaybackTrackingLogObject", "WLKPlistClasses", "WLKPostPlayAutoPlayCheckHasActiveAccount", "WLKProtocolVersion", "WLKProtocolVersionOverride",
	"WLKPushNotificationsLogObject", "WLKRequireNonNilParameter", "WLKRequireParameterIsKindOfClass", "WLKRestrictionsCountryCode",
	"WLKRestrictionsMaximumEffectiveAppRanking", "WLKRestrictionsMaximumEffectiveMovieRanking", "WLKRestrictionsMaximumEffectiveTVShowRanking",
	"WLKRetryOnBackgroundTimeOutJSOverride", "WLKShouldRunInProcess", "WLKSiriActionsLogObject", "WLKSportsEnabledOverride",
	"WLKSportsFavoritesEnabledOverride", "WLKStartupSignpostLogObject", "WLKSubscriptionIdentifierForBundleID", "WLKSubscriptionSyncLogObject",
	"WLKSystemLogObject", "WLKSystemSettingsDebugOverride", "WLKTVAppBundleID", "WLKTVAppEnabledOverride", "WLKXPCSafeErrorFromError",
	"_iTunesPreferenceForKey", "_isStagingProfileInstalled",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 168,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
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
	{"WLKAdamIDToCanonicalIDRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKAddToUpNextRequest", "WLKRequest"},
	{"WLKAsyncOperation", "NSOperation"},
	{"WLKBasicContentRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKBasicEpisodeMetadata", "WLKBasicContentMetadata"},
	{"WLKBasicMovieMetadata", "WLKBasicContentMetadata"},
	{"WLKBasicSeasonMetadata", "WLKBasicContentMetadata"},
	{"WLKBasicShowMetadata", "WLKBasicContentMetadata"},
	{"WLKBasicSportingEventMetadata", "WLKBasicContentMetadata"},
	{"WLKCanonicalContainerRequest", "WLKRequest"},
	{"WLKCanonicalContainerRequestOperation", "WLKCanonicalPlayablesRequestOperation"},
	{"WLKCanonicalPlayablesRequest", "WLKRequest"},
	{"WLKCanonicalPlayablesRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKCanonicalPlayablesSiriRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKChannelLookupOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKChannelsRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKContentPlayRequest", "WLKRequest"},
	{"WLKContentPlayRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKContinuationMetadata", "WLKContinuationMetadataBase"},
	{"WLKContinueWatchingRequest", "WLKRequest"},
	{"WLKContinueWatchingRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKDeltaContinuationMetadata", "WLKContinuationMetadataBase"},
	{"WLKFavoritesModificationRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKFavoritesRequest", "WLKRequest"},
	{"WLKFavoritesRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKMarkAsWatchedRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKNetworkRequestOperation", "WLKAsyncOperation"},
	{"WLKPlayActivityDecorateEBSOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKPlayActivityDecorateLiveOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKPlayActivityDecorateVODOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKPlayHistoryRemoveRequest", "WLKRequest"},
	{"WLKPlayHistoryRemoveRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKRemoveFavoriteRequest", "WLKRequest"},
	{"WLKRemoveFromPlayHistoryRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKSearchWatchListRequest", "WLKRequest"},
	{"WLKSearchWatchListRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKSettingsModificationRequestOperation", "WLKNetworkRequestOperation"},
	{"WLKSettingsRequestOperation", "WLKNetworkRequestOperation"},
	{"WLKSiriBestPlayableForStatsIDsOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKSiriBestPlayablesRequest", "WLKRequest"},
	{"WLKSiriSearchRequest", "WLKRequest"},
	{"WLKSiriSearchRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKSortedKeyDictionary", "NSDictionary"},
	{"WLKSportsFavoriteRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKSubscriptionDataRequestOperation", "WLKNetworkRequestOperation"},
	{"WLKTopShelfNetworkOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKTopShelfRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKTopShelfUpNextRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKUTSNetworkRequestOperation", "WLKNetworkRequestOperation"},
	{"WLKUTSNetworkRequestWrappingOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKUpNextWidgetRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKUserSettingsRequestOperation", "WLKUTSNetworkRequestOperation"},
	{"WLKWatchListModificationRequestOperation", "WLKUTSNetworkRequestOperation"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"wlkPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"wlkPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"wlkPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"wlkPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"wlkClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"wlkClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"wlkClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"wlkClosedInstIndSel"), 0, name);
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
		for (int i = 0; i < kClassCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) { fprintf(stderr, "FAIL class table\n"); ++f; continue; }
			f += check_class(h, hdr, kExpectedSyms[i] + 14);
		}
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL watchlistkit_test: %d\n", f); return 1; }
		printf("PASS: watchlistkit_test\n");
		return 0;
	}
}
