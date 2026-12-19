/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <compression.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The framing is the one decompression_stream.c reads: "pbze", the block size as a big-endian 64-bit number,
 * then blocks of (decoded size, stored size, stored bytes); a stored size equal to the decoded size is a block
 * kept as it was. Every block but the last has the full block size. */
#define MAX_BLOCK_SIZE (64 * 1024 * 1024)
#define DEFAULT_BLOCK_SIZE (1024 * 1024)

struct compression_stream {
	struct AAByteStream_impl base;
	AAByteStream output;
	size_t block_size;
	uint8_t *pending;
	size_t pending_size;
	/* Where the pending block starts in the output when it already has a (partial) block there; -1 if the
	 * output is positioned at the next block. */
	off_t pending_offset;
	/* The size on disk of that block, record header included: a rewrite must not end before it. */
	off_t pending_old_total;
	int error;
};

static void put_be64(uint8_t *bytes, uint64_t value)
{
	for (int i = 7; i >= 0; --i) {
		bytes[i] = (uint8_t)value;
		value >>= 8;
	}
}

static uint64_t get_be64(const uint8_t *bytes)
{
	uint64_t value = 0;
	for (size_t i = 0; i < 8; ++i)
		value = (value << 8) | bytes[i];
	return value;
}

static int write_all(AAByteStream output, const uint8_t *bytes, size_t size)
{
	while (size) {
		ssize_t n = AAByteStreamWrite(output, bytes, size > SSIZE_MAX ? SSIZE_MAX : size);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		if (n == 0) {
			errno = EIO;
			return -1;
		}
		bytes += n;
		size -= (size_t)n;
	}
	return 0;
}

static int flush_block(struct compression_stream *stream)
{
	size_t size = stream->pending_size;
	if (size == 0)
		return 0;

	/* A block that does not get smaller is stored as it is. */
	uint8_t *packed = malloc(size);
	if (!packed)
		return -1;
	size_t packed_size = compression_encode_buffer(packed, size, stream->pending, size, NULL, COMPRESSION_LZFSE);
	bool keep_packed = packed_size && packed_size < size;
	if (keep_packed && stream->pending_offset >= 0 && (off_t)(16 + packed_size) < stream->pending_old_total)
		keep_packed = false; /* the rewritten block would leave the end of the old one behind it */
	const uint8_t *stored = keep_packed ? packed : stream->pending;
	size_t stored_size = keep_packed ? packed_size : size;

	uint8_t header[16];
	put_be64(header, size);
	put_be64(header + 8, stored_size);
	int result = 0;
	if (stream->pending_offset >= 0 && AAByteStreamSeek(stream->output, stream->pending_offset, SEEK_SET) < 0)
		result = -1;
	if (result == 0 && (write_all(stream->output, header, sizeof(header)) < 0
	    || write_all(stream->output, stored, stored_size) < 0))
		result = -1;
	free(packed);
	stream->pending_offset = -1;
	stream->pending_size = 0;
	return result;
}

static ssize_t compression_write(AAByteStream base, const void *buffer, size_t count)
{
	struct compression_stream *stream = (struct compression_stream *)base;
	const uint8_t *bytes = buffer;
	size_t done = 0;

	if (stream->error) {
		errno = stream->error;
		return -1;
	}
	while (done < count) {
		size_t room = stream->block_size - stream->pending_size;
		size_t chunk = count - done < room ? count - done : room;
		memcpy(stream->pending + stream->pending_size, bytes + done, chunk);
		stream->pending_size += chunk;
		done += chunk;
		if (stream->pending_size == stream->block_size && flush_block(stream) < 0) {
			stream->error = errno;
			return done ? (ssize_t)done : -1;
		}
	}
	return (ssize_t)count;
}

static int compression_close(AAByteStream base)
{
	struct compression_stream *stream = (struct compression_stream *)base;
	int result = stream->error ? -1 : flush_block(stream);
	free(stream->pending);
	free(stream);
	return result;
}

static const struct aa_byte_stream_ops compression_ops = {
	.write = compression_write,
	.close = compression_close,
};

static struct compression_stream *new_stream(AAByteStream output, size_t block_size)
{
	struct compression_stream *stream = calloc(1, sizeof(*stream));
	if (!stream)
		return NULL;
	stream->pending = malloc(block_size);
	if (!stream->pending) {
		free(stream);
		return NULL;
	}
	stream->base.ops = &compression_ops;
	stream->output = output;
	stream->block_size = block_size;
	stream->pending_offset = -1;
	return stream;
}

AAByteStream AACompressionOutputStreamOpen(AAByteStream compressed_stream,
    AACompressionAlgorithm compression_algorithm, size_t block_size, AAFlagSet flags, int n_threads)
{
	if (!compressed_stream || n_threads < 0) {
		errno = EINVAL;
		return NULL;
	}
	if (block_size == 0)
		block_size = DEFAULT_BLOCK_SIZE;
	if (block_size > MAX_BLOCK_SIZE) {
		errno = EINVAL;
		return NULL;
	}
	if (flags != 0 || n_threads > 1 || compression_algorithm != AA_COMPRESSION_ALGORITHM_LZFSE) {
		errno = ENOTSUP;
		return NULL;
	}

	uint8_t header[12] = "pbze";
	put_be64(header + 4, block_size);
	if (write_all(compressed_stream, header, sizeof(header)) < 0)
		return NULL;
	struct compression_stream *stream = new_stream(compressed_stream, block_size);
	return stream ? &stream->base : NULL;
}

AAByteStream AACompressionOutputStreamOpenExisting(AAByteStream compressed_stream, AAFlagSet flags,
    int n_threads)
{
	if (!compressed_stream || n_threads < 0) {
		errno = EINVAL;
		return NULL;
	}
	if (flags != 0 || n_threads > 1) {
		errno = ENOTSUP;
		return NULL;
	}

	/* The existing stream must be random access: its blocks are walked to find where writing resumes. */
	uint8_t header[16];
	ssize_t n = AAByteStreamPRead(compressed_stream, header, 12, 0);
	if (n != 12 || memcmp(header, "pbze", 4) != 0) {
		errno = n < 0 ? errno : EINVAL;
		return NULL;
	}
	uint64_t block_size = get_be64(header + 4);
	if (block_size == 0 || block_size > MAX_BLOCK_SIZE) {
		errno = EINVAL;
		return NULL;
	}
	struct compression_stream *stream = new_stream(compressed_stream, (size_t)block_size);
	if (!stream)
		return NULL;

	off_t offset = 12;
	for (;;) {
		n = AAByteStreamPRead(compressed_stream, header, sizeof(header), offset);
		if (n == 0)
			break;
		if (n != (ssize_t)sizeof(header)) {
			errno = n < 0 ? errno : EIO;
			goto fail;
		}
		uint64_t decoded_size = get_be64(header), stored_size = get_be64(header + 8);
		if (decoded_size == 0 || decoded_size > block_size || stored_size == 0 || stored_size > decoded_size) {
			errno = EINVAL;
			goto fail;
		}
		if (decoded_size < block_size) {
			/* A partial last block: take it back into the pending block and rewrite it. */
			uint8_t *stored = malloc((size_t)stored_size);
			if (!stored)
				goto fail;
			ssize_t got = AAByteStreamPRead(compressed_stream, stored, (size_t)stored_size, offset + 16);
			int ok = got == (ssize_t)stored_size;
			if (ok && stored_size == decoded_size)
				memcpy(stream->pending, stored, (size_t)decoded_size);
			else if (ok)
				ok = compression_decode_buffer(stream->pending, (size_t)decoded_size, stored,
				    (size_t)stored_size, NULL, COMPRESSION_LZFSE) == decoded_size;
			free(stored);
			if (!ok) {
				errno = EIO;
				goto fail;
			}
			stream->pending_size = (size_t)decoded_size;
			stream->pending_offset = offset;
			stream->pending_old_total = 16 + (off_t)stored_size;
			return &stream->base;
		}
		offset += 16 + (off_t)stored_size;
	}
	if (AAByteStreamSeek(compressed_stream, offset, SEEK_SET) < 0)
		goto fail;
	return &stream->base;

fail:
	free(stream->pending);
	free(stream);
	return NULL;
}
