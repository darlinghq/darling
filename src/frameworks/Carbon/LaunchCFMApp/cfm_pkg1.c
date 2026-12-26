/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 1: Script Manager, Text Utilities (and their old names), Text Services Manager, Dictionary Manager.
   Bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg1.h, listed in cfm_pkg1_rows.inc). Name the sources they are written
   from here; choices the sources leave open are rows of cfm_pkg1_GUESS.tsv.

   Sources: Inside Macintosh: Text (1993), appendix D "Renamed and Relocated Text Routines" (which old name is which routine), the
   chapters "Script Manager", "Text Utilities", "Text Services Manager" and "Dictionary Manager" (signatures, results); Multiversal
   (MIT) ScriptMgr.yaml and IntlUtil.yaml (signatures). */
#include "cfm_pkg1.h"

#include <string.h>

enum {
	SM_ROMAN = 0,           /* the only script system Darling has (GUESS K1-1) */
	PARAM_ERR = -50,
	UNIMP_ERR = -4,
	TSM_NO_OPEN_TS_ERR = -2508,
	NOT_BTREE_ERR = -410,   /* "File is not a dictionary" */
	BAD_COMPONENT_INSTANCE = (int)0x80008001u,
	IN_DESK = 0,
	/* Point(1, 1) as it arrives in a register: v in the high half, h in the low half */
	UNIT_SCALE = 0x00010001
};

static const char *pkg1_carbon(const struct cfm_bridge_env *env, const char *name, uint32_t a0, uint32_t a1, uint32_t a2,
	uint32_t a3, uint32_t a4, uint32_t a5, uint32_t a6, uint32_t *r3)
{
	uint32_t args[CFM_INVOKE_ARGS] = { a0, a1, a2, a3, a4, a5, a6 };
	uint32_t code;

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL || !env->tb->carbon(env->tb->ctx, name, &code))
		return "Text Utilities: Darling's Carbon cannot be called";
	*r3 = env->call(env->ctx, code, args);
	return NULL;
}

static uint32_t sign16(uint32_t v)
{
	return (uint32_t)(int32_t)(int16_t)(v & 0xFFFFu);
}

/* length bytes at a pointer the program passed, or NULL for a NIL pointer or one outside guest memory */
static uint8_t *out_bytes(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

static void clear_out(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	uint8_t *p = out_bytes(env, address, length);

	if (p != NULL)
		memset(p, 0, length);
}

/* ---- Script Manager and Text Utilities calls that name no script: the Roman script's ---- */

/* CharByte(textBuf, textOffset) and CharType(textBuf, textOffset) */
static const char *character(const struct cfm_bridge_env *env, const char *name, const uint32_t *args, uint32_t *result)
{
	uint32_t r3 = 0;
	const char *m = pkg1_carbon(env, name, args[0], args[1], SM_ROMAN, 0, 0, 0, 0, &r3);

	if (m == NULL)
		*result = sign16(r3);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_char_byte)
{
	return character(env, "CharacterByteType", args, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_char_type)
{
	return character(env, "CharacterType", args, result);
}

/* ParseTable(table): Boolean */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_parse_table)
{
	uint32_t r3 = 0;
	const char *m = pkg1_carbon(env, "FillParseTable", args[0], SM_ROMAN, 0, 0, 0, 0, 0, &r3);

	if (m == NULL)
		*result = r3 & 0xFFu;
	return m;
}

/* LowerText, UpperText, StripText, StripUpperText(textPtr, len) */
static const char *convert_text(const struct cfm_bridge_env *env, const char *name, const uint32_t *args)
{
	uint32_t ignored;

	return pkg1_carbon(env, name, args[0], args[1], SM_ROMAN, 0, 0, 0, 0, &ignored);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_lower_text)
{
	(void)result;
	return convert_text(env, "LowercaseText", args);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_upper_text)
{
	(void)result;
	return convert_text(env, "UppercaseText", args);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_strip_text)
{
	(void)result;
	return convert_text(env, "StripDiacritics", args);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_strip_upper_text)
{
	(void)result;
	return convert_text(env, "UppercaseStripDiacritics", args);
}

/* IUMagString(aPtr, bPtr, aLen, bLen): CompareText with no itl2 handle */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_iu_mag_string)
{
	uint32_t r3 = 0;
	const char *m = pkg1_carbon(env, "CompareText", args[0], args[1], args[2], args[3], 0, 0, 0, &r3);

	if (m == NULL)
		*result = sign16(r3);
	return m;
}

/* PortionText(textPtr, textLen): PortionLine of the only style run, unscaled */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_portion_text)
{
	return pkg1_carbon(env, "PortionLine", args[0], args[1], 0, UNIT_SCALE, UNIT_SCALE, 0, 0, result);
}

/* NFindWord(textPtr, textLength, offset, leadingEdge, breaks, offsets): FindWordBreaks of the Roman script (GUESS K1-2) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_n_find_word)
{
	uint32_t ignored;

	(void)result;
	return pkg1_carbon(env, "FindWordBreaks", args[0], args[1], args[2], args[3], args[4], args[5], SM_ROMAN, &ignored);
}

/* GetFormatOrder(ordering, firstFormat, lastFormat, lineRight, rlDirProc, dirParam): the order in which to draw the format runs
   of a line. Every run of the Roman script is left to right, so rlDirProc is not asked; a right-to-left line takes them last first
   (GUESS K1-3) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_get_format_order)
{
	int32_t first = (int16_t)(args[1] & 0xFFFFu), last = (int16_t)(args[2] & 0xFFFFu), i, count = last - first + 1;
	int right = (args[3] & 0xFFu) != 0;
	uint8_t *p;

	(void)result;
	if (count <= 0 || (p = out_bytes(env, args[0], (uint32_t)count * 2)) == NULL)
		return NULL;
	for (i = 0; i < count; i++) {
		int32_t v = right ? last - i : first + i;

		p[2 * i] = (uint8_t)((uint32_t)v >> 8);
		p[2 * i + 1] = (uint8_t)v;
	}
	return NULL;
}

/* SetFontLock, SetFScaleDisable, SetFractEnable: fonts are never purged and are drawn at any size by the host (GUESS K1-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_font_flag)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* GetScriptUtilityAddress and GetScriptQDPatchAddress: no script system patches anything, so there is no address (GUESS K1-5) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_no_patch)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* SetScriptUtilityAddress and SetScriptQDPatchAddress: nothing calls a patch */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_set_patch)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* ---- Text Services Manager: there are no text service components, so no component instance is valid ---- */

/* InitiateTextService(ts) and the other calls on a component instance: ComponentResult badComponentInstance */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_text_service)
{
	(void)env; (void)args;
	*result = (uint32_t)BAD_COMPONENT_INSTANCE;
	return NULL;
}

/* NewServiceWindow(wStorage, boundsRect, title, visible, theProc, behind, goAwayFlag, ts, VAR window): only a text service
   component makes one, and there is none (GUESS K1-6) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_new_service_window)
{
	const uint32_t *stack = cfm_bridge_stack_args(args);

	if (stack != NULL)
		clear_out(env, stack[0], 4);
	*result = (uint32_t)(int32_t)PARAM_ERR;
	return NULL;
}

/* CloseServiceWindow(window): paramErr for a window that is not a service window */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_close_service_window)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)PARAM_ERR;
	return NULL;
}

/* GetFrontServiceWindow(VAR window): NIL, there is no window in the service layer */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_get_front_service_window)
{
	clear_out(env, args[0], 4);
	*result = 0;
	return NULL;
}

/* FindServiceWindow(thePoint, VAR theWindow): inDesk and NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_find_service_window)
{
	clear_out(env, args[1], 4);
	*result = IN_DESK;
	return NULL;
}

/* SendAEFromTSMComponent(...): only an open text service sends one (GUESS K1-7) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_send_ae_from_tsm)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)TSM_NO_OPEN_TS_ERR;
	return NULL;
}

/* ---- Dictionary Manager: Darling reads and writes no dictionary files, so no file is one and no reference is open ---- */

/* InitializeDictionary(theFSSpecPtr, maximumKeyLength, keyAttributes, script) (GUESS K1-8) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_initialize_dictionary)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)UNIMP_ERR;
	return NULL;
}

/* OpenDictionary(theFSSpecPtr, accessPermission, VAR dictionaryReference) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_open_dictionary)
{
	clear_out(env, args[2], 4);
	*result = (uint32_t)(int32_t)NOT_BTREE_ERR;
	return NULL;
}

/* CloseDictionary, InsertRecordToDictionary, DeleteRecordFromDictionary, FindRecordInDictionary, GetDictionaryInformation and
   CompactDictionary (dictionaryReference, ...): the reference is not a dictionary's (GUESS K1-9) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_not_btree)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)NOT_BTREE_ERR;
	return NULL;
}

/* FindRecordByIndexInDictionary(dictionaryReference, recordIndex, attributeTable, VAR recordKey, recordDataHandle) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pkg1_find_record_by_index)
{
	clear_out(env, args[3], 1);  /* an empty key */
	*result = (uint32_t)(int32_t)NOT_BTREE_ERR;
	return NULL;
}
