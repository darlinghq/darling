/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The fragments-in-a-data-fork fixture: a data fork that starts with bytes that are no PEF container and holds two PEF
   containers at offsets, and a resource fork whose 'cfrg' 0 (Mac OS Runtime Architectures, chapter 1, Listings 1-2 and 1-3)
   names the second container as a library "Part" and the first as the PowerPC application.

   The application's initialization routine keeps the disk location record of its fragment initialization block (Code Fragment
   Manager Reference, CFragSystem7InitBlock) and a copy of the FSSpec. Its main loads the library with GetDiskFragment from
   that FSSpec; the library's initialization routine returns 1, 2 or 3 when its own block does not name the file, its offset
   or its length. It then calls UnmountVol for a volume that does not exist, and writes to file 1, big-endian:
   where (4), offset (4), length (4), 72 bytes from the FSSpec, the GetDiskFragment result (4), the UnmountVol result (4).
   Built like fixture_mace.h; checked by tests/ppc-cfm/check_cfrgdisk_pef.sh. */
#ifndef FIXTURE_CFRGDISK_H
#define FIXTURE_CFRGDISK_H

#include "fixture.h"

enum {
	FXCD_APP_AT = 64,                      /* the application container's offset in the data fork */
	/* the application's data: two vectors, three slots, then the output and the variables */
	FXCD_SLOT_GET = 16, FXCD_SLOT_UNMOUNT = 20, FXCD_SLOT_WRITE = 24,
	FXCD_OUT_AT = 32, FXCD_SPEC_AT = FXCD_OUT_AT + 12, FXCD_ERR_AT = FXCD_SPEC_AT + 72, FXCD_OUT_LEN = 92,
	FXCD_NAME_AT = FXCD_OUT_AT + 96, FXCD_CONN_AT = FXCD_NAME_AT + 8, FXCD_MAIN_AT = FXCD_CONN_AT + 4,
	FXCD_MESSAGE_AT = FXCD_MAIN_AT + 4, FXCD_DATA_LEN = FXCD_MESSAGE_AT + 256,
	FXCD_FORK_DATA = 256,                  /* where the resource fork's data starts */
	FXCD_CFRG_LEN = 32 + 2 * 48, FXCD_MAP_LEN = 28 + 2 + 8 + 12,
	FXCD_FORK_LEN = FXCD_FORK_DATA + 4 + FXCD_CFRG_LEN + FXCD_MAP_LEN,
};

/* The library: main returns 0; init checks the block it is given against offset and length */
static size_t fxcd_part(uint8_t *b, size_t cap, unsigned offset, unsigned length)
{
	static const char *const names[] = { "UnmountVol", "write" };
	struct fx_asm a;
	uint8_t *data;
	uint32_t init_at;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));              /* main */
	fx_emit(&a, FX_BLR);
	init_at = 4 * a.n;                                   /* init: r3 = the block; where 12, offset 20, length 24 */
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 12));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, 1));
	fx_emit(&a, 0x41820010);                             /* beq .+16 */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));
	fx_emit(&a, FX_BLR);
	fx_emit(&a, 0x60000000);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 20));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, (int)offset));
	fx_emit(&a, 0x4182000C);                             /* beq .+12 */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 2));
	fx_emit(&a, FX_BLR);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 24));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, (int)length));
	fx_emit(&a, 0x4182000C);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 3));
	fx_emit(&a, FX_BLR);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fx_emit(&a, FX_BLR);
	len = fx_import_app_vectors(b, cap, "CarbonLib", a.w, a.n, 32, names, 2, 2, &data);
	if (len == 0)
		return 0;
	fx_put32(data + 8, init_at);
	return len;
}

static size_t fxcd_app(uint8_t *b, size_t cap, unsigned part_offset, unsigned part_length)
{
	static const char *const names[] = { "GetDiskFragment", "UnmountVol", "write" };
	struct fx_asm a;
	uint8_t *data;
	uint32_t init_at;
	size_t len;
	unsigned i;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);                             /* main */
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXCD_SPEC_AT));   /* GetDiskFragment(spec, offset, length, "\pPart", */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 0, (int)part_offset));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, (int)part_length));
	fx_emit(&a, fx_d(FX_OP_ADDI, 6, 2, FXCD_NAME_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 7, 0, 1));              /*   kReferenceCFrag, &connection, &main, message) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 8, 2, FXCD_CONN_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 9, 2, FXCD_MAIN_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 10, 2, FXCD_MESSAGE_AT));
	fx_call(&a, FXCD_SLOT_GET);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXCD_ERR_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));              /* UnmountVol(NULL, -32000) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 0, -32000));
	fx_call(&a, FXCD_SLOT_UNMOUNT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXCD_ERR_AT + 4));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 1));              /* write(1, output, 92) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXCD_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 0, FXCD_OUT_LEN));
	fx_call(&a, FXCD_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXCD_OUT_LEN));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);
	init_at = 4 * a.n;                                   /* init: keeps where, offset, length and the FSSpec */
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 12));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXCD_OUT_AT));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 20));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXCD_OUT_AT + 4));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 3, 24));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXCD_OUT_AT + 8));
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 3, 16));
	for (i = 0; i < 18; i++) {
		fx_emit(&a, fx_d(FX_OP_LWZ, 4, 5, (int)(4 * i)));
		fx_emit(&a, fx_d(FX_OP_STW, 4, 2, (int)(FXCD_SPEC_AT + 4 * i)));
	}
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 0, 0));
	fx_emit(&a, FX_BLR);
	len = fx_import_app_vectors(b, cap, "CarbonLib", a.w, a.n, FXCD_DATA_LEN, names, 3, 2, &data);
	if (len == 0)
		return 0;
	fx_put32(data + 8, init_at);
	memcpy(data + FXCD_NAME_AT, "\004Part", 5);
	return len;
}

/* The offset and length of the library in the data fork, and the data fork's length; 0 if it does not fit cap */
static size_t fxcd_data_fork(uint8_t *b, size_t cap, uint32_t *app_length, uint32_t *part_offset, uint32_t *part_length)
{
	uint8_t app[2048], part[1024];
	uint32_t app_len, part_len, part_at;
	int pass;

	/* the lengths do not depend on the constants, so the second pass builds with the ones of the first */
	for (pass = 0, app_len = part_len = part_at = 0; pass < 3; pass++) {
		app_len = (uint32_t)fxcd_app(app, sizeof app, part_at, part_len);
		part_at = (FXCD_APP_AT + app_len + 15u) & ~15u;
		part_len = (uint32_t)fxcd_part(part, sizeof part, part_at, part_len);
	}
	if (app_len == 0 || part_len == 0 || part_at + part_len + 16 > cap)
		return 0;
	memset(b, 0, part_at + part_len + 16);
	memcpy(b, "not a PEF container", 19);
	memcpy(b + FXCD_APP_AT, app, app_len);
	memcpy(b + part_at, part, part_len);
	*app_length = app_len;
	*part_offset = part_at;
	*part_length = part_len;
	return part_at + part_len + 16;
}

/* The resource fork that goes with the data fork (Inside Macintosh: More Macintosh Toolbox, Figures 1-12 to 1-16): 'cfrg' 0
   alone. b has FXCD_FORK_LEN bytes. */
static size_t fxcd_resource_fork(uint8_t *b)
{
	uint8_t data[FX_MAX], *cfrg = b + FXCD_FORK_DATA + 4, *map = cfrg + FXCD_CFRG_LEN, *m;
	uint32_t app_len, part_at, part_len;
	unsigned i;

	if (fxcd_data_fork(data, sizeof data, &app_len, &part_at, &part_len) == 0)
		return 0;
	memset(b, 0, FXCD_FORK_LEN);
	fx_put32(b, FXCD_FORK_DATA);
	fx_put32(b + 4, FXCD_FORK_DATA + 4 + FXCD_CFRG_LEN);
	fx_put32(b + 8, 4 + FXCD_CFRG_LEN);
	fx_put32(b + 12, FXCD_MAP_LEN);
	fx_put32(b + FXCD_FORK_DATA, FXCD_CFRG_LEN);
	fx_put16(cfrg + 10, 1);                              /* version */
	fx_put16(cfrg + 30, 2);                              /* memberCount */
	for (i = 0; i < 2; i++) {
		m = cfrg + 32 + 48 * i;
		memcpy(m, "pwpc", 4);
		m[22] = i == 0 ? 0 : 1;                          /* usage: a library, then the application */
		m[23] = 1;                                       /* in the data fork */
		fx_put32(m + 24, i == 0 ? part_at : FXCD_APP_AT);
		fx_put32(m + 28, i == 0 ? part_len : app_len);
		fx_put16(m + 42, 48);
	}
	memcpy(map, b, 16);
	fx_put16(map + 24, 28);                              /* type list */
	fx_put16(map + 26, FXCD_MAP_LEN);                    /* name list */
	fx_put16(map + 28, 0);                               /* one type */
	memcpy(map + 30, "cfrg", 4);
	fx_put16(map + 34, 0);                               /* one resource */
	fx_put16(map + 36, 10);                              /* its reference list, from the type list */
	fx_put16(map + 40, 0xFFFF);                          /* ID 0, no name, data offset 0 */
	return FXCD_FORK_LEN;
}

#endif
