/* SPDX-License-Identifier: GPL-3.0-only */
/*
 * pefimports: lists every import of PEF containers, one tab-separated line per imported symbol. It is
 * the input of tests/ppc-cfm/coverage/coverage.py. A host tool: src/libpef/tests/CMakeLists.txt builds it
 * and pefimports_test.py checks it on synthetic containers; it is not run on real files by ctest. By hand:
 *
 *   cc -std=c99 -Wall -Wextra -Wpedantic -Isrc/libpef/include src/libpef/tools/pefimports.c src/libpef/pef*.c -o pefimports
 *
 * Usage: pefimports FILE...    each FILE is a raw PEF container or a MacBinary file whose data fork is one.
 *
 * Output: a header line, then per import
 *   file  library_index  library  library_weak  library_old_imp  library_current  symbol  class  symbol_weak
 * where file is the base name of the argument (two arguments with one base name are refused), the
 * versions are hex words, class is the low nibble of the symbol's class byte (Table 8-3 and Figure 8-7)
 * and the weak columns are 0 or 1. In a name, the backslash and every byte that is not printable
 * ASCII, the tab included, is written as \xNN, so a line always has nine fields.
 *
 * Clean room: reads the loader section's library and symbol tables and the string table, nothing else.
 * Never looks at the bytes of a code or data section.
 *
 * A library with no imported symbols has no line. Exit status: 0 if every file was listed, 1 if one is not
 * a valid container or has a bad import table (a message on stderr), 2 on a usage or file error.
 */
#include <pef/pef.h>

#include <pef/macbinary.h>

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_name(const char *s)
{
	for (; *s != '\0'; s++) {
		unsigned char c = (unsigned char)*s;

		if (c < 0x20 || c > 0x7E || c == '\\')
			printf("\\x%02X", c);
		else
			putchar(c);
	}
}

static const char *base_name(const char *path)
{
	const char *slash = strrchr(path, '/');

	return slash != NULL ? slash + 1 : path;
}

static int read_file(const char *path, uint8_t **out, size_t *len)
{
	FILE *fp = fopen(path, "rb");
	long size;
	uint8_t *file;

	if (fp == NULL)
		return 0;
	if (fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) < 0 || fseek(fp, 0, SEEK_SET) != 0) {
		fclose(fp);
		return 0;
	}
	file = malloc((size_t)size ? (size_t)size : 1);
	if (file == NULL || fread(file, 1, (size_t)size, fp) != (size_t)size) {
		free(file);
		fclose(fp);
		return 0;
	}
	fclose(fp);
	*out = file;
	*len = (size_t)size;
	return 1;
}

/* 0 if listed, 1 if the container or its import tables are invalid, 2 if the file cannot be read. */
static int list_file(const char *path)
{
	uint8_t *file;
	const uint8_t *buf;
	size_t len;
	struct pef_container c;
	struct pef_loader l;
	enum pef_status st;
	uint32_t i, j;

	if (!read_file(path, &file, &len)) {
		fprintf(stderr, "pefimports: cannot read %s\n", path);
		return 2;
	}
	buf = file;
	if (!macbinary_unwrap(&buf, &len)) {
		fprintf(stderr, "pefimports: %s is neither a PEF container nor a MacBinary file\n", path);
		free(file);
		return 1;
	}
	st = pef_open(buf, len, &c);
	if (st == PEF_OK)
		st = pef_loader_open(&c, &l);
	for (i = 0; st == PEF_OK && i < l.library_count; i++) {
		struct pef_import_library lib;

		st = pef_loader_library(&l, i, &lib);
		for (j = 0; st == PEF_OK && j < lib.symbol_count; j++) {
			struct pef_import_symbol sym;

			st = pef_loader_symbol(&l, lib.first_symbol + j, &sym);
			if (st != PEF_OK)
				break;
			put_name(base_name(path));
			printf("\t%" PRIu32 "\t", i);
			put_name(lib.name);
			printf("\t%d\t0x%08" PRIX32 "\t0x%08" PRIX32 "\t", lib.weak, lib.old_imp_version, lib.current_version);
			put_name(sym.name);
			printf("\t%u\t%d\n", sym.symbol_class, sym.weak);
		}
	}
	free(file);
	if (st != PEF_OK) {
		fprintf(stderr, "pefimports: %s: %s\n", path, pef_status_string(st));
		return 1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int worst = 0, i, j;

	if (argc < 2) {
		fprintf(stderr, "usage: %s FILE...\n", argv[0]);
		return 2;
	}
	for (i = 1; i < argc; i++)
		for (j = 1; j < i; j++)
			if (strcmp(base_name(argv[i]), base_name(argv[j])) == 0) {
				fprintf(stderr, "pefimports: %s and %s have the same base name\n", argv[j], argv[i]);
				return 2;
			}
	printf("file\tlibrary_index\tlibrary\tlibrary_weak\tlibrary_old_imp\tlibrary_current\tsymbol\tclass\tsymbol_weak\n");
	for (i = 1; i < argc; i++) {
		int r = list_file(argv[i]);

		if (r > worst)
			worst = r;
	}
	if (fflush(stdout) != 0 || ferror(stdout)) {
		fprintf(stderr, "pefimports: cannot write the output\n");
		return 2;
	}
	return worst;
}
