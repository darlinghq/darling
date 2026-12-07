/* SPDX-License-Identifier: GPL-3.0-only */
#include <pef/pef.h>

#include <string.h>

#include "pef_internal.h"

#define MAX_HASH_POWER 30        /* "kExponentLimit ... must not exceed 30" */
#define MAX_EXPORTS (1u << 18)   /* the first-index field of a hash table entry has 18 bits */
#define CHAIN_COUNT_SHIFT 18     /* Figure 8-23: 14 bits of chain count above 18 bits of first index */
#define FIRST_INDEX_MASK 0x3FFFFu

uint32_t pef_hash_word(const char *name, uint16_t len)
{
	uint32_t acc = 0, seen = 0;

	while (seen < len && name[seen] != '\0') {
		/* The accumulator is a signed 32-bit value whose right shift copies the sign bit. */
		uint32_t high = (acc >> 16) | ((acc & 0x80000000u) ? 0xFFFF0000u : 0u);

		acc = ((acc << 1) - high) ^ (uint8_t)name[seen];
		seen++;
	}
	return (seen << 16) | ((acc ^ (acc >> 16)) & 0xFFFFu);
}

uint32_t pef_hash_index(uint32_t hash_word, uint32_t power)
{
	return (hash_word ^ (hash_word >> power)) & ((1u << power) - 1u);
}

struct tables {
	const uint8_t *hash;
	const uint8_t *keys;
	const uint8_t *symbols;
	uint32_t slots;
};

/* Sizes are compared against what is left of the loader section by division, so no product wraps. */
static enum pef_status locate(const struct pef_loader *l, struct tables *t)
{
	size_t room;

	if (l->export_hash_power > MAX_HASH_POWER || l->exported_symbol_count > MAX_EXPORTS
		|| l->export_hash_offset > l->len)
		return PEF_ERR_EXPORT_BOUNDS;
	room = l->len - l->export_hash_offset;
	t->slots = 1u << l->export_hash_power;
	if (t->slots > room / PEF_EXPORT_HASH_ENTRY_SIZE)
		return PEF_ERR_EXPORT_BOUNDS;
	t->hash = l->buf + l->export_hash_offset;
	room -= (size_t)t->slots * PEF_EXPORT_HASH_ENTRY_SIZE;
	if (l->exported_symbol_count > room / PEF_EXPORT_KEY_SIZE)
		return PEF_ERR_EXPORT_BOUNDS;
	t->keys = t->hash + (size_t)t->slots * PEF_EXPORT_HASH_ENTRY_SIZE;
	room -= (size_t)l->exported_symbol_count * PEF_EXPORT_KEY_SIZE;
	if (l->exported_symbol_count > room / PEF_EXPORTED_SYMBOL_SIZE)
		return PEF_ERR_EXPORT_BOUNDS;
	t->symbols = t->keys + (size_t)l->exported_symbol_count * PEF_EXPORT_KEY_SIZE;
	return PEF_OK;
}

static enum pef_status chain_of(const struct pef_loader *l, const struct tables *t, uint32_t slot,
	uint32_t *first, uint32_t *count)
{
	uint32_t entry = pef_be32(t->hash + (size_t)slot * PEF_EXPORT_HASH_ENTRY_SIZE);

	*first = entry & FIRST_INDEX_MASK;
	*count = entry >> CHAIN_COUNT_SHIFT;
	if (*first > l->exported_symbol_count || *count > l->exported_symbol_count - *first)
		return PEF_ERR_EXPORT_CHAIN;
	return PEF_OK;
}

static enum pef_status decode(const struct pef_loader *l, const struct tables *t, uint32_t index,
	struct pef_export *out)
{
	const uint8_t *e = t->symbols + (size_t)index * PEF_EXPORTED_SYMBOL_SIZE;
	uint32_t class_and_name = pef_be32(e);
	uint32_t name_off = class_and_name & 0xFFFFFFu;
	uint32_t name_len = pef_be32(t->keys + (size_t)index * PEF_EXPORT_KEY_SIZE) >> 16;
	uint32_t raw_section = pef_be16(e + 8);
	size_t room = l->strings_end - l->strings_offset;
	struct pef_export x;

	/* The name has no NUL: its length is in the upper half of its key. */
	if (name_off > room || name_len > room - name_off)
		return PEF_ERR_LOADER_STRING;
	x.name = (const char *)(l->buf + l->strings_offset + name_off);
	x.name_len = name_len;
	x.symbol_class = (uint8_t)((class_and_name >> 24) & 0x0F);
	x.value = pef_be32(e + 4);
	x.section = raw_section >= 0x8000u ? (int32_t)raw_section - 0x10000 : (int32_t)raw_section;
	if (x.section >= 0) {
		x.kind = PEF_EXPORT_IN_SECTION;
	} else if (x.section == PEF_EXPORT_SECTION_ABSOLUTE) {
		x.kind = PEF_EXPORT_ABSOLUTE;
	} else if (x.section == PEF_EXPORT_SECTION_REEXPORT && x.value < l->symbol_count) {
		x.kind = PEF_EXPORT_REEXPORT;
	} else {
		return PEF_ERR_EXPORT_SECTION;
	}
	*out = x;
	return PEF_OK;
}

enum pef_status pef_exports_check(const struct pef_loader *l)
{
	struct tables t;
	struct pef_export e;
	enum pef_status st;
	uint32_t i, first, count;

	/* With no exports the tables have no entries and their offset is recommended to be 0 (it would
	   point into the loader header), so nothing is read. */
	if (l->exported_symbol_count == 0)
		return PEF_OK;
	st = locate(l, &t);
	if (st != PEF_OK)
		return st;
	for (i = 0; i < t.slots; i++) {
		st = chain_of(l, &t, i, &first, &count);
		if (st != PEF_OK)
			return st;
	}
	for (i = 0; i < l->exported_symbol_count; i++) {
		st = decode(l, &t, i, &e);
		if (st != PEF_OK)
			return st;
	}
	return PEF_OK;
}

enum pef_status pef_export_symbol(const struct pef_loader *l, uint32_t index, struct pef_export *out)
{
	struct tables t;
	enum pef_status st;

	if (index >= l->exported_symbol_count)
		return PEF_ERR_BAD_INDEX;
	st = locate(l, &t);
	if (st != PEF_OK)
		return st;
	return decode(l, &t, index, out);
}

enum pef_status pef_find_export(const struct pef_loader *l, const char *name, size_t name_len, struct pef_export *out)
{
	struct tables t;
	enum pef_status st;
	const char *nul;
	uint32_t word, first, count, i;

	if (l->exported_symbol_count == 0)
		return PEF_ERR_NOT_FOUND;
	st = locate(l, &t);
	if (st != PEF_OK)
		return st;
	nul = memchr(name, 0, name_len);
	if (nul != NULL)
		name_len = (size_t)(nul - name);
	/* the length field has 16 bits: a longer name must not be hashed as its truncation */
	if (name_len > 0xFFFF)
		return PEF_ERR_NOT_FOUND;
	word = pef_hash_word(name, (uint16_t)name_len);
	st = chain_of(l, &t, pef_hash_index(word, l->export_hash_power), &first, &count);
	if (st != PEF_OK)
		return st;
	for (i = first; i < first + count; i++) {
		struct pef_export e;

		if (pef_be32(t.keys + (size_t)i * PEF_EXPORT_KEY_SIZE) != word)
			continue;
		st = decode(l, &t, i, &e);
		if (st != PEF_OK)
			return st;
		/* equal keys mean equal lengths, so the text compare stays inside both names */
		if (memcmp(e.name, name, name_len) == 0) {
			*out = e;
			return PEF_OK;
		}
	}
	return PEF_ERR_NOT_FOUND;
}
