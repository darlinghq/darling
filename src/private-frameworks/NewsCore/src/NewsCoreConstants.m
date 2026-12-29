// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#include <os/log.h>

#define TEXT(name, value) __attribute__((visibility("default"))) NSString *const name = @value;
#define LOG(name) __attribute__((visibility("default"))) os_log_t name;

TEXT(FCArticleListPathComponent, "articleList")
TEXT(FCAudioConfigEnabledSharedPreferenceKey, "audio_config_enabled")
TEXT(FCAudioPlaybackArticleIDSharedPreferenceKey, "audio_playback_article_id")
TEXT(FCAudioPlaybackStateSharedPreferenceKey, "audio_playback_state")
TEXT(FCClearCacheOnNextLaunchSharedPreferenceKey, "should_clear_cache_on_next_launch")
TEXT(FCContentEnvironmentSharedPreferenceKey, "content_environment")
TEXT(FCDefaultsSuiteName, "com.apple.newscore")
TEXT(FCEnableSolitaireGrouping, "enable_solitaire_grouping")
TEXT(FCExcerptURLScheme, "news-excerpt")
TEXT(FCExcludeHiddenFeedsCurrentSharedPreferenceKey, "exclude_hidden_feeds")
TEXT(FCNotificationArticleCategory, "extension-article")
TEXT(FCNotificationChannelNotificationSupportCategory, "channel-notification-support")
TEXT(FCNotificationChannelsRefreshFrequencyKey, "notification_channels_refresh_frequency")
TEXT(FCNotificationManagerLastDeclinedNotificationDateKey, "FRNotificationManagerLastDeclinedNotificationDateKey")
TEXT(FCNotificationMarketingExtensionBundleIdentifier, "com.apple.news.marketingnotificationextension")
TEXT(FCNotificationPayloadArticleIDKey, "aid")
TEXT(FCNotificationPayloadExcerptKey, "ex")
TEXT(FCNotificationPayloadNewsKey, "news")
TEXT(FCNotificationPayloadPublishDateKey, "pd")
TEXT(FCNotificationPayloadPublisherLogoCompactURLKey, "plc2")
TEXT(FCNotificationPayloadPublisherLogoURLKey, "pl2")
TEXT(FCNotificationPayloadPublisherNameCompactKey, "pnc")
TEXT(FCNotificationPayloadPublisherNameKey, "pn")
TEXT(FCNotificationPayloadSourceChannelIDKey, "cid")
TEXT(FCNotificationPayloadThumbnailURLKey, "tn2")
TEXT(FCNotificationPayloadTitleKey, "ti")
TEXT(FCOnboardingVersionToResetTo, "onboarding_version_to_reset_to")
TEXT(FCOperationPurposeArticle, "article")
TEXT(FCPPTTestNameKey, "ppt_test_name")
TEXT(FCPeaceOnboardingCompletedKey, "onboarding_completed")
TEXT(FCPersonalizationClearSuggestions, "personalization_clear_suggestions")
TEXT(FCPersonalizationDisregardTimeForSuggestions, "personalization_disregard_time_for_suggestions")
TEXT(FCPersonalizationScriptKey, "personalization_script")
TEXT(FCPersonalizationSimulateSuggestions, "personalization_simulate_suggestions")
TEXT(FCPrimaryLanguageKey, "primary_language")
TEXT(FCPurchaseListChangedNotificationName, "PurchaseListChangedNotification")
TEXT(FCRunningUIAutomationTestsSharedPreferenceKey, "running_ui_automation")
TEXT(FCSensitiveDefaultsSuiteName, "com.apple.newscore2")
TEXT(FCShouldResetOnboardingVersion, "reset_onboarding_version")
TEXT(FCSimulateAppObsolescenceSharedPreferenceKey, "simulate_app_obsolescence")
TEXT(FCSimulateHardwareObsolescenceSharedPreferenceKey, "simulate_hardware_obsolescence")
TEXT(FCSimulateOSObsolescenceSharedPreferenceKey, "simulate_os_obsolescence")
TEXT(FCSimulateServerSidePrivateDataReset, "simulate_server_side_data_reset")
TEXT(FCStorefrontSharedPreferenceKey, "storefront")
TEXT(FCUserActionDatePathComponent, "userActionTime")
TEXT(FCWhitetailOnboardingNeededKey, "feldspar_needs_whats_new")
TEXT(FCWidgetArticleListArticleID, "articleID")
TEXT(FCWidgetArticleListArticleRecordData, "articleRecordData")
TEXT(FCWidgetArticleListFlintDocumentURL, "flintDocumentURL")
TEXT(FCWidgetArticleListParentIssueRecordData, "masterIssueRecordData")
TEXT(FCWidgetArticleListReferralItemQueryItemName, "widgetArticleList")
TEXT(FCWidgetArticleListSectionName, "sectionName")
TEXT(FCWidgetArticleListSourceChannelID, "sourceChannelID")
TEXT(FCWidgetArticleListSourceChannelRecordData, "sourceChannelRecordData")
TEXT(FCWidgetEngagementFilePathQueryItemName, "wef")
TEXT(FCWidgetModeGroupIDPathComponent, "widgetModeGroupID")
TEXT(FCWidgetOnboardingVersionSharedPreferenceKey, "onboarding_version_widget")

// On macOS these are empty until the framework is used. Here they are made at once. The subsystem and the categories are guesses.
LOG(FCAnalyticsLog)
LOG(FCAutoFavoritesLog)
LOG(FCBiomeLog)
LOG(FCDefaultLog)
LOG(FCDiagnosticsLog)
LOG(FCOperationLog)
LOG(FCPersonalizationLog)
LOG(FCPPTLog)
LOG(FCPrivateDataLog)
LOG(FCProgressivePersonalizationLog)
LOG(FCPushNotificationsLog)
LOG(FCTranslationLog)

__attribute__((constructor)) static void createLogs(void)
{
	FCAnalyticsLog = os_log_create("com.apple.newscore", "Analytics");
	FCAutoFavoritesLog = os_log_create("com.apple.newscore", "AutoFavorites");
	FCBiomeLog = os_log_create("com.apple.newscore", "Biome");
	FCDefaultLog = os_log_create("com.apple.newscore", "Default");
	FCDiagnosticsLog = os_log_create("com.apple.newscore", "Diagnostics");
	FCOperationLog = os_log_create("com.apple.newscore", "Operation");
	FCPersonalizationLog = os_log_create("com.apple.newscore", "Personalization");
	FCPPTLog = os_log_create("com.apple.newscore", "PPT");
	FCPrivateDataLog = os_log_create("com.apple.newscore", "PrivateData");
	FCProgressivePersonalizationLog = os_log_create("com.apple.newscore", "ProgressivePersonalization");
	FCPushNotificationsLog = os_log_create("com.apple.newscore", "PushNotifications");
	FCTranslationLog = os_log_create("com.apple.newscore", "Translation");
}
