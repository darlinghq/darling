/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Clean-room minimal stub for APFS.framework.
 * No public declarations exist for these private symbols; signatures and
 * safe stub return values are provisional (zero fabricated APFS state).
 */

#include <APFS/APFS.h>
#include <stddef.h>

#define APFS_EXPORT __attribute__((visibility("default")))

/* Class A: read-only null constants (29) */
APFS_EXPORT const void *const kAPFSContainerBlocksizeKey = NULL;
APFS_EXPORT const void *const kAPFSContainerExtentAddressKey = NULL;
APFS_EXPORT const void *const kAPFSContainerExtentLengthKey = NULL;
APFS_EXPORT const void *const kAPFSContainerExtentsListKey = NULL;
APFS_EXPORT const void *const kAPFSContainerFSTypeKey = NULL;
APFS_EXPORT const void *const kAPFSContainerSizeKey = NULL;
APFS_EXPORT const void *const kAPFSContainerTidemarkKey = NULL;
APFS_EXPORT const void *const kAPFSPurgeExtentIteratorBatchSize = NULL;
APFS_EXPORT const void *const kAPFSPurgeExtentIteratorOptions = NULL;
APFS_EXPORT const void *const kAPFSPurgeExtentIteratorUrgency = NULL;
APFS_EXPORT const void *const kAPFSStreamCreateEmbedCRC = NULL;
APFS_EXPORT const void *const kAPFSStreamCreateReadAlignment = NULL;
APFS_EXPORT const void *const kAPFSStreamRestoreSkipSnapshot = NULL;
APFS_EXPORT const void *const kAPFSVolumeAllowUnwrittenExtents = NULL;
APFS_EXPORT const void *const kAPFSVolumeCaseSensitiveKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeContentProtectedKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeCreateSynchronousKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeEffaceableKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeEncryptedACMKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeEncryptedKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeFSIndexKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeGroupSiblingFSIndexKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeNameKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeNoAutomountAtCreateKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeQuotaSizeKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeReserveSizeKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeRoleKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeSkipEAPFSKey = NULL;
APFS_EXPORT const void *const kAPFSVolumeUUIDKey = NULL;

/* Class B: action / fail-closed functions returning 1 (81) */
APFS_EXPORT int APFSCancelContainerResize(void) { return 1; }
APFS_EXPORT int APFSCaptureCreatePreallocFile(void) { return 1; }
APFS_EXPORT int APFSCaptureDeletePreallocFile(void) { return 1; }
APFS_EXPORT int APFSCaptureExtendPreallocSizeForFile(void) { return 1; }
APFS_EXPORT int APFSCaptureFinishCaptureForFile(void) { return 1; }
APFS_EXPORT int APFSCaptureStartCaptureInFile(void) { return 1; }
APFS_EXPORT int APFSContainerCommitTemporaryCheckpoint(void) { return 1; }
APFS_EXPORT int APFSContainerDefrag(void) { return 1; }
APFS_EXPORT int APFSContainerEFIEmbed(void) { return 1; }
APFS_EXPORT int APFSContainerMigrateMediaKeys(void) { return 1; }
APFS_EXPORT int APFSContainerResize(void) { return 1; }
APFS_EXPORT int APFSContainerResizeEx(void) { return 1; }
APFS_EXPORT int APFSContainerResizePrepare(void) { return 1; }
APFS_EXPORT int APFSContainerSetDefrag(void) { return 1; }
APFS_EXPORT int APFSContainerStitchVolumeGroup(void) { return 1; }
APFS_EXPORT int APFSContainerVolumeGroupAdd(void) { return 1; }
APFS_EXPORT int APFSContainerVolumeGroupRemove(void) { return 1; }
APFS_EXPORT int APFSContainerVolumeGroupSyncUnlockRecords(void) { return 1; }
APFS_EXPORT int APFSContainerWaitForReaper(void) { return 1; }
APFS_EXPORT int APFSContainerWipeVolumeKeys(void) { return 1; }
APFS_EXPORT int APFSContainerWriteBurstStats(void) { return 1; }
APFS_EXPORT int APFSPurgeExtentIteratorDestroy(void) { return 1; }
APFS_EXPORT int APFSPurgeExtentIteratorIterate(void) { return 1; }
APFS_EXPORT int APFSSetupMetadataRollingMediaKey(void) { return 1; }
APFS_EXPORT int APFSStatisticsProcessContainer(void) { return 1; }
APFS_EXPORT int APFSStreamCreateFinish(void) { return 1; }
APFS_EXPORT int APFSStreamCreatePrepare(void) { return 1; }
APFS_EXPORT int APFSStreamCreateRead(void) { return 1; }
APFS_EXPORT int APFSStreamFingerprintFinish(void) { return 1; }
APFS_EXPORT int APFSStreamFingerprintPrepare(void) { return 1; }
APFS_EXPORT int APFSStreamFingerprintWrite(void) { return 1; }
APFS_EXPORT int APFSStreamRestoreFinish(void) { return 1; }
APFS_EXPORT int APFSStreamRestorePrepare(void) { return 1; }
APFS_EXPORT int APFSStreamRestoreWrite(void) { return 1; }
APFS_EXPORT int APFSVolumeAddHints(void) { return 1; }
APFS_EXPORT int APFSVolumeAddHintsWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeAddUnlockRecords(void) { return 1; }
APFS_EXPORT int APFSVolumeAddUnlockRecordsWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeBindNewKEKToVEK(void) { return 1; }
APFS_EXPORT int APFSVolumeBindNewKEKToVEKWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeCacheKey(void) { return 1; }
APFS_EXPORT int APFSVolumeCancelOfflinePurge(void) { return 1; }
APFS_EXPORT int APFSVolumeConvertToUserCrypto(void) { return 1; }
APFS_EXPORT int APFSVolumeCreate(void) { return 1; }
APFS_EXPORT int APFSVolumeCreateForMSU(void) { return 1; }
APFS_EXPORT int APFSVolumeDelete(void) { return 1; }
APFS_EXPORT int APFSVolumeDeleteOtiLockerData(void) { return 1; }
APFS_EXPORT int APFSVolumeDisableFileVault(void) { return 1; }
APFS_EXPORT int APFSVolumeDisableFileVaultWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeEnableFilevault(void) { return 1; }
APFS_EXPORT int APFSVolumeEnableFilevaultWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeEnableUserProtection(void) { return 1; }
APFS_EXPORT int APFSVolumeEnableUserProtectionWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeEscrowVEK(void) { return 1; }
APFS_EXPORT int APFSVolumeEvictOtiLocker(void) { return 1; }
APFS_EXPORT int APFSVolumeLock(void) { return 1; }
APFS_EXPORT int APFSVolumeMigrateMediaKey(void) { return 1; }
APFS_EXPORT int APFSVolumePauseCrypto(void) { return 1; }
APFS_EXPORT int APFSVolumePayloadSet(void) { return 1; }
APFS_EXPORT int APFSVolumePerformOfflinePurge(void) { return 1; }
APFS_EXPORT int APFSVolumePurgeOtiLocker(void) { return 1; }
APFS_EXPORT int APFSVolumeRemoveHint(void) { return 1; }
APFS_EXPORT int APFSVolumeRemoveUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeResetUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeResetUnlockRecordWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeResumeCrypto(void) { return 1; }
APFS_EXPORT int APFSVolumeSetDefrag(void) { return 1; }
APFS_EXPORT int APFSVolumeSetHint(void) { return 1; }
APFS_EXPORT int APFSVolumeSetOtiLockerData(void) { return 1; }
APFS_EXPORT int APFSVolumeSetUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeTranscribePFK(void) { return 1; }
APFS_EXPORT int APFSVolumeUnlockAnyUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeUnlockAnyUnlockRecordWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeUnlockUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeUnlockUnlockRecordWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeUpdateBounds(void) { return 1; }
APFS_EXPORT int APFSVolumeUpdateUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeUpdateUnlockRecordWithOptions(void) { return 1; }
APFS_EXPORT int APFSVolumeVerifyKey(void) { return 1; }
APFS_EXPORT int APFSVolumeVerifyUnlockRecord(void) { return 1; }
APFS_EXPORT int APFSVolumeVerifyUnlockRecordWithOptions(void) { return 1; }

/* Class C: query / getter / predicate functions returning 0 (30) */
APFS_EXPORT int APFSContainerEFIGetVersion(void) { return 0; }
APFS_EXPORT int APFSContainerGetDefrag(void) { return 0; }
APFS_EXPORT int APFSContainerGetFreeExtentHistogram(void) { return 0; }
APFS_EXPORT int APFSContainerGetFreespaceInfo(void) { return 0; }
APFS_EXPORT int APFSContainerGetMaxVolumeCount(void) { return 0; }
APFS_EXPORT int APFSContainerGetMinimalSize(void) { return 0; }
APFS_EXPORT int APFSContainerGetResizeProgress(void) { return 0; }
APFS_EXPORT int APFSContainerGetSpaceInfo(void) { return 0; }
APFS_EXPORT int APFSContainerVolumeGroupGet(void) { return 0; }
APFS_EXPORT int APFSContainerVolumeGroupGetFirmlinks(void) { return 0; }
APFS_EXPORT int APFSContainerVolumeGroupGetSystemAndDataVolumes(void) { return 0; }
APFS_EXPORT int APFSContainerVolumeGroupGetVolumes(void) { return 0; }
APFS_EXPORT int APFSExtendedSpaceInfo(void) { return 0; }
APFS_EXPORT int APFSGetFragmentationHistogram(void) { return 0; }
APFS_EXPORT int APFSOverProvModel(void) { return 0; }
APFS_EXPORT int APFSPersonaVolumeNeedsCryptoMigration(void) { return 0; }
APFS_EXPORT int APFSShouldSealSystemVolume(void) { return 0; }
APFS_EXPORT int APFSStatistics(void) { return 0; }
APFS_EXPORT int APFSStreamCreateEstimateProgress(void) { return 0; }
APFS_EXPORT int APFSVolumeGetDefrag(void) { return 0; }
APFS_EXPORT int APFSVolumeGetPurgeableSpace(void) { return 0; }
APFS_EXPORT int APFSVolumeGetSiDPState(void) { return 0; }
APFS_EXPORT int APFSVolumeGetSpaceInfo(void) { return 0; }
APFS_EXPORT int APFSVolumeGetVEKState(void) { return 0; }
APFS_EXPORT int APFSVolumeInfoForUnmountedDisk(void) { return 0; }
APFS_EXPORT int APFSVolumeNeedsCryptoMigration(void) { return 0; }
APFS_EXPORT int APFSVolumeQueryCryptoProgress(void) { return 0; }
APFS_EXPORT int APFSVolumeRole(void) { return 0; }
APFS_EXPORT int APFSVolumeRoleFind(void) { return 0; }
APFS_EXPORT int APFSVolumeUnlockGetUnlockRecordState(void) { return 0; }

/* Class D: pointer / copy / list / create functions returning NULL (18) */
APFS_EXPORT void *APFSContainerGetBootDevice(void) { return NULL; }
APFS_EXPORT void *APFSDecodeMetricsString(void) { return NULL; }
APFS_EXPORT void *APFSGetExclavePath(void) { return NULL; }
APFS_EXPORT void *APFSGetVolumeGroupID(void) { return NULL; }
APFS_EXPORT void *APFSMakeCompatibleName(void) { return NULL; }
APFS_EXPORT void *APFSPurgeExtentIteratorCopyState(void) { return NULL; }
APFS_EXPORT void *APFSPurgeExtentIteratorCreate(void) { return NULL; }
APFS_EXPORT void *APFSPurgeExtentIteratorCreateWithState(void) { return NULL; }
APFS_EXPORT void *APFSUniquifyName(void) { return NULL; }
APFS_EXPORT void *APFSVolumeGeneratePersonalRecoveryKey(void) { return NULL; }
APFS_EXPORT void *APFSVolumeGetHint(void) { return NULL; }
APFS_EXPORT void *APFSVolumeGetOtiLockerData(void) { return NULL; }
APFS_EXPORT void *APFSVolumeGetUnlockRecord(void) { return NULL; }
APFS_EXPORT void *APFSVolumeGetWVEK(void) { return NULL; }
APFS_EXPORT void *APFSVolumeListCFUUIDsOfUnlockRecords(void) { return NULL; }
APFS_EXPORT void *APFSVolumeListOtiLockerData(void) { return NULL; }
APFS_EXPORT void *APFSVolumeListUUIDsOfUnlockRecords(void) { return NULL; }
APFS_EXPORT void *APFSVolumePayloadGet(void) { return NULL; }
