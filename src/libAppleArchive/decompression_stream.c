/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "byte_stream.h"
#include <compression.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* Limit scratch allocations independently of the size declared by the input. */
#define MAX_BLOCK_SIZE (64 * 1024 * 1024)

struct decompression_stream {
	struct AAByteStream_impl base;
	AAByteStream input;
	size_t block_size;
	uint8_t *decoded;
	size_t decoded_size;
	size_t offset;
	int error;
	bool last_block;
	bool eof;
};

static uint64_t read_be64(const uint8_t *bytes)
{
	uint64_t value = 0;
	for (size_t i = 0; i < 8; ++i)
		value = (value << 8) | bytes[i];
	return value;
}

/* Return 0 on EOF before a record, 1 on a complete record, or -1 on error. */
static int read_record(AAByteStream input, uint8_t *buffer, size_t size)
{
	size_t done = 0;
	while (done < size) {
		errno = 0;
		ssize_t n = AAByteStreamRead(input, buffer + done, size - done);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			if (errno == 0)
				errno = EIO;
			return -1;
		}
		if (n == 0) {
			if (done == 0)
				return 0;
			errno = EIO;
			return -1;
		}
		done += (size_t)n;
	}
	return 1;
}

static int next_block(struct decompression_stream *stream)
{
	uint8_t header[16];
	int result = read_record(stream->input, header, sizeof(header));
	if (result <= 0)
		return result;

	uint64_t decoded_size = read_be64(header);
	uint64_t stored_size = read_be64(header + 8);
	if (stream->last_block || decoded_size > stream->block_size
	    || stored_size == 0 || stored_size > decoded_size) {
		errno = EINVAL;
		return -1;
	}

	/* One additional byte distinguishes an exact decode from truncated output. */
	uint8_t *decoded = realloc(stream->decoded, (size_t)decoded_size + 1);
	if (!decoded)
		return -1;
	stream->decoded = decoded;

	uint8_t *stored = decoded;
	if (stored_size != decoded_size) {
		stored = malloc((size_t)stored_size);
		if (!stored)
			return -1;
	}

	result = read_record(stream->input, stored, (size_t)stored_size);
	if (result == 0)
		errno = EIO;
	if (stored != decoded) {
		if (result == 1 && compression_decode_buffer(decoded, (size_t)decoded_size + 1,
		    stored, (size_t)stored_size, NULL, COMPRESSION_LZFSE) != decoded_size) {
			errno = EIO;
			result = -1;
		}
		free(stored);
	}
	if (result != 1)
		return -1;

	stream->decoded_size = (size_t)decoded_size;
	stream->offset = 0;
	stream->last_block = decoded_size < stream->block_size;
	return 1;
}

static ssize_t decompression_read(AAByteStream base, void *buffer, size_t count)
{
	struct decompression_stream *stream = (struct decompression_stream *)base;
	if (count == 0)
		return 0;
	if (stream->error) {
		errno = stream->error;
		return -1;
	}
	if (stream->eof)
		return 0;

	if (stream->offset == stream->decoded_size) {
		int result = next_block(stream);
		if (result < 0) {
			stream->error = errno;
			return -1;
		}
		if (result == 0) {
			stream->eof = true;
			return 0;
		}
	}
	size_t remaining = stream->decoded_size - stream->offset;
	if (count > remaining)
		count = remaining;
	memcpy(buffer, stream->decoded + stream->offset, count);
	stream->offset += count;
	return (ssize_t)count;
}

static int decompression_close(AAByteStream base)
{
	struct decompression_stream *stream = (struct decompression_stream *)base;
	free(stream->decoded);
	free(stream);
	return 0;
}

static const struct aa_byte_stream_ops decompression_ops = {
	.read = decompression_read,
	.close = decompression_close,
};

AAByteStream AADecompressionInputStreamOpen(AAByteStream compressed_stream, AAFlagSet flags,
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

	uint8_t header[12];
	int result = read_record(compressed_stream, header, sizeof(header));
	if (result != 1) {
		if (result == 0)
			errno = EIO;
		return NULL;
	}
	if (memcmp(header, "pbze", 4) != 0) {
		errno = ENOTSUP;
		return NULL;
	}
	uint64_t block_size = read_be64(header + 4);
	if (block_size == 0 || block_size > MAX_BLOCK_SIZE) {
		errno = EINVAL;
		return NULL;
	}

	struct decompression_stream *stream = calloc(1, sizeof(*stream));
	if (!stream)
		return NULL;
	stream->base.ops = &decompression_ops;
	stream->input = compressed_stream;
	stream->block_size = (size_t)block_size;
	return &stream->base;
}
