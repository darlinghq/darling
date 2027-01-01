/* SPDX-License-Identifier: GPL-3.0-only */
/* A PEF application made from a script of calls: each call names an import of InterfaceLib and gives its parameters, which are
   immediate values, addresses in the application's data (strings and records the test puts there), or the result of an earlier call.
   The application makes the calls in order, stores each call's r3 in a result word, and writes its data from FS_USER_AT to the end of
   the results to file 1, so that a test reads back both what the routines returned and what they wrote into the records it gave them.
   The container, loader and relocations are fx_import_app's (fixture.h); the code is our own encoding of the D-form instructions
   of its small assembler. Data layout: +0 the transition vector of main and the TOC slots of the imports (4 bytes each), FS_USER_AT the
   records of the test (FS_USER_LEN bytes), then the results, one word per call. */
#ifndef FIXTURE_SCRIPT_H
#define FIXTURE_SCRIPT_H

#include "fixture.h"

enum {
	FS_MAX = 24576,
	FS_MAX_ARGS = 10, FS_MAX_CALLS = 160, FS_MAX_IMPORTS = 120,
	FS_SLOTS_AT = 8,
	FS_FRAME = 96,
	FS_USER_AT = 512, FS_USER_LEN = 1792,
	FS_RESULTS_AT = FS_USER_AT + FS_USER_LEN,
	FS_NONE = 0, FS_IMM = 1, FS_PTR = 2, FS_RES = 3, FS_LD16 = 4, FS_LD32 = 5, FS_IMPORT = 6,
};

/* One parameter: an immediate (the full 32 bits), the guest address of the byte at an offset in the data area (FS_USER_AT + v), the
   result of call number v, the short (sign extended) or the long that a routine wrote at the offset v of the data area, or the address
   of the transition vector the loader made for the import called name (what the application holds when it takes the address of
   a routine it imports) */
struct fs_arg {
	int kind;
	int32_t v;
	const char *name;
};

struct fs_call {
	const char *name;
	struct fs_arg a[FS_MAX_ARGS];
};

#define IMM(x) { FS_IMM, (int32_t)(x), NULL }
#define PTR(off) { FS_PTR, (off), NULL }
#define RES(n) { FS_RES, (n), NULL }
#define LD16(off) { FS_LD16, (off), NULL }
#define LD32(off) { FS_LD32, (off), NULL }
#define IMPORT(nm) { FS_IMPORT, 0, (nm) }

static unsigned fs_bctrl[FS_MAX_CALLS];  /* the index of the word that calls each import, for a mutant to patch */

struct fs_code {
	uint32_t w[4096];
	unsigned n;
};

static void fs_emit(struct fs_code *c, uint32_t insn)
{
	if (c->n == sizeof c->w / sizeof c->w[0])
		abort();
	c->w[c->n++] = insn;
}

/* Routines of the application for the Toolbox to call: count of them, one after the other in words (nwords), the first instruction of number i at
   entry[i]. The application makes their transition vectors at vectors_at of the user area, 8 bytes each, and stores the address of the user area
   at base_at, before the first call. NULL for an application without them. */
struct fs_routines {
	const uint32_t *words;
	unsigned nwords, count, entry[4];
	int vectors_at, base_at;
};
static const struct fs_routines *fs_routines;

/* One call, of at most 8 parameters, may be made as by a program whose frame has a parameter area of 4 words only and saved
   registers above it: the frame is FS_SHORT_FRAME bytes, the two words at FS_SHORT_SAVED in it hold FS_SHORT_KEPT and
   FS_SHORT_KEPT + 1 across the call, and what they are afterwards goes to two words at fs_short_at of the user area. */
enum { FS_SHORT_FRAME = 48, FS_SHORT_SAVED = 40, FS_SHORT_KEPT = 0x5A00 };
static unsigned fs_short_call = FS_MAX_CALLS;  /* the number of that call; FS_MAX_CALLS: none */
static int fs_short_at;

/* The code that loads the 32-bit value v into register reg */
static void fs_li32(struct fs_code *c, unsigned reg, uint32_t v)
{
	if ((int32_t)v >= -32768 && (int32_t)v <= 32767) {
		fs_emit(c, fx_d(FX_OP_ADDI, reg, 0, (int)(int32_t)v));
		return;
	}
	fs_emit(c, fx_d(FX_OP_ADDIS, reg, 0, (int)(int16_t)(v >> 16)));  /* lis */
	fs_emit(c, fx_d(FX_OP_ORI, reg, reg, (int)(v & 0xFFFFu)));
}

/* Builds the application for calls (ncalls of them) into b (cap bytes). Returns its length, 0 if it does not fit; *data is the data
   section, whose user area the caller fills (the application reads it as it finds it), and *data_len the length of the data. The
   TOC (r2) is the start of the data. The imports are the names of the calls, once each, and StdCLib's write. */
static size_t fs_build(uint8_t *b, size_t cap, const struct fs_call *calls, unsigned ncalls, uint8_t **data)
{
	static struct fs_code code;
	const char *names[FS_MAX_IMPORTS + 1];
	unsigned slot_of[FS_MAX_CALLS], routine_at[4], imports = 0, i, j, k;
	uint32_t data_len = FS_RESULTS_AT + 4 * ncalls;

	if (ncalls > FS_MAX_CALLS)
		return 0;
	for (i = 0; i < ncalls; i++) {
		for (j = 0; j < imports && strcmp(names[j], calls[i].name) != 0; j++)
			;
		if (j == imports) {
			if (imports == FS_MAX_IMPORTS)
				return 0;
			names[imports++] = calls[i].name;
		}
		slot_of[i] = j;
	}
	names[imports++] = "write";
	memset(&code, 0, sizeof code);
	fs_emit(&code, FX_MFLR_R0);
	fs_emit(&code, fx_d(FX_OP_STW, 0, 1, 8));
	fs_emit(&code, fx_d(FX_OP_STWU, 1, 1, -FS_FRAME));
	fs_emit(&code, fx_d(FX_OP_STW, 31, 1, FS_FRAME - 4));
	fs_emit(&code, fx_x(FX_XO_OR, 2, 31, 2));  /* mr r31, r2 */
	if (fs_routines != NULL) {
		/* the vector of main is at the start of the data: its code address is that of the code section */
		fs_emit(&code, fx_d(FX_OP_LWZ, 4, 2, 0));
		for (i = 0; i < fs_routines->count; i++) {
			routine_at[i] = code.n;
			fs_emit(&code, fx_d(FX_OP_ADDI, 3, 4, 0));
			fs_emit(&code, fx_d(FX_OP_STW, 3, 2, FS_USER_AT + fs_routines->vectors_at + 8 * (int)i));
			fs_emit(&code, fx_d(FX_OP_STW, 2, 2, FS_USER_AT + fs_routines->vectors_at + 8 * (int)i + 4));
		}
		fs_emit(&code, fx_d(FX_OP_ADDI, 3, 2, FS_USER_AT));
		fs_emit(&code, fx_d(FX_OP_STW, 3, 2, FS_USER_AT + fs_routines->base_at));
	}
	for (i = 0; i < ncalls; i++) {
		for (k = 0; k < FS_MAX_ARGS && calls[i].a[k].kind != FS_NONE; k++) {
			const struct fs_arg *a = &calls[i].a[k];
			unsigned reg = k < 8 ? 3 + k : 11;  /* the ninth and the tenth go on the stack */

			if (a->kind == FS_IMM)
				fs_li32(&code, reg, (uint32_t)a->v);
			else if (a->kind == FS_PTR)
				fs_emit(&code, fx_d(FX_OP_ADDI, reg, 2, FS_USER_AT + a->v));
			else if (a->kind == FS_RES)
				fs_emit(&code, fx_d(FX_OP_LWZ, reg, 2, FS_RESULTS_AT + 4 * a->v));
			else if (a->kind == FS_LD16)
				fs_emit(&code, fx_d(42, reg, 2, FS_USER_AT + a->v));  /* lha */
			else if (a->kind == FS_LD32)
				fs_emit(&code, fx_d(FX_OP_LWZ, reg, 2, FS_USER_AT + a->v));
			else {
				for (j = 0; j < imports && strcmp(names[j], a->name) != 0; j++)
					;
				if (j == imports)
					return 0;
				fs_emit(&code, fx_d(FX_OP_LWZ, reg, 2, FS_SLOTS_AT + 4 * (int)j));
			}
			if (k >= 8)
				fs_emit(&code, fx_d(FX_OP_STW, reg, 1, 24 + 4 * (int)k));
		}
		if (i == fs_short_call) {
			fs_emit(&code, fx_d(FX_OP_STWU, 1, 1, -FS_SHORT_FRAME));
			for (k = 0; k < 2; k++) {
				fs_li32(&code, 11, FS_SHORT_KEPT + k);
				fs_emit(&code, fx_d(FX_OP_STW, 11, 1, FS_SHORT_SAVED + 4 * (int)k));
			}
		}
		fs_emit(&code, fx_d(FX_OP_LWZ, 12, 2, FS_SLOTS_AT + 4 * (int)slot_of[i]));
		fs_emit(&code, fx_d(FX_OP_STW, 2, 1, 20));
		fs_emit(&code, fx_d(FX_OP_LWZ, 0, 12, 0));
		fs_emit(&code, fx_d(FX_OP_LWZ, 2, 12, 4));
		fs_emit(&code, FX_MTCTR_R0);
		fs_bctrl[i] = code.n;
		fs_emit(&code, FX_BCTRL);
		fs_emit(&code, fx_d(FX_OP_LWZ, 2, 1, 20));
		if (i == fs_short_call) {
			for (k = 0; k < 2; k++) {
				fs_emit(&code, fx_d(FX_OP_LWZ, 11, 1, FS_SHORT_SAVED + 4 * (int)k));
				fs_emit(&code, fx_d(FX_OP_STW, 11, 2, FS_USER_AT + fs_short_at + 4 * (int)k));
			}
			fs_emit(&code, fx_d(FX_OP_ADDI, 1, 1, FS_SHORT_FRAME));
		}
		fs_emit(&code, fx_d(FX_OP_STW, 3, 2, FS_RESULTS_AT + 4 * (int)i));
	}
	/* write(1, data + FS_USER_AT, data_len - FS_USER_AT) */
	fs_emit(&code, fx_d(FX_OP_ADDI, 3, 0, 1));
	fs_emit(&code, fx_d(FX_OP_ADDI, 4, 2, FS_USER_AT));
	fs_li32(&code, 5, data_len - FS_USER_AT);
	fs_emit(&code, fx_d(FX_OP_LWZ, 12, 2, FS_SLOTS_AT + 4 * (int)(imports - 1)));
	fs_emit(&code, fx_d(FX_OP_STW, 2, 1, 20));
	fs_emit(&code, fx_d(FX_OP_LWZ, 0, 12, 0));
	fs_emit(&code, fx_d(FX_OP_LWZ, 2, 12, 4));
	fs_emit(&code, FX_MTCTR_R0);
	fs_emit(&code, FX_BCTRL);
	fs_emit(&code, fx_d(FX_OP_LWZ, 2, 1, 20));
	fs_li32(&code, 4, data_len - FS_USER_AT);
	fs_emit(&code, fx_x(FX_XO_SUBF, 3, 3, 4));  /* subf r3, r3, r4: 0 if write wrote it all */
	fs_emit(&code, 0x7C02F800);                 /* cmpw r2, r31 */
	fs_emit(&code, 0x41820008);                 /* beq .+8 */
	fs_emit(&code, fx_d(FX_OP_ORI, 3, 3, 1));   /* ori r3, r3, 1: r2 did not come back */
	fs_emit(&code, fx_d(FX_OP_LWZ, 31, 1, FS_FRAME - 4));
	fs_emit(&code, fx_d(FX_OP_ADDI, 1, 1, FS_FRAME));
	fs_emit(&code, fx_d(FX_OP_LWZ, 0, 1, 8));
	fs_emit(&code, FX_MTLR_R0);
	fs_emit(&code, FX_BLR);
	if (fs_routines != NULL) {
		for (i = 0; i < fs_routines->count; i++)
			code.w[routine_at[i]] = fx_d(FX_OP_ADDI, 3, 4, (int)(4 * (code.n + fs_routines->entry[i])));
		for (i = 0; i < fs_routines->nwords; i++)
			fs_emit(&code, fs_routines->words[i]);
	}
	return fx_import_app(b, cap, code.w, code.n, data_len, names, imports, data);
}

#endif
