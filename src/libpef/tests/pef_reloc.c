/* SPDX-License-Identifier: GPL-3.0-only */
/* Encodes relocation instructions from Listing 8-6 and Figures 8-12 to 8-20 and checks pef_relocate. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

#define SEC_BYTES 8192
#define MAX_BLOCKS 24

#define SECT0 0x10000u
#define SECT1 0x20000u
#define SECT2 0x30000u
#define SECT2_DEFAULT 0x100u

static const struct pef_reloc_section sections[] = {
	{ SECT0, 0, 1 },
	{ SECT1, 0, 1 },
	{ SECT2, SECT2_DEFAULT, 1 },
	{ 0x40000u, 0, 0 },  /* present but not instantiated */
};
static const uint32_t imports[] = { 0xA000u, 0xB000u, 0xC000u, 0xD000u };
static const struct pef_reloc_ctx ctx = { sections, 4, imports, 4 };

static uint8_t sec[SEC_BYTES];

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static uint32_t get32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t word(unsigned k)
{
	return get32(sec + 4 * k);
}

/* word k of the section holds k + 1, so every untouched word is recognisable */
static void fill(void)
{
	unsigned k;

	memset(sec, 0, sizeof sec);
	for (k = 0; k < SEC_BYTES / 4; k++)
		put32(sec + 4 * k, k + 1);
}

/* Serialises the blocks big-endian, as they sit in a container, and runs them over sec. */
static enum pef_status run_on(uint8_t *buf, uint32_t len, const struct pef_reloc_ctx *c, unsigned n, const uint16_t *blocks)
{
	uint8_t bytes[2 * MAX_BLOCKS];
	unsigned i;

	for (i = 0; i < n; i++) {
		bytes[2 * i] = (uint8_t)(blocks[i] >> 8);
		bytes[2 * i + 1] = (uint8_t)blocks[i];
	}
	return pef_relocate(buf, len, bytes, n, c);
}

static enum pef_status run_ctx(uint32_t len, const struct pef_reloc_ctx *c, unsigned n, const uint16_t *blocks)
{
	return run_on(sec, len, c, n, blocks);
}

#define RUN_ON(buf, len, c, ...) run_on((buf), (len), (c), (unsigned)(sizeof((uint16_t[]){ __VA_ARGS__ }) / 2), (uint16_t[]){ __VA_ARGS__ })
#define RUN(len, ...) RUN_ON(sec, (len), &ctx, __VA_ARGS__)

/* Listing 8-6 opcodes shifted into place: the high 7 bits of the first block */
#define OP7(op) ((uint16_t)((op) << 9))
#define SKIP_WITH(skip, count) ((uint16_t)(((skip) << 6) | (count)))
#define VALUE(sub, run) ((uint16_t)(OP7(0x20 + (sub)) | ((run) - 1)))
#define BY_INDEX(sub, index) ((uint16_t)(OP7(0x30 + (sub)) | (index)))
#define INCR(offset) ((uint16_t)(0x8000 | ((offset) - 1)))
#define SM_REPEAT(blocks, count) ((uint16_t)(0x9000 | (((blocks) - 1) << 8) | ((count) - 1)))
/* two-block forms: the first block carries the high bits, 26 (or 22 for the section form) in all */
#define OP6(op, hi) ((uint16_t)(((op) << 10) | (hi)))
#define SET_POSITION(off) OP6(0x28, (off) >> 16), (uint16_t)(off)
#define LG_BY_IMPORT(index) OP6(0x29, (index) >> 16), (uint16_t)(index)
#define LG_REPEAT(blocks, count) OP6(0x2C, (((blocks) - 1) << 6) | ((count) >> 16)), (uint16_t)(count)
#define LG_SET_OR_BY(sub, index) OP6(0x2D, ((sub) << 6) | ((index) >> 16)), (uint16_t)(index)

enum { V_SECTC, V_SECTD, V_TVEC12, V_TVEC8, V_VTABLE8, V_IMPORT_RUN };
enum { I_IMPORT, I_SET_C, I_SET_D, I_BY_SECTION };

static int unchanged(unsigned from, unsigned to)
{
	unsigned k;

	for (k = from; k < to; k++)
		if (word(k) != k + 1)
			return 0;
	return 1;
}

static void test_sect_d_with_skip(void)
{
	fill();
	/* Figure 8-12: skip 2 words, then add sectionD to the next 3 */
	CHECK_STATUS("skip ok", RUN(64, SKIP_WITH(2, 3)), PEF_OK);
	CHECK("skipped words untouched", unchanged(0, 2));
	CHECK("three words get sectionD", word(2) == 3 + SECT1 && word(3) == 4 + SECT1 && word(4) == 5 + SECT1);
	CHECK("word after the run untouched", unchanged(5, 16));

	/* relocAddress ends just past the last modified word, so a second instruction continues there */
	fill();
	CHECK_STATUS("two skips ok", RUN(64, SKIP_WITH(1, 1), SKIP_WITH(0, 2)), PEF_OK);
	CHECK("first run", word(1) == 2 + SECT1);
	CHECK("second run continues", word(2) == 3 + SECT1 && word(3) == 4 + SECT1 && unchanged(4, 16));

	fill();
	CHECK_STATUS("skip only", RUN(64, SKIP_WITH(3, 0), SKIP_WITH(0, 1)), PEF_OK);
	CHECK("skip with zero count moves only", unchanged(0, 3) && word(3) == 4 + SECT1);

	/* field widths: 8-bit skipCount and 6-bit relocCount at their maxima, 255 + 63 words in */
	fill();
	CHECK_STATUS("maximal skip and count", run_ctx(2048, &ctx, 1, (uint16_t[]){ 0x3FFF }), PEF_OK);
	CHECK("maximal run lands on words 255..317", unchanged(0, 255) && word(255) == 256 + SECT1
		&& word(317) == 318 + SECT1 && unchanged(318, 512));
}

static void test_value_group(void)
{
	fill();
	CHECK_STATUS("sectionC run ok", RUN(64, VALUE(V_SECTC, 3)), PEF_OK);
	CHECK("sectionC added to 3 words", word(0) == 1 + SECT0 && word(1) == 2 + SECT0 && word(2) == 3 + SECT0
		&& unchanged(3, 16));

	fill();
	CHECK_STATUS("sectionD run ok", RUN(64, VALUE(V_SECTD, 1), VALUE(V_SECTD, 2)), PEF_OK);
	CHECK("sectionD run continues", word(0) == 1 + SECT1 && word(1) == 2 + SECT1 && word(2) == 3 + SECT1
		&& unchanged(3, 16));

	/* 9-bit runLength - 1: the largest run is 512 words */
	fill();
	CHECK_STATUS("512 words", run_ctx(2048, &ctx, 1, (uint16_t[]){ OP7(0x20) | 0x1FF }), PEF_OK);
	CHECK("run of 512 covers the section", word(0) == 1 + SECT0 && word(511) == 512 + SECT0);

	fill();
	CHECK_STATUS("tvector12 ok", RUN(64, VALUE(V_TVEC12, 2)), PEF_OK);
	CHECK("tvector12 first word gets C, second D, third nothing",
		word(0) == 1 + SECT0 && word(1) == 2 + SECT1 && word(2) == 3
		&& word(3) == 4 + SECT0 && word(4) == 5 + SECT1 && word(5) == 6 && unchanged(6, 16));

	fill();
	CHECK_STATUS("tvector8 ok", RUN(64, VALUE(V_TVEC8, 2)), PEF_OK);
	CHECK("tvector8 first word gets C, second D", word(0) == 1 + SECT0 && word(1) == 2 + SECT1
		&& word(2) == 3 + SECT0 && word(3) == 4 + SECT1 && unchanged(4, 16));

	fill();
	CHECK_STATUS("vtable8 ok", RUN(64, VALUE(V_VTABLE8, 2)), PEF_OK);
	CHECK("vtable8 adds D to the first word, nothing to the second", word(0) == 1 + SECT1 && word(1) == 2
		&& word(2) == 3 + SECT1 && word(3) == 4 && unchanged(4, 16));

	fill();
	CHECK_STATUS("import run ok", RUN(64, VALUE(V_IMPORT_RUN, 3)), PEF_OK);
	CHECK("import run takes imports 0, 1, 2 in order", word(0) == 1 + 0xA000 && word(1) == 2 + 0xB000
		&& word(2) == 3 + 0xC000 && unchanged(3, 16));

	fill();
	put32(sec, 0xFFFFFFFFu);
	CHECK_STATUS("wrap ok", RUN(64, VALUE(V_SECTC, 1)), PEF_OK); /* GUESS G23 */
	CHECK("uint32 addition wraps", word(0) == SECT0 - 1);
}

static void test_index_group(void)
{
	fill();
	CHECK_STATUS("smbyimport ok", RUN(64, BY_INDEX(I_IMPORT, 2)), PEF_OK);
	CHECK("smbyimport adds import 2 to the first word", word(0) == 1 + 0xC000 && unchanged(1, 16));

	/* importIndex becomes index + 1, so an import run carries on from there */
	fill();
	CHECK_STATUS("smbyimport then run ok", RUN(64, BY_INDEX(I_IMPORT, 1), VALUE(V_IMPORT_RUN, 2)), PEF_OK);
	CHECK("run continues with imports 2 and 3 after word 0 took import 1",
		word(0) == 1 + 0xB000 && word(1) == 2 + 0xC000 && word(2) == 3 + 0xD000 && unchanged(3, 16));

	fill();
	CHECK_STATUS("smbysection ok", RUN(64, BY_INDEX(I_BY_SECTION, 1)), PEF_OK);
	CHECK("smbysection adds section 1's address, then advances", word(0) == 1 + SECT1 && unchanged(1, 16));

	fill();
	CHECK_STATUS("setsectc ok", RUN(64, BY_INDEX(I_SET_C, 1), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("sectionC set to section 1", word(0) == 1 + SECT1);
	fill();
	CHECK_STATUS("setsectd ok", RUN(64, BY_INDEX(I_SET_D, 0), VALUE(V_SECTD, 1)), PEF_OK);
	CHECK("sectionD set to section 0", word(0) == 1 + SECT0);

	/* setting a variable does not touch the section or relocAddress; tvector8 then uses both */
	fill();
	CHECK_STATUS("set both then tvector8", RUN(64, BY_INDEX(I_SET_C, 1), BY_INDEX(I_SET_D, 0), VALUE(V_TVEC8, 1)), PEF_OK);
	CHECK("both variables changed", word(0) == 1 + SECT1 && word(1) == 2 + SECT0 && unchanged(2, 16));

	/* 9-bit index: the largest import index is reachable */
	{
		uint32_t big[512];
		struct pef_reloc_ctx c = { sections, 4, big, 512 };
		unsigned k;

		for (k = 0; k < 512; k++)
			big[k] = 0x100000u + k;
		fill();
		CHECK_STATUS("index 511 ok", run_ctx(64, &c, 1, (uint16_t[]){ BY_INDEX(I_IMPORT, 511) }), PEF_OK);
		CHECK("index 511 reads import 511", word(0) == 1 + 0x100000u + 511);
	}
}

/* GUESS G21 and G22 */
static void test_section_variables(void)
{
	struct pef_reloc_section s[] = { { SECT0, 0x40, 1 }, { SECT1, 0x80, 1 } };
	struct pef_reloc_ctx c = { s, 2, imports, 4 };

	/* G21: the initial sectionC and sectionD are section 0 and section 1 minus their defaultAddress */
	fill();
	CHECK_STATUS("initial ok", run_ctx(64, &c, 2, (uint16_t[]){ VALUE(V_SECTC, 1), VALUE(V_SECTD, 1) }), PEF_OK);
	CHECK("initial sectionC is section 0 minus its default", word(0) == 1 + SECT0 - 0x40);
	CHECK("initial sectionD is section 1 minus its default", word(1) == 2 + SECT1 - 0x80);

	/* the initial values are 0 when the section is absent or not instantiated */
	fill();
	CHECK_STATUS("no sections ok", run_ctx(64, &(struct pef_reloc_ctx){ s, 0, imports, 4 }, 2,
		(uint16_t[]){ VALUE(V_SECTC, 1), VALUE(V_SECTD, 1) }), PEF_OK);
	CHECK("no section 0 or 1: both start at 0", word(0) == 1 && word(1) == 2);
	{
		struct pef_reloc_section off[] = { { SECT0, 0, 0 }, { SECT1, 0, 1 } };
		struct pef_reloc_ctx co = { off, 2, imports, 4 };

		fill();
		CHECK_STATUS("section 0 not instantiated ok", run_ctx(64, &co, 2,
			(uint16_t[]){ VALUE(V_SECTC, 1), VALUE(V_SECTD, 1) }), PEF_OK);
		CHECK("not instantiated section 0: sectionC 0, sectionD from section 1", word(0) == 1 && word(1) == 2 + SECT1);
	}

	/* G22: SmSetSectC/D and SmBySection all use the address minus the defaultAddress */
	fill();
	CHECK_STATUS("set from section 2 ok", RUN(64, BY_INDEX(I_SET_C, 2), BY_INDEX(I_SET_D, 2), VALUE(V_TVEC8, 1),
		BY_INDEX(I_BY_SECTION, 2)), PEF_OK);
	CHECK("setsectc/d store address minus default", word(0) == 1 + SECT2 - SECT2_DEFAULT
		&& word(1) == 2 + SECT2 - SECT2_DEFAULT);
	CHECK("smbysection adds the address minus the default", word(2) == 3 + SECT2 - SECT2_DEFAULT);
}

/* GUESS G24 to G26 */
static void test_errors(void)
{
	fill();
	CHECK_STATUS("one no-op skip", RUN(64, 0), PEF_OK);
	CHECK_STATUS("zero blocks", pef_relocate(sec, 64, (const uint8_t *)"", 0, &ctx), PEF_OK);
	CHECK_STATUS("empty section", pef_relocate(sec, 0, (const uint8_t *)"", 0, &ctx), PEF_OK);

	/* undefined opcodes inside defined groups */
	CHECK_STATUS("value subopcode 6", RUN(64, OP7(0x26)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("value subopcode 15", RUN(64, OP7(0x2F)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("by-index subopcode 4", RUN(64, OP7(0x34)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("by-index subopcode 15", RUN(64, OP7(0x3F)), PEF_ERR_RELOC_BAD_OPCODE);
	/* reserved (110xxxx) and third-party (111xxxx) */
	CHECK_STATUS("reserved 1100000", RUN(64, OP7(0x60)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("reserved 1101111", RUN(64, OP7(0x6F)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("third-party 1110000", RUN(64, OP7(0x70)), PEF_ERR_RELOC_THIRD_PARTY);
	CHECK_STATUS("third-party 1111111", RUN(64, 0xFFFF), PEF_ERR_RELOC_THIRD_PARTY);

	/* positions past the section */
	fill();
	CHECK_STATUS("run exactly to the end", RUN(16, VALUE(V_SECTC, 4)), PEF_OK);
	CHECK_STATUS("run one word past the end", RUN(16, VALUE(V_SECTC, 5)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("skip past the end", RUN(16, SKIP_WITH(5, 0)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("skip to the end then one word", RUN(16, SKIP_WITH(4, 1)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("tvector12 second item does not fit", RUN(20, VALUE(V_TVEC12, 2)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("tvector12 item fits exactly", RUN(24, VALUE(V_TVEC12, 2)), PEF_OK);
	CHECK_STATUS("tvector8 item does not fit", RUN(12, VALUE(V_TVEC8, 2)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("vtable8 item does not fit", RUN(12, VALUE(V_VTABLE8, 2)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("import run past the end", RUN(8, VALUE(V_IMPORT_RUN, 3)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("by-import with no room", RUN(0, BY_INDEX(I_IMPORT, 0)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("by-section with no room", RUN(2, BY_INDEX(I_BY_SECTION, 0)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("a word that starts but does not end in the section", RUN(18, VALUE(V_SECTC, 5)), PEF_ERR_RELOC_BOUNDS);

	/* sections: out of range and present but not instantiated */
	CHECK_STATUS("setsectc past the table", RUN(64, BY_INDEX(I_SET_C, 4)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("setsectd past the table", RUN(64, BY_INDEX(I_SET_D, 511)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("setsectc not instantiated", RUN(64, BY_INDEX(I_SET_C, 3)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("setsectd not instantiated", RUN(64, BY_INDEX(I_SET_D, 3)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("bysection past the table", RUN(64, BY_INDEX(I_BY_SECTION, 4)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("bysection not instantiated", RUN(64, BY_INDEX(I_BY_SECTION, 3)), PEF_ERR_RELOC_BAD_SECTION);

	/* imports */
	CHECK_STATUS("smbyimport past the table", RUN(64, BY_INDEX(I_IMPORT, 4)), PEF_ERR_RELOC_BAD_IMPORT);
	CHECK_STATUS("import run past the table", RUN(64, VALUE(V_IMPORT_RUN, 5)), PEF_ERR_RELOC_BAD_IMPORT);
	CHECK_STATUS("import run after smbyimport 3", RUN(64, BY_INDEX(I_IMPORT, 3), VALUE(V_IMPORT_RUN, 1)),
		PEF_ERR_RELOC_BAD_IMPORT);
}

static void test_position(void)
{
	fill();
	/* Figure 8-15: offset - 1 is stored, so INCR(8) skips two words */
	CHECK_STATUS("incr ok", RUN(64, INCR(8), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("incr moves relocAddress by offset bytes", unchanged(0, 2) && word(2) == 3 + SECT0 && unchanged(3, 16));

	fill();
	CHECK_STATUS("incr 1 byte", RUN(64, INCR(1), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("incr 1 gives a word that starts at byte 1", get32(sec + 1) == 0x100 + SECT0);
	CHECK_STATUS("incr 4096", RUN(5000, INCR(4096), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("incr 4096 reaches word 1024", word(1024) == 1025 + SECT0 && word(1023) == 1024);

	/* G29 */
	CHECK_STATUS("incr to the end", RUN(16, INCR(16)), PEF_OK);
	CHECK_STATUS("incr past the end", RUN(16, INCR(17)), PEF_ERR_RELOC_BOUNDS);

	fill();
	CHECK_STATUS("setposition ok", RUN(64, SET_POSITION(12), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("setposition 12 hits word 3", unchanged(0, 3) && word(3) == 4 + SECT0 && unchanged(4, 16));
	fill();
	CHECK_STATUS("setposition backwards", RUN(64, INCR(16), SET_POSITION(4), VALUE(V_SECTD, 1)), PEF_OK);
	CHECK("setposition backwards hits word 1", unchanged(0, 1) && word(1) == 2 + SECT1 && unchanged(2, 16));
	CHECK_STATUS("setposition to the end", RUN(16, SET_POSITION(16)), PEF_OK);
	CHECK_STATUS("setposition past the end", RUN(16, SET_POSITION(17)), PEF_ERR_RELOC_BOUNDS);
	/* all 26 bits are used: offset 0x10004 differs from 4, and the end is exactly 0x10004 */
	CHECK_STATUS("setposition high bit, at the end", RUN(0x10004, SET_POSITION(0x10004), INCR(1)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("setposition high bit, one byte left", RUN(0x10005, SET_POSITION(0x10004), INCR(1)), PEF_OK);
	CHECK_STATUS("setposition bit 25", RUN(0x2000000, SET_POSITION(0x2000000), INCR(1)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("setposition 26 bits", RUN(0x3FFFFFF, SET_POSITION(0x3FFFFFF)), PEF_OK);
}

static void test_repeat(void)
{
	/* G27: the blocks before the repeat have run once; the repeat runs them count more times */
	fill();
	CHECK_STATUS("smrepeat ok", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 2)), PEF_OK);
	CHECK("smrepeat 1 block count 2: three words in all", word(0) == 1 + SECT0 && word(1) == 2 + SECT0
		&& word(2) == 3 + SECT0 && unchanged(3, 16));
	fill();
	CHECK_STATUS("smrepeat stored 0", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 1)), PEF_OK);
	CHECK("smrepeat stored 0 is one more run, not none", word(1) == 2 + SECT0 && unchanged(2, 16));
	fill();
	CHECK_STATUS("lgrepeat ok", RUN(64, VALUE(V_SECTC, 1), LG_REPEAT(1, 2)), PEF_OK);
	CHECK("lgrepeat count 2: three words in all", word(1) == 2 + SECT0 && word(2) == 3 + SECT0 && unchanged(3, 16));
	fill();
	CHECK_STATUS("lgrepeat 0", RUN(64, VALUE(V_SECTC, 1), LG_REPEAT(1, 0)), PEF_OK);
	CHECK("lgrepeat count 0 is no more runs", word(0) == 1 + SECT0 && unchanged(1, 16));

	fill();
	CHECK_STATUS("two-block repeat", RUN(64, VALUE(V_SECTC, 1), VALUE(V_SECTD, 1), SM_REPEAT(2, 2)), PEF_OK);
	CHECK("both preceding blocks repeat, in order", word(0) == 1 + SECT0 && word(1) == 2 + SECT1
		&& word(2) == 3 + SECT0 && word(3) == 4 + SECT1 && word(4) == 5 + SECT0 && word(5) == 6 + SECT1
		&& unchanged(6, 16));
	/* only the blocks named run again: the first block of three stays out */
	fill();
	CHECK_STATUS("blockCount less than what precedes", RUN(64, VALUE(V_SECTD, 1), VALUE(V_SECTC, 1), SM_REPEAT(1, 1)), PEF_OK);
	CHECK("blockCount 1 repeats only the last block", word(0) == 1 + SECT1 && word(1) == 2 + SECT0
		&& word(2) == 3 + SECT0 && unchanged(3, 16));

	/* a two-block instruction inside the range, run whole */
	fill();
	CHECK_STATUS("repeat over lgbyimport", RUN(64, LG_BY_IMPORT(3), SM_REPEAT(2, 2)), PEF_OK);
	CHECK("lgbyimport repeated whole", word(0) == 1 + 0xD000 && word(1) == 2 + 0xD000 && word(2) == 3 + 0xD000
		&& unchanged(3, 16));
	fill();
	CHECK_STATUS("lgrepeat over an smbyimport", RUN(64, BY_INDEX(I_IMPORT, 0), VALUE(V_SECTC, 1), LG_REPEAT(2, 1)), PEF_OK);
	CHECK("lgrepeat of two blocks", word(0) == 1 + 0xA000 && word(1) == 2 + SECT0 && word(2) == 3 + 0xA000
		&& word(3) == 4 + SECT0 && unchanged(4, 16));
	/* importIndex keeps running through the repeated run */
	fill();
	CHECK_STATUS("repeated import run", RUN(64, VALUE(V_IMPORT_RUN, 1), SM_REPEAT(1, 3)), PEF_OK);
	CHECK("importIndex advances through repeats", word(0) == 1 + 0xA000 && word(1) == 2 + 0xB000
		&& word(2) == 3 + 0xC000 && word(3) == 4 + 0xD000 && unchanged(4, 16));

	/* G28 */
	CHECK_STATUS("repeat first", RUN(64, SM_REPEAT(1, 1)), PEF_ERR_RELOC_REPEAT_RANGE);
	CHECK_STATUS("repeat reaches back past the start", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(2, 1)), PEF_ERR_RELOC_REPEAT_RANGE);
	CHECK_STATUS("lgrepeat reaches back past the start", RUN(64, VALUE(V_SECTC, 1), LG_REPEAT(2, 1)), PEF_ERR_RELOC_REPEAT_RANGE);
	CHECK_STATUS("range starts inside a two-block instruction", RUN(64, LG_BY_IMPORT(0), SM_REPEAT(1, 1)),
		PEF_ERR_RELOC_REPEAT_RANGE);
	CHECK_STATUS("range starts before a two-block instruction", RUN(64, VALUE(V_SECTC, 1), LG_BY_IMPORT(0), SM_REPEAT(3, 1)), PEF_OK);
	CHECK_STATUS("smrepeat inside smrepeat", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 1), SM_REPEAT(2, 1)),
		PEF_ERR_RELOC_REPEAT_NESTED);
	CHECK_STATUS("lgrepeat inside smrepeat", RUN(64, VALUE(V_SECTC, 1), LG_REPEAT(1, 1), SM_REPEAT(3, 1)),
		PEF_ERR_RELOC_REPEAT_NESTED);
	CHECK_STATUS("smrepeat inside lgrepeat", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 1), LG_REPEAT(2, 1)),
		PEF_ERR_RELOC_REPEAT_NESTED);
	CHECK_STATUS("repeat of a repeat", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 1), SM_REPEAT(1, 1)),
		PEF_ERR_RELOC_REPEAT_NESTED);
	CHECK_STATUS("a repeat after a repeat, not inside it", RUN(64, VALUE(V_SECTC, 1), SM_REPEAT(1, 1), VALUE(V_SECTD, 1),
		SM_REPEAT(1, 1)), PEF_OK);
	CHECK_STATUS("nested count 0 is still refused", RUN(64, VALUE(V_SECTC, 1), LG_REPEAT(1, 0), SM_REPEAT(3, 1)),
		PEF_ERR_RELOC_REPEAT_NESTED);
	CHECK_STATUS("repeat runs into the end", RUN(8, VALUE(V_SECTC, 1), SM_REPEAT(1, 2)), PEF_ERR_RELOC_BOUNDS);

	/* G31: every run must move relocAddress forward; this stream would otherwise run for minutes */
	{
		static uint8_t big[32768];
		uint16_t run = VALUE(V_SECTC, 512);

		CHECK_STATUS("repeat that resets the position", RUN_ON(big, sizeof big, &ctx, SET_POSITION(0), run, run, run, run, run,
			run, run, run, run, run, run, run, run, run, LG_REPEAT(16, 0x3FFFFF)), PEF_ERR_RELOC_REPEAT_STALL);
	}
	CHECK_STATUS("repeat that only sets a variable", RUN(64, BY_INDEX(I_SET_C, 1), SM_REPEAT(1, 2)),
		PEF_ERR_RELOC_REPEAT_STALL);
	CHECK_STATUS("repeat that goes back", RUN(64, SET_POSITION(0), INCR(4), SM_REPEAT(3, 1)),
		PEF_ERR_RELOC_REPEAT_STALL);
	CHECK_STATUS("repeat that moves forward after a position set before it", RUN(64, SET_POSITION(0), VALUE(V_SECTC, 1),
		SM_REPEAT(1, 3), SET_POSITION(32), INCR(4), SM_REPEAT(1, 3)), PEF_OK);

	/* the 22-bit count of LgRepeat: 0x10001 repeats of a one-byte step end exactly at 0x10002 */
	CHECK_STATUS("lgrepeat high count, exact end", RUN(0x10003, INCR(1), LG_REPEAT(1, 0x10001), INCR(1)), PEF_OK);
	CHECK_STATUS("lgrepeat high count, one short", RUN(0x10002, INCR(1), LG_REPEAT(1, 0x10001), INCR(1)), PEF_ERR_RELOC_BOUNDS);
	CHECK_STATUS("lgrepeat bit 21, exact end", RUN(0x200002, INCR(1), LG_REPEAT(1, 0x200000), INCR(1)), PEF_OK);
	CHECK_STATUS("lgrepeat bit 21, one short", RUN(0x200001, INCR(1), LG_REPEAT(1, 0x200000), INCR(1)), PEF_ERR_RELOC_BOUNDS);
	/* 32-bit position arithmetic: the word at 0xFFFFFFFC would end at 2^32 */
	CHECK_STATUS("position near 4 GB", RUN(0xFFFFFFFFu, INCR(4096), LG_REPEAT(1, 0xFFFFE), INCR(0xFFC),
		VALUE(V_SECTC, 1)), PEF_ERR_RELOC_BOUNDS);
}

static void test_large_forms(void)
{
	static uint32_t big[0x10002];
	struct pef_reloc_ctx c = { sections, 4, big, 0x10002 };
	unsigned k;

	fill();
	CHECK_STATUS("lgbyimport ok", RUN(64, LG_BY_IMPORT(2)), PEF_OK);
	CHECK("lgbyimport adds import 2", word(0) == 1 + 0xC000 && unchanged(1, 16));
	fill();
	CHECK_STATUS("lgbyimport then import run", RUN(64, LG_BY_IMPORT(1), VALUE(V_IMPORT_RUN, 2)), PEF_OK);
	CHECK("importIndex is index + 1 after lgbyimport", word(0) == 1 + 0xB000 && word(1) == 2 + 0xC000
		&& word(2) == 3 + 0xD000);
	for (k = 0; k < 0x10002; k++)
		big[k] = 0x200000u + k;
	fill();
	CHECK_STATUS("lgbyimport index above 16 bits", run_ctx(64, &c, 2, (uint16_t[]){ LG_BY_IMPORT(0x10001) }), PEF_OK);
	CHECK("lgbyimport 0x10001 reads import 0x10001", word(0) == 1 + 0x200000u + 0x10001);
	/* G30: the high bits are not dropped, so an index that is small in its low 16 bits is still an error */
	CHECK_STATUS("lgbyimport 26-bit index", RUN(64, LG_BY_IMPORT(0x2000001)), PEF_ERR_RELOC_BAD_IMPORT);
	CHECK_STATUS("lgbyimport past the table", RUN(64, LG_BY_IMPORT(4)), PEF_ERR_RELOC_BAD_IMPORT);

	/* Table 8-7: subopcode 0 is BySection, where the small form's BySection is 0011 */
	fill();
	CHECK_STATUS("lg bysection", RUN(64, LG_SET_OR_BY(0, 1)), PEF_OK);
	CHECK("subopcode 0 adds section 1's address", word(0) == 1 + SECT1 && unchanged(1, 16));
	fill();
	CHECK_STATUS("lg setsectc", RUN(64, LG_SET_OR_BY(1, 1), VALUE(V_SECTC, 1)), PEF_OK);
	CHECK("subopcode 1 sets sectionC", word(0) == 1 + SECT1);
	fill();
	CHECK_STATUS("lg setsectd", RUN(64, LG_SET_OR_BY(2, 0), VALUE(V_SECTD, 1)), PEF_OK);
	CHECK("subopcode 2 sets sectionD", word(0) == 1 + SECT0);
	fill();
	CHECK_STATUS("lg sections minus default", RUN(64, LG_SET_OR_BY(1, 2), LG_SET_OR_BY(2, 2), VALUE(V_TVEC8, 1),
		LG_SET_OR_BY(0, 2)), PEF_OK);
	CHECK("set forms and bysection subtract defaultAddress", word(0) == 1 + SECT2 - SECT2_DEFAULT
		&& word(1) == 2 + SECT2 - SECT2_DEFAULT && word(2) == 3 + SECT2 - SECT2_DEFAULT);
	CHECK_STATUS("subopcode 3 is not bysection", RUN(64, LG_SET_OR_BY(3, 1)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("subopcode 15", RUN(64, LG_SET_OR_BY(15, 1)), PEF_ERR_RELOC_BAD_OPCODE);
	fill();
	CHECK_STATUS("small subopcode 0", RUN(64, BY_INDEX(0, 1)), PEF_OK);
	CHECK("small form: subopcode 0 is the import, 0011 is the section", word(0) == 1 + 0xB000);
	CHECK_STATUS("lg bysection not instantiated", RUN(64, LG_SET_OR_BY(0, 3)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("lg setsectc past the table", RUN(64, LG_SET_OR_BY(1, 4)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("lg setsectd 22-bit index", RUN(64, LG_SET_OR_BY(2, 0x3FFFFF)), PEF_ERR_RELOC_BAD_SECTION);
	CHECK_STATUS("lg bysection high bits kept", RUN(64, LG_SET_OR_BY(0, 0x10001)), PEF_ERR_RELOC_BAD_SECTION);

	/* undefined 6-bit forms and reserved prefixes */
	CHECK_STATUS("101010x", RUN(64, OP6(0x2A, 0)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("101011x", RUN(64, OP6(0x2B, 0x3FF)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("101110x", RUN(64, OP6(0x2E, 0)), PEF_ERR_RELOC_BAD_OPCODE);
	CHECK_STATUS("101111x", RUN(64, OP6(0x2F, 0)), PEF_ERR_RELOC_BAD_OPCODE);

	/* G30: a two-block instruction needs both blocks */
	CHECK_STATUS("setposition cut off", pef_relocate(sec, 64, (const uint8_t *)"\xA0\x00", 1, &ctx), PEF_ERR_RELOC_TRUNCATED);
	CHECK_STATUS("lgbyimport cut off", pef_relocate(sec, 64, (const uint8_t *)"\xA4\x00", 1, &ctx), PEF_ERR_RELOC_TRUNCATED);
	CHECK_STATUS("lgrepeat cut off", RUN(64, VALUE(V_SECTC, 1), OP6(0x2C, 0)), PEF_ERR_RELOC_TRUNCATED);
	CHECK_STATUS("lgsetorbysection cut off", RUN(64, OP6(0x2D, 0)), PEF_ERR_RELOC_TRUNCATED);
	CHECK_STATUS("a two-block instruction at the end, whole", RUN(64, SET_POSITION(4)), PEF_OK);
}

/* "A Relocation Example", Figures 8-9 to 8-11: a fragment calls the imported routine moo. */
static void test_relocation_example(void)
{
	/* the called fragment: code is section 2, data section 3; moo's transition vector holds the offset of moo
	 * in the code section and the offset of its base register address in the data section */
	const struct pef_reloc_section called[] = { { 0x1000, 0, 1 }, { 0x2000, 0, 1 }, { 0x00400000u, 0, 1 }, { 0x00600000u, 0, 1 } };
	const struct pef_reloc_ctx called_ctx = { called, 4, 0, 0 };
	uint8_t data[24];
	/* the calling fragment: moo is import 2, whose address is its transition vector */
	const uint32_t moo_imports[] = { 0x1111, 0x2222, 0x00600008u };
	const struct pef_reloc_ctx caller_ctx = { called, 4, moo_imports, 3 };
	uint8_t calling[16];

	memset(calling, 0, sizeof calling);
	/* 1. relocAddress to the data pointer for moo (offset 4); 2 and 3. importIndex selects moo's entry and
	 * the instruction adds its address */
	CHECK_STATUS("calling fragment", RUN_ON(calling, sizeof calling, &caller_ctx,
		SET_POSITION(4), BY_INDEX(I_IMPORT, 2)), PEF_OK);
	CHECK("the pointer now holds the transition vector's address", get32(calling + 4) == 0x00600008u
		&& get32(calling) == 0 && get32(calling + 8) == 0 && get32(calling + 12) == 0);

	memset(data, 0, sizeof data);
	put32(data + 8, 0x120);   /* offset of moo in the code section */
	put32(data + 12, 0x7FF0); /* offset of the base register address in the data section */
	/* 1. relocAddress to the transition vector, 2 and 3. sectionC and sectionD to the two sections,
	 * 4. add sectionC, step, add sectionD, step: RelocTVector8 with one item */
	CHECK_STATUS("called fragment", RUN_ON(data, sizeof data, &called_ctx,
		SET_POSITION(8), BY_INDEX(I_SET_C, 2), BY_INDEX(I_SET_D, 3), VALUE(V_TVEC8, 1)), PEF_OK);
	CHECK("the vector holds moo's address and its data world", get32(data + 8) == 0x00400120u
		&& get32(data + 12) == 0x00607FF0u && get32(data) == 0 && get32(data + 4) == 0);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_ERR_BAD_INDEX; i <= PEF_ERR_RELOC_REPEAT_STALL; i++)
		for (j = PEF_OK; j < i; j++)
			CHECK("status strings distinct", strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
}

int main(void)
{
	test_sect_d_with_skip();
	test_value_group();
	test_index_group();
	test_section_variables();
	test_errors();
	test_position();
	test_repeat();
	test_large_forms();
	test_relocation_example();
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
