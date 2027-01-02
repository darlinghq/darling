/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
/* Procedures of a PEF program behind the libraries that serve one manager each: the program gives the bare transition vector of one procedure
   to a call of each library that calls procedures back, as a program does that was built without universal procedure pointers. The
   procedure counts its calls, keeps its first parameter and returns 0x33. For each library the program writes two words: the number of
   calls so far and the first parameter that the procedure got (check_upps_pef.sh). */
#ifndef FIXTURE_UPPS_H
#define FIXTURE_UPPS_H

#include "fixture_applibs.h"
#include "fixture_carbonlib.h"

/* Invoke<X>UPP: its parameters before the procedure pointer, which is the last; the procedure gets them in the same order */
static const struct { const char *library, *name; unsigned params; } fxup_invokes[] = {
	{ "FindByContent", "InvokeFBCCallbackUPP", 3 },
	{ "KeychainLib", "InvokeKCCallbackUPP", 3 },
	{ "HTMLRenderingLib", "InvokeHRWasURLVisitedUPP", 2 },
	{ "Textension", "InvokeTXNScrollInfoUPP", 4 },
	{ "ColorPickerLib", "InvokeColorChangedUPP", 2 },
	{ "PowerMgrLib", "InvokeSleepQUPP", 2 },
	{ "DisplayLib68k", "InvokeDMNotificationUPP", 1 },
	{ "URLAccessLib", "InvokeURLNotifyUPP", 3 },
	{ "FontManager", "InvokeFMFontCallbackFilterUPP", 2 },
	{ "ColorSyncLib", "InvokeCMFlattenUPP", 4 },
	{ "Translation", "InvokeGetScrapDataUPP", 3 },
	{ "CollectionsLib", "InvokeCollectionFlattenUPP", 3 },
	{ "FoldersLib", "InvokeFolderManagerNotificationUPP", 3 },
};

enum {
	UP_INVOKES = sizeof fxup_invokes / sizeof fxup_invokes[0],
	/* the other imports */
	UP_INSTALL_ASSERT = UP_INVOKES, UP_ASSERT, UP_NEW_QUEUE, UP_NEW_TASK, UP_WAIT, UP_NEW_THREAD, UP_YIELD, UP_WRITE, UP_IMPORTS,
	UP_RESULTS = UP_INVOKES + 3,
	UP_SLOTS = 16,                                /* after the vectors of main and of the procedure */
	UP_COUNT = UP_SLOTS + 4 * UP_IMPORTS, UP_FIRST = UP_COUNT + 4, UP_QUEUE = UP_FIRST + 4, UP_TASK = UP_QUEUE + 4,
	UP_WORDS = UP_TASK + 4,                       /* three results of MPWaitOnQueue */
	UP_TEXT = UP_WORDS + 12, UP_OUT = UP_TEXT + 8, UP_END = UP_OUT + 8 * UP_RESULTS,
};

static void fxup_call(struct fx_asm *a, unsigned import)
{
	fxa_call(a, UP_SLOTS + 4 * import);
}

static void fxup_keep(struct fx_asm *a, unsigned result)
{
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, UP_COUNT));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, (int)(UP_OUT + 8 * result)));
	fx_emit(a, fx_d(FX_OP_LWZ, 3, 2, UP_FIRST));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, (int)(UP_OUT + 8 * result + 4)));
}

static size_t fx_upps(uint8_t *bytes)
{
	static const char *const others[][2] = {
		{ "DebugLib", "InstallDebugAssertOutputHandler" }, { "DebugLib", "DebugAssert" }, { "MPLibrary", "MPCreateQueue" },
		{ "MPLibrary", "MPCreateTask" }, { "MPLibrary", "MPWaitOnQueue" }, { "NSLPPCLib", "NSLNewThread" },
		{ "ThreadsLib", "YieldToAnyThread" }, { "StdCLib", "write" },
	};
	struct fxa_import imports[UP_IMPORTS];
	struct fx_asm a = { { 0 }, 0 };
	uint32_t vectors[2] = { 0 };
	uint8_t data[UP_END] = { 0 };
	struct fxa_spec spec = { &a, vectors, 2, 0, -1, -1, imports, UP_IMPORTS, NULL, 0, sizeof data, data };
	unsigned i, k;

	for (i = 0; i < UP_IMPORTS; i++)
		imports[i] = (struct fxa_import){ i < UP_INVOKES ? fxup_invokes[i].library : others[i - UP_INVOKES][0], 0, 0, 0,
			i < UP_INVOKES ? fxup_invokes[i].name : others[i - UP_INVOKES][1], 2, 0 };
	memcpy(data + UP_TEXT, "text", 5);

	fxa_enter(&a);
	for (i = 0; i < UP_INVOKES; i++) {
		for (k = 0; k < fxup_invokes[i].params; k++)
			fxcl_li(&a, 3 + k, (int)(0x100 + 16 * i + k));
		fxcl_data(&a, 3 + k, 8);
		fxup_call(&a, i);
		fxup_keep(&a, i);
	}
	fxcl_data(&a, 3, 8);
	fxup_call(&a, UP_INSTALL_ASSERT);
	fxcl_li(&a, 3, 0x777);                        /* the component's signature */
	fxcl_li(&a, 4, 0);
	fxcl_data(&a, 5, UP_TEXT);
	for (k = 6; k <= 10; k++)
		fxcl_li(&a, k, 0);
	fxup_call(&a, UP_ASSERT);
	fxup_keep(&a, UP_INVOKES);

	/* a task, which runs on a thread of its own and ends with the value that the procedure returns */
	fxcl_data(&a, 3, UP_QUEUE);
	fxup_call(&a, UP_NEW_QUEUE);
	fxcl_data(&a, 3, 8);
	fxcl_li(&a, 4, 0x778);
	fxcl_li(&a, 5, 0);
	fx_emit(&a, fx_d(FX_OP_LWZ, 6, 2, UP_QUEUE));
	fxcl_li(&a, 7, 1);
	fxcl_li(&a, 8, 2);
	fxcl_li(&a, 9, 0);
	fxcl_data(&a, 10, UP_TASK);
	fxup_call(&a, UP_NEW_TASK);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, UP_QUEUE));
	for (k = 0; k < 3; k++)
		fxcl_data(&a, 4 + k, (int)(UP_WORDS + 4 * k));
	fxcl_li(&a, 7, 20000);                        /* milliseconds */
	fxup_call(&a, UP_WAIT);
	fxup_keep(&a, UP_INVOKES + 1);

	fxcl_li(&a, 3, 1);                            /* kCooperativeThread */
	fxcl_data(&a, 4, 8);
	fxcl_li(&a, 5, 0x779);
	for (k = 6; k <= 8; k++)
		fxcl_li(&a, k, 0);
	fxcl_data(&a, 9, UP_TASK);
	fxup_call(&a, UP_NEW_THREAD);
	fxup_call(&a, UP_YIELD);
	fxup_keep(&a, UP_INVOKES + 2);

	fxcl_li(&a, 3, 1);
	fxcl_data(&a, 4, UP_WORDS + 8);
	fxcl_li(&a, 5, 4);
	fxup_call(&a, UP_WRITE);
	fxcl_li(&a, 3, 1);
	fxcl_data(&a, 4, UP_OUT);
	fxcl_li(&a, 5, UP_END - UP_OUT);
	fxup_call(&a, UP_WRITE);
	fxcl_li(&a, 3, 0);
	fxa_leave(&a);

	vectors[1] = a.n * 4;
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, UP_FIRST));
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, UP_COUNT));
	fx_emit(&a, fx_d(FX_OP_ADDI, 3, 3, 1));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, UP_COUNT));
	fxcl_li(&a, 3, 0x33);
	fx_emit(&a, FX_BLR);

	return fxa_build(bytes, FX_MAX, &spec);
}

#endif
