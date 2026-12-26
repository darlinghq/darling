/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef CHUNKINGLIBRARY_H
#define CHUNKINGLIBRARY_H

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CHUNKINGLIBRARY_EXPORT
#define CHUNKINGLIBRARY_EXPORT __attribute__((visibility("default")))
#define CHUNKINGLIBRARY_EXPORT_LOCAL
#endif

/* const CFStringRef constants (values verified by Rung 3 metadata/probe) */
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kCKItemChunkLength;
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kCKItemChunkProfileConfigurationDefaultProfilePolicy;
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kCKItemChunkProfileConfigurationFileExtensionToProfileMap;
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kCKItemChunkProfileConfigurationVersion;
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kCKItemSubchunkLength;
CHUNKINGLIBRARY_EXPORT extern const CFStringRef kChunkingLibraryErrorDomain;

/* Non-ObjC constants (UNKNOWN kind/value; GUESS zero-initialized 16-byte storage) */
CHUNKINGLIBRARY_EXPORT extern const unsigned char kCKChunkListCacheXattrName[16];
CHUNKINGLIBRARY_EXPORT extern const unsigned char kCKCustomFixedChunkFileTypeHint[16];
CHUNKINGLIBRARY_EXPORT extern const unsigned char kCKFileSignatureCacheMinFileSize[16];
CHUNKINGLIBRARY_EXPORT extern const unsigned char kCKFileSignatureCacheXattrName[16];

/* Pure-C functions (all 192 signatures/semantics UNKNOWN; conservative GUESS stubs) */
CHUNKINGLIBRARY_EXPORT int CK2CalculateFileSignatureWithFlags(void);
CHUNKINGLIBRARY_EXPORT int CK2CalculateItemSignatureWithFlags(void);
CHUNKINGLIBRARY_EXPORT int CKCalculateChunkSignatureAndEncryptionKey(void);
CHUNKINGLIBRARY_EXPORT int CKCalculateFileSignature(void);
CHUNKINGLIBRARY_EXPORT int CKCheckChunkStoreDB(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkCoderCreate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkCoderFinish(void);
CHUNKINGLIBRARY_EXPORT int CKChunkCoderUpdate(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkCryptorCreate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkCryptorFinish(void);
CHUNKINGLIBRARY_EXPORT int CKChunkCryptorUpdate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsBoundaryKey(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsChunkEncrypted(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsChunkEncryptionKeyScheme(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsChunkEncryptionKeySchemeByte(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsChunkScheme(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsChunkSchemeByte(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestArgumentsGetClass(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestArgumentsV1Create(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestArgumentsV2ChunkKey(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestArgumentsV2WithBoundaryKeyCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestArgumentsV2WithChunkKeyCreate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestResultsChunkKey(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestResultsChunkLength(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestResultsChunkSignature(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestResultsCreate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestResultsEqual(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestResultsGetClass(void);
CHUNKINGLIBRARY_EXPORT int CKChunkDigestResultsSignatureAndKeyEqual(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestResultsV1Create(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkDigestResultsV2Create(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkEncryptionKeyCopy(void);
CHUNKINGLIBRARY_EXPORT int CKChunkEncryptionKeySize(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkKeyCreateWithHexString(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkKeySchemeAndSignatureCopyCString(void);
CHUNKINGLIBRARY_EXPORT int CKChunkKeysEqual(void);
CHUNKINGLIBRARY_EXPORT int CKChunkListForToken(void);
CHUNKINGLIBRARY_EXPORT int CKChunkRefsForToken(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSchemeAndEncryptionKeySize(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkSchemeAndSignatureCopyCString(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSchemeAndSignatureSize(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSchemeSignatureAndKeySize(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignatureAndKeySize(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkSignatureCopy(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkSignatureCreateWithHexString(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkSignatureGeneratorCreate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignatureGeneratorFinish(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignatureGeneratorUpdate(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignatureIsValidN(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignatureSize(void);
CHUNKINGLIBRARY_EXPORT int CKChunkSignaturesEqual(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkStoreCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkStoreCreateAtFilesystemPath(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkStoreCreateAtFilesystemPathWithTmpDir(void);
CHUNKINGLIBRARY_EXPORT int CKChunkStoreDefaultProfilerType(void);
CHUNKINGLIBRARY_EXPORT void CKChunkStoreInvalidate(void);
CHUNKINGLIBRARY_EXPORT void CKChunkStoreRelease(void);
CHUNKINGLIBRARY_EXPORT void CKChunkStoreResetTestFlags(void);
CHUNKINGLIBRARY_EXPORT void CKChunkStoreSetDefaultProfilerType(void);
CHUNKINGLIBRARY_EXPORT void CKChunkStoreSetTestFlags(void);
CHUNKINGLIBRARY_EXPORT int CKChunkStoreTestFlags(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkTypeDescription(void);
CHUNKINGLIBRARY_EXPORT void *CKChunkerProfileTypeDescription(void);
CHUNKINGLIBRARY_EXPORT int CKCleanChunkStoreDBForInode(void);
CHUNKINGLIBRARY_EXPORT int CKCommitChunkedFile(void);
CHUNKINGLIBRARY_EXPORT int CKCommitDatabaseTransactions(void);
CHUNKINGLIBRARY_EXPORT int CKCompactStorage(void);
CHUNKINGLIBRARY_EXPORT int CKConvertFileToChunked(void);
CHUNKINGLIBRARY_EXPORT int CKConvertTemporaryChunks(void);
CHUNKINGLIBRARY_EXPORT void *CKCopyChunkCache(void);
CHUNKINGLIBRARY_EXPORT void *CKCopyChunkListForStoredFileToken(void);
CHUNKINGLIBRARY_EXPORT void *CKCopyDataForChunkID(void);
CHUNKINGLIBRARY_EXPORT void *CKCreateChunkIDsFromFD(void);
CHUNKINGLIBRARY_EXPORT void *CKCreateChunkIDsFromFile(void);
CHUNKINGLIBRARY_EXPORT void *CKCreateRegisteredChunk(void);
CHUNKINGLIBRARY_EXPORT void *CKCreateRegisteredChunkWithSubchunkBlob(void);
CHUNKINGLIBRARY_EXPORT void *CKCreateStoredFile(void);
CHUNKINGLIBRARY_EXPORT int CKDecryptData(void);
CHUNKINGLIBRARY_EXPORT void *CKDefaultProfilePolicyTypeDescription(void);
CHUNKINGLIBRARY_EXPORT int CKDefaultProfilePolicyTypeFromString(void);
CHUNKINGLIBRARY_EXPORT int CKEncryptData(void);
CHUNKINGLIBRARY_EXPORT int CKEncryptionKeySize(void);
CHUNKINGLIBRARY_EXPORT void *CKErrorCreateWithFormat(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestArgumentsBoundaryKey(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestArgumentsFileEncrypted(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestArgumentsFileKey(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestArgumentsFileScheme(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestArgumentsFileSchemeByte(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsGetClass(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV1WithFileCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV1WithPackageCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV2ForPackageWithBoundaryKeyCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV2ForPackageWithVerificationKeyCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV2WithBoundaryKeyCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestArgumentsV2WithFileKeyCreate(void);
CHUNKINGLIBRARY_EXPORT void *CKFileDigestResultsCreate(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestResultsEqual(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestResultsFileLength(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestResultsFileSignature(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestResultsFileVerificationKey(void);
CHUNKINGLIBRARY_EXPORT int CKFileDigestResultsHasFileLength(void);
CHUNKINGLIBRARY_EXPORT void *CKFileSchemeAndSignatureCopyCString(void);
CHUNKINGLIBRARY_EXPORT int CKFileSchemeAndSignatureSize(void);
CHUNKINGLIBRARY_EXPORT void *CKFileSignatureCopy(void);
CHUNKINGLIBRARY_EXPORT void *CKFileSignatureCreateWithHexString(void);
CHUNKINGLIBRARY_EXPORT void *CKFileSignatureGeneratorCreate(void);
CHUNKINGLIBRARY_EXPORT int CKFileSignatureGeneratorFinish(void);
CHUNKINGLIBRARY_EXPORT int CKFileSignatureGeneratorUpdate(void);
CHUNKINGLIBRARY_EXPORT int CKFileSignatureIsValidN(void);
CHUNKINGLIBRARY_EXPORT int CKFileSignatureSize(void);
CHUNKINGLIBRARY_EXPORT int CKFileSignaturesEqual(void);
CHUNKINGLIBRARY_EXPORT int CKFixupChunkCacheAfterExchangeData(void);
CHUNKINGLIBRARY_EXPORT int CKGetCacheBlobFd(void);
CHUNKINGLIBRARY_EXPORT int CKGetLocationOfChunkInStorage(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredChunk(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredChunks(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredChunksForFileSignature(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredChunksForItemID(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredFileItemID(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredFileMetadata(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredFileSignature(void);
CHUNKINGLIBRARY_EXPORT int CKGetRegisteredItems(void);
CHUNKINGLIBRARY_EXPORT int CKKeyForRegisteredChunk(void);
CHUNKINGLIBRARY_EXPORT void CKLibraryInit(void);
CHUNKINGLIBRARY_EXPORT int CKLockChunkStore(void);
CHUNKINGLIBRARY_EXPORT int CKLockChunks(void);
CHUNKINGLIBRARY_EXPORT int CKLongReadLockChunkStore(void);
CHUNKINGLIBRARY_EXPORT void CKLongReadUnlockChunkStore(void);
CHUNKINGLIBRARY_EXPORT int CKProfileResultsConfigurationVersion(void);
CHUNKINGLIBRARY_EXPORT void *CKProfileResultsCreate(void);
CHUNKINGLIBRARY_EXPORT int CKProfileResultsIsDefault(void);
CHUNKINGLIBRARY_EXPORT int CKProfileResultsResolvedFileExtension(void);
CHUNKINGLIBRARY_EXPORT int CKProfileResultsType(void);
CHUNKINGLIBRARY_EXPORT void *CKProfileTypeDescription(void);
CHUNKINGLIBRARY_EXPORT int CKProfileTypeFromString(void);
CHUNKINGLIBRARY_EXPORT int CKReadLockChunkStore(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterChunk(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterChunksForFileWithHint(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterChunksForItem(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterFile(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterItemAndChunks(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterNeededChunk(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterTemporaryChunk(void);
CHUNKINGLIBRARY_EXPORT int CKRegisterTemporaryChunks(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkAtIndex(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkIsEncrypted(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkItemID(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkKey(void);
CHUNKINGLIBRARY_EXPORT void *CKRegisteredChunkKeyCopyCString(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkLength(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkLocation(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkOffset(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkRowID(void);
CHUNKINGLIBRARY_EXPORT void CKRegisteredChunkSetItemID(void);
CHUNKINGLIBRARY_EXPORT void CKRegisteredChunkSetLength(void);
CHUNKINGLIBRARY_EXPORT void CKRegisteredChunkSetLocation(void);
CHUNKINGLIBRARY_EXPORT void CKRegisteredChunkSetOffset(void);
CHUNKINGLIBRARY_EXPORT void CKRegisteredChunkSetRowID(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkSignature(void);
CHUNKINGLIBRARY_EXPORT void *CKRegisteredChunkSignatureCopyCString(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkSize(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkSubchunkBlobSize(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkSuccessorOffset(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredChunkType(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredItemCount(void);
CHUNKINGLIBRARY_EXPORT int CKRegisteredSubchunkDigest(void);
CHUNKINGLIBRARY_EXPORT int CKRelocateTemporaryChunk(void);
CHUNKINGLIBRARY_EXPORT int CKRemoveStoredFile(void);
CHUNKINGLIBRARY_EXPORT int CKSchemeAndEncryptionKeySize(void);
CHUNKINGLIBRARY_EXPORT int CKSchemeAndSignatureSize(void);
CHUNKINGLIBRARY_EXPORT int CKSchemeSignatureAndKeySize(void);
CHUNKINGLIBRARY_EXPORT void CKSetCacheBlobFd(void);
CHUNKINGLIBRARY_EXPORT int CKSignatureAndKeySize(void);
CHUNKINGLIBRARY_EXPORT int CKSignatureSize(void);
CHUNKINGLIBRARY_EXPORT void *CKStreamCoderCreate(void);
CHUNKINGLIBRARY_EXPORT int CKStreamCoderFinish(void);
CHUNKINGLIBRARY_EXPORT int CKStreamCoderUpdate(void);
CHUNKINGLIBRARY_EXPORT int CKStreamKeyDerivation(void);
CHUNKINGLIBRARY_EXPORT int CKSubchunkBlobSize(void);
CHUNKINGLIBRARY_EXPORT int CKSubchunkMaxLength(void);
CHUNKINGLIBRARY_EXPORT int CKTokenForRegisteredChunk(void);
CHUNKINGLIBRARY_EXPORT int CKTokenForStoredChunk(void);
CHUNKINGLIBRARY_EXPORT void CKUnlockChunkStore(void);
CHUNKINGLIBRARY_EXPORT void CKUnlockChunks(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterAllTemporaryChunks(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterChunksForItem(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterFile(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterTemporaryChunk(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterTemporaryChunks(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterTemporaryNChunk(void);
CHUNKINGLIBRARY_EXPORT int CKUnregisterTemporaryTChunk(void);
CHUNKINGLIBRARY_EXPORT int CKValidateSignature(void);

#ifdef CHUNKINGLIBRARY_EXPORT_LOCAL
#undef CHUNKINGLIBRARY_EXPORT
#undef CHUNKINGLIBRARY_EXPORT_LOCAL
#endif

#ifdef __cplusplus
}
#endif

#endif /* CHUNKINGLIBRARY_H */
