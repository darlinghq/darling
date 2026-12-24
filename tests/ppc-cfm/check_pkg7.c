/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 7 (the Display Manager calls Carbon does not have) through the bridge table, with a fake of guest
   memory and of Darling's Carbon. The GUESS ids are rows of cfm_pkg7_GUESS.tsv. */
#include "cfm_pkg7.h"
#include "cfm_test.h"

#include <string.h>

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg7_rows.inc"
	{ NULL, NULL, NULL },
};

enum { BASE = 0x20000u, SIZE = 0x100, CODE = 0x7000u };

static uint8_t mem[SIZE];
static uint32_t seen_state, seen_resume;
static unsigned calls;

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < BASE || length > SIZE || address - BASE > SIZE - length)
		return NULL;
	return mem + (address - BASE);
}

static int carbon_of(void *ctx, const char *name, uint32_t *address)
{
	(void)ctx;
	*address = CODE;
	return strcmp(name, "_DMConfigureSuspension") == 0;
}

static uint32_t call_fake(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	(void)code;
	seen_state = args[0];
	seen_resume = args[1];
	calls++;
	/* paramErr for a state that is not one, as a 16-bit result whose upper half is not set */
	return args[0] == 0xBAD ? 0xFFCEu : 0;
}

static const struct cfm_toolbox_source tb = { .carbon = carbon_of };
static const struct cfm_bridge_env env = { .guest = guest, .call = call_fake, .tb = &tb };

static uint32_t run(const char *library, const char *name, uint32_t a0)
{
	uint32_t args[CFM_BRIDGE_ARGS] = { a0 }, result = 0x55;
	const struct cfm_bridge_routine *r = cfm_bridge_find(library, name);

	CHECK(name, r != NULL && r->fn(&env, args, &result) == NULL);
	return result;
}

int main(void)
{
	unsigned i;

	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	/* the notification calls are Carbon's: no row stands in for them */
	CHECK("notify is Carbon's", cfm_bridge_find("DisplayLib", "DMRegisterNotifyProc") == NULL &&
		cfm_bridge_find("InterfaceLib", "DMRegisterNotifyProc") == NULL);

	CHECK("suspend (K7-1)", run("DisplayLib", "DMSuspendConfigure", 0x1234) == 0 && seen_state == 0x1234 && seen_resume == 0);
	CHECK("resume", run("InterfaceLib", "DMResumeConfigure", 0x1234) == 0 && seen_resume == 1 && calls == 2);
	CHECK("OSErr sign-extended", run("DisplayLib", "DMSuspendConfigure", 0xBAD) == (uint32_t)-50);

	memset(mem, 0xAA, sizeof mem);
	CHECK("no A5 world (K7-2)", run("DisplayLib", "DMGetDisplayMgrA5World", BASE) == 0 && mem[0] == 0 && mem[3] == 0 && mem[4] == 0xAA);
	CHECK("no pointer", run("DisplayLib", "DMGetDisplayMgrA5World", 0) == (uint32_t)-50);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
