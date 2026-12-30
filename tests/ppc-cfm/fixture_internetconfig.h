/* SPDX-License-Identifier: GPL-3.0-only */
/* The Internet Config fixture: a PEF application that imports from InternetConfigLib (under either of its two fragment names) and, with no handler of any scheme of its
   own, does what a program that opens its web page when it quits does:
     ICStart(&inst, 'vdmc')                                        noErr
     ICFindConfigFile(inst, 0, NULL)                              noErr (a classic-only call)
     ICGetPref(inst, "\pvdmc-absent", &attr, NULL, &size)         icPrefNotFoundErr (-666)
     ICLaunchURL(inst, "\p", "vdictest:x", 10, &start, &end)      icPrefNotFoundErr: nothing handles the scheme; end 10
     ICStop(inst)                                                 noErr
   and writes the five results and the selection's end, a big-endian word each, to file 1 with StdCLib's write.
   Checked by tests/ppc-cfm/check_internetconfig_pef.sh. Built like fixture_carbonlib.h. */
#ifndef FIXTURE_INTERNETCONFIG_H
#define FIXTURE_INTERNETCONFIG_H

#include "fixture_carbonlib.h"

static const char *const fxic_names[] = { "ICStart", "ICFindConfigFile", "ICGetPref", "ICLaunchURL", "ICStop", "write" };

enum {
	FXIC_IMPORTS = sizeof fxic_names / sizeof fxic_names[0],
	FXIC_INST_AT = 8 + 4 * FXIC_IMPORTS + 8,
	FXIC_KEY_AT = FXIC_INST_AT + 8,          /* "\pvdmc-absent" */
	FXIC_EMPTY_AT = FXIC_KEY_AT + 16,        /* "\p" */
	FXIC_URL_AT = FXIC_EMPTY_AT + 8,         /* "vdictest:x" */
	FXIC_ATTR_AT = FXIC_URL_AT + 16,
	FXIC_SIZE_AT = FXIC_ATTR_AT + 8,
	FXIC_START_AT = FXIC_SIZE_AT + 8,
	FXIC_END_AT = FXIC_START_AT + 4,
	FXIC_OUT_AT = FXIC_END_AT + 8, FXIC_OUT_LEN = 24,
	FXIC_DATA_LEN = FXIC_OUT_AT + FXIC_OUT_LEN + 8,
};

#define FXIC_SLOT(i) (8 + 4 * (i))  /* the TOC slot of import i */

static void fxic_instance(struct fx_asm *a, unsigned rt)
{
	fx_emit(a, fx_d(FX_OP_LWZ, rt, 2, FXIC_INST_AT));
}

static size_t fx_internetconfig(uint8_t *b, const char *library)
{
	struct fx_asm a;
	uint8_t *data;
	size_t len;

	memset(&a, 0, sizeof a);
	fx_emit(&a, FX_MFLR_R0);
	fx_emit(&a, fx_d(FX_OP_STW, 0, 1, 8));
	fx_emit(&a, fx_d(FX_OP_STWU, 1, 1, -64));

	fxcl_data(&a, 3, FXIC_INST_AT);                          /* ICStart(&inst, 'vdmc') */
	fx_emit(&a, fx_d(FX_OP_ADDIS, 4, 0, 0x7664));
	fx_emit(&a, fx_d(FX_OP_ADDI, 4, 4, 0x6d63));
	fxcl_call_store(&a, FXIC_SLOT(0), FXIC_OUT_AT);
	fxic_instance(&a, 3);                                    /* ICFindConfigFile(inst, 0, NULL) */
	fxcl_li(&a, 4, 0);
	fxcl_li(&a, 5, 0);
	fxcl_call_store(&a, FXIC_SLOT(1), FXIC_OUT_AT + 4);
	fxic_instance(&a, 3);                                    /* ICGetPref(inst, key, &attr, NULL, &size) */
	fxcl_data(&a, 4, FXIC_KEY_AT);
	fxcl_data(&a, 5, FXIC_ATTR_AT);
	fxcl_li(&a, 6, 0);
	fxcl_data(&a, 7, FXIC_SIZE_AT);
	fxcl_call_store(&a, FXIC_SLOT(2), FXIC_OUT_AT + 8);
	fxic_instance(&a, 3);                                    /* ICLaunchURL(inst, "\p", url, 10, &start, &end) */
	fxcl_data(&a, 4, FXIC_EMPTY_AT);
	fxcl_data(&a, 5, FXIC_URL_AT);
	fxcl_li(&a, 6, 10);
	fxcl_data(&a, 7, FXIC_START_AT);
	fxcl_data(&a, 8, FXIC_END_AT);
	fxcl_call_store(&a, FXIC_SLOT(3), FXIC_OUT_AT + 12);
	fxic_instance(&a, 3);                                    /* ICStop(inst) */
	fxcl_call_store(&a, FXIC_SLOT(4), FXIC_OUT_AT + 16);
	fx_emit(&a, fx_d(FX_OP_LWZ, 3, 2, FXIC_END_AT));
	fx_emit(&a, fx_d(FX_OP_STW, 3, 2, FXIC_OUT_AT + 20));

	fxcl_li(&a, 3, 1);                                      /* write(1, results, 24) */
	fxcl_data(&a, 4, FXIC_OUT_AT);
	fxcl_li(&a, 5, FXIC_OUT_LEN);
	fx_call(&a, FXIC_SLOT(FXIC_IMPORTS - 1));
	fx_emit(&a, fx_d(FX_OP_LWZ, 2, 1, 20));
	fx_emit(&a, fx_d(FX_OP_XORI, 3, 3, FXIC_OUT_LEN));      /* 0 if write wrote it all */
	fx_emit(&a, fx_d(FX_OP_ADDI, 1, 1, 64));
	fx_emit(&a, fx_d(FX_OP_LWZ, 0, 1, 8));
	fx_emit(&a, FX_MTLR_R0);
	fx_emit(&a, FX_BLR);

	len = fx_import_app_from(b, FX_MAX, library, a.w, a.n, FXIC_DATA_LEN, fxic_names, FXIC_IMPORTS, &data);
	if (len == 0)
		return 0;
	memcpy(data + FXIC_KEY_AT, "\013vdmc-absent", 12);
	memcpy(data + FXIC_URL_AT, "vdictest:x", 10);
	return len;
}

#endif
