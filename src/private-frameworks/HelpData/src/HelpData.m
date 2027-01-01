// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const HPDHelpBookExtension = @"help";
EXPORT NSString *const HPDHelpViewerBundleID = @"com.apple.helpviewer";
EXPORT NSString *const HPDIndexDidChangeNotification = @"HPDIndexDidChangeNotification";
EXPORT NSString *const HPDResultAppVersionKey = @"AppVersion";
EXPORT NSString *const HPDResultIsDuplicateAppKey = @"IsDuplicateApp";
EXPORT NSString *const HPDResultURLKey = @"Url";
EXPORT NSString *const HPDXcodeHelpBookID = @"com.apple.dt.Xcode.help";
EXPORT NSString *const HVDDMURLParamBookID = @"bookid";
EXPORT NSString *const HVDDMURLParamTopic = @"topicid";
EXPORT NSString *const HVMacHelpbookID = @"com.apple.machelp";
EXPORT NSString *const HVTaskType = @"task";
EXPORT NSString *const HVURLAnchorCommand = @"anchor";
EXPORT NSString *const HVURLBookIDKey = @"bookID";
EXPORT NSString *const HVURLBookmarkCommand = @"bookmark";
EXPORT NSString *const HVURLOpenbookCommand = @"openbook";
EXPORT NSString *const HVURLSchemeHelp = @"help";
EXPORT NSString *const HVURLSchemeHelpWithColon = @"help:";

// GUESS: the texts are the names. On macOS they are others.
EXPORT NSString *const HPDHelpArticleResult = @"HPDHelpArticleResult";
EXPORT NSString *const HPDHelpSuggestionResult = @"HPDHelpSuggestionResult";
EXPORT NSString *const HPDMacHelpIconPath = @"HPDMacHelpIconPath";
EXPORT NSString *const HPDQueryAnchorSearchOptionKey = @"HPDQueryAnchorSearchOptionKey";
EXPORT NSString *const HPDQuerySearchAllBooksOptionKey = @"HPDQuerySearchAllBooksOptionKey";
EXPORT NSString *const HVOfflineHelpbookID = @"HVOfflineHelpbookID";
EXPORT NSString *const HVOfflineHelpTopicNotConnected = @"HVOfflineHelpTopicNotConnected";
EXPORT NSString *const HVOfflineHelpTopicNotFound = @"HVOfflineHelpTopicNotFound";
EXPORT NSString *const HVURLSchemeSpotlightIndex = @"HVURLSchemeSpotlightIndex";
EXPORT NSString *const WK_DDMAssetURLProtocolRequest = @"WK_DDMAssetURLProtocolRequest";

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(DDMConfig)
DARLING_STUB_CLASS(DDMContext)
DARLING_STUB_CLASS(DDMObjectManager)
DARLING_STUB_CLASS(HPDAuthChallengeHandler)
DARLING_STUB_CLASS(HPDCacheManager)
DARLING_STUB_CLASS(HPDHelpBook)
DARLING_STUB_CLASS(HPDQuery)
DARLING_STUB_CLASS(HPDReachability)
DARLING_STUB_CLASS(HPDResult)
DARLING_STUB_CLASS(HPDSearchManager)
DARLING_STUB_CLASS(DDMObject)
DARLING_STUB_SUBCLASS(DDMTocItem, DDMObject)
DARLING_STUB_SUBCLASS(DDMTopic, DDMObject)
DARLING_STUB_CLASS_OF(DDMAssetURLProtocol, NSURLProtocol)

// NSURLProtocol asks each registered class. This one cannot load anything, so it takes no request.
@implementation DDMAssetURLProtocol (Requests)

+ (BOOL)canInitWithRequest:(NSURLRequest *)request
{
	return NO;
}

+ (NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)request
{
	return request;
}

@end
