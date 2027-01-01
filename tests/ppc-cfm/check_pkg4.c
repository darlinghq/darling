/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 4 (File Manager, Desktop Manager, Resource Manager) through the bridge table. */
#include <string.h>

#include "cfm_pkg4.h"
#include "cfm_test.h"
#include "cfm_upp.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg4_rows.inc"
	{ NULL, NULL, NULL },
};

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 1024, PB = GUEST_BASE, NAME_AT = GUEST_BASE + 0x100, OUT = GUEST_BASE + 0x200,
	DONE_PROC = 0x30000, CARBON_BASE = 0x40000 };

static uint8_t memory[GUEST_SIZE];
static const char *carbon_name[64];
static unsigned carbon_count;
static const char *last_call;      /* the Carbon routine called last */
static uint32_t last_arg;
static int completions;
static uint16_t seen_in_completion; /* ioResult when the completion routine ran */
static uint16_t answer;            /* what the fake Carbon routine returns */

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

static int carbon(void *ctx, const char *name, uint32_t *address)
{
	(void)ctx;
	carbon_name[carbon_count] = name;
	*address = CARBON_BASE + carbon_count++;
	return 1;
}

static uint32_t invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	if (code == DONE_PROC) {
		completions++;
		seen_in_completion = (uint16_t)(memory[16] << 8 | memory[17]);
		last_arg = args[0];
		return 0;
	}
	last_call = carbon_name[code - CARBON_BASE];
	last_arg = args[0];
	if (strcmp(last_call, "NewHandleClear") == 0)
		return 0x55660000u;
	return (uint32_t)(int32_t)(int16_t)answer;
}

static uint32_t application_name(void *ctx)
{
	(void)ctx;
	return NAME_AT;
}

static struct cfm_toolbox_source tb = { .carbon = carbon, .application_name = application_name };
static struct cfm_upp_entry done_entry = { 0, DONE_PROC };
static struct cfm_upp upp = { .lock = PTHREAD_MUTEX_INITIALIZER, .entries = &done_entry, .count = 1 };

/* r3 of the routine with the arguments; 0xDEADBEEF if it refuses */
static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	struct cfm_bridge_env env = { .guest = guest, .tb = &tb, .call = invoke, .upp = &upp };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2 }, result = a0;

	last_call = NULL;
	if (r == NULL || r->fn == NULL || r->fn(&env, args, &result) != NULL)
		return 0xDEADBEEFu;
	return result;
}

static void block(uint32_t completion)
{
	memset(memory, 0, 64);
	memory[13] = (uint8_t)(completion >> 16);
	memory[14] = (uint8_t)(completion >> 8);
	memory[15] = (uint8_t)completion;
}

static uint16_t be16(uint32_t address)
{
	return (uint16_t)(memory[address - GUEST_BASE] << 8 | memory[address - GUEST_BASE + 1]);
}

static uint32_t be32(uint32_t address)
{
	return (uint32_t)be16(address) << 16 | be16(address + 2);
}

static void behaviour(void)
{
	/* the Async form runs the Carbon Sync call, stores the result and then calls the completion routine with the block */
	answer = (uint16_t)-51;
	block(DONE_PROC);
	CHECK("PBDTGetIconAsync: rfNumErr", (int32_t)call("PBDTGetIconAsync", PB, 0, 0) == -51);
	CHECK("ioResult holds it", be16(PB + 16) == (uint16_t)-51);
	CHECK("completion ran once, after ioResult was set", completions == 1 && seen_in_completion == (uint16_t)-51 && last_arg == PB);
	block(0);
	answer = (uint16_t)-4;
	CHECK("PBUnShareAsync without completion", (int32_t)call("PBUnShareAsync", PB, 0, 0) == -4 && completions == 1);
	CHECK("... runs Carbon's PBUnshareSync", last_call != NULL && strcmp(last_call, "PBUnshareSync") == 0);
	block(DONE_PROC);
	CHECK("PBDTCloseDownAsync runs PBDTCloseDown", (int32_t)call("PBDTCloseDownAsync", PB, 0, 0) == -4 && completions == 2);
	CHECK("a NIL block is paramErr and calls nothing", (int32_t)call("PBDTFlushAsync", 0, 0, 0) == -50 && last_call == NULL && completions == 2);
	answer = (uint16_t)-58;
	block(DONE_PROC);
	CHECK("PBDTGetPathSync: the Carbon call, no completion", (int32_t)call("PBDTGetPathSync", PB, 0, 0) == -58 && completions == 2
		&& strcmp(last_call, "PBDTGetPath") == 0);
	/* the classic layer's calls: this build links the stub */
	CHECK("PBEjectSync goes to the classic layer", call("PBEjectSync", PB, 0, 0) == 0xDEADBEEFu);

	/* Resource Manager */
	answer = 2;
	CHECK("InitResources answers LMGetSysMap", call("InitResources", 0, 0, 0) == 2 && strcmp(last_call, "LMGetSysMap") == 0);
	call("RsrcZoneInit", 0, 0, 0);
	CHECK("RsrcZoneInit clears ResError", strcmp(last_call, "LMSetResErr") == 0 && last_arg == 0);

	/* GetAppParms: name, current resource file, a handle that is made once */
	memcpy(memory + (NAME_AT - GUEST_BASE), "\003Abc", 4);
	answer = 7;
	call("GetAppParms", OUT, OUT + 0x40, OUT + 0x48);
	CHECK("apName", memcmp(memory + (OUT - GUEST_BASE), "\003Abc", 4) == 0);
	CHECK("apRefNum", be16(OUT + 0x40) == 7);
	CHECK("apParam is the new handle", be32(OUT + 0x48) == 0x55660000u);
	call("GetAppParms", OUT, OUT + 0x40, OUT + 0x4C);
	CHECK("the same handle again, without a second allocation", be32(OUT + 0x4C) == 0x55660000u && strcmp(last_call, "CurResFile") == 0);
}

int main(void)
{
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	behaviour();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
