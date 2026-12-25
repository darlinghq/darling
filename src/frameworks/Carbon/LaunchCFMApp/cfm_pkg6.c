/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 6: Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events.
   Bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg6.h, listed in cfm_pkg6_rows.inc). Calls that Carbon has are
   in the frameworks that own them; these are the classic-only ones.

   Sources: Inside Macintosh: Macintosh Toolbox Essentials (Dialog, Menu, Window Managers), Interapplication Communication
   (high-level events), More Macintosh Toolbox (Component, Help and Translation Managers), Imaging With QuickDraw;
   the MPW CursorCtl.h comments (cursor control calls); the multiversal (MIT) definitions for signatures; Darling's
   MacErrors.h for result codes. Choices they leave open are rows of cfm_pkg6_GUESS.tsv (K6-n). CouldAlert and the other calls
   answered by cfm_tb_nothing_to_fill (rows of cfm_pkg6_rows.inc) have no effect (K6-9). */
#include "cfm_pkg6.h"

#include <pthread.h>
#include <string.h>

enum {
	PARAM_ERR = -50,
	RES_NOT_FOUND = -192,
	NO_OUTSTANDING_HLE = -608,
	NO_PORT_ERR = -903,
	HM_HELP_DISABLED = -850,
	NO_TRANSLATION_PATH_ERR = -3030,
};
#define BAD_COMPONENT_INSTANCE 0x80008001u

enum { WATCH_CURSOR_ID = 4 };

static uint32_t os_err(int32_t e)
{
	return (uint32_t)e;
}

static uint8_t *at(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

static void store16(const struct cfm_bridge_env *env, uint32_t address, uint32_t value)
{
	uint8_t *p = at(env, address, 2);

	if (p != NULL) {
		p[0] = (uint8_t)(value >> 8);
		p[1] = (uint8_t)value;
	}
}

static void store32(const struct cfm_bridge_env *env, uint32_t address, uint32_t value)
{
	uint8_t *p = at(env, address, 4);

	if (p != NULL) {
		p[0] = (uint8_t)(value >> 24);
		p[1] = (uint8_t)(value >> 16);
		p[2] = (uint8_t)(value >> 8);
		p[3] = (uint8_t)value;
	}
}

static uint32_t load32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Darling's Carbon routine called name, with args as r3 onward; *r3 its result. NULL, or why it cannot be called. */
static const char *carbon(const struct cfm_bridge_env *env, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *r3)
{
	uint32_t code;

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL || !env->tb->carbon(env->tb->ctx, name, &code))
		return "a cursor or window call cannot reach Darling's Carbon";
	*r3 = env->call(env->ctx, code, args);
	return NULL;
}

/* ---- Event Manager: high-level events other than Apple events are not delivered here (GUESS K6-1) ---- */

/* AcceptHighLevelEvent(sender, msgRefcon, msgBuff, msgLen): there is no outstanding high-level event */
CFM_TOOLBOX_ROUTINE(cfm_tb_accept_high_level_event)
{
	store32(env, args[3], 0);
	*result = os_err(NO_OUTSTANDING_HLE);
	return NULL;
}

/* GetSpecificHighLevelEvent(filter, data, err): no event is queued, so the filter is never asked: FALSE, noErr */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_specific_high_level_event)
{
	store16(env, args[2], 0);
	*result = 0;
	return NULL;
}

/* PostHighLevelEvent(event, receiverID, msgRefcon, msgBuff, msgLen, postingOptions): there is no port to deliver it to */
CFM_TOOLBOX_ROUTINE(cfm_tb_post_high_level_event)
{
	(void)env; (void)args;
	*result = os_err(NO_PORT_ERR);
	return NULL;
}

/* ---- Window Manager ---- */

/* DragTheRgn(theRgn, startPt, limitRect, slopRect, axis, actionProc): DragGrayRgn of Darling's HIToolbox (its outline is gray; the
   DragPattern global is not applied, GUESS K6-2), with the action procedure made callable */
CFM_TOOLBOX_ROUTINE(cfm_tb_drag_the_rgn)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	const char *m;

	memcpy(a, args, sizeof a);
	if ((m = cfm_tb_upp_to_thunk(env, "DragTheRgn", &a[5])) != NULL)
		return m;
	return carbon(env, "DragGrayRgn", a, result);
}

/* ---- Component Manager: the A5 world of a connection, which a PowerPC component does not use; the value is kept ---- */

enum { A5_SLOTS = 64 };
static struct { uint32_t instance, a5; } g_a5[A5_SLOTS];
static pthread_mutex_t g_a5_lock = PTHREAD_MUTEX_INITIALIZER;

/* SetComponentInstanceA5(instance, theA5) */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_component_instance_a5)
{
	unsigned i, empty = A5_SLOTS;

	(void)env; (void)result;
	pthread_mutex_lock(&g_a5_lock);
	for (i = 0; i < A5_SLOTS; i++) {
		if (g_a5[i].instance == args[0])
			break;
		if (g_a5[i].instance == 0 && empty == A5_SLOTS)
			empty = i;
	}
	if (i == A5_SLOTS)
		i = empty;
	if (i < A5_SLOTS && args[0] != 0) {
		g_a5[i].instance = args[0];
		g_a5[i].a5 = args[1];
	}
	pthread_mutex_unlock(&g_a5_lock);
	return NULL;
}

/* GetComponentInstanceA5(instance): 0 if it was never set (More Macintosh Toolbox, "Component Manager") */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_component_instance_a5)
{
	unsigned i;

	(void)env;
	*result = 0;
	pthread_mutex_lock(&g_a5_lock);
	for (i = 0; i < A5_SLOTS; i++)
		if (args[0] != 0 && g_a5[i].instance == args[0])
			*result = g_a5[i].a5;
	pthread_mutex_unlock(&g_a5_lock);
	return NULL;
}

/* ---- Translation Manager: there is no translation system (GUESS K6-3) ---- */

/* CanDocBeOpened(targetDocument, appVRefNum, appSignature, appFile, howToOpen, howToTranslate): domCannot and noTranslationPathErr */
CFM_TOOLBOX_ROUTINE(cfm_tb_can_doc_be_opened)
{
	store16(env, args[4], 0);
	*result = os_err(NO_TRANSLATION_PATH_ERR);
	return NULL;
}

/* GetFileTypesThatAppCanNativelyOpen(appVRefNum, appSignature, nativeTypes): an empty list (a zero type ends it) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_native_file_types)
{
	store32(env, args[2], 0);
	*result = os_err(NO_TRANSLATION_PATH_ERR);
	return NULL;
}

/* ExtendFileTypeList(original, numberOriginal, extended, numberExtended): with no translators the extended list is the original
   one; *numberExtended is the room on entry and the count written on return */
CFM_TOOLBOX_ROUTINE(cfm_tb_extend_file_type_list)
{
	const uint8_t *count_in = at(env, args[3], 2);
	int16_t room = count_in != NULL ? (int16_t)(count_in[0] << 8 | count_in[1]) : 0;
	int16_t n = (int16_t)args[1];
	const uint8_t *from;
	uint8_t *to;

	if (count_in == NULL || n < 0) {
		*result = os_err(PARAM_ERR);
		return NULL;
	}
	if (n > room)
		n = room < 0 ? 0 : room;
	if (n > 0) {
		from = at(env, args[0], (uint32_t)n * 4);
		to = at(env, args[2], (uint32_t)n * 4);
		if (from == NULL || to == NULL) {
			*result = os_err(PARAM_ERR);
			return NULL;
		}
		memmove(to, from, (size_t)n * 4);
	}
	store16(env, args[3], (uint32_t)n);
	*result = 0;
	return NULL;
}

/* TranslateFile(source, destination, howToTranslate) */
CFM_TOOLBOX_ROUTINE(cfm_tb_translate_file)
{
	(void)env; (void)args;
	*result = os_err(NO_TRANSLATION_PATH_ERR);
	return NULL;
}

/* UpdateTranslationProgress(refNum, percentDone, canceled): no translation is running, so refNum names none */
CFM_TOOLBOX_ROUTINE(cfm_tb_update_translation_progress)
{
	uint8_t *canceled = at(env, args[2], 1);

	if (canceled != NULL)
		*canceled = 0;
	*result = os_err(PARAM_ERR);
	return NULL;
}

/* SetTranslationAdvertisement(refNum, advertisement) */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_translation_advertisement)
{
	(void)env; (void)args;
	*result = os_err(PARAM_ERR);
	return NULL;
}

/* ---- QuickDraw, printing and cursors ---- */

/* ScreenRes(horizontal, vertical): a Macintosh screen's 72 pixels per inch (Imaging With QuickDraw) */
CFM_TOOLBOX_ROUTINE(cfm_tb_screen_res)
{
	(void)result;
	store16(env, args[0], 72);
	store16(env, args[1], 72);
	return NULL;
}

/* PrDlgMain(hPrint, initProc): the dialog is not run here, and FALSE says that the user did not confirm it (GUESS K6-4) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_dlg_main)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* Shows the watch cursor. The frames of an 'acur' animation are not made (GUESS K6-5). */
static const char *watch_cursor(const struct cfm_bridge_env *env)
{
	uint32_t a[CFM_BRIDGE_ARGS] = { WATCH_CURSOR_ID }, handle, ignored;
	const uint8_t *master;
	const char *m = carbon(env, "GetCursor", a, &handle);

	if (m != NULL)
		return m;
	master = at(env, handle, 4);
	if (master == NULL || load32(master) == 0)
		return NULL;
	a[0] = load32(master);
	return carbon(env, "SetCursor", a, &ignored);
}

/* InitCursorCtl(cursors): no animation frames are loaded */
CFM_TOOLBOX_ROUTINE(cfm_tb_init_cursor_ctl)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* RotateCursor(counter): the cursor advances when the counter is a multiple of 32 (CursorCtl.h) */
CFM_TOOLBOX_ROUTINE(cfm_tb_rotate_cursor)
{
	(void)result;
	return (args[0] & 31u) == 0 ? watch_cursor(env) : NULL;
}

/* SpinCursor(increment): an internal counter is advanced by the increment (0 resets it); a frame every 32 */
CFM_TOOLBOX_ROUTINE(cfm_tb_spin_cursor)
{
	static int32_t counter;
	int32_t increment = (int16_t)args[0], before;

	(void)result;
	if (increment == 0) {
		counter = 0;
		return NULL;
	}
	before = counter;
	counter = (int32_t)((uint32_t)counter + (uint32_t)increment);
	return (before >> 5) != (counter >> 5) ? watch_cursor(env) : NULL;
}

/* Hide_Cursor() */
CFM_TOOLBOX_ROUTINE(cfm_tb_hide_cursor_mpw)
{
	uint32_t a[CFM_BRIDGE_ARGS] = { 0 }, ignored;

	(void)args; (void)result;
	return carbon(env, "HideCursor", a, &ignored);
}

/* Show_Cursor(kind): HIDDEN_CURSOR (0) only shows; 1 to 4 (I-beam, cross, plus, watch) set that system cursor, 5 the arrow; then
   the cursor is shown (CursorCtl.h) */
CFM_TOOLBOX_ROUTINE(cfm_tb_show_cursor_mpw)
{
	uint32_t kind = args[0] & 0xFFu, a[CFM_BRIDGE_ARGS] = { 0 }, handle, ignored;
	const uint8_t *master;
	const char *m;

	(void)result;
	if (kind == 5 && env->init_cursor != NULL) {
		env->init_cursor(env->ctx);
	} else if (kind >= 1 && kind <= 4) {
		a[0] = kind;
		if ((m = carbon(env, "GetCursor", a, &handle)) != NULL)
			return m;
		master = at(env, handle, 4);
		if (master != NULL && load32(master) != 0) {
			a[0] = load32(master);
			if ((m = carbon(env, "SetCursor", a, &ignored)) != NULL)
				return m;
		}
	}
	a[0] = 0;
	return carbon(env, "ShowCursor", a, &ignored);
}

/* ---- Sound output components: no component instance exists here, so any is a bad one ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_audio_bad_instance)
{
	(void)env; (void)args;
	*result = BAD_COMPONENT_INSTANCE;
	return NULL;
}

/* ---- Help Manager: balloons are never shown from the Help Manager's resources (GUESS K6-6) ---- */

/* HMShowMenuBalloon(...): balloon help is off */
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_show_menu_balloon)
{
	(void)env; (void)args;
	*result = os_err(HM_HELP_DISABLED);
	return NULL;
}

/* HMBalloonPict(message, picture): no picture of a balloon is made */
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_balloon_pict)
{
	store32(env, args[1], 0);
	*result = os_err(HM_HELP_DISABLED);
	return NULL;
}

/* HMExtractHelpMsg and HMGetIndHelpMsg: no help message is read from the resources */
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_no_help_message)
{
	(void)env; (void)args;
	*result = os_err(RES_NOT_FOUND);
	return NULL;
}

/* HMScanTemplateItems(id, resFile, type): the templates are not used, so scanning them changes nothing */
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_scan_template_items)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}
