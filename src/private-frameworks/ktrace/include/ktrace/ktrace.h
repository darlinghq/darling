/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef KTRACE_H
#define KTRACE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define KTRACE_EXPORT __attribute__((visibility("default")))

typedef struct ktrace_file *ktrace_file_t;
typedef struct ktrace_chunk *ktrace_chunk_t;

#ifdef __cplusplus
extern "C" {
#endif

/* The meaning of a parameter called unknown is not known. */
KTRACE_EXPORT ktrace_file_t ktrace_file_open(const char *path, bool unknown);
KTRACE_EXPORT ktrace_file_t ktrace_file_create(void *unknown, const char *path);
/* GUESS: the result types of the next three. The parameters declared as (void) are not known; a caller's arguments are ignored. */
KTRACE_EXPORT void ktrace_file_close(ktrace_file_t file);
KTRACE_EXPORT int ktrace_file_iterate(void);
KTRACE_EXPORT int ktrace_file_append_log_content_from_store(void);

KTRACE_EXPORT void *ktrace_chunk_map_data(ktrace_chunk_t chunk, off_t offset, size_t size);
KTRACE_EXPORT void ktrace_chunk_unmap_data(ktrace_chunk_t chunk, void *data, size_t size);
/* GUESS: the result types of the next two, and that the tag takes only a chunk. */
KTRACE_EXPORT size_t ktrace_chunk_size(ktrace_chunk_t chunk);
KTRACE_EXPORT uint32_t ktrace_chunk_tag(ktrace_chunk_t chunk);

#ifdef __cplusplus
}
#endif

#ifdef __OBJC__
#import <Foundation/Foundation.h>

/* GUESS: the superclass. */
KTRACE_EXPORT
@interface KtraceLoggingDataSource : NSObject
@end
#endif

#endif
