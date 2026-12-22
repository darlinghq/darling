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

	/* CloseDialog(theDialog) (0xA982): the glue calls Darling's CloseDialog (not DisposeDialog, which would free the program's item list) once with the
	   dialog (GUESS CD1); the classic layer keeps no storage alias for a dialog, so the dialog pointer is the guest pointer */
	memset(d, 0, sizeof d);
	memset(a, 0, sizeof a);
	a[7] = STACK_TOP;
	a[7] -= 4;
	classic_put32(gm(a[7]), 0x00034440u);  /* the DialogPtr */
	args_at = a[7];
	a[7] -= 4;
	classic_put32(gm(a[7]), RET_ADDR);
	g = classic_glue_find(0xA982);
	CHECK("CloseDialog has glue and is served by a Darling function", g != NULL && !strcmp(g->name, "CloseDialog") && g->own == 0);
	if (g != NULL) {
		unsigned before = classic_mock_last.calls;

		classic_glue_serve(g, &env, d, a, args_at, &popped);
		CHECK("CloseDialog: CloseDialog was called once with the dialog", !strcmp(classic_mock_last.fn, "CloseDialog")
			&& classic_mock_last.calls == before + 1 && classic_mock_last.a[0] == (intptr_t)(uintptr_t)gm(0x34440));
		CHECK("CloseDialog: the dialog pointer (4 bytes) was removed", popped == 4);
	}

	/* QDExtensions (0xAB1D): the selector is in D0 (the parameter bytes in its high word), the parameters are the Pascal ones. LockPixels(pm):
	   a Boolean function of a handle. The plain lookup does not find a dispatcher's word; the selector lookup does. */
	memset(d, 0, sizeof d);
	memset(a, 0, sizeof a);
	a[7] = STACK_TOP;
	a[7] -= 2;  /* the Boolean's result space */
	classic_put16(gm(a[7]), 0xEEEE);
	a[7] -= 4;
	classic_put32(gm(a[7]), 0x00033330u);  /* the PixMapHandle */
	args_at = a[7];
	a[7] -= 4;
	classic_put32(gm(a[7]), RET_ADDR);
	d[0] = 0x00040001u;
	classic_mock_ret = 1;
	CHECK("a dispatcher's word is not a plain trap", classic_glue_find(0xAB1D) == NULL);
	g = classic_glue_find_selector(&env, 0xAB1D, d[0], args_at, 0);
	CHECK("QDExtensions selector 0x00040001 is LockPixels", g != NULL && !strcmp(g->name, "LockPixels"));
	CHECK("the same word with the flag bit the Toolbox ignores", classic_glue_find_selector(&env, 0xAF1D, d[0], args_at, 0) == g);
	CHECK("QDExtensions with a selector nothing serves", classic_glue_find_selector(&env, 0xAB1D, 0x00040099u, args_at, 0) == NULL);
	CHECK("a selector of another dispatcher's word", classic_glue_find_selector(&env, 0xAB1E, d[0], args_at, 0) == NULL);
	CHECK("no 24-bit row for LockPixels", classic_glue_find_selector(&env, 0xAB1D, d[0], args_at, 1) == NULL);
	if (g != NULL) {
		classic_glue_serve(g, &env, d, a, args_at, &popped);
		CHECK("LockPixels: the Darling function got the handle", !strcmp(classic_mock_last.fn, "LockPixels")
			&& classic_mock_last.a[0] == (intptr_t)(uintptr_t)gm(0x33330));
		CHECK("LockPixels: the handle (4 bytes) was removed, D0 is not a parameter", popped == 4);
		CHECK("LockPixels: the Boolean is in the high byte of the result slot", classic_get16(gm(args_at + popped)) == 0x0100u);
	}
	/* GetGWorld(@port, @device): two pointers, no result; D0 holds the selector 0x00080005 */
	memset(d, 0, sizeof d);
	a[7] = STACK_TOP - 16;
	classic_put32(gm(a[7]), 0x00033000u);
	classic_put32(gm(a[7] + 4), 0x00033100u);
	args_at = a[7];
	a[7] -= 4;
	classic_put32(gm(a[7]), RET_ADDR);
	d[0] = 0x00080005u;
	g = classic_glue_find_selector(&env, 0xAB1D, d[0], args_at, 0);
	CHECK("QDExtensions selector 0x00080005 is GetGWorld", g != NULL && !strcmp(g->name, "GetGWorld"));
	if (g != NULL) {
		classic_glue_serve(g, &env, d, a, args_at, &popped);
		CHECK("GetGWorld: both pointers, the last pushed is the second", classic_mock_last.a[0] == (intptr_t)(uintptr_t)gm(0x33100)
			&& classic_mock_last.a[1] == (intptr_t)(uintptr_t)gm(0x33000) && popped == 8);
	}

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
