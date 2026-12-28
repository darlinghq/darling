/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The vertical retrace fixture: a PEF application installs a vertical retrace task with VInstall (Inside Macintosh: Devices, "Vertical
   Retrace Manager": the VBLTask record is qLink, qType, vblAddr, vblCount, vblPhase; the task takes the record in a register, re-arms itself by
   setting vblCount again, and runs once for each retrace interrupt) and then waits in a loop of its own code, with no call of the Toolbox in it,
   until the task has counted 30 retraces. The task adds one to a counter in the data section and stores the record it was given. A program
   like this can only end if the task runs at the retrace, between two instructions of the loop, and not when the program calls the Toolbox.
   Its main calls, from InterfaceLib, TickCount, VInstall, GetVBLQHdr and VRemove, and writes the 28 bytes of results to file 1 with StdCLib's write (words of
   the guest's big-endian order):
     0 the counter    1 the record the task was given    2 the ticks TickCount counted while the loop ran    3 the address of the record
     4 what VInstall returned (the low halfword is the OSErr)    5 1 if the task was entered while it was running
     6 qHead of the queue GetVBLQHdr returns, read after VInstall
   It returns 0 if write wrote all of it. tests/ppc-cfm/check_vbl_pef.sh checks the values. Built like fixture_drvq.h. The task's procedure is the
   transition vector itself, which an application built for CarbonLib passes as the vblAddr. The vbl-rd variant passes a routine descriptor that
   main fills in in the data section, as a program does that builds its descriptors as static data (Inside Macintosh: PowerPC System Software,
   "Mixed Mode Manager": goMixedModeTrap, version, flags, the selector fields and routineCount, then one routine record of procInfo, ISA
   kPowerPCISA and the transition vector of the routine). */
#ifndef FIXTURE_VBL_H
#define FIXTURE_VBL_H

#include "fixture.h"

enum {
	FXVB_MAX = 2048,
	FXVB_IMPORTS = 5,       /* TickCount, VInstall, VRemove, GetVBLQHdr from InterfaceLib, then StdCLib's write */
	FXVB_SLOTS_AT = 8,
	FXVB_VECTOR_AT = 32,    /* the task's transition vector, made by main at run time */
	FXVB_TASK_AT = 40,      /* the VBLTask: qLink 0, qType 4, vblAddr 6, vblCount 10, vblPhase 12 */
	FXVB_COUNT_AT = 56, FXVB_ARG_AT = 60, FXVB_START_AT = 64, FXVB_INSIDE_AT = 68,
	FXVB_OUT_AT = 72, FXVB_OUT_LEN = 28,
	FXVB_RD_AT = FXVB_OUT_AT + FXVB_OUT_LEN, FXVB_RD_LEN = 32,  /* the routine descriptor of the vbl-rd variant */
	FXVB_DATA_LEN = FXVB_RD_AT + FXVB_RD_LEN,
	FXVB_VBL_PROC_INFO = 0x9802,  /* register based, the task in A0 */
	FXVB_TICKS = 30,
	FXVB_OP_STH = 44,
	FXVB_I_TICKCOUNT = 0, FXVB_I_VINSTALL, FXVB_I_VREMOVE, FXVB_I_GETVBLQHDR, FXVB_I_WRITE,
};

static void fxvb_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXVB_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxvb_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* out[index] = the word at offset(r2) */
static void fxvb_out(struct fx_asm *a, int offset, unsigned index)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 2, offset));
	fx_emit(a, fx_d(FX_OP_STW, 5, 2, FXVB_OUT_AT + 4 * (int)index));
}

/* the word at offset(r2) = value */
static void fxvb_word(struct fx_asm *a, int offset, uint32_t value)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, 5, 0, (int)(value >> 16)));
	fx_emit(a, fx_d(FX_OP_ORI, 5, 5, (int)(value & 0xFFFFu)));
	fx_emit(a, fx_d(FX_OP_STW, 5, 2, offset));
}

/* Returns the length of the fixture, 0 if it does not fit. With static_descriptor the task's vblAddr is a routine descriptor in the data
   section that holds the transition vector. */
static size_t fx_vbl(uint8_t *b, int static_descriptor)
{
	static const char *const names[FXVB_IMPORTS] = { "TickCount", "VInstall", "VRemove", "GetVBLQHdr", "write" };
	struct fx_asm a;
	uint8_t *data;
	unsigned bcl, delta_at, loop, back, task;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));
	fxvb_call(&a, FXVB_I_TICKCOUNT);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXVB_START_AT));
	/* the task's transition vector {the task's code, r2}: the code address is relative to this point (bcl 20,31,$+4; mflr) */
	bcl = fx_emit(&a, 0x429F0005u);
	fx_emit(&a, 0x7CA802A6u);                                   /* mflr r5 */
	delta_at = fx_emit(&a, fx_d(FX_OP_ADDI, 5, 5, 0));          /* addi r5, r5, task - this point */
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_VECTOR_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 2, 2, FXVB_VECTOR_AT + 4));
	if (static_descriptor) {
		/* goMixedModeTrap 0xAAFE, version 7, flags 0; reserved 0; selector fields and routineCount 0 (one record); the record: procInfo,
		   reserved 0, ISA 1 (kPowerPCISA), routineFlags 0, the transition vector, reserved 0, selector 0 */
		fxvb_word(&a, FXVB_RD_AT, 0xAAFE0700u);
		fxvb_word(&a, FXVB_RD_AT + 12, FXVB_VBL_PROC_INFO);
		fxvb_word(&a, FXVB_RD_AT + 16, 0x00010000u);
		fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXVB_VECTOR_AT));
		fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_RD_AT + 20));
	}
	/* the record: qType 1 (vType), vblAddr the vector, vblCount 1 (the task runs at the next retrace), vblPhase 0 */
	fxvb_li(&a, 5, 1);
	fx_emit(&a, fx_d(FXVB_OP_STH, 5, 2, FXVB_TASK_AT + 4));
	fx_emit(&a, fx_d(FXVB_OP_STH, 5, 2, FXVB_TASK_AT + 10));
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, static_descriptor ? FXVB_RD_AT : FXVB_VECTOR_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_TASK_AT + 6));
	fxvb_li(&a, 5, 0);
	fx_emit(&a, fx_d(FXVB_OP_STH, 5, 2, FXVB_TASK_AT + 12));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_COUNT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXVB_TASK_AT));
	fxvb_call(&a, FXVB_I_VINSTALL);
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXVB_OUT_AT + 16));
	/* qHead is two bytes into the header */
	fxvb_call(&a, FXVB_I_GETVBLQHDR);
	fx_emit(&a, fx_d(FX_OP_LWZ, 5, 3, 2));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_OUT_AT + 24));
	/* the wait: three instructions, no call */
	loop = fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, FXVB_COUNT_AT));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 4, FXVB_TICKS));           /* cmpwi cr0, r4, 30 */
	back = fx_emit(&a, 0x41800000u);                            /* blt loop */
	fx_branch_to(&a, back, loop, 0xFFFCu);
	fxvb_call(&a, FXVB_I_TICKCOUNT);
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, FXVB_START_AT));
	fx_emit(&a, fx_x(FX_XO_SUBF, 3, 4, 3));                     /* subf r3, r4, r3 */
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXVB_OUT_AT + 8));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 2, FXVB_TASK_AT));
	fxvb_call(&a, FXVB_I_VREMOVE);
	fxvb_out(&a, FXVB_COUNT_AT, 0);
	fxvb_out(&a, FXVB_ARG_AT, 1);
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 2, FXVB_TASK_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 5, 2, FXVB_OUT_AT + 12));
	fxvb_li(&a, 3, 1);                                           /* write(1, out, 28) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 2, FXVB_OUT_AT));
	fxvb_li(&a, 5, FXVB_OUT_LEN);
	fxvb_call(&a, FXVB_I_WRITE);
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXVB_OUT_LEN));          /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);
	/* the task: r3 is the record, r2 the vector's TOC (the data section); it counts, keeps the record, and re-arms itself */
	/* a task that is slow (about six million instructions, longer than a retrace on the interpreter) and notes if it is entered while it is
	   already running: a task is not run inside itself */
	task = fx_emit(&a, fx_d(FX_OP_LWZ, 6, 2, FXVB_INSIDE_AT));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 6, 0));
	fx_emit(&a, 0x4182000Cu);                                   /* beq .+12 */
	fxvb_li(&a, 7, 1);
	fx_emit(&a, fx_d(FX_OP_STW, 7, 2, FXVB_OUT_AT + 20));
	fxvb_li(&a, 6, 1);
	fx_emit(&a, fx_d(FX_OP_STW, 6, 2, FXVB_INSIDE_AT));
	fx_emit(&a, fx_d(FX_OP_ADDIS, 8, 0, 96));
	fx_emit(&a, 0x7D0903A6u);                                   /* mtctr r8 */
	fx_emit(&a, 0x42000000u);                                   /* bdnz . */
	fxvb_li(&a, 6, 0);
	fx_emit(&a, fx_d(FX_OP_STW, 6, 2, FXVB_INSIDE_AT));
	fx_emit(&a, fx_d(FX_OP_LWZ, 4, 2, FXVB_COUNT_AT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 4, 1));
	fx_emit(&a, fx_d(FX_OP_STW, 4, 2, FXVB_COUNT_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXVB_ARG_AT));
	fxvb_li(&a, 5, 1);
	fx_emit(&a, fx_d(FXVB_OP_STH, 5, 3, 10));
	fx_emit(&a, FX_BLR);
	a.w[delta_at] |= (uint32_t)((int)(task - (bcl + 1)) * 4) & 0xFFFFu;

	len = fx_import_app(b, FXVB_MAX, a.w, a.n, FXVB_DATA_LEN, names, FXVB_IMPORTS, &data);
	(void)data;
	return len;
}

#endif
