/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * pefcheck: runs libpef over one real PEF container and says what it did. A host tool for checking
 * libpef against files made by other producers; it is not part of the Darling build and not run by
 * ctest. Build it on request (tests/CMakeLists.txt, option PEF_BUILD_PEFCHECK, or by hand):
 *
 *   cc -std=c99 -Wall -Wextra -Wpedantic -Isrc/libpef/include src/libpef/tools/pefcheck.c src/libpef/pef*.c -o pefcheck
 *
 * Usage: pefcheck FILE        FILE is a raw PEF container or a MacBinary file whose data fork is one.
 *
 * Clean room: this tool reads container data only (container header, section headers, loader header,
 * import and export tables, hash, key and symbol tables, string table, relocation instructions). It
 * never looks at the bytes of a code section and prints no code, no import or export name and no byte
 * of any section: only counts and statuses.
 *
 * Passes: container (pef_open), loader (pef_loader_open and every import entry), pidata (every pattern
 * data section unpacked into a scratch buffer), reloc (pef_prepare into scratch buffers at fake guest
 * addresses, with every import found), exports (pef_exports_check), find (pef_find_export of every
 * export must return that export), hash (an independent recomputation of every export's hash word
 * under both readings of the signed right shift of Listing 8-8, GUESS G39).
 *
 * Exit status: 0 if every pass is ok, 1 if one failed, 2 on a usage or file error.
 */
#include <pef/pef.h>

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LONG_NAME 27  /* G39 counts names of this length or more: 27 letters is where the readings first differ */

static int failed;

static void report(const char *pass, enum pef_status st, const char *detail)
{
	if (st != PEF_OK)
		failed = 1;
	printf("pass %-9s %s status=%s %s\n", pass, st == PEF_OK ? "ok  " : "FAIL", pef_status_string(st), detail);
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* A MacBinary file wraps the data fork after a 128-byte header; anything starting with the PEF tag is
   taken as it is. */
static int unwrap(const uint8_t **buf, size_t *len)
{
	const uint8_t *b = *buf;
	size_t data;

	if (*len >= 8 && memcmp(b, "Joy!peff", 8) == 0)
		return 1;
	if (*len < 128 || b[0] != 0 || b[74] != 0 || b[82] != 0 || b[1] == 0 || b[1] > 63)
		return 0;
	data = be32(b + 83);
	if (data > *len - 128)
		return 0;
	*buf = b + 128;
	*len = data;
	return 1;
}

/* The hash word of Listing 8-8 written on a signed accumulator, so it shares no code with libpef.
   shift_arithmetic selects the compiler's signed right shift (checked at start-up to copy the sign
   bit), otherwise the shift is logical. */
static uint32_t hash_word(const uint8_t *name, uint32_t len, int shift_arithmetic)
{
	int32_t acc = 0;
	uint32_t i;

	for (i = 0; i < len && name[i] != 0; i++) {  /* a NUL ends the name, as in pef_hash_word */
		int32_t high = shift_arithmetic ? acc >> 16 : (int32_t)((uint32_t)acc >> 16);

		acc = (int32_t)((((uint32_t)acc << 1) - (uint32_t)high) ^ name[i]);
	}
	return (i << 16) | (((uint32_t)acc ^ ((uint32_t)acc >> 16)) & 0xFFFFu);
}

static void pass_pidata(const struct pef_container *c)
{
	unsigned i, n = 0;
	uint64_t bytes = 0;
	char detail[96];

	for (i = 0; i < c->section_count; i++) {
		struct pef_section s;
		uint8_t *dst;
		enum pef_status st;

		pef_section(c, i, &s);
		if (s.kind != PEF_SECTION_PATTERN_DATA)
			continue;
		dst = malloc(s.unpacked_size ? s.unpacked_size : 1);
		if (dst == NULL) {
			report("pidata", PEF_ERR_PREPARE_BUFFER, "out of memory");
			return;
		}
		st = pef_unpack_pidata(c->buf + s.container_offset, s.packed_size, dst, s.unpacked_size);
		free(dst);
		if (st != PEF_OK) {
			snprintf(detail, sizeof detail, "section=%u packed=%" PRIu32 " unpacked=%" PRIu32, i, s.packed_size,
				s.unpacked_size);
			report("pidata", st, detail);
			return;
		}
		n++;
		bytes += s.unpacked_size;
	}
	snprintf(detail, sizeof detail, "sections=%u unpacked_bytes=%" PRIu64, n, bytes);
	report("pidata", PEF_OK, detail);
}

struct fake {
	uint32_t next;
};

static int fake_library(void *ctx, const struct pef_import_library *lib)
{
	(void)ctx;
	(void)lib;
	return 1;
}

static int fake_symbol(void *ctx, const struct pef_import_library *lib, const struct pef_import_symbol *sym,
	uint32_t *address)
{
	struct fake *f = ctx;

	(void)lib;
	(void)sym;
	*address = f->next;
	f->next += 8;
	return 1;
}

static void pass_reloc(const struct pef_container *c, const struct pef_loader *l)
{
	unsigned n = c->section_count, i;
	uint8_t **hosts = calloc(n ? n : 1, sizeof *hosts);
	struct pef_reloc_section *sections = calloc(n ? n : 1, sizeof *sections);
	struct pef_reloc_header *headers = calloc(n ? n : 1, sizeof *headers);
	uint32_t *imports = calloc(l->symbol_count ? l->symbol_count : 1, sizeof *imports);
	struct fake f = { 0xA0000000u };
	struct pef_prepare_io io;
	uint64_t next = 0x10000000u, blocks = 0;
	enum pef_status st = PEF_OK;
	char detail[160];

	if (hosts == NULL || sections == NULL || headers == NULL || imports == NULL) {
		report("reloc", PEF_ERR_PREPARE_BUFFER, "out of memory");
		return;
	}
	for (i = 0; i < n && st == PEF_OK; i++) {
		struct pef_section s;

		pef_section(c, i, &s);
		if (!pef_section_is_instantiated(&s))
			continue;
		/* fake guest addresses, page aligned and in order; running out of 32 bits is reported, not wrapped */
		sections[i].address = (uint32_t)next;
		next += ((uint64_t)s.total_size + 0xFFFu) & ~(uint64_t)0xFFFu;
		if (next > UINT32_MAX) {
			st = PEF_ERR_PREPARE_ADDRESS;
			break;
		}
		if (s.total_size != 0) {
			hosts[i] = calloc(s.total_size, 1);
			if (hosts[i] == NULL)
				st = PEF_ERR_PREPARE_BUFFER;
		}
	}
	memset(&io, 0, sizeof io);
	io.hosts = hosts;
	io.sections = sections;
	io.headers = headers;
	io.imports = imports;
	io.import_capacity = l->symbol_count;
	io.resolver.ctx = &f;
	io.resolver.find_library = fake_library;
	io.resolver.find_symbol = fake_symbol;
	if (st == PEF_OK)
		st = pef_prepare(c, &io);
	for (i = 0; i < n; i++)
		blocks += headers[i].present ? headers[i].reloc_count : 0;
	snprintf(detail, sizeof detail, "reloc_sections=%" PRIu32 " reloc_blocks=%" PRIu64 " imports=%" PRIu32
		" entries(main,init,term)=%d%d%d", l->reloc_section_count, blocks, l->symbol_count,
		io.entries.main.present, io.entries.init.present, io.entries.term.present);
	report("reloc", st, detail);
	for (i = 0; i < n; i++)
		free(hosts[i]);
	free(hosts);
	free(sections);
	free(headers);
	free(imports);
}

static int same_export(const struct pef_export *a, const struct pef_export *b)
{
	return a->name == b->name && a->name_len == b->name_len && a->symbol_class == b->symbol_class
		&& a->kind == b->kind && a->section == b->section && a->value == b->value;
}

static void pass_exports(const struct pef_loader *l)
{
	const uint8_t *keys;
	uint32_t i, long_names = 0, find_miss = 0, find_other = 0, find_dup = 0;
	uint32_t differ = 0, match_arith = 0, match_logical = 0, match_neither = 0, neither_short = 0;
	enum pef_status st = pef_exports_check(l);
	char detail[256];
	const char *verdict;

	snprintf(detail, sizeof detail, "exports=%" PRIu32, l->exported_symbol_count);
	report("exports", st, detail);
	if (st != PEF_OK)
		return;
	if (l->exported_symbol_count == 0) {
		report("find", PEF_OK, "exports=0");
		printf("pass hash      ok   exports=0 long_names=0\n");
		printf("summary exports=0 long_names=0 g39=undecidable\n");
		return;
	}
	keys = l->buf + l->export_hash_offset + ((size_t)1 << l->export_hash_power) * PEF_EXPORT_HASH_ENTRY_SIZE;
	for (i = 0; i < l->exported_symbol_count; i++) {
		struct pef_export e, found;
		uint32_t stored = be32(keys + (size_t)i * PEF_EXPORT_KEY_SIZE), wa, wl, j;

		st = pef_export_symbol(l, i, &e);
		if (st != PEF_OK) {
			snprintf(detail, sizeof detail, "export=%" PRIu32, i);
			report("find", st, detail);
			return;
		}
		if (e.name_len >= LONG_NAME)
			long_names++;
		if (pef_find_export(l, e.name, e.name_len, &found) != PEF_OK) {
			find_miss++;
		} else if (!same_export(&e, &found)) {
			/* an earlier entry with the same text may come first in the chain: a duplicate, not a bug */
			for (j = 0; j < i; j++) {
				struct pef_export p;

				if (pef_export_symbol(l, j, &p) == PEF_OK && same_export(&found, &p))
					break;
			}
			if (j < i && found.name_len == e.name_len && memcmp(found.name, e.name, e.name_len) == 0)
				find_dup++;
			else
				find_other++;
		}
		wa = hash_word((const uint8_t *)e.name, e.name_len, 1);
		wl = hash_word((const uint8_t *)e.name, e.name_len, 0);
		if (wa != wl)
			differ++;
		if (stored == wa && stored == wl) {
			/* both readings agree with the file: no information about G39 */
		} else if (stored == wa) {
			match_arith++;
		} else if (stored == wl) {
			match_logical++;
		} else {
			match_neither++;
			if (e.name_len < LONG_NAME)
				neither_short++;
		}
	}
	snprintf(detail, sizeof detail, "exports=%" PRIu32 " miss=%" PRIu32 " other_entry=%" PRIu32 " duplicate_name=%" PRIu32,
		l->exported_symbol_count, find_miss, find_other, find_dup);
	report("find", find_miss + find_other == 0 ? PEF_OK : PEF_ERR_NOT_FOUND, detail);

	/* G39 can only be read off names whose two words differ; a stored word that neither reading gives
	   means the hash step itself is not what the file's producer used. */
	if (match_neither != 0)
		verdict = "neither-reading-matches";
	else if (differ == 0)
		verdict = "undecidable";
	else if (match_arith != 0 && match_logical == 0)
		verdict = "arithmetic";
	else if (match_logical != 0 && match_arith == 0)
		verdict = "logical";
	else
		verdict = "inconsistent";
	if (match_neither != 0)
		failed = 1;
	printf("pass hash      %s exports=%" PRIu32 " long_names=%" PRIu32 " readings_differ=%" PRIu32
		" match_arith=%" PRIu32 " match_logical=%" PRIu32 " match_neither=%" PRIu32 "(short %" PRIu32
		")\n", match_neither == 0 ? "ok  " : "FAIL", l->exported_symbol_count, long_names, differ, match_arith,
		match_logical, match_neither, neither_short);
	printf("summary exports=%" PRIu32 " long_names=%" PRIu32 " g39=%s\n", l->exported_symbol_count, long_names, verdict);
}

int main(int argc, char **argv)
{
	FILE *fp;
	long size;
	uint8_t *file;
	const uint8_t *buf;
	size_t len;
	struct pef_container c;
	struct pef_loader l;
	enum pef_status st;
	unsigned i;
	char detail[128];

	if (argc != 2) {
		fprintf(stderr, "usage: %s FILE\n", argv[0]);
		return 2;
	}
	if ((int32_t)0x80000000u >> 16 != (int32_t)0xFFFF8000u) {
		fprintf(stderr, "pefcheck: this compiler's signed right shift does not copy the sign bit\n");
		return 2;
	}
	fp = fopen(argv[1], "rb");
	if (fp == NULL || fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) < 0 || fseek(fp, 0, SEEK_SET) != 0) {
		fprintf(stderr, "pefcheck: cannot read %s\n", argv[1]);
		return 2;
	}
	file = malloc((size_t)size ? (size_t)size : 1);
	if (file == NULL || fread(file, 1, (size_t)size, fp) != (size_t)size) {
		fprintf(stderr, "pefcheck: cannot read %s\n", argv[1]);
		return 2;
	}
	fclose(fp);
	buf = file;
	len = (size_t)size;
	if (!unwrap(&buf, &len)) {
		fprintf(stderr, "pefcheck: %s is neither a PEF container nor a MacBinary file\n", argv[1]);
		return 2;
	}

	st = pef_open(buf, len, &c);
	if (st != PEF_OK) {
		report("container", st, "");
		return 1;
	}
	snprintf(detail, sizeof detail, "sections=%u instantiated=%u arch=%s", c.section_count, c.inst_section_count,
		c.arch == PEF_ARCH_PPC ? "ppc" : "m68k");
	report("container", PEF_OK, detail);

	st = pef_loader_open(&c, &l);
	if (st == PEF_OK) {
		for (i = 0; i < l.library_count && st == PEF_OK; i++) {
			struct pef_import_library lib;

			st = pef_loader_library(&l, i, &lib);
		}
		for (i = 0; i < l.symbol_count && st == PEF_OK; i++) {
			struct pef_import_symbol sym;

			st = pef_loader_symbol(&l, i, &sym);
		}
	}
	snprintf(detail, sizeof detail, "libraries=%" PRIu32 " imported_symbols=%" PRIu32, st == PEF_OK ? l.library_count : 0,
		st == PEF_OK ? l.symbol_count : 0);
	report("loader", st, detail);
	if (st != PEF_OK)
		return 1;

	pass_pidata(&c);
	pass_reloc(&c, &l);
	pass_exports(&l);
	free(file);
	return failed;
}
