/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_ARCHIVE_STREAM_H
#define DARLING_APPLEARCHIVE_ARCHIVE_STREAM_H

#include <AppleArchive/AppleArchive.h>
#include <stdbool.h>

struct aa_archive_stream_ops {
	int (*read_header)(AAArchiveStream, AAHeader *);
	int (*read_blob)(AAArchiveStream, AAFieldKey, void *, size_t);
	int (*write_header)(AAArchiveStream, AAHeader);
	int (*write_blob)(AAArchiveStream, AAFieldKey, const void *, size_t);
	int (*close)(AAArchiveStream);
};

struct AAArchiveStream_impl {
	const struct aa_archive_stream_ops *ops;
	int error;
	bool cancelled;
};

__attribute__((visibility("hidden"))) int aa_archive_stream_check(AAArchiveStream stream);
__attribute__((visibility("hidden"))) char *aa_archive_entry_path(AAHeader header);

#endif
