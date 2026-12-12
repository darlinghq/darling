/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include "header.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

/* AA01 stores opaque values inline and the contents of blobs after the header. */
static const struct {
	AAFieldType type;
	uint8_t size;
} representations[128] = {
	['*'] = { AA_FIELD_TYPE_FLAG, 0 },
	['1'] = { AA_FIELD_TYPE_UINT, 1 },
	['2'] = { AA_FIELD_TYPE_UINT, 2 },
	['4'] = { AA_FIELD_TYPE_UINT, 4 },
	['8'] = { AA_FIELD_TYPE_UINT, 8 },
	['P'] = { AA_FIELD_TYPE_STRING, 2 },
	['F'] = { AA_FIELD_TYPE_HASH, 4 },
	['G'] = { AA_FIELD_TYPE_HASH, 20 },
	['H'] = { AA_FIELD_TYPE_HASH, 32 },
	['I'] = { AA_FIELD_TYPE_HASH, 48 },
	['J'] = { AA_FIELD_TYPE_HASH, 64 },
	['S'] = { AA_FIELD_TYPE_TIMESPEC, 8 },
	['T'] = { AA_FIELD_TYPE_TIMESPEC, 12 },
	['A'] = { AA_FIELD_TYPE_BLOB, 2 },
	['B'] = { AA_FIELD_TYPE_BLOB, 4 },
	['C'] = { AA_FIELD_TYPE_BLOB, 8 },
};

static int parse_fields(struct aa_header_data *header)
{
	const uint8_t *bytes = header->encoded;
	size_t pos = AA_HEADER_PREFIX_SIZE;
	while (pos < header->size) {
		if (header->size - pos < 4)
			return EBADMSG;

		struct aa_field *field = &header->fields[header->field_count];
		for (size_t i = 0; i < 3; ++i) {
			uint8_t c = bytes[pos + i];
			if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
				return EBADMSG;
			field->key.skey[i] = (char)c;
		}

		uint8_t rep = bytes[pos + 3];
		pos += 4;
		if (rep >= sizeof(representations) / sizeof(representations[0])
		    || (rep != '*' && representations[rep].size == 0))
			return EBADMSG;

		AAFieldType type = representations[rep].type;
		size_t length = representations[rep].size;
		if (length > header->size - pos)
			return EBADMSG;

		if (type == AA_FIELD_TYPE_STRING) {
			length = (size_t)aa_read_le(bytes + pos, 2);
			pos += 2;
			if (length > header->size - pos)
				return EBADMSG;
		} else if (type == AA_FIELD_TYPE_BLOB) {
			uint64_t size = aa_read_le(bytes + pos, length);
			if (size > UINT64_MAX - header->payload_size)
				return EOVERFLOW;
			field->blob_size = size;
			field->blob_offset = header->payload_size;
			header->payload_size += size;
		}

		field->representation = rep;
		field->type = type;
		field->begin = (uint16_t)pos;
		field->length = (uint16_t)length;
		pos += length;
		++header->field_count;
	}
	return 0;
}

struct aa_header_data *aa_parse_header(uint8_t *bytes, uint16_t size)
{
	if (size < AA_HEADER_PREFIX_SIZE || memcmp(bytes, "AA01", 4) != 0
	    || aa_read_le(bytes + 4, 2) != size) {
		free(bytes);
		errno = EBADMSG;
		return NULL;
	}

	/* A descriptor requires at least a three-byte key and a subtype. */
	size_t max_fields = (size - AA_HEADER_PREFIX_SIZE) / 4;
	struct aa_header_data *data = calloc(1, sizeof(*data) + max_fields * sizeof(data->fields[0]));
	if (!data) {
		free(bytes);
		return NULL;
	}

	data->references = 1;
	data->encoded = bytes;
	data->size = size;
	int error = parse_fields(data);
	if (error) {
		aa_header_release(data);
		errno = error;
		return NULL;
	}
	return data;
}

void aa_header_retain(struct aa_header_data *data)
{
	__atomic_add_fetch(&data->references, 1, __ATOMIC_RELAXED);
}

void aa_header_release(struct aa_header_data *data)
{
	if (data && __atomic_sub_fetch(&data->references, 1, __ATOMIC_ACQ_REL) == 0) {
		free(data->encoded);
		free(data);
	}
}

AAHeader AAHeaderCreate(void)
{
	static const uint8_t empty[] = { 'A', 'A', '0', '1', AA_HEADER_PREFIX_SIZE, 0 };
	return AAHeaderCreateWithEncodedData(sizeof(empty), empty);
}

AAHeader AAHeaderCreateWithEncodedData(size_t size, const uint8_t *bytes)
{
	if (!bytes || size < AA_HEADER_PREFIX_SIZE || size > UINT16_MAX) {
		errno = EINVAL;
		return NULL;
	}
	uint8_t *copy = malloc(size);
	if (!copy)
		return NULL;
	memcpy(copy, bytes, size);
	struct aa_header_data *data = aa_parse_header(copy, (uint16_t)size);
	if (!data)
		return NULL;

	AAHeader header = malloc(sizeof(*header));
	if (!header) {
		aa_header_release(data);
		return NULL;
	}
	header->data = data;
	return header;
}

void AAHeaderDestroy(AAHeader header)
{
	if (header) {
		aa_header_release(header->data);
		free(header);
	}
}

size_t AAHeaderGetEncodedSize(AAHeader header)
{
	return header->data->size;
}

const uint8_t *AAHeaderGetEncodedData(AAHeader header)
{
	return header->data->encoded;
}

uint32_t AAHeaderGetFieldCount(AAHeader header)
{
	return header->data->field_count;
}

int AAHeaderGetKeyIndex(AAHeader header, AAFieldKey key)
{
	for (uint32_t i = 0; i < header->data->field_count; ++i) {
		if (header->data->fields[i].key.ikey == key.ikey)
			return (int)i;
	}
	return -1;
}

int AAHeaderGetFieldType(AAHeader header, uint32_t index)
{
	if (index >= header->data->field_count) {
		errno = EINVAL;
		return -1;
	}
	return (int)header->data->fields[index].type;
}

AAFieldKey AAHeaderGetFieldKey(AAHeader header, uint32_t index)
{
	if (index >= header->data->field_count)
		return (AAFieldKey){ .ikey = 0 };
	return header->data->fields[index].key;
}

uint64_t AAHeaderGetPayloadSize(AAHeader header)
{
	return header->data->payload_size;
}

static const struct aa_field *get_field(AAHeader header, uint32_t index, AAFieldType type)
{
	if (index >= header->data->field_count || header->data->fields[index].type != type) {
		errno = EINVAL;
		return NULL;
	}
	return &header->data->fields[index];
}

int AAHeaderGetFieldUInt(AAHeader header, uint32_t index, uint64_t *value)
{
	const struct aa_field *field = get_field(header, index, AA_FIELD_TYPE_UINT);
	if (!field)
		return -1;

	*value = aa_read_le(header->data->encoded + field->begin, field->length);
	return 0;
}

int AAHeaderGetFieldString(AAHeader header, uint32_t index, size_t capacity, char *value,
    size_t *length)
{
	const struct aa_field *field = get_field(header, index, AA_FIELD_TYPE_STRING);
	if (!field)
		return -1;

	const uint8_t *bytes = header->data->encoded + field->begin;
	const uint8_t *end = memchr(bytes, 0, field->length);
	size_t size = end ? (size_t)(end - bytes) : field->length;
	if (capacity) {
		if (!value || capacity <= size) {
			errno = ERANGE;
			return -1;
		}
		memcpy(value, bytes, size);
		value[size] = '\0';
	}
	if (length)
		*length = size;
	return 0;
}

int AAHeaderGetFieldHash(AAHeader header, uint32_t index, size_t capacity,
    AAHashFunction *function, uint8_t *value)
{
	const struct aa_field *field = get_field(header, index, AA_FIELD_TYPE_HASH);
	if (!field)
		return -1;

	static const AAHashFunction algorithms[] = {
		AA_HASH_FUNCTION_CRC32, AA_HASH_FUNCTION_SHA1, AA_HASH_FUNCTION_SHA256,
		AA_HASH_FUNCTION_SHA384, AA_HASH_FUNCTION_SHA512,
	};
	if (capacity) {
		if (!value || capacity < field->length) {
			errno = ERANGE;
			return -1;
		}
		memcpy(value, header->data->encoded + field->begin, field->length);
	}
	if (function)
		*function = algorithms[field->representation - 'F'];
	return 0;
}

int AAHeaderGetFieldTimespec(AAHeader header, uint32_t index, struct timespec *value)
{
	const struct aa_field *field = get_field(header, index, AA_FIELD_TYPE_TIMESPEC);
	if (!field)
		return -1;

	const uint8_t *bytes = header->data->encoded + field->begin;
	uint64_t raw = aa_read_le(bytes, 8);
	int64_t seconds = raw <= INT64_MAX ? (int64_t)raw : -1 - (int64_t)(UINT64_MAX - raw);
	uint64_t nanos = field->length == 12 ? aa_read_le(bytes + 8, 4) : 0;
	if (nanos >= 1000000000) {
		errno = EBADMSG;
		return -1;
	}
	if (sizeof(time_t) == 4 && (seconds < INT32_MIN || seconds > INT32_MAX)) {
		errno = EOVERFLOW;
		return -1;
	}
	*value = (struct timespec){ .tv_sec = (time_t)seconds, .tv_nsec = (long)nanos };
	return 0;
}

int AAHeaderGetFieldBlob(AAHeader header, uint32_t index, uint64_t *size, uint64_t *offset)
{
	const struct aa_field *field = get_field(header, index, AA_FIELD_TYPE_BLOB);
	if (!field)
		return -1;

	*size = field->blob_size;
	*offset = field->blob_offset;
	return 0;
}
