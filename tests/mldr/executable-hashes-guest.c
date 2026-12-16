/*
 * This file is part of Darling.
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>

/* csops(CS_OPS_CDHASH) is exported by libSystem. */
extern int csops(pid_t pid, unsigned int operation, void* buffer, size_t size);
enum { cdhash_operation = 5, cdhash_size = 20 };

static bool is_hex_hash(const char* value) {
	return value && strlen(value) == 2 * cdhash_size &&
		strspn(value, "0123456789abcdef") == 2 * cdhash_size;
}

int main(int argc, char** argv, char** envp, char** apple) {
	const char cdhash_key[] = "executable_cdhash=";
	const char boothash_key[] = "executable_boothash=";
	const char* cdhash = NULL;
	const char* boothash = NULL;
	(void)envp;

	for (; *apple; ++apple) {
		if (strncmp(*apple, cdhash_key, sizeof(cdhash_key) - 1) == 0) {
			if (cdhash)
				return 1;
			cdhash = *apple + sizeof(cdhash_key) - 1;
		}
		if (strncmp(*apple, boothash_key, sizeof(boothash_key) - 1) == 0) {
			if (boothash)
				return 2;
			boothash = *apple + sizeof(boothash_key) - 1;
		}
	}

	if (argc == 2 && strcmp(argv[1], "--unsigned") == 0)
		return cdhash || boothash ? 3 : 0;
	if (!is_hex_hash(cdhash) || !is_hex_hash(boothash))
		return 4;

	uint8_t raw[cdhash_size];
	if (csops(0, cdhash_operation, raw, sizeof(raw)) != 0)
		return 5;

	char expected[2 * cdhash_size + 1];
	for (size_t i = 0; i < sizeof(raw); ++i)
		snprintf(expected + 2 * i, 3, "%02x", (unsigned int)raw[i]);

	if (strcmp(cdhash, expected) != 0)
		return 6;

	printf("%s %s\n", cdhash, boothash);
	return 0;
}
