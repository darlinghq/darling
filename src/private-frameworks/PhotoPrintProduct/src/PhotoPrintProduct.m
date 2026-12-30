// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// From UXKit
@interface UXViewController : NSViewController
@end
@interface UXCollectionViewController : UXViewController
@end

// Stubs: the methods of these classes are not known, so no print product is made or ordered.
DARLING_STUB_CLASS(KHAlertManager)
DARLING_STUB_CLASS(KHCalendarUtility)
DARLING_STUB_CLASS(KHColor)
DARLING_STUB_CLASS(KHCommon)
DARLING_STUB_CLASS(KHController)
DARLING_STUB_CLASS(KHDBModel)
DARLING_STUB_SUBCLASS(KHDBUuidModel, KHDBModel)
DARLING_STUB_CLASS(KHEditor)
DARLING_STUB_SUBCLASS(KHEditorViewController, UXCollectionViewController)
DARLING_STUB_SUBCLASS(KHGridViewController, KHEditorViewController)
DARLING_STUB_CLASS(KHImage)
DARLING_STUB_CLASS(KHLocalization)
DARLING_STUB_SUBCLASS(KHModel, KHDBUuidModel)
DARLING_STUB_SUBCLASS(KHPagingViewController, KHEditorViewController)
DARLING_STUB_CLASS(KHPhotoFrameGeometry)
DARLING_STUB_CLASS(KHPrintsProjectBundleController)
DARLING_STUB_CLASS(KHProductChooserWorkflowController)
DARLING_STUB_CLASS(KHProductSubgroupMenuController)
DARLING_STUB_SUBCLASS(KHProject, KHModel)
DARLING_STUB_SUBCLASS(KHProjectEditor, KHEditor)
DARLING_STUB_CLASS(KHProjectInfo)
DARLING_STUB_SUBCLASS(KHProjectJournalEntry, KHModel)
DARLING_STUB_CLASS(KHProjectLifecycleController)
DARLING_STUB_CLASS(KHProjectManager)
DARLING_STUB_CLASS_OF(KHResourceHydrationOperation, NSBlockOperation)
DARLING_STUB_SUBCLASS(KHSplitViewController, UXViewController)
DARLING_STUB_SUBCLASS(KHUXPrintsEditorViewController, KHSplitViewController)
DARLING_STUB_SUBCLASS(KHUXProductFamilyPickerController, UXViewController)

EXPORT NSString *const KHProjectCreateMethodEmpty = @"empty";
EXPORT NSString *const KHProjectCreateParamsMethod = @"method";
EXPORT NSString *const KHProjectInvalidCoverNotification = @"KHProjectInvalidCoverNotification";
