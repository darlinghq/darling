/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The resource fork bytes of classic_rfork.h, on a fork laid out as Inside Macintosh volume I ("Resource File Format") describes it: the
   header, the data, the map; the look-up of a reference by type and ID, the read as a File Manager Read call answers it, and the damaged
   forks that must be refused. */
#include "classic_rfork.h"
#include "classic_test.h"

enum { DATA_AT = 16, DATA_BYTES = 4 + 4 + 4 + 5, MAP_AT = DATA_AT + DATA_BYTES, FORK_BYTES = MAP_AT + 28 + 2 + 2 * 8 + 3 * 12 };

static void put32(uint8_t *p, uint32_t v) { classic_put32(p, v); }
static void put16(uint8_t *p, uint16_t v) { classic_put16(p, v); }

/* Two types: 'AAAA' with IDs 128 and -1 (the second at the end of its list), 'BBBB' with ID 7. */
static void build_fork(uint8_t *f)
{
	uint8_t *map = f + MAP_AT, *types = map + 28, *refs = types + 2 + 2 * 8;

	memset(f, 0, FORK_BYTES);
	put32(f, DATA_AT);
	put32(f + 4, MAP_AT);
	put32(f + 8, DATA_BYTES);
	put32(f + 12, FORK_BYTES - MAP_AT);
	put32(f + DATA_AT, 4);
	memcpy(f + DATA_AT + 4, "ABCD", 4);
	put32(f + DATA_AT + 8, 5);
	memcpy(f + DATA_AT + 12, "EFGHI", 5);
	memcpy(map, f, 16);
	put16(map + 24, 28);                     /* the type list */
	put16(map + 26, FORK_BYTES - MAP_AT);    /* no names */
	put16(types, 1);                          /* two types */
	memcpy(types + 2, "AAAA", 4);
	put16(types + 6, 1);
	put16(types + 8, 2 + 2 * 8);              /* the first reference list, from the start of the type list */
	memcpy(types + 10, "BBBB", 4);
	put16(types + 14, 0);
	put16(types + 16, 2 + 2 * 8 + 2 * 12);
	put16(refs, 128);
	put16(refs + 2, 0xFFFF);
	refs[4] = 0x20;                           /* the attributes: purgeable */
	put16(refs + 5, 0);
	refs[7] = 0;                              /* the data offset 0 */
	put16(refs + 12, (uint16_t)-1);
	put16(refs + 14, 0xFFFF);
	refs[16] = 0x01;
	refs[19] = 8;                             /* the data offset 8 */
	put16(refs + 24, 7);
	put16(refs + 26, 0xFFFF);
	refs[31] = 0;
}

int main(void)
{
	uint8_t fork[FORK_BYTES], damaged[FORK_BYTES], out[16];
	struct classic_rfork f;

	build_fork(fork);
	CHECK("a well-formed fork opens", classic_rfork_open(&f, fork, FORK_BYTES));
	CHECK("the offset of the data", f.data_offset == DATA_AT);
	CHECK("the offset and length of the map", f.map_offset == MAP_AT && f.map_length == FORK_BYTES - MAP_AT);

	CHECK("the first reference of a type", classic_rfork_reference(&f, 0x41414141, 128) == 28 + 2 + 2 * 8);
	CHECK("a negative ID (the second reference of the list)", classic_rfork_reference(&f, 0x41414141, -1) == 28 + 2 + 2 * 8 + 12);
	CHECK("the other type", classic_rfork_reference(&f, 0x42424242, 7) == 28 + 2 + 2 * 8 + 2 * 12);
	CHECK("an ID the type does not have", classic_rfork_reference(&f, 0x41414141, 129) == 0);
	CHECK("a type the file does not have", classic_rfork_reference(&f, 0x43434343, 128) == 0);
	CHECK("the attribute byte and the data offset are in the reference",
		fork[MAP_AT + 28 + 2 + 2 * 8 + 12 + 4] == 0x01 && classic_get32(fork + MAP_AT + 28 + 2 + 2 * 8 + 12 + 4) == 0x01000008u);

	CHECK("a read inside the file", classic_rfork_read(&f, DATA_AT + 4, out, 4) == 4 && !memcmp(out, "ABCD", 4));
	CHECK("a read that reaches the end gives what there is", classic_rfork_read(&f, FORK_BYTES - 2, out, 8) == 2);
	CHECK("a read at the end gives nothing", classic_rfork_read(&f, FORK_BYTES, out, 8) == 0);
	CHECK("a read past the end gives nothing", classic_rfork_read(&f, FORK_BYTES + 100, out, 8) == 0);

	CHECK("a fork shorter than its header is refused", !classic_rfork_open(&f, fork, 15));
	CHECK("no bytes are refused", !classic_rfork_open(&f, NULL, 100));
	memcpy(damaged, fork, FORK_BYTES);
	put32(damaged + 4, FORK_BYTES);           /* the map starts at the end */
	CHECK("a map outside the file is refused", !classic_rfork_open(&f, damaged, FORK_BYTES));
	memcpy(damaged, fork, FORK_BYTES);
	put32(damaged + 12, 10);                  /* a map shorter than its fixed part */
	CHECK("a map shorter than its fixed fields is refused", !classic_rfork_open(&f, damaged, FORK_BYTES));
	memcpy(damaged, fork, FORK_BYTES);
	put32(damaged, FORK_BYTES + 1);           /* the data starts beyond the end */
	CHECK("data outside the file is refused", !classic_rfork_open(&f, damaged, FORK_BYTES));

	memcpy(damaged, fork, FORK_BYTES);
	put16(damaged + MAP_AT + 24, 4000);       /* the type list offset beyond the map */
	CHECK("an open fork with a type list beyond the map has no reference", classic_rfork_open(&f, damaged, FORK_BYTES)
		&& classic_rfork_reference(&f, 0x41414141, 128) == 0);
	memcpy(damaged, fork, FORK_BYTES);
	put16(damaged + MAP_AT + 28, 3000);       /* more types than the map holds */
	CHECK("a type count beyond the map has no reference", classic_rfork_open(&f, damaged, FORK_BYTES)
		&& classic_rfork_reference(&f, 0x41414141, 128) == 0);
	memcpy(damaged, fork, FORK_BYTES);
	put16(damaged + MAP_AT + 28 + 2 + 4, 3000);  /* more resources in a list than the map holds */
	CHECK("a resource count beyond the map has no reference", classic_rfork_open(&f, damaged, FORK_BYTES)
		&& classic_rfork_reference(&f, 0x41414141, 128) == 0);

	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
