/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds a PEF container with a loader section byte by byte from Listings 8-1 to 8-4 and checks
   pef_loader_open. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#define LOADER_AT 160   /* container offset of the loader section */
#define LOADER_LEN 228
#define LEN (LOADER_AT + LOADER_LEN)
#define LIB_TABLE 56    /* the library table follows the 56-byte header, the symbol table follows it */
#define SYM_TABLE (LIB_TABLE + 3 * PEF_IMPORTED_LIBRARY_SIZE)
#define STRINGS (SYM_TABLE + 5 * PEF_IMPORTED_SYMBOL_SIZE)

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
	put32(s + 4, 0x1000 * (i + 1));
	put32(s + 8, total);
	put32(s + 12, unpacked);
	put32(s + 16, packed);
	put32(s + 20, offset);
	s[24] = kind;
}

/* Listing 8-3 field offsets */
enum { MAIN_SECTION = 0, MAIN_OFFSET = 4, INIT_SECTION = 8, INIT_OFFSET = 12, TERM_SECTION = 16,
	TERM_OFFSET = 20, LIB_COUNT = 24, SYM_COUNT = 28, RELOC_SECTIONS = 32, RELOC_OFFSET = 36,
	STRINGS_OFFSET = 40, EXPORT_HASH = 44, EXPORT_POWER = 48, EXPORT_COUNT = 52 };

/* code (16 bytes), unpacked data (64 bytes, 8 initialized), loader. The loader holds three libraries
   and five symbols; the library and symbol tables are filled in by the import tests. */
static void build(uint8_t *b)
{
	memset(b, 0, LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);
	put16(b + 32, 3);
	put16(b + 34, 2);
	set_section(b, 0, 16, 16, 16, 128, PEF_SECTION_CODE);
	set_section(b, 1, 64, 8, 8, 144, PEF_SECTION_UNPACKED_DATA);
	set_section(b, 2, 0, 0, LOADER_LEN, LOADER_AT, PEF_SECTION_LOADER);

	put32(ld(b) + MAIN_SECTION, 0); put32(ld(b) + MAIN_OFFSET, 8);
	put32(ld(b) + INIT_SECTION, (uint32_t)PEF_NO_SECTION); put32(ld(b) + INIT_OFFSET, 0);
	put32(ld(b) + TERM_SECTION, 1); put32(ld(b) + TERM_OFFSET, 0x20);
	put32(ld(b) + LIB_COUNT, 3);
	put32(ld(b) + SYM_COUNT, 5);
	put32(ld(b) + RELOC_SECTIONS, 1); put32(ld(b) + RELOC_OFFSET, 0x30);
	put32(ld(b) + STRINGS_OFFSET, STRINGS);
	put32(ld(b) + EXPORT_HASH, STRINGS + 64); put32(ld(b) + EXPORT_POWER, 2); put32(ld(b) + EXPORT_COUNT, 7);
}

static void set_loader_len(uint8_t *b, uint32_t n)
{
	put32(sec(b, 2) + 16, n);
}

static enum pef_status open_loader(const uint8_t *b, size_t len, struct pef_loader *l)
{
	struct pef_container c;
	enum pef_status st = pef_open(b, len, &c);

	if (st != PEF_OK)
		return st;
	return pef_loader_open(&c, l);
}

static enum pef_status status_of(const uint8_t *b)
{
	struct pef_loader l;
	return open_loader(b, LEN, &l);
}

static void test_header(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	build(b);
	CHECK_STATUS("valid open", open_loader(b, LEN, &l), PEF_OK);
	CHECK("loader bytes", l.buf == b + LOADER_AT && l.len == LOADER_LEN);
	CHECK("main", l.main_section == 0 && l.main_offset == 8);
	CHECK("init none", l.init_section == PEF_NO_SECTION && l.init_offset == 0);
	CHECK("term", l.term_section == 1 && l.term_offset == 0x20);
	CHECK("counts", l.library_count == 3 && l.symbol_count == 5);
	CHECK("reloc recorded", l.reloc_section_count == 1 && l.reloc_instr_offset == 0x30);
	CHECK("strings recorded", l.strings_offset == STRINGS);
	CHECK("string table ends at the export hash", l.strings_end == STRINGS + 64);
	CHECK("exports recorded", l.export_hash_offset == STRINGS + 64 && l.export_hash_power == 2
		&& l.exported_symbol_count == 7);

	/* GUESS G14: the offset of an absent main, init or term is not looked at. */
	build(b); put32(ld(b) + MAIN_SECTION, (uint32_t)PEF_NO_SECTION); put32(ld(b) + MAIN_OFFSET, 0xFFFFFFFF);
	CHECK("none ignores offset", open_loader(b, LEN, &l) == PEF_OK && l.main_offset == 0xFFFFFFFF);
	/* The relocation fields and the export power and count are only recorded. */
	build(b); put32(ld(b) + RELOC_OFFSET, 0xFFFFFFFF); put32(ld(b) + EXPORT_COUNT, 0xFFFFFFFF);
	put32(ld(b) + EXPORT_POWER, 99); put32(ld(b) + RELOC_SECTIONS, 0xFFFFFFFF);
	CHECK("reloc and export fields are not validated", open_loader(b, LEN, &l) == PEF_OK
		&& l.export_hash_power == 99 && l.reloc_section_count == 0xFFFFFFFF && l.exported_symbol_count == 0xFFFFFFFF);
}

static void test_locate(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	build(b); sec(b, 2)[24] = PEF_SECTION_DEBUG;
	CHECK_STATUS("no loader section", status_of(b), PEF_ERR_NO_LOADER);
	build(b); set_loader_len(b, PEF_LOADER_HEADER_SIZE - 1);
	CHECK_STATUS("loader shorter than its header", status_of(b), PEF_ERR_LOADER_TOO_SHORT);
	build(b); set_loader_len(b, PEF_LOADER_HEADER_SIZE);
	put32(ld(b) + LIB_COUNT, 0); put32(ld(b) + SYM_COUNT, 0); put32(ld(b) + STRINGS_OFFSET, PEF_LOADER_HEADER_SIZE);
	put32(ld(b) + EXPORT_HASH, 0);
	CHECK_STATUS("header-only loader", open_loader(b, LEN, &l), PEF_OK);

	/* the loader is found wherever it sits among the section headers */
	build(b); put16(b + 34, 1);
	set_section(b, 1, 0, 0, LOADER_LEN, LOADER_AT, PEF_SECTION_LOADER);
	set_section(b, 2, 0, 0, 0, 0, PEF_SECTION_DEBUG);
	put32(ld(b) + TERM_SECTION, (uint32_t)PEF_NO_SECTION);
	CHECK("loader in the middle", open_loader(b, LEN, &l) == PEF_OK && l.buf == b + LOADER_AT);
}

static void test_tables(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	build(b); put32(ld(b) + LIB_COUNT, 8); /* GUESS G16 */
	CHECK_STATUS("library table past the loader", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + LIB_COUNT, 0xFFFFFFFF);
	CHECK_STATUS("huge library count", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + LIB_COUNT, 0x0AAAAAAB); /* 24 * count wraps to 8 in 32 bits */
	CHECK_STATUS("library count wraps 32 bits", status_of(b), PEF_ERR_LOADER_BOUNDS);

	build(b); put32(ld(b) + SYM_COUNT, 25);
	CHECK_STATUS("symbol table ends at the loader end", open_loader(b, LEN, &l), PEF_OK);
	build(b); put32(ld(b) + SYM_COUNT, 26);
	CHECK_STATUS("symbol table one past the loader", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + SYM_COUNT, 0x40000000); /* 4 * count wraps to 0 in 32 bits */
	CHECK_STATUS("symbol count wraps 32 bits", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + LIB_COUNT, 7); put32(ld(b) + SYM_COUNT, 2);
	CHECK_STATUS("symbol table after a full library table", status_of(b), PEF_ERR_LOADER_BOUNDS);

	build(b); put32(ld(b) + LIB_COUNT, 0); put32(ld(b) + SYM_COUNT, 0); put32(ld(b) + STRINGS_OFFSET, LOADER_LEN);
	CHECK_STATUS("empty string table at the loader end", open_loader(b, LEN, &l), PEF_OK);
	build(b); put32(ld(b) + STRINGS_OFFSET, LOADER_LEN + 1); /* GUESS G17 */
	CHECK_STATUS("string table past the loader", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + STRINGS_OFFSET, 0xFFFFFFFF);
	CHECK_STATUS("string table offset 2^32-1", status_of(b), PEF_ERR_LOADER_BOUNDS);
}

static void test_string_table_end(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	/* GUESS G17: the table ends at exportHashOffset when that is above the string table start ... */
	build(b); put32(ld(b) + EXPORT_HASH, STRINGS + 10);
	CHECK("hash inside the table", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == STRINGS + 10);
	/* ... and at the loader end when it is not (no exports: 0) */
	build(b); put32(ld(b) + EXPORT_HASH, 0);
	CHECK("no exports", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); put32(ld(b) + EXPORT_HASH, STRINGS);
	CHECK("hash at the table start", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); put32(ld(b) + EXPORT_HASH, LOADER_LEN);
	CHECK("hash at the loader end", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); put32(ld(b) + EXPORT_HASH, STRINGS - 1);
	CHECK("hash below the table", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); put32(ld(b) + EXPORT_HASH, LOADER_LEN + 1);
	CHECK_STATUS("hash past the loader", status_of(b), PEF_ERR_LOADER_BOUNDS);
	build(b); put32(ld(b) + EXPORT_HASH, 0xFFFFFFFF);
	CHECK_STATUS("hash offset 2^32-1", status_of(b), PEF_ERR_LOADER_BOUNDS);
}

static void test_section_refs(void)
{
	static const int fields[] = { MAIN_SECTION, INIT_SECTION, TERM_SECTION };
	uint8_t b[LEN];
	struct pef_loader l;
	unsigned i;

	for (i = 0; i < 3; i++) {
		int sf = fields[i], of = fields[i] + 4;

		build(b); put32(ld(b) + sf, 1); put32(ld(b) + of, 63);
		CHECK_STATUS("last byte of the section", open_loader(b, LEN, &l), PEF_OK);
		build(b); put32(ld(b) + sf, 1); put32(ld(b) + of, 64);
		CHECK_STATUS("offset at the section size", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 1); put32(ld(b) + of, 0xFFFFFFFF);
		CHECK_STATUS("offset 2^32-1", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 3); /* GUESS G15 */
		CHECK_STATUS("index at the section count", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 2); put32(ld(b) + of, 0); put32(sec(b, 2) + 8, 64);
		CHECK_STATUS("index names the loader, whatever its totalSize", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 0xFFFFFFFE);
		CHECK_STATUS("index -2", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 0x80000000);
		CHECK_STATUS("index INT32_MIN", status_of(b), PEF_ERR_LOADER_SECTION);
		build(b); put32(ld(b) + sf, 0x7FFFFFFF);
		CHECK_STATUS("index INT32_MAX", status_of(b), PEF_ERR_LOADER_SECTION);
	}
	build(b); sec(b, 1)[24] = PEF_SECTION_EXECUTABLE_DATA; put32(ld(b) + MAIN_SECTION, 1);
	CHECK_STATUS("executable data holds main", open_loader(b, LEN, &l), PEF_OK);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_OK; i <= PEF_ERR_LOADER_SECTION; i++)
		for (j = PEF_OK; j < i; j++)
			CHECK("status strings distinct", strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
}

int main(void)
{
	test_header();
	test_locate();
	test_tables();
	test_string_table_end();
	test_section_refs();
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
