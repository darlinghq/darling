/* SPDX-License-Identifier: GPL-3.0-only */
/* The relocation instruction interpreter (Mac OS Runtime Architectures, ch. 8, "Relocation Instruction Set"). */
#include <pef/pef.h>

#include "pef_internal.h"

/* Listing 8-6, decoded from the high 7 bits of the first block */
#define OP7_SECT_D_WITH_SKIP_END 0x20  /* 00xxxxx: 0x00 to 0x1F */
#define OP7_VALUE_FIRST 0x20           /* 010 + 4-bit subopcode (Table 8-5) */
#define OP7_VALUE_LAST 0x25
#define OP7_INDEX_FIRST 0x30           /* 011 + 4-bit subopcode (Table 8-6) */
#define OP7_INDEX_LAST 0x33
#define OP7_THIRD_PARTY_FIRST 0x70     /* 111xxxx */
#define OP4_INCR_POSITION 0x8          /* 1000xxx */
#define OP4_SM_REPEAT 0x9              /* 1001xxx */
#define OP6_SET_POSITION 0x28          /* 101000x */
#define OP6_LG_BY_IMPORT 0x29          /* 101001x */
#define OP6_LG_REPEAT 0x2C             /* 101100x */
#define OP6_LG_SET_OR_BY_SECTION 0x2D  /* 101101x */

/* Table 8-5 */
enum { VALUE_SECT_C, VALUE_SECT_D, VALUE_TVECTOR12, VALUE_TVECTOR8, VALUE_VTABLE8, VALUE_IMPORT_RUN };
/* Table 8-6 */
enum { INDEX_IMPORT, INDEX_SET_SECT_C, INDEX_SET_SECT_D, INDEX_BY_SECTION };

struct reloc_state {
	uint8_t *sec;
	uint32_t len;
	uint32_t pos;  /* relocAddress, as an offset from the start of the section */
	uint32_t import_index;
	uint32_t sect_c;
	uint32_t sect_d;
	const struct pef_reloc_ctx *ctx;
};

static int fits(const struct reloc_state *st, uint32_t off, uint32_t n)
{
	return (uint64_t)off + n <= st->len;
}

static enum pef_status advance(struct reloc_state *st, uint32_t n)
{
	if (!fits(st, st->pos, n))
		return PEF_ERR_RELOC_BOUNDS;
	st->pos += n;
	return PEF_OK;
}

static void add_word(struct reloc_state *st, uint32_t off, uint32_t v)
{
	uint8_t *p = st->sec + off;
	uint32_t w = pef_be32(p) + v;

	p[0] = (uint8_t)(w >> 24); p[1] = (uint8_t)(w >> 16); p[2] = (uint8_t)(w >> 8); p[3] = (uint8_t)w;
}

/* Adds v to the word at relocAddress and moves past it. */
static enum pef_status add_next(struct reloc_state *st, uint32_t v)
{
	if (!fits(st, st->pos, 4))
		return PEF_ERR_RELOC_BOUNDS;
	add_word(st, st->pos, v);
	st->pos += 4;
	return PEF_OK;
}

static enum pef_status import_address(const struct reloc_state *st, uint32_t index, uint32_t *out)
{
	if (index >= st->ctx->import_count)
		return PEF_ERR_RELOC_BAD_IMPORT;
	*out = st->ctx->imports[index];
	return PEF_OK;
}

static const struct pef_reloc_section *section_at(const struct reloc_state *st, uint32_t index)
{
	if (index >= st->ctx->section_count || !st->ctx->sections[index].instantiated)
		return NULL;
	return &st->ctx->sections[index];
}

/* What sectionC, sectionD and RelocSmBySection use for a section: its address minus its defaultAddress
 * (Table 8-4 note, GUESS G21 and G22). */
static enum pef_status section_value(const struct reloc_state *st, uint32_t index, uint32_t *out)
{
	const struct pef_reloc_section *s = section_at(st, index);

	if (!s)
		return PEF_ERR_RELOC_BAD_SECTION;
	*out = s->address - s->default_address;
	return PEF_OK;
}

static enum pef_status by_section(struct reloc_state *st, uint32_t index)
{
	uint32_t v;
	enum pef_status s = section_value(st, index, &v);

	return s != PEF_OK ? s : add_next(st, v);
}

/* runLength items of item_size bytes; the first word gets v0 and, if words is 2, the second gets v1. */
static enum pef_status run_items(struct reloc_state *st, uint32_t run, uint32_t item_size, unsigned words,
	uint32_t v0, uint32_t v1)
{
	for (; run; run--) {
		if (!fits(st, st->pos, item_size))
			return PEF_ERR_RELOC_BOUNDS;
		add_word(st, st->pos, v0);
		if (words == 2)
			add_word(st, st->pos + 4, v1);
		st->pos += item_size;
	}
	return PEF_OK;
}

static enum pef_status import_run(struct reloc_state *st, uint32_t run)
{
	enum pef_status s;
	uint32_t addr;

	for (; run; run--) {
		s = import_address(st, st->import_index, &addr);
		if (s != PEF_OK)
			return s;
		s = add_next(st, addr);
		if (s != PEF_OK)
			return s;
		st->import_index++;
	}
	return PEF_OK;
}

static enum pef_status value_group(struct reloc_state *st, unsigned sub, uint32_t run)
{
	switch (sub) {
	case VALUE_SECT_C:
		return run_items(st, run, 4, 1, st->sect_c, 0);
	case VALUE_SECT_D:
		return run_items(st, run, 4, 1, st->sect_d, 0);
	case VALUE_TVECTOR12:
		return run_items(st, run, 12, 2, st->sect_c, st->sect_d);
	case VALUE_TVECTOR8:
		return run_items(st, run, 8, 2, st->sect_c, st->sect_d);
	case VALUE_VTABLE8:
		return run_items(st, run, 8, 1, st->sect_d, 0);
	default:
		return import_run(st, run);
	}
}

static enum pef_status by_import(struct reloc_state *st, uint32_t index)
{
	enum pef_status s;
	uint32_t addr;

	s = import_address(st, index, &addr);
	if (s != PEF_OK)
		return s;
	s = add_next(st, addr);
	if (s == PEF_OK)
		st->import_index = index + 1;
	return s;
}

static enum pef_status index_group(struct reloc_state *st, unsigned sub, uint32_t index)
{
	switch (sub) {
	case INDEX_IMPORT:
		return by_import(st, index);
	case INDEX_SET_SECT_C:
		return section_value(st, index, &st->sect_c);
	case INDEX_SET_SECT_D:
		return section_value(st, index, &st->sect_d);
	default:
		return by_section(st, index);
	}
}

/* Table 8-7: subopcodes 0 to 2 are the index-group instructions of the same name, with a 22-bit index. */
static const unsigned lg_sub_to_index[] = { INDEX_BY_SECTION, INDEX_SET_SECT_C, INDEX_SET_SECT_D };

/* Runs the instruction at block i, which is not a repeat; *used is its length in blocks. */
static enum pef_status step(struct reloc_state *st, const uint8_t *relocs, uint32_t n, uint32_t i, uint32_t *used)
{
	uint16_t w = pef_be16(relocs + 2 * (size_t)i);
	unsigned op7 = (unsigned)(w >> 9);
	unsigned op6 = (unsigned)(w >> 10);
	uint32_t second, sub;

	*used = 1;
	if (op7 < OP7_SECT_D_WITH_SKIP_END) {
		/* Figure 8-12 */
		enum pef_status s = advance(st, (uint32_t)((w >> 6) & 0xFF) * 4);

		return s != PEF_OK ? s : run_items(st, w & 0x3F, 4, 1, st->sect_d, 0);
	}
	if (op7 >= OP7_VALUE_FIRST && op7 <= OP7_VALUE_LAST)
		/* Figure 8-13: runLength - 1 in the low 9 bits */
		return value_group(st, op7 - OP7_VALUE_FIRST, (uint32_t)(w & 0x1FF) + 1);
	if (op7 >= OP7_INDEX_FIRST && op7 <= OP7_INDEX_LAST)
		/* Figure 8-14 */
		return index_group(st, op7 - OP7_INDEX_FIRST, w & 0x1FF);
	if ((unsigned)(w >> 12) == OP4_INCR_POSITION)
		/* Figure 8-15: offset - 1 in the low 12 bits */
		return advance(st, (uint32_t)(w & 0xFFF) + 1);
	if (op6 == OP6_SET_POSITION || op6 == OP6_LG_BY_IMPORT || op6 == OP6_LG_SET_OR_BY_SECTION) {
		/* Figures 8-17, 8-18, 8-20: two blocks, the second holds the low 16 bits of the argument */
		if (i + 1 >= n)
			return PEF_ERR_RELOC_TRUNCATED;
		*used = 2;
		second = pef_be16(relocs + 2 * ((size_t)i + 1));
		if (op6 == OP6_SET_POSITION) {
			second |= (uint32_t)(w & 0x3FF) << 16;
			if (second > st->len)
				return PEF_ERR_RELOC_BOUNDS;
			st->pos = second;
			return PEF_OK;
		}
		if (op6 == OP6_LG_BY_IMPORT)
			return by_import(st, second | (uint32_t)(w & 0x3FF) << 16);
		sub = (uint32_t)((w >> 6) & 0xF);
		if (sub >= sizeof lg_sub_to_index / sizeof lg_sub_to_index[0])
			return PEF_ERR_RELOC_BAD_OPCODE;
		return index_group(st, lg_sub_to_index[sub], second | (uint32_t)(w & 0x3F) << 16);
	}
	return op7 >= OP7_THIRD_PARTY_FIRST ? PEF_ERR_RELOC_THIRD_PARTY : PEF_ERR_RELOC_BAD_OPCODE;
}

/* RelocSmRepeat and RelocLgRepeat (Figures 8-16, 8-19) at block i. The blocks before it have already
 * run once, so it runs them count more times (GUESS G27), each time moving relocAddress forward (G31). hist and rep_hist say which of the
 * preceding blocks (bit k is block i-1-k) start an instruction and end a repeat. */
static enum pef_status repeat(struct reloc_state *st, const uint8_t *relocs, uint32_t n, uint32_t i,
	uint32_t hist, uint32_t rep_hist, uint32_t *used)
{
	uint16_t w = pef_be16(relocs + 2 * (size_t)i);
	uint32_t blocks, count, j, len;

	if ((unsigned)(w >> 12) == OP4_SM_REPEAT) {
		blocks = (uint32_t)((w >> 8) & 0xF) + 1;
		count = (uint32_t)(w & 0xFF) + 1;
		*used = 1;
	} else {
		if (i + 1 >= n)
			return PEF_ERR_RELOC_TRUNCATED;
		blocks = (uint32_t)((w >> 6) & 0xF) + 1;
		count = ((uint32_t)(w & 0x3F) << 16) | pef_be16(relocs + 2 * ((size_t)i + 1));
		*used = 2;
	}
	if (!(hist & (1u << (blocks - 1))))
		return PEF_ERR_RELOC_REPEAT_RANGE;
	if (rep_hist & ((1u << blocks) - 1))
		return PEF_ERR_RELOC_REPEAT_NESTED;
	for (; count; count--) {
		uint32_t before = st->pos;

		for (j = i - blocks; j < i; j += len) {
			enum pef_status s = step(st, relocs, n, j, &len);

			if (s != PEF_OK)
				return s;
		}
		if (st->pos <= before)
			return PEF_ERR_RELOC_REPEAT_STALL;
	}
	return PEF_OK;
}

enum pef_status pef_relocate(uint8_t *section, uint32_t section_len, const uint8_t *relocs,
	uint32_t reloc_blocks, const struct pef_reloc_ctx *ctx)
{
	struct reloc_state st = { section, section_len, 0, 0, 0, 0, ctx };
	const struct pef_reloc_section *s;
	uint32_t i, used = 1, hist = 0, rep_hist = 0;

	/* Table 8-4: sectionC and sectionD start as sections 0 and 1 if present and instantiated, else 0 */
	if ((s = section_at(&st, 0)) != NULL)
		st.sect_c = s->address - s->default_address;
	if ((s = section_at(&st, 1)) != NULL)
		st.sect_d = s->address - s->default_address;

	for (i = 0; i < reloc_blocks; i += used) {
		uint16_t w = pef_be16(relocs + 2 * (size_t)i);
		int is_repeat = (unsigned)(w >> 12) == OP4_SM_REPEAT || (unsigned)(w >> 10) == OP6_LG_REPEAT;
		enum pef_status status = is_repeat ? repeat(&st, relocs, reloc_blocks, i, hist, rep_hist, &used)
			: step(&st, relocs, reloc_blocks, i, &used);

		if (status != PEF_OK)
			return status;
		hist = (hist << used) | (1u << (used - 1));
		rep_hist = (rep_hist << used) | (is_repeat ? 1u : 0);
	}
	return PEF_OK;
}
