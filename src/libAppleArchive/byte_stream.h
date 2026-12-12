/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_BYTE_STREAM_H
#define DARLING_APPLEARCHIVE_BYTE_STREAM_H

#include <AppleArchive/AppleArchive.h>
#include <stdbool.h>

struct aa_byte_stream_ops {
	ssize_t (*read)(AAByteStream, void *, size_t);
	ssize_t (*pread)(AAByteStream, void *, size_t, off_t);
	ssize_t (*write)(AAByteStream, const void *, size_t);
	ssize_t (*pwrite)(AAByteStream, const void *, size_t, off_t);
	off_t (*seek)(AAByteStream, off_t, int);
	int (*close)(AAByteStream);
};

struct AAByteStream_impl {
	const struct aa_byte_stream_ops *ops;
	bool cancelled;
};

/* Return 1 if complete, 0 at clean EOF, or -1 on short record or I/O error. */
__attribute__((visibility("hidden"))) int aa_byte_stream_read_exact(AAByteStream input,
    uint8_t *buffer, size_t size);

#endif
