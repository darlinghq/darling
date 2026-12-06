/* SPDX-License-Identifier: GPL-3.0-only */
#include <pef/pef.h>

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

enum pef_status pef_exports_check(const struct pef_loader *l)
{
	struct tables t;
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
	return PEF_OK;
}
