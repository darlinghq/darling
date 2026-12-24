/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 6 (Window, Dialog, Control, Menu, Event and Desk Managers, Component, Translation and Help Managers, QuickDraw, fonts, printing, cursors, Sound Manager and input, Apple events) through the bridge table, with a
   fake of guest memory and of Darling's Carbon. The GUESS ids are rows of cfm_pkg6_GUESS.tsv. */
#include "cfm_pkg6.h"
#include "cfm_test.h"
#include "cfm_upp.h"

#include <stdlib.h>

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg6_rows.inc"
	{ NULL, NULL, NULL },
};

static const struct { const char *old_name, *new_name; } aliases[] = {
#include "cfm_pkg6_aliases.inc"
	{ NULL, NULL },
};

enum { BASE = 0x20000u, SIZE = 0x1000, CODE = 0x7000u };

static uint8_t mem[SIZE];
static const char *const known[] = { "DragGrayRgn", "GetCursor", "SetCursor", "HideCursor", "ShowCursor" };
static unsigned called[8], call_count;
static uint32_t first_arg[8];

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < BASE || length > SIZE || address - BASE > SIZE - length)
		return NULL;
	return mem + (address - BASE);
}

static int carbon_of(void *ctx, const char *name, uint32_t *address)
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < sizeof known / sizeof known[0]; i++)
		if (strcmp(known[i], name) == 0) {
			*address = CODE + i;
			return 1;
		}
	return 0;
}

static uint32_t call_fake(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	if (call_count < 8) {
		called[call_count] = code - CODE;
		first_arg[call_count] = args[0];
		call_count++;
	}
	if (code - CODE == 1)  /* GetCursor: a handle at BASE + 0x100, whose master pointer is BASE + 0x200 */
		return BASE + 0x100;
	return code - CODE == 0 ? 0x00030004u : 0;
}

static const struct cfm_toolbox_source tb = { .carbon = carbon_of };
static struct cfm_upp upp;  /* a NULL procedure makes no thunk, so it is not set up */
static const struct cfm_bridge_env env = { .guest = guest, .call = call_fake, .tb = &tb, .upp = &upp };

/* Runs the named InterfaceLib routine with up to six arguments */
static uint32_t run(const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2, a3, a4, a5 }, result = a0;
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);

	call_count = 0;
	CHECK(name, r != NULL && r->fn(&env, args, &result) == NULL);
	return result;
}

#define ERR(e) ((uint32_t)(int32_t)(e))

static uint32_t be32(uint32_t at)
{
	const uint8_t *p = mem + (at - BASE);

	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t be16(uint32_t at)
{
	const uint8_t *p = mem + (at - BASE);

	return (uint32_t)p[0] << 8 | p[1];
}

int main(void)
{
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	CHECK("sound input aliases", aliases[0].old_name != NULL && strcmp(aliases[0].new_name, "SPBMillisecondsToBytes") == 0 &&
		strcmp(aliases[1].new_name, "SPBBytesToMilliseconds") == 0);

	/* Event Manager (K6-1) */
	memset(mem, 0xAA, sizeof mem);
	CHECK("no HLE", run("AcceptHighLevelEvent", BASE, BASE + 8, BASE + 16, BASE + 32, 0, 0) == ERR(-608) && be32(BASE + 32) == 0);
	CHECK("no specific HLE", run("GetSpecificHighLevelEvent", 0, 0, BASE + 40, 0, 0, 0) == 0 && be16(BASE + 40) == 0);
	CHECK("no port", run("PostHighLevelEvent", BASE, 0, 0, 0, 0, 0) == ERR(-903));

	/* Window and Dialog Managers */
	CHECK("drag without an action procedure", run("DragTheRgn", 1, 2, 3, 4, 0, 0) == 0x00030004u && call_count == 1 && called[0] == 0);
	run("FreeDialog", 128, 0, 0, 0, 0, 0);
	run("SystemMenu", 0x00800001u, 0, 0, 0, 0, 0);
	CHECK("no-op calls Carbon not at all", call_count == 0);

	/* Component Manager: the A5 of a connection */
	CHECK("A5 never set", run("GetComponentInstanceA5", 0x2001, 0, 0, 0, 0, 0) == 0);
	run("SetComponentInstanceA5", 0x2001, 0x1234, 0, 0, 0, 0);
	run("SetComponentInstanceA5", 0x2002, 0x5678, 0, 0, 0, 0);
	run("SetComponentInstanceA5", 0x2001, 0x4321, 0, 0, 0, 0);
	CHECK("A5 kept", run("GetComponentInstanceA5", 0x2001, 0, 0, 0, 0, 0) == 0x4321 && run("GetComponentInstanceA5", 0x2002, 0, 0, 0, 0, 0) == 0x5678);

	/* Translation Manager (K6-3) */
	memset(mem, 0xAA, sizeof mem);
	CHECK("cannot open", run("CanDocBeOpened", BASE, 0, 0, BASE, BASE + 64, BASE + 80) == ERR(-3030) && be16(BASE + 64) == 0);
	CHECK("no native types", run("GetFileTypesThatAppCanNativelyOpen", 0, 0, BASE + 68, 0, 0, 0) == ERR(-3030) && be32(BASE + 68) == 0);
	put32(mem, 0x54455854);
	put32(mem + 4, 0x50494354);
	put16(mem + 100, 8);
	CHECK("extended list is the original", run("ExtendFileTypeList", BASE, 2, BASE + 200, BASE + 100, 0, 0) == 0 &&
		be16(BASE + 100) == 2 && be32(BASE + 200) == 0x54455854 && be32(BASE + 204) == 0x50494354);
	put16(mem + 100, 1);
	CHECK("extended list cut to the room", run("ExtendFileTypeList", BASE, 2, BASE + 300, BASE + 100, 0, 0) == 0 && be16(BASE + 100) == 1);
	CHECK("no translation to run", run("TranslateFile", BASE, BASE, BASE, 0, 0, 0) == ERR(-3030) &&
		run("UpdateTranslationProgress", 1, 50, BASE + 120, 0, 0, 0) == ERR(-50) && mem[120] == 0 &&
		run("SetTranslationAdvertisement", 1, 0, 0, 0, 0, 0) == ERR(-50));

	/* QuickDraw, printing, cursors */
	run("ScreenRes", BASE + 140, BASE + 142, 0, 0, 0, 0);
	CHECK("72 dpi", be16(BASE + 140) == 72 && be16(BASE + 142) == 72);
	CHECK("print dialog not confirmed (K6-4)", run("PrDlgMain", BASE, BASE, 0, 0, 0, 0) == 0);
	put32(mem + 0x100, BASE + 0x200);
	run("RotateCursor", 33, 0, 0, 0, 0, 0);
	CHECK("no step", call_count == 0);
	run("RotateCursor", 64, 0, 0, 0, 0, 0);
	CHECK("watch at a step (K6-5)", call_count == 2 && called[0] == 1 && first_arg[0] == 4 && called[1] == 2 && first_arg[1] == BASE + 0x200);
	run("SpinCursor", 0, 0, 0, 0, 0, 0);
	run("SpinCursor", 16, 0, 0, 0, 0, 0);
	CHECK("half a step", call_count == 0);
	run("SpinCursor", 16, 0, 0, 0, 0, 0);
	CHECK("a step of 32", call_count == 2);
	run("Hide_Cursor", 0, 0, 0, 0, 0, 0);
	CHECK("hide", call_count == 1 && called[0] == 3);
	run("Show_Cursor", 0, 0, 0, 0, 0, 0);
	CHECK("hidden kind only shows", call_count == 1 && called[0] == 4);
	run("Show_Cursor", 2, 0, 0, 0, 0, 0);
	CHECK("cross cursor then show", call_count == 3 && called[0] == 1 && first_arg[0] == 2 && called[1] == 2 && called[2] == 4);

	/* Sound components and Help Manager (K6-6, K6-7) */
	CHECK("no audio component", run("AudioGetVolume", 1, 0, BASE, 0, 0, 0) == 0x80008001u);
	CHECK("balloons off", run("HMShowMenuBalloon", 1, 128, 0, 0, 0, 0) == ERR(-850));
	put32(mem + 0x40, 0x11111111);
	CHECK("no balloon picture", run("HMBalloonPict", BASE, BASE + 0x40, 0, 0, 0, 0) == ERR(-850) && be32(BASE + 0x40) == 0);
	CHECK("no help message", run("HMExtractHelpMsg", 0, 0, 0, 0, BASE, 0) == ERR(-192) && run("HMGetIndHelpMsg", 0, 0, 0, 0, BASE, 0) == ERR(-192));
	CHECK("templates scanned", run("HMScanTemplateItems", 128, 0, 0, 0, 0, 0) == 0);
	CHECK("edition pack", run("InitEditionPack", 0, 0, 0, 0, 0, 0) == ERR(-450));

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
