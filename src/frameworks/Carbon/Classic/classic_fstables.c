/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include <stdint.h>
#include <string.h>

#include "classic_be.h"
#include "classic_files.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "classic_late.h"

enum { FCB_BYTES = 94 };  /* the File Manager's block (kFCBSize in CarbonCore's FileManagerInternal.h) */

CLASSIC_LATE(void *, _FSGetFCBTable, (void), ())
CLASSIC_LATE(void *, _FSGetVCBQHdr, (void), ())
CLASSIC_LATE(void *, _FSGetDrvQHdr, (void), ())
CLASSIC_LATE_VOID(_FSSetClassicProgram, (uint8_t classic), (classic))

/* The low-memory globals of the file system (Inside Macintosh: Files, "File Control Blocks" and "Volume Control Blocks"): FCBSPtr, the
   table of the File Manager's file control blocks, and VCBQHdr and DefVCBPtr, the queue of its volume control blocks and the startup volume's.
   The tables are the File Manager's (CarbonCore) and stay where they are, so a program that reads them finds the blocks as files open and close. */
void classic_files_publish_tables(const struct classic_glue_env *env)
{
	struct classic_error err = { 0 };
	uint8_t *block, *queue = _FSGetVCBQHdr();
	void *table = _FSGetFCBTable(), *drives;
	uint32_t at;

	if (env == NULL || (block = cg_host(env, env->lowmem)) == NULL || table == NULL || queue == NULL)
		return;
	/* the volumes as a classic program sees them: drives with a disk driver, HFS */
	_FSSetClassicProgram(1);
	/* FSFCBLen: the size of one block of the table, 94 bytes (Inside Macintosh: Files, "File Control Blocks"); a program that checks a reference
	   number divides by it, whatever its addressing */
	if (classic_lowmem_address("FSFCBLen", 2, &at, &err) == CLASSIC_OK)
		classic_put16(block + at, FCB_BYTES);
	/* a program with 24-bit addressing reaches only what is below 16 MiB, where the records are only if the program's records are in its zone */
	if (env->addr_mask != 0 && (((uintptr_t)table | (uintptr_t)queue) & ~(uintptr_t)env->addr_mask) != 0)
		return;
	if (classic_lowmem_address("FCBSPtr", 4, &at, &err) == CLASSIC_OK)
		classic_put32(block + at, cg_guest(env, table));
	if (classic_lowmem_address("VCBQHdr", 10, &at, &err) == CLASSIC_OK)
		memcpy(block + at, queue, 10);
	if (classic_lowmem_address("DefVCBPtr", 4, &at, &err) == CLASSIC_OK)
		memcpy(block + at, queue + 2, 4);
	/* DrvQHdr: the header of the drive queue (Inside Macintosh: Files, "The Drive Queue"), whose elements are the volumes' */
	drives = _FSGetDrvQHdr();
	if (drives != NULL && classic_lowmem_address("DrvQHdr", 10, &at, &err) == CLASSIC_OK &&
		(env->addr_mask == 0 || (((uintptr_t)drives) & ~(uintptr_t)env->addr_mask) == 0))
		memcpy(block + at, drives, 10);
}
