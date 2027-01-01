// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing is shared.
DARLING_STUB_CLASS(SBLShareKitManager)
DARLING_STUB_SUBCLASS(SBLAssetsShareKitManager, SBLShareKitManager)
DARLING_STUB_SUBCLASS(SBLDebugShareKitManager, SBLShareKitManager)

EXPORT NSString *const kSBLPreSharingAlertCancelButtonTitle = @"kSBLPreSharingAlertCancelButtonTitle";
EXPORT NSString *const kSBLPreSharingAlertConfirmButtonTitle = @"kSBLPreSharingAlertConfirmButtonTitle";
EXPORT NSString *const kSBLPreSharingAlertMessage = @"kSBLPreSharingAlertMessage";
EXPORT NSString *const kSBLPreSharingAlertNeeded = @"kSBLPreSharingAlertNeeded";
EXPORT NSString *const kSBLPreSharingAlertTitle = @"kSBLPreSharingAlertTitle";
EXPORT NSString *const kSBLSelectionCustomThumbnailKey = @"kSBLSelectionCustomThumbnailKey";
EXPORT NSString *const kSBLSelectionTitleKey = @"kSBLSelectionTitleKey";
EXPORT NSString *const kSBLShareKitFullscreenKey = @"kSBLShareKitFullscreenKey";
EXPORT NSString *const kSBLShareKitPublishLocationKey = @"kSBLShareKitPublishLocationKey";
EXPORT NSString *const kSBLShareKitScreenInfoKey = @"kSBLShareKitScreenInfoKey";
EXPORT NSString *const kSBLShareKitSharedAlbumActionKey = @"kSBLShareKitSharedAlbumActionKey";
EXPORT NSString *const kSBLShareKitWindowKey = @"kSBLShareKitWindowKey";
EXPORT NSString *const SBLShareKitSharingParameterBounds = @"bounds";
EXPORT NSString *const SBLShareKitSharingParameterImage = @"image";
