/* SPDX-License-Identifier: GPL-3.0-only */
/* A CFM-68K shared library built byte by byte from "Mac OS Runtime Architectures" ch. 8 and 9
   (RT 8-5, 8-17, 8-24 to 8-27, 9-3, 9-11 to 9-13; src/libpef/CFM68K.md sections 6 and 8), prepared through
   libpef. The 68k instruction words in the code section are our own, written for this test and never run
   here; the table of what each byte is, is below. Nothing in the fixture comes from a real binary. */
#include <pef/pef.h>

#include <stdio.h>
#include <string.h>

#include "pef_internal.h"

/* sections: 0 code (20 bytes, the only code section), 1 pattern-initialized data (the A5 world: 0x68 bytes
   unpacked, 0x70 in memory, RT 9-11: MakeFlat compresses it, CFM68K.md CG19), 2 loader; no debug section */
#define NSEC 3
#define CODE_AT 128
#define CODE_LEN 20
#define DATA_AT (CODE_AT + CODE_LEN)
#define DATA_UNPACKED 0x68
#define DATA_TOTAL 0x70
#define JT_ENTRY 0x40    /* A5 + 32: the 32 bytes above A5 are zero, as RT Figure 9-2 draws it for an application */
#define DATA_PACKED (4 + (DATA_UNPACKED - JT_ENTRY))  /* zero run, then a block copy of the rest */
#define LOADER_AT (DATA_AT + DATA_PACKED)

#define LIB_TABLE PEF_LOADER_HEADER_SIZE
#define SYM_TABLE (LIB_TABLE + PEF_IMPORTED_LIBRARY_SIZE)
#define RH_TABLE (SYM_TABLE + PEF_IMPORTED_SYMBOL_SIZE)
#define RELOC_AREA (RH_TABLE + PEF_RELOC_HEADER_SIZE)
#define RELOC_BLOCKS 5
#define STRINGS (RELOC_AREA + 12)  /* the relocation area is padded to 12 bytes */
#define STRTAB_LEN 32
#define HASH_AT (STRINGS + STRTAB_LEN)
#define KEY_AT (HASH_AT + PEF_EXPORT_HASH_ENTRY_SIZE)
#define EXPSYM_AT (KEY_AT + PEF_EXPORT_KEY_SIZE)
#define LOADER_LEN (EXPSYM_AT + PEF_EXPORTED_SYMBOL_SIZE)
#define LEN (LOADER_AT + LOADER_LEN)
enum { N_LIB = 0, N_OTHER = 9, N_ADD = 23 };

/* Data section (the A5 world) offsets: a flattened jump table entry (RT Figure 9-6: unused word, $4EF9, then the
   offset of the routine in the code section) and the vectors (Figure 9-8) */
#define A5_OFF 0x20      /* build-time A5 offset: not the start of the section (CFM68K.md CG9) */
#define VEC_ADD 0x48     /* 8-byte {code, A5} vectors, library kind (RT 9-7) */
#define VEC_INIT 0x50
#define VEC_TERM 0x58
#define IMPORT_PTR 0x60  /* a pointer in the library's data that starts as 0 and gets an imported vector */
#define SELF_PTR 0x64    /* a pointer to a datum of this section: starts as an offset */

#define CODE_BASE 0x00100000u
#define DATA_BASE 0x00200000u
#define OTHER_VECTOR 0x00300040u

/* Our own 68020 code. Offset 0: the external entry of add_one (CFM68K.md section 4, RT 2-13): MOVE.L (A1),A5
   (2A51), then the internal entry MOVE.L 4(A7),D0 (202F 0004), ADDQ.L #1,D0 (5280), RTD #4 (4E74 0004).
   Offset 12 init and 16 term: MOVE.L (A1),A5 (2A51), RTS (4E75). */
static const uint8_t code_bytes[CODE_LEN] = {
	0x2A, 0x51, 0x20, 0x2F, 0x00, 0x04, 0x52, 0x80, 0x4E, 0x74, 0x00, 0x04,
	0x2A, 0x51, 0x4E, 0x75,
	0x2A, 0x51, 0x4E, 0x75,
};
#define INIT_CODE 12
#define TERM_CODE 16

static const char strtab[] = "OtherLib\0other_routine\0add_one\0";  /* 32 bytes with the final NUL */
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

/* The container: architecture m68k, no main, init at VEC_INIT and term at VEC_TERM of section 1, one imported
   library with one routine, one export (add_one, a tvector at VEC_ADD of section 1), and these relocations
   of section 1 (Listing 8-6; sectionC and sectionD start as sections 0 and 1, Table 8-4):
     RelocIncrPosition 0x44      0x8043: relocAddress 0x44, the offset long of the jump table entry
     RelocBySectC 1              0x4000: += code base
     RelocTVector8 3             0x4602: the three vectors, {+code base, +data base}, relocAddress 0x60
     RelocSmByImport 0           0x6000: IMPORT_PTR += import 0
     RelocBySectD 1              0x4200: SELF_PTR += data base */
static void build(uint8_t *b)
{
	uint8_t *l, *d;

	memset(b, 0, LEN);
	memcpy(b, "Joy!peffm68k", 12);
	put32(b + 12, 1);
	put16(b + 32, NSEC);
	put16(b + 34, 2);
	set_section(b, 0, CODE_LEN, CODE_LEN, CODE_LEN, CODE_AT, PEF_SECTION_CODE);
	set_section(b, 1, DATA_TOTAL, DATA_UNPACKED, DATA_PACKED, DATA_AT, PEF_SECTION_PATTERN_DATA);
	set_section(b, 2, 0, 0, LOADER_LEN, LOADER_AT, PEF_SECTION_LOADER);
	memcpy(b + CODE_AT, code_bytes, CODE_LEN);

	/* pattern data: zero JT_ENTRY bytes (a count field of 0 takes the count from the next byte), then copy
	   the rest of the image, which is built in place after the four instruction bytes */
	d = b + DATA_AT;
	d[0] = 0x00; d[1] = JT_ENTRY; d[2] = 0x20; d[3] = DATA_UNPACKED - JT_ENTRY;
	d += 4 - JT_ENTRY;  /* now d[offset] addresses the unpacked image for offsets from JT_ENTRY on */
	put16(d + JT_ENTRY + 2, 0x4EF9);
	put32(d + JT_ENTRY + 4, 0);  /* add_one is at offset 0 of the code section */
	put32(d + VEC_ADD, 0);              put32(d + VEC_ADD + 4, A5_OFF);
	put32(d + VEC_INIT, INIT_CODE);     put32(d + VEC_INIT + 4, A5_OFF);
	put32(d + VEC_TERM, TERM_CODE);     put32(d + VEC_TERM + 4, A5_OFF);
	put32(d + SELF_PTR, IMPORT_PTR);

	l = ld(b);
	put32(l + 0, (uint32_t)PEF_NO_SECTION);
	put32(l + 8, 1); put32(l + 12, VEC_INIT);
	put32(l + 16, 1); put32(l + 20, VEC_TERM);
	put32(l + 24, 1);                                  /* one library */
	put32(l + 28, 1);                                  /* one imported symbol */
	put32(l + 32, 1); put32(l + 36, RELOC_AREA);       /* one relocation header */
	put32(l + 40, STRINGS);
	put32(l + 44, HASH_AT); put32(l + 48, 0); put32(l + 52, 1);  /* one slot, one export */
	put32(l + LIB_TABLE, N_LIB); put32(l + LIB_TABLE + 12, 1); put32(l + LIB_TABLE + 16, 0);
	put32(l + SYM_TABLE, ((uint32_t)PEF_SYMBOL_TVECT << 24) | N_OTHER);
	put16(l + RH_TABLE, 1); put32(l + RH_TABLE + 4, RELOC_BLOCKS); put32(l + RH_TABLE + 8, 0);
	put16(l + RELOC_AREA, 0x8043);
	put16(l + RELOC_AREA + 2, 0x4000);
	put16(l + RELOC_AREA + 4, 0x4602);
	put16(l + RELOC_AREA + 6, 0x6000);
	put16(l + RELOC_AREA + 8, 0x4200);
	memcpy(l + STRINGS, strtab, sizeof strtab);
	put32(l + HASH_AT, 1u << 18);  /* a chain of 1 starting at export 0 */
	put32(l + KEY_AT, pef_hash_word("add_one", 7));
	put32(l + EXPSYM_AT, ((uint32_t)PEF_SYMBOL_TVECT << 24) | N_ADD);
	put32(l + EXPSYM_AT + 4, VEC_ADD);
	put16(l + EXPSYM_AT + 8, 1);
}

static int find_library(void *ctx, const struct pef_import_library *lib)
{
	(void)ctx;
	return strcmp(lib->name, "OtherLib") == 0;
}

static int find_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	(void)ctx; (void)lib;
	if (strcmp(sym->name, "other_routine") != 0 || sym->symbol_class != PEF_SYMBOL_TVECT)
		return 0;
	*address = OTHER_VECTOR;
	return 1;
}

struct prepared {
	struct pef_container c;
	uint8_t code[CODE_LEN];
	uint8_t data[DATA_TOTAL];
	uint8_t *hosts[NSEC];
	struct pef_reloc_section sections[NSEC];
	struct pef_reloc_header headers[NSEC];
	uint32_t imports[1];
	struct pef_prepare_io io;
};

static enum pef_status prepare(const uint8_t *b, struct prepared *p)
{
	enum pef_status st = pef_open(b, LEN, &p->c);

	if (st != PEF_OK)
		return st;
	memset(p->code, 0xAA, sizeof p->code);
	memset(p->data, 0xAA, sizeof p->data);
	p->hosts[0] = p->code; p->hosts[1] = p->data; p->hosts[2] = NULL;
	memset(p->sections, 0, sizeof p->sections);
	p->sections[0].address = CODE_BASE;
	p->sections[1].address = DATA_BASE;
	memset(&p->io, 0, sizeof p->io);
	p->io.hosts = p->hosts;
	p->io.sections = p->sections;
	p->io.headers = p->headers;
	p->io.imports = p->imports;
	p->io.import_capacity = 1;
	p->io.resolver.find_library = find_library;
	p->io.resolver.find_symbol = find_symbol;
	return pef_prepare(&p->c, &p->io);
}

static uint32_t word(const struct prepared *p, uint32_t data_offset)
{
	return pef_be32(p->data + data_offset);
}

static void test_prepare(void)
{
	static uint8_t b[LEN];
	static struct prepared p;
	struct pef_loader l;
	struct pef_export e;
	uint32_t a5;
	enum pef_status st;

	build(b);
	st = prepare(b, &p);
	CHECK_STATUS("prepare", st, PEF_OK);
	if (st != PEF_OK)
		return;  /* the entries and buffers below mean nothing */
	CHECK("m68k container", p.c.arch == PEF_ARCH_M68K);
	CHECK("code is copied as is", memcmp(p.code, code_bytes, CODE_LEN) == 0);
	CHECK("zero-filled tail of the data section", p.data[DATA_UNPACKED] == 0 && p.data[DATA_TOTAL - 1] == 0);
	/* hand-computed: every relocated word is its offset plus the base of the section it names */
	CHECK("jump table entry: only the offset long is relocated", pef_be16(p.data + JT_ENTRY) == 0
		&& pef_be16(p.data + JT_ENTRY + 2) == 0x4EF9 && word(&p, JT_ENTRY + 4) == CODE_BASE + 0);
	CHECK("vector add_one", word(&p, VEC_ADD) == CODE_BASE + 0 && word(&p, VEC_ADD + 4) == DATA_BASE + A5_OFF);
	CHECK("vector init", word(&p, VEC_INIT) == CODE_BASE + INIT_CODE && word(&p, VEC_INIT + 4) == DATA_BASE + A5_OFF);
	CHECK("vector term", word(&p, VEC_TERM) == CODE_BASE + TERM_CODE && word(&p, VEC_TERM + 4) == DATA_BASE + A5_OFF);
	CHECK("import pointer gets the imported vector", word(&p, IMPORT_PTR) == OTHER_VECTOR);
	CHECK("self pointer gets the data base", word(&p, SELF_PTR) == DATA_BASE + IMPORT_PTR);
	CHECK("words outside the relocations are untouched", word(&p, 0) == 0 && word(&p, 0x3C) == 0);

	/* entry points: addresses of the vectors, which are 8 bytes for a library (RT 9-7) */
	CHECK("no main", !p.io.entries.main.present);
	CHECK("init is the vector", p.io.entries.init.present && p.io.entries.init.address == DATA_BASE + VEC_INIT);
	CHECK("term is the vector", p.io.entries.term.present && p.io.entries.term.address == DATA_BASE + VEC_TERM);
	/* the vector an entry names holds {code, A5}: A5 is not the start of the section (CG9) */
	a5 = word(&p, p.io.entries.init.address - DATA_BASE + 4);
	CHECK("init vector A5", a5 == DATA_BASE + A5_OFF && a5 != DATA_BASE);

	CHECK_STATUS("loader", pef_loader_open(&p.c, &l), PEF_OK);
	CHECK_STATUS("exports", pef_exports_check(&l), PEF_OK);
	CHECK_STATUS("find add_one", pef_find_export(&l, "add_one", 7, &e), PEF_OK);
	CHECK("add_one is a tvector in section 1", e.kind == PEF_EXPORT_IN_SECTION && e.section == 1
		&& e.symbol_class == PEF_SYMBOL_TVECT && e.value == VEC_ADD);
	CHECK("the exported vector holds the routine and its A5", word(&p, e.value) == CODE_BASE
		&& word(&p, e.value + 4) == DATA_BASE + A5_OFF);
	CHECK_STATUS("no such export", pef_find_export(&l, "add_two", 7, &e), PEF_ERR_NOT_FOUND);
}

static void test_prepare_failures(void)
{
	static uint8_t b[LEN];
	static struct prepared p;
	enum pef_status st;

	build(b);
	memcpy(b + 8, "pwpc", 4);
	st = prepare(b, &p);
	CHECK_STATUS("the same bytes as pwpc prepare the same", st, PEF_OK);
	if (st != PEF_OK)
		return;
	CHECK("pwpc tag", p.c.arch == PEF_ARCH_PPC && word(&p, VEC_ADD + 4) == DATA_BASE + A5_OFF);

	build(b);
	put32(ld(b) + SYM_TABLE, ((uint32_t)PEF_SYMBOL_TVECT << 24) | N_ADD);  /* a name the importer cannot find */
	CHECK_STATUS("an unresolved import is refused", prepare(b, &p), PEF_ERR_IMPORT_SYMBOL);
}

/* RelocTVector12 (Table 8-5) on 12-byte items, the size of an application vector (RT 9-6, CFM68K.md 7.3):
   it adds the code section base to the first word and the data base to the second and leaves the third
   (segment number and word offset) alone. Whether an application's container relocates its vectors this way
   is CG22, open. Reached through pef_relocate, which has no architecture. */
static void test_app_vector(void)
{
	static const uint8_t reloc[] = { 0x44, 0x01 };  /* RelocTVector12, run of 2 */
	struct pef_reloc_section s[2] = { { CODE_BASE, 0, 1 }, { DATA_BASE, 0, 1 } };
	struct pef_reloc_ctx ctx = { s, 2, NULL, 0 };
	uint8_t v[24];

	memset(v, 0, sizeof v);
	put32(v, 0x10); put32(v + 4, 0x20); put32(v + 8, 0x00200012);
	put32(v + 12, 0x30); put32(v + 16, 0x20); put32(v + 20, 0x00300034);
	CHECK_STATUS("app vectors", pef_relocate(v, sizeof v, reloc, 1, &ctx), PEF_OK);
	CHECK("vector 0", pef_be32(v) == CODE_BASE + 0x10 && pef_be32(v + 4) == DATA_BASE + 0x20
		&& pef_be32(v + 8) == 0x00200012);
	CHECK("vector 1 is 12 bytes on", pef_be32(v + 12) == CODE_BASE + 0x30 && pef_be32(v + 16) == DATA_BASE + 0x20
		&& pef_be32(v + 20) == 0x00300034);
}

/* The 'rseg' 0 descriptor of an application (RT 9-8, 9-9; CFM68K.md 7.6, CG7, CG8): the PEF header's field
   order with 'rseg' where tag2 holds 'peff', and a nonzero word at $24 where PEF has reservedA. */
static void build_rseg0(uint8_t *b, uint32_t memory_address)
{
	memset(b, 0, 0x38);
	memcpy(b, "Joy!rsegm68k", 12);
	put32(b + 0x0C, 1);
	put16(b + 0x20, NSEC);   /* a copy of the rseg 1 container's section counts (RT 9-9, Figure 9-5) */
	put16(b + 0x22, 2);
	put32(b + 0x24, memory_address);
	put16(b + 0x30, 1);      /* secondary resource ID: the rseg 1 container */
	put16(b + 0x32, 5);      /* last valid CODE resource */
	put32(b + 0x34, 0x100);  /* below-A5 size */
}

static void test_rseg(void)
{
	uint8_t b[0x38];
	struct pef_container c;

	build_rseg0(b, 0);
	CHECK_STATUS("rseg 0 is not a container", pef_open(b, sizeof b, &c), PEF_ERR_BAD_TAG2);
	build_rseg0(b, 0x1234);
	CHECK_STATUS("rseg 0 with a memory address is not a container", pef_open(b, sizeof b, &c), PEF_ERR_BAD_TAG2);
	/* with 'peff' in tag2, the 3 sections it claims need a section table that a 0x38-byte descriptor lacks */
	build_rseg0(b, 0);
	memcpy(b + 4, "peff", 4);
	CHECK_STATUS("rseg 0 with tag2 'peff' has no section table", pef_open(b, sizeof b, &c),
		PEF_ERR_SECTION_TABLE_BOUNDS);
	build_rseg0(b, 0x1234);
	memcpy(b + 4, "peff", 4);
	CHECK_STATUS("a memory address is what reservedA refuses", pef_open(b, sizeof b, &c), PEF_ERR_RESERVED_NONZERO);
}

static void test_loud_refusals(void)
{
	static uint8_t b[LEN];
	struct pef_container c;
	static const char *const tags[] = { "M68K", "m68K", "mc68", "68k ", "pwpC", "ppc ", "m68\0" };
	unsigned i;

	for (i = 0; i < sizeof tags / sizeof tags[0]; i++) {
		build(b);
		memcpy(b + 8, tags[i], 4);
		CHECK_STATUS("unknown architecture tag", pef_open(b, LEN, &c), PEF_ERR_BAD_ARCHITECTURE);
	}
	build(b);
	memcpy(b + 4, "rseg", 4);
	CHECK_STATUS("rseg tag in a full container", pef_open(b, LEN, &c), PEF_ERR_BAD_TAG2);
}

int main(void)
{
	test_prepare();
	test_prepare_failures();
	test_app_vector();
	test_rseg();
	test_loud_refusals();
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
