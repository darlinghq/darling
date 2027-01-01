/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PODCASTSFOUNDATION_H
#define PODCASTSFOUNDATION_H

#import <Foundation/Foundation.h>
#import <os/log.h>
#import <stdbool.h>
#import <stdint.h>
#import <PodcastsFoundation/PodcastsFoundationConstants.h>
#import <PodcastsFoundation/PodcastsFoundationClasses.h>

NS_ASSUME_NONNULL_BEGIN

PF_EXPORT NSString *IMAccessibilityLocalizedNumber(NSNumber * _Nullable number);
PF_EXPORT int64_t MTDisplayTypeFromPersistentString(NSString * _Nullable string);
PF_EXPORT NSString *NSPersistentStringForMTDisplayType(int64_t displayType);
PF_EXPORT int64_t MTEpisodeContextFromPersistentString(NSString * _Nullable string);
PF_EXPORT NSString *NSPersistentStringForMTEpisodeContext(int64_t context);
PF_EXPORT int64_t MTEpisodeContextSortTypeFromPersistentString(NSString * _Nullable string);
PF_EXPORT NSString *NSPersistentStringForMTEpisodeContextSortType(int64_t sortType);
PF_EXPORT int64_t MTEpisodePriceTypeFromPersistentString(NSString * _Nullable string);
PF_EXPORT NSString *NSPersistentStringForMTEpisodePriceType(int64_t priceType);
PF_EXPORT int64_t MTPlayReasonFromPersistentString(NSString * _Nullable string);
PF_EXPORT NSString *NSPersistentStringForMTPlayReason(int64_t playReason);
PF_EXPORT NSString *NSPersistentStringFromMTPlaybackAdjustmentInitiator(int64_t initiator);
PF_EXPORT NSString *NSPersistentStringFromMTStopReason(int64_t stopReason);
PF_EXPORT BOOL MTPlaybackContinuousPlaybackEnabled(void);
PF_EXPORT BOOL MTPodcastHidesPlayedEpisodesAppWideUserDefaults(void);
PF_EXPORT BOOL MTPodcastHidesPlayedEpisodesResolved(int64_t podcastSetting);
PF_EXPORT int64_t PFMostRestrictiveLimit(int64_t lhs, int64_t rhs);
PF_EXPORT bool isRunningUnitTests(void);
PF_EXPORT int64_t mt_randomPersistID(void);
PF_EXPORT bool prefers_video_launch_page(void);

PF_EXPORT os_log_t _MTLogCategoryArtworkDownload(void);
PF_EXPORT os_log_t _MTLogCategoryAsyncTask(void);
PF_EXPORT os_log_t _MTLogCategoryBackgroundFetching(void);
PF_EXPORT os_log_t _MTLogCategoryCloudSync(void);
PF_EXPORT os_log_t _MTLogCategoryDRM(void);
PF_EXPORT os_log_t _MTLogCategoryDatabase(void);
PF_EXPORT os_log_t _MTLogCategoryDefault(void);
PF_EXPORT os_log_t _MTLogCategoryDownload(void);
PF_EXPORT os_log_t _MTLogCategoryFeedUpdate(void);
PF_EXPORT os_log_t _MTLogCategoryFeedUpdateDiagnostics(void);
PF_EXPORT os_log_t _MTLogCategoryFeedUpdateIngester(void);
PF_EXPORT os_log_t _MTLogCategoryFollowing(void);
PF_EXPORT os_log_t _MTLogCategoryLifecycle(void);
PF_EXPORT os_log_t _MTLogCategoryMacOSSpecific(void);
PF_EXPORT os_log_t _MTLogCategoryMediaRemote(void);
PF_EXPORT os_log_t _MTLogCategoryMetrics(void);
PF_EXPORT os_log_t _MTLogCategoryNetwork(void);
PF_EXPORT os_log_t _MTLogCategoryNotifications(void);
PF_EXPORT os_log_t _MTLogCategoryPlayback(void);
PF_EXPORT os_log_t _MTLogCategoryPrivacy(void);
PF_EXPORT os_log_t _MTLogCategorySiri(void);
PF_EXPORT os_log_t _MTLogCategorySpotlight(void);
PF_EXPORT os_log_t _MTLogCategoryUPPSync(void);
PF_EXPORT os_log_t _MTLogCategoryiTunesMigration(void);

PF_EXPORT bool os_feature_enabled_blue_pluto(void);
PF_EXPORT bool os_feature_enabled_categories_in_search(void);
PF_EXPORT bool os_feature_enabled_download_consistency_checks(void);
PF_EXPORT bool os_feature_enabled_experimental_serial_episode_count(void);
PF_EXPORT bool os_feature_enabled_hlsrss(void);
PF_EXPORT bool os_feature_enabled_podcasts_better_media_suggestions(void);
PF_EXPORT bool os_feature_enabled_serial_sort_auto_downloads(void);
PF_EXPORT bool os_feature_enabled_story_sharing(void);

NS_ASSUME_NONNULL_END

#endif /* PODCASTSFOUNDATION_H */
