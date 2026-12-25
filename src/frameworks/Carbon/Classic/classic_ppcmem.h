/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Memory Manager of the PowerPC code that a classic 68k program loads. A program has one Memory Manager, whatever the architecture of the
   code that calls it: NewPtr takes a block from the current heap zone (Inside Macintosh: Memory, "Allocating and Releasing Nonrelocatable Blocks
   of Memory"), a block that one side makes is the other's to use and dispose of, and MemError tells of either's last call. The heap of a 68k
   program is its zone (classic_mem.h), so the Memory Manager routines that a PowerPC fragment of the program imports are the ones here, not
   CarbonCore's, whose heap is the process's. */
#ifndef CLASSIC_PPCMEM_H
#define CLASSIC_PPCMEM_H

typedef void (*classic_ppcmem_fn)(void);

/* The function that serves the routine of InterfaceLib called name, with the C prototype of MacMemory.h, or NULL: the name is not one of them, or
   the process runs no 68k program with a heap zone. The function takes the engine lock, as the traps of the same names have it. */
classic_ppcmem_fn classic_ppcmem_routine(const char *name);

#endif
