/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Navigation Services for a CFM-68K program (classic_nav.c), the routines that need no panel, over a mock of Darling's NavDisposeReply. Darling's
   records are bigger than the 68k ones, so every guest record sits in front of canary bytes that must stay as they were. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "classic_be.h"
#include "classic_nav.h"
#include "classic_test.h"

unsigned classic_alias_count;
void *classic_alias_window(const void *storage) { (void)storage; return NULL; }

static uint8_t dispose_seen[NAVREPLY_SIZE];
static unsigned dispose_calls;
static int16_t dispose_result;
static int have_get_file = 1;

static int16_t mock_dispose(void *reply)
{
	memcpy(dispose_seen, reply, NAVREPLY_SIZE);
	dispose_calls++;
	return dispose_result;
}

/* Darling's NavPutFile and NavDialogGetUserAction. The NavPutFile mock plays Navigation.m's runChooser: Start, the panel (the reply it fills in and the
   user action it ends with, from `script`), then UserAction and Terminate, each through the event procedure it was given and with a NavCBRec of its own
   whose context is a dialog token. It keeps no state of its own, so that a nested call (from the event routine) is a second run. */
static struct {
	uint32_t action;
	int16_t result;
	unsigned calls, no_event, nested_depth;   /* a call of the 68k event routine for message 2 starts a nested NavPutFile while depth < nested_depth */
	const void *seen_location, *seen_options, *seen_ud;
	uint32_t seen_type, seen_creator, seen_flags, seen_token_ok;
	uint8_t seen_reply[NAVREPLY_SIZE];
} script;
static struct classic_glue_env env;
static void *last_cb;

static uint32_t mock_user_action(void *dialog)
{
	script.seen_token_ok = dialog == (void *)&script;
	return script.action;
}

typedef void (*event_fn)(uint32_t, void *, void *);

static int16_t mock_put_file(const void *location, void *reply, const void *options, void *event, uint32_t type, uint32_t creator, void *ud)
{
	static const uint32_t order[] = { NAVCB_START, NAVCB_USER_ACTION, NAVCB_TERMINATE };
	uint8_t cb[256];
	void *token = &script;
	event_fn fn = (event_fn)(uintptr_t)event;
	unsigned i;

	script.calls++;
	script.seen_location = location, script.seen_options = options, script.seen_ud = ud, script.seen_type = type, script.seen_creator = creator;
	memcpy(script.seen_reply, reply, NAVREPLY_SIZE);
	if (options != NULL)
		script.seen_flags = classic_get32((const uint8_t *)options + NAVOPT_FLAGS);
	if (event == NULL)
		script.no_event++;
	memset(reply, 0x22, NAVREPLY_GUEST_SIZE);       /* the panel's answer: a reply and a saveFileName of Darling's */
	memset((uint8_t *)reply + NAVREPLY_SAVENAME, 0x77, 4);
	for (i = 0; i < 3; i++) {
		memset(cb, 0, sizeof cb);
		memcpy(cb + NAVCB_CONTEXT, &token, sizeof token);
		last_cb = cb;
		if (fn != NULL)
			fn(order[i], cb, ud);
	}
	return script.result;
}

void (*classic_glue_import(const char *name))(void)
{
	if (!strcmp(name, "NavDisposeReply"))
		return (void (*)(void))mock_dispose;
	if (!strcmp(name, "NavPutFile"))
		return (void (*)(void))mock_put_file;
	if (!strcmp(name, "NavDialogGetUserAction"))
		return (void (*)(void))mock_user_action;
	return NULL;
}

/* The 68k side: every call of a 68k routine is logged; a call for message 2 of a routine below the deepest level starts a nested NavPutFile */
enum { LEVELS = 9, LEVEL_PROC = 0x5000, LEVEL_UD = 0x9000, LEVEL_REPLY = 0x500, LEVEL_STEP = 0x30 };
static struct { uint32_t proc, proc_info, args[3]; } log_[64];
static unsigned nlog;

static const char *mock_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs, unsigned nbufs,
	uint32_t *result)
{
	unsigned level = proc - LEVEL_PROC;

	(void)ctx; (void)bufs; (void)nbufs;
	log_[nlog].proc = proc, log_[nlog].proc_info = proc_info;
	memcpy(log_[nlog].args, args, sizeof log_[nlog].args);
	nlog++;
	*result = 0;
	if (args[0] == NAVCB_START && level < script.nested_depth)
		classic_nav_NavPutFile(&env, 0, LEVEL_REPLY + (level + 1) * LEVEL_STEP, 0, LEVEL_PROC + level + 1, 0, 0, LEVEL_UD + level + 1);
	return NULL;
}

void *classic_glue_import_data(const char *name)
{
	static int anchor;

	return have_get_file && !strcmp(name, "NavGetFile") ? &anchor : NULL;
}

static uint8_t guest_mem[4096];

/* A record of size bytes at a guest address, followed by canary bytes */
static uint8_t *place(uint32_t address, unsigned size)
{
	memset(guest_mem + address, 0xEE, size + 16);
	return guest_mem + address;
}

static int canaries(const uint8_t *record, unsigned size)
{
	unsigned i;

	for (i = 0; i < 16; i++)
		if (record[size + i] != 0xEE)
			return 0;
	return 1;
}

int main(void)
{
	struct classic_glue_env e = { .base = guest_mem };
	uint8_t darling[NAVREPLY_SIZE], options_in[NAVOPT_SIZE], guest_options[NAVOPT_GUEST_SIZE];
	uint8_t *o, *r;
	unsigned i;

	/* the defaults: 1554 bytes, flags 0xE4 whatever Darling's header says (0x93E4), location (-1, -1), nothing else set */
	o = place(0x100, NAVOPT_GUEST_SIZE);
	CHECK("NavGetDefaultDialogOptions is noErr", classic_nav_NavGetDefaultDialogOptions(&e, 0x100) == 0);
	CHECK("it writes the 1554 bytes of the 68k record and not a byte past them", canaries(o, NAVOPT_GUEST_SIZE));
	CHECK("the flags are 0xE4, not Darling's 0x93E4", classic_get32(o + NAVOPT_FLAGS) == 0xE4u);
	CHECK("version 0 and location (-1, -1)", classic_get16(o) == 0 && classic_get16(o + NAVOPT_LOCATION) == 0xFFFFu
		&& classic_get16(o + NAVOPT_LOCATION + 2) == 0xFFFFu);
	for (i = 0; i < NAVOPT_GUEST_SIZE; i++)
		if (i != NAVOPT_FLAGS + 3 && i != NAVOPT_FLAGS && (i < NAVOPT_LOCATION || i >= NAVOPT_LOCATION + 4) && o[i] != 0)
			break;
	CHECK("every other byte is zero", i == NAVOPT_GUEST_SIZE);
	CHECK("NavGetDefaultDialogOptions(NIL) is paramErr", classic_nav_NavGetDefaultDialogOptions(&e, 0) == -50);

	/* options in: 1554 bytes into a zeroed 1570, the Carbon-era flag bits dropped, popupExtension NIL */
	memset(guest_options, 0xAB, sizeof guest_options);
	classic_put32(guest_options + NAVOPT_FLAGS, 0xFFFFFFFFu);
	memset(options_in, 0x55, sizeof options_in);
	classic_nav_options_in(options_in, guest_options);
	CHECK("options in: the strings come across", options_in[NAVOPT_MESSAGE] == 0xAB && options_in[NAVOPT_SAVEDNAME + 5] == 0xAB
		&& options_in[NAVOPT_GUEST_SIZE - 5] == 0xAB);
	CHECK("options in: the 16 bytes Darling adds are zero", memcmp(options_in + NAVOPT_GUEST_SIZE, (uint8_t[16]){ 0 }, 16) == 0);
	CHECK("options in: the flags keep the 1.x bits only", classic_get32(options_in + NAVOPT_FLAGS) == 0x0FFFu);
	CHECK("options in: popupExtension is NIL", classic_get32(options_in + NAVOPT_POPUP) == 0);

	/* reply out: the 20 bytes, version 0, no fileTranslation; saveFileName released through Darling's NavDisposeReply and nothing else */
	memset(darling, 0x11, sizeof darling);
	classic_put16(darling + NAVREPLY_VERSION, 2);
	memset(darling + NAVREPLY_SAVENAME, 0x77, 4);
	r = place(0x800, NAVREPLY_GUEST_SIZE);
	dispose_calls = 0;
	classic_nav_reply_out(r, darling);
	CHECK("reply out: the 20 bytes are Darling's, with version 0 and no fileTranslation", classic_get16(r) == 0 && r[2] == 0x11
		&& r[NAVREPLY_SELECTION] == 0x11 && r[NAVREPLY_SCRIPT + 1] == 0x11 && classic_get32(r + NAVREPLY_TRANSLATION) == 0);
	CHECK("reply out: nothing past the 20 bytes is written", canaries(r, NAVREPLY_GUEST_SIZE));
	CHECK("reply out: saveFileName went to NavDisposeReply, once", dispose_calls == 1
		&& dispose_seen[NAVREPLY_SAVENAME] == 0x77 && dispose_seen[NAVREPLY_SAVENAME + 3] == 0x77);
	CHECK("reply out: the selection was not disposed with it", dispose_seen[NAVREPLY_SELECTION] == 0 && dispose_seen[NAVREPLY_VALID] == 0);
	CHECK("reply out: Darling's own copy no longer holds saveFileName", darling[NAVREPLY_SAVENAME] == 0);

	/* NavDisposeReply of the guest's record: the selection to Darling's, the 20 bytes zeroed, nothing past them touched */
	r = place(0x900, NAVREPLY_GUEST_SIZE);
	memset(r, 0x22, NAVREPLY_GUEST_SIZE);
	dispose_calls = 0;
	dispose_result = 0;
	CHECK("NavDisposeReply is Darling's result", classic_nav_NavDisposeReply(&e, 0x900) == 0);
	CHECK("NavDisposeReply hands Darling the selection AEDesc only", dispose_calls == 1 && dispose_seen[NAVREPLY_SELECTION] == 0x22
		&& dispose_seen[NAVREPLY_SELECTION + 7] == 0x22 && dispose_seen[NAVREPLY_SELECTION - 1] == 0 && dispose_seen[NAVREPLY_SELECTION + 8] == 0
		&& dispose_seen[NAVREPLY_SAVENAME] == 0);
	for (i = 0; i < NAVREPLY_GUEST_SIZE && r[i] == 0; i++)
		;
	CHECK("NavDisposeReply zeroes the 20 bytes and not one past them", i == NAVREPLY_GUEST_SIZE && canaries(r, NAVREPLY_GUEST_SIZE));
	memset(r, 0, NAVREPLY_GUEST_SIZE);
	CHECK("NavDisposeReply of a zero reply is noErr", classic_nav_NavDisposeReply(&e, 0x900) == 0);
	dispose_result = -128;
	CHECK("an error of Darling's reaches the guest", classic_nav_NavDisposeReply(&e, 0x900) == -128);
	CHECK("NavDisposeReply(NIL) is paramErr", classic_nav_NavDisposeReply(&e, 0) == -50);

	/* the trivial routines */
	CHECK("NavLoad and NavUnload are noErr", classic_nav_NavLoad(&e) == 0 && classic_nav_NavUnload(&e) == 0);
	CHECK("NavLibraryVersion is 1.0 (GUESS C139)", classic_nav_NavLibraryVersion(&e) == 0x00000100u);
	CHECK("NavServicesCanRun is true with Darling's NavGetFile found", classic_nav_NavServicesCanRun(&e) == 1);
	have_get_file = 0;
	CHECK("and false with no Darling Navigation Services (GUESS C140)", classic_nav_NavServicesCanRun(&e) == 0);

	/* NavPutFile (GUESS C137, C138): the event procedure gets the Pascal frame, and Accept or Cancel for Darling's kNavCBUserAction */
	env.base = guest_mem, env.call68k = mock_call68k;
	memset(guest_mem, 0, sizeof guest_mem);
	r = place(0x700, NAVREPLY_GUEST_SIZE);
	o = place(0x200, NAVOPT_GUEST_SIZE);
	classic_put32(o + NAVOPT_FLAGS, 0xFFFFFFFFu);
	script.action = NAVUSER_SAVEAS;
	dispose_calls = 0;
	CHECK("NavPutFile is Darling's result (noErr)", classic_nav_NavPutFile(&env, 0x100, 0x700, 0x200, 0x6000, 0x54455854, 0x74747874, 0x1234ABCD) == 0);
	CHECK("Darling got the location in place, the options with the 1.x flags only, the type and the creator", script.seen_location == guest_mem + 0x100
		&& script.seen_options != NULL && script.seen_flags == 0x0FFFu && script.seen_type == 0x54455854 && script.seen_creator == 0x74747874);
	CHECK("the 68k event routine got messages 2, 9 (Accept for a save) and 3, and no 12",
		nlog == 3 && log_[0].args[0] == 2 && log_[1].args[0] == 9 && log_[2].args[0] == 3);
	CHECK("each call is the Pascal frame of three longs (procInfo 0xFC0) to the program's routine, with the NavCBRec and the program's own user data",
		log_[0].proc == 0x6000 && log_[1].proc == 0x6000 && log_[2].proc == 0x6000 && log_[1].proc_info == 0xFC0u && log_[1].args[1] == cg_guest(&env, last_cb)
		&& log_[0].args[2] == 0x1234ABCDu && log_[1].args[2] == 0x1234ABCDu && log_[2].args[2] == 0x1234ABCDu);
	CHECK("Darling's user data is the wrapper's context, not the program's", script.seen_ud != NULL && (uintptr_t)script.seen_ud != 0x1234ABCDu);
	CHECK("the user action was asked of Darling's dialog", script.seen_token_ok);
	CHECK("the reply's 20 bytes reached the guest, nothing past them, and saveFileName went to NavDisposeReply", r[NAVREPLY_SELECTION] == 0x22
		&& canaries(r, NAVREPLY_GUEST_SIZE) && dispose_calls == 1 && dispose_seen[NAVREPLY_SAVENAME] == 0x77);

	nlog = 0, script.action = NAVUSER_CANCEL, script.result = -128;
	CHECK("a cancel is userCanceledErr to the guest", classic_nav_NavPutFile(&env, 0, 0x700, 0, 0x6000, 0, 0, 7) == -128);
	CHECK("and its messages are 2, 10 (Cancel), 3; NIL options stay NIL", nlog == 3 && log_[0].args[0] == 2 && log_[1].args[0] == 10 && log_[2].args[0] == 3
		&& script.seen_options == NULL && script.seen_location == NULL);
	nlog = 0, script.result = -4;
	CHECK("with no panel Darling cancels and answers unimpErr: the guest gets 2, 10, 3 and -4 (GUESS C138)", classic_nav_NavPutFile(&env, 0, 0x700, 0, 0x6000, 0, 0, 7) == -4
		&& nlog == 3 && log_[1].args[0] == 10);
	nlog = 0, script.action = 0, script.result = 0;
	classic_nav_NavPutFile(&env, 0, 0x700, 0, 0x6000, 0, 0, 7);
	CHECK("no user action, no Accept or Cancel: 2 and 3 only", nlog == 2 && log_[0].args[0] == 2 && log_[1].args[0] == 3);
	nlog = 0, script.action = NAVUSER_OPEN, script.no_event = 0;
	CHECK("a NIL event procedure stays NIL: Darling gets none and nothing is called", classic_nav_NavPutFile(&env, 0, 0x700, 0, 0, 0, 0, 7) == 0
		&& script.no_event == 1 && nlog == 0);
	script.calls = 0;
	CHECK("a NIL reply is paramErr and Darling is not called", classic_nav_NavPutFile(&env, 0, 0, 0, 0x6000, 0, 0, 7) == -50 && script.calls == 0);

	/* nine nested calls from the event routines: each level's later messages go to its own routine with its own user data (no global context, no pool of
	   eight slots whose oldest binding a deeper call takes over) */
	nlog = 0, script.action = NAVUSER_CANCEL, script.result = -128, script.nested_depth = LEVELS - 1;
	classic_nav_NavPutFile(&env, 0, LEVEL_REPLY, 0, LEVEL_PROC, 0, 0, LEVEL_UD);
	for (i = 0; i < nlog && log_[i].args[2] == LEVEL_UD + (log_[i].proc - LEVEL_PROC); i++)
		;
	CHECK("nested NavPutFile calls: 27 messages, each to its own routine with its own user data", nlog == 3 * LEVELS && i == nlog);
	CHECK("the outermost routine gets its Cancel and Terminate last, after the eight inner ones", log_[nlog - 1].proc == LEVEL_PROC && log_[nlog - 1].args[0] == 3
		&& log_[nlog - 2].proc == LEVEL_PROC && log_[nlog - 2].args[0] == 10);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
