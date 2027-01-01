// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_file_type.h"

static uint32_t big(const uint8_t *bytes, unsigned size)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < size; ++i)
		value = value << 8 | bytes[i];
	return value;
}

static int hex(uint8_t c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	c |= 0x20;
	return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static size_t length_of(const char *name)
{
	size_t length = 0;
	while (name[length])
		++length;
	return length;
}

size_t iigs_file_type_suffix(const char *name, struct iigs_file_type *type)
{
	size_t length = length_of(name);
	if (length <= 7 || name[length - 7] != ',')
		return 0;
	uint32_t value = 0;
	for (size_t i = length - 6; i < length; ++i) {
		int digit = hex((uint8_t)name[i]);
		if (digit < 0)
			return 0;
		value = value << 4 | (unsigned)digit;
	}
	if (type) {
		type->type = (uint16_t)(value >> 16);
		type->aux = value & 0xffffu;
	}
	return length - 7;
}

#define CODE(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

/* GS/OS Reference, chapter 15, table 15-2 */
bool iigs_file_type_from_finder(const uint8_t *finder, struct iigs_file_type *type)
{
	uint32_t code = big(finder, 4), creator = big(finder + 4, 4);
	*type = (struct iigs_file_type){0, 0};
	if (!code && !creator)
		return false;
	if (code == CODE('T', 'E', 'X', 'T'))
		type->type = IIGS_TYPE_TXT;
	else if (code == CODE('B', 'I', 'N', 'A') || creator != CODE('p', 'd', 'o', 's'))
		return true;
	else if (code == CODE('P', 'S', 'Y', 'S'))
		type->type = IIGS_TYPE_SYS;
	else if (code == CODE('P', 'S', '1', '6'))
		type->type = IIGS_TYPE_S16;
	else if (finder[2] == ' ' && finder[3] == ' ' && hex(finder[0]) >= 0 && hex(finder[1]) >= 0)
		type->type = (uint16_t)(hex(finder[0]) << 4 | hex(finder[1]));
	else if (finder[0] == 'p') {
		type->type = finder[1];
		type->aux = big(finder + 2, 2);
	}
	return true;
}

/* Table 15-1 for the types that table 15-2 leads back to, and the general form, which keeps the auxiliary type, for the others */
bool iigs_file_type_to_finder(const struct iigs_file_type *type, uint8_t finder[IIGS_FINDER_TYPE_SIZE])
{
	if (type->type > 0xff || type->aux > 0xffff)
		return false;
	uint32_t code = CODE('p', type->type, type->aux >> 8, type->aux & 0xff);
	if (!type->aux) {
		switch (type->type) {
		case 0: code = CODE('B', 'I', 'N', 'A'); break;
		case IIGS_TYPE_TXT: code = CODE('T', 'E', 'X', 'T'); break;
		case IIGS_TYPE_S16: code = CODE('P', 'S', '1', '6'); break;
		case IIGS_TYPE_SYS: code = CODE('P', 'S', 'Y', 'S'); break;
		default: break;
		}
	}
	for (unsigned i = 0; i < 4; ++i) {
		finder[i] = (uint8_t)(code >> (24 - 8 * i));
		finder[4 + i] = (uint8_t)"pdos"[i];
	}
	return true;
}

enum iigs_type_source iigs_file_type(const char *name, const uint8_t *prodos, const uint8_t *finder, struct iigs_file_type *type)
{
	if (prodos) {
		type->type = (uint16_t)big(prodos + 2, 2);
		type->aux = big(prodos + 4, 4);
		return IIGS_TYPE_PRODOS;
	}
	if (iigs_file_type_suffix(name, type))
		return IIGS_TYPE_NAME;
	if (finder && iigs_file_type_from_finder(finder, type))
		return IIGS_TYPE_FINDER;
	/* GUESS: a file of the host that says nothing of its type is text if it is called so. */
	size_t length = length_of(name);
	*type = (struct iigs_file_type){0, 0};
	if (length > 4 && name[length - 4] == '.' && (name[length - 3] | 0x20) == 't' && (name[length - 2] | 0x20) == 'x' &&
		(name[length - 1] | 0x20) == 't') {
		type->type = IIGS_TYPE_TXT;
		return IIGS_TYPE_GUESS;
	}
	return IIGS_TYPE_UNKNOWN;
}
