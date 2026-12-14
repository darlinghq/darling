/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Navigation Services for a CFM-68K program, the routines that need no panel (see classic_nav.h for the sources and the layout). Darling's
   records are larger than the 68k ones, so a routine copies the 68k record in or the documented prefix out and never lays Darling's record
   over the guest's bytes. Plan m68k-a4 GUESS N1 (NavLibraryVersion 0x00000100: the call is documented, a value is not), N2
   (NavServicesCanRun is true when NavGetFile can be found) and N3 (the default location is (-1, -1), as Darling's). */
#include "classic_nav.h"

#include <string.h>

#include "classic_be.h"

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
	classic_put16(guest + NAVREPLY_VERSION, 0);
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
