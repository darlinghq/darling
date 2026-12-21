/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_H
#define DARLING_APPLEARCHIVE_H

#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AAByteStream_impl *AAByteStream;
typedef struct DarlingAEAHeader_impl *DarlingAEAHeader;
typedef uint64_t AAFlagSet;

typedef struct AAArchiveStream_impl *AAArchiveStream;
typedef struct AAHeader_impl *AAHeader;
typedef uint32_t AAFieldType;
typedef uint32_t AAHashFunction;
typedef uint32_t AAEntryMessage;
typedef int (*AAEntryMessageProc)(void *arg, AAEntryMessage message, const char *path, void *data);

typedef union {
	char skey[4];
	uint32_t ikey;
} AAFieldKey;

#define AA_FIELD_C(s) ((AAFieldKey){.skey = s})
#define AA_FLAG_IGNORE_EPERM UINT64_C(1)

enum { AA_ENTRY_MESSAGE_PROCESS_EXCLUDE = 50 };

#define AA_FIELD_DAT AA_FIELD_C("DAT")
#define AA_FIELD_PAT AA_FIELD_C("PAT")
#define AA_FIELD_TYP AA_FIELD_C("TYP")
#define AA_FIELD_XAT AA_FIELD_C("XAT")

enum {
	AA_FIELD_TYPE_FLAG = 0,
	AA_FIELD_TYPE_UINT = 1,
	AA_FIELD_TYPE_STRING = 2,
	AA_FIELD_TYPE_HASH = 3,
	AA_FIELD_TYPE_TIMESPEC = 4,
	AA_FIELD_TYPE_BLOB = 5,
};

enum {
	AA_HASH_FUNCTION_CRC32 = 1,
	AA_HASH_FUNCTION_SHA1 = 2,
	AA_HASH_FUNCTION_SHA256 = 3,
	AA_HASH_FUNCTION_SHA384 = 4,
	AA_HASH_FUNCTION_SHA512 = 5,
};

AAByteStream AAFileStreamOpenWithFD(int fd, int automatic_close);
AAByteStream AAFileStreamOpenWithPath(const char *path, int open_flags, mode_t open_mode);

AAByteStream AADecompressionInputStreamOpen(AAByteStream compressed_stream, AAFlagSet flags,
    int n_threads);

typedef uint32_t AACompressionAlgorithm;
enum {
	AA_COMPRESSION_ALGORITHM_NONE = 0,
	AA_COMPRESSION_ALGORITHM_LZ4 = 0x100,
	AA_COMPRESSION_ALGORITHM_ZLIB = 0x205,
	AA_COMPRESSION_ALGORITHM_LZBITMAP = 0x702,
	AA_COMPRESSION_ALGORITHM_LZMA = 0x306,
	AA_COMPRESSION_ALGORITHM_LZFSE = 0x801,
};

AAByteStream AACompressionOutputStreamOpen(AAByteStream compressed_stream,
    AACompressionAlgorithm compression_algorithm, size_t block_size, AAFlagSet flags, int n_threads);
AAByteStream AACompressionOutputStreamOpenExisting(AAByteStream compressed_stream, AAFlagSet flags,
    int n_threads);

/* Internal bridge for the source-built Swift Apple Archive overlay. */
DarlingAEAHeader DarlingAEAHeaderRead(AAByteStream input);
void DarlingAEAHeaderDestroy(DarlingAEAHeader header);
AAByteStream DarlingAEADecryptionOpen(AAByteStream input, DarlingAEAHeader header,
    const void *key, size_t key_size, AAFlagSet flags, int n_threads);

ssize_t AAByteStreamRead(AAByteStream stream, void *buffer, size_t count);
ssize_t AAByteStreamPRead(AAByteStream stream, void *buffer, size_t count, off_t offset);
ssize_t AAByteStreamWrite(AAByteStream stream, const void *buffer, size_t count);
ssize_t AAByteStreamPWrite(AAByteStream stream, const void *buffer, size_t count, off_t offset);
off_t AAByteStreamSeek(AAByteStream stream, off_t offset, int whence);
void AAByteStreamCancel(AAByteStream stream);
int AAByteStreamClose(AAByteStream stream);

AAArchiveStream AADecodeArchiveInputStreamOpen(AAByteStream stream, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads);
AAArchiveStream AAExtractArchiveOutputStreamOpen(const char *dir, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads);
ssize_t AAArchiveStreamProcess(AAArchiveStream input, AAArchiveStream output, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads);
int AAArchiveStreamWriteHeader(AAArchiveStream stream, AAHeader header);
int AAArchiveStreamWriteBlob(AAArchiveStream stream, AAFieldKey key, const void *buffer, size_t count);
int AAArchiveStreamReadHeader(AAArchiveStream stream, AAHeader *header);
int AAArchiveStreamReadBlob(AAArchiveStream stream, AAFieldKey key, void *buffer, size_t count);
void AAArchiveStreamCancel(AAArchiveStream stream);
int AAArchiveStreamClose(AAArchiveStream stream);

AAHeader AAHeaderCreate(void);
AAHeader AAHeaderCreateWithEncodedData(size_t size, const uint8_t *data);
void AAHeaderDestroy(AAHeader header);
size_t AAHeaderGetEncodedSize(AAHeader header);
const uint8_t *AAHeaderGetEncodedData(AAHeader header);
uint32_t AAHeaderGetFieldCount(AAHeader header);
int AAHeaderGetKeyIndex(AAHeader header, AAFieldKey key);
int AAHeaderGetFieldType(AAHeader header, uint32_t index);
AAFieldKey AAHeaderGetFieldKey(AAHeader header, uint32_t index);
uint64_t AAHeaderGetPayloadSize(AAHeader header);
int AAHeaderGetFieldUInt(AAHeader header, uint32_t index, uint64_t *value);
int AAHeaderGetFieldString(AAHeader header, uint32_t index, size_t capacity, char *value,
    size_t *length);
int AAHeaderGetFieldHash(AAHeader header, uint32_t index, size_t capacity,
    AAHashFunction *function, uint8_t *value);
int AAHeaderGetFieldTimespec(AAHeader header, uint32_t index, struct timespec *value);
int AAHeaderGetFieldBlob(AAHeader header, uint32_t index, uint64_t *size, uint64_t *offset);

#ifdef __cplusplus
}
#endif

#endif
