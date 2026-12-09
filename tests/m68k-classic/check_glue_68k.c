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

static unsigned last_calls;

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

/* ---- signature tables: one row per trap, the signature as Inside Macintosh gives it ---- */

/* ret: n none, W an INTEGER, L a LONGINT or Fixed, B a Boolean, P a pointer or handle. args: W an INTEGER (pushed in a word, which the
   function must see sign-extended), B a Boolean (high-order byte of a word), L a LONGINT, Q a Point passed by value (a 4-byte record), P a pointer or handle. The row's args are
   given distinctive values by position: the function must see them in the order given, at the width and sign of their type. */
struct row { const char *name; uint16_t word; char ret; const char *args; };

static uint32_t ptr_at(struct sc *s, unsigned i) { return REGS(s) + 0x2000 + 0x40 * i; }

static void check_row(struct sc *s, const struct row *r, unsigned variant)
{
	struct arg a[10];
	intptr_t want[10];
	unsigned i, n = (unsigned)strlen(r->args), ret = r->ret == 'n' ? K_NONE : r->ret == 'W' ? K_W : r->ret == 'B' ? K_B : K_L;
	uint32_t got, expect = 0;
	char what[96];

	for (i = 0; i < n; i++) {
		switch (r->args[i]) {
		case 'W': a[i] = (struct arg)W(0x8000u + 0x11 * i + variant); want[i] = A16(0x8000u + 0x11 * i + variant); break;
		case 'L': a[i] = (struct arg)L(0x81000000u + 0x111 * i + variant); want[i] = A32(0x81000000u + 0x111 * i + variant); break;
		case 'B': a[i] = (struct arg)B(1u - variant); want[i] = (intptr_t)(1u - variant); break;
		case 'Q': a[i] = (struct arg)L(0x00120034u + i); want[i] = (intptr_t)(uint32_t)(0x00120034u + i); break;
		default: a[i] = (struct arg)L(ptr_at(s, i)); want[i] = (intptr_t)ptr_at(s, i); break;
		}
	}
	switch (r->ret) {
	case 'B': classic_mock_ret = (intptr_t)(variant & 1); expect = variant & 1; break;
	case 'W': classic_mock_ret = A16(0x8234u + variant); expect = 0x8234u + variant; break;
	case 'P': classic_mock_ret = (intptr_t)ptr_at(s, 12); expect = ptr_at(s, 12); break;
	case 'L': classic_mock_ret = A32(0x00123450u + variant); expect = 0x00123450u + variant; break;
	default: classic_mock_ret = 0;
	}
	got = pascal(s, r->word, ret, a, n);
	snprintf(what, sizeof what, "%s: arguments in order, width and sign", r->name);
	CHECK(what, saw(r->name, n, want));
	snprintf(what, sizeof what, "%s: the result is in the result slot", r->name);
	CHECK(what, r->ret == 'n' || got == expect);
	snprintf(what, sizeof what, "%s: the function was called once", r->name);
	CHECK(what, classic_mock_last.calls == last_calls + 1);
	last_calls = classic_mock_last.calls;
}

static void check_rows(struct sc *s, const struct row *rows, size_t count)
{
	size_t i;

	last_calls = classic_mock_last.calls;
	for (i = 0; i < count; i++) {
		check_row(s, &rows[i], 0);
		if (rows[i].ret == 'B')  /* both answers */
			check_row(s, &rows[i], 1);
	}
}

/* QuickDraw: points and rectangles, regions and polygons, the pen, text, drawing of every shape, cursors, pictures, copying, colours */
static void quickdraw_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "Random", 0xA861, 'W', "" },
		{ "AddPt", 0xA87E, 'n', "QP" }, { "SubPt", 0xA87F, 'n', "QP" }, { "EqualPt", 0xA881, 'B', "QQ" },
		{ "SetRect", 0xA8A7, 'n', "PWWWW" }, { "OffsetRect", 0xA8A8, 'n', "PWW" }, { "InsetRect", 0xA8A9, 'n', "PWW" },
		{ "SectRect", 0xA8AA, 'B', "PPP" }, { "UnionRect", 0xA8AB, 'n', "PPP" }, { "EqualRect", 0xA8A6, 'B', "PP" },
		{ "EmptyRect", 0xA8AE, 'B', "P" }, { "PtInRect", 0xA8AD, 'B', "QP" },
		{ "NewRgn", 0xA8D8, 'P', "" }, { "OpenRgn", 0xA8DA, 'n', "" }, { "CloseRgn", 0xA8DB, 'n', "P" }, { "DisposeRgn", 0xA8D9, 'n', "P" },
		{ "CopyRgn", 0xA8DC, 'n', "PP" }, { "SetEmptyRgn", 0xA8DD, 'n', "P" }, { "SetRectRgn", 0xA8DE, 'n', "PWWWW" },
		{ "RectRgn", 0xA8DF, 'n', "PP" }, { "OffsetRgn", 0xA8E0, 'n', "PWW" }, { "InsetRgn", 0xA8E1, 'n', "PWW" },
		{ "SectRgn", 0xA8E4, 'n', "PPP" }, { "UnionRgn", 0xA8E5, 'n', "PPP" }, { "DiffRgn", 0xA8E6, 'n', "PPP" }, { "XorRgn", 0xA8E7, 'n', "PPP" },
		{ "PtInRgn", 0xA8E8, 'B', "QP" }, { "RectInRgn", 0xA8E9, 'B', "PP" }, { "EqualRgn", 0xA8E3, 'B', "PP" }, { "EmptyRgn", 0xA8E2, 'B', "P" },
		{ "OpenPoly", 0xA8CB, 'P', "" }, { "ClosePoly", 0xA8CC, 'n', "" }, { "KillPoly", 0xA8CD, 'n', "P" }, { "OffsetPoly", 0xA8CE, 'n', "PWW" },
		{ "MapPoly", 0xA8FC, 'n', "PPP" }, { "MapPt", 0xA8F9, 'n', "PPP" }, { "MapRect", 0xA8FA, 'n', "PPP" }, { "MapRgn", 0xA8FB, 'n', "PPP" },
		{ "ScalePt", 0xA8F8, 'n', "PPP" }, { "LocalToGlobal", 0xA870, 'n', "P" }, { "GlobalToLocal", 0xA871, 'n', "P" },
		{ "PenMode", 0xA89C, 'n', "W" }, { "PenPat", 0xA89D, 'n', "P" }, { "PenSize", 0xA89B, 'n', "WW" }, { "PenNormal", 0xA89E, 'n', "" },
		{ "HidePen", 0xA896, 'n', "" }, { "ShowPen", 0xA897, 'n', "" }, { "GetPen", 0xA89A, 'n', "P" }, { "GetPenState", 0xA898, 'n', "P" },
		{ "SetPenState", 0xA899, 'n', "P" }, { "MoveTo", 0xA893, 'n', "WW" }, { "Move", 0xA894, 'n', "WW" }, { "LineTo", 0xA891, 'n', "WW" },
		{ "Line", 0xA892, 'n', "WW" },
		{ "TextFont", 0xA887, 'n', "W" }, { "TextFace", 0xA888, 'n', "W" }, { "TextMode", 0xA889, 'n', "W" }, { "TextSize", 0xA88A, 'n', "W" },
		{ "TextWidth", 0xA886, 'W', "PWW" }, { "StringWidth", 0xA88C, 'W', "P" }, { "CharWidth", 0xA88D, 'W', "W" },
		{ "DrawChar", 0xA883, 'n', "W" }, { "DrawText", 0xA885, 'n', "PWW" }, { "GetFontInfo", 0xA88B, 'n', "P" },
		{ "ForeColor", 0xA862, 'n', "L" }, { "BackColor", 0xA863, 'n', "L" }, { "BackPat", 0xA87C, 'n', "P" },
		{ "ClipRect", 0xA87B, 'n', "P" }, { "GetClip", 0xA87A, 'n', "P" }, { "SetClip", 0xA879, 'n', "P" },
		{ "FrameRect", 0xA8A1, 'n', "P" }, { "PaintRect", 0xA8A2, 'n', "P" }, { "EraseRect", 0xA8A3, 'n', "P" }, { "InvertRect", 0xA8A4, 'n', "P" },
		{ "FillRect", 0xA8A5, 'n', "PP" },
		{ "FrameOval", 0xA8B7, 'n', "P" }, { "PaintOval", 0xA8B8, 'n', "P" }, { "EraseOval", 0xA8B9, 'n', "P" }, { "InvertOval", 0xA8BA, 'n', "P" },
		{ "FillOval", 0xA8BB, 'n', "PP" },
		{ "FrameRoundRect", 0xA8B0, 'n', "PWW" }, { "PaintRoundRect", 0xA8B1, 'n', "PWW" }, { "EraseRoundRect", 0xA8B2, 'n', "PWW" },
		{ "InvertRoundRect", 0xA8B3, 'n', "PWW" }, { "FillRoundRect", 0xA8B4, 'n', "PWWP" },
		{ "FrameArc", 0xA8BE, 'n', "PWW" }, { "PaintArc", 0xA8BF, 'n', "PWW" }, { "EraseArc", 0xA8C0, 'n', "PWW" }, { "InvertArc", 0xA8C1, 'n', "PWW" },
		{ "FillArc", 0xA8C2, 'n', "PWWP" },
		{ "FramePoly", 0xA8C6, 'n', "P" }, { "PaintPoly", 0xA8C7, 'n', "P" }, { "ErasePoly", 0xA8C8, 'n', "P" }, { "InvertPoly", 0xA8C9, 'n', "P" },
		{ "FillPoly", 0xA8CA, 'n', "PP" },
		{ "FrameRgn", 0xA8D2, 'n', "P" }, { "PaintRgn", 0xA8D3, 'n', "P" }, { "EraseRgn", 0xA8D4, 'n', "P" }, { "InvertRgn", 0xA8D5, 'n', "P" },
		{ "FillRgn", 0xA8D6, 'n', "PP" },
		{ "InitCursor", 0xA850, 'n', "" }, { "SetCursor", 0xA851, 'n', "P" }, { "HideCursor", 0xA852, 'n', "" }, { "ShowCursor", 0xA853, 'n', "" },
		{ "ObscureCursor", 0xA856, 'n', "" }, { "ShieldCursor", 0xA855, 'n', "PQ" },
		{ "OpenPicture", 0xA8F3, 'P', "P" }, { "ClosePicture", 0xA8F4, 'n', "" }, { "KillPicture", 0xA8F5, 'n', "P" },
		{ "DrawPicture", 0xA8F6, 'n', "PP" }, { "PicComment", 0xA8F2, 'n', "WWP" }, { "ScrollRect", 0xA8EF, 'n', "PWWP" },
		{ "CopyBits", 0xA8EC, 'n', "PPPPWP" }, { "CopyMask", 0xA817, 'n', "PPPPPP" }, { "SetPortBits", 0xA875, 'n', "P" },
		{ "CalcMask", 0xA838, 'n', "PPWWWW" }, { "SeedFill", 0xA839, 'n', "PPWWWWWW" },
		{ "RGBForeColor", 0xAA14, 'n', "P" }, { "RGBBackColor", 0xAA15, 'n', "P" }, { "GetForeColor", 0xAA19, 'n', "P" },
		{ "GetBackColor", 0xAA1A, 'n', "P" }, { "HiliteColor", 0xAA22, 'n', "P" }, { "OpColor", 0xAA21, 'n', "P" },
		{ "GetCPixel", 0xAA17, 'n', "WWP" }, { "SetCPixel", 0xAA16, 'n', "WWP" }, { "FillCRect", 0xAA0E, 'n', "PP" }, { "FillCRgn", 0xAA12, 'n', "PP" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

/* Resource Manager: the calls on handles and resource files that Darling's Resources.cpp has with the classic signatures */
static void resource_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "AddResource", 0xA9AB, 'n', "PLWP" }, { "ChangedResource", 0xA9AA, 'n', "P" }, { "CloseResFile", 0xA99A, 'n', "W" },
		{ "Count1Resources", 0xA80D, 'W', "L" }, { "Count1Types", 0xA81C, 'W', "" }, { "CountResources", 0xA99C, 'W', "L" },
		{ "CountTypes", 0xA99E, 'W', "" }, { "CurResFile", 0xA994, 'W', "" }, { "DetachResource", 0xA992, 'n', "P" },
		{ "Get1IndResource", 0xA80E, 'P', "LW" }, { "Get1IndType", 0xA80F, 'n', "PW" }, { "Get1NamedResource", 0xA820, 'P', "LP" },
		{ "GetIndResource", 0xA99D, 'P', "LW" }, { "GetIndType", 0xA99F, 'n', "PW" }, { "GetNamedResource", 0xA9A1, 'P', "LP" },
		{ "GetResAttrs", 0xA9A6, 'W', "P" }, { "GetResFileAttrs", 0xA9F6, 'W', "W" }, { "GetResInfo", 0xA9A8, 'n', "PPPP" },
		{ "GetResourceSizeOnDisk", 0xA9A5, 'L', "P" }, { "HomeResFile", 0xA9A4, 'W', "P" }, { "LoadResource", 0xA9A2, 'n', "P" },
		{ "RemoveResource", 0xA9AD, 'n', "P" }, { "SetResAttrs", 0xA9A7, 'n', "PW" }, { "SetResFileAttrs", 0xA9F7, 'n', "WW" },
		{ "SetResInfo", 0xA9A9, 'n', "PWP" }, { "SetResLoad", 0xA99B, 'n', "B" }, { "Unique1ID", 0xA810, 'W', "L" },
		{ "UniqueID", 0xA9C1, 'W', "L" }, { "UpdateResFile", 0xA999, 'n', "W" }, { "UseResFile", 0xA998, 'n', "W" },
		{ "WriteResource", 0xA9B0, 'n', "P" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

/* Menu Manager: menus made and changed by handle, the menu bar, MenuSelect and MenuKey */
static void menu_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "AppendMenu", 0xA933, 'n', "PP" }, { "AppendResMenu", 0xA94D, 'n', "PL" }, { "CalcMenuSize", 0xA948, 'n', "P" },
		{ "ClearMenuBar", 0xA934, 'n', "" }, { "DeleteMenuItem", 0xA952, 'n', "PW" }, { "DeleteMenu", 0xA936, 'n', "W" },
		{ "DisposeMenu", 0xA932, 'n', "P" }, { "DrawMenuBar", 0xA937, 'n', "" }, { "FlashMenuBar", 0xA94C, 'n', "W" },
		{ "GetItemCmd", 0xA84E, 'n', "PWP" }, { "GetItemMark", 0xA943, 'n', "PWP" }, { "GetItemStyle", 0xA941, 'n', "PWP" },
		{ "GetMenuBar", 0xA93B, 'P', "" }, { "GetMenuHandle", 0xA949, 'P', "W" }, { "GetMenuItemText", 0xA946, 'n', "PWP" },
		{ "GetMenu", 0xA9BF, 'P', "W" }, { "GetNewMBar", 0xA9C0, 'P', "W" }, { "HiliteMenu", 0xA938, 'n', "W" },
		{ "InsertMenuItem", 0xA826, 'n', "PPW" }, { "InsertMenu", 0xA935, 'n', "PW" }, { "InsertResMenu", 0xA951, 'n', "PLW" },
		{ "InvalMenuBar", 0xA81D, 'n', "" }, { "MenuKey", 0xA93E, 'L', "W" }, { "MenuSelect", 0xA93D, 'L', "Q" },
		{ "NewMenu", 0xA931, 'P', "WP" }, { "PopUpMenuSelect", 0xA80B, 'L', "PWWW" }, { "SetItemCmd", 0xA84F, 'n', "PWW" },
		{ "SetItemMark", 0xA944, 'n', "PWW" }, { "SetItemStyle", 0xA942, 'n', "PWW" }, { "SetMenuBar", 0xA93C, 'n', "P" },
		{ "SetMenuItemText", 0xA947, 'n', "PWP" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

/* ---- Operating System traps: the registers an OS trap takes, and what it leaves in them ---- */

struct regs_out { uint32_t d0, a0, d1, a1; };

/* Runs the OS trap `word` with D0 and A0 (and the other registers the dispatcher saves, which must come back) as given. */
static struct regs_out os_trap(struct sc *s, uint16_t word, uint32_t d0, uint32_t a0)
{
	struct regs_out o;

	eng_start(s, APP(s), 0);
	classic_mock_last.fn = NULL;
	set32(s, R_D(0), d0);
	set32(s, R_A(0), a0);
	PUT(s, APP(s), word, 0x4E75);
	run(s);
	CHECK("the application returned with the stack balanced", returned(s) && reg32(s, R_A(7)) == s->e.img.a7);
	CHECK("D1 and A1 are as the caller had them", reg32(s, R_D(1)) == s->e.init_d[1] && reg32(s, R_A(1)) == s->e.init_a[1]);
	o.d0 = reg32(s, R_D(0));
	o.a0 = reg32(s, R_A(0));
	o.d1 = reg32(s, R_D(1));
	o.a1 = reg32(s, R_A(1));
	return o;
}

/* Memory Manager traps on handles and pointers that need no account of the partition. They take A0 (handle or pointer) and D0, and an
   error comes back in D0 (IM: Memory, "Result codes": the trap's own error, which is also in MemErr). */
static void memory_traps(struct sc *s)
{
	struct regs_out o;
	static const struct { const char *name; uint16_t word; } handle_only[] = {
		{ "HPurge", 0xA049 }, { "HNoPurge", 0xA04A }, { "HSetRBit", 0xA067 }, { "HClrRBit", 0xA068 }, { "MoveHHi", 0xA064 },
	};
	unsigned i;

	for (i = 0; i < sizeof handle_only / sizeof handle_only[0]; i++) {
		classic_mock_memerr = 0;
		o = os_trap(s, handle_only[i].word, 0x77777777, ptr_at(s, 3));
		CHECK(handle_only[i].name, SAW(handle_only[i].name, (intptr_t)ptr_at(s, 3)) && o.d0 == 0);
		classic_mock_memerr = -109;
		o = os_trap(s, handle_only[i].word, 0x77777777, ptr_at(s, 3));
		CHECK(handle_only[i].name, o.d0 == 0xFFFFFF93u);  /* nilHandleErr: D0 is the result code */
	}
	classic_mock_memerr = 0;
	classic_mock_ret = 0x1234;
	o = os_trap(s, 0xA021, 0x55555555, ptr_at(s, 4));
	CHECK("GetPtrSize: the pointer in A0, the size in D0", SAW("GetPtrSize", (intptr_t)ptr_at(s, 4)) && o.d0 == 0x1234);
	classic_mock_memerr = -111;
	classic_mock_ret = 0;
	o = os_trap(s, 0xA021, 0x55555555, ptr_at(s, 4));
	CHECK("GetPtrSize: an error replaces the size in D0", o.d0 == 0xFFFFFF91u);
	classic_mock_memerr = 0;
	classic_mock_ret = (int8_t)0x80;  /* a locked handle */
	o = os_trap(s, 0xA069, 0x55555555, ptr_at(s, 5));
	CHECK("HGetState: the handle in A0, the flags byte in D0", SAW("HGetState", (intptr_t)ptr_at(s, 5)) && (o.d0 & 0xFF) == 0x80);
	o = os_trap(s, 0xA06A, 0xFFFFFF80u, ptr_at(s, 5));
	CHECK("HSetState: the flags byte of D0 arrives as a signed byte", SAW("HSetState", (intptr_t)ptr_at(s, 5), -128) && o.d0 == 0);
	classic_mock_ret = (intptr_t)ptr_at(s, 6);
	o = os_trap(s, 0xA128, 0x55555555, ptr_at(s, 7));
	CHECK("RecoverHandle: the pointer in A0, the handle in A0", SAW("RecoverHandle", (intptr_t)ptr_at(s, 7)) && o.a0 == ptr_at(s, 6) && o.d0 == 0);
	classic_mock_ret = 0;
	classic_mock_memerr = -49;  /* memBCErr: not a block */
	o = os_trap(s, 0xA128, 0x55555555, ptr_at(s, 7));
	CHECK("RecoverHandle: NIL and the error when the pointer is no block", o.a0 == 0 && o.d0 == 0xFFFFFFCFu);
	classic_mock_memerr = 0;
	o = os_trap(s, 0xA040, 0x00004000, 0xA0A0A0A0u);
	CHECK("ReserveMem: the byte count in D0", SAW("ReserveMem", 0x4000) && o.d0 == 0);
}

/* Font Manager: the family number and name calls */
static void font_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "GetFNum", 0xA900, 'n', "PP" }, { "GetFontName", 0xA8FF, 'n', "WP" }, { "RealFont", 0xA902, 'B', "WW" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

/* File Manager OS traps on a parameter block (IM: Files, "Low-Level File Manager Routines"): A0 is the block, D0 the result code, which a
   caller tests as a word. The routines are Darling's PB functions on the block in guest memory. */
static void file_traps(struct sc *s)
{
	static const struct { const char *name; uint16_t word; } pbs[] = {
		{ "PBReadSync", 0xA002 }, { "PBSetEOFSync", 0xA012 }, { "PBGetEOFSync", 0xA011 }, { "PBSetFPosSync", 0xA044 },
		{ "PBGetFPosSync", 0xA018 }, { "PBAllocateSync", 0xA010 }, { "PBFlushFileSync", 0xA045 }, { "PBFlushVolSync", 0xA013 },
		{ "PBGetVInfoSync", 0xA007 }, { "PBUnmountVol", 0xA00E }, { "PBHGetVInfoSync", 0xA207 }, { "PBHDeleteSync", 0xA209 },
		{ "PBHGetFInfoSync", 0xA20C }, { "PBHSetFInfoSync", 0xA20D }, { "PBHRenameSync", 0xA20B }, { "PBHOpenRFSync", 0xA20A },
		{ "PBHRstFLockSync", 0xA242 }, { "PBHSetFLockSync", 0xA241 }, { "PBHGetVolSync", 0xA214 }, { "PBHSetVolSync", 0xA215 },
	};
	unsigned i;

	for (i = 0; i < sizeof pbs / sizeof pbs[0]; i++) {
		struct regs_out o;
		char what[96];

		classic_mock_ret = 0;
		o = os_trap(s, pbs[i].word, 0x55555555, ptr_at(s, 2));
		snprintf(what, sizeof what, "%s: the block in A0, noErr in D0", pbs[i].name);
		CHECK(what, SAW(pbs[i].name, (intptr_t)ptr_at(s, 2)) && o.d0 == 0);
		classic_mock_ret = -43;  /* fnfErr */
		o = os_trap(s, pbs[i].word, 0x55555555, ptr_at(s, 2));
		snprintf(what, sizeof what, "%s: an error in D0 as a sign-extended word", pbs[i].name);
		CHECK(what, o.d0 == 0xFFFFFFD5u);
		snprintf(what, sizeof what, "%s: the block is untouched when the function leaves it alone", pbs[i].name);
		CHECK(what, rd32(s, ptr_at(s, 2) + 18) == 0 && rd32(s, ptr_at(s, 2) + 32) == 0);
	}
	/* a pointer field below 64 KiB is a low-memory address: the function gets the address in the low-memory block, and the block
	   still holds the guest address afterwards */
	wr32(s, ptr_at(s, 2) + 18, 0x00000174);  /* ioNamePtr */
	classic_mock_ret = 0;
	os_trap(s, 0xA002, 0, ptr_at(s, 2));
	CHECK("PBReadSync: the block keeps the guest address of its name", rd32(s, ptr_at(s, 2) + 18) == 0x174);
}

/* Event Manager: the event queries that Darling's classic Event Manager serves */
static void event_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "GetNextEvent", 0xA970, 'B', "WP" }, { "EventAvail", 0xA971, 'B', "WP" }, { "WaitNextEvent", 0xA860, 'B', "WPLP" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

/* Color QuickDraw: pixel patterns, colour tables, pixel maps and the colour index calls */
static void colorqd_rows(struct sc *s)
{
	static const struct row rows[] = {
		{ "BackPixPat", 0xAA0B, 'n', "P" }, { "PenPixPat", 0xAA0A, 'n', "P" }, { "GetPixPat", 0xAA0C, 'P', "W" },
		{ "NewPixPat", 0xAA07, 'P', "" }, { "DisposePixPat", 0xAA08, 'n', "P" }, { "CopyPixPat", 0xAA09, 'n', "PP" },
		{ "MakeRGBPat", 0xAA0D, 'n', "PP" }, { "Color2Index", 0xAA33, 'L', "P" }, { "Index2Color", 0xAA34, 'n', "LP" },
		{ "GetCTable", 0xAA18, 'P', "W" }, { "DisposeCTable", 0xAA24, 'n', "P" }, { "NewPixMap", 0xAA03, 'P', "" },
		{ "DisposePixMap", 0xAA04, 'n', "P" }, { "CopyPixMap", 0xAA05, 'n', "PP" }, { "GetCTSeed", 0xAA28, 'L', "" },
		{ "PmForeColor", 0xAA97, 'n', "W" }, { "PmBackColor", 0xAA98, 'n', "W" }, { "SetEntries", 0xAA3F, 'n', "WWP" },
		{ "SaveEntries", 0xAA49, 'n', "PPP" }, { "OpenCPicture", 0xAA20, 'P', "P" }, { "SetPortPix", 0xAA06, 'n', "P" },
		{ "BitMapToRegion", 0xA8D7, 'W', "PP" }, { "CopyDeepMask", 0xAA51, 'n', "PPPPPPWP" }, { "GetMaskTable", 0xA836, 'P', "" },
	};

	check_rows(s, rows, sizeof rows / sizeof rows[0]);
}

typedef void (*scenario)(struct sc *);
static const scenario scenarios[] = { file_traps, memory_traps, tool_utils, handles_and_strings, quickdraw_rows, resource_rows, menu_rows, font_rows, event_rows, colorqd_rows };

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
