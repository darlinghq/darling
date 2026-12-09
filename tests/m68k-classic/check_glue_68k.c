/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The generated trap glue (tools/classic-gen/glue.py) driven by 68k programs on the real engine: each case is a hand-encoded 68k
   routine that pushes its arguments as Inside Macintosh gives them (Volume I, "Using Assembly Language", p. I-90 and I-91: the
   result space first, then the arguments in order, byte-sized values in the high-order byte of a word), executes the trap word and
   takes the result off the stack, or loads the registers an OS trap takes. The trap goes through the dispatcher of the image
   (classic_dispatch.s) to a native stub, which this file serves with classic_glue_find, as the launcher will. The Darling functions the
   glue calls are the weak stand-ins of classic_glue_mocks.c (generated from the same prototypes): they record the call, so a case
   checks that the arguments reach the function in order and with the right width and sign, that the result lands where the
   caller expects it, and that the stack is balanced. Whether the Darling functions behave as Inside Macintosh says is the job of
   their own tests; the glue is only the marshalling. Run for a 68000, a 68010 and a 68030, the three CPU models of the engine. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "classic_engine_test.h"
#include "classic_glue.h"
#include "classic_internal.h"
#include "glue_mock.h"

struct sc {
	struct eng e;
};

#define APP(s) (REGS(s) + 0x1000)

static void teardown(struct sc *s)
{
	eng_release(s);
	memset(s, 0, sizeof *s);
}

static int setup(struct sc *s, enum classic_model model)
{
	static struct fx x;
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_error err;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->e.img, &err) != CLASSIC_OK) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	return eng_create(s, model);
}

/* The native stub the run reached, served by the glue like the launcher does: a Toolbox trap by its word, an OS trap by the word in
   the low half of D1 (IM: Operating System Utilities, Trap Manager). Returns 1 when the glue ran. */
static unsigned glue_runs;
static int serve(struct sc *s, uint32_t n)
{
	const struct classic_stub *st = &s->e.img.stubs[n];
	const struct classic_glue *g;
	const struct classic_glue_env env = { NULL, s->e.img.lowmem.address };
	uint16_t word;

	if (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS)
		return 0;
	word = st->kind == CLASSIC_STUB_TOOLBOX ? st->word : (uint16_t)reg32(s, R_D(1));
	g = classic_glue_find(word);
	if (!g)
		return 0;
	g->fn(&env, (struct classic_regs *)at(s, REGS(s), sizeof(struct classic_regs)));
	glue_runs++;
	return 1;
}

static void run(struct sc *s)
{
	for (;;) {
		s->e.event = m68k_run(s->e.ctx, REGS(s), 100000);
		if (M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE && serve(s, M68K_EVENT_ARG(s->e.event)))
			continue;
		s->e.stopped = M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE ? M68K_EVENT_ARG(s->e.event) : 0;
		return;
	}
}

/* ---- the call builder ---- */

enum { K_NONE, K_W, K_L, K_B };  /* none, a 16-bit value, a 32-bit value, a Boolean or other byte (high-order byte of a word) */
struct arg { unsigned kind; uint32_t v; };
#define W(x) { K_W, (uint32_t)(x) }
#define L(x) { K_L, (uint32_t)(x) }
#define B(x) { K_B, (uint32_t)(x) }
#define NARGS(...) (sizeof((const struct arg[]){ __VA_ARGS__ }) / sizeof(struct arg))

/* Runs a Toolbox trap: the result space of kind `ret`, the arguments pushed in order, the trap, the result popped into a cell.
   Returns the result. */
static uint32_t pascal(struct sc *s, uint16_t word, unsigned ret, const struct arg *a, unsigned n)
{
	uint32_t at = APP(s);
	unsigned i;

	eng_start(s, at, 0);
	classic_mock_last.fn = NULL;
	if (ret == K_L)
		{ PUT(s, at, 0x598F); at += 2; }  /* SUBQ.L #4,A7 */
	else if (ret != K_NONE)
		{ PUT(s, at, 0x554F); at += 2; }  /* SUBQ.W #2,A7 */
	for (i = 0; i < n; i++) {
		if (a[i].kind == K_L) {
			PUT(s, at, 0x2F3C, HI(a[i].v), LO(a[i].v));  /* MOVE.L #v,-(A7) */
			at += 6;
		} else {
			PUT(s, at, 0x3F3C, a[i].kind == K_B ? (uint16_t)((a[i].v & 0xFF) << 8) : LO(a[i].v));  /* MOVE.W #v,-(A7) */
			at += 4;
		}
	}
	PUT(s, at, word);
	at += 2;
	if (ret == K_L)
		{ PUT(s, at, 0x23DF, HI(CELL(s, 0)), LO(CELL(s, 0))); at += 6; }  /* MOVE.L (A7)+,cell */
	else if (ret != K_NONE)
		{ PUT(s, at, 0x33DF, HI(CELL(s, 0)), LO(CELL(s, 0))); at += 6; }  /* MOVE.W (A7)+,cell */
	PUT(s, at, 0x4E75);  /* RTS */
	run(s);
	CHECK("the application returned with the stack balanced", returned(s) && reg32(s, R_A(7)) == s->e.img.a7);
	return ret == K_L ? rd32(s, CELL(s, 0)) : ret == K_W ? rd16(s, CELL(s, 0)) : ret == K_B ? (uint32_t)rd16(s, CELL(s, 0)) >> 8 : 0;
}

#define A32(x) ((intptr_t)(int32_t)(x))
#define A16(x) ((intptr_t)(int16_t)(x))

static int saw(const char *fn, unsigned n, const intptr_t *a)
{
	unsigned i;

	if (!classic_mock_last.fn || strcmp(classic_mock_last.fn, fn))
		return 0;
	for (i = 0; i < n; i++)
		if (classic_mock_last.a[i] != a[i])
			return 0;
	return 1;
}
#define SAW(fn, ...) saw(fn, sizeof((const intptr_t[]){ __VA_ARGS__ }) / sizeof(intptr_t), (const intptr_t[]){ __VA_ARGS__ })

/* One Pascal call: the trap `name` (word `word`) with the arguments; the function `fn` must see `seen`. The mock returns `mock`
   and the caller must find `want` (the result as the slot holds it). */
#define CALL(s, word, ret, ...) pascal(s, word, ret, (const struct arg[]){ __VA_ARGS__ }, NARGS(__VA_ARGS__))

/* ---- the cases ---- */

static const uint32_t P1 = 0x00100000u, P2 = 0x00101000u;  /* guest addresses in the work region: pointers pass through unchanged */

/* ToolUtils and the fixed-point maths: Pascal functions of LONGINT, Fixed and Fract (all 4 bytes) and of INTEGER. */
static void tool_utils(struct sc *s)
{
	uint32_t r;

	classic_mock_ret = 0x12345678;
	r = CALL(s, 0xA858, K_L, L(0xF0F0F0F0), L(0x0FF00FF0));
	CHECK("BitAnd: both operands in order, result in the result space", SAW("BitAnd", A32(0xF0F0F0F0), A32(0x0FF00FF0)) && r == 0x12345678);
	r = CALL(s, 0xA85B, K_L, L(1), L(2));
	CHECK("BitOr", SAW("BitOr", 1, 2) && r == 0x12345678);
	r = CALL(s, 0xA859, K_L, L(3), L(0xFFFFFFFF));
	CHECK("BitXor: a negative operand is sign-extended, as a long is", SAW("BitXor", 3, -1) && r == 0x12345678);
	r = CALL(s, 0xA85A, K_L, L(0x80000000u));
	CHECK("BitNot", SAW("BitNot", A32(0x80000000u)) && r == 0x12345678);
	r = CALL(s, 0xA85C, K_L, L(0x100), W(0xFFF8));
	CHECK("BitShift: the count is an INTEGER and keeps its sign", SAW("BitShift", 0x100, -8) && r == 0x12345678);
	classic_mock_ret = 1;
	r = CALL(s, 0xA85D, K_B, L(P1), L(9));
	CHECK("BitTst: a pointer, a bit number, a Boolean result in the high byte of its slot", SAW("BitTst", (intptr_t)P1, 9) && r == 1);
	classic_mock_ret = 0;
	r = CALL(s, 0xA85D, K_B, L(P1), L(0));
	CHECK("BitTst: FALSE is 0", r == 0);
	CALL(s, 0xA85E, K_NONE, L(P1), L(15));
	CHECK("BitSet: a procedure, a pointer and a bit number", SAW("BitSet", (intptr_t)P1, 15));
	CALL(s, 0xA85F, K_NONE, L(P2), L(0));
	CHECK("BitClr", SAW("BitClr", (intptr_t)P2, 0));
	classic_mock_ret = 0x00012345;
	r = CALL(s, 0xA86A, K_W, L(0xFFFE0001u));
	CHECK("HiWord: an INTEGER result in a word slot", SAW("HiWord", A32(0xFFFE0001u)) && r == 0x2345);
	classic_mock_ret = -2;
	r = CALL(s, 0xA86B, K_W, L(0x00020001));
	CHECK("LoWord: a negative INTEGER result keeps its 16 bits", SAW("LoWord", 0x00020001) && r == 0xFFFE);

	classic_mock_ret = 0x00018000;
	r = CALL(s, 0xA869, K_L, W(3), W(2));
	CHECK("FixRatio: two INTEGERs, a Fixed result", SAW("FixRatio", 3, 2) && r == 0x00018000);
	r = CALL(s, 0xA869, K_L, W(0xFFFF), W(4));
	CHECK("FixRatio: INTEGER arguments are sign-extended", SAW("FixRatio", -1, 4));
	r = CALL(s, 0xA868, K_L, L(0x00018000), L(0x00020000));
	CHECK("FixMul: two Fixed values", SAW("FixMul", 0x18000, 0x20000) && r == 0x00018000);
	r = CALL(s, 0xA84D, K_L, L(0x00010000), L(0xFFFF0000u));
	CHECK("FixDiv: dividend first", SAW("FixDiv", 0x10000, A32(0xFFFF0000u)));
	r = CALL(s, 0xA84A, K_L, L(0x40000000), L(0x20000000));
	CHECK("FracMul", SAW("FracMul", 0x40000000, 0x20000000));
	r = CALL(s, 0xA84B, K_L, L(0x40000000), L(0x20000000));
	CHECK("FracDiv", SAW("FracDiv", 0x40000000, 0x20000000));
	classic_mock_ret = 5;
	r = CALL(s, 0xA86C, K_W, L(0x00058000));
	CHECK("FixRound: a Fixed argument, an INTEGER result", SAW("FixRound", 0x58000) && r == 5);
	classic_mock_ret = -3;
	r = CALL(s, 0xA840, K_L, L(0xFFFD8000u));
	CHECK("Fix2Long: a Fixed argument, a LONGINT result", SAW("Fix2Long", A32(0xFFFD8000u)) && r == 0xFFFFFFFD);
	classic_mock_ret = 0x00070000;
	r = CALL(s, 0xA83F, K_L, L(7));
	CHECK("Long2Fix", SAW("Long2Fix", 7) && r == 0x00070000);
	r = CALL(s, 0xA841, K_L, L(0x00010000));
	CHECK("Fix2Frac", SAW("Fix2Frac", 0x10000));
	r = CALL(s, 0xA842, K_L, L(0x40000000));
	CHECK("Frac2Fix", SAW("Frac2Fix", 0x40000000));
	r = CALL(s, 0xA849, K_L, L(0x10000000));
	CHECK("FracSqrt", SAW("FracSqrt", 0x10000000));
	r = CALL(s, 0xA848, K_L, L(0x00008000));
	CHECK("FracSin: the argument is a Fixed angle", SAW("FracSin", 0x8000));
	r = CALL(s, 0xA847, K_L, L(0x00008000));
	CHECK("FracCos", SAW("FracCos", 0x8000));
	r = CALL(s, 0xA818, K_L, L(1), L(2));
	CHECK("FixATan2: x then y", SAW("FixATan2", 1, 2));
}

/* The string, resource and cursor helpers, which take and return handles and pointers. */
static void handles_and_strings(struct sc *s)
{
	uint32_t r;

	classic_mock_ret = (intptr_t)P2;
	r = CALL(s, 0xA906, K_L, L(P1));
	CHECK("NewString: a Pascal string pointer in, a handle out", SAW("NewString", (intptr_t)P1) && r == P2);
	CALL(s, 0xA907, K_NONE, L(P2), L(P1));
	CHECK("SetString: handle then string", SAW("SetString", (intptr_t)P2, (intptr_t)P1));
	r = CALL(s, 0xA9BA, K_L, W(0xFF80));
	CHECK("GetString: a resource ID, a negative one sign-extended", SAW("GetString", A16(0xFF80)) && r == P2);
	r = CALL(s, 0xA9B9, K_L, W(128));
	CHECK("GetCursor", SAW("GetCursor", 128) && r == P2);
	r = CALL(s, 0xA9BC, K_L, W(129));
	CHECK("GetPicture", SAW("GetPicture", 129) && r == P2);
	classic_mock_ret = 0;
	r = CALL(s, 0xA9BC, K_L, W(130));
	CHECK("GetPicture: a missing resource is NIL, not the base of memory", SAW("GetPicture", 130) && r == 0);
	classic_mock_ret = 24;
	r = CALL(s, 0xA9E0, K_L, L(P1), L(2), L(P2), L(3), L(0), L(0xFFFFFFFF));
	CHECK("Munger: six arguments, NIL pointers stay NIL, a negative length is kept", SAW("Munger", (intptr_t)P1, 2, (intptr_t)P2, 3, 0, -1) && r == 24);
	CALL(s, 0xA8CF, K_NONE, L(P1), L(P2), W(100));
	CHECK("PackBits: two pointers to pointers and a byte count", SAW("PackBits", (intptr_t)P1, (intptr_t)P2, 100));
	CALL(s, 0xA8D0, K_NONE, L(P2), L(P1), W(7));
	CHECK("UnpackBits", SAW("UnpackBits", (intptr_t)P2, (intptr_t)P1, 7));
	classic_mock_ret = (intptr_t)P2;
	r = CALL(s, 0xA9A0 /* GetResource, a trap that already had glue, as the control */, K_L, L(0x44415441), W(5));
	CHECK("control: GetResource still reaches the glue after the new traps", r == P2);
}

typedef void (*scenario)(struct sc *);
static const scenario scenarios[] = { tool_utils, handles_and_strings };

int main(void)
{
	static const enum classic_model models[] = { CLASSIC_MODEL_68000, CLASSIC_MODEL_68010, CLASSIC_MODEL_68030 };
	static struct sc s;
	unsigned m, i;
	int before = 0;

	setvbuf(stdout, NULL, _IONBF, 0);
	for (m = 0; m < sizeof models / sizeof models[0]; m++)
		for (i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
			if (!setup(&s, models[m]))
				return 1;
			scenarios[i](&s);
			if (failures != before)
				printf("  (CPU model %d, scenario %u)\n", (int)models[m], i);
			before = failures;
			teardown(&s);
		}
	CHECK("the glue served traps", glue_runs > 0);
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("all %d checks passed\n", checks);
	return failures != 0;
}
