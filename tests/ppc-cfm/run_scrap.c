/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the Scrap Manager fixture (fixture_scrap.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c): an InterfaceLib
   application that calls ZeroScrap, PutScrap, GetScrap, SystemEdit and Delay, which resolve to the bridge routines of cfm_bridge.c and
   cfm_toolbox.c. A fake of Darling's Carbon keeps one scrap flavor, records every call a routine makes to it, from guest memory as the
   guest left it, and answers as the Scrap Manager and Memory Manager do, so that the results the application reads back are the Inside
   Macintosh contracts' (the length, noTypeErr for a type the scrap lacks, the data in the handle's block). Usage:
   test_pef_scrap [--mutate=skip-put|offset-out|skip-delay]
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* the fixtures' builders that this driver does not use */
#include "fixture_scrap.h"
#include "pefrun.h"

enum {
	INSN_NOP = 0x60000000,
	INSN_ADDI_R5_R2_SHIFTED = 0x38A20000u | (FXS_OUT_AT + FXS_AT_OFFSET + 4),
	MAX_CALLS = 16,
	CODE_BASE = 0x70000000u,
	SCRAP_REF = 0x5C5C0001u, SCRATCH = 0x30080000u, TICKS = 0x1234,
};
#define NO_TYPE_ERR 0xFFFFFF9Au

static int checks, failures, mutate_skip_put, mutate_offset_out, mutate_skip_delay;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: scrap: %s\n", name); \
	else { printf("FAIL: scrap: %s\n", name); failures++; } \
} while (0)

static const char *const carbon_names[] = { "GetCurrentScrap", "ClearCurrentScrap", "PutScrapFlavor", "GetScrapFlavorSize",
	"GetScrapFlavorData", "SetHandleSize", "MemError", "TickCount" };
enum { C_CURRENT, C_CLEAR, C_PUT, C_SIZE, C_DATA, C_HSIZE, C_MEMERR, C_TICKS };

static struct { uint32_t code, args[5]; } calls_log[MAX_CALLS];
static unsigned calls_logged;
static uint32_t flavor_type, flavor_length;
static uint8_t flavor_data[16];

static int fake_carbon(void *ctx, const char *name, uint32_t *address)
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < sizeof carbon_names / sizeof carbon_names[0]; i++)
		if (strcmp(carbon_names[i], name) == 0) {
			*address = CODE_BASE + 16 * i;
			return 1;
		}
	return 0;
}

static uint32_t fake_scratch(void *ctx, uint32_t length)
{
	(void)ctx;
	memset(pefrun_host(SCRATCH), 0xEE, length);  /* a block that is not cleared by the routine shows */
	return SCRATCH;
}

static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t args[CFM_MM_REG_PARAMS])
{
	unsigned routine = (code - CODE_BASE) / 16;

	(void)ctx;
	if (calls_logged < MAX_CALLS) {
		calls_log[calls_logged].code = code;
		memcpy(calls_log[calls_logged].args, args, sizeof calls_log[0].args);
	}
	calls_logged++;
	switch (routine) {
	case C_CURRENT:
		pefrun_put32(pefrun_host(args[0]), SCRAP_REF);
		return 0;
	case C_CLEAR:
		flavor_type = flavor_length = 0;
		return 0;
	case C_PUT:
		flavor_type = args[1];
		flavor_length = args[3];
		memcpy(flavor_data, pefrun_host(args[4]), flavor_length);
		return 0;
	case C_SIZE:
		if (args[0] != SCRAP_REF || args[1] != flavor_type)
			return NO_TYPE_ERR;
		pefrun_put32(pefrun_host(args[2]), flavor_length);
		return 0;
	case C_DATA:
		memcpy(pefrun_host(args[3]), flavor_data, flavor_length);
		return 0;
	case C_MEMERR:
		return 0xABCD0000u;  /* noErr, and garbage above the short */
	case C_TICKS:
		return TICKS;
	default:
		return 0xDEAD0000u;
	}
}

static int logged(unsigned n, unsigned routine, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
	return n < calls_logged && n < MAX_CALLS && calls_log[n].code == CODE_BASE + 16 * routine && calls_log[n].args[0] == a0
		&& calls_log[n].args[1] == a1 && calls_log[n].args[2] == a2 && calls_log[n].args[3] == a3 && calls_log[n].args[4] == a4;
}

/* What the application reads back: ZeroScrap's and PutScrap's noErr, the length 5, the offset 0, noTypeErr for 'PICT', SystemEdit's
   FALSE, the ticks Delay stored, and "hello" in the handle's buffer with the rest of the 16 bytes untouched */
static void expected_results(uint8_t out[FXS_OUT_LEN])
{
	memset(out, 0, FXS_OUT_LEN);
	out[FXS_AT_LENGTH + 3] = 5;
	pefrun_put32(out + FXS_AT_PICT, NO_TYPE_ERR);
	pefrun_put32(out + FXS_AT_FINAL, TICKS);
	memcpy(out + FXS_AT_BUFFER, "hello", 5);
	memset(out + FXS_AT_BUFFER + 5, 0xEE, FXS_BUFFER_LEN - 5);
}

static void run(void)
{
	static const char *const order[] = { "ZeroScrap", "PutScrap", "GetScrap", "GetScrap", "SystemEdit", "Delay" };
	static const struct cfm_toolbox_source tb = { NULL, fake_carbon, fake_scratch, NULL, NULL };
	struct cfm_bridge_env env;
	uint8_t b[FXT_MAX], want[FXS_OUT_LEN];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu, code, toc;
	size_t len = fx_scrap(b);
	enum cfm_status st;
	char msg[200];
	unsigned i;
	int in_order = 1;

	if (len == 0) {
		printf("the fixture does not fit\n");
		exit(2);
	}
	memset(&env, 0, sizeof env);
	env.tb = &tb;
	env.call = fake_call;
	pefrun_reset();
	pefrun_set_bridge_env(&env);
	calls_logged = 0;
	flavor_type = flavor_length = 0;
	st = cfm_prepare(b, len, pefrun_cfm_host(), &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves InterfaceLib's five scrap, desk and delay names and StdCLib's write", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	code = pefrun_be32(pefrun_host(f.entries.main.address));
	toc = pefrun_be32(pefrun_host(f.entries.main.address) + 4);
	if (mutate_skip_put)  /* the bctrl of the PutScrap call becomes a nop */
		pefrun_patch(code + 4 * fxs_bctrl[1], INSN_NOP);
	if (mutate_offset_out)  /* GetScrap is given the offset variable's neighbour */
		pefrun_patch(code + 4 * fxs_arg_offset, INSN_ADDI_R5_R2_SHIFTED);
	if (mutate_skip_delay)  /* Delay never runs */
		pefrun_patch(code + 4 * fxs_bctrl[4], INSN_NOP);
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	CHECK("main returned 0: write returned 44 and r2 came back", result == 0);
	CHECK("six bridge routines were called", pefrun.bridge_call_count == 6);
	for (i = 0; i < pefrun.bridge_call_count && i < 6; i++)
		in_order = in_order && strcmp(pefrun.bridge_calls[i]->name, order[i]) == 0;
	CHECK("in the order of the application's calls", in_order);

	CHECK("ZeroScrap reached ClearCurrentScrap", logged(0, C_CLEAR, 0, 0, 0, 0, 0));
	CHECK("PutScrap asked the current scrap, then PutScrapFlavor for 5 bytes of the application's 'hello'",
		logged(1, C_CURRENT, SCRATCH, 0, 0, 0, 0) && logged(2, C_PUT, SCRAP_REF, FXS_TEXT, 0, 5, toc + FXS_HELLO_AT));
	CHECK("GetScrap asked the size, resized the handle, read MemError and had the data copied into the handle's block",
		logged(3, C_CURRENT, SCRATCH, 0, 0, 0, 0) && logged(4, C_SIZE, SCRAP_REF, FXS_TEXT, SCRATCH + 4, 0, 0)
		&& logged(5, C_HSIZE, toc + FXS_HANDLE_AT, 5, 0, 0, 0) && logged(6, C_MEMERR, 0, 0, 0, 0, 0)
		&& logged(7, C_DATA, SCRAP_REF, FXS_TEXT, SCRATCH + 4, toc + FXS_OUT_AT + FXS_AT_BUFFER, 0));
	CHECK("the second GetScrap, for 'PICT', stopped at the size", logged(8, C_CURRENT, SCRATCH, 0, 0, 0, 0)
		&& logged(9, C_SIZE, SCRAP_REF, FXS_PICT, SCRATCH + 4, 0, 0));
	CHECK("Delay asked TickCount, and nothing else reached Carbon", logged(10, C_TICKS, 0, 0, 0, 0, 0) && calls_logged == 11);

	expected_results(want);
	CHECK("the application read back 44 bytes", pefrun.out_len == FXS_OUT_LEN);
	for (i = 0; i < FXS_OUT_LEN && i < pefrun.out_len && pefrun.out[i] == want[i]; i++)
		;
	if (i < FXS_OUT_LEN)
		printf("  first difference at result byte %u: got %02x, want %02x\n", i, i < pefrun.out_len ? pefrun.out[i] : 0, want[i]);
	CHECK("the results the application read back are the Inside Macintosh contracts' (length, offset, noTypeErr, data, ticks)",
		pefrun.out_len == FXS_OUT_LEN && memcmp(pefrun.out, want, FXS_OUT_LEN) == 0);
}

int main(int argc, char **argv)
{
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=skip-put") == 0)
			mutate_skip_put = 1;
		else if (strcmp(argv[i], "--mutate=offset-out") == 0)
			mutate_offset_out = 1;
		else if (strcmp(argv[i], "--mutate=skip-delay") == 0)
			mutate_skip_delay = 1;
		else {
			fprintf(stderr, "usage: test_pef_scrap [--mutate=skip-put|offset-out|skip-delay]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_scrap: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
