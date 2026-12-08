/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_toolbox.h"

#include <stdio.h>
#include <string.h>

#include "cfm_bridge.h"

/* The message of a refused call: the classic routine's name, then why */
static const char *refusal(const char *routine, const char *what, const char *name)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s%s", routine, what, name);
	return message;
}

/* Runs Darling's Carbon routine called name with args (r3 to r10, the rest 0) and stores its r3 in *r3. NULL, or the
   reason the call could not be made: no way to reach Carbon, or no such routine. */
static const char *carbon(const struct cfm_bridge_env *env, const char *routine, const char *name,
	const uint32_t args[CFM_INVOKE_ARGS], uint32_t *r3)
{
	uint32_t code;

	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL)
		return refusal(routine, "this environment cannot call Darling's Carbon for ", name);
	if (!env->tb->carbon(env->tb->ctx, name, &code))
		return refusal(routine, "Darling's Carbon has no ", name);
	*r3 = env->call(env->ctx, code, args);
	return NULL;
}

/* A short is a whole word in a register (GUESS M2, M3, T1): only the low 16 bits are the value */
static uint32_t low16(uint32_t word)
{
	return word & 0xFFFFu;
}

static uint32_t get16(const uint8_t *p)
{
	return (uint32_t)p[0] << 8 | p[1];
}

static void put16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

/* ---- Menu Manager ---- */

/* EnableItem(theMenu, item), DisableItem(theMenu, item): EnableMenuItem and DisableMenuItem. Both take item 0 for
   the whole menu, as the classic calls do (Macintosh Toolbox Essentials, Menu Manager Reference), and every item
   number goes through as it is, above 31 too (GUESS T1, T2). */
static const char *set_item_enabled(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine,
	const char *carbon_name)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], low16(args[1]) };
	uint32_t ignored;

	return carbon(env, routine, carbon_name, a, &ignored);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_enable_item)
{
	(void)result;
	return set_item_enabled(env, args, "EnableItem", "EnableMenuItem");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_disable_item)
{
	(void)result;
	return set_item_enabled(env, args, "DisableItem", "DisableMenuItem");
}

/* CheckItem(theMenu, item, checked): CheckMenuItem. A Boolean is a byte. */
CFM_TOOLBOX_ROUTINE(cfm_tb_check_item)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], low16(args[1]), args[2] & 0xFFu };
	uint32_t ignored;

	(void)result;
	return carbon(env, "CheckItem", "CheckMenuItem", a, &ignored);
}

/* CountMItems(theMenu): CountMenuItems, the count as a short */
CFM_TOOLBOX_ROUTINE(cfm_tb_count_mitems)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] };
	uint32_t count;
	const char *m = carbon(env, "CountMItems", "CountMenuItems", a, &count);

	if (m == NULL)
		*result = low16(count);
	return m;
}

/* GetMCInfo(): the Menu Manager's copy of the menu color table, or NIL "if the copy fails" (Inside Macintosh:
   Macintosh Toolbox Essentials, Menu Manager). Darling's menus take their colors from the Appearance Manager and keep
   no table, which the Carbon Menu Manager reference also says of these calls (GetMCInfo, SetMCInfo and DisposeMCInfo no
   longer have an effect), so there is nothing to copy: NIL. SetMCInfo and DisposeMCInfo of such a handle or of
   NIL then have nothing to do (GUESS T7). */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_mcinfo)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* ---- Window Manager ---- */

/* InvalRect(badRect) and ValidRect(goodRect): InvalWindowRect and ValidWindowRect on the window of the current port,
   which is what the classic calls act on (Macintosh Toolbox Essentials, Window Manager: "the window whose graphics
   port is the current port"). The rectangle is in the port's local coordinates, as it is for Carbon, and stays in
   guest memory. The current port is Darling's GetPort (the QuickDraw source of the environment) and the window is
   GetWindowFromPort of it. A classic WindowPtr is a GrafPtr and SetPort(theWindow) is the usual way to make a window
   current, but a WindowRef here is not the window's port, so a current port that GetWindowPort says is a window is
   the window itself. A call with no window to act on (no port, or one that is not a window's) is refused: the book
   makes the current port being a window's port the caller's duty, and does nothing to say what the call does
   otherwise (GUESS T3). */
static const char *update_rect(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine,
	const char *carbon_name)
{
	uint32_t port, window, window_port, ignored;
	uint32_t a[CFM_INVOKE_ARGS] = { 0 };
	const char *m;

	if (env->qd == NULL || env->qd->the_port == NULL)
		return refusal(routine, "this environment has no current port", "");
	port = env->qd->the_port(env->qd->ctx);
	if (port == 0)
		return refusal(routine, "there is no current port", "");
	a[0] = port;
	if ((m = carbon(env, routine, "GetWindowFromPort", a, &window)) != NULL)
		return m;
	if (window == 0) {
		if ((m = carbon(env, routine, "GetWindowPort", a, &window_port)) != NULL)
			return m;
		if (window_port == 0)
			return refusal(routine, "the current port is not a window's port", "");
		window = port;
	}
	a[0] = window;
	a[1] = args[0];
	return carbon(env, routine, carbon_name, a, &ignored);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_inval_rect)
{
	(void)result;
	return update_rect(env, args, "InvalRect", "InvalWindowRect");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_valid_rect)
{
	(void)result;
	return update_rect(env, args, "ValidRect", "ValidWindowRect");
}

/* ---- File Manager, Standard File Package, Desk Manager ---- */

/* The FCBPBRec that PBGetFCBInfo takes, in the 2-byte packing of Darling's Files.h (and of the Universal Interfaces
   the guest was built with): the 24-byte header of every parameter block (qLink, qType, ioTrap, ioCmdAddr,
   ioCompletion, ioResult, ioNamePtr, ioVRefNum), then ioRefNum, filler, ioFCBIndx, filler1, ioFCBFlNm, ioFCBFlags,
   ioFCBStBlk, ioFCBEOF, ioFCBPLen, ioFCBCrPs, ioFCBVRefNum, ioFCBClpSiz, ioFCBParID. */
enum { FCB_SIZE = 62, FCB_AT_IOREFNUM = 24, FCB_AT_IOFCBVREFNUM = 52 };

/* GetVRefNum(refNum, *vRefNum): the volume that holds the open file, as Inside Macintosh: Files gives the way to
   get it besides this call: PBGetFCBInfo with ioFCBIndx 0, the file named by ioRefNum, and ioFCBVRefNum read back.
   The result is the OSErr of that call (rfNumErr for a reference number that is not open), and *vRefNum is written
   only when it is noErr. */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vrefnum)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, r3, fcb;
	uint8_t *block, *out;
	const char *m;
	int16_t err;

	if (env->tb == NULL || env->tb->scratch == NULL || env->guest == NULL)
		return refusal("GetVRefNum", "this environment cannot call Darling's Carbon for ", "PBGetFCBInfoSync");
	fcb = env->tb->scratch(env->tb->ctx, FCB_SIZE);
	if (fcb == 0 || (block = env->guest(env->ctx, fcb, FCB_SIZE)) == NULL)
		return refusal("GetVRefNum", "there is no guest memory for the parameter block of ", "PBGetFCBInfoSync");
	memset(block, 0, FCB_SIZE);
	put16(block + FCB_AT_IOREFNUM, low16(args[0]));
	a[0] = fcb;
	if ((m = carbon(env, "GetVRefNum", "PBGetFCBInfoSync", a, &r3)) != NULL)
		return m;
	err = (int16_t)low16(r3);
	if (err == 0) {
		if ((out = env->guest(env->ctx, args[1], 2)) == NULL)
			return refusal("GetVRefNum", "vRefNum does not point into guest memory", "");
		put16(out, get16(block + FCB_AT_IOFCBVREFNUM));
	}
	*result = (uint32_t)(int32_t)err;
	return NULL;
}

/* OpenDeskAcc(deskAccName): opens nothing, because Darling has no desk accessories and no Apple menu items that are
   desk accessories. Inside Macintosh: Devices says the result is a driver reference number only if the item opens
   as a desk accessory and is undefined in every other case, so it is 0, which no driver has (GUESS T5). */
CFM_TOOLBOX_ROUTINE(cfm_tb_open_desk_acc)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* StandardGetFile and StandardPutFile answer that the user cancelled: Darling has no Standard File dialog and the
   Navigation Services that replaced it has no PowerPC slice. Inside Macintosh: Files says the other fields of
   the reply are valid only if sfGood is TRUE, so the record is all zero (GUESS T6). The record of the book
   (Pascal TYPE StandardFileReply) with the 2-byte packing of a 68K record: sfGood 0, sfReplacing 1, sfType 2,
   sfFile 6 (an FSSpec: vRefNum, parID, a Str63, 70 bytes), sfScript 76, sfFlags 78, sfIsFolder 80, sfIsVolume 81,
   sfReserved1 82, sfReserved2 86, 88 bytes in all. */
enum { SF_REPLY_SIZE = 88 };

static const char *cancel_reply(const struct cfm_bridge_env *env, const char *routine, uint32_t reply)
{
	uint8_t *p;

	if (env->guest == NULL)
		return refusal(routine, "this environment cannot write guest memory", "");
	p = env->guest(env->ctx, reply, SF_REPLY_SIZE);

	if (p == NULL)
		return refusal(routine, "the reply record is not in guest memory", "");
	memset(p, 0, SF_REPLY_SIZE);
	return NULL;
}

/* StandardGetFile(fileFilter, numTypes, typeList, *reply) */
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_get_file)
{
	(void)result;
	return cancel_reply(env, "StandardGetFile", args[3]);
}

/* StandardPutFile(prompt, defaultName, *reply) */
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_put_file)
{
	(void)result;
	return cancel_reply(env, "StandardPutFile", args[2]);
}

/* ---- Memory Manager, low-memory globals, Font Manager, QuickDraw text ---- */

static const char *host_address(const char *routine, uint32_t (*get)(void *), void *ctx, const char *what,
	uint32_t *result)
{
	if (get == NULL || (*result = get(ctx)) == 0)
		return refusal(routine, "this environment has no ", what);
	return NULL;
}

/* ApplicationZone(): the pointer to the application's heap zone (Inside Macintosh: Memory, "Zone" and
   ApplicationZone). The host's record stands for it: Darling's Memory Manager has no zones (GUESS T8). */
CFM_TOOLBOX_ROUTINE(cfm_tb_application_zone)
{
	const struct cfm_toolbox_source *tb = env->tb;

	(void)args;
	return host_address("ApplicationZone", tb ? tb->application_zone : NULL, tb ? tb->ctx : NULL,
		"application heap zone", result);
}

/* LMGetApplLimit(): the limit the application heap may grow to. The heap has no zone to grow and MaxApplZone does
   nothing (GUESS I4), so there is no limit: NIL (GUESS T8). */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_appl_limit)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* LMGetCurApName(): a pointer to CurApName, the pascal string with the name of the running application (Inside
   Macintosh: Files names the global), which the host keeps (GUESS T9). */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_cur_ap_name)
{
	const struct cfm_toolbox_source *tb = env->tb;

	(void)args;
	return host_address("LMGetCurApName", tb ? tb->application_name : NULL, tb ? tb->ctx : NULL,
		"application name", result);
}

/* GetDefFontSize(): "the value of the global variable SysFontSize unless that value is 0, in which case 12"
   (Inside Macintosh: Text, Font Manager). Darling has no SysFontSize, which is 0 until a script sets it, so 12
   (GUESS T10). */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_def_font_size)
{
	(void)env; (void)args;
	*result = 12;
	return NULL;
}

/* MeasureText(count, textAddr, charLocs): charLocs gets count + 1 integers, the first 0 and each next the width
   of the text up to that byte, for a left-to-right script (Inside Macintosh: Text, "MeasureText"). The widths are
   TextWidth's of the first i bytes. For a two-byte character the book gives both bytes the same width; this gives
   the first byte its own prefix width, as TextWidth does for a half character (GUESS T11). */
CFM_TOOLBOX_ROUTINE(cfm_tb_measure_text)
{
	int16_t count = (int16_t)low16(args[0]);
	uint32_t a[CFM_INVOKE_ARGS] = { args[1], 0 }, width;
	uint8_t *locs;
	const char *m;
	uint32_t i;

	(void)result;
	if (count < 0)
		return refusal("MeasureText", "count is negative", "");
	if (env->guest == NULL)
		return refusal("MeasureText", "this environment cannot access guest memory", "");
	locs = env->guest(env->ctx, args[2], 2u * ((uint32_t)count + 1u));
	if (locs == NULL)
		return refusal("MeasureText", "charLocs does not point to count + 1 integers of guest memory", "");
	if (count > 0 && env->guest(env->ctx, args[1], (uint32_t)count) == NULL)
		return refusal("MeasureText", "textAddr does not point to count bytes of guest memory", "");
	put16(locs, 0);
	for (i = 1; i <= (uint32_t)count; i++) {
		a[2] = i;
		if ((m = carbon(env, "MeasureText", "TextWidth", a, &width)) != NULL)
			return m;
		put16(locs + 2 * i, low16(width));
	}
	return NULL;
}
