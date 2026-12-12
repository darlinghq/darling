/* SPDX-License-Identifier: GPL-3.0-only */
#include "entitlements-der.h"

#include <stdlib.h>
#include <string.h>

#define TAG_BOOLEAN      0x01
#define TAG_INTEGER      0x02
#define TAG_UTF8_STRING  0x0c
#define TAG_SEQUENCE     0x30
#define TAG_APPLICATION  0x70   /* APPLICATION 16, constructed */
#define TAG_DICTIONARY   0xb0   /* CONTEXT 16, constructed */

#define FORMAT_VERSION 1

struct buffer {
	uint8_t* data;
	size_t length;
	size_t capacity;
};

static const char* const out_of_memory = "out of memory";

static int append(struct buffer* buffer, const void* data, size_t length, const char** error) {
	if (length > SIZE_MAX - buffer->length) {
		*error = out_of_memory;
		return -1;
	}
	if (buffer->length + length > buffer->capacity) {
		size_t capacity = buffer->capacity ? buffer->capacity : 64;
		while (capacity < buffer->length + length) {
			if (capacity > SIZE_MAX / 2) {
				*error = out_of_memory;
				return -1;
			}
			capacity *= 2;
		}
		uint8_t* grown = realloc(buffer->data, capacity);
		if (!grown) {
			*error = out_of_memory;
			return -1;
		}
		buffer->data = grown;
		buffer->capacity = capacity;
	}
	if (length) {
		memcpy(buffer->data + buffer->length, data, length);
	}
	buffer->length += length;
	return 0;
}

/* a tag, the definite length (short form up to 127, else the fewest bytes) and the content */
static int append_tlv(struct buffer* out, uint8_t tag, const void* content, size_t length, const char** error) {
	uint8_t header[2 + sizeof(size_t)];
	size_t header_length = 0;

	header[header_length++] = tag;
	if (length < 0x80) {
		header[header_length++] = (uint8_t)length;
	} else {
		uint8_t digits[sizeof(size_t)];
		size_t count = 0;
		for (size_t rest = length; rest; rest >>= 8) {
			digits[count++] = (uint8_t)rest;
		}
		header[header_length++] = (uint8_t)(0x80 | count);
		while (count) {
			header[header_length++] = digits[--count];
		}
	}
	return (append(out, header, header_length, error) || append(out, content, length, error)) ? -1 : 0;
}

/* the INTEGER content: big-endian two's complement without redundant leading bytes */
static size_t integer_content(int64_t value, uint8_t out[8]) {
	uint64_t bits = (uint64_t)value;
	size_t length = 8;

	for (size_t i = 0; i < 8; ++i) {
		out[i] = (uint8_t)(bits >> (56 - 8 * i));
	}
	while (length > 1) {
		uint8_t first = out[8 - length], second = out[8 - length + 1];
		if ((first == 0x00 && !(second & 0x80)) || (first == 0xff && (second & 0x80))) {
			--length;
		} else {
			break;
		}
	}
	memmove(out, out + 8 - length, length);
	return length;
}

static int compare_members(const void* a, const void* b) {
	return strcmp((*(const struct ent_member* const*)a)->key, (*(const struct ent_member* const*)b)->key);
}

static int encode_value(const struct ent_value* value, unsigned depth, struct buffer* out, const char** error);

static int encode_dictionary(const struct ent_value* value, unsigned depth, struct buffer* out, const char** error) {
	struct buffer entries = { 0 };
	const struct ent_member** sorted = NULL;
	int result = -1;

	if (value->count) {
		sorted = malloc(value->count * sizeof(*sorted));
		if (!sorted) {
			*error = out_of_memory;
			goto done;
		}
		for (size_t i = 0; i < value->count; ++i) {
			sorted[i] = &value->members[i];
		}
		qsort(sorted, value->count, sizeof(*sorted), compare_members);
	}

	for (size_t i = 0; i < value->count; ++i) {
		struct buffer entry = { 0 };

		if (!sorted[i]->key[0]) {
			*error = "a dictionary has an empty key";
			goto done;
		}
		if (i && strcmp(sorted[i - 1]->key, sorted[i]->key) == 0) {
			*error = "a dictionary has a duplicate key";
			goto done;
		}
		if (append_tlv(&entry, TAG_UTF8_STRING, sorted[i]->key, strlen(sorted[i]->key), error) ||
		    encode_value(&sorted[i]->value, depth, &entry, error) ||
		    append_tlv(&entries, TAG_SEQUENCE, entry.data, entry.length, error)) {
			free(entry.data);
			goto done;
		}
		free(entry.data);
	}
	result = append_tlv(out, TAG_DICTIONARY, entries.data, entries.length, error);

done:
	free(sorted);
	free(entries.data);
	return result;
}

static int encode_array(const struct ent_value* value, unsigned depth, struct buffer* out, const char** error) {
	struct buffer content = { 0 };
	int result = -1;

	for (size_t i = 0; i < value->count; ++i) {
		if (encode_value(&value->elements[i], depth, &content, error)) {
			goto done;
		}
	}
	result = append_tlv(out, TAG_SEQUENCE, content.data, content.length, error);

done:
	free(content.data);
	return result;
}

/* @p depth is the number of arrays and dictionaries around @p value */
static int encode_value(const struct ent_value* value, unsigned depth, struct buffer* out, const char** error) {
	switch (value->kind) {
		case ENT_BOOL: {
			uint8_t content = value->boolean ? 0xff : 0x00;
			return append_tlv(out, TAG_BOOLEAN, &content, 1, error);
		}
		case ENT_INT: {
			uint8_t content[8];
			return append_tlv(out, TAG_INTEGER, content, integer_content(value->integer, content), error);
		}
		case ENT_STRING:
			return append_tlv(out, TAG_UTF8_STRING, value->string, strlen(value->string), error);
		case ENT_ARRAY:
		case ENT_DICT:
			if (depth >= ENT_MAX_DEPTH) {
				*error = "the property list is nested too deeply";
				return -1;
			}
			return value->kind == ENT_DICT ? encode_dictionary(value, depth + 1, out, error)
			                               : encode_array(value, depth + 1, out, error);
	}
	*error = "unknown value kind";
	return -1;
}

int ent_der_encode(const struct ent_value* root, uint8_t** der, size_t* der_length, const char** error) {
	static const uint8_t version[] = { TAG_INTEGER, 1, FORMAT_VERSION };
	struct buffer body = { 0 }, out = { 0 };

	if (root->kind != ENT_DICT) {
		*error = "the top level of an entitlements property list has to be a dictionary";
		return -1;
	}
	if (append(&body, version, sizeof(version), error) || encode_value(root, 0, &body, error) ||
	    append_tlv(&out, TAG_APPLICATION, body.data, body.length, error)) {
		free(body.data);
		free(out.data);
		return -1;
	}
	free(body.data);
	*der = out.data;
	*der_length = out.length;
	return 0;
}
