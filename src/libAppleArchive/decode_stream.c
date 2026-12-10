/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "archive_stream.h"
#include "byte_stream.h"
#include "header.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

struct decode_stream {
	struct AAArchiveStream_impl base;
	AAByteStream input;
	struct aa_header_data *current;
	uint64_t consumed;
	uint32_t next_field;
	bool eof;
};

static int read_payload(struct decode_stream *stream, void *bytes, size_t count)
{
	if (aa_byte_stream_read_exact(stream->input, bytes, count) != 1) {
		stream->base.error = errno ? errno : EIO;
		errno = stream->base.error;
		return -1;
	}
	stream->consumed += count;
	return 0;
}

static int skip_payload_to(struct decode_stream *stream, uint64_t offset)
{
	uint8_t scratch[4096];
	while (stream->consumed < offset) {
		uint64_t left = offset - stream->consumed;
		size_t count = left < sizeof(scratch) ? (size_t)left : sizeof(scratch);
		if (aa_archive_stream_check(&stream->base) < 0 || read_payload(stream, scratch, count) < 0)
			return -1;
	}
	return 0;
}

static int read_entry(AAByteStream input, struct aa_header_data **entry)
{
	uint8_t prefix[AA_HEADER_PREFIX_SIZE];
	int result = aa_byte_stream_read_exact(input, prefix, sizeof(prefix));
	if (result <= 0)
		return result;

	uint16_t size = (uint16_t)aa_read_le(prefix + 4, 2);
	if (memcmp(prefix, "AA01", 4) != 0 || size < sizeof(prefix)) {
		errno = EBADMSG;
		return -1;
	}
	uint8_t *bytes = malloc(size);
	if (!bytes)
		return -1;

	memcpy(bytes, prefix, sizeof(prefix));
	result = aa_byte_stream_read_exact(input, bytes + sizeof(prefix), size - sizeof(prefix));
	if (result != 1) {
		int error = result == 0 ? EIO : errno;
		free(bytes);
		errno = error;
		return -1;
	}

	*entry = aa_parse_header(bytes, size);
	return *entry ? 1 : -1;
}

static int decode_read_header(AAArchiveStream base, AAHeader *header)
{
	struct decode_stream *stream = (struct decode_stream *)base;
	if (stream->eof)
		return 0;

	if (stream->current && skip_payload_to(stream, stream->current->payload_size) < 0)
		return -1;

	struct aa_header_data *next;
	int result = read_entry(stream->input, &next);
	if (result < 0) {
		stream->base.error = errno;
		return -1;
	}
	if (result == 0) {
		stream->eof = true;
		aa_header_release(stream->current);
		stream->current = NULL;
		return 0;
	}

	if (!*header) {
		*header = calloc(1, sizeof(**header));
		if (!*header) {
			stream->base.error = errno;
			aa_header_release(next);
			errno = stream->base.error;
			return -1;
		}
	}
	aa_header_release((*header)->data);
	aa_header_release(stream->current);
	stream->current = next;
	stream->consumed = 0;
	stream->next_field = 0;
	aa_header_retain(next);
	(*header)->data = next;
	return 1;
}

static int decode_read_blob(AAArchiveStream base, AAFieldKey key, void *buffer, size_t count)
{
	struct decode_stream *stream = (struct decode_stream *)base;
	if (!stream->current) {
		errno = EINVAL;
		return -1;
	}

	const struct aa_header_data *header = stream->current;
	for (uint32_t i = stream->next_field; i < header->field_count; ++i) {
		const struct aa_field *field = &header->fields[i];
		if (field->type != AA_FIELD_TYPE_BLOB || field->key.ikey != key.ikey)
			continue;

		uint64_t end = field->blob_offset + field->blob_size;
		uint64_t start = field->blob_offset > stream->consumed ? field->blob_offset : stream->consumed;
		if (count > end - start) {
			errno = ERANGE;
			return -1;
		}
		if (skip_payload_to(stream, start) < 0 || read_payload(stream, buffer, count) < 0)
			return -1;

		stream->next_field = stream->consumed == end ? i + 1 : i;
		return 0;
	}

	errno = EINVAL;
	return -1;
}

static int decode_close(AAArchiveStream base)
{
	struct decode_stream *stream = (struct decode_stream *)base;
	aa_header_release(stream->current);
	free(stream);
	return 0;
}

static const struct aa_archive_stream_ops decode_ops = {
	.read_header = decode_read_header,
	.read_blob = decode_read_blob,
	.close = decode_close,
};

AAArchiveStream AADecodeArchiveInputStreamOpen(AAByteStream input, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads)
{
	(void)msg_data;
	if (!input || n_threads < 0) {
		errno = EINVAL;
		return NULL;
	}
	if (msg_proc || flags != 0 || n_threads > 1) {
		errno = ENOTSUP;
		return NULL;
	}

	struct decode_stream *stream = calloc(1, sizeof(*stream));
	if (!stream)
		return NULL;
	stream->base.ops = &decode_ops;
	stream->input = input;
	return &stream->base;
}
