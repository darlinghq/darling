/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The QuickDraw 3D fixture: a PEF application that imports QuickDraw 3D's calls from the CFM library "QuickDraw(TM) 3D"
   (the (TM) is the Mac Roman byte 0xAA, as the library of QuickDraw 3D 1.6 is named), so that the launch stops if
   Quesa is not behind that name or lacks one of them. It calls
     Q3Initialize()                                      kQ3Success (1)
     Q3IsInitialized()                                   kQ3True (1)
     Q3GetVersion(&major, &minor)                        kQ3Success and a nonzero major version (Quesa reports its own)
     Q3AttributeSet_New()                                an object (not NULL)
     Q3Shared_GetReferenceCount(object)                  1
     Q3Object_Dispose(object)                            kQ3Success
     Q3Exit()                                            kQ3Success
   and writes the nine results, a big-endian word each, to file 1 with StdCLib's write. The other imports are only looked
   up. Checked by tests/ppc-cfm/check_quesa_pef.sh. Built like fixture_carbonlib.h. */
#ifndef FIXTURE_QUESA_H
#define FIXTURE_QUESA_H

#include "fixture.h"

/* The names that are called come first, in this order; write (StdCLib) is the last import */
static const char *const fxq3_names[] = {
	"Q3Initialize", "Q3IsInitialized", "Q3GetVersion", "Q3AttributeSet_New", "Q3Shared_GetReferenceCount",
	"Q3Object_Dispose", "Q3Exit",
	/* only looked up */
	"Q3Error_Get", "Q3Object_IsType", "Q3Matrix4x4_SetIdentity", "Q3Point3D_Distance", "Q3View_New",
	"Q3Box_New", "Q3DrawContext_SetClearImageColor", "Q3Renderer_NewFromType",
	"Q3Group_New", "Q3Group_AddObject", "Q3Storage_GetType", "Q3File_New", "Q3Shader_GetType",
	"Q3Camera_GetType", "Q3Light_GetState", "Q3Set_Add", "Q3String_GetType", "Q3Transform_GetType",
	"Q3Style_GetType", "Q3Pick_GetType", "Q3Memory_Allocate", "Q3Memory_Clear",
	"write",
};

enum {
	FXQ3_MAX = FX_MAX,
	FXQ3_IMPORTS = sizeof fxq3_names / sizeof fxq3_names[0],
	FXQ3_SLOT_INIT = 8, FXQ3_SLOT_ISINIT = 12, FXQ3_SLOT_VERSION = 16, FXQ3_SLOT_NEWSET = 20, FXQ3_SLOT_REFCOUNT = 24,
	FXQ3_SLOT_DISPOSE = 28, FXQ3_SLOT_EXIT = 32,
	FXQ3_SLOT_WRITE = 8 + 4 * (FXQ3_IMPORTS - 1),
	FXQ3_MAJOR_AT = 8 + 4 * FXQ3_IMPORTS + 8,           /* two words for Q3GetVersion */
	FXQ3_MINOR_AT = FXQ3_MAJOR_AT + 4,
	FXQ3_OUT_AT = FXQ3_MINOR_AT + 12, FXQ3_OUT_LEN = 36,
	FXQ3_DATA_LEN = FXQ3_OUT_AT + FXQ3_OUT_LEN + 8,
};

static void fxq3_li(struct fx_asm *a, unsigned rt, int value)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 0, value));
}

static void fxq3_data(struct fx_asm *a, unsigned rt, int at)
{
	fx_emit(a, fx_d(FX_OP_ADDI, rt, 2, at));
}

/* Calls the import of slot and stores r3 at out (r2 + out) */
static void fxq3_call_store(struct fx_asm *a, unsigned slot, int out)
{
	fx_call(a, slot);
	fx_emit(a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(a, fx_d(FX_OP_STW, 3, 2, out));
}

/* Returns the length of the fixture, 0 if it does not fit */
static size_t fx_quesa(uint8_t *b)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fxq3_call_store(&a, FXQ3_SLOT_INIT, FXQ3_OUT_AT);                       /* Q3Initialize() */
	fxq3_call_store(&a, FXQ3_SLOT_ISINIT, FXQ3_OUT_AT + 4);                 /* Q3IsInitialized() */
	fxq3_data(&a, 3, FXQ3_MAJOR_AT);                                       /* Q3GetVersion(&major, &minor) */
	fxq3_data(&a, 4, FXQ3_MINOR_AT);
	fxq3_call_store(&a, FXQ3_SLOT_VERSION, FXQ3_OUT_AT + 8);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXQ3_MAJOR_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXQ3_OUT_AT + 12));
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXQ3_MINOR_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXQ3_OUT_AT + 16));
	fxq3_call_store(&a, FXQ3_SLOT_NEWSET, FXQ3_OUT_AT + 20);                /* Q3AttributeSet_New() */
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXQ3_OUT_AT + 20));                 /* Q3Shared_GetReferenceCount(object) */
	fxq3_call_store(&a, FXQ3_SLOT_REFCOUNT, FXQ3_OUT_AT + 24);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXQ3_OUT_AT + 20));                 /* Q3Object_Dispose(object) */
	fxq3_call_store(&a, FXQ3_SLOT_DISPOSE, FXQ3_OUT_AT + 28);
	fxq3_call_store(&a, FXQ3_SLOT_EXIT, FXQ3_OUT_AT + 32);                  /* Q3Exit() */

	fxq3_li(&a, 3, 1);                                                    /* write(1, results, 36) */
	fxq3_data(&a, 4, FXQ3_OUT_AT);
	fxq3_li(&a, 5, FXQ3_OUT_LEN);
	fx_call(&a, FXQ3_SLOT_WRITE);
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXQ3_OUT_LEN));                    /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app_from(b, FXQ3_MAX, "QuickDraw\252 3D", a.w, a.n, FXQ3_DATA_LEN, fxq3_names, FXQ3_IMPORTS, &data);
	return len;
}

#endif
