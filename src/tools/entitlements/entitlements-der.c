/* SPDX-License-Identifier: GPL-3.0-only */
#include "entitlements-der.h"

#include <stdlib.h>
#include <string.h>

#define TAG_BOOLEAN      0x01
#define TAG_INTEGER      0x02
#define TAG_UTF8_STRING  0x0c
#define TAG_SEQUENCE     0x30
#define TAG_LEGACY_SET   0x31
#define TAG_APPLICATION  0x70   /* APPLICATION 16, constructed */
#define TAG_DICTIONARY   0xb0   /* CONTEXT 16, constructed */

#define FORMAT_VERSION 1
#define DECODE_MAX_DEPTH 12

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

void ent_value_free(struct ent_value* value) {
	switch (value->kind) {
		case ENT_STRING:
			free((void*)value->string);
			break;
		case ENT_ARRAY:
			for (size_t i = 0; i < value->count; ++i) {
				ent_value_free(&value->elements[i]);
			}
			free(value->elements);
			break;
		case ENT_DICT:
			for (size_t i = 0; i < value->count; ++i) {
				free((void*)value->members[i].key);
				ent_value_free(&value->members[i].value);
			}
			free(value->members);
			break;
		default:
			break;
	}
	*value = (struct ent_value){ 0 };
}

struct der_input {
	const uint8_t* bytes;
	size_t length;
};

static bool read_tlv(struct der_input* input, uint8_t* tag, struct der_input* body) {
	if (input->length < 2) {
		return false;
	}

	const uint8_t* bytes = input->bytes;
	size_t header_size = 2;
	size_t length = bytes[1];
	if (length & 0x80) {
		size_t digits = length & 0x7f;
		if (!digits || digits > sizeof(size_t) || digits > input->length - header_size) {
			return false;
		}
		length = 0;
		while (digits--) {
			length = (length << 8) | bytes[header_size++];
		}
	}
	if (length > input->length - header_size) {
		return false;
	}

	*tag = bytes[0];
	*body = (struct der_input){ bytes + header_size, length };
	input->bytes += header_size + length;
	input->length -= header_size + length;
	return true;
}

static bool read_tag(struct der_input* input, uint8_t expected, struct der_input* body) {
	uint8_t tag;
	return read_tlv(input, &tag, body) && tag == expected;
}

static bool read_integer(struct der_input body, int64_t* value) {
	if (body.length > sizeof(int64_t)) {
		return false;
	}
	bool negative = body.length && (body.bytes[0] & 0x80) != 0;
	uint64_t bits = negative ? UINT64_MAX : 0;
	for (size_t i = 0; i < body.length; ++i) {
		bits = (bits << 8) | body.bytes[i];
	}
	*value = negative ? -1 - (int64_t)~bits : (int64_t)bits;
	return true;
}

static enum ent_der_result read_string(struct der_input body, const char** out) {
	if (memchr(body.bytes, 0, body.length)) {
		return ENT_DER_MALFORMED;
	}
	char* copy = malloc(body.length + 1);
	if (!copy) {
		return ENT_DER_NO_MEMORY;
	}
	memcpy(copy, body.bytes, body.length);
	copy[body.length] = '\0';
	*out = copy;
	return ENT_DER_OK;
}

static enum ent_der_result decode_value(struct der_input* input, uint8_t dictionary_tag,
                                       unsigned depth, struct ent_value* out);

static enum ent_der_result decode_dictionary(struct der_input body, uint8_t dictionary_tag,
                                            unsigned depth, struct ent_value* out) {
	for (size_t i = 0; i < out->count; ++i) {
		struct ent_member* member = &out->members[i];
		struct der_input entry, key;
		if (!read_tag(&body, TAG_SEQUENCE, &entry) || !read_tag(&entry, TAG_UTF8_STRING, &key) || !key.length) {
			return ENT_DER_MALFORMED;
		}

		enum ent_der_result result = read_string(key, &member->key);
		if (result != ENT_DER_OK) {
			return result;
		}
		/* Only version 1 requires strictly increasing keys. */
		if (dictionary_tag == TAG_DICTIONARY && i && strcmp(out->members[i - 1].key, member->key) >= 0) {
			return ENT_DER_MALFORMED;
		}

		result = decode_value(&entry, dictionary_tag, depth, &member->value);
		if (result != ENT_DER_OK) {
			return result;
		}
		if (entry.length) {
			return ENT_DER_MALFORMED;
		}
	}
	return ENT_DER_OK;
}

static enum ent_der_result decode_container(struct der_input body, uint8_t dictionary_tag,
                                           unsigned depth, struct ent_value* out) {
	if (depth >= DECODE_MAX_DEPTH) {
		return ENT_DER_MALFORMED;
	}

	/* Count the immediate children so a container needs only one allocation. */
	size_t count = 0;
	for (struct der_input scan = body; scan.length; ++count) {
		uint8_t tag;
		struct der_input child;
		if (!read_tlv(&scan, &tag, &child)) {
			return ENT_DER_MALFORMED;
		}
	}
	if (!count) {
		return ENT_DER_OK;
	}

	if (out->kind == ENT_DICT) {
		out->members = calloc(count, sizeof(*out->members));
		if (!out->members) {
			return ENT_DER_NO_MEMORY;
		}
		out->count = count;
		return decode_dictionary(body, dictionary_tag, depth + 1, out);
	}

	out->elements = calloc(count, sizeof(*out->elements));
	if (!out->elements) {
		return ENT_DER_NO_MEMORY;
	}
	out->count = count;
	for (size_t i = 0; i < count; ++i) {
		enum ent_der_result result = decode_value(&body, dictionary_tag, depth + 1, &out->elements[i]);
		if (result != ENT_DER_OK) {
			return result;
		}
	}
	return ENT_DER_OK;
}

static enum ent_der_result decode_value(struct der_input* input, uint8_t dictionary_tag,
                                       unsigned depth, struct ent_value* out) {
	uint8_t tag;
	struct der_input body;
	if (!read_tlv(input, &tag, &body)) {
		return ENT_DER_MALFORMED;
	}
	if (tag == dictionary_tag) {
		out->kind = ENT_DICT;
		return decode_container(body, dictionary_tag, depth, out);
	}
	switch (tag) {
		case TAG_BOOLEAN:
			out->kind = ENT_BOOL;
			if (body.length != 1) {
				return ENT_DER_MALFORMED;
			}
			out->boolean = body.bytes[0] != 0;
			return ENT_DER_OK;
		case TAG_INTEGER:
			out->kind = ENT_INT;
			return read_integer(body, &out->integer) ? ENT_DER_OK : ENT_DER_MALFORMED;
		case TAG_UTF8_STRING:
			out->kind = ENT_STRING;
			return read_string(body, &out->string);
		case TAG_SEQUENCE:
			out->kind = ENT_ARRAY;
			return decode_container(body, dictionary_tag, depth, out);
		default:
			return ENT_DER_MALFORMED;
	}
}

enum ent_der_result ent_der_decode(const uint8_t* der, size_t length, struct ent_value* out) {
	*out = (struct ent_value){ 0 };
	if (!der || !length) {
		return ENT_DER_MALFORMED;
	}

	struct der_input input = { der, length }, body;
	uint8_t dictionary_tag;
	if (der[0] == TAG_APPLICATION) {
		struct der_input version;
		int64_t number;
		if (!read_tag(&input, TAG_APPLICATION, &body) || !read_tag(&body, TAG_INTEGER, &version) ||
		    !read_integer(version, &number) || number != FORMAT_VERSION ||
		    !read_tag(&body, TAG_DICTIONARY, &input)) {
			return ENT_DER_MALFORMED;
		}
		dictionary_tag = TAG_DICTIONARY;
	} else {
		if (!read_tag(&input, TAG_LEGACY_SET, &body)) {
			return ENT_DER_MALFORMED;
		}
		input = body;
		dictionary_tag = TAG_LEGACY_SET;
	}

	out->kind = ENT_DICT;
	enum ent_der_result result = decode_container(input, dictionary_tag, 0, out);
	if (result != ENT_DER_OK) {
		ent_value_free(out);
	}
	return result;
}
