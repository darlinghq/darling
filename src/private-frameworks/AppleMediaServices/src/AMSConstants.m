/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>

// The values are those of macOS 26. Nothing here posts the notifications.
// Test: tests/src/applemediaservices_symbols.m
NSString * const AMSAccountCookiesChangedNotificationName = @"com.apple.AppleMediaServices.cookieschanged";
NSString * const AMSAccountFlagPersonalization = @"personalization";
NSString * const AMSAccountFlagUnderThirteen = @"underThirteen";
NSString * const AMSAccountMediaTypeAppStore = @"com.apple.AppleMediaServices.accountmediatype.appstore";
NSString * const AMSAccountMediaTypeAppStoreSandbox = @"com.apple.AppleMediaServices.accountmediatype.appstore.sandbox";
NSString * const AMSAccountMediaTypeBooks = @"com.apple.AppleMediaServices.accountmediatype.books";
NSString * const AMSAccountMediaTypePodcasts = @"com.apple.AppleMediaServices.accountmediatype.itunes";
NSString * const AMSBagChangedNotification = @"AMSBagChangedNotification";
NSString * const AMSBagInvalidatedNotification = @"AMSBagInvalidatedNotification";
NSString * const AMSErrorUserInfoKeyStatusCode = @"AMSStatusCode";
NSString * const AMSFamilyContentDeletionNotification = @"com.apple.StoreServices.SSVFamilyContentDeletionNotification";
NSString * const AMSLookupKeyProfileLockup = @"lockup";
NSString * const AMSLookupKeyProfileProduct = @"product";
NSString * const AMSLookupKeyProfileURL = @"url";
NSString * const AMSLookupPropertyIsAuthenticated = @"isAuthenticated";
NSString * const AMSLookupPropertyItemIdentifier = @"id";
NSString * const AMSLookupPropertyResults = @"results";
NSString * const AMSLookupPropertyStatus = @"status";
