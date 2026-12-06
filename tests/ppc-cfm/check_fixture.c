/* SPDX-License-Identifier: GPL-3.0-only */
/* Opens the hello fixture of tests/ppc-cfm with libpef the way LaunchCFMApp will (pef_open,
   pef_loader_open, pef_prepare) and checks the container, the one import and the relocated words.
   The expected numbers are written out here from the design table, not taken from fixture.h. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#include "fixture.h"

#define CAP 512
#define GUARD 8
#define CODE_ADDR 0x10000000u
#define DATA_ADDR 0x20000000u
#define WRITE_TVECT 0x5000u  /* what the fake resolver returns for write: the address of its vector */

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

struct fake {
	const char *lib, *sym;
	uint32_t address;
	int lib_calls, sym_calls;
	unsigned class_seen;
};

static int fake_library(void *ctx, const struct pef_import_library *lib)
{
	struct fake *f = ctx;

	f->lib_calls++;
	return strcmp(lib->name, f->lib) == 0;
}

static int fake_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	struct fake *f = ctx;

	f->sym_calls++;
	f->class_seen = sym->symbol_class;
	if (strcmp(lib->name, f->lib) != 0 || strcmp(sym->name, f->sym) != 0)
		return 0;
	*address = f->address;
	return 1;
}

static void test_build(void)
{
	uint8_t b[CAP];

	CHECK("hello is 376 bytes", fixture_build("hello", b, CAP) == 376);
	CHECK("an unknown fixture is refused", fixture_build("no-such-fixture", b, CAP) == 0);
	CHECK("a short buffer is refused", fixture_build("hello", b, 375) == 0);
}

static void test_container(const uint8_t *b, size_t len)
{
	struct pef_container c;
	struct pef_section s;

	CHECK("pef_open", pef_open(b, len, &c) == PEF_OK);
	CHECK("powerpc, 3 sections, 2 instantiated", c.arch == PEF_ARCH_PPC && c.section_count == 3
		&& c.inst_section_count == 2);
	/* GUESS F4: defaultAddress is 0 */
	CHECK("code section", pef_section(&c, 0, &s) == PEF_OK && s.kind == PEF_SECTION_CODE && s.total_size == 96
		&& s.unpacked_size == 96 && s.packed_size == 96 && s.container_offset == 128 && s.alignment == 2
		&& s.default_address == 0);
	CHECK("data section", pef_section(&c, 1, &s) == PEF_OK && s.kind == PEF_SECTION_UNPACKED_DATA
		&& s.total_size == 32 && s.unpacked_size == 32 && s.packed_size == 32 && s.container_offset == 224
		&& s.alignment == 2 && s.default_address == 0);
	CHECK("loader section ends the container", pef_section(&c, 2, &s) == PEF_OK && s.kind == PEF_SECTION_LOADER
		&& s.container_offset == 256 && s.packed_size == 120 && s.container_offset + s.packed_size == len);
	/* GUESS F1: libpef does not validate the share kinds (G3), so the fixture's values are pinned here */
	CHECK("share kinds are process share, 0 for the loader (GUESS F1)", pef_section(&c, 0, &s) == PEF_OK
		&& s.share_kind == PEF_SHARE_PROCESS && pef_section(&c, 1, &s) == PEF_OK && s.share_kind == PEF_SHARE_PROCESS
		&& pef_section(&c, 2, &s) == PEF_OK && s.share_kind == 0);
}

static void test_loader(const uint8_t *b, size_t len)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_import_library lib;
	struct pef_import_symbol sym;

	CHECK("open", pef_open(b, len, &c) == PEF_OK && pef_loader_open(&c, &l) == PEF_OK);
	/* GUESS F3: main is a transition vector in the data section */
	CHECK("main is the data section's first word, no init, no term", l.main_section == 1 && l.main_offset == 0
		&& l.init_section == PEF_NO_SECTION && l.term_section == PEF_NO_SECTION);
	CHECK("one library, one symbol, one relocation section", l.library_count == 1 && l.symbol_count == 1
		&& l.reloc_section_count == 1 && l.exported_symbol_count == 0);
	CHECK("StdCLib, not weak", pef_loader_library(&l, 0, &lib) == PEF_OK && strcmp(lib.name, "StdCLib") == 0
		&& lib.symbol_count == 1 && lib.first_symbol == 0 && !lib.weak && !lib.init_before);
	/* GUESS F2: LaunchCFMApp will ignore library versions (B1a1), so the fixture leaves them 0 */
	CHECK("library versions are 0 (GUESS F2)", lib.old_imp_version == 0 && lib.current_version == 0
		&& c.old_def_version == 0 && c.old_imp_version == 0 && c.current_version == 0);
	CHECK("write, a transition vector, not weak", pef_loader_symbol(&l, 0, &sym) == PEF_OK
		&& strcmp(sym.name, "write") == 0 && sym.symbol_class == PEF_SYMBOL_TVECT && !sym.weak);
}

/* The sections get fixed guest addresses; each host buffer is followed by a guard that must stay intact.
   GUESS F4: defaultAddress is 0 in the fixture, so address - defaultAddress is the address itself. */
static enum pef_status prepare(const uint8_t *b, size_t len, struct fake *f, uint8_t code[96 + GUARD],
	uint8_t data[32 + GUARD], uint32_t *import0, struct pef_entry_points *entries)
{
	struct pef_container c;
	uint8_t *hosts[3];
	struct pef_reloc_section sections[3];
	struct pef_reloc_header headers[3];
	struct pef_prepare_io io;
	enum pef_status st;

	memset(code, 0xAA, 96 + GUARD);
	memset(data, 0xAA, 32 + GUARD);
	memset(sections, 0, sizeof sections);
	hosts[0] = code; hosts[1] = data; hosts[2] = NULL;
	sections[0].address = CODE_ADDR; sections[1].address = DATA_ADDR;
	memset(&io, 0, sizeof io);
	io.hosts = hosts; io.sections = sections; io.headers = headers; io.imports = import0;
	io.import_capacity = 1;
	io.resolver.ctx = f; io.resolver.find_library = fake_library; io.resolver.find_symbol = fake_symbol;
	st = pef_open(b, len, &c);
	if (st == PEF_OK)
		st = pef_prepare(&c, &io);
	*entries = io.entries;
	return st;
}

static int guards_intact(const uint8_t code[96 + GUARD], const uint8_t data[32 + GUARD])
{
	unsigned i;

	for (i = 0; i < GUARD; i++)
		if (code[96 + i] != 0xAA || data[32 + i] != 0xAA)
			return 0;
	return 1;
}

/* main, typed from the design listing (section 4.3 of pef-launchcfmapp-design), apart from fx_hello_code */
static const uint32_t want_code[24] = {
	0x7C0802A6, 0x90010008, 0x9421FFC0, 0x93E1003C, 0x7C5F1378, 0x38600001, 0x8082000C, 0x38A0000F,
	0x81820008, 0x90410014, 0x800C0000, 0x804C0004, 0x7C0903A6, 0x4E800421, 0x80410014, 0x6863000F,
	0x7C02F800, 0x41820008, 0x60630001, 0x83E1003C, 0x38210040, 0x80010008, 0x7C0803A6, 0x4E800020,
};

static void test_prepare(const uint8_t *b, size_t len)
{
	unsigned i;
	struct fake f = { "StdCLib", "write", WRITE_TVECT, 0, 0, 0 };
	uint8_t code[96 + GUARD], data[32 + GUARD];
	uint32_t import0 = 0xFFFFFFFFu;
	struct pef_entry_points e;

	CHECK("pef_prepare", prepare(b, len, &f, code, data, &import0, &e) == PEF_OK);
	CHECK("StdCLib and write were asked for once each, write as a transition vector", f.lib_calls == 1
		&& f.sym_calls == 1 && f.class_seen == PEF_SYMBOL_TVECT);
	CHECK("the import is the resolver's address", import0 == WRITE_TVECT);
	CHECK("main is the transition vector at the start of the data section", e.main.present
		&& e.main.address == DATA_ADDR && !e.init.present && !e.term.present);

	CHECK("tvect word 0 is the code base", be32(data) == CODE_ADDR);
	CHECK("tvect word 1 is the data base, which is r2", be32(data + 4) == DATA_ADDR);
	CHECK("TOC slot 0 is write's vector", be32(data + 8) == WRITE_TVECT);
	CHECK("TOC slot 1 points at the message", be32(data + 12) == DATA_ADDR + 16);
	CHECK("the message", memcmp(data + 16, "hello from PEF\n", 15) == 0 && data[31] == 0);
	CHECK("nothing written past either section", guards_intact(code, data));

	CHECK("code is copied unrelocated", memcmp(code, b + 128, 96) == 0);
	for (i = 0; i < 24; i++)
		if (be32(code + 4 * i) != want_code[i]) {
			printf("FAIL: code word %u is %08X, want %08X\n", i, (unsigned)be32(code + 4 * i), (unsigned)want_code[i]);
			failures++;
		}
	checks++;
}

/* the resolver is consulted for real: a library or symbol it does not know ends preparation */
static void test_resolution_failures(const uint8_t *b, size_t len)
{
	struct fake no_lib = { "OtherLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct fake no_sym = { "StdCLib", "writf", WRITE_TVECT, 0, 0, 0 };
	uint8_t code[96 + GUARD], data[32 + GUARD];
	uint32_t import0;
	struct pef_entry_points e;

	CHECK("a missing library fails", prepare(b, len, &no_lib, code, data, &import0, &e) == PEF_ERR_IMPORT_LIBRARY);
	CHECK("a missing symbol fails", prepare(b, len, &no_sym, code, data, &import0, &e) == PEF_ERR_IMPORT_SYMBOL);
}

int main(void)
{
	uint8_t b[CAP];
	size_t len;

	test_build();
	len = fixture_build("hello", b, CAP);
	if (len == 0) {
		printf("FAIL: fixture_build(hello) returned nothing\n");
		return 1;
	}
	test_container(b, len);
	test_loader(b, len);
	test_prepare(b, len);
	test_resolution_failures(b, len);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
