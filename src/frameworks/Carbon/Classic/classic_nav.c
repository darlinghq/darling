/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Navigation Services for a CFM-68K program, the routines that need no panel (see classic_nav.h for the sources and the layout). Darling's
   records are larger than the 68k ones, so a routine copies the 68k record in or the documented prefix out and never lays Darling's record
   over the guest's bytes. Plan m68k-a4 GUESS C139 (NavLibraryVersion 0x00000100: the call is documented, a value is not), C140
   (NavServicesCanRun is true when NavGetFile can be found) and C141 (the default location is (-1, -1), as Darling's). */
#include "classic_nav.h"

#include <string.h>

#include "classic_be.h"
#include "classic_callback.h"

#ifndef CLASSIC_LATE_BIND
#error "classic_nav.c calls Darling's Navigation Services late bound"
#endif

#define PARAM_ERR (-50)

void classic_nav_options_in(uint8_t *darling, const uint8_t *guest)
{
	memset(darling, 0, NAVOPT_SIZE);
	memcpy(darling, guest, NAVOPT_GUEST_SIZE);
	classic_put32(darling + NAVOPT_FLAGS, classic_get32(guest + NAVOPT_FLAGS) & NAVOPT_FLAGS_1_0);
	memset(darling + NAVOPT_POPUP, 0, 4);
}

void classic_nav_reply_out(uint8_t *guest, uint8_t *darling)
{
	uint8_t only_darling[NAVREPLY_SIZE] = { 0 };

	memcpy(guest, darling, NAVREPLY_GUEST_SIZE);
	classic_put16(guest + NAVREPLY_VERSION, 0);  /* GUESS C142 */
	memset(guest + NAVREPLY_TRANSLATION, 0, 4);
	/* NavDisposeReply of a reply with only saveFileName set releases that and nothing else: the selection now belongs to the guest's record */
	memcpy(only_darling + NAVREPLY_SAVENAME, darling + NAVREPLY_SAVENAME, 4);
	NavDisposeReply(only_darling);
	memset(darling + NAVREPLY_SAVENAME, 0, 4);
}

int16_t classic_nav_NavGetDefaultDialogOptions(const struct classic_glue_env *e, uint32_t options)
{
	uint8_t *o = cg_ptr(e, options);

	if (o == NULL)
		return PARAM_ERR;
	memset(o, 0, NAVOPT_GUEST_SIZE);
	classic_put32(o + NAVOPT_FLAGS, NAVOPT_DEFAULT_FLAGS);
	classic_put16(o + NAVOPT_LOCATION, 0xFFFF);       /* v */
	classic_put16(o + NAVOPT_LOCATION + 2, 0xFFFF);   /* h */
	return 0;
}

int16_t classic_nav_NavDisposeReply(const struct classic_glue_env *e, uint32_t reply)
{
	uint8_t *r = cg_ptr(e, reply), darling[NAVREPLY_SIZE] = { 0 };
	int16_t err;

	if (r == NULL)
		return PARAM_ERR;
	memcpy(darling + NAVREPLY_SELECTION, r + NAVREPLY_SELECTION, 8);
	err = NavDisposeReply(darling);
	memset(r, 0, NAVREPLY_GUEST_SIZE);
	return err;
}

int16_t classic_nav_NavLoad(const struct classic_glue_env *e)
{
	(void)e;
	return 0;
}

int16_t classic_nav_NavUnload(const struct classic_glue_env *e)
{
	(void)e;
	return 0;
}

uint32_t classic_nav_NavLibraryVersion(const struct classic_glue_env *e)
{
	(void)e;
	return 0x00000100u;
}

uint8_t classic_nav_NavServicesCanRun(const struct classic_glue_env *e)
{
	(void)e;
	return classic_glue_import_data("NavGetFile") != NULL;
}

/* NavEventUPP, pascal void (UInt32 selector, NavCBRecPtr parms, void *callBackUD): three longs (the API is C, GUESS C143; the callbacks print pascal) */
enum { NAVEVENT_PROC_INFO = 3 << 6 | 3 << 8 | 3 << 10 };

/* What one NavPutFile call hands Darling as callBackUD: its own event routine and the program's user data, on the wrapper's stack, so that a nested
   call or a program that calls NavPutFile from its event routine has a context of its own and no pool slot is ever reused under a live call. */
struct nav_call {
	struct classic_cb_slot event;
	uint32_t user_data;
};

/* Darling's NavEventProcPtr: the program's routine gets Start and Terminate as they come; the 1.x program has no kNavCBUserAction (12, which Darling
   sends after the panel closes), so it gets kNavCBAccept (9) or kNavCBCancel (10) from the user action (GUESS C137). */
static void nav_event(uint32_t message, void *parms, void *ud)
{
	const struct nav_call *c = ud;
	uint32_t args[3];

	if (message == NAVCB_USER_ACTION) {
		void *dialog;

		memcpy(&dialog, (const uint8_t *)parms + NAVCB_CONTEXT, sizeof dialog);
		switch (NavDialogGetUserAction(dialog)) {
		case NAVUSER_CANCEL:
			message = NAVCB_CANCEL;
			break;
		case NAVUSER_OPEN: case NAVUSER_SAVEAS: case NAVUSER_CHOOSE:
			message = NAVCB_ACCEPT;
			break;
		default:  /* none: nobody acted */
			return;
		}
	}
	args[0] = message;
	args[1] = cg_guest(&c->event.env, parms);
	args[2] = c->user_data;
	classic_cb_invoke(&c->event, NAVEVENT_PROC_INFO, args, NULL, 0);
}

int16_t classic_nav_NavPutFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t type,
	uint32_t creator, uint32_t user_data)
{
	uint8_t *r = cg_ptr(e, reply), darling_reply[NAVREPLY_SIZE] = { 0 }, darling_options[NAVOPT_SIZE];
	const uint8_t *o = cg_ptr(e, options);
	struct nav_call call = { .event = { .proc = event, .env = *e }, .user_data = user_data };
	int16_t err;

	if (r == NULL)
		return PARAM_ERR;
	if (o != NULL)
		classic_nav_options_in(darling_options, o);
	err = NavPutFile(cg_ptr(e, location), darling_reply, o != NULL ? darling_options : NULL, event != 0 ? (void *)(uintptr_t)nav_event : NULL, type,
		creator, &call);
	classic_nav_reply_out(r, darling_reply);
	return err;
}
