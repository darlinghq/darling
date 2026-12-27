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

BACKUP_EXPORT @interface BUStarfieldTimelineLayer : CALayer @end

#endif
