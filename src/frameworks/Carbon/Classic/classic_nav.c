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

int16_t classic_nav_NavCompleteSave(const struct classic_glue_env *e, uint32_t reply, uint32_t translate)
{
	const uint8_t *r = cg_ptr(e, reply);
	uint8_t darling[NAVREPLY_SIZE] = { 0 };

	if (r == NULL)
		return PARAM_ERR;
	memcpy(darling, r, NAVREPLY_TRANSLATION);
	return (int16_t)NavCompleteSave(darling, translate);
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

/* NavEventUPP, pascal void (UInt32 selector, NavCBRecPtr parms, void *callBackUD): three longs (the API is C, GUESS C143; the callbacks print pascal);
   NavObjectFilterUPP, pascal Boolean (AEDesc *item, void *info, void *callBackUD, UInt32 filterMode): a 1-byte result and four longs */
enum { NAVEVENT_PROC_INFO = 3 << 6 | 3 << 8 | 3 << 10, NAVFILTER_PROC_INFO = 1 << 4 | 3 << 6 | 3 << 8 | 3 << 10 | 3 << 12 };

/* What one Nav call hands Darling as callBackUD: its own routines for the program's event and filter routines and the program's user data, on the
   wrapper's stack, so that a nested call, or a program that calls Navigation Services from its event routine, has a context of its own and no pool slot is
   shared (a thunk of classic_callback.c's pool could be bound over by a ninth routine while a dialog is up). */
struct nav_call {
	struct classic_cb_slot event, filter;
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

void classic_nav_info_out(uint8_t *guest, const uint8_t *darling)
{
	memset(guest, 0, NAVINFO_GUEST_SIZE);
	memcpy(guest, darling, NAVINFO_HEAD);
	if (darling[NAVINFO_ISFOLDER] == 0) {
		memcpy(guest + NAVINFO_HEAD, darling + NAVINFO_HEAD, NAVINFO_FILE_END - NAVINFO_HEAD);
		return;
	}
	guest[NAVINFO_GUEST_READABLE] = darling[NAVINFO_READABLE];
	guest[NAVINFO_GUEST_WRITEABLE] = darling[NAVINFO_WRITEABLE];
	memcpy(guest + NAVINFO_GUEST_COUNT, darling + NAVINFO_COUNT, 4);
	memcpy(guest + NAVINFO_GUEST_DINFO, darling + NAVINFO_DINFO, NAVINFO_FINDER_INFO);
	memcpy(guest + NAVINFO_GUEST_DXINFO, darling + NAVINFO_DXINFO, NAVINFO_FINDER_INFO);
	memcpy(guest + NAVINFO_GUEST_FTYPE, darling + NAVINFO_FTYPE, 4);
	memcpy(guest + NAVINFO_GUEST_FCREATOR, darling + NAVINFO_FCREATOR, 4);
}

/* Darling's NavObjectFilterProcPtr (the item AEDesc and info are Darling's, native memory the 68k routine reads by address): asks the program's routine.
   The filter is hot, so nothing is allocated. */
static uint8_t nav_filter(void *item, void *info, void *ud, int16_t mode)
{
	const struct nav_call *c = ud;
	uint8_t guest_info[NAVINFO_GUEST_SIZE];
	uint32_t args[4];

	classic_nav_info_out(guest_info, info);
	args[0] = cg_guest(&c->filter.env, item);
	args[1] = cg_guest(&c->filter.env, guest_info);
	args[2] = c->user_data;
	args[3] = (uint16_t)mode;   /* NavFilterModes is a long in the 68k header; Darling's is an SInt16 */
	return (uint8_t)classic_cb_invoke(&c->filter, NAVFILTER_PROC_INFO, args, NULL, 0);
}

/* The type list a program gave (a handle to a NavTypeList) as a native handle of at most NAVTYPELIST_MAX of its types (GUESS C144): NULL when it gave
   none or the handle does not lead to a list. */
struct nav_types {
	uint8_t *master;
	uint8_t data[NAVTYPELIST_TYPES + 4 * NAVTYPELIST_MAX];
};

static void *nav_types_in(const struct classic_glue_env *e, uint32_t handle, struct nav_types *t)
{
	const uint8_t *h = cg_ptr(e, handle), *list;
	int16_t count;

	if (h == NULL || (list = cg_ptr(e, classic_get32(h))) == NULL)
		return NULL;
	count = (int16_t)classic_get16(list + NAVTYPELIST_COUNT);
	count = count < 0 ? 0 : count > NAVTYPELIST_MAX ? NAVTYPELIST_MAX : count;
	memset(t->data, 0, sizeof t->data);
	memcpy(t->data, list, NAVTYPELIST_TYPES + 4u * (unsigned)count);
	classic_put16(t->data + NAVTYPELIST_COUNT, (uint16_t)count);
	t->master = t->data;
	return &t->master;
}

/* What the four dialogs share: the 68k options in, Darling's own reply scratch, the context. `run` calls Darling's routine with the converted arguments. */
struct nav_args {
	const struct classic_glue_env *e;
	uint32_t location, reply, options, event, filter, types, user_data;
	int put;                 /* NavPutFile: fileType and fileCreator follow in `type`, `creator` */
	uint32_t type, creator;
	int folder;              /* NavChooseFolder: Darling's routine has neither a preview procedure nor a type list */
	int choose;              /* NavChooseFile rather than NavGetFile */
};

static int16_t nav_dialog(const struct nav_args *a)
{
	const struct classic_glue_env *e = a->e;
	uint8_t *r = cg_ptr(e, a->reply), darling_reply[NAVREPLY_SIZE] = { 0 }, darling_options[NAVOPT_SIZE];
	const uint8_t *o = cg_ptr(e, a->options);
	struct nav_call call = { .event = { .proc = a->event, .env = *e }, .filter = { .proc = a->filter, .env = *e }, .user_data = a->user_data };
	struct nav_types types;
	void *event = a->event != 0 ? (void *)(uintptr_t)nav_event : NULL, *filter = a->filter != 0 ? (void *)(uintptr_t)nav_filter : NULL;
	const void *location = cg_ptr(e, a->location), *opts = o != NULL ? (void *)darling_options : NULL;
	int16_t err;

	if (r == NULL)
		return PARAM_ERR;
	if (o != NULL)
		classic_nav_options_in(darling_options, o);
	if (a->put)
		err = NavPutFile(location, darling_reply, opts, event, a->type, a->creator, &call);
	else if (a->folder)
		err = NavChooseFolder(location, darling_reply, opts, event, filter, &call);
	else if (a->choose)
		err = NavChooseFile(location, darling_reply, opts, event, NULL, filter, nav_types_in(e, a->types, &types), &call);
	else
		err = NavGetFile(location, darling_reply, opts, event, NULL, filter, nav_types_in(e, a->types, &types), &call);
	classic_nav_reply_out(r, darling_reply);
	return err;
}

int16_t classic_nav_NavPutFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, int32_t type,
	int32_t creator, uint32_t user_data)
{
	const struct nav_args a = { .e = e, .location = location, .reply = reply, .options = options, .event = event, .user_data = user_data,
		.put = 1, .type = (uint32_t)type, .creator = (uint32_t)creator };

	return nav_dialog(&a);
}

int16_t classic_nav_NavGetFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t preview,
	uint32_t filter, uint32_t types, uint32_t user_data)
{
	const struct nav_args a = { .e = e, .location = location, .reply = reply, .options = options, .event = event, .filter = filter, .types = types,
		.user_data = user_data };

	(void)preview;
	return nav_dialog(&a);
}

int16_t classic_nav_NavChooseFile(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event,
	uint32_t preview, uint32_t filter, uint32_t types, uint32_t user_data)
{
	const struct nav_args a = { .e = e, .location = location, .reply = reply, .options = options, .event = event, .filter = filter, .types = types,
		.user_data = user_data, .choose = 1 };

	(void)preview;
	return nav_dialog(&a);
}

int16_t classic_nav_NavChooseFolder(const struct classic_glue_env *e, uint32_t location, uint32_t reply, uint32_t options, uint32_t event, uint32_t filter,
	uint32_t user_data)
{
	const struct nav_args a = { .e = e, .location = location, .reply = reply, .options = options, .event = event, .filter = filter,
		.user_data = user_data, .folder = 1 };

	return nav_dialog(&a);
}
