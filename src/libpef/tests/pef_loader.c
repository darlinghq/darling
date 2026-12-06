/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds a PEF container with a loader section byte by byte from Listings 8-1 to 8-4 and Figure 8-7
   and checks pef_loader_open and the import accessors. With a file name as argument it also writes
   the fixture there and lists its imports in the format of tools/pef_imports.py. */
#include <pef/pef.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LOADER_AT 160   /* container offset of the loader section */
#define LOADER_LEN 228
#define LEN (LOADER_AT + LOADER_LEN)
#define LIB_TABLE 56    /* the library table follows the 56-byte header, the symbol table follows it */
#define SYM_TABLE (LIB_TABLE + 3 * PEF_IMPORTED_LIBRARY_SIZE)
#define STRINGS (SYM_TABLE + 5 * PEF_IMPORTED_SYMBOL_SIZE)

/* name offsets in the string table */
enum { N_INTERFACE = 0, N_MATH = 13, N_EMPTY = 21, N_NEWPTR = 27, N_QD = 34, N_TICK = 37, N_SIN = 47, N_COS = 55 };
static const char strtab[] = "InterfaceLib\0MathLib\0Empty\0NewPtr\0qd\0TickCount\0sin_toc\0cos_glue";
#define STRTAB_LEN 64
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
	put32(s + 4, 0x1000 * (i + 1));
	put32(s + 8, total);
	put32(s + 12, unpacked);
	put32(s + 16, packed);
	put32(s + 20, offset);
	s[24] = kind;
}

/* Listing 8-4 field offsets in a library entry, and entry i of the library table */
enum { L_NAME = 0, L_OLD = 4, L_CUR = 8, L_COUNT = 12, L_FIRST = 16, L_OPTIONS = 20, L_RESERVED_A = 21,
	L_RESERVED_B = 22 };

static uint8_t *lib_entry(uint8_t *b, unsigned i)
{
	return ld(b) + LIB_TABLE + i * PEF_IMPORTED_LIBRARY_SIZE;
}

static void set_library(uint8_t *b, unsigned i, uint32_t name, uint32_t old, uint32_t cur, uint32_t count,
	uint32_t first, uint8_t options)
{
	uint8_t *e = lib_entry(b, i);

	put32(e + L_NAME, name); put32(e + L_OLD, old); put32(e + L_CUR, cur);
	put32(e + L_COUNT, count); put32(e + L_FIRST, first); e[L_OPTIONS] = options;
}

/* Figure 8-7: class byte, then a 24-bit name offset */
static void set_symbol(uint8_t *b, unsigned i, uint8_t class_byte, uint32_t name)
{
	put32(ld(b) + SYM_TABLE + i * PEF_IMPORTED_SYMBOL_SIZE, ((uint32_t)class_byte << 24) | name);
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
	put32(ld(b) + EXPORT_HASH, STRINGS + STRTAB_LEN); put32(ld(b) + EXPORT_POWER, 2); put32(ld(b) + EXPORT_COUNT, 7);

	set_library(b, 0, N_INTERFACE, 1, 2, 3, 0, 0x80);
	set_library(b, 1, N_MATH, 0x00010002, 0x00020003, 2, 3, 0x40);
	set_library(b, 2, N_EMPTY, 0, 0, 0, 5, 0xC0);
	set_symbol(b, 0, PEF_SYMBOL_CODE, N_NEWPTR);
	set_symbol(b, 1, PEF_SYMBOL_DATA, N_QD);
	set_symbol(b, 2, PEF_SYMBOL_TVECT, N_TICK);
	set_symbol(b, 3, 0x80 | PEF_SYMBOL_TOC, N_SIN);
	set_symbol(b, 4, PEF_SYMBOL_GLUE, N_COS);
	memcpy(ld(b) + STRINGS, strtab, sizeof strtab);
}

static void set_loader_len(uint8_t *b, uint32_t n)
{
	put32(sec(b, 2) + 16, n);
}

/* the loader ends at n and so does the string table (the export tables would follow) */
static void end_strings(uint8_t *b, uint32_t n)
{
	set_loader_len(b, n);
	put32(ld(b) + EXPORT_HASH, n);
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
	CHECK("string table ends at the export hash", l.strings_end == STRINGS + STRTAB_LEN);
	CHECK("exports recorded", l.export_hash_offset == STRINGS + STRTAB_LEN && l.export_hash_power == 2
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

	build(b); put32(ld(b) + SYM_COUNT, 25); memset(ld(b) + STRINGS, 0, LOADER_LEN - STRINGS);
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

/* names would be checked against the string table, which these tests move around */
static void no_imports(uint8_t *b)
{
	put32(ld(b) + LIB_COUNT, 0);
	put32(ld(b) + SYM_COUNT, 0);
}

static void test_string_table_end(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	/* GUESS G17: the table ends at exportHashOffset when that is above the string table start ... */
	build(b); no_imports(b); put32(ld(b) + EXPORT_HASH, STRINGS + 10);
	CHECK("hash inside the table", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == STRINGS + 10);
	/* ... and at the loader end when it is not (no exports: 0) */
	build(b); no_imports(b); put32(ld(b) + EXPORT_HASH, 0);
	CHECK("no exports", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); no_imports(b); put32(ld(b) + EXPORT_HASH, STRINGS);
	CHECK("hash at the table start", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); no_imports(b); put32(ld(b) + EXPORT_HASH, LOADER_LEN);
	CHECK("hash at the loader end", open_loader(b, LEN, &l) == PEF_OK && l.strings_end == LOADER_LEN);
	build(b); no_imports(b); put32(ld(b) + EXPORT_HASH, STRINGS - 1);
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

static int lib_is(const struct pef_loader *l, uint32_t i, const char *name, uint32_t old, uint32_t cur,
	uint32_t count, uint32_t first, int weak, int init_before)
{
	struct pef_import_library lib;

	return pef_loader_library(l, i, &lib) == PEF_OK && strcmp(lib.name, name) == 0 && lib.old_imp_version == old
		&& lib.current_version == cur && lib.symbol_count == count && lib.first_symbol == first
		&& lib.weak == weak && lib.init_before == init_before;
}

static int sym_is(const struct pef_loader *l, uint32_t i, const char *name, unsigned symbol_class, int weak)
{
	struct pef_import_symbol sym;

	return pef_loader_symbol(l, i, &sym) == PEF_OK && strcmp(sym.name, name) == 0
		&& sym.symbol_class == symbol_class && sym.weak == weak;
}

static void test_imports(void)
{
	uint8_t b[LEN];
	struct pef_loader l;
	struct pef_import_library lib;
	struct pef_import_symbol sym;

	build(b);
	CHECK_STATUS("open", open_loader(b, LEN, &l), PEF_OK);
	CHECK("library 0", lib_is(&l, 0, "InterfaceLib", 1, 2, 3, 0, 0, 1));
	CHECK("library 1", lib_is(&l, 1, "MathLib", 0x00010002, 0x00020003, 2, 3, 1, 0));
	CHECK("library 2", lib_is(&l, 2, "Empty", 0, 0, 0, 5, 1, 1));
	CHECK("symbol 0", sym_is(&l, 0, "NewPtr", PEF_SYMBOL_CODE, 0));
	CHECK("symbol 1", sym_is(&l, 1, "qd", PEF_SYMBOL_DATA, 0));
	CHECK("symbol 2", sym_is(&l, 2, "TickCount", PEF_SYMBOL_TVECT, 0));
	CHECK("symbol 3", sym_is(&l, 3, "sin_toc", PEF_SYMBOL_TOC, 1));
	CHECK("symbol 4", sym_is(&l, 4, "cos_glue", PEF_SYMBOL_GLUE, 0));
	CHECK_STATUS("library index at the count", pef_loader_library(&l, 3, &lib), PEF_ERR_BAD_INDEX);
	CHECK_STATUS("library index 2^32-1", pef_loader_library(&l, 0xFFFFFFFF, &lib), PEF_ERR_BAD_INDEX);
	CHECK_STATUS("symbol index at the count", pef_loader_symbol(&l, 5, &sym), PEF_ERR_BAD_INDEX);
	CHECK_STATUS("symbol index 2^32-1", pef_loader_symbol(&l, 0xFFFFFFFF, &sym), PEF_ERR_BAD_INDEX);

	/* GUESS G18: ranges may overlap, and the symbol table may be longer than the libraries use. */
	build(b); set_library(b, 1, N_MATH, 0, 0, 5, 0, 0);
	CHECK("overlapping ranges", open_loader(b, LEN, &l) == PEF_OK && lib_is(&l, 1, "MathLib", 0, 0, 5, 0, 0, 0));
	build(b); set_library(b, 1, N_MATH, 0, 0, 0, 0, 0);
	CHECK_STATUS("unused symbols", open_loader(b, LEN, &l), PEF_OK);
	build(b); set_library(b, 2, N_EMPTY, 0, 0, 0, 5, 0);
	CHECK_STATUS("empty range at the table end", open_loader(b, LEN, &l), PEF_OK);

	/* GUESS G19: only the two documented options bits, the weak flag and the class are read. */
	build(b); set_library(b, 0, N_INTERFACE, 0, 0, 3, 0, 0x3F);
	CHECK("undocumented option bits", open_loader(b, LEN, &l) == PEF_OK && lib_is(&l, 0, "InterfaceLib", 0, 0, 3, 0, 0, 0));
	build(b); set_symbol(b, 0, 0x7F, N_NEWPTR);
	CHECK("reserved flag bits and class 15", open_loader(b, LEN, &l) == PEF_OK && sym_is(&l, 0, "NewPtr", 15, 0));

	/* GUESS G20: an empty name is a name. */
	build(b); set_library(b, 0, STRTAB_LEN - 1, 0, 0, 3, 0, 0);
	CHECK("empty library name", open_loader(b, LEN, &l) == PEF_OK && lib_is(&l, 0, "", 0, 0, 3, 0, 0, 0));
}

static void test_import_errors(void)
{
	uint8_t b[LEN];
	struct pef_loader l;

	build(b); lib_entry(b, 1)[L_RESERVED_A] = 1;
	CHECK_STATUS("library reservedA", status_of(b), PEF_ERR_RESERVED_NONZERO); /* GUESS G1 */
	build(b); lib_entry(b, 2)[L_RESERVED_B] = 1;
	CHECK_STATUS("library reservedB high byte", status_of(b), PEF_ERR_RESERVED_NONZERO);
	build(b); lib_entry(b, 2)[L_RESERVED_B + 1] = 1;
	CHECK_STATUS("library reservedB low byte", status_of(b), PEF_ERR_RESERVED_NONZERO);

	/* the string table ends at the loader end: drop the export padding, then the last NUL */
	build(b); end_strings(b, STRINGS + STRTAB_LEN);
	CHECK_STATUS("names up to the last NUL", open_loader(b, LEN, &l), PEF_OK);
	set_library(b, 0, STRTAB_LEN - 1, 0, 0, 3, 0, 0);
	CHECK("library name is the last NUL", open_loader(b, LEN, &l) == PEF_OK && lib_is(&l, 0, "", 0, 0, 3, 0, 0, 0));
	set_library(b, 0, STRTAB_LEN, 0, 0, 3, 0, 0);
	CHECK_STATUS("library name one past the table", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);
	set_library(b, 0, 0xFFFFFFFF, 0, 0, 3, 0, 0);
	CHECK_STATUS("library name offset 2^32-1", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);
	build(b); end_strings(b, STRINGS + STRTAB_LEN - 1); set_library(b, 2, N_COS, 0, 0, 0, 5, 0);
	set_symbol(b, 4, PEF_SYMBOL_GLUE, N_QD);
	CHECK_STATUS("library name without its NUL", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);

	build(b); end_strings(b, STRINGS + STRTAB_LEN - 1);
	CHECK_STATUS("symbol name without its NUL", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);
	build(b); set_symbol(b, 4, PEF_SYMBOL_GLUE, 0xFFFFFF);
	CHECK_STATUS("symbol name offset 2^24-1", status_of(b), PEF_ERR_LOADER_STRING);
	build(b); set_symbol(b, 4, PEF_SYMBOL_GLUE, 0x10000 | N_COS);
	CHECK_STATUS("symbol name offset uses all 24 bits", status_of(b), PEF_ERR_LOADER_STRING);
	build(b); end_strings(b, STRINGS + STRTAB_LEN); set_symbol(b, 4, PEF_SYMBOL_GLUE, STRTAB_LEN);
	CHECK_STATUS("symbol name one past the table", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);
	/* a table whose only NUL is its first byte */
	build(b); memset(ld(b) + STRINGS, 0, STRTAB_LEN); ld(b)[STRINGS + 1] = 'x'; ld(b)[STRINGS + 2] = 'y';
	end_strings(b, STRINGS + 3);
	set_library(b, 0, 0, 0, 0, 3, 0, 0); set_library(b, 1, 0, 0, 0, 2, 3, 0); set_library(b, 2, 0, 0, 0, 0, 5, 0);
	set_symbol(b, 0, 0, 0); set_symbol(b, 1, 0, 0); set_symbol(b, 2, 0, 0); set_symbol(b, 3, 0, 0); set_symbol(b, 4, 0, 0);
	CHECK("only NUL is the first byte", open_loader(b, LEN, &l) == PEF_OK && lib_is(&l, 0, "", 0, 0, 3, 0, 0, 0));
	set_library(b, 0, 1, 0, 0, 3, 0, 0);
	CHECK_STATUS("name before the trailing text", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);
	set_library(b, 0, 0, 0, 0, 3, 0, 0); ld(b)[STRINGS] = 'z';
	CHECK_STATUS("table without any NUL", open_loader(b, LEN, &l), PEF_ERR_LOADER_STRING);

	/* the string table ends at exportHashOffset, whatever follows it in the loader (GUESS G17) */
	build(b); put32(ld(b) + EXPORT_HASH, STRINGS + STRTAB_LEN - 1);
	CHECK_STATUS("names end at the export hash", status_of(b), PEF_ERR_LOADER_STRING);
	build(b); set_library(b, 0, STRTAB_LEN + 6, 0, 0, 3, 0, 0);
	CHECK_STATUS("name in the export area", status_of(b), PEF_ERR_LOADER_STRING);
	put32(ld(b) + EXPORT_HASH, 0);
	CHECK_STATUS("no export hash: the table runs to the loader end", status_of(b), PEF_OK);
	/* every symbol is checked, not only those a library refers to */
	build(b); set_library(b, 1, N_MATH, 0, 0, 1, 3, 0); set_symbol(b, 4, PEF_SYMBOL_GLUE, 0xFFFFFF);
	CHECK_STATUS("unreferenced symbol name", status_of(b), PEF_ERR_LOADER_STRING);

	build(b); set_library(b, 1, N_MATH, 0, 0, 3, 3, 0);
	CHECK_STATUS("range past the symbol table", status_of(b), PEF_ERR_LOADER_SYMBOL_RANGE);
	build(b); set_library(b, 2, N_EMPTY, 0, 0, 0, 6, 0);
	CHECK_STATUS("first symbol past the table", status_of(b), PEF_ERR_LOADER_SYMBOL_RANGE);
	build(b); set_library(b, 1, N_MATH, 0, 0, 2, 0xFFFFFFFF, 0);
	CHECK_STATUS("first plus count wraps 32 bits", status_of(b), PEF_ERR_LOADER_SYMBOL_RANGE);
	build(b); set_library(b, 1, N_MATH, 0, 0, 0xFFFFFFFF, 1, 0);
	CHECK_STATUS("huge count", status_of(b), PEF_ERR_LOADER_SYMBOL_RANGE);
}

/* Many symbols sharing one long name: checking each name must not rescan the table. */
static void test_many_names(void)
{
	enum { SYMS = 300000, NAME = 1 << 20 };
	const uint32_t syms_at = PEF_LOADER_HEADER_SIZE + PEF_IMPORTED_LIBRARY_SIZE;
	const uint32_t strings_at = syms_at + SYMS * PEF_IMPORTED_SYMBOL_SIZE;
	const uint32_t loader_len = strings_at + NAME + 1;
	const size_t len = PEF_HEADER_SIZE + PEF_SECTION_HEADER_SIZE + loader_len;
	uint8_t *b = calloc(1, len), *l;
	struct pef_loader loader;
	struct pef_import_symbol sym;
	clock_t started;

	if (b == NULL) {
		CHECK("allocation", 0);
		return;
	}
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);
	put16(b + 32, 1);
	set_section(b, 0, 0, 0, loader_len, PEF_HEADER_SIZE + PEF_SECTION_HEADER_SIZE, PEF_SECTION_LOADER);
	l = b + PEF_HEADER_SIZE + PEF_SECTION_HEADER_SIZE;
	put32(l + MAIN_SECTION, (uint32_t)PEF_NO_SECTION);
	put32(l + INIT_SECTION, (uint32_t)PEF_NO_SECTION);
	put32(l + TERM_SECTION, (uint32_t)PEF_NO_SECTION);
	put32(l + LIB_COUNT, 1);
	put32(l + SYM_COUNT, SYMS);
	put32(l + STRINGS_OFFSET, strings_at);
	put32(l + LIB_TABLE + L_COUNT, SYMS);
	memset(l + strings_at, 'a', NAME);
	put32(l + syms_at + (SYMS - 1) * PEF_IMPORTED_SYMBOL_SIZE, NAME - 1);

	started = clock();
	CHECK_STATUS("300000 symbols on one 1 MiB name", open_loader(b, len, &loader), PEF_OK);
	/* a rescan per name takes tens of seconds here, the single scan a few milliseconds */
	CHECK("open is linear", clock() - started < 2 * CLOCKS_PER_SEC);
	CHECK("first name", pef_loader_symbol(&loader, 0, &sym) == PEF_OK && strlen(sym.name) == NAME);
	CHECK("last name", pef_loader_symbol(&loader, SYMS - 1, &sym) == PEF_OK && strcmp(sym.name, "a") == 0);
	free(b);
}

static void test_status_strings(void)
{
	int i, j;

	for (i = PEF_OK; i <= PEF_ERR_LOADER_SYMBOL_RANGE; i++)
		for (j = PEF_OK; j < i; j++)
			CHECK("status strings distinct", strcmp(pef_status_string((enum pef_status)i), pef_status_string((enum pef_status)j)) != 0);
}

/* The listing of tools/pef_imports.py, from the C accessors, for a one-off comparison. */
static int write_and_list(const char *path)
{
	static const char *const class_names[] = { "code", "data", "tvector", "toc", "glue" };
	uint8_t b[LEN];
	struct pef_container c;
	struct pef_loader l;
	uint32_t i, j;
	FILE *f;

	build(b);
	f = fopen(path, "wb");
	if (f == NULL || fwrite(b, 1, LEN, f) != LEN || fclose(f) != 0)
		return 1;
	if (pef_open(b, LEN, &c) != PEF_OK || pef_loader_open(&c, &l) != PEF_OK)
		return 1;
	printf("architecture: %s  sections: %u\n", c.arch == PEF_ARCH_PPC ? "pwpc" : "m68k", (unsigned)c.section_count);
	for (i = 0; i < l.library_count; i++) {
		struct pef_import_library lib;

		if (pef_loader_library(&l, i, &lib) != PEF_OK)
			return 1;
		printf("\n%s  (%u symbols%s%s%s%s)\n", lib.name, (unsigned)lib.symbol_count, lib.weak || lib.init_before ? ", " : "",
			lib.weak ? "weak" : "", lib.weak && lib.init_before ? ", " : "", lib.init_before ? "init-before" : "");
		for (j = lib.first_symbol; j < lib.first_symbol + lib.symbol_count; j++) {
			struct pef_import_symbol sym;

			if (pef_loader_symbol(&l, j, &sym) != PEF_OK)
				return 1;
			if (sym.symbol_class < sizeof class_names / sizeof class_names[0])
				printf("  %-8s %s%s\n", class_names[sym.symbol_class], sym.name, sym.weak ? " [weak]" : "");
			else
				printf("  %-8u %s%s\n", (unsigned)sym.symbol_class, sym.name, sym.weak ? " [weak]" : "");
		}
	}
	printf("\ntotal imported symbols: %u   exported symbols: %u\n", (unsigned)l.symbol_count, (unsigned)l.exported_symbol_count);
	return 0;
}

int main(int argc, char **argv)
{
	test_header();
	test_locate();
	test_tables();
	test_string_table_end();
	test_section_refs();
	test_imports();
	test_import_errors();
	test_many_names();
	test_status_strings();
	printf("%d checks, %d failed\n", checks, failures);
	if (argc == 2 && write_and_list(argv[1]) != 0)
		return 1;
	return failures != 0;
}
