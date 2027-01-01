/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PodcastsFoundation/PodcastsFoundation.h>
#import <dispatch/dispatch.h>
#import <stdlib.h>

NSString *IMAccessibilityLocalizedNumber(NSNumber *number) {
    if (number == nil || ![number isKindOfClass:[NSNumber class]]) {
        return @"";
    }
    NSNumberFormatter *formatter = [[NSNumberFormatter alloc] init];
    formatter.numberStyle = NSNumberFormatterDecimalStyle;
    NSString *result = [formatter stringFromNumber:number] ?: [number stringValue];
    [formatter release];
    return result;
}

int64_t MTDisplayTypeFromPersistentString(NSString *string) {
    if (![string isKindOfClass:[NSString class]]) return 0;
    if ([string isEqualToString:@"grid"]) return 1;
    if ([string isEqualToString:@"list"]) return 2;
    return 0;
}

NSString *NSPersistentStringForMTDisplayType(int64_t displayType) {
    switch (displayType) {
        case 1: return @"grid";
        case 2: return @"list";
        default: return @"default";
    }
}

int64_t MTEpisodeContextFromPersistentString(NSString *string) {
    if (![string isKindOfClass:[NSString class]]) return 0;
    if ([string isEqualToString:@"library"]) return 1;
    if ([string isEqualToString:@"store"]) return 2;
    if ([string isEqualToString:@"station"]) return 3;
    if ([string isEqualToString:@"downloads"]) return 4;
    if ([string isEqualToString:@"bookmarks"]) return 5;
    return 0;
}

NSString *NSPersistentStringForMTEpisodeContext(int64_t context) {
    switch (context) {
        case 1: return @"library";
        case 2: return @"store";
        case 3: return @"station";
        case 4: return @"downloads";
        case 5: return @"bookmarks";
        default: return @"unknown";
    }
}

int64_t MTEpisodeContextSortTypeFromPersistentString(NSString *string) {
    if (![string isKindOfClass:[NSString class]]) return 0;
    if ([string isEqualToString:@"newestFirst"]) return 1;
    if ([string isEqualToString:@"oldestFirst"]) return 2;
    if ([string isEqualToString:@"manual"]) return 3;
    return 0;
}

NSString *NSPersistentStringForMTEpisodeContextSortType(int64_t sortType) {
    switch (sortType) {
        case 1: return @"newestFirst";
        case 2: return @"oldestFirst";
        case 3: return @"manual";
        default: return @"default";
    }
}

int64_t MTEpisodePriceTypeFromPersistentString(NSString *string) {
    if (![string isKindOfClass:[NSString class]]) return 0;
    if ([string isEqualToString:@"STDQ"]) return 1;
    if ([string isEqualToString:@"PSUB"]) return 2;
    if ([string isEqualToString:@"PLUS"]) return 3;
    if ([string isEqualToString:@"PRMO"]) return 4;
    return 0;
}

NSString *NSPersistentStringForMTEpisodePriceType(int64_t priceType) {
    switch (priceType) {
        case 1: return @"STDQ";
        case 2: return @"PSUB";
        case 3: return @"PLUS";
        case 4: return @"PRMO";
        default: return @"";
    }
}

int64_t MTPlayReasonFromPersistentString(NSString *string) {
    if (![string isKindOfClass:[NSString class]]) return 0;
    if ([string isEqualToString:@"userInitiated"]) return 1;
    if ([string isEqualToString:@"continuousPlayback"]) return 2;
    if ([string isEqualToString:@"siri"]) return 3;
    if ([string isEqualToString:@"remote"]) return 4;
    return 0;
}

NSString *NSPersistentStringForMTPlayReason(int64_t playReason) {
    switch (playReason) {
        case 1: return @"userInitiated";
        case 2: return @"continuousPlayback";
        case 3: return @"siri";
        case 4: return @"remote";
        default: return @"unknown";
    }
}

NSString *NSPersistentStringFromMTPlaybackAdjustmentInitiator(int64_t initiator) {
    switch (initiator) {
        case 1: return @"user";
        case 2: return @"system";
        case 3: return @"remote";
        default: return @"unknown";
    }
}

NSString *NSPersistentStringFromMTStopReason(int64_t stopReason) {
    switch (stopReason) {
        case 1: return @"userPause";
        case 2: return @"endOfItem";
        case 3: return @"interruption";
        case 4: return @"error";
        default: return @"unknown";
    }
}

BOOL MTPlaybackContinuousPlaybackEnabled(void) {
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    if ([defaults objectForKey:kMTContinuousPlaybackEnabledKey] == nil) {
        return YES;
    }
    return [defaults boolForKey:kMTContinuousPlaybackEnabledKey];
}

BOOL MTPodcastHidesPlayedEpisodesAppWideUserDefaults(void) {
    return [[NSUserDefaults standardUserDefaults] boolForKey:MTPodcastHidesPlayedEpisodesAppWideUserDefaultsKey];
}

BOOL MTPodcastHidesPlayedEpisodesResolved(int64_t podcastSetting) {
    if (podcastSetting == 1) return YES;
    if (podcastSetting == 2) return NO;
    return MTPodcastHidesPlayedEpisodesAppWideUserDefaults();
}

int64_t PFMostRestrictiveLimit(int64_t lhs, int64_t rhs) {
    if (lhs <= 0) return rhs > 0 ? rhs : 0;
    if (rhs <= 0) return lhs;
    return lhs < rhs ? lhs : rhs;
}

bool isRunningUnitTests(void) {
    return getenv("XCTestConfigurationFilePath") != NULL;
}

int64_t mt_randomPersistID(void) {
    int64_t value = 0;
    while (value == 0) {
        arc4random_buf(&value, sizeof(value));
    }
    return value;
}

bool prefers_video_launch_page(void) {
    return false;
}

#define PF_DEFINE_LOG_CATEGORY(fn, category)                                        \
    os_log_t fn(void) {                                                             \
        static os_log_t logObj = NULL;                                              \
        static dispatch_once_t onceToken;                                           \
        dispatch_once(&onceToken, ^{                                                \
            logObj = os_log_create("com.apple.podcasts", category);                 \
        });                                                                         \
        return logObj;                                                              \
    }

PF_DEFINE_LOG_CATEGORY(_MTLogCategoryArtworkDownload, "ArtworkDownload")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryAsyncTask, "AsyncTask")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryBackgroundFetching, "BackgroundFetching")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryCloudSync, "CloudSync")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryDRM, "DRM")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryDatabase, "Database")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryDefault, "Default")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryDownload, "Download")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryFeedUpdate, "FeedUpdate")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryFeedUpdateDiagnostics, "FeedUpdateDiagnostics")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryFeedUpdateIngester, "FeedUpdateIngester")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryFollowing, "Following")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryLifecycle, "Lifecycle")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryMacOSSpecific, "MacOSSpecific")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryMediaRemote, "MediaRemote")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryMetrics, "Metrics")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryNetwork, "Network")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryNotifications, "Notifications")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryPlayback, "Playback")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryPrivacy, "Privacy")
PF_DEFINE_LOG_CATEGORY(_MTLogCategorySiri, "Siri")
PF_DEFINE_LOG_CATEGORY(_MTLogCategorySpotlight, "Spotlight")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryUPPSync, "UPPSync")
PF_DEFINE_LOG_CATEGORY(_MTLogCategoryiTunesMigration, "iTunesMigration")

#define PF_DEFINE_FEATURE_FLAG(fn, key)                                             \
    bool fn(void) {                                                                 \
        id obj = [[NSUserDefaults standardUserDefaults] objectForKey:@key];         \
        if ([obj isKindOfClass:[NSNumber class]]) {                                 \
            return [(NSNumber *)obj boolValue] != NO;                               \
        }                                                                           \
        return false;                                                               \
    }

PF_DEFINE_FEATURE_FLAG(os_feature_enabled_blue_pluto, "PFFeatureFlag.blue_pluto")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_categories_in_search, "PFFeatureFlag.categories_in_search")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_download_consistency_checks, "PFFeatureFlag.download_consistency_checks")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_experimental_serial_episode_count, "PFFeatureFlag.experimental_serial_episode_count")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_hlsrss, "PFFeatureFlag.hlsrss")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_podcasts_better_media_suggestions, "PFFeatureFlag.podcasts_better_media_suggestions")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_serial_sort_auto_downloads, "PFFeatureFlag.serial_sort_auto_downloads")
PF_DEFINE_FEATURE_FLAG(os_feature_enabled_story_sharing, "PFFeatureFlag.story_sharing")
