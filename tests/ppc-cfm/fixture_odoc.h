/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The "open documents" fixture: a PowerPC Carbon program in a PEF container (imports from CarbonLib). It installs a handler for
   'aevt' 'odoc' (Inside Macintosh: Interapplication Communication, "Handling the Open Documents Event"), takes events until two such
   events came, and in the handler asks for each document as a file specification (typeFSS), opens it (FSpOpenDF) and reads 8 bytes.
   After every event it writes "ODOC1.result" in its default directory, in the layout of tests/m68k-classic/odoc1: 'ODC1', events,
   items, error (2 bytes each), then per item the AEGetNthPtr and FSpOpenDF results (2 each), the 8 bytes and the name (32, a Pascal
   string): 186 bytes. tests/ppc-cfm/check_odoc_pef.sh runs it. Built like fixture_drvq.h. */
#ifndef FIXTURE_ODOC_H
#define FIXTURE_ODOC_H

#include "fixture.h"

enum {
	FXOD_MAX = 2048,
	FXOD_I_NEWUPP = 0, FXOD_I_INSTALL, FXOD_I_WAIT, FXOD_I_PROCESS, FXOD_I_PARAM, FXOD_I_COUNT, FXOD_I_NTH, FXOD_I_OPENDF, FXOD_I_HCREATE,
	FXOD_I_HOPEN, FXOD_I_FSREAD, FXOD_I_FSWRITE, FXOD_I_FSCLOSE, FXOD_I_WRITE, FXOD_IMPORTS,
	/* data: the vectors of main and of the handler, then the slots */
	FXOD_HANDLER_VECTOR = 8, FXOD_SLOTS_AT = 16,
	FXOD_LIST = 80, FXOD_COUNT = 88, FXOD_KEY = 92, FXOD_TYPE = 96, FXOD_ACTUAL = 100, FXOD_REF = 104, FXOD_LEN = 108,
	FXOD_EVENT = 112, FXOD_SPEC = 128, FXOD_NAME = 200, FXOD_OUT = 216, FXOD_OUT_LEN = 10 + 4 * 44, FXOD_DATA_LEN = FXOD_OUT + FXOD_OUT_LEN,
	FXOD_OP_MULLI = 7, FXOD_OP_LHA = 42, FXOD_OP_STH = 44,
};

static void fxod_call(struct fx_asm *a, unsigned import)
{
	fx_call(a, FXOD_SLOTS_AT + 4 * import);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
}

static void fxod_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

/* rt = a four character code */
static void fxod_code(struct fx_asm *a, unsigned rt, const char *code)
{
	const uint8_t *c = (const uint8_t *)code;

	fx_emit(a, fx_d(FX_OP_ADDIS, rt, 0, (int)(c[0] << 8 | c[1])));
	fx_emit(a, fx_d(FX_OP_ORI, rt, rt, (int)(c[2] << 8 | c[3])));
}

static void fxod_addr(struct fx_asm *a, unsigned rt, int at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 2, at));
}

/* The handler: r3 = the event. r30 = the record of the item, r31 = the index of the document. */
static void fxod_handler(struct fx_asm *a)
{
	unsigned loop, done, next, next2;
	int i;

	fx_emit(a, FX_MFLR_R0);
	fx_emit(a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(a, fx_d(FX_OP_STW, 30, 1, 72));
	fx_emit(a, fx_d(FX_OP_STW, 31, 1, 76));
	fx_emit(a, fx_d(FXOD_OP_LHA, 4, 2, FXOD_OUT + 4));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 4, 1));
	fx_emit(a, fx_d(FXOD_OP_STH, 4, 2, FXOD_OUT + 4));
	/* AEGetParamDesc(event, keyDirectObject, typeAEList, &list) */
	fxod_code(a, 4, "----");
	fxod_code(a, 5, "list");
	fxod_addr(a, 6, FXOD_LIST);
	fxod_call(a, FXOD_I_PARAM);
	fx_emit(a, fx_d(FXOD_OP_STH, 3, 2, FXOD_OUT + 8));
	fxod_addr(a, 3, FXOD_LIST);
	fxod_addr(a, 4, FXOD_COUNT);
	fxod_call(a, FXOD_I_COUNT);
	fxod_li(a, 31, 1);
	loop = a->n;
	fx_emit(a, fx_d(FX_OP_LWZ, 4, 2, FXOD_COUNT));
	fx_emit(a, 0x7C000000u | 31u << 16 | 4u << 11);  /* cmpw r31, r4 */
	done = fx_emit(a, 0x41810000);  /* bgt */
	fx_emit(a, fx_d(FXOD_OP_LHA, 4, 2, FXOD_OUT + 6));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 4, 4));
	next = fx_emit(a, 0x40800000);  /* bge: no room for more */
	fx_emit(a, fx_d(FXOD_OP_MULLI, 30, 4, 44));
	fx_emit(a, 0x7C000214u | 30u << 21 | 30u << 16 | 2u << 11);  /* add r30, r30, r2 */
	fx_emit(a, fx_d(FX_OP_ADDI, 30, 30, FXOD_OUT + 10));
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 4, 1));
	fx_emit(a, fx_d(FXOD_OP_STH, 4, 2, FXOD_OUT + 6));
	/* AEGetNthPtr(&list, index, typeFSS, &keyword, &type, &spec, 70, &actual) */
	fxod_addr(a, 3, FXOD_LIST);
	fx_emit(a, fx_d(FX_OP_ADDI, 4, 31, 0));
	fxod_code(a, 5, "fss ");
	fxod_addr(a, 6, FXOD_KEY);
	fxod_addr(a, 7, FXOD_TYPE);
	fxod_addr(a, 8, FXOD_SPEC);
	fxod_li(a, 9, 70);
	fxod_addr(a, 10, FXOD_ACTUAL);
	fxod_call(a, FXOD_I_NTH);
	fx_emit(a, fx_d(FXOD_OP_STH, 3, 30, 0));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	next2 = fx_emit(a, 0x40820000);  /* bne */
	for (i = 0; i < 32; i += 4) {  /* the name of the specification */
		fx_emit(a, fx_d(FX_OP_LWZ, 4, 2, FXOD_SPEC + 6 + i));
		fx_emit(a, fx_d(FX_OP_STW, 4, 30, 12 + i));
	}
	fxod_addr(a, 3, FXOD_SPEC);
	fxod_li(a, 4, 1);  /* fsRdPerm */
	fxod_addr(a, 5, FXOD_REF);
	fxod_call(a, FXOD_I_OPENDF);
	fx_emit(a, fx_d(FXOD_OP_STH, 3, 30, 2));
	fx_emit(a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	i = (int)fx_emit(a, 0x40820000);  /* bne */
	fxod_li(a, 4, 8);
	fx_emit(a, fx_d(FX_OP_STW, 4, 2, FXOD_LEN));
	fx_emit(a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_REF));
	fxod_addr(a, 4, FXOD_LEN);
	fx_emit(a, fx_d(FX_OP_ADDI, 5, 30, 4));
	fxod_call(a, FXOD_I_FSREAD);
	fx_emit(a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_REF));
	fxod_call(a, FXOD_I_FSCLOSE);
	fx_branch_to(a, (unsigned)i, a->n, 0xFFFC);
	fx_branch_to(a, next2, a->n, 0xFFFC);
	fx_emit(a, fx_d(FX_OP_ADDI, 31, 31, 1));
	fx_branch_to(a, fx_emit(a, 0x48000000), loop, 0x03FFFFFC);
	fx_branch_to(a, done, a->n, 0xFFFC);
	fx_branch_to(a, next, a->n, 0xFFFC);
	/* HCreate(0, 0, name, 'TEST', 'DATA'), HOpen(0, 0, name, fsRdWrPerm, &ref), FSWrite, FSClose */
	fxod_li(a, 3, 0);
	fxod_li(a, 4, 0);
	fxod_addr(a, 5, FXOD_NAME);
	fxod_code(a, 6, "TEST");
	fxod_code(a, 7, "DATA");
	fxod_call(a, FXOD_I_HCREATE);
	fxod_li(a, 3, 0);
	fxod_li(a, 4, 0);
	fxod_addr(a, 5, FXOD_NAME);
	fxod_li(a, 6, 3);
	fxod_addr(a, 7, FXOD_REF);
	fxod_call(a, FXOD_I_HOPEN);
	fxod_li(a, 4, FXOD_OUT_LEN);
	fx_emit(a, fx_d(FX_OP_STW, 4, 2, FXOD_LEN));
	fx_emit(a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_REF));
	fxod_addr(a, 4, FXOD_LEN);
	fxod_addr(a, 5, FXOD_OUT);
	fxod_call(a, FXOD_I_FSWRITE);
	fx_emit(a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_REF));
	fxod_call(a, FXOD_I_FSCLOSE);
	fxod_li(a, 3, 0);  /* noErr */
	fx_emit(a, fx_d(FX_OP_LWZ, 30, 1, 72));
	fx_emit(a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(a, FX_MTLR_R0);
	fx_emit(a, FX_BLR);
}

static size_t fx_odoc(uint8_t *b)
{
	static const char *const names[FXOD_IMPORTS] = { "NewAEEventHandlerUPP", "AEInstallEventHandler", "WaitNextEvent", "AEProcessAppleEvent",
		"AEGetParamDesc", "AECountItems", "AEGetNthPtr", "FSpOpenDF", "HCreate", "HOpen", "FSRead", "FSWrite", "FSClose", "write" };
	static const char result[] = "\014ODOC1.result";
	struct fx_asm a;
	unsigned handler, loop, other, finish, enough;
	uint8_t *data, *loader;
	size_t length;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -80));
	fx_emit(&a, fx_d(FX_OP_STW, 31, 1, 76));
	fxod_addr(&a, 3, FXOD_HANDLER_VECTOR);
	fxod_call(&a, FXOD_I_NEWUPP);
	/* AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, upp, 0, false) */
	fx_emit(&a, fx_d(FX_OP_ADDI, 5, 3, 0));
	fxod_code(&a, 3, "aevt");
	fxod_code(&a, 4, "odoc");
	fxod_li(&a, 6, 0);
	fxod_li(&a, 7, 0);
	fxod_call(&a, FXOD_I_INSTALL);
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 0));
	finish = fx_emit(&a, 0x40820000);  /* bne */
	fxod_li(&a, 31, 600);  /* waits of one second */
	loop = a.n;
	fxod_li(&a, 3, -1);
	fxod_addr(&a, 4, FXOD_EVENT);
	fxod_li(&a, 5, 60);
	fxod_li(&a, 6, 0);
	fxod_call(&a, FXOD_I_WAIT);
	fx_emit(&a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_EVENT));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 23));  /* kHighLevelEvent */
	other = fx_emit(&a, 0x40820000);  /* bne */
	fxod_addr(&a, 3, FXOD_EVENT);
	fxod_call(&a, FXOD_I_PROCESS);
	fx_emit(&a, fx_d(FXOD_OP_LHA, 3, 2, FXOD_OUT + 4));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 3, 2));
	enough = fx_emit(&a, 0x40800000);  /* bge */
	fx_branch_to(&a, other, a.n, 0xFFFC);
	fx_emit(&a, fx_d(FX_OP_ADDI, 31, 31, -1));
	fx_emit(&a, fx_d(FX_OP_CMPWI, 0, 31, 0));
	fx_branch_to(&a, fx_emit(&a, 0x40820000), loop, 0xFFFC);  /* bne */
	fx_branch_to(&a, finish, a.n, 0xFFFC);
	fx_branch_to(&a, enough, a.n, 0xFFFC);
	fxod_li(&a, 3, 0);
	fx_emit(&a, fx_d(FX_OP_LWZ, 31, 1, 76));
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 80));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);
	handler = a.n * 4;
	fxod_handler(&a);

	/* two transition vectors; the loader takes a second one for an initialization routine, which this is not */
	length = fx_import_app_vectors(b, FXOD_MAX, "CarbonLib", a.w, a.n, FXOD_DATA_LEN, names, FXOD_IMPORTS, 2, &data);
	if (length == 0)
		return 0;
	loader = data + FXOD_DATA_LEN;
	fx_put32(loader + 8, (uint32_t)-1);
	fx_put32(loader + 12, 0);
	fx_put32(data + FXOD_HANDLER_VECTOR, handler);
	memcpy(data + FXOD_NAME, result, sizeof result - 1);
	memcpy(data + FXOD_OUT, "ODC1", 4);
	return length;
}

#endif
