// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no article is shown.
DARLING_STUB_CLASS(NSSArticleInternal)
DARLING_STUB_CLASS_OF(NSSArticleViewControllerInternal, UIViewController)
DARLING_STUB_CLASS(NSSUserDefaultsDataDestructionItem)

EXPORT NSString *const NSSHTTPSURLScheme = @"https";
EXPORT NSString *const NSSHTTPURLScheme = @"http";
EXPORT NSString *const NSSNewsForYouPathComponent = @"foryou";
EXPORT NSString *const NSSNewsHistoryComponent = @"history";
EXPORT NSString *const NSSNewsNotificationsPathComponent = @"notifications";
EXPORT NSString *const NSSNewsSavedComponent = @"saved";
EXPORT NSString *const NSSNewsTagWidgetBundleID = @"com.apple.news.tag";
EXPORT NSString *const NSSNewsTagWidgetKind = @"topic";
EXPORT NSString *const NSSNewsTodayWidgetBundleID = @"com.apple.news.widget";
EXPORT NSString *const NSSNewsTodayWidgetKind = @"today";
EXPORT NSString *const NSSOpenedFromPathComponent = @"openedFrom";
EXPORT NSString *const NSSSectionPathComponent = @"section";
EXPORT NSString *const NSSSecurityApplicationGroupIdentifier = @"group.com.apple.news";
EXPORT NSString *const NSSSpotlightFeedDomainIdentifier = @"com.apple.news.feed";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const NSSNewsFavoritePickerComponent = @"NSSNewsFavoritePickerComponent";
EXPORT NSString *const NSSNewsWidgetNewsModeCampaignID = @"NSSNewsWidgetNewsModeCampaignID";
EXPORT NSString *const NSSNotificationAttachmentPublisherLogoCompactKey = @"NSSNotificationAttachmentPublisherLogoCompactKey";
EXPORT NSString *const NSSNotificationAttachmentPublisherLogoKey = @"NSSNotificationAttachmentPublisherLogoKey";
EXPORT NSString *const NSSNotificationAttachmentThumbnailKey = @"NSSNotificationAttachmentThumbnailKey";
EXPORT NSString *const NSSSafariSearchCampaignID = @"NSSSafariSearchCampaignID";
EXPORT NSString *const NSSSpotlightArticleDomainIdentifier = @"NSSSpotlightArticleDomainIdentifier";

// Stub: the items are not known, so nothing is deleted.
// GUESS from the name: one argument and no result.
EXPORT void NSSDestroyUserDefaultsDataWithItems(id items)
{
	NSLog(@"STUB: NSSDestroyUserDefaultsDataWithItems does not delete anything");
}
