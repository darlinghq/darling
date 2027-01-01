/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PODCASTSFOUNDATION_CLASSES_H
#define PODCASTSFOUNDATION_CLASSES_H

#import <Foundation/Foundation.h>

#ifndef PF_EXPORT
#define PF_EXPORT __attribute__((visibility("default")))
#endif

NS_ASSUME_NONNULL_BEGIN

PF_EXPORT @interface IMAMSMetricsEvent : NSObject @end
PF_EXPORT @interface IMContentLookupService : NSObject @end
PF_EXPORT @interface IMFetchPushNotificationSettingsService : NSObject @end
PF_EXPORT @interface IMLogCategory : NSObject @end
PF_EXPORT @interface IMLogger : NSObject @end
PF_EXPORT @interface IMMetrics : NSObject @end
PF_EXPORT @interface IMMetricsController : NSObject @end
PF_EXPORT @interface IMNetworkObserver : NSObject @end
PF_EXPORT @interface IMPodcastParser : NSObject @end
PF_EXPORT @interface IMURLBag : NSObject @end
PF_EXPORT @interface IMURLRequestEncoder : NSObject @end
PF_EXPORT @interface IMURLRequestService : NSObject @end
PF_EXPORT @interface IMUTITypes : NSObject @end
PF_EXPORT @interface IMWritePushNotificationSettingsService : NSObject @end
PF_EXPORT @interface ITMReachability : NSObject @end
PF_EXPORT @interface MTAVAssetCache : NSObject @end
PF_EXPORT @interface MTAdvancedPlaybackSettings : NSObject @end
PF_EXPORT @interface MTBaseQueryObserver : NSObject @end
PF_EXPORT @interface MTCategory : NSObject @end
PF_EXPORT @interface MTChannel : NSObject @end
PF_EXPORT @interface MTCoalescableWorkController : NSObject @end
PF_EXPORT @interface MTConstants : NSObject @end
PF_EXPORT @interface MTCoreDataKeyRequestStorage : NSObject @end
PF_EXPORT @interface MTDB : NSObject @end
PF_EXPORT @interface MTDBUtil : NSObject @end
PF_EXPORT @interface MTDeviceCapacityMonitor : NSObject @end
PF_EXPORT @interface MTEpisode : NSObject @end
PF_EXPORT @interface MTEpisodeLevelCalculator : NSObject @end
PF_EXPORT @interface MTEpisodeLookupRequest : NSObject @end
PF_EXPORT @interface MTEpisodeLookupUtil : NSObject @end
PF_EXPORT @interface MTEpisodeSyncStorage : NSObject @end
PF_EXPORT @interface MTFeedUpdateMetricsAction : NSObject @end
PF_EXPORT @interface MTFeedUpdateMetricsDataKey : NSObject @end
PF_EXPORT @interface MTFeedUpdateMetricsDataUpdaterValue : NSObject @end
PF_EXPORT @interface MTFeedUpdatePreProcessResult : NSObject @end
PF_EXPORT @interface MTFetchedResultsController : NSObject @end
PF_EXPORT @interface MTImageStoreConstants : NSObject @end
PF_EXPORT @interface MTLegacyDownloadManagerProvider : NSObject @end
PF_EXPORT @interface MTLegacyDownloadNotifier : NSObject @end
PF_EXPORT @interface MTLibraryMigrationUtil : NSObject @end
PF_EXPORT @interface MTMusicSubscriptionInfoLoader : NSObject @end
PF_EXPORT @interface MTObjCExceptionBridge : NSObject @end
PF_EXPORT @interface MTPlaybackPositionController : NSObject @end
PF_EXPORT @interface MTPlaylist : NSObject @end
PF_EXPORT @interface MTPodcast : NSObject @end
PF_EXPORT @interface MTPodcastPlaylistSettings : NSObject @end
PF_EXPORT @interface MTPreferences : NSObject @end
PF_EXPORT @interface MTPurchaseControllerWrapper : NSObject @end
PF_EXPORT @interface MTRecencyUtil : NSObject @end
PF_EXPORT @interface MTResizedArtworkURLProvider : NSObject @end
PF_EXPORT @interface MTSingleton : NSObject @end
PF_EXPORT @interface MTSiriPlistDumper : NSObject @end
PF_EXPORT @interface MTStandardKeyRequestHandler : NSObject @end
PF_EXPORT @interface MTStoreIdentifier : NSObject @end
PF_EXPORT @interface MTSubscriptionController : NSObject @end
PF_EXPORT @interface MTSyncInfo : NSObject @end
PF_EXPORT @interface MTUPPMetadata : NSObject @end
PF_EXPORT @interface MTUTIUtil : NSObject @end
PF_EXPORT @interface MediaLibraryItem : NSObject @end
PF_EXPORT @interface PFAnalyticsEvent : NSObject @end
PF_EXPORT @interface PFArtworkFormatter : NSObject @end
PF_EXPORT @interface PFAutoBugCaptureBugReporter : NSObject @end
PF_EXPORT @interface PFClientUtil : NSObject @end
PF_EXPORT @interface PFCoreAnalyticsChannel : NSObject @end
PF_EXPORT @interface PFDeferredLaunchTaskCoordinator : NSObject @end
PF_EXPORT @interface PFDispatchingFairPlayKeyLoader : NSObject @end
PF_EXPORT @interface PFDownloadConsistency : NSObject @end
PF_EXPORT @interface PFDownloadsStateReportCollector : NSObject @end
PF_EXPORT @interface PFFairPlayAsset : NSObject @end
PF_EXPORT @interface PFFairPlayInvalidationManager : NSObject @end
PF_EXPORT @interface PFFairPlayKeyLoader : NSObject @end
PF_EXPORT @interface PFFairPlayMigrationController : NSObject @end
PF_EXPORT @interface PFFairPlayValidationManager : NSObject @end
PF_EXPORT @interface PFMediaStreamedAssetCache : NSObject @end
PF_EXPORT @interface PFNotificationSettings : NSObject @end
PF_EXPORT @interface PFObjCCachingImageContentProviderBridge : NSObject @end
PF_EXPORT @interface PFRestrictionsController : NSObject @end
PF_EXPORT @interface PFSharedDispatchQueues : NSObject @end
PF_EXPORT @interface PFTranscriptProviderBridge : NSObject @end
PF_EXPORT @interface PUIArtworkURLScheme : NSObject @end
PF_EXPORT @interface PodcastsApplicationStateMonitor : NSObject @end
PF_EXPORT @interface MTAllPropertyChangesQueryObserver : MTBaseQueryObserver @end
PF_EXPORT @interface MTPropertyChangeQueryObserver : MTBaseQueryObserver @end

NS_ASSUME_NONNULL_END

#endif /* PODCASTSFOUNDATION_CLASSES_H */
