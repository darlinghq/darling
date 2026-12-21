/* SPDX-License-Identifier: GPL-3.0-only */
/* libpef round trip of the CFM-68K application fixture: the container check_structure.py extracted (rseg 1) goes through
   pef_open and pef_prepare, and the prepared A5 world is compared with values computed here from cfm68k.inc (layout.h,
   made from it by common/incparse.py). Nothing is run: the model %_segLoader and the segments are 68k code. The fixture's
   own choices where "Mac OS Runtime Architectures" is silent are GUESS rows CF1 to CF16 in README.md; the entry the loader
   reports for main is CG20 (a 12-byte vector), the vector relocation is RelocTVector12 (CG22).

   usage: roundtrip CONTAINER.bin RSEG0.bin
   Prints only failures; exit 1 if any check fails. */
#define _GNU_SOURCE  /* memmem */
#include <pef/pef.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "layout.h"

#define CODE_BASE 0x00100000u
#define DATA_BASE 0x00200000u
#define STUB_VECTOR 0x00400000u  /* where the resolver says CallUniversalProc's vector is */
#define STUB_VECTOR_NG 0x00400010u  /* and NewGestalt's */
#define STUB_VECTOR_REG 0x00400020u  /* and the five AppearanceLib ones */
#define STUB_VECTOR_STWB 0x00400030u
#define STUB_VECTOR_MBH 0x00400040u
#define STUB_VECTOR_ITIC 0x00400050u
#define STUB_VECTOR_FRECT 0x00400060u
#define STUB_VECTOR_NVER 0x00400070u  /* and the three NavigationLib ones */
#define STUB_VECTOR_NOPT 0x00400080u
#define STUB_VECTOR_NDISP 0x00400090u

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

static uint8_t *slurp(const char *path, size_t *len)
{
	FILE *f = fopen(path, "rb");
	uint8_t *b;
	long n;

	if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) < 0 || fseek(f, 0, SEEK_SET)) {
		fprintf(stderr, "roundtrip: cannot read %s\n", path);
		exit(2);
	}
	b = malloc((size_t)n + 1);
	if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) {
		fprintf(stderr, "roundtrip: cannot read %s\n", path);
		exit(2);
	}
	fclose(f);
	*len = (size_t)n;
	return b;
}

static int find_library(void *ctx, const struct pef_import_library *lib)
{
	(void)ctx;
	return strcmp(lib->name, "InterfaceLib") == 0 || strcmp(lib->name, "AppearanceLib") == 0 || strcmp(lib->name, "NavigationLib") == 0;
}

static int find_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	(void)ctx;
	if (sym->symbol_class != PEF_SYMBOL_TVECT)
		return 0;
	if (strcmp(lib->name, "InterfaceLib") == 0 && strcmp(sym->name, "CallUniversalProc") == 0)
		*address = STUB_VECTOR;
	else if (strcmp(lib->name, "InterfaceLib") == 0 && strcmp(sym->name, "NewGestalt") == 0)
		*address = STUB_VECTOR_NG;
	else if (strcmp(lib->name, "AppearanceLib") == 0 && strcmp(sym->name, "RegisterAppearanceClient") == 0)
		*address = STUB_VECTOR_REG;
	else if (strcmp(lib->name, "AppearanceLib") == 0 && strcmp(sym->name, "SetThemeWindowBackground") == 0)
		*address = STUB_VECTOR_STWB;
	else if (strcmp(lib->name, "AppearanceLib") == 0 && strcmp(sym->name, "GetThemeMenuBarHeight") == 0)
		*address = STUB_VECTOR_MBH;
	else if (strcmp(lib->name, "AppearanceLib") == 0 && strcmp(sym->name, "IsThemeInColor") == 0)
		*address = STUB_VECTOR_ITIC;
	else if (strcmp(lib->name, "AppearanceLib") == 0 && strcmp(sym->name, "DrawThemeFocusRect") == 0)
		*address = STUB_VECTOR_FRECT;
	else if (strcmp(lib->name, "NavigationLib") == 0 && strcmp(sym->name, "NavLibraryVersion") == 0)
		*address = STUB_VECTOR_NVER;
	else if (strcmp(lib->name, "NavigationLib") == 0 && strcmp(sym->name, "NavGetDefaultDialogOptions") == 0)
		*address = STUB_VECTOR_NOPT;
	else if (strcmp(lib->name, "NavigationLib") == 0 && strcmp(sym->name, "NavDisposeReply") == 0)
		*address = STUB_VECTOR_NDISP;
	else
		return 0;
	return 1;
}

struct prepared {
	struct pef_container c;
	uint8_t *code, *data;
	uint8_t *hosts[3];
	struct pef_reloc_section sections[3];
	struct pef_reloc_header headers[3];
	uint32_t imports[10];
	struct pef_prepare_io io;
};

static enum pef_status prepare(const uint8_t *b, size_t len, struct prepared *p)
{
	enum pef_status st = pef_open(b, len, &p->c);
	struct pef_section s;

	if (st != PEF_OK)
		return st;
	if ((st = pef_section(&p->c, 0, &s)) != PEF_OK)
		return st;
	p->code = malloc(s.total_size);
	memset(p->code, 0xAA, s.total_size);  /* 0xAA: a byte the preparation must overwrite */
	if ((st = pef_section(&p->c, 1, &s)) != PEF_OK)
		return st;
	p->data = malloc(s.total_size);
	memset(p->data, 0xAA, s.total_size);
	p->hosts[0] = p->code; p->hosts[1] = p->data; p->hosts[2] = NULL;
	memset(p->sections, 0, sizeof p->sections);
	p->sections[0].address = CODE_BASE;
	p->sections[1].address = DATA_BASE;
	memset(&p->io, 0, sizeof p->io);
	p->io.hosts = p->hosts;
	p->io.sections = p->sections;
	p->io.headers = p->headers;
	p->io.imports = p->imports;
	p->io.import_capacity = 10;
	p->io.resolver.find_library = find_library;
	p->io.resolver.find_symbol = find_symbol;
	return pef_prepare(&p->c, &p->io);
}

static uint32_t at(const struct prepared *p, uint32_t a5_offset)
{
	const uint8_t *q = p->data + A5_OFF + a5_offset;

	return (uint32_t)q[0] << 24 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 8 | q[3];
}

static uint32_t at16(const struct prepared *p, uint32_t a5_offset)
{
	const uint8_t *q = p->data + A5_OFF + a5_offset;

	return (uint32_t)q[0] << 8 | q[1];
}

/* A vector as RT Figure 9-3 draws it, prepared and before its segment loads: {%_segLoader address or the init
   routine's address, A5 address, segment number and word offset}. */
static int vector_is(const struct prepared *p, uint32_t vec, uint32_t code_offset, uint32_t third)
{
	return at(p, vec) == CODE_BASE + code_offset && at(p, vec + 4) == DATA_BASE + A5_OFF && at(p, vec + 8) == third;
}

static void test_prepare(const uint8_t *b, size_t len)
{
	static struct prepared p;
	struct pef_loader l;
	enum pef_status st = prepare(b, len, &p);
	uint32_t i;

	CHECK("prepare", st == PEF_OK);
	if (st != PEF_OK) {
		printf("  pef_prepare: %s\n", pef_status_string(st));
		return;  /* the buffers below mean nothing */
	}
	CHECK("m68k container", p.c.arch == PEF_ARCH_M68K);
	CHECK("three sections, two loadable", p.c.section_count == 3 && p.c.inst_section_count == 2);

	/* the vectors, hand computed: code base plus the code offset, data base plus the A5 offset, third long as built */
	CHECK("vector main", vector_is(&p, VEC_MAIN, SEGLOADER_OFF, 1 * SEGNO_UNIT + SEG1_MAIN_W));
	CHECK("vector callback", vector_is(&p, VEC_CB, SEGLOADER_OFF, 1 * SEGNO_UNIT + SEG1_CB_W));
	CHECK("vector selector function", vector_is(&p, VEC_GN, SEGLOADER_OFF, 1 * SEGNO_UNIT + SEG1_GN_W));
	CHECK("vector triple", vector_is(&p, VEC_TRIPLE, SEGLOADER_OFF, 2 * SEGNO_UNIT + SEG2_TRIPLE_W));
	CHECK("vector init", vector_is(&p, VEC_INIT, INSTALL_OFF, 0));
	CHECK("A5 is not the section start", DATA_BASE + A5_OFF != DATA_BASE);

	/* the imported pointer gets the address the resolver gave, the descriptor's routine is the callback's vector */
	CHECK("imported pointer CallUniversalProc", at(&p, G_IMPORT_CUP) == STUB_VECTOR);
	CHECK("imported pointer NewGestalt", at(&p, G_IMPORT_NG) == STUB_VECTOR_NG);
	CHECK("imported pointer RegisterAppearanceClient", at(&p, G_IMPORT_REG) == STUB_VECTOR_REG);
	CHECK("imported pointer SetThemeWindowBackground", at(&p, G_IMPORT_STWB) == STUB_VECTOR_STWB);
	CHECK("imported pointer GetThemeMenuBarHeight", at(&p, G_IMPORT_MBH) == STUB_VECTOR_MBH);
	CHECK("imported pointer IsThemeInColor", at(&p, G_IMPORT_ITIC) == STUB_VECTOR_ITIC);
	CHECK("imported pointer DrawThemeFocusRect", at(&p, G_IMPORT_FRECT) == STUB_VECTOR_FRECT);
	CHECK("imported pointer NavLibraryVersion", at(&p, G_IMPORT_NVER) == STUB_VECTOR_NVER);
	CHECK("imported pointer NavGetDefaultDialogOptions", at(&p, G_IMPORT_NOPT) == STUB_VECTOR_NOPT);
	CHECK("imported pointer NavDisposeReply", at(&p, G_IMPORT_NDISP) == STUB_VECTOR_NDISP);
	CHECK("descriptor magic", at16(&p, RD_OFF) == RD_MAGIC && at16(&p, RD_GN_OFF) == RD_MAGIC);
	CHECK("descriptor procDescriptor", at(&p, RD_OFF + RD_PROCDESC) == DATA_BASE + A5_OFF + VEC_CB);
	CHECK("selector function descriptor procDescriptor", at(&p, RD_GN_OFF + RD_PROCDESC) == DATA_BASE + A5_OFF + VEC_GN);
	CHECK("descriptor procInfo untouched", at(&p, RD_OFF + RD_PROCINFO) == CB_PROCINFO && at(&p, RD_GN_OFF + RD_PROCINFO) == GN_PROCINFO);

	/* the jump table is not relocated: byte offsets and segment numbers stay as built */
	CHECK("jump table classic entry", at16(&p, JT_CLASSIC) == 0x0004 && at16(&p, JT_CLASSIC + 2) == 0x3F3C);
	CHECK("jump table flag entry", at16(&p, JT_FLAG) == 0 && at16(&p, JT_FLAG + 2) == SEG_VERSION && at(&p, JT_FLAG + 4) == 0);
	CHECK("jump table entry 1", at16(&p, JT_SEG1_BASE) == 1 && at16(&p, JT_SEG1_BASE + 2) == 0xA9F0 && at(&p, JT_SEG1_BASE + 4) == SEG1_BASE);
	CHECK("jump table entry 2", at16(&p, JT_SEG2_VALUE) == 2 && at16(&p, JT_SEG2_VALUE + 2) == 0xA9F0 && at(&p, JT_SEG2_VALUE + 4) == SEG2_VALUE);

	/* everything else is what the pattern data expanded to: zero below A5, zero above it up to the jump table */
	for (i = 0; i < A5_OFF + JT_OFF; i++)
		if (p.data[i]) {
			CHECK("globals and the 32 bytes above A5 are zero", 0);
			break;
		}

	/* the entries: main and init are the vectors' guest addresses (CG20), no term */
	CHECK("main", p.io.entries.main.present && p.io.entries.main.address == DATA_BASE + A5_OFF + VEC_MAIN);
	CHECK("init", p.io.entries.init.present && p.io.entries.init.address == DATA_BASE + A5_OFF + VEC_INIT);
	CHECK("no term", !p.io.entries.term.present);

	CHECK("loader", pef_loader_open(&p.c, &l) == PEF_OK);
	CHECK("no exports", pef_exports_check(&l) == PEF_OK && l.exported_symbol_count == 0);
	CHECK("ten imports from three libraries", l.library_count == 3 && l.symbol_count == 10);
	CHECK("imports resolved", p.imports[0] == STUB_VECTOR && p.imports[1] == STUB_VECTOR_NG && p.imports[2] == STUB_VECTOR_REG
		&& p.imports[3] == STUB_VECTOR_STWB && p.imports[4] == STUB_VECTOR_MBH && p.imports[5] == STUB_VECTOR_ITIC
		&& p.imports[6] == STUB_VECTOR_FRECT && p.imports[7] == STUB_VECTOR_NVER && p.imports[8] == STUB_VECTOR_NOPT
		&& p.imports[9] == STUB_VECTOR_NDISP);
}

static void test_refusals(const uint8_t *b, size_t len, const uint8_t *r0, size_t r0len)
{
	static struct prepared p;
	struct pef_container c;
	uint8_t *mut = malloc(len);
	unsigned i;

	/* 'rseg' 0 is not a container (CG7, CG8) */
	CHECK("rseg 0 is not a container", pef_open(r0, r0len, &c) == PEF_ERR_BAD_TAG2);

	/* an import the resolver cannot find is refused by name, never silently zero */
	for (i = 0; i < 10; i++) {
		const char *const names[10] = { "CallUniversalProc", "NewGestalt", "RegisterAppearanceClient", "SetThemeWindowBackground",
			"GetThemeMenuBarHeight", "IsThemeInColor", "DrawThemeFocusRect", "NavLibraryVersion", "NavGetDefaultDialogOptions", "NavDisposeReply" };
		const uint8_t *name;

		memcpy(mut, b, len);
		name = memmem(mut, len, names[i], strlen(names[i]));
		CHECK("the import name is in the container", name != NULL);
		if (name) {
			((uint8_t *)name)[0] = 'X';
			CHECK("an unresolved import fails", prepare(mut, len, &p) == PEF_ERR_IMPORT_SYMBOL);
		}
	}
	free(mut);
}

int main(int argc, char **argv)
{
	size_t len, r0len;
	uint8_t *b, *r0;

	if (argc != 3) {
		fprintf(stderr, "usage: roundtrip CONTAINER.bin RSEG0.bin\n");
		return 2;
	}
	b = slurp(argv[1], &len);
	r0 = slurp(argv[2], &r0len);
	test_prepare(b, len);
	test_refusals(b, len, r0, r0len);
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
