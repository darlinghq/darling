/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stddef.h>
#include <stdio.h>

static const char *const kDefaultPath =
	"/System/Library/PrivateFrameworks/ChunkingLibrary.framework/Versions/A/ChunkingLibrary";

struct cfstring_expect {
	const char *sym;
	const char *value;
};

static const struct cfstring_expect kStrings[] = {
	{ "kCKItemChunkLength", "kCKItemChunkLength" },
	{ "kCKItemChunkProfileConfigurationDefaultProfilePolicy", "kCKItemChunkProfileConfigurationDefaultProfilePolicy" },
	{ "kCKItemChunkProfileConfigurationFileExtensionToProfileMap", "kCKItemChunkProfileConfigurationFileExtensionToProfileMap" },
	{ "kCKItemChunkProfileConfigurationVersion", "kCKItemChunkProfileConfigurationVersion" },
	{ "kCKItemSubchunkLength", "kCKItemSubchunkLength" },
	{ "kChunkingLibraryErrorDomain", "com.apple.chunkinglibrary" },
};

/* Checked for dlsym != NULL only; never dereference constants or call functions */
static const char *const kAllSymbols[] = {
	"CK2CalculateFileSignatureWithFlags",
	"CK2CalculateItemSignatureWithFlags",
	"CKCalculateChunkSignatureAndEncryptionKey",
	"CKCalculateFileSignature",
	"CKCheckChunkStoreDB",
	"CKChunkCoderCreate",
	"CKChunkCoderFinish",
	"CKChunkCoderUpdate",
	"CKChunkCryptorCreate",
	"CKChunkCryptorFinish",
	"CKChunkCryptorUpdate",
	"CKChunkDigestArgumentsBoundaryKey",
	"CKChunkDigestArgumentsChunkEncrypted",
	"CKChunkDigestArgumentsChunkEncryptionKeyScheme",
	"CKChunkDigestArgumentsChunkEncryptionKeySchemeByte",
	"CKChunkDigestArgumentsChunkScheme",
	"CKChunkDigestArgumentsChunkSchemeByte",
	"CKChunkDigestArgumentsGetClass",
	"CKChunkDigestArgumentsV1Create",
	"CKChunkDigestArgumentsV2ChunkKey",
	"CKChunkDigestArgumentsV2WithBoundaryKeyCreate",
	"CKChunkDigestArgumentsV2WithChunkKeyCreate",
	"CKChunkDigestResultsChunkKey",
	"CKChunkDigestResultsChunkLength",
	"CKChunkDigestResultsChunkSignature",
	"CKChunkDigestResultsCreate",
	"CKChunkDigestResultsEqual",
	"CKChunkDigestResultsGetClass",
	"CKChunkDigestResultsSignatureAndKeyEqual",
	"CKChunkDigestResultsV1Create",
	"CKChunkDigestResultsV2Create",
	"CKChunkEncryptionKeyCopy",
	"CKChunkEncryptionKeySize",
	"CKChunkKeyCreateWithHexString",
	"CKChunkKeySchemeAndSignatureCopyCString",
	"CKChunkKeysEqual",
	"CKChunkListForToken",
	"CKChunkRefsForToken",
	"CKChunkSchemeAndEncryptionKeySize",
	"CKChunkSchemeAndSignatureCopyCString",
	"CKChunkSchemeAndSignatureSize",
	"CKChunkSchemeSignatureAndKeySize",
	"CKChunkSignatureAndKeySize",
	"CKChunkSignatureCopy",
	"CKChunkSignatureCreateWithHexString",
	"CKChunkSignatureGeneratorCreate",
	"CKChunkSignatureGeneratorFinish",
	"CKChunkSignatureGeneratorUpdate",
	"CKChunkSignatureIsValidN",
	"CKChunkSignatureSize",
	"CKChunkSignaturesEqual",
	"CKChunkStoreCreate",
	"CKChunkStoreCreateAtFilesystemPath",
	"CKChunkStoreCreateAtFilesystemPathWithTmpDir",
	"CKChunkStoreDefaultProfilerType",
	"CKChunkStoreInvalidate",
	"CKChunkStoreRelease",
	"CKChunkStoreResetTestFlags",
	"CKChunkStoreSetDefaultProfilerType",
	"CKChunkStoreSetTestFlags",
	"CKChunkStoreTestFlags",
	"CKChunkTypeDescription",
	"CKChunkerProfileTypeDescription",
	"CKCleanChunkStoreDBForInode",
	"CKCommitChunkedFile",
	"CKCommitDatabaseTransactions",
	"CKCompactStorage",
	"CKConvertFileToChunked",
	"CKConvertTemporaryChunks",
	"CKCopyChunkCache",
	"CKCopyChunkListForStoredFileToken",
	"CKCopyDataForChunkID",
	"CKCreateChunkIDsFromFD",
	"CKCreateChunkIDsFromFile",
	"CKCreateRegisteredChunk",
	"CKCreateRegisteredChunkWithSubchunkBlob",
	"CKCreateStoredFile",
	"CKDecryptData",
	"CKDefaultProfilePolicyTypeDescription",
	"CKDefaultProfilePolicyTypeFromString",
	"CKEncryptData",
	"CKEncryptionKeySize",
	"CKErrorCreateWithFormat",
	"CKFileDigestArgumentsBoundaryKey",
	"CKFileDigestArgumentsFileEncrypted",
	"CKFileDigestArgumentsFileKey",
	"CKFileDigestArgumentsFileScheme",
	"CKFileDigestArgumentsFileSchemeByte",
	"CKFileDigestArgumentsGetClass",
	"CKFileDigestArgumentsV1WithFileCreate",
	"CKFileDigestArgumentsV1WithPackageCreate",
	"CKFileDigestArgumentsV2ForPackageWithBoundaryKeyCreate",
	"CKFileDigestArgumentsV2ForPackageWithVerificationKeyCreate",
	"CKFileDigestArgumentsV2WithBoundaryKeyCreate",
	"CKFileDigestArgumentsV2WithFileKeyCreate",
	"CKFileDigestResultsCreate",
	"CKFileDigestResultsEqual",
	"CKFileDigestResultsFileLength",
	"CKFileDigestResultsFileSignature",
	"CKFileDigestResultsFileVerificationKey",
	"CKFileDigestResultsHasFileLength",
	"CKFileSchemeAndSignatureCopyCString",
	"CKFileSchemeAndSignatureSize",
	"CKFileSignatureCopy",
	"CKFileSignatureCreateWithHexString",
	"CKFileSignatureGeneratorCreate",
	"CKFileSignatureGeneratorFinish",
	"CKFileSignatureGeneratorUpdate",
	"CKFileSignatureIsValidN",
	"CKFileSignatureSize",
	"CKFileSignaturesEqual",
	"CKFixupChunkCacheAfterExchangeData",
	"CKGetCacheBlobFd",
	"CKGetLocationOfChunkInStorage",
	"CKGetRegisteredChunk",
	"CKGetRegisteredChunks",
	"CKGetRegisteredChunksForFileSignature",
	"CKGetRegisteredChunksForItemID",
	"CKGetRegisteredFileItemID",
	"CKGetRegisteredFileMetadata",
	"CKGetRegisteredFileSignature",
	"CKGetRegisteredItems",
	"CKKeyForRegisteredChunk",
	"CKLibraryInit",
	"CKLockChunkStore",
	"CKLockChunks",
	"CKLongReadLockChunkStore",
	"CKLongReadUnlockChunkStore",
	"CKProfileResultsConfigurationVersion",
	"CKProfileResultsCreate",
	"CKProfileResultsIsDefault",
	"CKProfileResultsResolvedFileExtension",
	"CKProfileResultsType",
	"CKProfileTypeDescription",
	"CKProfileTypeFromString",
	"CKReadLockChunkStore",
	"CKRegisterChunk",
	"CKRegisterChunksForFileWithHint",
	"CKRegisterChunksForItem",
	"CKRegisterFile",
	"CKRegisterItemAndChunks",
	"CKRegisterNeededChunk",
	"CKRegisterTemporaryChunk",
	"CKRegisterTemporaryChunks",
	"CKRegisteredChunkAtIndex",
	"CKRegisteredChunkIsEncrypted",
	"CKRegisteredChunkItemID",
	"CKRegisteredChunkKey",
	"CKRegisteredChunkKeyCopyCString",
	"CKRegisteredChunkLength",
	"CKRegisteredChunkLocation",
	"CKRegisteredChunkOffset",
	"CKRegisteredChunkRowID",
	"CKRegisteredChunkSetItemID",
	"CKRegisteredChunkSetLength",
	"CKRegisteredChunkSetLocation",
	"CKRegisteredChunkSetOffset",
	"CKRegisteredChunkSetRowID",
	"CKRegisteredChunkSignature",
	"CKRegisteredChunkSignatureCopyCString",
	"CKRegisteredChunkSize",
	"CKRegisteredChunkSubchunkBlobSize",
	"CKRegisteredChunkSuccessorOffset",
	"CKRegisteredChunkType",
	"CKRegisteredItemCount",
	"CKRegisteredSubchunkDigest",
	"CKRelocateTemporaryChunk",
	"CKRemoveStoredFile",
	"CKSchemeAndEncryptionKeySize",
	"CKSchemeAndSignatureSize",
	"CKSchemeSignatureAndKeySize",
	"CKSetCacheBlobFd",
	"CKSignatureAndKeySize",
	"CKSignatureSize",
	"CKStreamCoderCreate",
	"CKStreamCoderFinish",
	"CKStreamCoderUpdate",
	"CKStreamKeyDerivation",
	"CKSubchunkBlobSize",
	"CKSubchunkMaxLength",
	"CKTokenForRegisteredChunk",
	"CKTokenForStoredChunk",
	"CKUnlockChunkStore",
	"CKUnlockChunks",
	"CKUnregisterAllTemporaryChunks",
	"CKUnregisterChunksForItem",
	"CKUnregisterFile",
	"CKUnregisterTemporaryChunk",
	"CKUnregisterTemporaryChunks",
	"CKUnregisterTemporaryNChunk",
	"CKUnregisterTemporaryTChunk",
	"CKValidateSignature",
	"kCKChunkListCacheXattrName",
	"kCKCustomFixedChunkFileTypeHint",
	"kCKFileSignatureCacheMinFileSize",
	"kCKFileSignatureCacheXattrName",
	"kCKItemChunkLength",
	"kCKItemChunkProfileConfigurationDefaultProfilePolicy",
	"kCKItemChunkProfileConfigurationFileExtensionToProfileMap",
	"kCKItemChunkProfileConfigurationVersion",
	"kCKItemSubchunkLength",
	"kChunkingLibraryErrorDomain",
};

_Static_assert(sizeof(kStrings) / sizeof(kStrings[0]) == 6, "expected 6 CFStringRef constants");
_Static_assert(sizeof(kAllSymbols) / sizeof(kAllSymbols[0]) == 202, "expected 202 exported symbols");

static void *lookup_sym(void *handle, const char *name, int *failures) {
	(void)dlerror();
	void *sym = dlsym(handle, name);
	if (sym == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: missing symbol %s (%s)\n", name, err != NULL ? err : "unknown error");
		(*failures)++;
	}
	return sym;
}

int main(int argc, char **argv) {
	const char *path = (argc > 1 && argv[1][0] != '\0') ? argv[1] : kDefaultPath;
	int failures = 0;

	(void)dlerror();
	void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (handle == NULL) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlopen(%s): %s\n", path, err != NULL ? err : "unknown error");
		return 1;
	}

	size_t nsyms = sizeof(kAllSymbols) / sizeof(kAllSymbols[0]);
	for (size_t i = 0; i < nsyms; i++) {
		(void)lookup_sym(handle, kAllSymbols[i], &failures);
	}

	size_t nstrs = sizeof(kStrings) / sizeof(kStrings[0]);
	for (size_t i = 0; i < nstrs; i++) {
		(void)dlerror();
		void *sym = dlsym(handle, kStrings[i].sym);
		if (sym == NULL) {
			/* Already reported and counted in the 202-symbol loop above. */
			continue;
		}
		const CFStringRef *ptr = (const CFStringRef *)sym;
		if (*ptr == NULL) {
			fprintf(stderr, "FAIL: %s is NULL\n", kStrings[i].sym);
			failures++;
			continue;
		}
		if (CFGetTypeID(*ptr) != CFStringGetTypeID()) {
			fprintf(stderr, "FAIL: %s is not a CFString\n", kStrings[i].sym);
			failures++;
			continue;
		}
		CFStringRef expected = CFStringCreateWithCString(NULL, kStrings[i].value, kCFStringEncodingUTF8);
		if (expected == NULL) {
			fprintf(stderr, "FAIL: could not allocate expected CFString for %s\n", kStrings[i].sym);
			failures++;
			continue;
		}
		if (!CFEqual(*ptr, expected) || CFStringCompare(*ptr, expected, 0) != kCFCompareEqualTo) {
			fprintf(stderr, "FAIL: %s mismatch (expected %s)\n", kStrings[i].sym, kStrings[i].value);
			failures++;
		}
		CFRelease(expected);
	}

	(void)dlerror();
	if (dlclose(handle) != 0) {
		const char *err = dlerror();
		fprintf(stderr, "FAIL: dlclose: %s\n", err != NULL ? err : "unknown error");
		failures++;
	}

	if (failures != 0) {
		fprintf(stderr, "FAIL: chunkinglibrary_test (%d failures)\n", failures);
		return 1;
	}
	printf("PASS: chunkinglibrary_test\n");
	return 0;
}
