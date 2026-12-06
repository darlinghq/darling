/* SPDX-License-Identifier: GPL-3.0-only */
/* Encodes relocation instructions from Listing 8-6 and Figures 8-12 to 8-20 and checks pef_relocate. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

#define SEC_BYTES 2048
#define MAX_BLOCKS 16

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
static enum pef_status run_ctx(uint32_t len, const struct pef_reloc_ctx *c, unsigned n, const uint16_t *blocks)
{
	uint8_t bytes[2 * MAX_BLOCKS];
	unsigned i;

	for (i = 0; i < n; i++) {
		bytes[2 * i] = (uint8_t)(blocks[i] >> 8);
		bytes[2 * i + 1] = (uint8_t)blocks[i];
	}
	return pef_relocate(sec, len, bytes, n, c);
}

#define RUN(len, ...) run_ctx((len), &ctx, (unsigned)(sizeof((uint16_t[]){ __VA_ARGS__ }) / 2), (uint16_t[]){ __VA_ARGS__ })

/* Listing 8-6 opcodes shifted into place: the high 7 bits of the first block */
#define OP7(op) ((uint16_t)((op) << 9))
#define SKIP_WITH(skip, count) ((uint16_t)(((skip) << 6) | (count)))
#define VALUE(sub, run) ((uint16_t)(OP7(0x20 + (sub)) | ((run) - 1)))
#define BY_INDEX(sub, index) ((uint16_t)(OP7(0x30 + (sub)) | (index)))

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

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_ERR_BAD_INDEX; i <= PEF_ERR_RELOC_BAD_IMPORT; i++)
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
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
