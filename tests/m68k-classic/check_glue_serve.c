/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Host test of classic_glue_serve, the way LaunchCFMApp serves a 68K trap in Mixed Mode with the generated glue: the 68K registers are
   numbers, the Pascal parameters start at args_at above the return address, and the trap reports how many bytes of parameters it removed.
   The Darling functions are the generated weak stand-ins (classic_glue_mocks.c), which record their last call.
   The frames are built as Inside Macintosh Volume I, "Using Assembly Language" (pp. I-90 and I-91) gives them: result space, then the
   arguments in order, the last one lowest. */
#include <inttypes.h>

#include "glue_mock.h"
#include "glue_test.h"

int main(void)
{
	uint32_t d[8] = { 0 }, a[8] = { 0 }, popped = 99, args_at;
	const struct classic_glue *g;
	unsigned i;
	int own = 0, shared = 0;

	/* FixMul(a, b: Fixed): Fixed: a Pascal function with a long result: 4 bytes of result space, then a, then b on top */
	memset(arena + 0x70000, 0xEE, 0x10000);
	a[7] = STACK_TOP;
	a[7] -= 4;  /* the result space */
	classic_put32(gm(a[7]), 0xDEADBEEFu);
	a[7] -= 4;
	classic_put32(gm(a[7]), 0x00020000u);  /* a = 2.0 */
	a[7] -= 4;
	classic_put32(gm(a[7]), 0x00038000u);  /* b = 3.5 */
	args_at = a[7];
	a[7] -= 4;  /* the return address a JSR left */
	classic_put32(gm(a[7]), RET_ADDR);
	classic_mock_ret = 0x00070000;
	g = classic_glue_find(0xA868);
	CHECK("FixMul has glue", g != NULL && !strcmp(g->name, "FixMul"));
	CHECK("FixMul is served by a Darling function, not the launch state", g != NULL && g->own == 0);
	classic_glue_serve(g, &env, d, a, args_at, &popped);
	CHECK("FixMul: the Darling function was called", !strcmp(classic_mock_last.fn, "FixMul"));
	CHECK("FixMul: a then b", classic_mock_last.a[0] == 0x00020000 && classic_mock_last.a[1] == 0x00038000);
	CHECK("FixMul: both parameters (8 bytes) were removed", popped == 8);
	CHECK("FixMul: the result is in the slot above them", classic_get32(gm(args_at + popped)) == 0x00070000u);
	CHECK("FixMul: the stack pointer given is left alone for the caller to move", a[7] == args_at - 4);

	/* BlockMove: an OS trap, A0 source, A1 destination, D0 length: nothing on the stack */
	memset(d, 0, sizeof d);
	memset(a, 0, sizeof a);
	a[7] = STACK_TOP - 64;
	a[0] = 0x30000;
	a[1] = 0x31000;
	d[0] = 0x40;
	g = classic_glue_find(0xA02E);
	CHECK("BlockMove has glue", g != NULL && !strcmp(g->name, "BlockMove"));
	classic_glue_serve(g, &env, d, a, a[7], &popped);
	CHECK("BlockMove: registers became arguments, guest addresses became host pointers",
		!strcmp(classic_mock_last.fn, "BlockMove") && classic_mock_last.a[0] == (intptr_t)gm(0x30000)
		&& classic_mock_last.a[1] == (intptr_t)gm(0x31000) && classic_mock_last.a[2] == 0x40);
	CHECK("BlockMove: an OS trap removes nothing from the stack", popped == 0);
	CHECK("BlockMove: D0 is the memory error (noErr)", d[0] == 0);

	/* a pointer below 64 KiB is a low-memory global: it goes to the block of the environment */
	a[0] = 0x910;
	a[1] = 0x31000;
	d[0] = 4;
	classic_glue_serve(g, &env, d, a, a[7], &popped);
	CHECK("BlockMove: a source below 64 KiB is in the low-memory block", classic_mock_last.a[0] == (intptr_t)lowmem(0x910));

	/* the rows that need the state of a 68k launch are marked, and are not the others */
	for (i = 0; i < classic_glue_count; i++) {
		own += classic_glue_table[i].own != 0;
		shared += classic_glue_table[i].own == 0;
	}
	CHECK("rows that call the classic layer's own functions are marked (the Memory Manager, the ports)", own > 20);
	CHECK("most rows are Darling's own functions", shared > own);
	g = classic_glue_find(0xA122);  /* NewHandle */
	CHECK("NewHandle is a launch-state row", g != NULL && g->own == 1);
	g = classic_glue_find(0xA9A0);  /* GetResource */
	CHECK("GetResource is a Darling row", g != NULL && g->own == 0);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
