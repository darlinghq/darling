/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_H
#define DARLING_APPLEARCHIVE_H

#include <stdint.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AAByteStream_impl *AAByteStream;
typedef uint64_t AAFlagSet;

AAByteStream AAFileStreamOpenWithFD(int fd, int automatic_close);
AAByteStream AAFileStreamOpenWithPath(const char *path, int open_flags, mode_t open_mode);

AAByteStream AADecompressionInputStreamOpen(AAByteStream compressed_stream, AAFlagSet flags,
    int n_threads);

ssize_t AAByteStreamRead(AAByteStream stream, void *buffer, size_t count);
ssize_t AAByteStreamPRead(AAByteStream stream, void *buffer, size_t count, off_t offset);
ssize_t AAByteStreamWrite(AAByteStream stream, const void *buffer, size_t count);
ssize_t AAByteStreamPWrite(AAByteStream stream, const void *buffer, size_t count, off_t offset);
off_t AAByteStreamSeek(AAByteStream stream, off_t offset, int whence);
void AAByteStreamCancel(AAByteStream stream);
int AAByteStreamClose(AAByteStream stream);

#ifdef __cplusplus
}
#endif

#endif
