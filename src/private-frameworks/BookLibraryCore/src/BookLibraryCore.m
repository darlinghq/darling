// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing is downloaded, bought or found.
DARLING_STUB_CLASS(BLBookletMigrationInfo)
DARLING_STUB_CLASS(BLBookletMigrationStore)
DARLING_STUB_CLASS(BLRequest)
DARLING_STUB_SUBCLASS(BLDownloadManifestRequest, BLRequest)
DARLING_STUB_CLASS(BLDownloadStatus)
DARLING_STUB_CLASS(BLJaliscoBookletItem)
DARLING_STUB_CLASS(BLJaliscoDAAPClient)
DARLING_STUB_CLASS(BLLibraryUtility)
DARLING_STUB_CLASS(BLMetadataStore)
DARLING_STUB_SUBCLASS(BLPurchaseRequest, BLRequest)
DARLING_STUB_CLASS(BLPurchaseResponseItem)
DARLING_STUB_CLASS(BLUtilities)
DARLING_STUB_CLASS(IMLibraryPlist)

EXPORT NSString *const BLDownloadKindAudiobook = @"book";
EXPORT NSString *const BLDownloadKindEBook = @"ebook";
EXPORT NSString *const BLDownloadKindPDF = @"pdf";
EXPORT NSString *const BLDownloadQueuePropertyIsPurchase = @"isPurchase";
EXPORT NSString *const BLDownloadQueuePropertyStoreItemIdentifier = @"storeItemIdentifier";
EXPORT NSString *const BLJaliscoDAAPClientErrorDomain = @"BLJaliscoDAAPClientError";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const BLDownloadQueuePurchaseFailedNotification = @"BLDownloadQueuePurchaseFailedNotification";
EXPORT NSString *const BLDownloadQueuePurchaseSucceededNotification = @"BLDownloadQueuePurchaseSucceededNotification";
