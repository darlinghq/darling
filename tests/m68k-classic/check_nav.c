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

void (*classic_glue_import(const char *name))(void)
{
	if (!strcmp(name, "NavDisposeReply"))
		return (void (*)(void))mock_dispose;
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
	CHECK("NavLibraryVersion is 1.0 (GUESS N1)", classic_nav_NavLibraryVersion(&e) == 0x00000100u);
	CHECK("NavServicesCanRun is true with Darling's NavGetFile found", classic_nav_NavServicesCanRun(&e) == 1);
	have_get_file = 0;
	CHECK("and false with no Darling Navigation Services (GUESS N2)", classic_nav_NavServicesCanRun(&e) == 0);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
