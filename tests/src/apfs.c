/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * Guest test verifying all 158 exported symbols and safe stub values
 * of APFS.framework via dlopen/dlsym.
 */

#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static const char default_apfs_path[] =
	"/System/Library/PrivateFrameworks/APFS.framework/APFS";

static const char *const k_apfs_constants[] = {
	"kAPFSContainerBlocksizeKey",
	"kAPFSContainerExtentAddressKey",
	"kAPFSContainerExtentLengthKey",
	"kAPFSContainerExtentsListKey",
	"kAPFSContainerFSTypeKey",
	"kAPFSContainerSizeKey",
	"kAPFSContainerTidemarkKey",
	"kAPFSPurgeExtentIteratorBatchSize",
	"kAPFSPurgeExtentIteratorOptions",
	"kAPFSPurgeExtentIteratorUrgency",
	"kAPFSStreamCreateEmbedCRC",
	"kAPFSStreamCreateReadAlignment",
	"kAPFSStreamRestoreSkipSnapshot",
	"kAPFSVolumeAllowUnwrittenExtents",
	"kAPFSVolumeCaseSensitiveKey",
	"kAPFSVolumeContentProtectedKey",
	"kAPFSVolumeCreateSynchronousKey",
	"kAPFSVolumeEffaceableKey",
	"kAPFSVolumeEncryptedACMKey",
	"kAPFSVolumeEncryptedKey",
	"kAPFSVolumeFSIndexKey",
	"kAPFSVolumeGroupSiblingFSIndexKey",
	"kAPFSVolumeNameKey",
	"kAPFSVolumeNoAutomountAtCreateKey",
	"kAPFSVolumeQuotaSizeKey",
	"kAPFSVolumeReserveSizeKey",
	"kAPFSVolumeRoleKey",
	"kAPFSVolumeSkipEAPFSKey",
	"kAPFSVolumeUUIDKey",
};

static const char *const apfs_fail_funcs[] = {
	"APFSCancelContainerResize",
	"APFSCaptureCreatePreallocFile",
	"APFSCaptureDeletePreallocFile",
	"APFSCaptureExtendPreallocSizeForFile",
	"APFSCaptureFinishCaptureForFile",
	"APFSCaptureStartCaptureInFile",
	"APFSContainerCommitTemporaryCheckpoint",
	"APFSContainerDefrag",
	"APFSContainerEFIEmbed",
	"APFSContainerMigrateMediaKeys",
	"APFSContainerResize",
	"APFSContainerResizeEx",
	"APFSContainerResizePrepare",
	"APFSContainerSetDefrag",
	"APFSContainerStitchVolumeGroup",
	"APFSContainerVolumeGroupAdd",
	"APFSContainerVolumeGroupRemove",
	"APFSContainerVolumeGroupSyncUnlockRecords",
	"APFSContainerWaitForReaper",
	"APFSContainerWipeVolumeKeys",
	"APFSContainerWriteBurstStats",
	"APFSPurgeExtentIteratorDestroy",
	"APFSPurgeExtentIteratorIterate",
	"APFSSetupMetadataRollingMediaKey",
	"APFSStatisticsProcessContainer",
	"APFSStreamCreateFinish",
	"APFSStreamCreatePrepare",
	"APFSStreamCreateRead",
	"APFSStreamFingerprintFinish",
	"APFSStreamFingerprintPrepare",
	"APFSStreamFingerprintWrite",
	"APFSStreamRestoreFinish",
	"APFSStreamRestorePrepare",
	"APFSStreamRestoreWrite",
	"APFSVolumeAddHints",
	"APFSVolumeAddHintsWithOptions",
	"APFSVolumeAddUnlockRecords",
	"APFSVolumeAddUnlockRecordsWithOptions",
	"APFSVolumeBindNewKEKToVEK",
	"APFSVolumeBindNewKEKToVEKWithOptions",
	"APFSVolumeCacheKey",
	"APFSVolumeCancelOfflinePurge",
	"APFSVolumeConvertToUserCrypto",
	"APFSVolumeCreate",
	"APFSVolumeCreateForMSU",
	"APFSVolumeDelete",
	"APFSVolumeDeleteOtiLockerData",
	"APFSVolumeDisableFileVault",
	"APFSVolumeDisableFileVaultWithOptions",
	"APFSVolumeEnableFilevault",
	"APFSVolumeEnableFilevaultWithOptions",
	"APFSVolumeEnableUserProtection",
	"APFSVolumeEnableUserProtectionWithOptions",
	"APFSVolumeEscrowVEK",
	"APFSVolumeEvictOtiLocker",
	"APFSVolumeLock",
	"APFSVolumeMigrateMediaKey",
	"APFSVolumePauseCrypto",
	"APFSVolumePayloadSet",
	"APFSVolumePerformOfflinePurge",
	"APFSVolumePurgeOtiLocker",
	"APFSVolumeRemoveHint",
	"APFSVolumeRemoveUnlockRecord",
	"APFSVolumeResetUnlockRecord",
	"APFSVolumeResetUnlockRecordWithOptions",
	"APFSVolumeResumeCrypto",
	"APFSVolumeSetDefrag",
	"APFSVolumeSetHint",
	"APFSVolumeSetOtiLockerData",
	"APFSVolumeSetUnlockRecord",
	"APFSVolumeTranscribePFK",
	"APFSVolumeUnlockAnyUnlockRecord",
	"APFSVolumeUnlockAnyUnlockRecordWithOptions",
	"APFSVolumeUnlockUnlockRecord",
	"APFSVolumeUnlockUnlockRecordWithOptions",
	"APFSVolumeUpdateBounds",
	"APFSVolumeUpdateUnlockRecord",
	"APFSVolumeUpdateUnlockRecordWithOptions",
	"APFSVolumeVerifyKey",
	"APFSVolumeVerifyUnlockRecord",
	"APFSVolumeVerifyUnlockRecordWithOptions",
};

static const char *const apfs_zero_funcs[] = {
	"APFSContainerEFIGetVersion",
	"APFSContainerGetDefrag",
	"APFSContainerGetFreeExtentHistogram",
	"APFSContainerGetFreespaceInfo",
	"APFSContainerGetMaxVolumeCount",
	"APFSContainerGetMinimalSize",
	"APFSContainerGetResizeProgress",
	"APFSContainerGetSpaceInfo",
	"APFSContainerVolumeGroupGet",
	"APFSContainerVolumeGroupGetFirmlinks",
	"APFSContainerVolumeGroupGetSystemAndDataVolumes",
	"APFSContainerVolumeGroupGetVolumes",
	"APFSExtendedSpaceInfo",
	"APFSGetFragmentationHistogram",
	"APFSOverProvModel",
	"APFSPersonaVolumeNeedsCryptoMigration",
	"APFSShouldSealSystemVolume",
	"APFSStatistics",
	"APFSStreamCreateEstimateProgress",
	"APFSVolumeGetDefrag",
	"APFSVolumeGetPurgeableSpace",
	"APFSVolumeGetSiDPState",
	"APFSVolumeGetSpaceInfo",
	"APFSVolumeGetVEKState",
	"APFSVolumeInfoForUnmountedDisk",
	"APFSVolumeNeedsCryptoMigration",
	"APFSVolumeQueryCryptoProgress",
	"APFSVolumeRole",
	"APFSVolumeRoleFind",
	"APFSVolumeUnlockGetUnlockRecordState",
};

static const char *const apfs_null_funcs[] = {
	"APFSContainerGetBootDevice",
	"APFSDecodeMetricsString",
	"APFSGetExclavePath",
	"APFSGetVolumeGroupID",
	"APFSMakeCompatibleName",
	"APFSPurgeExtentIteratorCopyState",
	"APFSPurgeExtentIteratorCreate",
	"APFSPurgeExtentIteratorCreateWithState",
	"APFSUniquifyName",
	"APFSVolumeGeneratePersonalRecoveryKey",
	"APFSVolumeGetHint",
	"APFSVolumeGetOtiLockerData",
	"APFSVolumeGetUnlockRecord",
	"APFSVolumeGetWVEK",
	"APFSVolumeListCFUUIDsOfUnlockRecords",
	"APFSVolumeListOtiLockerData",
	"APFSVolumeListUUIDsOfUnlockRecords",
	"APFSVolumePayloadGet",
};

static void *load_symbol(void *handle, const char *name)
{
	const char *err;
	void *sym;

	(void)dlerror();
	sym = dlsym(handle, name);
	err = dlerror();
	if (err != NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): %s\n", name, err);
		return NULL;
	}
	if (sym == NULL) {
		fprintf(stderr, "FAIL: dlsym(%s): returned NULL\n", name);
		return NULL;
	}
	return sym;
}

static int check_int_funcs(void *handle, const char *const *names, size_t count, int expected)
{
	int failures = 0;

	for (size_t i = 0; i < count; i++) {
		void *sym = load_symbol(handle, names[i]);
		int (*fn)(void) = NULL;
		int rc;

		if (sym == NULL) {
			failures++;
			continue;
		}
		memcpy(&fn, &sym, sizeof(fn));
		rc = fn();
		if (rc != expected) {
			fprintf(stderr, "FAIL: %s() returned %d, expected %d\n", names[i], rc, expected);
			failures++;
		}
	}
	return failures;
}

static int check_ptr_funcs(void *handle, const char *const *names, size_t count)
{
	int failures = 0;

	for (size_t i = 0; i < count; i++) {
		void *sym = load_symbol(handle, names[i]);
		void *(*fn)(void) = NULL;
		void *res;

		if (sym == NULL) {
			failures++;
			continue;
		}
		memcpy(&fn, &sym, sizeof(fn));
		res = fn();
		if (res != NULL) {
			fprintf(stderr, "FAIL: %s() returned non-NULL\n", names[i]);
			failures++;
		}
	}
	return failures;
}

static int check_null_constants(void *handle, const char *const *names, size_t count)
{
	int failures = 0;

	for (size_t i = 0; i < count; i++) {
		void *sym = load_symbol(handle, names[i]);
		const void *val = &val;

		if (sym == NULL) {
			failures++;
			continue;
		}
		memcpy(&val, sym, sizeof(val));
		if (val != NULL) {
			fprintf(stderr, "FAIL: %s value is non-NULL\n", names[i]);
			failures++;
		}
	}
	return failures;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : default_apfs_path;
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	int failures = 0;

	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	failures += check_null_constants(handle, k_apfs_constants,
		sizeof(k_apfs_constants) / sizeof(k_apfs_constants[0]));
	failures += check_int_funcs(handle, apfs_fail_funcs,
		sizeof(apfs_fail_funcs) / sizeof(apfs_fail_funcs[0]), 1);
	failures += check_int_funcs(handle, apfs_zero_funcs,
		sizeof(apfs_zero_funcs) / sizeof(apfs_zero_funcs[0]), 0);
	failures += check_ptr_funcs(handle, apfs_null_funcs,
		sizeof(apfs_null_funcs) / sizeof(apfs_null_funcs[0]));

	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose(%s): %s\n", path, err != NULL ? err : "unknown error");
		failures++;
	}

	if (failures != 0) {
		fprintf(stderr, "FAIL: apfs_test (%d failures)\n", failures);
		return 1;
	}

	printf("PASS: apfs_test\n");
	return 0;
}
