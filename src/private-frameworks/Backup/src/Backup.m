/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Backup/Backup.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Backup.m must be compiled with MRC (-fno-objc-arc)"
#endif

BACKUP_EXPORT NSString * const kAXTimeMachineEndedNotification = @"com.apple.backup.AXTimeMachineEnded";
BACKUP_EXPORT NSString * const kAXTimeMachineStartedNotification = @"com.apple.backup.AXTimeMachineStarted";
BACKUP_EXPORT NSString * const kBackupAcknowledgePreOrPostHookNotification = @"com.apple.backup.AcknowledgePreOrPostHookNotification";
BACKUP_EXPORT NSString * const kBackupActionKey = @"action";
BACKUP_EXPORT NSString * const kBackupActionRequestedNotification = @"com.apple.backup.ActionRequestedNotification";
BACKUP_EXPORT NSString * const kBackupBrowseOtherDisks = @"com.apple.peabody.browseOtherDisks";
BACKUP_EXPORT NSString * const kBackupConnectionIDKey = @"ConnectionID";
BACKUP_EXPORT NSString * const kBackupDateKey = @"Date";
BACKUP_EXPORT NSString * const kBackupDiscoverHookClientsNotification = @"com.apple.backup.DiscoverHookClientsNotification";
BACKUP_EXPORT NSString * const kBackupDismissedBackNotification = @"com.apple.backup.BackupDismissedBackNotification";
BACKUP_EXPORT NSString * const kBackupDismissedNotification = @"com.apple.backup.BackupDismissedNotification";
BACKUP_EXPORT NSString * const kBackupEndResizeKey = @"end";
BACKUP_EXPORT NSString * const kBackupHandshakeNotification = @"com.apple.backup.BackupHandshakeNotification";
BACKUP_EXPORT NSString * const kBackupHookPIDKey = @"PID";
BACKUP_EXPORT NSString * const kBackupHookPostKey = @"Post";
BACKUP_EXPORT NSString * const kBackupHookUnregisterKey = @"Unregister";
BACKUP_EXPORT NSString * const kBackupID = @"com.apple.backupd";
BACKUP_EXPORT NSString * const kBackupInvalidateAllSnapshotImagesNotification = @"com.apple.backup.BackupInvalidateAllSnapshotImagesNotification";
BACKUP_EXPORT NSString * const kBackupMachineAddressXAttrKey = @"com.apple.backupd.BackupMachineAddress";
BACKUP_EXPORT NSString * const kBackupMaxWindowSizeKey = @"MaxWindowSize";
BACKUP_EXPORT NSString * const kBackupNavigationSnapshotDateKey = @"SnapshotDate";
BACKUP_EXPORT NSString * const kBackupNavigationSnapshotIsValidKey = @"SnapshotIsValid";
BACKUP_EXPORT NSString * const kBackupNavigationSnapshotURLKey = @"SnapshotURL";
BACKUP_EXPORT NSString * const kBackupNavigationTargetIsValidKey = @"SnapshotTargetIsValid";
BACKUP_EXPORT NSString * const kBackupNotificationObject = @"com.apple.backup.BackupObject";
BACKUP_EXPORT NSString * const kBackupNow = @"com.apple.peabody.backupnow";
BACKUP_EXPORT NSString * const kBackupOptionsKey = @"Options";
BACKUP_EXPORT NSString * const kBackupPIDKey = @"pid";
BACKUP_EXPORT NSString * const kBackupPerformPreOrPostHookNotification = @"com.apple.backup.PerformPreOrPostHookNotification";
BACKUP_EXPORT NSString * const kBackupPrefsPlist = @"com.apple.TimeMachine";
BACKUP_EXPORT NSString * const kBackupRegisterHooksNotification = @"com.apple.backup.RegisterHooksNotification";
BACKUP_EXPORT NSString * const kBackupRequestHandshakeNotification = @"com.apple.backup.BackupRequestHandshakeNotification";
BACKUP_EXPORT NSString * const kBackupRequestStartNotification = @"com.apple.backup.BackupRequestStartNotification";
BACKUP_EXPORT NSString * const kBackupRequestThumbnailNotification = @"com.apple.backup.BackupRequestThumbnailNotification";
BACKUP_EXPORT NSString * const kBackupRestoreAllKey = @"RestoreAll";
BACKUP_EXPORT NSString * const kBackupRestoreNotification = @"com.apple.backup.BackupRestoreNotification";
BACKUP_EXPORT NSString * const kBackupShowChangedItemsOnlyKey = @"ShowChangedItemsOnly";
BACKUP_EXPORT NSString * const kBackupShowChangedItemsToggledNotification = @"com.apple.backup.BackupShowChangedItemsToggledNotification";
BACKUP_EXPORT NSString * const kBackupSnapshotURLKey = @"SnapshotURL";
BACKUP_EXPORT NSString * const kBackupTargetActivateNotification = @"com.apple.backup.BackupTargetActivateNotification";
BACKUP_EXPORT NSString * const kBackupTargetActivatedNotification = @"com.apple.backup.BackupTargetActivatedNotification";
BACKUP_EXPORT NSString * const kBackupTargetChangedNotification = @"com.apple.backup.BackupTargetChangedNotification";
BACKUP_EXPORT NSString * const kBackupTargetDeactivateNotification = @"com.apple.backup.BackupTargetDeactivateNotification";
BACKUP_EXPORT NSString * const kBackupTargetDeactivatedNotification = @"com.apple.backup.BackupTargetDeactivatedNotification";
BACKUP_EXPORT NSString * const kBackupURLInSnapshotKey = @"URLInSnapshot";
BACKUP_EXPORT NSString * const kBackupURLKey = @"URL";
BACKUP_EXPORT NSString * const kBackupUpdateGenericSnapshotImageNotification = @"com.apple.backup.BackupUpdateGenericSnapshotImageNotification";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailBitsPerComponentKey = @"BitsPerComponent";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailBitsPerPixelKey = @"BitsPerPixel";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailBytesPerRowKey = @"BytesPerRow";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailDataKey = @"Data";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailHeightKey = @"Height";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailNotification = @"com.apple.backup.BackupUpdateThumbnailNotification";
BACKUP_EXPORT NSString * const kBackupUpdateThumbnailWidthKey = @"Width";
BACKUP_EXPORT NSString * const kBackupWindowBoundsKey = @"bounds";
BACKUP_EXPORT NSString * const kBackupWindowIDKey = @"WindowID";
BACKUP_EXPORT NSString * const kBackupWindowResizeNotification = @"com.apple.backup.BackupWindowResizeNotification";
BACKUP_EXPORT NSString * const kBackupsTopLevelFolder = @"Backups.backupdb";
BACKUP_EXPORT NSString * const kCompletionDateXAttrKey = @"com.apple.backupd.SnapshotCompletionDate";
BACKUP_EXPORT NSString * const kInvokeTimeMachineNotification = @"com.apple.peabody.show";
BACKUP_EXPORT NSString * const kMobileBackupXAttrKey = @"com.apple.backupdelta.IsMobileBackup";
BACKUP_EXPORT NSString * const kNodeRestoreImagesKey = @"kNodeRestoreImagesKey";
BACKUP_EXPORT NSString * const kNodeRestoreRectKey = @"kNodeRestoreRectKey";
BACKUP_EXPORT NSString * const kSnapshotContainerXAttrKey = @"com.apple.backupd.SnapshotContainer";
BACKUP_EXPORT NSString * const kSnapshotStateXAttrKey = @"com.apple.backupd.SnapshotState";
BACKUP_EXPORT NSString * const kSnapshotVolumeFSEventStoreUUIDXAttrKey = @"com.apple.backupd.SnapshotVolumeFSEventStoreUUID";
BACKUP_EXPORT NSString * const kSnapshotVolumeLastEventBackedUpXAttrKey = @"com.apple.backupd.SnapshotVolumeLastFSEventID";
BACKUP_EXPORT NSString * const kSnapshotVolumeUUIDXAttrKey = @"com.apple.backupd.SnapshotVolumeUUID";
BACKUP_EXPORT NSString * const kStartDateXAttrKey = @"com.apple.backupd.SnapshotStartDate";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define BACKUP_STUB_FN(fn) BACKUP_EXPORT void *fn(void) { return NULL; }
BACKUP_STUB_FN(BUAboutToDeleteSnapshots)
BACKUP_STUB_FN(BUActivatedSnapshot)
BACKUP_STUB_FN(BUChangeTimeMachineTarget)
BACKUP_STUB_FN(BUCopyCurrentTargetOriginalPath)
BACKUP_STUB_FN(BUCopyCurrentTargetSnapshotURL)
BACKUP_STUB_FN(BUCopySnapshotArray)
BACKUP_STUB_FN(BUDeactivatedSnapshot)
BACKUP_STUB_FN(BUDebugAction)
BACKUP_STUB_FN(BUInvalidateAllSnapshotImages)
BACKUP_STUB_FN(BURegisterActivateLoadingSnapshot)
BACKUP_STUB_FN(BURegisterActivateSnapshot)
BACKUP_STUB_FN(BURegisterAnimateInJustBeforeLiveWindowRevealCallback)
BACKUP_STUB_FN(BURegisterCreateEntryWindowImage)
BACKUP_STUB_FN(BURegisterDeactivateSnapshot)
BACKUP_STUB_FN(BURegisterNavigateForwardOrBackward)
BACKUP_STUB_FN(BURegisterRequestRestoreImages)
BACKUP_STUB_FN(BURegisterRequestRevisionID)
BACKUP_STUB_FN(BURegisterRequestSnapshotImage)
BACKUP_STUB_FN(BURegisterSetOKToProcessSnapshotImages)
BACKUP_STUB_FN(BURegisterShowChangedItemsOnlyToggled)
BACKUP_STUB_FN(BURegisterStartTimeMachineFromDock)
BACKUP_STUB_FN(BURegisterStartVersions)
BACKUP_STUB_FN(BURegisterTimeMachineDismissed)
BACKUP_STUB_FN(BURegisterTimeMachineRestore)
BACKUP_STUB_FN(BURegisterUpdatedEntryWindow)
BACKUP_STUB_FN(BURelinquishTimeMachineAccess)
BACKUP_STUB_FN(BURunAllTests)
BACKUP_STUB_FN(BUStartTimeMachine)
BACKUP_STUB_FN(BUTimeMachineAction)
BACKUP_STUB_FN(BUTimeMachineCopyMappedBackupPath)
BACKUP_STUB_FN(BUTimeMachineSetRestoreAllowed)
BACKUP_STUB_FN(BUUpdateGenericSnapshotImage)
BACKUP_STUB_FN(BUUpdateSnapshotImage)
BACKUP_STUB_FN(_BUActivateLoadingSnapshot)
BACKUP_STUB_FN(_BUActivateSnapshot)
BACKUP_STUB_FN(_BUAnimateInJustBeforeLiveWindowReveal)
BACKUP_STUB_FN(_BUContinueResizingWindow)
BACKUP_STUB_FN(_BUDeactivateSnapshot)
BACKUP_STUB_FN(_BUDoneResizingWindow)
BACKUP_STUB_FN(_BUGetStarfieldWindowLevel)
BACKUP_STUB_FN(_BUGetTimeMachineWindowLevel)
BACKUP_STUB_FN(_BUInstallSetSnapshotRootStateHandler)
BACKUP_STUB_FN(_BULockFrontProcess)
BACKUP_STUB_FN(_BUNavigateForwardOrBackward)
BACKUP_STUB_FN(_BURegisterActionRequested)
BACKUP_STUB_FN(_BURegisterInvalidateAllSnapshotImages)
BACKUP_STUB_FN(_BURegisterReceiveGenericSnapshotImage)
BACKUP_STUB_FN(_BURegisterReceiveRevisionID)
BACKUP_STUB_FN(_BURegisterReceiveSnapshotImage)
BACKUP_STUB_FN(_BURegisterSnapshotActivated)
BACKUP_STUB_FN(_BURegisterSnapshotDeactivated)
BACKUP_STUB_FN(_BURegisterTargetChanged)
BACKUP_STUB_FN(_BURegisterViewTopBounds)
BACKUP_STUB_FN(_BURegisterWindowResizePhase)
BACKUP_STUB_FN(_BURequestRestoreImages)
BACKUP_STUB_FN(_BURequestRevisionIDs)
BACKUP_STUB_FN(_BURequestRevisionIDsAsync)
BACKUP_STUB_FN(_BURequestSnapshotImage)
BACKUP_STUB_FN(_BUSetOKToProcessSnapshotImages)
BACKUP_STUB_FN(_BUShowChangedItemsOnly)
BACKUP_STUB_FN(_BUStartResizingWindow)
BACKUP_STUB_FN(_BUTimeMachineDismissed)
BACKUP_STUB_FN(_BUTimeMachineRestore)
BACKUP_STUB_FN(_BUUnlockFrontProcess)
BACKUP_STUB_FN(_BUUpdateSnapshotImage)
BACKUP_STUB_FN(_BUUpdatedEntryWindow)
BACKUP_STUB_FN(_BUUserInvokedTimeMachine)
BACKUP_STUB_FN(_BUViewTopBounds)
#undef BACKUP_STUB_FN

static inline void BackupForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define BACKUP_FWD_CLASS(Cls) \
	BACKUP_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { BackupForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { BackupForwardInvocation(self, inv); } \
	@end

BACKUP_FWD_CLASS(BUStarfieldTimelineLayer)

#undef BACKUP_FWD_CLASS
