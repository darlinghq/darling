/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The bytes of a resource fork and the map in them (Inside Macintosh volume I, "The Resource Manager", "Resource File Format"): a 16-byte
   header (the offsets and lengths of the resource data and of the resource map), the data (a 4-byte length and the bytes, for each
   resource), the map. The map starts with a copy of the header, then the file-reference fields, the offsets of the type list and of the name
   list, the type list (a count less one; for each type its 4 bytes, the count less one, and the offset of its reference list) and the
   reference lists (for each resource: the ID, the offset of its name, the attribute byte and the 3-byte offset of its data, and a
   4-byte handle field that is zero in a file).

   The classic layer keeps the fork of the application as it is in the file so that it can show a program the map and the data in the way the
   Resource Manager of a Mac keeps them (the check-load vector, classic_run.c). Nothing here is the Resource Manager's own: Darling's is
   CarbonCore's. */
#ifndef CLASSIC_RFORK_H
#define CLASSIC_RFORK_H

#include <stddef.h>
#include <stdint.h>

struct classic_rfork {
	const uint8_t *bytes;
	size_t length;
	uint32_t data_offset, map_offset, data_length, map_length;
};

/* 1 if bytes (kept by the caller) hold a resource fork whose header, map and type list lie inside it, else 0 */
int classic_rfork_open(struct classic_rfork *f, const uint8_t *bytes, size_t length);

/* The offset, in the map, of the 12-byte reference of the resource with this type and ID, 0 if there is none or the lists are damaged. */
uint32_t classic_rfork_reference(const struct classic_rfork *f, uint32_t type, int16_t id);

/* Reads count bytes at position of the file (the fork), as a Read call of the File Manager does: the number of bytes there are is the result,
   which is less than count at the end of the file. */
size_t classic_rfork_read(const struct classic_rfork *f, uint32_t position, void *out, size_t count);

#endif
