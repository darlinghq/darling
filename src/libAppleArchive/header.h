/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#ifndef DARLING_APPLEARCHIVE_HEADER_H
#define DARLING_APPLEARCHIVE_HEADER_H

#include <AppleArchive/AppleArchive.h>

#define AA_HEADER_PREFIX_SIZE 6

struct aa_field {
	AAFieldKey key;
	AAFieldType type;
	uint16_t begin;
	uint16_t length;
	uint8_t representation;
	uint64_t blob_offset;
	uint64_t blob_size;
};

struct aa_header_data {
	unsigned references;
	uint8_t *encoded;
	uint16_t size;
	uint32_t field_count;
	uint64_t payload_size;
	struct aa_field fields[];
};

struct AAHeader_impl {
	struct aa_header_data *data;
};

static inline uint64_t aa_read_le(const uint8_t *bytes, size_t size)
{
	uint64_t result = 0;
	while (size)
		result = (result << 8) | bytes[--size];
	return result;
}

/* Parsing takes ownership of bytes on success and failure. */
__attribute__((visibility("hidden"))) struct aa_header_data *aa_parse_header(uint8_t *bytes,
    uint16_t size);
__attribute__((visibility("hidden"))) void aa_header_retain(struct aa_header_data *data);
__attribute__((visibility("hidden"))) void aa_header_release(struct aa_header_data *data);

#endif
