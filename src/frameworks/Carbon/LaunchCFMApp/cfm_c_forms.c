/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2027 Lubos Dolezel */
/* The C forms of InterfaceLib's Toolbox calls, which the public Universal Interfaces declare with the name in small letters ("not available" in
   CarbonLib, "in InterfaceLib 7.1 and later"). Each is a Toolbox call with C strings where the call has Pascal strings, and with the address of
   a Point where the call has a Point. A Pascal string holds 255 bytes: a longer C string is cut (GUESS T30). More of them are in
   cfm_classic_calls.c, and libraries have four of their own (deltapoint, stdtext, c2pstr, p2cstr). */
#include "cfm_toolbox.h"

#include <stdio.h>
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_host.h"
#include "cfm_libmap.h"
#include "cfm_records.h"
#include "classic_be.h"

/* The strings are in the second part of the scratch memory: the routines that are called use the start of it */
enum { TEXTS = 4, TEXT_SIZE = 256, TEXTS_AT = 1024, NO_TEXT = -1 };

#define BIT(n) (1u << (n))

/* How a C form differs from its call: the parameters that are a C string and the ones that are the address of a Point, as bits, and the one
   that is a buffer for a C string, or NO_TEXT */
struct form {
	const char *name;
	unsigned params, texts, points;
	int out;
};

static const char *refusal(const char *name, const char *why)
{
	static _Thread_local char message[160];

	snprintf(message, sizeof message, "the C form of %s: %s", name, why);
	return message;
}

/* A Pascal copy, at `at`, of the C string at address */
static int copy_text(const struct cfm_bridge_env *env, uint32_t at, uint32_t address)
{
	uint8_t *copy = env->guest(env->ctx, at, TEXT_SIZE);
	unsigned length;

	if (copy == NULL)
		return 0;
	for (length = 0; length < TEXT_SIZE - 1; length++) {
		const uint8_t *c = env->guest(env->ctx, address + length, 1);

		if (c == NULL)
			return 0;
		if (*c == 0)
			break;
		copy[length + 1] = *c;
	}
	copy[0] = (uint8_t)length;
	return 1;
}

/* A call with nine parameters: the ninth is on the caller's stack, which a cfm_invoke does not pass on */
static const char *call_nine(const struct cfm_bridge_env *env, const char *name, const uint32_t a[CFM_BRIDGE_ARGS], const uint32_t *stack,
	uint32_t *result)
{
#ifdef __ppc__
	typedef uint32_t (*nine_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	uint32_t code, wrapped;

	if (stack == NULL)
		return refusal(name, "the parameter on the stack is not available to this caller");
	if (env->host == NULL || group == NULL || !cfm_lookup_in_group(env->host, group, name, &code))
		return refusal(name, "the Carbon routine cannot be found");
	/* windows and dialogs in storage of the program */
	if (cfm_records_wrap(env->host, "InterfaceLib", name, code, &wrapped))
		code = wrapped;
	*result = ((nine_fn)(uintptr_t)code)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], stack[0]);
	return NULL;
#else
	(void)env; (void)a; (void)stack; (void)result;
	return refusal(name, "only a PowerPC process can call it");
#endif
}

static const char *call_form(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, const struct form *f)
{
	uint32_t a[CFM_BRIDGE_ARGS], r3 = args[0], at = 0;
	const char *message;
	unsigned i, slot = 0;

	memcpy(a, args, sizeof a);
	if ((f->texts != 0 || f->out != NO_TEXT)
		&& (env->tb == NULL || env->tb->scratch == NULL || (at = env->tb->scratch(env->tb->ctx, TEXTS_AT + TEXTS * TEXT_SIZE)) == 0))
		return refusal(f->name, "no guest memory for the string");
	at += TEXTS_AT;
	for (i = 0; i < CFM_BRIDGE_ARGS; i++) {
		if (f->texts & BIT(i) && args[i] != 0) {
			a[i] = at + TEXT_SIZE * slot++;
			if (!copy_text(env, a[i], args[i]))
				return refusal(f->name, "a string is not in the program's memory");
		} else if (f->points & BIT(i)) {
			const uint8_t *point = args[i] != 0 ? env->guest(env->ctx, args[i], 4) : NULL;

			if (point == NULL)
				return refusal(f->name, "a point is not in the program's memory");
			a[i] = classic_get32(point);
		}
	}
	if (f->out != NO_TEXT) {
		uint8_t *text = env->guest(env->ctx, at, 1);

		if (text == NULL)
			return refusal(f->name, "no guest memory for the string");
		text[0] = 0;
		a[f->out] = at;
	}
	if (f->params > CFM_BRIDGE_ARGS) {
		message = call_nine(env, f->name, a, cfm_bridge_stack_args(args), &r3);
		if (message != NULL)
			return message;
	} else {
		int status = cfm_bridge_call_named(env, f->name, a, &r3, &message);

		if (status != 1)
			return status < 0 ? message : refusal(f->name, "the Carbon routine cannot be found");
	}
	if (f->out != NO_TEXT && args[f->out] != 0) {
		const uint8_t *text = env->guest(env->ctx, at, TEXT_SIZE);
		uint8_t *out = text != NULL ? env->guest(env->ctx, args[f->out], (uint32_t)text[0] + 1) : NULL;

		if (out == NULL)
			return refusal(f->name, "the buffer is not in the program's memory");
		memmove(out, text + 1, text[0]);
		out[text[0]] = 0;
	}
	*result = r3;
	return NULL;
}

#define FORM(c_name, name, params, texts, points, out) \
	CFM_TOOLBOX_ROUTINE(cfm_tb_c_##c_name) \
	{ \
		static const struct form form = { name, params, texts, points, out }; \
		return call_form(env, args, result, &form); \
	}

/* Controls.h */
FORM(newcontrol, "NewControl", 9, BIT(2), 0, NO_TEXT)
FORM(getcontroltitle, "GetControlTitle", 2, 0, 0, 1)
FORM(setcontroltitle, "SetControlTitle", 2, BIT(1), 0, NO_TEXT)
FORM(dragcontrol, "DragControl", 5, 0, BIT(1), NO_TEXT)
FORM(findcontrol, "FindControl", 3, 0, BIT(0), NO_TEXT)
FORM(trackcontrol, "TrackControl", 3, 0, BIT(1), NO_TEXT)
FORM(testcontrol, "TestControl", 2, 0, BIT(1), NO_TEXT)

/* Dialogs.h */
FORM(newdialog, "NewDialog", 9, BIT(2), 0, NO_TEXT)
FORM(newcolordialog, "NewColorDialog", 9, BIT(2), 0, NO_TEXT)
FORM(paramtext, "ParamText", 4, BIT(0) | BIT(1) | BIT(2) | BIT(3), 0, NO_TEXT)
FORM(getdialogitemtext, "GetDialogItemText", 2, 0, 0, 1)
FORM(setdialogitemtext, "SetDialogItemText", 2, BIT(1), 0, NO_TEXT)
FORM(finddialogitem, "FindDialogItem", 2, 0, BIT(1), NO_TEXT)

/* Fonts.h */
FORM(getfnum, "GetFNum", 2, BIT(0), 0, NO_TEXT)
FORM(getfontname, "GetFontName", 2, 0, 0, 1)

/* Lists.h */
FORM(lnew, "LNew", 9, 0, BIT(2), NO_TEXT)
FORM(laddtocell, "LAddToCell", 4, 0, BIT(2), NO_TEXT)
FORM(lclrcell, "LClrCell", 2, 0, BIT(0), NO_TEXT)
FORM(lgetcelldatalocation, "LGetCellDataLocation", 4, 0, BIT(2), NO_TEXT)
FORM(lgetcell, "LGetCell", 4, 0, BIT(2), NO_TEXT)
FORM(lrect, "LRect", 3, 0, BIT(1), NO_TEXT)
FORM(lsetcell, "LSetCell", 4, 0, BIT(2), NO_TEXT)
FORM(lsetselect, "LSetSelect", 3, 0, BIT(1), NO_TEXT)
FORM(ldraw, "LDraw", 2, 0, BIT(0), NO_TEXT)
FORM(lclick, "LClick", 3, 0, BIT(0), NO_TEXT)
FORM(lcellsize, "LCellSize", 2, 0, BIT(0), NO_TEXT)

/* MacWindows.h */
FORM(trackgoaway, "TrackGoAway", 2, 0, BIT(1), NO_TEXT)
FORM(findwindow, "FindWindow", 2, 0, BIT(0), NO_TEXT)
FORM(growwindow, "GrowWindow", 3, 0, BIT(1), NO_TEXT)
FORM(pinrect, "PinRect", 2, 0, BIT(1), NO_TEXT)
FORM(trackbox, "TrackBox", 3, 0, BIT(1), NO_TEXT)
FORM(draggrayrgn, "DragGrayRgn", 6, 0, BIT(1), NO_TEXT)
FORM(dragwindow, "DragWindow", 3, 0, BIT(1), NO_TEXT)

/* Menus.h */
FORM(newmenu, "NewMenu", 2, BIT(1), 0, NO_TEXT)
FORM(appendmenu, "AppendMenu", 2, BIT(1), 0, NO_TEXT)
FORM(insertmenuitem, "InsertMenuItem", 3, BIT(1), 0, NO_TEXT)
FORM(menuselect, "MenuSelect", 1, 0, BIT(0), NO_TEXT)
FORM(setmenuitemtext, "SetMenuItemText", 3, BIT(2), 0, NO_TEXT)
FORM(getmenuitemtext, "GetMenuItemText", 3, 0, 0, 2)

/* Quickdraw.h */
FORM(ptinrect, "PtInRect", 2, 0, BIT(0), NO_TEXT)
FORM(pt2rect, "Pt2Rect", 3, 0, BIT(0) | BIT(1), NO_TEXT)
FORM(pttoangle, "PtToAngle", 3, 0, BIT(1), NO_TEXT)
FORM(ptinrgn, "PtInRgn", 2, 0, BIT(0), NO_TEXT)
FORM(addpt, "AddPt", 2, 0, BIT(0), NO_TEXT)
FORM(subpt, "SubPt", 2, 0, BIT(0), NO_TEXT)
FORM(equalpt, "EqualPt", 2, 0, BIT(0) | BIT(1), NO_TEXT)
FORM(stuffhex, "StuffHex", 2, BIT(1), 0, NO_TEXT)
FORM(stdline, "StdLine", 1, 0, BIT(0), NO_TEXT)
FORM(shieldcursor, "ShieldCursor", 2, 0, BIT(1), NO_TEXT)

/* QuickdrawText.h */
FORM(drawstring, "DrawString", 1, BIT(0), 0, NO_TEXT)
FORM(stringwidth, "StringWidth", 1, BIT(0), 0, NO_TEXT)

/* Resources.h */
FORM(get1namedresource, "Get1NamedResource", 2, BIT(1), 0, NO_TEXT)
FORM(openrfperm, "OpenRFPerm", 3, BIT(0), 0, NO_TEXT)
FORM(openresfile, "OpenResFile", 1, BIT(0), 0, NO_TEXT)
FORM(createresfile, "CreateResFile", 1, BIT(0), 0, NO_TEXT)
FORM(getresinfo, "GetResInfo", 4, 0, 0, 3)
FORM(setresinfo, "SetResInfo", 3, BIT(2), 0, NO_TEXT)
FORM(addresource, "AddResource", 4, BIT(3), 0, NO_TEXT)

/* TextEdit.h */
FORM(teclick, "TEClick", 3, 0, BIT(0), NO_TEXT)

/* TextUtils.h */
FORM(setstring, "SetString", 2, BIT(1), 0, NO_TEXT)
FORM(newstring, "NewString", 1, BIT(0), 0, NO_TEXT)
FORM(getindstring, "GetIndString", 3, 0, 0, 0)

/* DateTimeUtils.h */
FORM(iudatestring, "IUDateString", 3, 0, 0, 2)
FORM(iudatepstring, "DateString", 4, 0, 0, 2)
FORM(iutimestring, "IUTimeString", 3, 0, 0, 2)
FORM(iutimepstring, "TimeString", 4, 0, 0, 2)
FORM(iuldatestring, "LongDateString", 4, 0, 0, 2)
FORM(iultimestring, "LongTimeString", 4, 0, 0, 2)

/* Devices.h */
FORM(opendeskacc, "OpenDeskAcc", 1, BIT(0), 0, NO_TEXT)
FORM(opendriver, "OpenDriver", 2, BIT(0), 0, NO_TEXT)

/* Files.h */
FORM(getvinfo, "GetVInfo", 4, 0, 0, 1)
FORM(getvol, "GetVol", 2, 0, 0, 0)
FORM(setvol, "SetVol", 2, BIT(0), 0, NO_TEXT)
FORM(unmountvol, "UnmountVol", 2, BIT(0), 0, NO_TEXT)
FORM(eject, "Eject", 2, BIT(0), 0, NO_TEXT)
FORM(flushvol, "FlushVol", 2, BIT(0), 0, NO_TEXT)
FORM(openrf, "OpenRF", 3, BIT(0), 0, NO_TEXT)

/* MacTypes.h */
FORM(debugstr, "DebugStr", 1, BIT(0), 0, NO_TEXT)

/* NumberFormatting.h */
FORM(stringtonum, "StringToNum", 2, BIT(0), 0, NO_TEXT)
FORM(numtostring, "NumToString", 2, 0, 0, 1)

/* StandardFile.h. The ninth parameter of SFPGetFile is not passed (GUESS SF2) */
FORM(sfputfile, "SFPutFile", 5, BIT(1) | BIT(2), BIT(0), NO_TEXT)
FORM(sfpputfile, "SFPPutFile", 7, BIT(1) | BIT(2), BIT(0), NO_TEXT)
FORM(sfgetfile, "SFGetFile", 7, BIT(1), BIT(0), NO_TEXT)
FORM(sfpgetfile, "SFPGetFile", 8, BIT(1), BIT(0), NO_TEXT)

/* StringCompare.h */
FORM(iucomppstring, "IUCompPString", 3, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(iuequalpstring, "IUEqualPString", 3, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(iustringorder, "StringOrder", 6, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(iucompstring, "IUCompString", 2, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(iuequalstring, "IUEqualString", 2, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(relstring, "RelString", 4, BIT(0) | BIT(1), 0, NO_TEXT)
FORM(equalstring, "EqualString", 4, BIT(0) | BIT(1), 0, NO_TEXT)

/* DiskInit.h */
FORM(dibadmount, "DIBadMount", 2, 0, BIT(0), NO_TEXT)
FORM(dizero, "DIZero", 2, BIT(1), 0, NO_TEXT)
