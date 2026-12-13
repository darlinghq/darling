/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "archive_stream.h"
#include "header.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

int aa_archive_stream_check(AAArchiveStream stream)
{
	if (__atomic_load_n(&stream->cancelled, __ATOMIC_RELAXED)) {
		errno = ECANCELED;
		return -1;
	}
	if (stream->error) {
		errno = stream->error;
		return -1;
	}
	return 0;
}

int AAArchiveStreamReadHeader(AAArchiveStream stream, AAHeader *header)
{
	if (aa_archive_stream_check(stream) < 0)
		return -1;
	if (!stream->ops->read_header || !header) {
		errno = EINVAL;
		return -1;
	}
	return stream->ops->read_header(stream, header);
}

int AAArchiveStreamReadBlob(AAArchiveStream stream, AAFieldKey key, void *buffer, size_t count)
{
	if (aa_archive_stream_check(stream) < 0)
		return -1;
	if (!stream->ops->read_blob || (!buffer && count)) {
		errno = EINVAL;
		return -1;
	}
	return stream->ops->read_blob(stream, key, buffer, count);
}

int AAArchiveStreamWriteHeader(AAArchiveStream stream, AAHeader header)
{
	if (aa_archive_stream_check(stream) < 0)
		return -1;
	if (!stream->ops->write_header || !header) {
		errno = EINVAL;
		return -1;
	}
	return stream->ops->write_header(stream, header);
}

int AAArchiveStreamWriteBlob(AAArchiveStream stream, AAFieldKey key, const void *buffer, size_t count)
{
	if (aa_archive_stream_check(stream) < 0)
		return -1;
	if (!stream->ops->write_blob || (!buffer && count)) {
		errno = EINVAL;
		return -1;
	}
	return stream->ops->write_blob(stream, key, buffer, count);
}

void AAArchiveStreamCancel(AAArchiveStream stream)
{
	__atomic_store_n(&stream->cancelled, true, __ATOMIC_RELAXED);
}

int AAArchiveStreamClose(AAArchiveStream stream)
{
	return stream ? stream->ops->close(stream) : 0;
}

char *aa_archive_entry_path(AAHeader header)
{
	int index = AAHeaderGetKeyIndex(header, AA_FIELD_PAT);
	if (index < 0 || AAHeaderGetFieldType(header, (uint32_t)index) != AA_FIELD_TYPE_STRING) {
		errno = EBADMSG;
		return NULL;
	}

	const struct aa_field *field = &header->data->fields[index];
	const uint8_t *bytes = header->data->encoded + field->begin;
	size_t length = field->length;
	if (length && bytes[length - 1] == 0)
		--length;
	if (memchr(bytes, 0, length)) {
		errno = EBADMSG;
		return NULL;
	}

	char *path = malloc(length + 1);
	if (path) {
		memcpy(path, bytes, length);
		path[length] = '\0';
	}
	return path;
}

static int process_blobs(AAArchiveStream input, AAArchiveStream output, AAHeader header)
{
	uint8_t buffer[32 * 1024];
	for (uint32_t i = 0; i < header->data->field_count; ++i) {
		const struct aa_field *field = &header->data->fields[i];
		if (field->type != AA_FIELD_TYPE_BLOB)
			continue;

		uint64_t left = field->blob_size;
		do {
			size_t count = left < sizeof(buffer) ? (size_t)left : sizeof(buffer);
			if (AAArchiveStreamReadBlob(input, field->key, buffer, count) < 0
			    || AAArchiveStreamWriteBlob(output, field->key, buffer, count) < 0)
				return -1;
			left -= count;
		} while (left);
	}
	return 0;
}

ssize_t AAArchiveStreamProcess(AAArchiveStream input, AAArchiveStream output, void *msg_data,
    AAEntryMessageProc msg_proc, AAFlagSet flags, int n_threads)
{
	if (!input || !output || !input->ops->read_header || !output->ops->write_header
	    || n_threads < 0) {
		errno = EINVAL;
		return -1;
	}
	if (flags != 0 || n_threads > 1) {
		errno = ENOTSUP;
		return -1;
	}
	if (aa_archive_stream_check(input) < 0 || aa_archive_stream_check(output) < 0)
		return -1;

	AAHeader header = NULL;
	ssize_t entries = 0;
	int result;
	while ((result = AAArchiveStreamReadHeader(input, &header)) > 0) {
		if (msg_proc) {
			char *path = aa_archive_entry_path(header);
			if (!path)
				goto failure;
			int selection = msg_proc(msg_data, AA_ENTRY_MESSAGE_PROCESS_EXCLUDE, path, header);
			free(path);
			if (selection < 0) {
				errno = ECANCELED;
				goto failure;
			}
			if (selection > 0)
				continue;
		}
		if (entries == SSIZE_MAX) {
			errno = EOVERFLOW;
			goto failure;
		}
		if (AAArchiveStreamWriteHeader(output, header) < 0
		    || process_blobs(input, output, header) < 0)
			goto failure;
		++entries;
	}
	if (result < 0 || aa_archive_stream_check(output) < 0)
		goto failure;

	AAHeaderDestroy(header);
	return entries;

failure:
	output->error = errno ? errno : EIO;
	AAHeaderDestroy(header);
	errno = output->error;
	return -1;
}
