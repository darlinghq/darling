/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BACKUP_H
#define BACKUP_H

#import <Foundation/Foundation.h>
#import <QuartzCore/CALayer.h>

#ifndef BACKUP_EXPORT
#define BACKUP_EXPORT __attribute__((visibility("default")))
#endif

BACKUP_EXPORT extern NSString * const kAXTimeMachineEndedNotification;
BACKUP_EXPORT extern NSString * const kAXTimeMachineStartedNotification;
BACKUP_EXPORT extern NSString * const kBackupAcknowledgePreOrPostHookNotification;
BACKUP_EXPORT extern NSString * const kBackupActionKey;
BACKUP_EXPORT extern NSString * const kBackupActionRequestedNotification;
BACKUP_EXPORT extern NSString * const kBackupBrowseOtherDisks;
BACKUP_EXPORT extern NSString * const kBackupConnectionIDKey;
BACKUP_EXPORT extern NSString * const kBackupDateKey;
BACKUP_EXPORT extern NSString * const kBackupDiscoverHookClientsNotification;
BACKUP_EXPORT extern NSString * const kBackupDismissedBackNotification;
BACKUP_EXPORT extern NSString * const kBackupDismissedNotification;
BACKUP_EXPORT extern NSString * const kBackupEndResizeKey;
BACKUP_EXPORT extern NSString * const kBackupHandshakeNotification;
BACKUP_EXPORT extern NSString * const kBackupHookPIDKey;
BACKUP_EXPORT extern NSString * const kBackupHookPostKey;
BACKUP_EXPORT extern NSString * const kBackupHookUnregisterKey;
BACKUP_EXPORT extern NSString * const kBackupID;
BACKUP_EXPORT extern NSString * const kBackupInvalidateAllSnapshotImagesNotification;
BACKUP_EXPORT extern NSString * const kBackupMachineAddressXAttrKey;
BACKUP_EXPORT extern NSString * const kBackupMaxWindowSizeKey;
BACKUP_EXPORT extern NSString * const kBackupNavigationSnapshotDateKey;
BACKUP_EXPORT extern NSString * const kBackupNavigationSnapshotIsValidKey;
BACKUP_EXPORT extern NSString * const kBackupNavigationSnapshotURLKey;
BACKUP_EXPORT extern NSString * const kBackupNavigationTargetIsValidKey;
BACKUP_EXPORT extern NSString * const kBackupNotificationObject;
BACKUP_EXPORT extern NSString * const kBackupNow;
BACKUP_EXPORT extern NSString * const kBackupOptionsKey;
BACKUP_EXPORT extern NSString * const kBackupPIDKey;
BACKUP_EXPORT extern NSString * const kBackupPerformPreOrPostHookNotification;
BACKUP_EXPORT extern NSString * const kBackupPrefsPlist;
BACKUP_EXPORT extern NSString * const kBackupRegisterHooksNotification;
BACKUP_EXPORT extern NSString * const kBackupRequestHandshakeNotification;
BACKUP_EXPORT extern NSString * const kBackupRequestStartNotification;
BACKUP_EXPORT extern NSString * const kBackupRequestThumbnailNotification;
BACKUP_EXPORT extern NSString * const kBackupRestoreAllKey;
BACKUP_EXPORT extern NSString * const kBackupRestoreNotification;
BACKUP_EXPORT extern NSString * const kBackupShowChangedItemsOnlyKey;
BACKUP_EXPORT extern NSString * const kBackupShowChangedItemsToggledNotification;
BACKUP_EXPORT extern NSString * const kBackupSnapshotURLKey;
BACKUP_EXPORT extern NSString * const kBackupTargetActivateNotification;
BACKUP_EXPORT extern NSString * const kBackupTargetActivatedNotification;
BACKUP_EXPORT extern NSString * const kBackupTargetChangedNotification;
BACKUP_EXPORT extern NSString * const kBackupTargetDeactivateNotification;
BACKUP_EXPORT extern NSString * const kBackupTargetDeactivatedNotification;
BACKUP_EXPORT extern NSString * const kBackupURLInSnapshotKey;
BACKUP_EXPORT extern NSString * const kBackupURLKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateGenericSnapshotImageNotification;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailBitsPerComponentKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailBitsPerPixelKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailBytesPerRowKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailDataKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailHeightKey;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailNotification;
BACKUP_EXPORT extern NSString * const kBackupUpdateThumbnailWidthKey;
BACKUP_EXPORT extern NSString * const kBackupWindowBoundsKey;
BACKUP_EXPORT extern NSString * const kBackupWindowIDKey;
BACKUP_EXPORT extern NSString * const kBackupWindowResizeNotification;
BACKUP_EXPORT extern NSString * const kBackupsTopLevelFolder;
BACKUP_EXPORT extern NSString * const kCompletionDateXAttrKey;
BACKUP_EXPORT extern NSString * const kInvokeTimeMachineNotification;
BACKUP_EXPORT extern NSString * const kMobileBackupXAttrKey;
BACKUP_EXPORT extern NSString * const kNodeRestoreImagesKey;
BACKUP_EXPORT extern NSString * const kNodeRestoreRectKey;
BACKUP_EXPORT extern NSString * const kSnapshotContainerXAttrKey;
BACKUP_EXPORT extern NSString * const kSnapshotStateXAttrKey;
BACKUP_EXPORT extern NSString * const kSnapshotVolumeFSEventStoreUUIDXAttrKey;
BACKUP_EXPORT extern NSString * const kSnapshotVolumeLastEventBackedUpXAttrKey;
BACKUP_EXPORT extern NSString * const kSnapshotVolumeUUIDXAttrKey;
BACKUP_EXPORT extern NSString * const kStartDateXAttrKey;

/* GUESS: signatures unknown. */
BACKUP_EXPORT void *BUAboutToDeleteSnapshots(void);
BACKUP_EXPORT void *BUActivatedSnapshot(void);
BACKUP_EXPORT void *BUChangeTimeMachineTarget(void);
BACKUP_EXPORT void *BUCopyCurrentTargetOriginalPath(void);
BACKUP_EXPORT void *BUCopyCurrentTargetSnapshotURL(void);
BACKUP_EXPORT void *BUCopySnapshotArray(void);
BACKUP_EXPORT void *BUDeactivatedSnapshot(void);
BACKUP_EXPORT void *BUDebugAction(void);
BACKUP_EXPORT void *BUInvalidateAllSnapshotImages(void);
BACKUP_EXPORT void *BURegisterActivateLoadingSnapshot(void);
BACKUP_EXPORT void *BURegisterActivateSnapshot(void);
BACKUP_EXPORT void *BURegisterAnimateInJustBeforeLiveWindowRevealCallback(void);
BACKUP_EXPORT void *BURegisterCreateEntryWindowImage(void);
BACKUP_EXPORT void *BURegisterDeactivateSnapshot(void);
BACKUP_EXPORT void *BURegisterNavigateForwardOrBackward(void);
BACKUP_EXPORT void *BURegisterRequestRestoreImages(void);
BACKUP_EXPORT void *BURegisterRequestRevisionID(void);
BACKUP_EXPORT void *BURegisterRequestSnapshotImage(void);
BACKUP_EXPORT void *BURegisterSetOKToProcessSnapshotImages(void);
BACKUP_EXPORT void *BURegisterShowChangedItemsOnlyToggled(void);
BACKUP_EXPORT void *BURegisterStartTimeMachineFromDock(void);
BACKUP_EXPORT void *BURegisterStartVersions(void);
BACKUP_EXPORT void *BURegisterTimeMachineDismissed(void);
BACKUP_EXPORT void *BURegisterTimeMachineRestore(void);
BACKUP_EXPORT void *BURegisterUpdatedEntryWindow(void);
BACKUP_EXPORT void *BURelinquishTimeMachineAccess(void);
BACKUP_EXPORT void *BURunAllTests(void);
BACKUP_EXPORT void *BUStartTimeMachine(void);
BACKUP_EXPORT void *BUTimeMachineAction(void);
BACKUP_EXPORT void *BUTimeMachineCopyMappedBackupPath(void);
BACKUP_EXPORT void *BUTimeMachineSetRestoreAllowed(void);
BACKUP_EXPORT void *BUUpdateGenericSnapshotImage(void);
BACKUP_EXPORT void *BUUpdateSnapshotImage(void);
BACKUP_EXPORT void *_BUActivateLoadingSnapshot(void);
BACKUP_EXPORT void *_BUActivateSnapshot(void);
BACKUP_EXPORT void *_BUAnimateInJustBeforeLiveWindowReveal(void);
BACKUP_EXPORT void *_BUContinueResizingWindow(void);
BACKUP_EXPORT void *_BUDeactivateSnapshot(void);
BACKUP_EXPORT void *_BUDoneResizingWindow(void);
BACKUP_EXPORT void *_BUGetStarfieldWindowLevel(void);
BACKUP_EXPORT void *_BUGetTimeMachineWindowLevel(void);
BACKUP_EXPORT void *_BUInstallSetSnapshotRootStateHandler(void);
BACKUP_EXPORT void *_BULockFrontProcess(void);
BACKUP_EXPORT void *_BUNavigateForwardOrBackward(void);
BACKUP_EXPORT void *_BURegisterActionRequested(void);
BACKUP_EXPORT void *_BURegisterInvalidateAllSnapshotImages(void);
BACKUP_EXPORT void *_BURegisterReceiveGenericSnapshotImage(void);
BACKUP_EXPORT void *_BURegisterReceiveRevisionID(void);
BACKUP_EXPORT void *_BURegisterReceiveSnapshotImage(void);
BACKUP_EXPORT void *_BURegisterSnapshotActivated(void);
BACKUP_EXPORT void *_BURegisterSnapshotDeactivated(void);
BACKUP_EXPORT void *_BURegisterTargetChanged(void);
BACKUP_EXPORT void *_BURegisterViewTopBounds(void);
BACKUP_EXPORT void *_BURegisterWindowResizePhase(void);
BACKUP_EXPORT void *_BURequestRestoreImages(void);
BACKUP_EXPORT void *_BURequestRevisionIDs(void);
BACKUP_EXPORT void *_BURequestRevisionIDsAsync(void);
BACKUP_EXPORT void *_BURequestSnapshotImage(void);
BACKUP_EXPORT void *_BUSetOKToProcessSnapshotImages(void);
BACKUP_EXPORT void *_BUShowChangedItemsOnly(void);
BACKUP_EXPORT void *_BUStartResizingWindow(void);
BACKUP_EXPORT void *_BUTimeMachineDismissed(void);
BACKUP_EXPORT void *_BUTimeMachineRestore(void);
BACKUP_EXPORT void *_BUUnlockFrontProcess(void);
BACKUP_EXPORT void *_BUUpdateSnapshotImage(void);
BACKUP_EXPORT void *_BUUpdatedEntryWindow(void);
BACKUP_EXPORT void *_BUUserInvokedTimeMachine(void);
BACKUP_EXPORT void *_BUViewTopBounds(void);

BACKUP_EXPORT @interface BUStarfieldTimelineLayer : CALayer @end

#endif
