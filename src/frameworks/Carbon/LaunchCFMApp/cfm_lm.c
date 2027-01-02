/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The InterfaceLib accessors of the low-memory globals that Carbon does not have (the Carbon specification lists them as
   unsupported; names and types: Apple's LowMem.h). They read and write the classic low-memory block, so that a PowerPC
   program sees the value the Toolbox keeps there and the one 68K code reads at the address. A global the Toolbox does not
   keep reads as what was last set, zero at the start. */
#include "cfm_lm.h"

#include <string.h>

#include "classic_be.h"
#include "classic_toolbox.h"
#include "classic_scrap.h"

/* The global in the block; NULL with *why set when there is none */
static uint8_t *global(const struct cfm_bridge_env *env, const char *name, uint32_t size, const char **why)
{
	uint8_t *at = env->classic != NULL ? classic_tb_global(env->classic, name, size) : NULL;

	*why = at != NULL ? NULL : "LaunchCFMApp: there is no low-memory global for this accessor";
	return at;
}

/* Big endian, as the globals are; a signed word is sign-extended into the result register */
static const char *get(const struct cfm_bridge_env *env, const char *name, uint32_t size, int is_signed, uint32_t *result)
{
	const char *why;
	const uint8_t *at = global(env, name, size, &why);
	uint32_t value = 0, i;

	if (at == NULL)
		return why;
	for (i = 0; i < size; i++)
		value = value << 8 | at[i];
	*result = is_signed && size == 2 ? (uint32_t)(int32_t)(int16_t)value : value;
	return NULL;
}

static const char *set(const struct cfm_bridge_env *env, const char *name, uint32_t size, uint32_t value)
{
	const char *why;
	uint8_t *at = global(env, name, size, &why);
	uint32_t i;

	if (at == NULL)
		return why;
	for (i = 0; i < size; i++)
		at[i] = (uint8_t)(value >> 8 * (size - 1 - i));
	return NULL;
}

/* The accessors of the blocks and patterns take the address of the program's copy */
static const char *copy(const struct cfm_bridge_env *env, const char *name, uint32_t size, uint32_t pointer, int to_global)
{
	const char *why;
	uint8_t *at = global(env, name, size, &why);
	uint8_t *other = env->guest != NULL ? env->guest(env->ctx, pointer, size) : NULL;

	if (at == NULL)
		return why;
	if (other == NULL)
		return "LaunchCFMApp: the block of a low-memory accessor is not in guest memory";
	memmove(to_global ? at : other, to_global ? other : at, size);
	return NULL;
}

#define LM_GET(name, variable, size, is_signed) \
	CFM_TOOLBOX_ROUTINE(cfm_lm_get_##name) \
	{ \
		(void)args; \
		return get(env, variable, size, is_signed, result); \
	}
#define LM_SET(name, variable, size) \
	CFM_TOOLBOX_ROUTINE(cfm_lm_set_##name) \
	{ \
		(void)result; \
		return set(env, variable, size, args[0]); \
	}
#define LM_COPY(name, variable, size) \
	CFM_TOOLBOX_ROUTINE(cfm_lm_get_##name) \
	{ \
		(void)result; \
		return copy(env, variable, size, args[0], 0); \
	} \
	CFM_TOOLBOX_ROUTINE(cfm_lm_set_##name) \
	{ \
		(void)result; \
		return copy(env, variable, size, args[0], 1); \
	}
#include "cfm_lm_globals.inc"

extern void classic_scrap_refresh(int point) __attribute__((weak));

CFM_TOOLBOX_ROUTINE(cfm_lm_get_ScrapCount)
{
	(void)args;
	if (classic_scrap_refresh != NULL)
		classic_scrap_refresh(CLASSIC_SCRAP_POLL);
	return get(env, "ScrapCount", 2, 1, result);
}

CFM_TOOLBOX_ROUTINE(cfm_lm_get_ScrapSize)
{
	(void)args;
	if (classic_scrap_refresh != NULL)
		classic_scrap_refresh(CLASSIC_SCRAP_INFO);
	return get(env, "ScrapSize", 4, 0, result);
}

/* A Carbon call for what the classic setter also does; NULL when Carbon has it */
static const char *carbon(const struct cfm_bridge_env *env, const char *name, uint32_t argument)
{
	struct classic_tb_env classic;
	uint32_t args[CFM_BRIDGE_ARGS] = { argument }, result;

	cfm_tb_classic_env(env, &classic);
	return classic.carbon(classic.ctx, name, args, &result) ? NULL : "LaunchCFMApp: Carbon has no routine for this accessor";
}

/* The Carbon specification names SetControlFontStyle as the replacement; SetDialogFont is what it replaced, and it sets the
   font of the dialogs */
CFM_TOOLBOX_ROUTINE(cfm_lm_set_DlgFont)
{
	const char *why = set(env, "DlgFont", 2, args[0]);

	(void)result;
	return why != NULL ? why : carbon(env, "SetDialogFont", args[0]);
}

/* ACount counts the stages of an alert: ResetAlertStage is the Carbon call for starting over (a count of zero or -1).
   GUESS: another count is only kept, since Carbon has no call that sets the stage. */
CFM_TOOLBOX_ROUTINE(cfm_lm_set_ACount)
{
	const char *why = set(env, "ACount", 2, args[0]);

	(void)result;
	if (why != NULL)
		return why;
	return (int16_t)args[0] <= 0 ? carbon(env, "ResetAlertStage", 0) : NULL;
}

/* GNEFilter (the filter procedure of GetNextEvent) has no global in the list of low-memory globals used here, and nothing
   calls a filter: the accessors keep what was set. */
static uint32_t gne_filter;

CFM_TOOLBOX_ROUTINE(cfm_lm_get_GNEFilter)
{
	(void)env; (void)args;
	*result = gne_filter;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_lm_set_GNEFilter)
{
	(void)env; (void)result;
	gne_filter = args[0];
	return NULL;
}

/* The queue headers: the accessors answer with the address of the header, which in this process is the address of the block */
#define LM_QUEUE(name) \
	CFM_TOOLBOX_ROUTINE(cfm_lm_get_##name) \
	{ \
		const char *why; \
		uint8_t *at = global(env, #name, 10, &why); \
		(void)args; \
		*result = (uint32_t)(uintptr_t)at; \
		return why; \
	}
LM_QUEUE(VBLQueue)
LM_QUEUE(DTQueue)
LM_QUEUE(FSQHdr)

/* DAStrings, the four handles to the strings of ParamText (Inside Macintosh volume I, Dialog Manager). The Dialog Manager keeps the strings
   (GUESS T31): GetParamText and ParamText are the way to them. */
enum { DA_STRINGS = 4, DA_TEXT = 256 };

static const char *toolbox(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	struct classic_tb_env classic;

	cfm_tb_classic_env(env, &classic);
	return classic.carbon(classic.ctx, name, args, result) ? NULL : "LaunchCFMApp: Carbon has no routine for DAStrings";
}

/* Room for the four strings, and the Dialog Manager's strings in it */
static const char *da_texts(const struct cfm_bridge_env *env, uint32_t texts[CFM_BRIDGE_ARGS])
{
	uint32_t at = env->tb != NULL && env->tb->scratch != NULL ? env->tb->scratch(env->tb->ctx, DA_STRINGS * DA_TEXT) : 0, ignored, i;

	if (at == 0 || env->guest == NULL || env->guest(env->ctx, at, DA_STRINGS * DA_TEXT) == NULL)
		return "LaunchCFMApp: no guest memory for DAStrings";
	memset(texts, 0, CFM_BRIDGE_ARGS * sizeof texts[0]);
	for (i = 0; i < DA_STRINGS; i++)
		texts[i] = at + i * DA_TEXT;
	return toolbox(env, "GetParamText", texts, &ignored);
}

/* The string in the handle, or NULL */
static uint8_t *handle_text(const struct cfm_bridge_env *env, uint32_t handle, uint32_t size)
{
	const uint8_t *master = handle != 0 ? env->guest(env->ctx, handle, 4) : NULL;

	return master != NULL && classic_get32(master) != 0 ? env->guest(env->ctx, classic_get32(master), size) : NULL;
}

/* LMGetDAStrings(whichString) */
CFM_TOOLBOX_ROUTINE(cfm_lm_get_DAStrings)
{
	uint32_t texts[CFM_BRIDGE_ARGS], a[CFM_BRIDGE_ARGS] = { 0 }, which = args[0] & 0xFFFFu, handle, size, ignored;
	const char *why;
	uint8_t *slots = global(env, "DAStrings", 4 * DA_STRINGS, &why), *to;
	const uint8_t *from;

	*result = 0;
	if (slots == NULL || which >= DA_STRINGS)
		return why;
	if ((why = da_texts(env, texts)) != NULL)
		return why;
	from = env->guest(env->ctx, texts[which], DA_TEXT);
	size = from[0] + 1u;
	handle = classic_get32(slots + 4 * which);
	if (handle == 0) {
		a[0] = size;
		if ((why = toolbox(env, "NewHandle", a, &handle)) != NULL)
			return why;
		classic_put32(slots + 4 * which, handle);
	} else {
		a[0] = handle;
		a[1] = size;
		if ((why = toolbox(env, "SetHandleSize", a, &ignored)) != NULL)
			return why;
	}
	if ((to = handle_text(env, handle, size)) != NULL)
		memcpy(to, from, size);
	*result = handle;
	return NULL;
}

/* LMSetDAStrings(stringsValue, whichString) */
CFM_TOOLBOX_ROUTINE(cfm_lm_set_DAStrings)
{
	uint32_t texts[CFM_BRIDGE_ARGS], which = args[1] & 0xFFFFu, ignored;
	const char *why;
	uint8_t *slots = global(env, "DAStrings", 4 * DA_STRINGS, &why), *text;

	(void)result;
	if (slots == NULL || which >= DA_STRINGS)
		return why;
	if ((why = da_texts(env, texts)) != NULL)
		return why;
	classic_put32(slots + 4 * which, args[0]);
	text = handle_text(env, args[0], 1);
	if (text == NULL || (text = handle_text(env, args[0], text[0] + 1u)) == NULL)
		texts[which] = 0;
	else
		memcpy(env->guest(env->ctx, texts[which], DA_TEXT), text, text[0] + 1u);
	return toolbox(env, "ParamText", texts, &ignored);
}
