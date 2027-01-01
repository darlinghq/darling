// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Reads tests/iigs/file_types.tsv. For the test of every place that finds out the type of a file.
#ifndef IIGS_FILE_TYPES_H
#define IIGS_FILE_TYPES_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct file_type_row {
	unsigned line;
	char name[64], source[16];
	bool has_prodos, has_finder;
	uint8_t prodos[8], finder[8];
	uint16_t type;
	uint32_t aux;
};

static inline bool file_types_bytes(const char *text, bool *has, uint8_t bytes[8])
{
	*has = strcmp(text, "-") != 0;
	for (unsigned i = 0; *has && i < 8; ++i) {
		unsigned value;
		if (sscanf(text + 2 * i, "%2x", &value) != 1)
			return false;
		bytes[i] = (uint8_t)value;
	}
	return !*has || strlen(text) == 16;
}

/* The next row; false at the end. A line that cannot be read ends the test. */
static inline bool file_types_next(FILE *table, struct file_type_row *row)
{
	char line[256];
	unsigned number = row->line;
	while (fgets(line, sizeof(line), table)) {
		++number;
		if (line[0] == '#' || strncmp(line, "name\t", 5) == 0)
			continue;
		char prodos[20], finder[20];
		unsigned type, aux;
		*row = (struct file_type_row){.line = number};
		if (sscanf(line, "%63[^\t]\t%19s\t%19s\t%x\t%x\t%15s", row->name, prodos, finder, &type, &aux, row->source) != 6 ||
			!file_types_bytes(prodos, &row->has_prodos, row->prodos) || !file_types_bytes(finder, &row->has_finder, row->finder)) {
			fprintf(stderr, "file_types.tsv:%u: a line that cannot be read\n", number);
			exit(1);
		}
		row->type = (uint16_t)type;
		row->aux = aux;
		return true;
	}
	return false;
}

#endif
