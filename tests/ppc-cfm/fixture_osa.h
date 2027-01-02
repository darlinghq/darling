/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
#ifndef FIXTURE_OSA_H
#define FIXTURE_OSA_H

#include "fixture_applibs.h"
#include "fixture_carbonlib.h"

#define FXOSA_OSA(name) { "AppleScriptLib", 0, 0, 0, #name, 2, 0 }
#define FXOSA_CARBON(name) { "CarbonLib", 0, 0, 0, #name, 2, 0 }

enum {
	S_FIND, S_OPEN, S_DEFAULT, S_CLOSE, S_CAN_DO, S_DISPATCH, S_CREATE_DESC, S_DISPOSE_DESC, S_GET_DATA,
	S_COMPILE, S_EXECUTE, S_DISPLAY, S_ERROR, S_STORE, S_LOAD, S_DISPOSE,
	S_NEW_ACTIVE, S_NEW_SEND, S_SET_ACTIVE, S_SET_SEND, S_WRITE, S_IMPORTS,
};

static const struct fxa_import fxosa_imports[] = {
	FXOSA_CARBON(FindNextComponent), FXOSA_CARBON(OpenComponent),
	FXOSA_CARBON(OpenDefaultComponent), FXOSA_CARBON(CloseComponent),
	FXOSA_CARBON(ComponentFunctionImplemented), FXOSA_CARBON(CallComponentDispatch), FXOSA_CARBON(AECreateDesc),
	FXOSA_CARBON(AEDisposeDesc), FXOSA_CARBON(AEGetDescData),
	FXOSA_OSA(OSACompile), FXOSA_OSA(OSAExecute), FXOSA_OSA(OSADisplay),
	FXOSA_OSA(OSAScriptError), FXOSA_OSA(OSAStore), FXOSA_OSA(OSALoad), FXOSA_OSA(OSADispose),
	FXOSA_CARBON(NewOSAActiveUPP), FXOSA_CARBON(NewOSASendUPP),
	FXOSA_OSA(OSASetActiveProc), FXOSA_OSA(OSASetSendProc),
	{ "StdCLib", 0, 0, 0, "write", 2, 0 },
};

#undef FXOSA_OSA
#undef FXOSA_CARBON

enum {
	S_DESCRIPTION = 24 + S_IMPORTS * 4, S_COMPONENT = S_DESCRIPTION + 20,
	S_SOURCE = S_COMPONENT + 4, S_TEXT = S_SOURCE + 8,
	S_STORED = S_TEXT + 8, S_SCRIPT = S_STORED + 8, S_VALUE = S_SCRIPT + 4,
	S_REQUEST = S_VALUE + 4, S_INPUT = S_REQUEST + 20,
	S_OUTPUT = S_INPUT + 32, S_STATUS_WORDS = 20, S_ACTIVE = S_OUTPUT + 4 * S_STATUS_WORDS,
	S_SENT = S_ACTIVE + 4, S_AE_TYPE = S_SENT + 4, S_MODE = S_AE_TYPE + 4,
	S_DATA_END = S_MODE + 4,
};

static void fxosa_load(struct fx_asm *code, unsigned reg, int at)
{
	fx_emit(code, fx_d(FX_OP_LWZ, reg, 2, at));
}

static void fxosa_save(struct fx_asm *code, unsigned reg, int at)
{
	fx_emit(code, fx_d(FX_OP_STW, reg, 2, at));
}

static void fxosa_constant(struct fx_asm *code, unsigned reg, uint32_t value)
{
	fx_emit(code, fx_d(FX_OP_ADDIS, reg, 0, value >> 16));
	fx_emit(code, fx_d(FX_OP_ORI, reg, reg, value & 0xFFFF));
}

static void fxosa_call(struct fx_asm *code, unsigned slot)
{
	fxa_call(code, 24 + 4 * slot);
}

static void fxosa_status(struct fx_asm *code, unsigned slot, unsigned output)
{
	fxosa_call(code, slot);
	fxosa_save(code, 3, S_OUTPUT + 4 * (int)output);
}

static void fxosa_source(struct fx_asm *code, int offset, unsigned length, unsigned output)
{
	fxosa_constant(code, 3, 0x54455854); /* typeChar */
	fxcl_data(code, 4, S_INPUT + offset);
	fxcl_li(code, 5, length);
	fxcl_data(code, 6, S_SOURCE);
	fxosa_status(code, S_CREATE_DESC, output);
}

static void fxosa_compile_args(struct fx_asm *code)
{
	fxosa_load(code, 3, S_COMPONENT);
	fxcl_data(code, 4, S_SOURCE);
	fxcl_li(code, 5, 0);
	fxcl_data(code, 6, S_SCRIPT);
}

static void fxosa_execute(struct fx_asm *code, unsigned output)
{
	fxosa_load(code, 3, S_COMPONENT);
	fxosa_load(code, 4, S_SCRIPT);
	fxcl_li(code, 5, 0);
	fxcl_li(code, 6, 0);
	fxcl_data(code, 7, S_VALUE);
	fxosa_status(code, S_EXECUTE, output);
}

static void fxosa_dispose(struct fx_asm *code, int descriptor)
{
	fxcl_data(code, 3, descriptor);
	fxosa_call(code, S_DISPOSE_DESC);
}

static void fxosa_dispose_id(struct fx_asm *code, int at)
{
	fxosa_load(code, 3, S_COMPONENT);
	fxosa_load(code, 4, at);
	fxosa_call(code, S_DISPOSE);
	fxcl_li(code, 0, 0);
	fxosa_save(code, 0, at);
}

static void fxosa_capture_text(struct fx_asm *code, unsigned output)
{
	fxcl_data(code, 3, S_TEXT);
	fxcl_data(code, 4, S_OUTPUT + 4 * output);
	fxcl_li(code, 5, 1);
	fxosa_call(code, S_GET_DATA);
	fxosa_dispose(code, S_TEXT);
}

static size_t fx_osa(uint8_t *bytes)
{
	static const uint8_t input[] = "2 + 3" "2 +" "\307event tstsping\310";
	struct fx_asm code = { { 0 }, 0 };
	uint32_t vectors[3] = { 0 };
	uint8_t data[S_DATA_END] = { 0 };
	struct fxa_spec spec = { &code, vectors, 3, 0, -1, -1, fxosa_imports, S_IMPORTS,
		NULL, 0, sizeof data, data };

	fx_put32(data + S_DESCRIPTION, 0x6F736120); /* 'osa ' */
	fx_put32(data + S_DESCRIPTION + 4, 0x61736372); /* 'ascr' */
	memcpy(data + S_INPUT, input, sizeof input);
	fx_put32(data + S_REQUEST, 0x000C0103); /* flags 0, 12 argument bytes, kOSASelectCompile */

	fxa_enter(&code);
	fxcl_li(&code, 3, 0);
	fxcl_data(&code, 4, S_DESCRIPTION);
	fxosa_call(&code, S_FIND);
	fxosa_call(&code, S_OPEN);
	fxosa_call(&code, S_CLOSE);
	fxosa_save(&code, 3, S_OUTPUT);
	fxosa_constant(&code, 3, 0x6F736120);
	fxosa_constant(&code, 4, 0x61736372);
	fxosa_call(&code, S_DEFAULT);
	fxosa_save(&code, 3, S_COMPONENT);
	fxcl_li(&code, 4, 0x0103); /* kOSASelectCompile */
	fxosa_status(&code, S_CAN_DO, 19);

	fxcl_data(&code, 3, 8); /* first callback's transition vector */
	fxosa_call(&code, S_NEW_ACTIVE);
	fx_emit(&code, fx_x(FX_XO_OR, 3, 4, 3));
	fxosa_load(&code, 3, S_COMPONENT);
	fxcl_li(&code, 5, 0x137);
	fxosa_status(&code, S_SET_ACTIVE, 1);

	fxosa_source(&code, 0, 5, 2);
	fxosa_compile_args(&code);
	fxosa_status(&code, S_COMPILE, 3);
	fxosa_execute(&code, 4);
	fxosa_load(&code, 3, S_COMPONENT);
	fxosa_load(&code, 4, S_VALUE);
	fxosa_constant(&code, 5, 0x54455854);
	fxcl_li(&code, 6, 0);
	fxcl_data(&code, 7, S_TEXT);
	fxosa_status(&code, S_DISPLAY, 5);
	fxosa_capture_text(&code, 6);
	fxosa_dispose_id(&code, S_VALUE);

	fxosa_load(&code, 3, S_COMPONENT);
	fxosa_load(&code, 4, S_SCRIPT);
	fxosa_constant(&code, 5, 0x73637074); /* 'scpt' */
	fxcl_li(&code, 6, 0);
	fxcl_data(&code, 7, S_STORED);
	fxosa_status(&code, S_STORE, 7);
	fxosa_dispose_id(&code, S_SCRIPT);
	fxosa_load(&code, 3, S_COMPONENT);
	fxcl_data(&code, 4, S_STORED);
	fxcl_li(&code, 5, 0);
	fxcl_data(&code, 6, S_SCRIPT);
	fxosa_status(&code, S_LOAD, 8);
	fxosa_execute(&code, 9);
	fxosa_dispose_id(&code, S_VALUE);
	fxosa_dispose_id(&code, S_SCRIPT);
	fxosa_dispose(&code, S_STORED);

	/* Call the same component directly with classic, last-argument-first glue. */
	fxcl_data(&code, 4, S_SCRIPT);
	fxosa_save(&code, 4, S_REQUEST + 4);
	fxcl_data(&code, 4, S_SOURCE);
	fxosa_save(&code, 4, S_REQUEST + 12);
	fxosa_load(&code, 4, S_COMPONENT);
	fxosa_save(&code, 4, S_REQUEST + 16);
	fxcl_data(&code, 3, S_REQUEST);
	fxosa_status(&code, S_DISPATCH, 10);
	fxosa_dispose_id(&code, S_SCRIPT);
	fxosa_dispose(&code, S_SOURCE);

	fxosa_source(&code, 5, 3, 11);
	fxosa_compile_args(&code);
	fxosa_status(&code, S_COMPILE, 12);
	fxosa_load(&code, 3, S_COMPONENT);
	fxosa_constant(&code, 4, 0x65727273); /* kOSAErrorMessage */
	fxosa_constant(&code, 5, 0x54455854);
	fxcl_data(&code, 6, S_TEXT);
	fxosa_status(&code, S_ERROR, 13);
	fxosa_dispose(&code, S_TEXT);
	fxosa_dispose(&code, S_SOURCE);

	fxcl_data(&code, 3, 16); /* second callback's transition vector */
	fxosa_call(&code, S_NEW_SEND);
	fx_emit(&code, fx_x(FX_XO_OR, 3, 4, 3));
	fxosa_load(&code, 3, S_COMPONENT);
	fxcl_li(&code, 5, 0x246);
	fxosa_status(&code, S_SET_SEND, 14);
	fxosa_source(&code, 8, sizeof input - 9, 15);
	fxosa_compile_args(&code);
	fxosa_status(&code, S_COMPILE, 16);
	fxosa_execute(&code, 17);
	fxosa_dispose(&code, S_SOURCE);
	fxosa_dispose_id(&code, S_SCRIPT);
	fxosa_load(&code, 3, S_COMPONENT);
	fxosa_status(&code, S_CLOSE, 18);

	fxcl_li(&code, 3, 1);
	fxcl_data(&code, 4, S_OUTPUT);
	fxcl_li(&code, 5, S_DATA_END - S_OUTPUT);
	fxosa_call(&code, S_WRITE);
	fx_emit(&code, fx_d(FX_OP_XORI, 3, 3, S_DATA_END - S_OUTPUT));
	fxa_leave(&code);

	vectors[1] = code.n * 4;
	fxosa_save(&code, 3, S_ACTIVE); /* refCon */
	fxcl_li(&code, 3, 0);
	fx_emit(&code, FX_BLR);

	vectors[2] = code.n * 4;
	fxosa_save(&code, 10, S_SENT); /* eighth parameter is refCon */
	fx_emit(&code, fx_d(FX_OP_LWZ, 12, 3, 0));
	fxosa_save(&code, 12, S_AE_TYPE);
	fxosa_save(&code, 5, S_MODE);
	fxcl_li(&code, 3, 0);
	fx_emit(&code, FX_BLR);

	return fxa_build(bytes, FX_MAX, &spec);
}

#endif
