/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The old-style File Manager fixture: a PEF application that makes the calls of InterfaceLib that name a file by a name and a volume or working
   directory reference number, and the asynchronous forms (Inside Macintosh: Files, "Summary of the File Manager"; SetFVers: Inside Macintosh
   volume II). The PowerPC code is a loop over a table of steps in the data section: a step is a call with up to four arguments, or a look at or
   change of the data. Each step leaves one word, and the program writes the words to file 1. make_fixture writes what each word has to be to
   <fixture>.expect, a line "<kind> <value> <label>" per step; check_file_old_pef.sh compares them. The default directory is the fixture's own
   folder, where the script leaves old_noaccess (mode 000) and the folder old_ro (mode 555) with the file f in it. Built like fixture_fcb.h. */
#ifndef FIXTURE_FILEOLD_H
#define FIXTURE_FILEOLD_H

#include <stdio.h>

#include "fixture.h"

enum {
	FXO_IMPORTS_MAX = 128, FXO_STEPS_MAX = 1024, FXO_DATA_MAX = 0xF000, FXO_MAX = FXO_DATA_MAX + 0x2000,
	FXO_BLOCK = 128,
	/* offsets in the data section */
	FXO_SLOTS_AT = 8,
	FXO_TV_AT = FXO_SLOTS_AT + 4 * FXO_IMPORTS_MAX,    /* the transition vector of the completion routine */
	FXO_COUNT_AT = FXO_TV_AT + 8,                      /* how often it ran */
	FXO_ARG_AT = FXO_COUNT_AT + 4,                     /* the offset of the block it was last given */
	FXO_FREE_AT = FXO_ARG_AT + 4,
	/* operations of a step; a call is the offset of the import's slot, which is at least FXO_SLOTS_AT */
	FXO_PEEKW = 1, FXO_PEEKH = 2, FXO_SETP = 3, FXO_COPYH = 4,
	/* the flags of a step's arguments: argument i is the address of data at that offset, or the halfword at that offset */
	FXO_ADDR = 1, FXO_HALF = 16,
	FXO_STEP = 24,
};

struct fxo {
	const char *names[FXO_IMPORTS_MAX];
	unsigned imports, steps, block_free;
	uint32_t step[FXO_STEPS_MAX][6];
	char expect[FXO_STEPS_MAX][128];
	uint8_t init[FXO_DATA_MAX];    /* the data that is there from the start */
	unsigned completions;          /* how many completion routines have run so far */
};

static unsigned fxo_alloc(struct fxo *f, unsigned size)
{
	unsigned at = f->block_free;

	f->block_free = (at + size + 7) & ~7u;
	if (f->block_free > FXO_DATA_MAX)
		abort();
	return at;
}

static unsigned fxo_import(struct fxo *f, const char *name)
{
	unsigned i;

	for (i = 0; i < f->imports; i++)
		if (strcmp(f->names[i], name) == 0)
			break;
	if (i == f->imports) {
		if (f->imports == FXO_IMPORTS_MAX - 1)
			abort();
		f->names[f->imports++] = name;
	}
	return FXO_SLOTS_AT + 4 * i;
}

/* kind: "err" the OSErr in the low half, "word" the whole word, "nonzero" a low half that is not 0, "positive" a word above 0, "any" */
static void fxo_step(struct fxo *f, uint32_t op, uint32_t flags, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, const char *kind,
	long value, const char *label)
{
	uint32_t *s;

	if (f->steps == FXO_STEPS_MAX)
		abort();
	s = f->step[f->steps];
	s[0] = op; s[1] = flags; s[2] = a0; s[3] = a1; s[4] = a2; s[5] = a3;
	snprintf(f->expect[f->steps], sizeof f->expect[0], "%s %ld %s", kind, value, label);
	f->steps++;
}

static unsigned fxo_string(struct fxo *f, const char *s)
{
	unsigned n = (unsigned)strlen(s), at = fxo_alloc(f, n + 1);

	f->init[at] = (uint8_t)n;
	memcpy(f->init + at + 1, s, n);
	return at;
}

static void fxo_w(struct fxo *f, unsigned at, uint32_t v) { fx_put32(f->init + at, v); }
static void fxo_h(struct fxo *f, unsigned at, unsigned v) { fx_put16(f->init + at, (uint16_t)v); }

static void fxo_setp(struct fxo *f, unsigned at, unsigned target)
{
	fxo_step(f, FXO_SETP, 0, at, target, 0, 0, "any", 0, "pointer");
}

static void fxo_peekh(struct fxo *f, unsigned at, const char *kind, long value, const char *label)
{
	fxo_step(f, FXO_PEEKH, 0, at, 0, 0, 0, kind, value, label);
}

static void fxo_peekw(struct fxo *f, unsigned at, const char *kind, long value, const char *label)
{
	fxo_step(f, FXO_PEEKW, 0, at, 0, 0, 0, kind, value, label);
}

/* A parameter block with ioNamePtr (name, or 0) and ioVRefNum */
static unsigned fxo_block(struct fxo *f, unsigned name, int vref)
{
	unsigned at = fxo_alloc(f, FXO_BLOCK);

	if (name != 0)
		fxo_setp(f, at + 18, name);
	fxo_h(f, at + 22, (unsigned)vref);
	return at;
}

/* name(&block), which answers err */
static void fxo_pb(struct fxo *f, const char *name, unsigned block, int err)
{
	fxo_step(f, fxo_import(f, name), FXO_ADDR, block, 0, 0, 0, "err", err, name);
}

/* name(&block) with the completion routine: the answer, ioResult, and that the routine ran once, with the block */
static void fxo_async(struct fxo *f, const char *name, unsigned block, int err)
{
	fxo_setp(f, block + 12, FXO_TV_AT);
	fxo_pb(f, name, block, err);
	fxo_peekh(f, block + 16, "err", err, name);
	f->completions++;
	fxo_peekw(f, FXO_COUNT_AT, "word", (long)f->completions, name);
	fxo_peekw(f, FXO_ARG_AT, "word", (long)block, name);
}

/* FSClose of the reference number in the halfword at ref */
static void fxo_close(struct fxo *f, unsigned ref)
{
	fxo_step(f, fxo_import(f, "FSClose"), FXO_HALF, ref, 0, 0, 0, "err", 0, "FSClose");
}

/* a block of the call that opens a fork, which must succeed and answer a reference number; it is closed again */
static void fxo_opens(struct fxo *f, const char *name, unsigned block, int async)
{
	if (async)
		fxo_async(f, name, block, 0);
	else
		fxo_pb(f, name, block, 0);
	fxo_peekh(f, block + 24, "nonzero", 0, name);
	fxo_close(f, block + 24);
}

/* A new block with the reference number of the file that block has open */
static unsigned fxo_refblock(struct fxo *f, unsigned block)
{
	unsigned at = fxo_block(f, 0, 0);

	fxo_step(f, FXO_COPYH, 0, at + 24, block + 24, 0, 0, "any", 0, "copy");
	return at;
}

/* The calls with a vRefNum and a dirID, and those with an FSSpec, given a working directory reference number and the directory ID 0 (Inside Macintosh:
   Files, "Working Directories"): the item is in the directory of the working directory, which is not the default directory. all is a parameter block
   that has the number of a working directory for the default directory in ioVRefNum. */
static void fxo_working_directory(struct fxo *f, unsigned all)
{
	enum { FNF = -43, TEXT = 0x54455854, V = FXO_HALF, N = FXO_ADDR << 2 };
	unsigned folder = fxo_string(f, "old_wd"), in = fxo_string(f, "in"), in2 = fxo_string(f, "in2"), res = fxo_string(f, "res");
	unsigned path = fxo_string(f, ":old_wd:in"), dirid = fxo_alloc(f, 4), info = fxo_alloc(f, 16), spec = fxo_alloc(f, 72), wd, b, i;
	static const char *const pb[] = { "PBHGetFInfoSync", "PBHSetFLockSync", "PBHRstFLockSync", "PBGetCatInfoSync", "PBHGetVInfoSync", "PBFlushVolSync" };

	fxo_step(f, fxo_import(f, "DirCreate"), V | N | FXO_ADDR << 3, all + 22, 0, folder, dirid, "err", 0, "DirCreate");
	wd = fxo_block(f, 0, 0);
	fxo_step(f, FXO_COPYH, 0, wd + 48, dirid, 0, 0, "any", 0, "copy");
	fxo_step(f, FXO_COPYH, 0, wd + 50, dirid + 2, 0, 0, "any", 0, "copy");
	fxo_w(f, wd + 28, 0x6F6C6477);
	fxo_pb(f, "PBOpenWDSync", wd, 0);
	/* the fifth argument, the type, is whatever is in the register */
	fxo_step(f, fxo_import(f, "HCreate"), V | N, wd + 22, 0, in, TEXT, "err", 0, "HCreate, working directory");
	fxo_pb(f, "PBGetFInfoSync", fxo_block(f, path, 0), 0);
	fxo_pb(f, "PBGetFInfoSync", fxo_block(f, in, 0), FNF);
	fxo_step(f, fxo_import(f, "HGetFInfo"), V | N | FXO_ADDR << 3, wd + 22, 0, in, info, "err", 0, "HGetFInfo, working directory");
	fxo_step(f, fxo_import(f, "HSetFInfo"), V | N | FXO_ADDR << 3, wd + 22, 0, in, info, "err", 0, "HSetFInfo, working directory");
	fxo_step(f, fxo_import(f, "HSetFLock"), V | N, wd + 22, 0, in, 0, "err", 0, "HSetFLock, working directory");
	fxo_step(f, fxo_import(f, "HRstFLock"), V | N, wd + 22, 0, in, 0, "err", 0, "HRstFLock, working directory");
	fxo_step(f, fxo_import(f, "HRename"), V | N | FXO_ADDR << 3, wd + 22, 0, in, in2, "err", 0, "HRename, working directory");
	fxo_step(f, fxo_import(f, "HRename"), V | N | FXO_ADDR << 3, wd + 22, 0, in2, in, "err", 0, "HRename back, working directory");
	fxo_step(f, fxo_import(f, "FSMakeFSSpec"), V | N | FXO_ADDR << 3, wd + 22, 0, in, spec, "err", 0, "FSMakeFSSpec, working directory");
	fxo_step(f, fxo_import(f, "HCreateResFile"), V | N, wd + 22, 0, res, 0, "any", 0, "HCreateResFile, working directory");
	fxo_step(f, fxo_import(f, "HOpenResFile"), V | N, wd + 22, 0, res, 1, "positive", 0, "HOpenResFile, working directory");
	for (i = 0; i < sizeof pb / sizeof pb[0]; i++) {
		b = fxo_block(f, i < 4 ? in : 0, 0);
		fxo_step(f, FXO_COPYH, 0, b + 22, wd + 22, 0, 0, "any", 0, "copy");
		fxo_pb(f, pb[i], b, 0);
	}
	/* a specification made of the number, 0 and the name */
	spec = fxo_alloc(f, 72);
	f->init[spec + 6] = 2;
	memcpy(f->init + spec + 7, "in", 2);
	fxo_step(f, FXO_COPYH, 0, spec, wd + 22, 0, 0, "any", 0, "copy");
	fxo_step(f, fxo_import(f, "FSpGetFInfo"), FXO_ADDR | FXO_ADDR << 1, spec, info, 0, 0, "err", 0, "FSpGetFInfo, working directory");
	fxo_step(f, fxo_import(f, "FSpSetFLock"), FXO_ADDR, spec, 0, 0, 0, "err", 0, "FSpSetFLock, working directory");
	fxo_step(f, fxo_import(f, "FSpRstFLock"), FXO_ADDR, spec, 0, 0, 0, "err", 0, "FSpRstFLock, working directory");
	fxo_step(f, fxo_import(f, "FSpDelete"), FXO_ADDR, spec, 0, 0, 0, "err", 0, "FSpDelete, working directory");
	fxo_step(f, fxo_import(f, "HDelete"), V | N, wd + 22, 0, in, 0, "err", FNF, "HDelete, working directory, no such file");
	/* the default directory, there and back */
	fxo_step(f, fxo_import(f, "HSetVol"), FXO_HALF << 1, 0, wd + 22, 0, 0, "err", 0, "HSetVol, working directory");
	fxo_pb(f, "PBGetFInfoSync", fxo_block(f, res, 0), 0);
	fxo_step(f, fxo_import(f, "HSetVol"), FXO_HALF << 1, 0, all + 22, 0, 0, "err", 0, "HSetVol back");
	fxo_pb(f, "PBGetFInfoSync", fxo_block(f, res, 0), FNF);
	fxo_pb(f, "PBCloseWDSync", wd, 0);
	fxo_step(f, fxo_import(f, "HDelete"), V | N, wd + 22, 0, res, 0, "err", -35, "HDelete, closed working directory");
}

static void fxo_scenario(struct fxo *f)
{
	enum { TEXT = 0x54455854, TTXT = 0x74747874, FBSY = -47, DUPFN = -48, FNF = -43, NSV = -35, PARAM = -50, NSDRV = -56, AFPDENIED = -5000,
		RFNUM = -51, BAD_VREF = -999, CLOSED_WD = -32730 };
	static const char *const opens_sync[] = { "PBOpenRFSync", "PBOpenDFSync" };
	static const char *const opens_async[] = { "PBOpenAsync", "PBOpenRFAsync", "PBOpenDFAsync", "PBHOpenAsync", "PBHOpenRFAsync",
		"PBHOpenDFAsync", "PBHOpenDenyAsync", "PBHOpenRFDenyAsync" };
	/* the calls that look a file up, for the missing file and the missing volume */
	static const char *const sync[] = { "PBOpenRFSync", "PBOpenDFSync", "PBGetFInfoSync", "PBSetFInfoSync", "PBRenameSync", "PBSetFLockSync",
		"PBRstFLockSync", "PBSetFVersSync", "PBOpenSync", "PBDeleteSync" };
	static const char *const async[] = { "PBOpenAsync", "PBOpenRFAsync", "PBOpenDFAsync", "PBGetFInfoAsync", "PBSetFInfoAsync",
		"PBRenameAsync", "PBSetFLockAsync", "PBRstFLockAsync", "PBSetFVersAsync", "PBDeleteAsync", "PBHOpenAsync", "PBHDeleteAsync" };
	unsigned t1 = fxo_string(f, "old_t1"), t2 = fxo_string(f, "old_t2"), t3 = fxo_string(f, "old_t3"), nope = fxo_string(f, "old_nope");
	unsigned noaccess = fxo_string(f, "old_noaccess"), ro_new = fxo_string(f, ":old_ro:new"), ro_f = fxo_string(f, ":old_ro:f");
	unsigned dir = fxo_string(f, "old_dir"), ro_g = fxo_string(f, "g"), vname = fxo_alloc(f, 64), ref = fxo_alloc(f, 4), vref = fxo_alloc(f, 4);
	unsigned dirid = fxo_alloc(f, 4), proc = fxo_alloc(f, 4), freeb = fxo_alloc(f, 4), count = fxo_alloc(f, 4), spec = fxo_alloc(f, 80);
	unsigned buf = fxo_alloc(f, 32), b, b2, path, wd, i;

	/* create */
	b = fxo_block(f, t1, 0);
	fxo_pb(f, "PBCreateSync", b, 0);
	fxo_pb(f, "PBCreateSync", b, DUPFN);

	/* the high-level opens, with fsCurPerm */
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_ADDR << 2, t1, 0, ref, 0, "err", 0, "OpenRF");
	fxo_peekh(f, ref, "nonzero", 0, "OpenRF reference number");
	fxo_close(f, ref);
	fxo_step(f, fxo_import(f, "OpenDF"), FXO_ADDR | FXO_ADDR << 2, t1, 0, ref, 0, "err", 0, "OpenDF");
	fxo_peekh(f, ref, "nonzero", 0, "OpenDF reference number");
	fxo_close(f, ref);

	for (i = 0; i < sizeof opens_sync / sizeof opens_sync[0]; i++)
		fxo_opens(f, opens_sync[i], fxo_block(f, t1, 0), 0);
	for (i = 0; i < sizeof opens_async / sizeof opens_async[0]; i++)
		fxo_opens(f, opens_async[i], fxo_block(f, t1, 0), 1);

	/* Finder information, lock, version, rename */
	b = fxo_block(f, t1, 0);
	fxo_w(f, b + 32, TEXT);
	fxo_w(f, b + 36, TTXT);
	fxo_pb(f, "PBSetFInfoSync", b, 0);
	b = fxo_block(f, t1, 0);
	fxo_pb(f, "PBGetFInfoSync", b, 0);
	fxo_peekw(f, b + 32, "word", TEXT, "PBGetFInfoSync type");
	b = fxo_block(f, t1, 0);
	fxo_async(f, "PBGetFInfoAsync", b, 0);
	fxo_peekw(f, b + 36, "word", TTXT, "PBGetFInfoAsync creator");
	b = fxo_block(f, t1, 0);
	fxo_w(f, b + 32, TEXT);
	fxo_async(f, "PBSetFInfoAsync", b, 0);
	b = fxo_block(f, t1, 0);
	fxo_pb(f, "PBSetFLockSync", b, 0);
	fxo_pb(f, "PBRstFLockSync", b, 0);
	fxo_pb(f, "PBSetFVersSync", b, 0);
	fxo_async(f, "PBSetFLockAsync", b, 0);
	fxo_async(f, "PBRstFLockAsync", b, 0);
	fxo_async(f, "PBSetFVersAsync", b, 0);
	b = fxo_block(f, t1, 0);
	fxo_setp(f, b + 28, t2);
	fxo_pb(f, "PBRenameSync", b, 0);
	b = fxo_block(f, t2, 0);
	fxo_setp(f, b + 28, t1);
	fxo_async(f, "PBRenameAsync", b, 0);
	/* a block of its own for each: the call that reads the Finder information answers the file number in ioDirID */
	fxo_async(f, "PBHGetFInfoAsync", fxo_block(f, t1, 0), 0);
	fxo_async(f, "PBHSetFInfoAsync", fxo_block(f, t1, 0), 0);
	fxo_async(f, "PBHSetFLockAsync", fxo_block(f, t1, 0), 0);
	fxo_async(f, "PBHRstFLockAsync", fxo_block(f, t1, 0), 0);

	/* the default volume and working directories */
	b = fxo_block(f, 0, 0);
	fxo_pb(f, "PBGetVolSync", b, 0);
	b2 = fxo_block(f, 0, 0);
	fxo_step(f, FXO_COPYH, 0, b2 + 22, b + 22, 0, 0, "any", 0, "copy");
	fxo_pb(f, "PBSetVolSync", b2, 0);
	fxo_async(f, "PBSetVolAsync", b2, 0);
	b = fxo_block(f, 0, 0);
	fxo_async(f, "PBGetVolAsync", b, 0);
	fxo_async(f, "PBHGetVolAsync", fxo_block(f, 0, 0), 0);
	b2 = fxo_block(f, 0, 0);
	fxo_step(f, FXO_COPYH, 0, b2 + 22, b + 22, 0, 0, "any", 0, "copy");
	fxo_async(f, "PBHSetVolAsync", b2, 0);
	wd = fxo_block(f, 0, 0);
	fxo_w(f, wd + 28, 0x6F6C6466);  /* ioWDProcID 'oldf' */
	fxo_pb(f, "PBOpenWDSync", wd, 0);
	fxo_peekh(f, wd + 22, "nonzero", 0, "working directory");
	b = fxo_block(f, t1, 0);
	fxo_step(f, FXO_COPYH, 0, b + 22, wd + 22, 0, 0, "any", 0, "copy");
	fxo_opens(f, "PBOpenRFSync", b, 0);
	b = fxo_block(f, t1, 0);
	fxo_step(f, FXO_COPYH, 0, b + 22, wd + 22, 0, 0, "any", 0, "copy");
	fxo_opens(f, "PBOpenSync", b, 0);
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_HALF << 1 | FXO_ADDR << 2, t1, wd + 22, ref, 0, "err", 0, "OpenRF, working directory");
	fxo_close(f, ref);
	fxo_step(f, fxo_import(f, "GetWDInfo"), FXO_HALF | FXO_ADDR << 1 | FXO_ADDR << 2 | FXO_ADDR << 3, wd + 22, vref, dirid, proc, "err", 0, "GetWDInfo");
	fxo_peekw(f, proc, "word", 0x6F6C6466, "GetWDInfo procID");
	fxo_peekw(f, dirid, "positive", 0, "GetWDInfo dirID");
	b = fxo_block(f, 0, 0);
	fxo_step(f, FXO_COPYH, 0, b + 22, wd + 22, 0, 0, "any", 0, "copy");
	fxo_async(f, "PBGetWDInfoAsync", b, 0);
	fxo_working_directory(f, wd);
	fxo_pb(f, "PBCloseWDSync", wd, 0);
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_HALF << 1 | FXO_ADDR << 2, t1, wd + 22, ref, 0, "err", NSV, "OpenRF, closed working directory");
	b = fxo_block(f, 0, 0);
	fxo_async(f, "PBOpenWDAsync", b, 0);
	fxo_async(f, "PBCloseWDAsync", b, 0);
	fxo_pb(f, "PBCloseWDSync", fxo_block(f, 0, CLOSED_WD), RFNUM);

	/* volumes */
	fxo_step(f, fxo_import(f, "GetVInfo"), FXO_ADDR << 1 | FXO_ADDR << 2 | FXO_ADDR << 3, 0, vname, vref, freeb, "err", 0, "GetVInfo");
	fxo_peekh(f, vref, "nonzero", 0, "GetVInfo vRefNum");
	fxo_peekw(f, freeb, "positive", 0, "GetVInfo freeBytes");
	fxo_step(f, fxo_import(f, "GetVInfo"), FXO_ADDR << 1 | FXO_ADDR << 2 | FXO_ADDR << 3, (uint32_t)BAD_VREF, vname, vref, freeb, "err", NSV,
		"GetVInfo, no such volume");
	fxo_pb(f, "PBGetVInfoSync", fxo_block(f, 0, 0), 0);
	fxo_async(f, "PBGetVInfoAsync", fxo_block(f, 0, 0), 0);
	fxo_async(f, "PBHGetVInfoAsync", fxo_block(f, 0, 0), 0);
	fxo_async(f, "PBHGetVolParmsAsync", fxo_block(f, 0, 0), PARAM);
	fxo_pb(f, "PBSetVInfoSync", fxo_block(f, 0, 0), 0);
	fxo_async(f, "PBSetVInfoAsync", fxo_block(f, 0, 0), 0);
	fxo_async(f, "PBFlushVolAsync", fxo_block(f, 0, 0), 0);
	fxo_step(f, fxo_import(f, "UnmountVol"), 0, 0, 0, 0, 0, "err", FBSY, "UnmountVol, startup volume");
	fxo_step(f, fxo_import(f, "UnmountVol"), 0, 0, (uint32_t)BAD_VREF, 0, 0, "err", NSV, "UnmountVol, no such volume");
	fxo_step(f, fxo_import(f, "Eject"), 0, 0, (uint32_t)BAD_VREF, 0, 0, "err", NSV, "Eject, no such volume");
	fxo_pb(f, "PBEject", fxo_block(f, 0, BAD_VREF), NSV);
	fxo_pb(f, "PBOffLine", fxo_block(f, 0, BAD_VREF), NSV);
	fxo_pb(f, "PBMountVol", fxo_block(f, 0, 999), NSDRV);

	/* file specifications from a block */
	b = fxo_block(f, t1, 0);
	fxo_setp(f, b + 28, spec);
	fxo_pb(f, "PBMakeFSSpecSync", b, 0);
	fxo_async(f, "PBMakeFSSpecAsync", b, 0);
	b = fxo_block(f, nope, 0);
	fxo_setp(f, b + 28, spec);
	fxo_pb(f, "PBMakeFSSpecSync", b, FNF);

	/* create, move and delete */
	fxo_async(f, "PBCreateAsync", fxo_block(f, t3, 0), 0);
	b = fxo_block(f, t3, 0);
	fxo_async(f, "PBDeleteAsync", b, 0);
	fxo_async(f, "PBHCreateAsync", fxo_block(f, t3, 0), 0);
	b = fxo_block(f, t3, 0);
	fxo_setp(f, b + 28, t2);
	fxo_async(f, "PBHRenameAsync", b, 0);
	fxo_async(f, "PBDirCreateAsync", fxo_block(f, dir, 0), 0);
	b = fxo_block(f, t2, 0);
	fxo_setp(f, b + 28, dir);
	fxo_async(f, "PBCatMoveAsync", b, 0);
	path = fxo_string(f, ":old_dir:old_t2");
	fxo_async(f, "PBHDeleteAsync", fxo_block(f, path, 0), 0);

	/* an open file: a block of its own for each call, with the reference number of the first */
	b = fxo_block(f, t1, 0);
	fxo_pb(f, "PBOpenDFSync", b, 0);
	b2 = fxo_refblock(f, b);
	fxo_w(f, b2 + 28, 10);                      /* ioMisc: the end of file */
	fxo_async(f, "PBSetEOFAsync", b2, 0);
	b2 = fxo_refblock(f, b);
	fxo_async(f, "PBGetEOFAsync", b2, 0);
	fxo_peekw(f, b2 + 28, "word", 10, "PBGetEOFAsync end of file");
	b2 = fxo_refblock(f, b);
	fxo_h(f, b2 + 44, 1);                       /* ioPosMode: from the start, ioPosOffset 0 */
	fxo_async(f, "PBSetFPosAsync", b2, 0);
	fxo_async(f, "PBGetFPosAsync", fxo_refblock(f, b), 0);
	memcpy(f->init + buf, "abcd", 4);
	b2 = fxo_refblock(f, b);
	fxo_setp(f, b2 + 32, buf);
	fxo_w(f, b2 + 36, 4);
	fxo_h(f, b2 + 44, 1);
	fxo_async(f, "PBWriteAsync", b2, 0);
	fxo_peekw(f, b2 + 40, "word", 4, "PBWriteAsync ioActCount");
	b2 = fxo_refblock(f, b);
	fxo_setp(f, b2 + 32, buf + 8);
	fxo_w(f, b2 + 36, 4);
	fxo_h(f, b2 + 44, 1);
	fxo_async(f, "PBReadAsync", b2, 0);
	fxo_peekw(f, buf + 8, "word", 0x61626364, "PBReadAsync data");
	b2 = fxo_refblock(f, b);
	fxo_w(f, b2 + 36, 16);
	fxo_h(f, b2 + 44, 1);
	fxo_async(f, "PBLockRangeAsync", b2, 0);
	fxo_async(f, "PBUnlockRangeAsync", b2, 0);
	fxo_async(f, "PBAllocateAsync", b2, 0);
	/* Darling's File Manager has no contiguous space to give (dskFulErr), so these ask for none */
	fxo_async(f, "PBAllocContigAsync", fxo_refblock(f, b), 0);
	fxo_step(f, fxo_import(f, "AllocContig"), FXO_HALF | FXO_ADDR << 1, b + 24, count, 0, 0, "err", 0, "AllocContig");
	fxo_peekw(f, count, "word", 0, "AllocContig count");
	fxo_step(f, fxo_import(f, "AllocContig"), FXO_ADDR << 1, 999, count, 0, 0, "err", RFNUM, "AllocContig, no such file");
	fxo_async(f, "PBFlushFileAsync", fxo_refblock(f, b), 0);
	fxo_async(f, "PBCloseAsync", fxo_refblock(f, b), 0);

	/* a file that is not there */
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_ADDR << 2, nope, 0, ref, 0, "err", FNF, "OpenRF, missing");
	fxo_step(f, fxo_import(f, "OpenDF"), FXO_ADDR | FXO_ADDR << 2, nope, 0, ref, 0, "err", FNF, "OpenDF, missing");
	for (i = 0; i < sizeof sync / sizeof sync[0]; i++) {
		b = fxo_block(f, nope, 0);
		fxo_setp(f, b + 28, t3);
		fxo_pb(f, sync[i], b, FNF);
	}
	for (i = 0; i < sizeof async / sizeof async[0]; i++) {
		b = fxo_block(f, nope, 0);
		fxo_setp(f, b + 28, t3);
		fxo_async(f, async[i], b, FNF);
	}

	/* a volume that is not there */
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_ADDR << 2, t1, (uint32_t)BAD_VREF, ref, 0, "err", NSV, "OpenRF, no such volume");
	fxo_step(f, fxo_import(f, "OpenDF"), FXO_ADDR | FXO_ADDR << 2, t1, (uint32_t)BAD_VREF, ref, 0, "err", NSV, "OpenDF, no such volume");
	for (i = 0; i < sizeof sync / sizeof sync[0]; i++) {
		b = fxo_block(f, t1, BAD_VREF);
		fxo_setp(f, b + 28, t3);
		fxo_pb(f, sync[i], b, NSV);
	}
	for (i = 0; i < sizeof async / sizeof async[0]; i++) {
		b = fxo_block(f, t1, BAD_VREF);
		fxo_setp(f, b + 28, t3);
		fxo_async(f, async[i], b, NSV);
	}
	fxo_pb(f, "PBCreateSync", fxo_block(f, t3, BAD_VREF), NSV);
	fxo_pb(f, "PBSetVolSync", fxo_block(f, 0, BAD_VREF), NSV);
	fxo_pb(f, "PBOpenWDSync", fxo_block(f, 0, BAD_VREF), NSV);
	fxo_pb(f, "PBGetVInfoSync", fxo_block(f, 0, BAD_VREF), NSV);

	/* refused access: the file of mode 000, and the folder of mode 555 */
	fxo_step(f, fxo_import(f, "OpenRF"), FXO_ADDR | FXO_ADDR << 2, noaccess, 0, ref, 0, "err", AFPDENIED, "OpenRF, refused");
	fxo_step(f, fxo_import(f, "OpenDF"), FXO_ADDR | FXO_ADDR << 2, noaccess, 0, ref, 0, "err", AFPDENIED, "OpenDF, refused");
	for (i = 0; i < sizeof opens_sync / sizeof opens_sync[0]; i++)
		fxo_pb(f, opens_sync[i], fxo_block(f, noaccess, 0), AFPDENIED);
	fxo_pb(f, "PBOpenSync", fxo_block(f, noaccess, 0), AFPDENIED);
	fxo_async(f, "PBOpenAsync", fxo_block(f, noaccess, 0), AFPDENIED);
	fxo_async(f, "PBOpenRFAsync", fxo_block(f, noaccess, 0), AFPDENIED);
	fxo_pb(f, "PBCreateSync", fxo_block(f, ro_new, 0), AFPDENIED);
	fxo_async(f, "PBCreateAsync", fxo_block(f, ro_new, 0), AFPDENIED);
	b = fxo_block(f, ro_f, 0);
	fxo_setp(f, b + 28, ro_g);
	fxo_pb(f, "PBRenameSync", b, AFPDENIED);

	fxo_step(f, fxo_import(f, "PBOpenRFSync"), 0, 0, 0, 0, 0, "err", PARAM, "PBOpenRFSync of NIL");
	b = fxo_block(f, t1, 0);
	fxo_pb(f, "PBDeleteSync", b, 0);
}

/* rt = the address of the data at offset at, which may be past the reach of a displacement from r2 */
static void fxo_address(struct fx_asm *a, unsigned rt, unsigned at)
{
	fx_emit(a, fx_d(FX_OP_ADDIS, rt, 2, (int)((at + 0x8000) >> 16)));
	fx_emit(a, fx_d(FX_OP_ADDI, rt, rt, (int)(at & 0xFFFF)));
}

/* The code: main runs the steps of the table at steps_at, one word of output each at out_at, and writes them; the completion routine follows */
static void fxo_code(struct fx_asm *a, unsigned steps_at, unsigned out_at, unsigned steps, unsigned write_slot)
{
	enum { OP_LWZX = 23, OP_STWX = 151, OP_LHZX = 279, OP_STHX = 407, OP_ADD = 266, OP_SUBF = 40, OP_ANDI = 28,
		BEQ = 0x41820000, BNE = 0x40820000, B = 0x48000000, BCL_NEXT = 0x429F0005, MFLR_R4 = 0x7C8802A6 };
	unsigned loop, b_done[4], n_done = 0, br_peekw, br_peekh, br_setp, br_copyh, addi_tv, here, i;

#define FXO_BRANCH(at, op) a->w[at] = (op) | (((a->n - (at)) * 4) & ((op) == B ? 0x03FFFFFC : 0xFFFC))
	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -96));
	for (i = 28; i <= 30; i++)
		fx_emit(a, fx_d(FX_OP_STW, i, 1, 64 + 4 * (int)(i - 28)));
	/* the transition vector of the completion routine: its code and this data */
	fx_emit(a, BCL_NEXT);
	here = a->n;
	fx_emit(a, MFLR_R4);
	addi_tv = fx_emit(a, 0);
	fx_emit(a, fx_d(FX_OP_STW, 4, 2, FXO_TV_AT));
	fx_emit(a, fx_d(FX_OP_STW, 2, 2, FXO_TV_AT + 4));
	fxo_address(a, 30, steps_at);                           /* r30: the step */
	fxo_address(a, 29, out_at);                             /* r29: its word of output */
	fx_emit(a, fx_d(FX_OP_ADDI, 28, 0, (int)steps));        /* r28: the steps left */
	loop = a->n;
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 30, 0));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 0, FXO_PEEKW));
	br_peekw = fx_emit(a, 0);
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 0, FXO_PEEKH));
	br_peekh = fx_emit(a, 0);
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 0, FXO_SETP));
	br_setp = fx_emit(a, 0);
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 0, FXO_COPYH));
	br_copyh = fx_emit(a, 0);
	/* a call: r12 = the import's vector, r3 to r6 the arguments, made addresses or halfwords as the flags say */
	fx_emit(a, fx_x(OP_LWZX, 12, 2, 0));
	fx_emit(a, fx_d(FX_OP_LWZ, 11, 30, 4));
	for (i = 0; i < 4; i++)
		fx_emit(a, fx_d(FX_OP_LWZ, 3 + i, 30, 8 + 4 * (int)i));
	for (i = 0; i < 4; i++) {
		fx_emit(a, fx_d(OP_ANDI, 11, 0, FXO_ADDR << i));
		fx_emit(a, BEQ | 8);
		fx_emit(a, fx_x(OP_ADD, 3 + i, 3 + i, 2));
		fx_emit(a, fx_d(OP_ANDI, 11, 0, FXO_HALF << i));
		fx_emit(a, BEQ | 8);
		fx_emit(a, fx_x(OP_LHZX, 3 + i, 2, 3 + i));
	}
	fx_emit(a, fx_d(FX_OP_STW, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 12, 0));
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 12, 4));
	fx_emit(a, FX_MTCTR_R0);
	fx_emit(a, FX_BCTRL);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	b_done[n_done++] = fx_emit(a, 0);
	FXO_BRANCH(br_peekw, BEQ);
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 30, 8));
	fx_emit(a, fx_x(OP_LWZX, 3, 2, 4));
	b_done[n_done++] = fx_emit(a, 0);
	FXO_BRANCH(br_peekh, BEQ);
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 30, 8));
	fx_emit(a, fx_x(OP_LHZX, 3, 2, 4));
	b_done[n_done++] = fx_emit(a, 0);
	FXO_BRANCH(br_setp, BEQ);
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 30, 8));
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 30, 12));
	fx_emit(a, fx_x(OP_ADD, 5, 5, 2));
	fx_emit(a, fx_x(OP_STWX, 5, 2, 4));
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 0));
	b_done[n_done++] = fx_emit(a, 0);
	FXO_BRANCH(br_copyh, BEQ);
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 30, 8));
	fx_emit(a, fx_d(FX_OP_LWZ, 5, 30, 12));
	fx_emit(a, fx_x(OP_LHZX, 3, 2, 5));
	fx_emit(a, fx_x(OP_STHX, 3, 2, 4));
	for (i = 0; i < n_done; i++)
		FXO_BRANCH(b_done[i], B);
	fx_emit(a, fx_d(FX_OP_STW, 3, 29, 0));
	fx_emit(a, fx_d(FX_OP_ADDI, 29, 29, 4));
	fx_emit(a, fx_d(FX_OP_ADDI, 30, 30, FXO_STEP));
	fx_emit(a, fx_d(FX_OP_ADDI, 28, 28, -1));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 28, 0));
	fx_emit(a, BNE | (((loop - a->n) * 4) & 0xFFFC));
	fx_emit(a, fx_d(FX_OP_ADDI, 3, 0, 1));                  /* write(1, out, 4 * steps) */
	fxo_address(a, 4, out_at);
	fx_emit(a, fx_d(FX_OP_ADDI, 5, 0, 4 * (int)steps));
	fx_call(a, write_slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_XORI, 3, 3, 4 * (int)steps));     /* 0 if write wrote it all */
	for (i = 28; i <= 30; i++)
		fx_emit(a, fx_d(FX_OP_LWZ, i, 1, 64 + 4 * (int)(i - 28)));
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 96));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
	/* the completion routine: counts, and keeps the offset of the block in r3 */
	a->w[addi_tv] = fx_d(FX_OP_ADDI, 4, 4, (int)((a->n - here) * 4));
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 2, FXO_COUNT_AT));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 4, 1));
	fx_emit(a, fx_d(FX_OP_STW, 4, 2, FXO_COUNT_AT));
	fx_emit(a, fx_x(OP_SUBF, 3, 2, 3));                     /* r3 = r3 - r2 */
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, FXO_ARG_AT));
	fx_emit(a, FX_BLR);
#undef FXO_BRANCH
}

/* Writes the fixture to path and what it has to write to <path>.expect. 0 if that cannot be done */
static int fx_fileold(const char *path)
{
	static struct fxo f;
	static uint8_t b[FXO_MAX];
	static struct fx_asm a;
	unsigned steps_at, out_at, data_len, write_slot, i, k;
	uint8_t *data;
	char expect_path[1024];
	size_t len;
	FILE *out;

	f.block_free = FXO_FREE_AT;
	fxo_scenario(&f);
	steps_at = fxo_alloc(&f, FXO_STEP * f.steps);
	out_at = fxo_alloc(&f, 4 * f.steps);
	data_len = f.block_free;
	write_slot = fxo_import(&f, "write");  /* the last import: StdCLib's */
	for (i = 0; i < f.steps; i++)
		for (k = 0; k < 6; k++)
			fx_put32(f.init + steps_at + FXO_STEP * i + 4 * k, f.step[i][k]);
	fxo_code(&a, steps_at, out_at, f.steps, write_slot);
	len = fx_import_app(b, sizeof b, a.w, a.n, data_len, f.names, f.imports, &data);
	if (len == 0)
		return 0;
	/* the vector and the slots are the loader's; the rest of the data is the fixture's */
	memcpy(data + FXO_TV_AT, f.init + FXO_TV_AT, data_len - FXO_TV_AT);
	out = fopen(path, "wb");
	if (out == NULL || fwrite(b, 1, len, out) != len || fclose(out) != 0)
		return 0;
	snprintf(expect_path, sizeof expect_path, "%s.expect", path);
	out = fopen(expect_path, "w");
	if (out == NULL)
		return 0;
	for (i = 0; i < f.steps; i++)
		fprintf(out, "%s\n", f.expect[i]);
	return fclose(out) == 0;
}

#endif
