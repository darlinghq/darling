/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The application heap fixture: a PEF application that imports InterfaceLib only and uses the Memory Manager as Inside Macintosh:
   Memory describes it for an application heap of a fixed partition. It keeps the result of every step in a table of words and writes
   the table to file 1. check_heap_pef.sh says what each word must be; its names are the steps below, in order. Built like fixture_fcb.h. */
#ifndef FIXTURE_HEAP_H
#define FIXTURE_HEAP_H

#include "fixture.h"

enum {
	FXH_MAX = 8192,
	FXH_SLOTS_AT = 8,       /* the imports */
	FXH_VECTOR_AT = 256,    /* the transition vector of the grow-zone function, made at run time */
	FXH_OUT_AT = 272,
	FXH_WORDS = 80,
	FXH_TASK_AT = FXH_OUT_AT + 4 * FXH_WORDS,  /* a TMTask */
	FXH_DATA_LEN = FXH_TASK_AT + 32,
	FXH_TICKS = 200,        /* runs of the Time Manager task that the main program waits for */
};

#define FXH_IMPORT_LIST(X) \
	X(FreeMem) X(MemError) X(NewHandle) X(NewPtr) X(HLock) X(SetHandleSize) X(GetHandleSize) X(MaxBlock) X(PurgeSpace) X(MaxApplZone) \
	X(LMGetApplLimit) X(SetApplLimit) X(DisposePtr) X(TempNewHandle) X(DisposeHandle) X(HandToHand) X(DisposeCTable) \
	X(NewRoutineDescriptor) X(SetGrowZone) X(GZSaveHnd) X(NewPtrSys) \
	X(InsXTime) X(PrimeTime) X(RmvTime) X(BlockMoveData)

#define FXH_ENUM(name) FXH_I_##name,
enum { FXH_IMPORT_LIST(FXH_ENUM) FXH_I_write, FXH_IMPORTS };
#undef FXH_ENUM

/* The words of the table */
enum {
	H_FREE0, H_H1, H_E1, H_FREE1, H_P1, H_H2, H_A2, H_BIG, H_EBIG, H_E2, H_S1, H_A2B, H_MAXBLOCK, H_FREE2, H_PURGE_TOTAL,
	H_PURGE_CONTIG, H_EMAX, H_LIMIT, H_ELIMIT, H_LIMIT2, H_FREE3, H_BIG2, H_TAIL_AT, H_TAIL, H_FREE4, H_TEMP, H_TEMPERR, H_FREE5,
	H_ETEMP, H_COPY, H_ECOPY, H_SCOPY, H_FREE6, H_ECTABLE, H_FREE7, H_RESERVE, H_THUNK, H_FREE8, H_H3, H_NEED, H_EGROW, H_SGROW,
	H_CALLS, H_SAVED, H_HUGE, H_EHUGE, H_SYS, H_FREE9, H_TICK_THUNK, H_TICKS, H_TICK_FAILED, H_FREE10, H_FREE11, H_NESTED, H_ENESTED, H_ADST, H_NA, H_NB, H_SEEN, H_LASTSIZE, H_LAST, H_SCRATCH, H_COUNT
};
_Static_assert(H_COUNT <= FXH_WORDS, "the table holds every step");

static int fxh_at(unsigned word)
{
	return FXH_OUT_AT + 4 * (int)word;
}

static void fxh_li(struct fx_asm *a, unsigned reg, uint32_t value)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, reg, 0, (int)(value >> 16)));
	fx_emit(a, fx_d(FX_OP_ORI, reg, reg, (int)(value & 0xFFFF)));
}

static void fxh_get(struct fx_asm *a, unsigned reg, unsigned word)
{
	fx_emit(a, fx_d(FX_OP_LWZ, reg, 2, fxh_at(word)));
}

static void fxh_put(struct fx_asm *a, unsigned reg, unsigned word)
{
	fx_emit(a, fx_d(FX_OP_STW, reg, 2, fxh_at(word)));
}

static void fxh_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXH_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

/* out[result] = import(), import(value), import(out[word]) */
static void fxh_call0(struct fx_asm *a, unsigned import, unsigned result)
{
	fxh_call(a, import);
	fxh_put(a, 3, result);
}

static void fxh_call_value(struct fx_asm *a, unsigned import, uint32_t value, unsigned result)
{
	fxh_li(a, 3, value);
	fxh_call0(a, import, result);
}

static void fxh_call_word(struct fx_asm *a, unsigned import, unsigned word, unsigned result)
{
	fxh_get(a, 3, word);
	fxh_call0(a, import, result);
}

/* SetHandleSize(out[handle], size), size in r4 before the call */
static void fxh_set_size(struct fx_asm *a, unsigned handle)
{
	fxh_get(a, 3, handle);
	fxh_call(a, FXH_I_SetHandleSize);
}

/* out[result] = **out[handle]'s address: the word the master pointer holds */
static void fxh_master(struct fx_asm *a, unsigned handle, unsigned result)
{
	fxh_get(a, 4, handle);
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 4, 0));
	fxh_put(a, 4, result);
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_heap(uint8_t *b)
{
#define FXH_NAME(name) #name,
	static const char *const names[FXH_IMPORTS] = { FXH_IMPORT_LIST(FXH_NAME) "write" };
#undef FXH_NAME
	struct fx_asm a;
	uint8_t *data;
	size_t len;
	unsigned entry_at, li_at, tick_li_at, branch, grow, again;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fxh_call0(&a, FXH_I_FreeMem, H_FREE0);
	fxh_call_value(&a, FXH_I_NewHandle, 100000, H_H1);
	fxh_call0(&a, FXH_I_MemError, H_E1);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE1);
	fxh_call_value(&a, FXH_I_NewPtr, 1000, H_P1);
	fxh_call_value(&a, FXH_I_NewHandle, 1000, H_H2);
	fxh_call_word(&a, FXH_I_HLock, H_H2, H_SCRATCH);
	fxh_master(&a, H_H2, H_A2);
	fxh_call_value(&a, FXH_I_NewPtr, 0x01000000, H_BIG);    /* larger than the heap */
	fxh_call0(&a, FXH_I_MemError, H_EBIG);
	fxh_li(&a, 4, 300000);
	fxh_set_size(&a, H_H1);
	fxh_call0(&a, FXH_I_MemError, H_E2);
	fxh_call_word(&a, FXH_I_GetHandleSize, H_H1, H_S1);
	fxh_master(&a, H_H2, H_A2B);
	fxh_call0(&a, FXH_I_MaxBlock, H_MAXBLOCK);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE2);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, fxh_at(H_PURGE_TOTAL)));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, fxh_at(H_PURGE_CONTIG)));
	fxh_call(&a, FXH_I_PurgeSpace);
	fxh_call0(&a, FXH_I_MaxApplZone, H_SCRATCH);
	fxh_call0(&a, FXH_I_MemError, H_EMAX);
	fxh_call0(&a, FXH_I_LMGetApplLimit, H_LIMIT);
	fxh_get(&a, 3, H_LIMIT);                                 /* 4 MiB more, from the headroom */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 3, 3, 0x40));
	fxh_call(&a, FXH_I_SetApplLimit);
	fxh_call0(&a, FXH_I_MemError, H_ELIMIT);
	fxh_call0(&a, FXH_I_LMGetApplLimit, H_LIMIT2);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE3);
	fxh_call_value(&a, FXH_I_NewPtr, 5u << 20, H_BIG2);
	fxh_call_word(&a, FXH_I_DisposePtr, H_BIG2, H_SCRATCH);
	fxh_get(&a, 4, H_LIMIT2);                                /* a read past the heap's end */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 4, 0x40));
	fxh_put(&a, 4, H_TAIL_AT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 4, 0));
	fxh_put(&a, 4, H_TAIL);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE4);
	/* reads past a block's end, as a program makes that grows a block by copying the new size out of the old one */
	fxh_call_value(&a, FXH_I_NewPtr, 256, H_ADST);
	fxh_call_value(&a, FXH_I_NewPtr, 64, H_NA);
	fxh_call_value(&a, FXH_I_NewPtr, 64, H_NB);
	fxh_li(&a, 3, 0x1234ABCD);
	fxh_get(&a, 4, H_NB);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 4, 0));
	fxh_get(&a, 3, H_NA);                                    /* into the block that follows */
	fxh_get(&a, 4, H_ADST);
	fxh_li(&a, 5, 256);
	fxh_call(&a, FXH_I_BlockMoveData);
	fxh_get(&a, 4, H_NB);                                    /* the copy of the second block's first word */
	fxh_get(&a, 5, H_NA);
	fx_emit(&a, 31u << 26 | 4 << 21 | 5 << 16 | 4 << 11 | 40 << 1);   /* subf r4, r5, r4 */
	fxh_get(&a, 5, H_ADST);
	fx_emit(&a, 31u << 26 | 4 << 21 | 4 << 16 | 5 << 11 | 266 << 1);  /* add r4, r4, r5 */
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 4, 0));
	fxh_put(&a, 4, H_SEEN);
	fxh_call_word(&a, FXH_I_DisposePtr, H_NB, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposePtr, H_NA, H_SCRATCH);
	fxh_call0(&a, FXH_I_MaxBlock, H_LASTSIZE);               /* the last block of the heap, read past the heap's end */
	fxh_call_word(&a, FXH_I_NewPtr, H_LASTSIZE, H_LAST);
	fxh_get(&a, 3, H_LAST);
	fxh_get(&a, 5, H_LASTSIZE);
	fx_emit(&a, 31u << 26 | 3 << 21 | 3 << 16 | 5 << 11 | 266 << 1);  /* add r3, r3, r5 */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, (uint16_t)-64));
	fxh_get(&a, 4, H_ADST);
	fxh_li(&a, 5, 256);
	fxh_call(&a, FXH_I_BlockMoveData);
	fxh_call_word(&a, FXH_I_DisposePtr, H_LAST, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposePtr, H_ADST, H_SCRATCH);
	fxh_li(&a, 3, 50000);                                    /* temporary memory is outside the heap */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, fxh_at(H_TEMPERR)));
	fxh_call0(&a, FXH_I_TempNewHandle, H_TEMP);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE5);
	fxh_call_word(&a, FXH_I_DisposeHandle, H_TEMP, H_SCRATCH);
	fxh_call0(&a, FXH_I_MemError, H_ETEMP);
	fxh_get(&a, 3, H_H2);
	fxh_put(&a, 3, H_COPY);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, fxh_at(H_COPY)));
	fxh_call0(&a, FXH_I_HandToHand, H_ECOPY);
	fxh_call_word(&a, FXH_I_GetHandleSize, H_COPY, H_SCOPY);
	fxh_call_word(&a, FXH_I_DisposeHandle, H_COPY, H_SCRATCH);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE6);
	fxh_call_word(&a, FXH_I_DisposeCTable, H_H1, H_SCRATCH); /* a framework disposes of the program's handle */
	fxh_call0(&a, FXH_I_MemError, H_ECTABLE);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE7);
	/* the grow-zone function: it has 1000000 bytes to give back */
	fxh_call_value(&a, FXH_I_NewHandle, 1000000, H_RESERVE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 2, 0));                   /* main's code address */
	li_at = fx_emit(&a, fx_d(FX_OP_ADDI, 5, 5, 0));          /* plus the function's offset, set below */
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXH_VECTOR_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 2, 2, FXH_VECTOR_AT + 4));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_VECTOR_AT));
	fxh_li(&a, 4, 0xF0);                                     /* pascal long (long) */
	fxh_li(&a, 5, 1);                                        /* PowerPC code */
	fxh_call0(&a, FXH_I_NewRoutineDescriptor, H_THUNK);
	fxh_call_word(&a, FXH_I_SetGrowZone, H_THUNK, H_SCRATCH);
	fxh_call_value(&a, FXH_I_NewHandle, 10, H_H3);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE8);
	fxh_get(&a, 4, H_FREE8);                                 /* more than is free: 500000 more */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 4, 8));
	fxh_put(&a, 4, H_NEED);
	fxh_set_size(&a, H_H3);
	fxh_call0(&a, FXH_I_MemError, H_EGROW);
	fxh_call_word(&a, FXH_I_GetHandleSize, H_H3, H_SGROW);
	fxh_call_value(&a, FXH_I_NewPtr, 0x01000000, H_HUGE);    /* nothing left to give: memFullErr */
	fxh_call0(&a, FXH_I_MemError, H_EHUGE);
	fxh_call_value(&a, FXH_I_NewPtrSys, 100, H_SYS);
	fxh_call_word(&a, FXH_I_DisposePtr, H_SYS, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposeHandle, H_H3, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposeHandle, H_H2, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposePtr, H_P1, H_SCRATCH);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE9);
	/* a Time Manager task allocates and disposes while the main program does, in a loop */
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 2, 0));
	tick_li_at = fx_emit(&a, fx_d(FX_OP_ADDI, 5, 5, 0));     /* plus the task's offset, set below */
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXH_VECTOR_AT + 8));
	fx_emit(&a, fx_d(FX_OP_STW, 2, 2, FXH_VECTOR_AT + 12));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_VECTOR_AT + 8));
	fxh_li(&a, 4, 0xC0);                                     /* pascal void (long) */
	fxh_li(&a, 5, 1);
	fxh_call0(&a, FXH_I_NewRoutineDescriptor, H_TICK_THUNK);
	fxh_get(&a, 3, H_TICK_THUNK);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXH_TASK_AT + 6));     /* tmAddr, at its 68k alignment */
	fxh_call0(&a, FXH_I_FreeMem, H_FREE10);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_TASK_AT));
	fxh_call(&a, FXH_I_InsXTime);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_TASK_AT));
	fxh_li(&a, 4, 1);                                        /* 1 ms */
	fxh_call(&a, FXH_I_PrimeTime);
	again = a.n;
	fxh_call_value(&a, FXH_I_NewPtr, 32, H_SCRATCH);
	fxh_call_word(&a, FXH_I_DisposePtr, H_SCRATCH, H_SCRATCH);
	fxh_get(&a, 3, H_TICKS);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, FXH_TICKS));
	fx_branch_to(&a, fx_emit(&a, 0x41800000), again, 0xFFFC);  /* blt again */
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_TASK_AT));
	fxh_call(&a, FXH_I_RmvTime);
	fxh_call0(&a, FXH_I_FreeMem, H_FREE11);
	fxh_li(&a, 3, 1);
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXH_OUT_AT));
	fxh_li(&a, 5, 4 * H_COUNT);
	fxh_call(&a, FXH_I_write);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, 4 * H_COUNT));        /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	/* long grow(long need): counts the call, asks for more than there is, notes GZSaveHnd, gives the reserve back once */
	entry_at = a.n;
	a.w[li_at] |= (4 * entry_at) & 0xFFFF;
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fxh_get(&a, 3, H_CALLS);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, 1));
	fxh_put(&a, 3, H_CALLS);
	fxh_call_value(&a, FXH_I_NewPtr, 0x01000000, H_NESTED);  /* too much, from inside: the function is not entered again */
	fxh_call0(&a, FXH_I_MemError, H_ENESTED);
	fxh_get(&a, 3, H_RESERVE);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	branch = fx_emit(&a, 0x41820000);                        /* beq: nothing to give, return 0 */
	fxh_call0(&a, FXH_I_GZSaveHnd, H_SAVED);
	fxh_call_word(&a, FXH_I_DisposeHandle, H_RESERVE, H_SCRATCH);
	fxh_li(&a, 3, 0);
	fxh_put(&a, 3, H_RESERVE);
	fxh_li(&a, 3, 1000000);
	grow = a.n;
	fx_branch_to(&a, branch, grow, 0xFFFC);
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	/* void tick(TMTask *): NewPtr(64), DisposePtr, one run more, and again in 1 ms */
	a.w[tick_li_at] |= (4 * a.n) & 0xFFFF;
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fxh_li(&a, 3, 64);
	fxh_call(&a, FXH_I_NewPtr);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 1, 56));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	branch = fx_emit(&a, 0x40820000);                        /* bne: it was allocated */
	fxh_get(&a, 3, H_TICK_FAILED);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, 1));
	fxh_put(&a, 3, H_TICK_FAILED);
	fx_branch_to(&a, branch, a.n, 0xFFFC);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 1, 56));
	fxh_call(&a, FXH_I_DisposePtr);
	fxh_get(&a, 3, H_TICKS);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, 1));
	fxh_put(&a, 3, H_TICKS);
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXH_TASK_AT));
	fxh_li(&a, 4, 1);
	fxh_call(&a, FXH_I_PrimeTime);
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app(b, FXH_MAX, a.w, a.n, FXH_DATA_LEN, names, FXH_IMPORTS, &data);
	(void)data;
	return len;
}

#endif
