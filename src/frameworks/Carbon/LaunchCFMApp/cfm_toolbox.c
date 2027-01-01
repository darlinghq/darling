/* SPDX-License-Identifier: GPL-3.0-only */
#define _POSIX_C_SOURCE 200809L
#include "cfm_toolbox.h"
#include "classic_scrap.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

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

const char *const cfm_toolbox_carbon_names[] = {
	"FreeMem", "MaxBlock", "MaxMem", "PurgeSpace", "CompactMem",
	"EnableMenuItem", "DisableMenuItem", "CheckMenuItem", "CountMenuItems",
	"GetWindowFromPort", "GetWindowPort", "InvalWindowRect", "ValidWindowRect", "CopyWindowTitleAsCFString",
	"CFStringGetPascalString", "CFRelease", "DrawDialog", "SetControlFontStyle", "PBGetFCBInfoSync", "TextWidth",
	"GetCurrentScrap", "GetScrapFlavorSize", "GetScrapFlavorData", "PutScrapFlavor", "ClearCurrentScrap",
	"SetHandleSize", "MemError", "TickCount",
	"InitOpenTransportInContext", "CloseOpenTransportInContext", "OTAllocMemInContext", "OTOpenEndpointInContext", "OTCloseProvider",
	"SndSoundManagerVersion", "SPBVersion", "TextOrder", "CloseDialog",
	"GetMCInfo", "SetMCInfo", "DisposeMCInfo",
	/* the classic-only calls of cfm_classic_calls.c (the classic layer, Classic/classic_toolbox.c, runs them) */
	"HGetVol", "HSetVol", "FSMakeFSSpec", "FSpOpenDF", "FSpDelete", "FSpCreate", "GetMBarHeight", "GetMainDevice", "FSpGetFInfo", "FSpSetFInfo", "FSpRename", "FSpSetFLock", "FSpRstFLock", "NewPtrClear", "NewHandleClear", "LMSetMemErr", "Gestalt",
	"FrontWindow", "GetWindowList", "GetNextWindow", "IsWindowVisible", "GetPortBounds", "RectRgn", "SetPortVisibleRegion", "NewRgn", "DisposeRgn",
	"GetWindowPortBounds", "GetWindowBounds", "CopyRgn", "OffsetRgn", "InvalWindowRgn", "GetQDGlobalsScreenBits", "NewGWorld",
	"_HIWindowCalcVis", "_HIWindowCalcVisBehind", "_HIWindowPaintOne", "_HIWindowPaintBehind",
	"GetNextEvent", "EventAvail", "DeviceLoop", "_HIClassicOSEvent", "_HIPostClassicApplicationEvent", "HideMenuBar", "ShowMenuBar", "PBHOpenSync",
	/* the low-memory setters that are more than a store (cfm_lm.c) */
	"SetDialogFont", "ResetAlertStage",
	/* the default directory (cfm_native.c) and the calls of cfm_classic_files.h */
	"FSPathMakeRef", "FSGetCatalogInfo", "HOpen", "HOpenDF", "HOpenRF", "HCreate", "HDelete", "HRename",
	"HGetFInfo", "HSetFInfo", "HSetFLock", "HRstFLock", "HOpenResFile", "HCreateResFile", "DirCreate", "CatMove",
	"FSpOpenRF", "FSpDirCreate", "FSpOpenResFile", "FSpCreateResFile",
	/* the InterfaceLib packages' */
#include "cfm_pkg1_carbon.inc"
#include "cfm_pkg2_carbon.inc"
#include "cfm_pkg3_carbon.inc"
#include "cfm_pkg4_carbon.inc"
#include "cfm_pkg5_carbon.inc"
#include "cfm_pkg6_carbon.inc"
#include "cfm_pkg7_carbon.inc"
};
_Static_assert(sizeof cfm_toolbox_carbon_names / sizeof cfm_toolbox_carbon_names[0] == CFM_TOOLBOX_CARBON_COUNT,
	"CFM_TOOLBOX_CARBON_COUNT is the number of names");

/* The Toolbox's paramErr, for a call that is given nothing to work with */
enum { PARAM_ERR = -50 };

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

static uint32_t get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put32(uint8_t *p, uint32_t v)
{
	put16(p, v >> 16);
	put16(p + 2, v & 0xFFFFu);
}

/* length bytes of guest scratch memory for the parameters of Carbon calls (struct cfm_toolbox_source, scratch): its guest
   address and its host address, or the reason there is none. Its contents are the Carbon routine's to write before they are read. */
static const char *scratch_block(const struct cfm_bridge_env *env, const char *routine, uint32_t length,
	uint32_t *address, uint8_t **block)
{
	if (env->tb == NULL || env->tb->scratch == NULL || env->guest == NULL)
		return refusal(routine, "this environment has no guest memory for ", "the parameters of Darling's Carbon");
	*address = env->tb->scratch(env->tb->ctx, length);
	if (*address == 0 || (*block = env->guest(env->ctx, *address, length)) == NULL)
		return refusal(routine, "there is no guest memory for ", "the parameters of Darling's Carbon");
	return NULL;
}

/* ---- QuickDraw ---- */

/* NewGWorld(&world, depth, &bounds, ctab, gdh, flags): as Carbon's, but empty or inverted bounds make a world of one pixel at
   their top left, for classic programs that pass them and do not expect the paramErr of Mac OS X (GUESS GW1) */
CFM_TOOLBOX_ROUTINE(cfm_tb_new_gworld)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], args[1], args[2], args[3], args[4], args[5] };
	const uint8_t *bounds;
	uint8_t *pixel;
	int top, left;
	const char *m;

	/* bounds that guest() cannot give (low memory) are Carbon's to read: a refusal here would end the program */
	bounds = args[2] != 0 && env->guest != NULL ? env->guest(env->ctx, args[2], 8) : NULL;
	if (bounds != NULL) {
		top = (int16_t)get16(bounds);
		left = (int16_t)get16(bounds + 2);
		if ((int16_t)get16(bounds + 4) <= top || (int16_t)get16(bounds + 6) <= left) {
			if ((m = scratch_block(env, "NewGWorld", 8, &a[2], &pixel)) != NULL)
				return m;
			/* one short of the largest coordinate, so that bottom and right still fit */
			if (top == INT16_MAX)
				top--;
			if (left == INT16_MAX)
				left--;
			put16(pixel, (uint32_t)top);
			put16(pixel + 2, (uint32_t)left);
			put16(pixel + 4, (uint32_t)(top + 1));
			put16(pixel + 6, (uint32_t)(left + 1));
		}
	}
	return carbon(env, "NewGWorld", "NewGWorld", a, result);
}

/* ---- Sound Manager: results that are structures ---- */

/* A NumVersion is four bytes, a structure: a PowerPC caller passes the address of the place for the result in r3 and reads the four bytes there
   (Mac OS Runtime Architectures, "Function Results": a structure result is placed in memory at the address the caller passes in r3, which is
   what the Mac OS X ABI Function Call Guide says too), and the routine returns that address. Darling's Carbon is Mach-O code with the same
   convention, so it is given a block of guest memory of its own, and the four bytes it left are copied to the caller's place (the major revision
   (BCD), minor and bug fix revisions (a nibble each), stage, and non-release revision, from the first byte on). The caller's pointer may not be
   guest memory (a program that takes the result as a long in r3 passes none): then the bytes are only returned in r3, as before. */
static const char *version_result(const struct cfm_bridge_env *env, const char *routine, const uint32_t *args, uint32_t *result)
{
	uint32_t block_address, ignored;
	uint8_t *block, *place;
	uint32_t a[CFM_INVOKE_ARGS];
	const char *m = scratch_block(env, routine, 4, &block_address, &block);

	if (m != NULL)
		return m;
	memset(a, 0, sizeof a);
	a[0] = block_address;
	m = carbon(env, routine, routine, a, &ignored);
	if (m != NULL)
		return m;
	place = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 4) : NULL;
	if (place != NULL) {
		memcpy(place, block, 4);
		*result = args[0];
	} else {
		*result = get32(block);
	}
	return NULL;
}

/* SndSoundManagerVersion(): the version of the Sound Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_snd_sound_manager_version)
{
	return version_result(env, "SndSoundManagerVersion", args, result);
}

/* SPBVersion(): the version of the Sound Input Manager */
CFM_TOOLBOX_ROUTINE(cfm_tb_spb_version)
{
	return version_result(env, "SPBVersion", args, result);
}

/* ---- International Utilities: the string comparisons, which the interfaces of the classic Toolbox carry as library code ---- */

/* The order of two Pascal strings (-1, 0 or 1) by Darling's CarbonCore TextOrder, which orders Mac Roman text by the script system's rules, with
   script 0 and language 0 whatever itl2 handle the caller names (GUESS IU7 and IU8). A string that is not in guest memory refuses the call, as in the other routines here. */
static const char *pascal_order(const struct cfm_bridge_env *env, const char *routine, const uint32_t *args, int16_t *order)
{
	const uint8_t *a = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 1) : NULL;
	const uint8_t *b = args[1] != 0 && env->guest != NULL ? env->guest(env->ctx, args[1], 1) : NULL;
	uint32_t call[CFM_INVOKE_ARGS] = { args[0] + 1, args[1] + 1 }, r3;
	const char *m;

	if (a == NULL || b == NULL)
		return refusal(routine, "a string is not in guest memory", "");
	call[2] = a[0];
	call[3] = b[0];
	if ((m = carbon(env, routine, "TextOrder", call, &r3)) != NULL)
		return m;
	*order = (int16_t)r3;
	return NULL;
}

/* IUCompString(aStr, bStr) and IUCompPString(aStr, bStr, itl2Handle): -1, 0 or 1 as aStr sorts before, with, or after bStr */
CFM_TOOLBOX_ROUTINE(cfm_tb_iu_comp_string)
{
	int16_t order = 0;
	const char *m = pascal_order(env, "IUCompString", args, &order);

	if (m == NULL)
		*result = (uint32_t)(int32_t)order;
	return m;
}

/* IUEqualString(aStr, bStr) and IUEqualPString(aStr, bStr, itl2Handle): 0 if the strings are equal in that order and 1 if they are not (GUESS IU8) */
CFM_TOOLBOX_ROUTINE(cfm_tb_iu_equal_string)
{
	int16_t order = 0;
	const char *m = pascal_order(env, "IUEqualString", args, &order);

	if (m == NULL)
		*result = order != 0;
	return m;
}

/* ---- Dialog Manager ---- */

/* CloseDialog(theDialog): removes a dialog and its data structures but leaves the program's storage and item list to the program (Macintosh
   Toolbox Essentials, "Dialog Manager"). Darling's CloseDialog (HIToolbox, Dialogs.c) does that: DisposeDialog would free the item list. */
CFM_TOOLBOX_ROUTINE(cfm_tb_close_dialog)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] };
	uint32_t ignored;

	(void)result;
	return carbon(env, "CloseDialog", "CloseDialog", a, &ignored);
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

/* GetMCInfo(), SetMCInfo(menuCTbl) and DisposeMCInfo(menuCTbl): the menu color information table of Darling's Menu
   Manager (Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager). The handles are Darling's, and the records in
   them are in the byte order of the program. */
static const char *menu_color_call(const struct cfm_bridge_env *env, const uint32_t *args, const char *name, uint32_t *r3)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] };

	return carbon(env, name, name, a, r3);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_mcinfo)
{
	return menu_color_call(env, args, "GetMCInfo", result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_mcinfo)
{
	uint32_t ignored;

	(void)result;
	return menu_color_call(env, args, "SetMCInfo", &ignored);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dispose_mcinfo)
{
	uint32_t ignored;

	(void)result;
	return menu_color_call(env, args, "DisposeMCInfo", &ignored);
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

/* GetWTitle(theWindow, title): the window's title as a Str255. The Carbon routine copies it as a CFString, which is
   converted to MacRoman into the application's own 256 bytes and released. A title that does not convert (too long for a
   Str255 or with a character MacRoman lacks) and a window that has none is the empty string, which is what a window
   with no title has (GUESS T18). */
enum { STR255_SIZE = 256, MAC_ROMAN = 0 };

CFM_TOOLBOX_ROUTINE(cfm_tb_get_wtitle)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, block_at, status, string, converted;
	uint8_t *block, *title;
	const char *m;

	(void)result;
	if (env->guest == NULL)
		return refusal("GetWTitle", "this environment cannot access guest memory", "");
	if ((title = env->guest(env->ctx, args[1], STR255_SIZE)) == NULL)
		return refusal("GetWTitle", "title does not point to 256 bytes of guest memory", "");
	if ((m = scratch_block(env, "GetWTitle", 4, &block_at, &block)) != NULL)
		return m;
	a[0] = args[0]; a[1] = block_at;
	if ((m = carbon(env, "GetWTitle", "CopyWindowTitleAsCFString", a, &status)) != NULL)
		return m;
	string = get32(block);
	title[0] = 0;
	if (status != 0 || string == 0)
		return NULL;
	a[0] = string; a[1] = args[1]; a[2] = STR255_SIZE; a[3] = MAC_ROMAN;
	if ((m = carbon(env, "GetWTitle", "CFStringGetPascalString", a, &converted)) != NULL)
		return m;
	if ((converted & 0xFFu) == 0)
		title[0] = 0;
	a[0] = string; a[1] = 0; a[2] = 0; a[3] = 0;
	return carbon(env, "GetWTitle", "CFRelease", a, &converted);
}

/* UpdateDialog(theDialog, updateRgn): DrawDialog, which draws all the items of the dialog, the ones in the region
   too (GUESS T19) */
CFM_TOOLBOX_ROUTINE(cfm_tb_update_dialog)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] }, ignored;

	(void)result;
	return carbon(env, "UpdateDialog", "DrawDialog", a, &ignored);
}

/* SetControlFontStyle(control, style): Darling's own, which takes the guest's ControlFontStyleRec as it is (GUESS
   T20). The OSErr is the short of the status. */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_control_font_style)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], args[1] };
	uint32_t status;
	const char *m = carbon(env, "SetControlFontStyle", "SetControlFontStyle", a, &status);

	if (m == NULL)
		*result = (uint32_t)(int32_t)(int16_t)low16(status);
	return m;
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

/* PBDTAddAPPLSync, PBDTAddIconSync, PBDTFlushSync and PBDTCloseDown(paramBlock): the Desktop Manager's calls that change
   a desktop database. Darling's volumes have none: its PBDTGetPath and PBDTOpenInform answer extFSErr, so no database is
   ever open, and its Get and Set calls on a database that is not open answer rfNumErr (CarbonCore's FileManagerHFS.cpp). These
   answer the same, in ioResult (offset 16 of the parameter block header) and as the result, so an application that did not
   check PBDTGetPath is told that the database it names is not open; a NIL block is paramErr and nothing is written
   (GUESS T21). */
enum { IORESULT_AT = 16, IORESULT_END = 18, RF_NUM_ERR = -51 };

static const char *no_desktop_database(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine,
	uint32_t *result)
{
	int16_t err = RF_NUM_ERR;
	uint8_t *block;

	if (args[0] == 0)
		err = PARAM_ERR;
	else if (env->guest == NULL)
		return refusal(routine, "this environment cannot access guest memory", "");
	else if ((block = env->guest(env->ctx, args[0], IORESULT_END)) == NULL)
		return refusal(routine, "the parameter block is not in guest memory", "");
	else
		put16(block + IORESULT_AT, (uint16_t)err);
	*result = (uint32_t)(int32_t)err;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dt_add_appl)
{
	return no_desktop_database(env, args, "PBDTAddAPPLSync", result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dt_add_icon)
{
	return no_desktop_database(env, args, "PBDTAddIconSync", result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dt_flush)
{
	return no_desktop_database(env, args, "PBDTFlushSync", result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_dt_close_down)
{
	return no_desktop_database(env, args, "PBDTCloseDown", result);
}

/* The PowerPC bridge cannot yet attach a 68K driver to its Mixed Mode engine. The native 68K classic path implements
   OpenDeskAcc and the other Desk Manager calls; this bridge therefore keeps its earlier zero result (GUESS T5). */
CFM_TOOLBOX_ROUTINE(cfm_tb_open_desk_acc)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* StandardGetFile and StandardPutFile are bridge routines of the classic layer's Standard File Package (cfm_classic_calls.c) */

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

/* LMGetFinderName(): a pointer to FinderName, the pascal string with the name of the Finder (Inside Macintosh: Files / Processes name the
   global, a Str15 that holds "Finder" until a program changes it), which the host keeps. */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_finder_name)
{
	const struct cfm_toolbox_source *tb = env->tb;

	(void)args;
	return host_address("LMGetFinderName", tb ? tb->finder_name : NULL, tb ? tb->ctx : NULL, "name of the Finder", result);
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

/* ---- Scrap Manager ---- */

/* Host bridge tests and builds without the 68K trap tables omit these helpers. */
extern int32_t classic_scrap_ZeroScrap(void) __attribute__((weak));
extern void classic_scrap_note_put(int32_t length) __attribute__((weak));
extern void *classic_scrap_InfoScrap(void) __attribute__((weak));
extern void classic_scrap_refresh(int point) __attribute__((weak));

/* The scratch block of the scrap routines: the ScrapRef of the current scrap at 0 and a Size at 4 */
enum { SCRAP_AT_REF = 0, SCRAP_AT_SIZE = 4, SCRAP_BLOCK = 8 };

/* GetCurrentScrap into the block. NULL with *status the OSStatus that Carbon answered, and the ScrapRef in the block
   if that is 0. */
static const char *current_scrap(const struct cfm_bridge_env *env, const char *routine, uint32_t block_at,
	uint32_t *status)
{
	uint32_t a[CFM_INVOKE_ARGS] = { block_at + SCRAP_AT_REF };

	return carbon(env, routine, "GetCurrentScrap", a, status);
}

/* GetScrap(hDest, theType, *offset): the data of flavor theType of the scrap, and its length or a negative error
   (Inside Macintosh: More Macintosh Toolbox, Scrap Manager). hDest is resized to the length and filled, or, if it is NIL,
   only the length is answered. noTypeErr and the other Scrap Manager errors, and the Memory Manager's error for the handle,
   are the result as Carbon gives them. The scrap has no layout of a scrap file, so *offset is 0 on success, and a NIL
   offset is not written (GUESS T13). The handle is resized to exactly the length (GUESS T14). */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_scrap)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, block_at, status, ref, size, master, err;
	uint8_t *block, *offset = NULL, *handle = NULL;
	const char *m;

	if ((args[2] != 0 || args[0] != 0) && env->guest == NULL)
		return refusal("GetScrap", "this environment cannot access guest memory", "");
	if (args[2] != 0 && (offset = env->guest(env->ctx, args[2], 4)) == NULL)
		return refusal("GetScrap", "offset does not point into guest memory", "");
	if (args[0] != 0 && (handle = env->guest(env->ctx, args[0], 4)) == NULL)
		return refusal("GetScrap", "hDest is not a handle in guest memory", "");
	if ((m = scratch_block(env, "GetScrap", SCRAP_BLOCK, &block_at, &block)) != NULL)
		return m;
	if ((m = current_scrap(env, "GetScrap", block_at, &status)) != NULL)
		return m;
	if (status != 0) {
		*result = status;
		return NULL;
	}
	ref = get32(block + SCRAP_AT_REF);
	a[0] = ref; a[1] = args[1]; a[2] = block_at + SCRAP_AT_SIZE;
	if ((m = carbon(env, "GetScrap", "GetScrapFlavorSize", a, &status)) != NULL)
		return m;
	if (status != 0) {
		*result = status;
		return NULL;
	}
	size = get32(block + SCRAP_AT_SIZE);
	if (args[0] != 0) {
		a[0] = args[0]; a[1] = size; a[2] = 0;
		if ((m = carbon(env, "GetScrap", "SetHandleSize", a, &status)) != NULL)
			return m;
		a[0] = 0; a[1] = 0;
		if ((m = carbon(env, "GetScrap", "MemError", a, &err)) != NULL)
			return m;
		if (low16(err) != 0) {
			*result = (uint32_t)(int32_t)(int16_t)low16(err);
			return NULL;
		}
		if (size != 0) {
			master = get32(handle);
			a[0] = ref; a[1] = args[1]; a[2] = block_at + SCRAP_AT_SIZE; a[3] = master;
			if ((m = carbon(env, "GetScrap", "GetScrapFlavorData", a, &status)) != NULL)
				return m;
			if (status != 0 || get32(block + SCRAP_AT_SIZE) != size) {
				*result = status != 0 ? status : (uint32_t)(int32_t)-102;  /* noTypeErr */
				return NULL;
			}
		}
	}
	if (offset != NULL)
		put32(offset, 0);
	*result = size;
	return NULL;
}

/* PutScrap(length, theType, *source): adds the data to the scrap as flavor theType, PutScrapFlavor of the current scrap,
   and answers its status. The scrap has to have been cleared first, as for the classic call (ZeroScrap), and Carbon
   answers needClearScrapErr if it was not. A negative length is paramErr, with no Carbon call: -1 would be Carbon's
   kScrapFlavorSizeUnknown, a promise that Darling cannot keep (GUESS T15). */
CFM_TOOLBOX_ROUTINE(cfm_tb_put_scrap)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, block_at, status;
	uint8_t *block;
	const char *m;

	if ((int32_t)args[0] < 0) {
		*result = (uint32_t)(int32_t)PARAM_ERR;
		return NULL;
	}
	if ((m = scratch_block(env, "PutScrap", SCRAP_BLOCK, &block_at, &block)) != NULL)
		return m;
	if ((m = current_scrap(env, "PutScrap", block_at, &status)) != NULL)
		return m;
	if (status != 0) {
		*result = status;
		return NULL;
	}
	a[0] = get32(block + SCRAP_AT_REF); a[1] = args[1]; a[2] = 0; a[3] = args[0]; a[4] = args[2];
	m = carbon(env, "PutScrap", "PutScrapFlavor", a, result);
	if (m == NULL && *result == 0 && classic_scrap_note_put != NULL && env->host != NULL)
		classic_scrap_note_put((int32_t)args[0]);
	return m;
}

/* ZeroScrap(): ClearCurrentScrap, which empties the scrap and makes the program its owner */
CFM_TOOLBOX_ROUTINE(cfm_tb_zero_scrap)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 };

	(void)args;
	if (classic_scrap_ZeroScrap != NULL && env->host != NULL) {
		*result = (uint32_t)classic_scrap_ZeroScrap();
		return NULL;
	}
	return carbon(env, "ZeroScrap", "ClearCurrentScrap", a, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_info_scrap)
{
	(void)env; (void)args;
	*result = classic_scrap_InfoScrap != NULL ? (uint32_t)(uintptr_t)classic_scrap_InfoScrap() : 0;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_system_task)
{
	(void)env; (void)args; (void)result;
	if (classic_scrap_refresh != NULL)
		classic_scrap_refresh(CLASSIC_SCRAP_POLL);
	return NULL;
}

/* ---- Desk Manager, Operating System Utilities ---- */

/* The PowerPC bridge has not yet attached these calls to the 68K Device Manager. The native 68K classic path implements
   them; here SystemEdit remains FALSE and the void calls remain no-ops (GUESS T16). */
CFM_TOOLBOX_ROUTINE(cfm_tb_system_edit)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

enum { TICKS_PER_SECOND = 60, NANOSECONDS = 1000000000 };

/* PostEvent(eventCode, eventMsg) of a classic program: Carbon's PostEvent refuses the application's own kinds, app1Evt to
   app3Evt (12 to 14), so those go to HIToolbox's function for classic programs. */
static const char *post_event(const struct cfm_bridge_env *env, const uint32_t args[CFM_INVOKE_ARGS], uint32_t *result,
	const char *routine)
{
	uint32_t kind = args[0] & 0xFFFFu;

	return carbon(env, routine, kind >= 12 && kind <= 14 ? "_HIPostClassicApplicationEvent" : "PostEvent", args, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_post_event)
{
	return post_event(env, args, result, "PostEvent");
}

/* PPostEvent(eventCode, eventMsg, qEl): PostEvent that also gives the queue element it made (Inside Macintosh: Macintosh Toolbox Essentials,
   "Event Manager"). Darling's queue has no element a program can reach, so qEl gets an element of its own: a change made to it has no effect. */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppost_event)
{
	static uint8_t element[22] __attribute__((aligned(4)));
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], args[1] };
	uint8_t *q_el = NULL;
	const char *m;

	if (args[2] != 0 && env->guest != NULL && (q_el = env->guest(env->ctx, args[2], 4)) == NULL)
		return refusal("PPostEvent", "qEl does not point into guest memory", "");
	if ((m = post_event(env, a, result, "PPostEvent")) != NULL)
		return m;
	if (q_el != NULL)
		put32(q_el, (uint32_t)(uintptr_t)element);
	return NULL;
}

/* Delay(numTicks, *finalTicks): waits numTicks ticks, a tick being 1/60 second, and stores TickCount in *finalTicks
   (Inside Macintosh: Operating System Utilities). A NIL finalTicks is not written (GUESS T17). */
CFM_TOOLBOX_ROUTINE(cfm_tb_delay)
{
	uint64_t ns = (uint64_t)args[0] * NANOSECONDS / TICKS_PER_SECOND;
	struct timespec left = { (time_t)(ns / NANOSECONDS), (long)(ns % NANOSECONDS) };
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, ticks;
	uint8_t *final = NULL;
	const char *m;

	(void)result;
	if (args[1] != 0 && env->guest == NULL)
		return refusal("Delay", "this environment cannot access guest memory", "");
	if (args[1] != 0 && (final = env->guest(env->ctx, args[1], 4)) == NULL)
		return refusal("Delay", "finalTicks does not point into guest memory", "");
	while (nanosleep(&left, &left) != 0 && errno == EINTR)
		;
	if (final == NULL)
		return NULL;
	if ((m = carbon(env, "Delay", "TickCount", a, &ticks)) != NULL)
		return m;
	put32(final, ticks);
	return NULL;
}

/* ---- Open Transport ---- */

/* The names that the Open Transport client libraries of a classic application export for the calls of OpenTransport.h:
   InitOpenTransportPriv, CloseOpenTransportPriv, OTOpenEndpointPriv, OTCloseProviderPriv, OTAllocMemPriv and
   OTExitPatchPriv. Darling's OSServices has the Carbon forms of those calls, the ones with a client context, on BSD sockets
   (OTEndpoint.c); each of these runs the Carbon form of the call it stands behind with the NIL context, which is the
   application's, as Darling's own OpenTransport.h does for InitOpenTransport, CloseOpenTransport and OTOpenEndpoint. The names
   and what they stand behind are the only things known of them: the arguments are those of the public call, and a further
   argument that the classic library may take is not read (GUESS T22). */
enum { INIT_OT_FOR_APPLICATION = 1 };

/* InitOpenTransportPriv(): InitOpenTransportInContext(kInitOTForApplicationMask, NULL), its OSStatus */
CFM_TOOLBOX_ROUTINE(cfm_tb_init_open_transport)
{
	uint32_t a[CFM_INVOKE_ARGS] = { INIT_OT_FOR_APPLICATION };

	(void)args;
	return carbon(env, "InitOpenTransportPriv", "InitOpenTransportInContext", a, result);
}

/* CloseOpenTransportPriv(): CloseOpenTransportInContext(NULL) */
CFM_TOOLBOX_ROUTINE(cfm_tb_close_open_transport)
{
	uint32_t a[CFM_INVOKE_ARGS] = { 0 }, ignored;

	(void)args; (void)result;
	return carbon(env, "CloseOpenTransportPriv", "CloseOpenTransportInContext", a, &ignored);
}

/* OTOpenEndpointPriv(config, oflag, info, err): OTOpenEndpointInContext of the same four and the NIL context, the
   EndpointRef or NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_open_endpoint)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], args[1], args[2], args[3], 0 };

	return carbon(env, "OTOpenEndpointPriv", "OTOpenEndpointInContext", a, result);
}

/* OTCloseProviderPriv(ref): OTCloseProvider, its OSStatus */
CFM_TOOLBOX_ROUTINE(cfm_tb_close_provider)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0] };

	return carbon(env, "OTCloseProviderPriv", "OTCloseProvider", a, result);
}

/* OTAllocMemPriv(size): OTAllocMemInContext of the size and the NIL context, the block or NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_alloc_mem)
{
	uint32_t a[CFM_INVOKE_ARGS] = { args[0], 0 };

	return carbon(env, "OTAllocMemPriv", "OTAllocMemInContext", a, result);
}
