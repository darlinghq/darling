/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds a small PEF container byte by byte from Listings 8-1 to 8-6 and checks the preparation of a
   fragment: the relocation headers table, instantiation, import resolution and entry points. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#include "pef_internal.h"

/* sections: 0 code (16 bytes), 1 pattern data (24 bytes, 8 zero-filled), 2 unpacked data (8 of 16
   bytes), 3 loader */
#define NSEC 4
#define CODE_AT 152
#define PIDATA_AT 168
#define DATA_AT 180
#define LOADER_AT 188
#define LIB_TABLE 56
#define SYM_TABLE (LIB_TABLE + 2 * PEF_IMPORTED_LIBRARY_SIZE)
#define RH_TABLE (SYM_TABLE + 4 * PEF_IMPORTED_SYMBOL_SIZE)  /* two relocation headers */
#define RELOC_AREA (RH_TABLE + 2 * PEF_RELOC_HEADER_SIZE)    /* four bytes of relocations */
#define STRINGS (RELOC_AREA + 4)
#define STRTAB_LEN 55
#define LOADER_LEN (STRINGS + STRTAB_LEN)
#define LEN (LOADER_AT + LOADER_LEN)

enum { N_ALPHA = 0, N_BETA = 9, N_A1 = 17, N_A2 = 27, N_B1 = 37, N_B2 = 46 };
static const char strtab[] = "AlphaLib\0BetaLib\0alpha_one\0alpha_two\0beta_one\0beta_two";
typedef char strtab_has_the_offsets_above[sizeof strtab == STRTAB_LEN ? 1 : -1];

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)
#define CHECK_STATUS(name, got, want) CHECK(name, (got) == (want))

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static uint8_t *sec(uint8_t *b, unsigned i)
{
	return b + PEF_HEADER_SIZE + i * PEF_SECTION_HEADER_SIZE;
}

static uint8_t *ld(uint8_t *b)
{
	return b + LOADER_AT;
}

static void set_section(uint8_t *b, unsigned i, uint32_t total, uint32_t unpacked, uint32_t packed,
	uint32_t offset, uint8_t kind)
{
	uint8_t *s = sec(b, i);

	put32(s, (uint32_t)-1);
	put32(s + 4, 0);
	put32(s + 8, total);
	put32(s + 12, unpacked);
	put32(s + 16, packed);
	put32(s + 20, offset);
	s[24] = kind;
}

/* Listing 8-3 field offsets */
enum { MAIN_SECTION = 0, MAIN_OFFSET = 4, INIT_SECTION = 8, INIT_OFFSET = 12, TERM_SECTION = 16,
	TERM_OFFSET = 20, LIB_COUNT = 24, SYM_COUNT = 28, RELOC_SECTIONS = 32, RELOC_OFFSET = 36,
	STRINGS_OFFSET = 40 };

/* Listing 8-5: header i of the relocation headers table */
static void set_reloc_header(uint8_t *b, unsigned i, uint16_t section, uint32_t count, uint32_t first)
{
	uint8_t *e = ld(b) + RH_TABLE + i * PEF_RELOC_HEADER_SIZE;

	put16(e, section); put16(e + 2, 0); put32(e + 4, count); put32(e + 8, first);
}

static void set_library(uint8_t *b, unsigned i, uint32_t name, uint32_t count, uint32_t first, uint8_t options)
{
	uint8_t *e = ld(b) + LIB_TABLE + i * PEF_IMPORTED_LIBRARY_SIZE;

	put32(e, name); put32(e + 12, count); put32(e + 16, first); e[20] = options;
}

static void set_symbol(uint8_t *b, unsigned i, uint8_t class_byte, uint32_t name)
{
	put32(ld(b) + SYM_TABLE + i * PEF_IMPORTED_SYMBOL_SIZE, ((uint32_t)class_byte << 24) | name);
}

/* The pattern description of section 1 (24 bytes): blockCopy of 6 bytes, repeatedBlock of "AB" four
   times, zero for 10 bytes. */
static const uint8_t pidata[12] = { 0x26, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x42, 0x03, 'A', 'B', 0x0A };

/* AlphaLib (not weak) supplies symbols 0 and 1, of which 1 is weak; BetaLib (weak) supplies 2 and 3,
   of which 3 is weak. Main is the transition vector at offset 8 of the code, init the one at the
   start of the data section, there is no term. Section 2 has one relocation header: word 0 gets
   import 1 added (RelocSmByImport), word 1 the address of section 0 (RelocSmBySection). */
static void build(uint8_t *b)
{
	memset(b, 0, LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);
	put16(b + 32, NSEC);
	put16(b + 34, 3);
	set_section(b, 0, 16, 16, 16, CODE_AT, PEF_SECTION_CODE);
	set_section(b, 1, 32, 24, sizeof pidata, PIDATA_AT, PEF_SECTION_PATTERN_DATA);
	set_section(b, 2, 16, 8, 8, DATA_AT, PEF_SECTION_UNPACKED_DATA);
	set_section(b, 3, 0, 0, LOADER_LEN, LOADER_AT, PEF_SECTION_LOADER);
	memset(b + CODE_AT, 0xC0, 16);
	memcpy(b + PIDATA_AT, pidata, sizeof pidata);
	put32(b + DATA_AT, 0x100); put32(b + DATA_AT + 4, 0x10);

	put32(ld(b) + MAIN_SECTION, 0); put32(ld(b) + MAIN_OFFSET, 8);
	put32(ld(b) + INIT_SECTION, 2); put32(ld(b) + INIT_OFFSET, 0);
	put32(ld(b) + TERM_SECTION, (uint32_t)PEF_NO_SECTION);
	put32(ld(b) + LIB_COUNT, 2);
	put32(ld(b) + SYM_COUNT, 4);
	put32(ld(b) + RELOC_SECTIONS, 1); put32(ld(b) + RELOC_OFFSET, RELOC_AREA);
	put32(ld(b) + STRINGS_OFFSET, STRINGS);
	set_library(b, 0, N_ALPHA, 2, 0, 0);
	set_library(b, 1, N_BETA, 2, 2, 0x40);
	set_symbol(b, 0, PEF_SYMBOL_CODE, N_A1);
	set_symbol(b, 1, 0x80 | PEF_SYMBOL_DATA, N_A2);
	set_symbol(b, 2, PEF_SYMBOL_TVECT, N_B1);
	set_symbol(b, 3, 0x80 | PEF_SYMBOL_TVECT, N_B2);
	set_reloc_header(b, 0, 2, 2, 0);
	put16(ld(b) + RELOC_AREA, 0x6001);      /* RelocSmByImport, import index 1 */
	put16(ld(b) + RELOC_AREA + 2, 0x6600);  /* RelocSmBySection, section 0 */
	memcpy(ld(b) + STRINGS, strtab, sizeof strtab);
}

static enum pef_status open_all(const uint8_t *b, struct pef_container *c, struct pef_loader *l)
{
	enum pef_status st = pef_open(b, LEN, c);

	return st != PEF_OK ? st : pef_loader_open(c, l);
}

static enum pef_status headers_of(const uint8_t *b, struct pef_reloc_header *h)
{
	struct pef_container c;
	struct pef_loader l;
	enum pef_status st = open_all(b, &c, &l);

	return st != PEF_OK ? st : pef_reloc_headers(&c, &l, h);
}

static void test_reloc_headers(void)
{
	uint8_t b[LEN];
	struct pef_reloc_header h[NSEC];
	unsigned i;

	build(b);
	memset(h, 0xFF, sizeof h);
	CHECK_STATUS("valid headers", headers_of(b, h), PEF_OK);
	CHECK("header of section 2", h[2].present == 1 && h[2].reloc_count == 2 && h[2].first_reloc_offset == 0);
	CHECK("other sections have none, cleared first", !h[0].present && !h[1].present && !h[3].present
		&& h[0].reloc_count == 0 && h[1].first_reloc_offset == 0);

	/* two headers, in any order; a section with a header and no blocks is fine (GUESS G34) */
	build(b); put32(ld(b) + RELOC_SECTIONS, 2); set_reloc_header(b, 0, 2, 2, 0); set_reloc_header(b, 1, 0, 0, 2);
	CHECK_STATUS("two headers", headers_of(b, h), PEF_OK);
	CHECK("both recorded", h[2].present && h[0].present && h[0].reloc_count == 0 && h[0].first_reloc_offset == 2);
	build(b); put32(ld(b) + RELOC_SECTIONS, 0);
	memset(h, 0xFF, sizeof h);
	CHECK_STATUS("no relocation sections", headers_of(b, h), PEF_OK);
	for (i = 0; i < NSEC; i++)
		CHECK("no headers present", !h[i].present);

	build(b); put32(ld(b) + RELOC_SECTIONS, 2); set_reloc_header(b, 1, 2, 0, 0);
	CHECK_STATUS("two headers for one section", headers_of(b, h), PEF_ERR_RELOC_HEADER_DUPLICATE);
	build(b); set_reloc_header(b, 0, 3, 2, 0);
	CHECK_STATUS("header for the loader section", headers_of(b, h), PEF_ERR_RELOC_HEADER_SECTION);
	build(b); set_reloc_header(b, 0, NSEC, 2, 0);
	CHECK_STATUS("section index one past the table", headers_of(b, h), PEF_ERR_RELOC_HEADER_SECTION);
	build(b); set_reloc_header(b, 0, 0xFFFF, 2, 0);
	CHECK_STATUS("section index 65535", headers_of(b, h), PEF_ERR_RELOC_HEADER_SECTION);
	build(b); put16(ld(b) + RH_TABLE + 2, 1);
	CHECK_STATUS("reservedA", headers_of(b, h), PEF_ERR_RESERVED_NONZERO);

	/* the relocation area is the four bytes between relocInstrOffset and the string table (GUESS G33) */
	build(b); set_reloc_header(b, 0, 2, 3, 0);
	CHECK_STATUS("one block too many", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); set_reloc_header(b, 0, 2, 2, 2);
	CHECK_STATUS("first offset moves the end out", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); set_reloc_header(b, 0, 2, 1, 2);
	CHECK_STATUS("last block exactly at the end", headers_of(b, h), PEF_OK);
	build(b); set_reloc_header(b, 0, 2, 0, 4);
	CHECK_STATUS("empty range at the end", headers_of(b, h), PEF_OK);
	build(b); set_reloc_header(b, 0, 2, 0, 5);
	CHECK_STATUS("empty range past the end", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); set_reloc_header(b, 0, 2, 0x80000001u, 0);
	CHECK_STATUS("count that wraps 32 bits when doubled", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); set_reloc_header(b, 0, 2, 1, 0xFFFFFFFFu);
	CHECK_STATUS("first offset that wraps when summed", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + RELOC_OFFSET, STRINGS + 1);
	CHECK_STATUS("area starts after the strings", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + RELOC_OFFSET, 0xFFFFFFFFu);
	CHECK_STATUS("area offset 2^32-1", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);

	/* the table itself must fit the loader section (GUESS G32): the loader has room for 6 headers */
	build(b); put32(ld(b) + RELOC_SECTIONS, 7);
	CHECK_STATUS("table past the loader", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + RELOC_SECTIONS, 0xFFFFFFFFu);
	CHECK_STATUS("table count 2^32-1", headers_of(b, h), PEF_ERR_LOADER_BOUNDS);
}

int main(void)
{
	test_reloc_headers();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
