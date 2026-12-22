/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_rfork.h"

#include <string.h>

#define HEADER_BYTES 16
#define MAP_FIXED_BYTES 28      /* the header copy, the handle, the file reference, the attributes and the two list offsets */
#define TYPE_ENTRY_BYTES 8
#define REFERENCE_BYTES 12

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint16_t be16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

int classic_rfork_open(struct classic_rfork *f, const uint8_t *bytes, size_t length)
{
	uint32_t map_offset, map_length;

	if (bytes == NULL || length < HEADER_BYTES)
		return 0;
	f->data_offset = be32(bytes);
	map_offset = be32(bytes + 4);
	f->data_length = be32(bytes + 8);
	map_length = be32(bytes + 12);
	if (map_length < MAP_FIXED_BYTES || map_offset > length || map_length > length - map_offset)
		return 0;
	if (f->data_offset > length || f->data_length > length - f->data_offset)
		return 0;
	f->bytes = bytes;
	f->length = length;
	f->map_offset = map_offset;
	f->map_length = map_length;
	return 1;
}

uint32_t classic_rfork_reference(const struct classic_rfork *f, uint32_t type, int16_t id)
{
	const uint8_t *map = f->bytes + f->map_offset;
	uint32_t types = be16(map + 24), count, i, j;

	if (types > f->map_length - 2)
		return 0;
	count = (uint32_t)be16(map + types) + 1u;
	if (count > (f->map_length - types - 2) / TYPE_ENTRY_BYTES)
		return 0;
	for (i = 0; i < count; i++) {
		const uint8_t *entry = map + types + 2 + i * TYPE_ENTRY_BYTES;
		uint32_t resources = (uint32_t)be16(entry + 4) + 1u, list = types + be16(entry + 6);

		if (be32(entry) != type)
			continue;
		if (list > f->map_length || resources > (f->map_length - list) / REFERENCE_BYTES)
			return 0;
		for (j = 0; j < resources; j++)
			if ((int16_t)be16(map + list + j * REFERENCE_BYTES) == id)
				return list + j * REFERENCE_BYTES;
		return 0;
	}
	return 0;
}

size_t classic_rfork_read(const struct classic_rfork *f, uint32_t position, void *out, size_t count)
{
	size_t n;

	if (position >= f->length)
		return 0;
	n = f->length - position;
	if (n > count)
		n = count;
	memcpy(out, f->bytes + position, n);
	return n;
}
