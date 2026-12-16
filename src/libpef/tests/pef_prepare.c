/* SPDX-License-Identifier: GPL-3.0-only */
/* Builds a small PEF container byte by byte from Listings 8-1 to 8-6 and checks the preparation of a
   fragment: the relocation headers table, instantiation, import resolution and entry points. */
#include <pef/pef.h>

#include <stdio.h>
#include <stdlib.h>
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
static const uint8_t pidata_bytes[24] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 'A', 'B', 'A', 'B', 'A', 'B',
	'A', 'B', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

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

#define GUARD 8
#define CODE_ADDR 0x10000u
#define PIDATA_ADDR 0x20000u
#define DATA_ADDR 0x30000u

/* Host buffers for sections 0 to 2, each followed by a guard that must stay intact. */
struct bufs {
	uint8_t code[16 + GUARD], pidata[32 + GUARD], data[16 + GUARD];
};

static void bufs_init(struct bufs *x, uint8_t *hosts[NSEC])
{
	memset(x, 0xAA, sizeof *x);
	memset(x->code + 16, 0xEE, GUARD);
	memset(x->pidata + 32, 0xEE, GUARD);
	memset(x->data + 16, 0xEE, GUARD);
	hosts[0] = x->code; hosts[1] = x->pidata; hosts[2] = x->data; hosts[3] = NULL;
}

static int guards_intact(const struct bufs *x)
{
	unsigned i;

	for (i = 0; i < GUARD; i++)
		if (x->code[16 + i] != 0xEE || x->pidata[32 + i] != 0xEE || x->data[16 + i] != 0xEE)
			return 0;
	return 1;
}

static void set_addresses(struct pef_reloc_section *s)
{
	memset(s, 0, NSEC * sizeof *s);
	s[0].address = CODE_ADDR; s[1].address = PIDATA_ADDR; s[2].address = DATA_ADDR;
}

static enum pef_status instantiate(const uint8_t *b, uint8_t *hosts[NSEC], struct pef_reloc_section *s)
{
	struct pef_container c;
	enum pef_status st = pef_open(b, LEN, &c);

	return st != PEF_OK ? st : pef_instantiate(&c, hosts, s);
}

static void test_instantiate(void)
{
	uint8_t b[LEN];
	struct bufs x;
	uint8_t *hosts[NSEC];
	struct pef_reloc_section s[NSEC];
	uint8_t want_code[16];
	uint8_t want_data[16] = { 0, 0, 1, 0, 0, 0, 0, 0x10 };

	memset(want_code, 0xC0, sizeof want_code);
	build(b); bufs_init(&x, hosts); set_addresses(s);
	put32(sec(b, 2) + 4, 0x500);  /* defaultAddress of section 2 */
	CHECK_STATUS("instantiate ok", instantiate(b, hosts, s), PEF_OK);
	CHECK("code copied", memcmp(x.code, want_code, 16) == 0);
	CHECK("pattern data expanded, zero-filled to totalSize", memcmp(x.pidata, pidata_bytes, 24) == 0
		&& memcmp(x.pidata + 24, "\0\0\0\0\0\0\0\0", 8) == 0);
	CHECK("data copied then zero-filled over 0xAA", memcmp(x.data, want_data, 16) == 0);
	CHECK("nothing written past totalSize", guards_intact(&x));
	CHECK("flags and defaultAddress set", s[0].instantiated && s[1].instantiated && s[2].instantiated
		&& !s[3].instantiated && s[2].default_address == 0x500 && s[0].default_address == 0);
	CHECK("caller's addresses kept", s[0].address == CODE_ADDR && s[2].address == DATA_ADDR);

	/* only unpackedSize bytes are read from the container: a section whose contents end the
	   container, in a buffer of exactly that size (this is for ASan to catch) */
	{
		uint8_t *exact = malloc(LEN);

		CHECK("allocation", exact != NULL);
		if (exact != NULL) {
			build(exact); bufs_init(&x, hosts); set_addresses(s);
			put32(sec(exact, 2) + 20, LEN - 8);
			CHECK_STATUS("contents at the end of the container", instantiate(exact, hosts, s), PEF_OK);
			CHECK("bytes from the end of the container", memcmp(x.data, exact + LEN - 8, 8) == 0
				&& memcmp(x.data + 8, "\0\0\0\0\0\0\0\0", 8) == 0);
			free(exact);
		}
	}

	/* a buffer is only needed when the section has bytes (GUESS G35) */
	build(b); bufs_init(&x, hosts); set_addresses(s);
	set_section(b, 2, 0, 0, 0, DATA_AT, PEF_SECTION_UNPACKED_DATA);
	hosts[2] = NULL;
	CHECK_STATUS("empty section without a buffer", instantiate(b, hosts, s), PEF_OK);
	build(b); bufs_init(&x, hosts); set_addresses(s); hosts[1] = NULL;
	CHECK_STATUS("missing buffer", instantiate(b, hosts, s), PEF_ERR_PREPARE_BUFFER);
	build(b); bufs_init(&x, hosts); set_addresses(s); hosts[0] = NULL;
	CHECK_STATUS("missing code buffer", instantiate(b, hosts, s), PEF_ERR_PREPARE_BUFFER);

	/* the guest range of a section must fit 32 bits (GUESS G35) */
	build(b); bufs_init(&x, hosts); set_addresses(s); s[0].address = 0xFFFFFFF0u;
	CHECK_STATUS("section ends exactly at 2^32", instantiate(b, hosts, s), PEF_OK);
	build(b); bufs_init(&x, hosts); set_addresses(s); s[0].address = 0xFFFFFFF1u;
	CHECK_STATUS("section runs one byte past 2^32", instantiate(b, hosts, s), PEF_ERR_PREPARE_ADDRESS);
	build(b); bufs_init(&x, hosts); set_addresses(s); s[2].address = 0xFFFFFFFFu;
	CHECK_STATUS("last section wraps", instantiate(b, hosts, s), PEF_ERR_PREPARE_ADDRESS);
	CHECK("nothing copied after a failed check", x.code[0] == 0xAA);

	/* pattern data errors come through */
	build(b); bufs_init(&x, hosts); set_addresses(s); b[PIDATA_AT + 7] = 0xA0;
	CHECK_STATUS("reserved pattern opcode", instantiate(b, hosts, s), PEF_ERR_PIDATA_OPCODE);
	build(b); bufs_init(&x, hosts); set_addresses(s); put32(sec(b, 1) + 12, 25);
	CHECK_STATUS("pattern short of unpackedSize", instantiate(b, hosts, s), PEF_ERR_PIDATA_SHORT);
	build(b); bufs_init(&x, hosts); set_addresses(s); put32(sec(b, 1) + 12, 23);
	CHECK_STATUS("pattern past unpackedSize", instantiate(b, hosts, s), PEF_ERR_PIDATA_OVERRUN);
	CHECK("guard intact after a pattern error", guards_intact(&x));
}

static void test_entry_points(void)
{
	uint8_t b[LEN];
	struct pef_container c;
	struct pef_loader l;
	struct pef_reloc_section s[NSEC];
	struct pef_entry_points e;

	build(b); set_addresses(s);
	CHECK_STATUS("open", open_all(b, &c, &l), PEF_OK);
	CHECK_STATUS("entry points", pef_entry_points(&l, s, &e), PEF_OK);
	CHECK("main is section 0 + 8", e.main.present && e.main.address == CODE_ADDR + 8);
	CHECK("init is section 2 + 0", e.init.present && e.init.address == DATA_ADDR);
	CHECK("no term", !e.term.present && e.term.address == 0);

	build(b); put32(ld(b) + MAIN_SECTION, (uint32_t)PEF_NO_SECTION); put32(ld(b) + TERM_SECTION, 1);
	put32(ld(b) + TERM_OFFSET, 0x1F);
	CHECK_STATUS("open 2", open_all(b, &c, &l), PEF_OK);
	CHECK_STATUS("entry points 2", pef_entry_points(&l, s, &e), PEF_OK);
	CHECK("no main", !e.main.present && e.main.address == 0);
	CHECK("term is section 1 + 0x1F", e.term.present && e.term.address == PIDATA_ADDR + 0x1F);

	/* each entry's guest address must fit 32 bits (GUESS G35) */
	s[0].address = 0xFFFFFFF7u;
	build(b); CHECK_STATUS("open 3", open_all(b, &c, &l), PEF_OK);
	CHECK_STATUS("main at the last byte", pef_entry_points(&l, s, &e), PEF_OK);
	CHECK("main address 2^32-1", e.main.address == 0xFFFFFFFFu);
	s[0].address = 0xFFFFFFF8u;
	CHECK_STATUS("main past 2^32", pef_entry_points(&l, s, &e), PEF_ERR_PREPARE_ADDRESS);
	set_addresses(s); s[2].address = 0xFFFFFFFFu; put32(ld(b) + INIT_OFFSET, 1);
	CHECK_STATUS("open 4", open_all(b, &c, &l), PEF_OK);
	CHECK_STATUS("init past 2^32", pef_entry_points(&l, s, &e), PEF_ERR_PREPARE_ADDRESS);
	build(b); set_addresses(s); s[1].address = 0xFFFFFFF0u; put32(ld(b) + TERM_SECTION, 1); put32(ld(b) + TERM_OFFSET, 0x10);
	CHECK_STATUS("open 5", open_all(b, &c, &l), PEF_OK);
	CHECK_STATUS("term past 2^32", pef_entry_points(&l, s, &e), PEF_ERR_PREPARE_ADDRESS);
}

/* A resolver over a table of (library, symbol, address); libraries listed in missing[] are not found. */
struct fake {
	const char *missing_lib;  /* a library that is not available, or NULL */
	const char *missing_sym;  /* a symbol that is not available in any library, or NULL */
	int symbol_calls;
	int library_calls;
};

static const struct { const char *lib, *sym; uint32_t address; } table[] = {
	{ "AlphaLib", "alpha_one", 0x1000 }, { "AlphaLib", "alpha_two", 0x2000 },
	{ "BetaLib", "beta_one", 0x3000 }, { "BetaLib", "beta_two", 0x4000 }, { "BetaLib", "alpha_two", 0x2222 },
};

static int fake_library(void *ctx, const struct pef_import_library *lib)
{
	struct fake *f = ctx;

	f->library_calls++;
	return f->missing_lib == NULL || strcmp(f->missing_lib, lib->name) != 0;
}

static int fake_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	struct fake *f = ctx;
	unsigned i;

	f->symbol_calls++;
	if (f->missing_sym != NULL && strcmp(f->missing_sym, sym->name) == 0) {
		*address = 0xBAD;  /* a failing resolver may scribble: it must not reach the result */
		return 0;
	}
	for (i = 0; i < sizeof table / sizeof table[0]; i++)
		if (strcmp(table[i].lib, lib->name) == 0 && strcmp(table[i].sym, sym->name) == 0) {
			*address = table[i].address;
			return 1;
		}
	return 0;
}

static enum pef_status resolve(const uint8_t *b, struct fake *f, uint32_t *imports, uint32_t capacity)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_resolver r;
	enum pef_status st = open_all(b, &c, &l);

	r.ctx = f; r.find_library = fake_library; r.find_symbol = fake_symbol;
	return st != PEF_OK ? st : pef_resolve_imports(&l, &r, imports, capacity);
}

static void test_imports(void)
{
	uint8_t b[LEN];
	struct fake f;
	uint32_t imp[5];

	/* AlphaLib has alpha_one (0x1000) and the weak alpha_two (0x2000); BetaLib, weak, has beta_one (0x3000)
	   and the weak beta_two (0x4000) */
	build(b); memset(&f, 0, sizeof f); memset(imp, 0xAA, sizeof imp);
	CHECK_STATUS("all found", resolve(b, &f, imp, 5), PEF_OK);
	CHECK("addresses by import index", imp[0] == 0x1000 && imp[1] == 0x2000 && imp[2] == 0x3000 && imp[3] == 0x4000);
	CHECK("array not written past the symbols", imp[4] == 0xAAAAAAAAu);
	CHECK("both libraries asked, every symbol asked", f.library_calls == 2 && f.symbol_calls == 4);

	/* a weak symbol that is not found is 0 (GUESS G36) */
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "alpha_two"; memset(imp, 0xAA, sizeof imp);
	CHECK_STATUS("weak symbol missing", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("weak symbol is 0, others untouched", imp[0] == 0x1000 && imp[1] == 0 && imp[2] == 0x3000 && imp[3] == 0x4000);
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "beta_two";
	CHECK_STATUS("weak symbol of a weak library missing", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("zero, not the scribble", imp[3] == 0 && imp[2] == 0x3000);

	/* a weak library that is not found gives 0 for all its symbols and is not asked for them */
	build(b); memset(&f, 0, sizeof f); f.missing_lib = "BetaLib"; memset(imp, 0xAA, sizeof imp);
	CHECK_STATUS("weak library missing", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("its symbols are 0, the others resolved", imp[0] == 0x1000 && imp[1] == 0x2000 && imp[2] == 0 && imp[3] == 0);
	CHECK("its symbols are not asked for", f.library_calls == 2 && f.symbol_calls == 2);

	/* a non-weak symbol that is not found fails, also in a weak library that was found */
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "alpha_one";
	CHECK_STATUS("non-weak symbol missing", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_SYMBOL);
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "beta_one";
	CHECK_STATUS("non-weak symbol of a found weak library", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_SYMBOL);

	/* a non-weak library that is not found fails, whatever it is asked for (GUESS G36) */
	build(b); memset(&f, 0, sizeof f); f.missing_lib = "AlphaLib";
	CHECK_STATUS("non-weak library missing", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_LIBRARY);
	CHECK("no symbol asked for", f.symbol_calls == 0);
	build(b); set_library(b, 0, N_ALPHA, 0, 0, 0); set_library(b, 1, N_BETA, 4, 0, 0x40);
	memset(&f, 0, sizeof f); f.missing_lib = "AlphaLib";
	CHECK_STATUS("non-weak library without symbols missing", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_LIBRARY);

	/* the result array must hold every symbol */
	build(b); memset(&f, 0, sizeof f);
	CHECK_STATUS("capacity one short", resolve(b, &f, imp, 3), PEF_ERR_PREPARE_BUFFER);
	CHECK_STATUS("capacity 0", resolve(b, &f, imp, 0), PEF_ERR_PREPARE_BUFFER);

	/* ranges: a symbol no library claims is 0 if weak and fails otherwise, the later of two libraries
	   wins, a missing weak library zeroes its whole range (GUESS G37) */
	build(b); set_library(b, 1, N_BETA, 1, 2, 0x40); memset(&f, 0, sizeof f); memset(imp, 0xAA, sizeof imp);
	CHECK_STATUS("unclaimed weak symbol", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("symbol 3 is 0", imp[2] == 0x3000 && imp[3] == 0);
	build(b); set_library(b, 1, N_BETA, 1, 3, 0x40); memset(&f, 0, sizeof f);
	CHECK_STATUS("unclaimed non-weak symbol", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_SYMBOL);
	CHECK("no resolver call before the failure", f.symbol_calls == 0 && f.library_calls == 0);
	build(b); set_library(b, 0, N_ALPHA, 1, 1, 0); memset(&f, 0, sizeof f);
	CHECK_STATUS("unclaimed first symbol", resolve(b, &f, imp, 4), PEF_ERR_IMPORT_SYMBOL);
	build(b); set_library(b, 1, N_BETA, 2, 1, 0x40); memset(&f, 0, sizeof f);
	CHECK_STATUS("overlapping ranges", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("the later library wins", imp[0] == 0x1000 && imp[1] == 0x2222 && imp[2] == 0x3000 && imp[3] == 0);
	build(b); set_library(b, 1, N_BETA, 2, 1, 0x40); memset(&f, 0, sizeof f); f.missing_lib = "BetaLib";
	CHECK_STATUS("overlap with a missing weak library", resolve(b, &f, imp, 4), PEF_OK);
	CHECK("range zeroed over the earlier library", imp[0] == 0x1000 && imp[1] == 0 && imp[2] == 0 && imp[3] == 0);

	/* a fragment without imports needs no array */
	build(b); put32(ld(b) + LIB_COUNT, 0); put32(ld(b) + SYM_COUNT, 0); put32(ld(b) + RELOC_SECTIONS, 0);
	memset(&f, 0, sizeof f);
	CHECK_STATUS("no imports, NULL array", resolve(b, &f, NULL, 0), PEF_OK);
	CHECK("resolver not called", f.library_calls == 0 && f.symbol_calls == 0);
	/* the libraries are still looked for when no symbol uses them (GUESS G36) */
	build(b); put32(ld(b) + SYM_COUNT, 0); put32(ld(b) + RELOC_SECTIONS, 0);
	set_library(b, 0, N_ALPHA, 0, 0, 0); set_library(b, 1, N_BETA, 0, 0, 0x40);
	memset(&f, 0, sizeof f); f.missing_lib = "AlphaLib";
	CHECK_STATUS("non-weak library missing, no symbols", resolve(b, &f, NULL, 0), PEF_ERR_IMPORT_LIBRARY);
	memset(&f, 0, sizeof f); f.missing_lib = "BetaLib";
	CHECK_STATUS("weak library missing, no symbols", resolve(b, &f, NULL, 0), PEF_OK);
	CHECK("both libraries asked", f.library_calls == 2 && f.symbol_calls == 0);

	/* the accessors cannot fail on a loader that opened, but a buffer changed afterwards must still be
	   reported */
	{
		struct pef_container c;
		struct pef_loader l;
		struct pef_resolver r;

		r.ctx = &f; r.find_library = fake_library; r.find_symbol = fake_symbol;
		build(b); memset(&f, 0, sizeof f);
		CHECK_STATUS("open", open_all(b, &c, &l), PEF_OK);
		set_library(b, 1, 0xFFFFFF, 2, 2, 0x40);
		CHECK_STATUS("library changed after open", pef_resolve_imports(&l, &r, imp, 4), PEF_ERR_LOADER_STRING);
		build(b);
		CHECK_STATUS("open again", open_all(b, &c, &l), PEF_OK);
		set_symbol(b, 3, PEF_SYMBOL_CODE, 0xFFFFFF);
		CHECK_STATUS("symbol changed after open", pef_resolve_imports(&l, &r, imp, 4), PEF_ERR_LOADER_STRING);
	}
}

static uint32_t get32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static enum pef_status prepare(const uint8_t *b, struct fake *f, struct bufs *x, uint32_t *imports, uint32_t capacity,
	struct pef_prepare_io *io)
{
	static uint8_t *hosts[NSEC];
	static struct pef_reloc_section sections[NSEC];
	static struct pef_reloc_header headers[NSEC];
	struct pef_container c;
	enum pef_status st = pef_open(b, LEN, &c);

	bufs_init(x, hosts);
	set_addresses(sections);
	memset(io, 0, sizeof *io);
	io->hosts = hosts; io->sections = sections; io->headers = headers;
	io->imports = imports; io->import_capacity = capacity;
	io->resolver.ctx = f; io->resolver.find_library = fake_library; io->resolver.find_symbol = fake_symbol;
	return st != PEF_OK ? st : pef_prepare(&c, io);
}

static void test_prepare(void)
{
	uint8_t b[LEN];
	struct bufs x;
	struct fake f;
	struct pef_prepare_io io;
	uint32_t imp[4];

	/* the whole path: AlphaLib and BetaLib are both found, and the data section's two words are
	   relocated, the first to import 1 (0x2000), the second to section 0 (0x10000) */
	build(b); memset(&f, 0, sizeof f);
	CHECK_STATUS("prepare", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("code copied", x.code[0] == 0xC0 && x.code[15] == 0xC0);
	CHECK("pattern data expanded and zero-filled", memcmp(x.pidata, pidata_bytes, 24) == 0 && x.pidata[31] == 0);
	CHECK("data word relocated to an import", get32(x.data) == 0x100 + 0x2000);
	CHECK("data word relocated to a section", get32(x.data + 4) == 0x10 + CODE_ADDR);
	CHECK("zero-filled tail untouched", get32(x.data + 8) == 0 && get32(x.data + 12) == 0);
	CHECK("guards intact", guards_intact(&x));
	CHECK("imports", imp[0] == 0x1000 && imp[1] == 0x2000 && imp[2] == 0x3000 && imp[3] == 0x4000);
	CHECK("main and init", io.entries.main.address == CODE_ADDR + 8 && io.entries.init.address == DATA_ADDR
		&& io.entries.main.present && io.entries.init.present && !io.entries.term.present);

	/* with the weak library gone its imports are 0; a relocation to import 1 is unaffected */
	build(b); memset(&f, 0, sizeof f); f.missing_lib = "BetaLib";
	CHECK_STATUS("weak library missing", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("import 2 and 3 are 0", imp[2] == 0 && imp[3] == 0);
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "alpha_two";
	CHECK_STATUS("weak symbol missing", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("a relocation to a missing weak symbol adds 0", get32(x.data) == 0x100);

	/* each section has its own stream: a second header relocates the first word of the code to section 0 */
	build(b); memset(&f, 0, sizeof f);
	put32(ld(b) + RELOC_SECTIONS, 2); set_reloc_header(b, 1, 0, 1, 2);
	CHECK_STATUS("two sections relocated", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("code word 0 relocated", get32(x.code) == 0xC0C0C0C0u + CODE_ADDR && get32(x.code + 4) == 0xC0C0C0C0u);
	CHECK("data still relocated", get32(x.data) == 0x100 + 0x2000);

	/* relocations reach the zero-filled tail (GUESS G38): add sectionC to four words */
	build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA, 0x4003); set_reloc_header(b, 0, 2, 1, 0);
	CHECK_STATUS("relocate the whole totalSize", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("initialized words", get32(x.data) == 0x100 + CODE_ADDR && get32(x.data + 4) == 0x10 + CODE_ADDR);
	CHECK("zero-filled words", get32(x.data + 8) == CODE_ADDR && get32(x.data + 12) == CODE_ADDR);
	CHECK("guards intact after the tail", guards_intact(&x));
	build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA, 0x4004); set_reloc_header(b, 0, 2, 1, 0);
	CHECK_STATUS("five words in a four-word section", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_RELOC_BOUNDS);
	CHECK("guards intact after the failure", guards_intact(&x));
	build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA, 0x6007);
	CHECK_STATUS("import index past the array", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_RELOC_BAD_IMPORT);

	/* the relocations see the symbols the loader has, not the array's capacity */
	{
		uint32_t big[5] = { 0, 0, 0, 0, 0xAAAA };

		build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA, 0x6004);
		CHECK_STATUS("import 4 of 4 symbols, capacity 5", prepare(b, &f, &x, big, 5, &io), PEF_ERR_RELOC_BAD_IMPORT);
		CHECK("array not written past the symbols", big[4] == 0xAAAA);
	}
	build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA + 2, 0x6601);
	CHECK_STATUS("relocate to section 1", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("word relocated to section 1", get32(x.data + 4) == 0x10 + PIDATA_ADDR);
	build(b); memset(&f, 0, sizeof f); put16(ld(b) + RELOC_AREA + 2, 0x6603);
	CHECK_STATUS("relocate to the loader section", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_RELOC_BAD_SECTION);

	/* a header with no blocks is not run, wherever the area is */
	build(b); memset(&f, 0, sizeof f); set_reloc_header(b, 0, 2, 0, 0); put32(ld(b) + RELOC_OFFSET, 0xFFFFFFFFu);
	CHECK_STATUS("header without blocks", prepare(b, &f, &x, imp, 4, &io), PEF_OK);
	CHECK("nothing relocated", get32(x.data) == 0x100 && get32(x.data + 4) == 0x10);

	/* errors of each step come out, and nothing is written before the checks of the first two */
	build(b); memset(&f, 0, sizeof f); put32(ld(b) + RELOC_SECTIONS, 2); set_reloc_header(b, 1, 2, 0, 0);
	CHECK_STATUS("duplicate relocation header", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_RELOC_HEADER_DUPLICATE);
	CHECK("no byte written", x.code[0] == 0xAA && x.pidata[0] == 0xAA && x.data[0] == 0xAA);
	build(b); sec(b, 3)[24] = PEF_SECTION_DEBUG;
	CHECK_STATUS("no loader section", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_NO_LOADER);
	build(b); b[PIDATA_AT + 7] = 0xA0;
	CHECK_STATUS("pattern data error", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_PIDATA_OPCODE);
	build(b); memset(&f, 0, sizeof f); f.missing_sym = "alpha_one";
	CHECK_STATUS("missing import", prepare(b, &f, &x, imp, 4, &io), PEF_ERR_IMPORT_SYMBOL);
	build(b); memset(&f, 0, sizeof f);
	CHECK_STATUS("import array too small", prepare(b, &f, &x, imp, 3, &io), PEF_ERR_PREPARE_BUFFER);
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
	CHECK_STATUS("reservedA is not checked (GUESS G34)", headers_of(b, h), PEF_OK);
	CHECK("reservedA does not change the header", h[2].present && h[2].reloc_count == 2 && h[2].first_reloc_offset == 0);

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
	test_instantiate();
	test_entry_points();
	test_imports();
	test_prepare();
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
