/* SPDX-License-Identifier: GPL-3.0-only */
/* Opens the fixtures of tests/ppc-cfm with libpef the way LaunchCFMApp will (pef_open,
   pef_loader_open, pef_prepare) and checks the container, the import and the relocated words of hello and
   of each variant (lifecycle, init-fails, missing-lib, missing-sym, weak-lib).
   The expected numbers are written out here from the design table, not taken from fixture.h. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#include "fixture.h"
#include "cfm_initblock.h"  /* its static assertions pin the layout of the fragment initialization block in this build */

#define CAP FX_MAX
#define CODE_MAX 288
#define DATA_MAX 48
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
	CHECK("a buffer under FX_MAX bytes is refused", fixture_build("hello", b, FX_MAX - 1) == 0
		&& fixture_build("hello", b, FX_MAX) == 376);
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
struct mem {
	uint8_t code[CODE_MAX + GUARD], data[DATA_MAX + GUARD];
	uint32_t code_len, data_len;  /* the sections' total sizes, taken from the container */
	uint32_t reloc_count;         /* the number of relocation blocks of section 1, from its relocation header */
};

static enum pef_status prepare(const uint8_t *b, size_t len, struct fake *f, struct mem *m, uint32_t *import0,
	struct pef_entry_points *entries)
{
	struct pef_container c;
	struct pef_section s0, s1;
	uint8_t *hosts[3];
	struct pef_reloc_section sections[3];
	struct pef_reloc_header headers[3];
	struct pef_prepare_io io;
	enum pef_status st;

	memset(m, 0, sizeof *m);
	st = pef_open(b, len, &c);
	if (st != PEF_OK)
		return st;
	if (pef_section(&c, 0, &s0) != PEF_OK || pef_section(&c, 1, &s1) != PEF_OK
		|| s0.total_size > CODE_MAX || s1.total_size > DATA_MAX)
		return PEF_ERR_SECTION_CONTENTS_BOUNDS;
	m->code_len = s0.total_size; m->data_len = s1.total_size;
	memset(m->code, 0xAA, sizeof m->code);
	memset(m->data, 0xAA, sizeof m->data);
	memset(sections, 0, sizeof sections);
	hosts[0] = m->code; hosts[1] = m->data; hosts[2] = NULL;
	sections[0].address = CODE_ADDR; sections[1].address = DATA_ADDR;
	memset(&io, 0, sizeof io);
	io.hosts = hosts; io.sections = sections; io.headers = headers; io.imports = import0;
	io.import_capacity = 1;
	io.resolver.ctx = f; io.resolver.find_library = fake_library; io.resolver.find_symbol = fake_symbol;
	st = pef_prepare(&c, &io);
	m->reloc_count = headers[1].reloc_count;
	*entries = io.entries;
	return st;
}

static int guards_intact(const struct mem *m)
{
	unsigned i;

	for (i = 0; i < GUARD; i++)
		if (m->code[m->code_len + i] != 0xAA || m->data[m->data_len + i] != 0xAA)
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
	struct mem m;
	uint8_t *code = m.code, *data = m.data;
	uint32_t import0 = 0xFFFFFFFFu;
	struct pef_entry_points e;

	CHECK("pef_prepare", prepare(b, len, &f, &m, &import0, &e) == PEF_OK);
	CHECK("three relocation blocks", m.reloc_count == 3);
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
	CHECK("nothing written past either section", guards_intact(&m));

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
	struct mem m;
	uint32_t import0;
	struct pef_entry_points e;

	CHECK("a missing library fails", prepare(b, len, &no_lib, &m, &import0, &e) == PEF_ERR_IMPORT_LIBRARY);
	CHECK("a missing symbol fails", prepare(b, len, &no_sym, &m, &import0, &e) == PEF_ERR_IMPORT_SYMBOL);
}

/* ---- the variants ---- */

/* the section sizes and offsets, written out per fixture */
static int layout(const uint8_t *b, size_t len, uint32_t code_len, uint32_t data_at, uint32_t data_len,
	uint32_t loader_at, uint32_t loader_len)
{
	struct pef_container c;
	struct pef_section s;

	return pef_open(b, len, &c) == PEF_OK && c.section_count == 3 && c.inst_section_count == 2
		&& pef_section(&c, 0, &s) == PEF_OK && s.kind == PEF_SECTION_CODE && s.total_size == code_len
		&& s.packed_size == code_len && s.container_offset == 128
		&& pef_section(&c, 1, &s) == PEF_OK && s.kind == PEF_SECTION_UNPACKED_DATA && s.total_size == data_len
		&& s.packed_size == data_len && s.container_offset == data_at
		&& pef_section(&c, 2, &s) == PEF_OK && s.kind == PEF_SECTION_LOADER && s.packed_size == loader_len
		&& s.container_offset == loader_at && loader_at + loader_len == len;
}

/* the one import: library lib (weak or not), symbol sym, a transition vector, not weak */
static int one_import(const uint8_t *b, size_t len, const char *lib, int weak, const char *sym)
{
	struct pef_container c;
	struct pef_loader l;
	struct pef_import_library il;
	struct pef_import_symbol is;

	return pef_open(b, len, &c) == PEF_OK && pef_loader_open(&c, &l) == PEF_OK && l.library_count == 1
		&& l.symbol_count == 1 && pef_loader_library(&l, 0, &il) == PEF_OK && strcmp(il.name, lib) == 0
		&& il.weak == weak && !il.init_before && il.symbol_count == 1 && il.first_symbol == 0
		&& pef_loader_symbol(&l, 0, &is) == PEF_OK && strcmp(is.name, sym) == 0
		&& is.symbol_class == PEF_SYMBOL_TVECT && !is.weak;
}

/* the words of m->code from word first on are want */
static int code_is(const struct mem *m, unsigned first, const uint32_t *want, unsigned words)
{
	unsigned i;

	for (i = 0; i < words; i++)
		if (be32(m->code + 4 * (first + i)) != want[i])
			return 0;
	return 1;
}

static void test_missing_lib(void)
{
	uint8_t b[CAP];
	size_t len = fixture_build("missing-lib", b, CAP);
	struct fake std = { "StdCLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct fake other = { "NoSuchLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct mem m;
	uint32_t import0 = 0xFFFFFFFFu;
	struct pef_entry_points e;

	CHECK("missing-lib is 376 bytes laid out like hello", len == 376 && layout(b, len, 96, 224, 32, 256, 120));
	CHECK("imports write from NoSuchLib, not weak", one_import(b, len, "NoSuchLib", 0, "write"));
	CHECK("StdCLib alone does not satisfy it: PEF_ERR_IMPORT_LIBRARY, no symbol is asked for",
		prepare(b, len, &std, &m, &import0, &e) == PEF_ERR_IMPORT_LIBRARY && std.lib_calls == 1
		&& std.sym_calls == 0);
	CHECK("a resolver that has NoSuchLib prepares it", prepare(b, len, &other, &m, &import0, &e) == PEF_OK
		&& import0 == WRITE_TVECT && be32(m.data + 8) == WRITE_TVECT && m.reloc_count == 3);
}

static void test_missing_sym(void)
{
	uint8_t b[CAP];
	size_t len = fixture_build("missing-sym", b, CAP);
	struct fake write = { "StdCLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct fake nosuch = { "StdCLib", "nosuch", WRITE_TVECT, 0, 0, 0 };
	struct mem m;
	uint32_t import0 = 0xFFFFFFFFu;
	struct pef_entry_points e;

	CHECK("missing-sym is 376 bytes laid out like hello", len == 376 && layout(b, len, 96, 224, 32, 256, 120));
	CHECK("imports nosuch from StdCLib, not weak", one_import(b, len, "StdCLib", 0, "nosuch"));
	CHECK("the library is found, the symbol is not: PEF_ERR_IMPORT_SYMBOL",
		prepare(b, len, &write, &m, &import0, &e) == PEF_ERR_IMPORT_SYMBOL && write.lib_calls == 1
		&& write.sym_calls == 1 && write.class_seen == PEF_SYMBOL_TVECT);
	CHECK("a resolver that has nosuch prepares it", prepare(b, len, &nosuch, &m, &import0, &e) == PEF_OK
		&& import0 == WRITE_TVECT && m.reloc_count == 3);
}

/* names that do not fit the 16-byte string table are refused; names that fill it exactly are not */
static void test_names_room(void)
{
	uint8_t ld[FX_MAX];

	memset(ld, 0xAA, sizeof ld);
	CHECK("16 bytes of names fit", fx_names(ld, 104, "NoSuchLib", "write") == 1);
	CHECK("17 bytes of names are refused", fx_names(ld, 104, "NoSuchLib", "writes") == 0);
	CHECK("a long library name is refused", fx_names(ld, 104, "AVeryLongLibraryName", "w") == 0);
	CHECK("a refusal writes nothing", ld[104 + 16] == 0xAA && ld[104] == 'N');
}

/* main is lwz r12,8(r2); cmpwi r12,0; li r3,0; beq .+8; li r3,1; blr, then nops (the 96-byte section is kept) */
static void test_weak_lib(void)
{
	static const uint32_t want[24] = { 0x81820008, 0x2C0C0000, 0x38600000, 0x41820008, 0x38600001, 0x4E800020,
		0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000,
		0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000,
		0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000, 0x60000000 };
	uint8_t b[CAP];
	size_t len = fixture_build("weak-lib", b, CAP);
	struct fake f = { "StdCLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct mem m;
	uint32_t import0 = 0xFFFFFFFFu;
	struct pef_entry_points e;

	CHECK("weak-lib is 376 bytes laid out like hello", len == 376 && layout(b, len, 96, 224, 32, 256, 120));
	CHECK("imports write from the weak library NoSuchLib", one_import(b, len, "NoSuchLib", 1, "write"));
	CHECK("a missing weak library is not an error", prepare(b, len, &f, &m, &import0, &e) == PEF_OK);
	CHECK("the library was asked for, none of its symbols were", f.lib_calls == 1 && f.sym_calls == 0);
	CHECK("the import is 0 and the TOC slot stays 0", import0 == 0 && be32(m.data + 8) == 0);
	CHECK("three relocation blocks, and the other relocations still apply", m.reloc_count == 3 && be32(m.data) == CODE_ADDR && be32(m.data + 4) == DATA_ADDR
		&& be32(m.data + 12) == DATA_ADDR + 16 && e.main.present && e.main.address == DATA_ADDR);
	CHECK("main tests the slot and calls nothing", code_is(&m, 0, want, 24) && guards_intact(&m));
}

/* lifecycle: code is main, init, term (96 bytes each), data is three vectors, the write slot, three message
   slots and the messages "M\n", "I\n", "T\n". Each routine is hello's main with these words changed: 6 is
   lwz r4,slot(r2), 7 is li r5,2, 8 is lwz r12,24(r2), 15 is xori r3,r3,2. init-fails replaces init's code
   with li r3,1; blr; nops. GUESS F5 */
static void test_lifecycle(const char *name, int init_fails)
{
	static const uint32_t lwz_r4[3] = { 0x8082001C, 0x80820020, 0x80820024 };  /* 28, 32, 36 (r2) */
	static const uint32_t fails[2] = { 0x38600001, 0x4E800020 };
	uint8_t b[CAP];
	size_t len = fixture_build(name, b, CAP);
	struct pef_container c;
	struct pef_loader l;
	struct fake f = { "StdCLib", "write", WRITE_TVECT, 0, 0, 0 };
	struct mem m;
	uint32_t import0 = 0xFFFFFFFFu, want[24];
	struct pef_entry_points e;
	unsigned r, i;

	CHECK("592 bytes: code 288 at 128, data 48 at 416, loader 128 at 464", len == 592
		&& layout(b, len, 288, 416, 48, 464, 128));
	CHECK("imports write from StdCLib", one_import(b, len, "StdCLib", 0, "write"));
	CHECK("main, init and term are the three vectors of section 1", pef_open(b, len, &c) == PEF_OK
		&& pef_loader_open(&c, &l) == PEF_OK && l.main_section == 1 && l.main_offset == 0
		&& l.init_section == 1 && l.init_offset == 8 && l.term_section == 1 && l.term_offset == 16);
	CHECK("pef_prepare", prepare(b, len, &f, &m, &import0, &e) == PEF_OK);
	CHECK("five relocation blocks", m.reloc_count == 5);
	CHECK("write was asked for once", f.lib_calls == 1 && f.sym_calls == 1 && import0 == WRITE_TVECT);
	CHECK("the entry points are the vectors at +0, +8, +16", e.main.present && e.main.address == DATA_ADDR
		&& e.init.present && e.init.address == DATA_ADDR + 8 && e.term.present && e.term.address == DATA_ADDR + 16);
	CHECK("vector words are the code base plus 0, 96, 192 and the data base", be32(m.data) == CODE_ADDR
		&& be32(m.data + 4) == DATA_ADDR && be32(m.data + 8) == CODE_ADDR + 96 && be32(m.data + 12) == DATA_ADDR
		&& be32(m.data + 16) == CODE_ADDR + 192 && be32(m.data + 20) == DATA_ADDR);
	CHECK("slot 24 is write's vector, slots 28, 32, 36 point at the messages", be32(m.data + 24) == WRITE_TVECT
		&& be32(m.data + 28) == DATA_ADDR + 40 && be32(m.data + 32) == DATA_ADDR + 42
		&& be32(m.data + 36) == DATA_ADDR + 44);
	CHECK("messages", memcmp(m.data + 40, "M\nI\nT\n", 6) == 0 && m.data[46] == 0 && m.data[47] == 0);
	CHECK("nothing written past either section", guards_intact(&m));
	for (r = 0; r < 3; r++) {
		memcpy(want, want_code, sizeof want);
		want[6] = lwz_r4[r]; want[7] = 0x38A00002; want[8] = 0x81820018; want[15] = 0x68630002;
		if (init_fails && r == 1)
			for (i = 0; i < 24; i++)
				want[i] = i < 2 ? fails[i] : 0x60000000;
		CHECK(r == 0 ? "main routine words" : r == 1 ? "init routine words" : "term routine words",
			code_is(&m, 24 * r, want, 24));
	}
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
	test_missing_lib();
	test_missing_sym();
	test_weak_lib();
	test_names_room();
	test_lifecycle("lifecycle", 0);
	test_lifecycle("init-fails", 1);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
