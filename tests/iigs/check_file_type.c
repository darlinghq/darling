// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The ProDOS types of host files, by file_types.tsv

#include "file_types.h"
#include "iigs_file_type.h"

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s (line %u of the table)\n", __FILE__, __LINE__, #condition, row.line); \
		return 1; \
	} \
} while (0)

int main(int argc, char **argv)
{
	static const char *const sources[] = {
		[IIGS_TYPE_UNKNOWN] = "none", [IIGS_TYPE_GUESS] = "guess", [IIGS_TYPE_FINDER] = "finder",
		[IIGS_TYPE_NAME] = "name", [IIGS_TYPE_PRODOS] = "prodos",
	};
	struct file_type_row row = {0};
	FILE *table = argc == 2 ? fopen(argv[1], "r") : NULL;
	CHECK(table);
	unsigned rows = 0;
	for (; file_types_next(table, &row); ++rows) {
		struct iigs_file_type type;
		enum iigs_type_source source = iigs_file_type(row.name, row.has_prodos ? row.prodos : NULL,
			row.has_finder ? row.finder : NULL, &type);
		CHECK(type.type == row.type && type.aux == row.aux);
		CHECK(strcmp(sources[source], row.source) == 0);
	}
	fclose(table);
	CHECK(rows > 30);

	/* Every type and auxiliary type survives the way into the Finder information and back. */
	uint8_t finder[IIGS_FINDER_TYPE_SIZE];
	for (uint32_t i = 0; i < 0x1000000; ++i) {
		struct iigs_file_type type = {(uint16_t)(i >> 16), i & 0xffff}, back;
		CHECK(iigs_file_type_to_finder(&type, finder) && iigs_file_type_from_finder(finder, &back));
		CHECK(back.type == type.type && back.aux == type.aux);
	}
	CHECK(!iigs_file_type_to_finder(&(struct iigs_file_type){0x100, 0}, finder));
	CHECK(!iigs_file_type_to_finder(&(struct iigs_file_type){0, 0x10000}, finder));
	CHECK(iigs_file_type_suffix("Name,B31234", NULL) == 4);
	return 0;
}
