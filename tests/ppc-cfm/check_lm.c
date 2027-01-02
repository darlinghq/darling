/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The low-memory accessors of cfm_lm.c, on a fake low-memory block and a fake of Carbon */
#include "cfm_lm.h"
#include "classic_toolbox.h"

#include <stdio.h>
#include <string.h>

#define GUEST_BASE 0x10000000u

static const struct cfm_bridge_routine routines[] = {
#include "cfm_lm_rows.inc"
};

/* one slot of the fake block for every global that was asked for */
static struct { char name[32]; uint32_t size; uint8_t bytes[32]; } globals[256];
static unsigned global_count;
static uint8_t memory[64];
static char carbon_calls[256];
static int failures;

#define CHECK(what, condition) \
	do { if (!(condition)) { printf("FAIL: %s\n", what); failures++; } } while (0)

uint8_t *classic_tb_global(const struct classic_tb *tb, const char *name, uint32_t size)
{
	unsigned i;

	(void)tb;
	for (i = 0; i < global_count; i++)
		if (strcmp(globals[i].name, name) == 0)
			return globals[i].size == size ? globals[i].bytes : NULL;
	snprintf(globals[i].name, sizeof globals[i].name, "%s", name);
	globals[i].size = size;
	global_count++;
	return globals[i].bytes;
}

static int fake_carbon(void *ctx, const char *name, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result)
{
	size_t at = strlen(carbon_calls);

	(void)ctx;
	snprintf(carbon_calls + at, sizeof carbon_calls - at, "%s(%d) ", name, (int)(int32_t)args[0]);
	*result = 0;
	return 1;
}

void cfm_tb_classic_env(const struct cfm_bridge_env *env, struct classic_tb_env *out)
{
	(void)env;
	memset(out, 0, sizeof *out);
	out->carbon = fake_carbon;
}

static uint8_t *guest(void *ctx, uint32_t address, uint32_t size)
{
	(void)ctx;
	return address >= GUEST_BASE && address - GUEST_BASE + size <= sizeof memory ? memory + (address - GUEST_BASE) : NULL;
}

static uint32_t call(const char *name, uint32_t a0)
{
	static struct classic_tb *const tb = (struct classic_tb *)memory;
	struct cfm_bridge_env env = { .classic = tb, .guest = guest };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0 }, result = 0xDEADBEEFu;
	unsigned i;

	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		if (strcmp(routines[i].name, name) == 0) {
			const char *why = routines[i].fn(&env, args, &result);
			CHECK(name, why == NULL);
			return result;
		}
	CHECK(name, !"served");
	return result;
}

int main(void)
{
	unsigned i, j;

	for (i = 0; i < sizeof routines / sizeof routines[0]; i++)
		for (j = 0; j < i; j++)
			CHECK(routines[i].name, strcmp(routines[i].name, routines[j].name) != 0);

	CHECK("zero at the start", call("LMGetResumeProc", 0) == 0);
	call("LMSetResumeProc", 0x12345678u);
	CHECK("a pointer is kept", call("LMGetResumeProc", 0) == 0x12345678u);
	CHECK("big endian in the block", memcmp(classic_tb_global(NULL, "ResumeProc", 4), "\x12\x34\x56\x78", 4) == 0);
	call("LMSetMenuList", 0x00ABCDE0u);
	CHECK("MenuList", call("LMGetMenuList", 0) == 0x00ABCDE0u);
	call("LMSetANumber", 0xFF80u);
	CHECK("a signed word is sign-extended", call("LMGetANumber", 0) == 0xFFFFFF80u);
	call("LMSetCrsrBusy", 0x101u);
	CHECK("a byte keeps the low byte", call("LMGetCrsrBusy", 0) == 1);
	CHECK("RawMouseLocation is the MouseLocation global", (call("LMSetRawMouseLocation", 0x00010002u), classic_tb_global(NULL, "MouseLocation", 4)[3] == 2));
	CHECK("MouseLocation is MouseLocation2", (call("LMSetMouseLocation", 0x00030004u), classic_tb_global(NULL, "MouseLocation2", 4)[3] == 4));

	call("LMSetTheMenu", 0x12345u);
	CHECK("LMSetTheMenu writes the low word", memcmp(classic_tb_global(NULL, "TheMenu", 2), "\x23\x45", 2) == 0);
	CHECK("LMGetVBLQueue is the address of the header", call("LMGetVBLQueue", 0) == (uint32_t)(uintptr_t)classic_tb_global(NULL, "VBLQueue", 10));

	call("LMSetDlgFont", 4);
	CHECK("LMSetDlgFont sets the dialog font", strcmp(carbon_calls, "SetDialogFont(4) ") == 0 && call("LMGetDlgFont", 0) == 4);
	carbon_calls[0] = 0;
	call("LMSetACount", 2);
	CHECK("a positive count is only kept", carbon_calls[0] == 0 && call("LMGetACount", 0) == 2);
	call("LMSetACount", 0xFFFFu);
	CHECK("-1 starts the stages over", strncmp(carbon_calls, "ResetAlertStage(", 16) == 0 && call("LMGetACount", 0) == 0xFFFFFFFFu);

	memcpy(memory, "\x01\x02\x03\x04\x05\x06\x07\x08", 8);
	call("LMSetDeskPattern", GUEST_BASE);
	call("LMGetDeskPattern", GUEST_BASE + 16);
	CHECK("a pattern is copied in and out", memcmp(memory + 16, memory, 8) == 0);
	call("LMSetApplScratch", GUEST_BASE);
	CHECK("ApplScratch is 12 bytes", memcmp(classic_tb_global(NULL, "ApplScratch", 12), memory, 8) == 0);
	call("LMSetGNEFilter", 0x5000u);
	CHECK("GNEFilter", call("LMGetGNEFilter", 0) == 0x5000u);

	printf("%u accessors, %d failures\n", (unsigned)(sizeof routines / sizeof routines[0]), failures);
	return failures != 0;
}
