/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the classic-Toolbox fixture (fixture_toolbox.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c): an
   InterfaceLib application that calls the Menu, Window, File, Desk and Standard File managers' classic routines, which
   resolve to the bridge routines of cfm_bridge.c and cfm_toolbox.c. A fake of Darling's Carbon records every call a
   routine makes to it, from guest memory as the guest left it, and answers with values of its own, so that the results the
   application reads back are the ones the Inside Macintosh contracts give. Usage:
   test_pef_toolbox [--gate <cfm_call.s>] [--mutate=skip-inval|shift-rect|skip-get-file|vref-out]
   With --gate the same run goes through the launcher's real call thunk (cfm_call.s) and the gate of cfm_gate.c, whose entry and
   thunks are PowerPC code in guest memory, as the bridge routines of the real process are reached (SKIP without the ppc toolchain's as).
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_toolbox.h"
#include "pefrun.h"
#include "pefthunk.h"

enum {
	INSN_NOP = 0x60000000,
	INSN_ADDI_R3_R2_SHIFTED = 0x38620000u | (FXT_RECT_AT + 4),
	INSN_ADDI_R4_R2_VREF_PAD = 0x38820000u | (FXT_OUT_AT + FXT_AT_VREF + 2),
	MAX_CALLS = 16,
	CODE_BASE = 0x70000000u,
	PORT = 0x0BADF00Du, WINDOW = 0x0C0FFEE0u, SCRATCH = 0x30080000u, VREF = 0xFFFD,  /* a volume reference number is negative */
};

static int checks, failures, mutate_skip_inval, mutate_shift_rect, mutate_skip_get_file, mutate_vref_out;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: toolbox: %s\n", name); \
	else { printf("FAIL: toolbox: %s\n", name); failures++; } \
} while (0)

/* The Carbon routines the fake has, by the code address it gives out: CODE_BASE + 16 * index */
static const char *const carbon_names[] = { "EnableMenuItem", "DisableMenuItem", "CheckMenuItem", "CountMenuItems",
	"GetWindowFromPort", "InvalWindowRect", "ValidWindowRect", "PBGetFCBInfoSync" };
enum { C_ENABLE, C_DISABLE, C_CHECK, C_COUNT, C_WINDOW, C_INVAL, C_VALID, C_PB };

static struct { uint32_t code, args[3]; uint8_t refnum_seen[2], indx_seen[2]; } calls_log[MAX_CALLS];
static unsigned calls_logged;

static uint32_t fake_port(void *ctx)
{
	(void)ctx;
	return PORT;
}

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
	(void)ctx;
	if (calls_logged < MAX_CALLS) {
		calls_log[calls_logged].code = code;
		memcpy(calls_log[calls_logged].args, args, sizeof calls_log[0].args);
		if (code == CODE_BASE + 16 * C_PB) {
			memcpy(calls_log[calls_logged].refnum_seen, pefrun_host(args[0]) + 24, 2);
			memcpy(calls_log[calls_logged].indx_seen, pefrun_host(args[0]) + 28, 2);
		}
	}
	calls_logged++;
	if (code == CODE_BASE + 16 * C_COUNT)
		return 0xFFFF0004u;  /* a short: only the low half is the count */
	if (code == CODE_BASE + 16 * C_WINDOW)
		return WINDOW;
	if (code == CODE_BASE + 16 * C_PB) {
		pefrun_host(args[0])[52] = (uint8_t)(VREF >> 8);  /* ioFCBVRefNum, a short at 52 */
		pefrun_host(args[0])[53] = (uint8_t)VREF;
		return 0xABCD0000u;  /* noErr, and garbage above the short */
	}
	return 0;
}

static int logged(unsigned n, unsigned routine, uint32_t a0, uint32_t a1, uint32_t a2)
{
	return n < calls_logged && n < MAX_CALLS && calls_log[n].code == CODE_BASE + 16 * routine && calls_log[n].args[0] == a0
		&& calls_log[n].args[1] == a1 && calls_log[n].args[2] == a2;
}

/* What the application reads back: the count (0xFFFF0004 is the short 4), the zero OpenDeskAcc answers, GetVRefNum's noErr, the
   volume stored big endian with the two bytes after it untouched, and both replies zeroed, the user cancelled, and the guard bytes after them untouched */
static void expected_results(uint8_t out[FXT_OUT_LEN])
{
	memset(out, 0, FXT_OUT_LEN);
	out[FXT_AT_COUNT + 3] = 4;
	out[FXT_AT_VREF] = (uint8_t)(VREF >> 8);
	out[FXT_AT_VREF + 1] = (uint8_t)VREF;
	out[FXT_AT_VREF + 2] = 0x77;
	out[FXT_AT_VREF + 3] = 0x77;
	memset(out + FXT_AT_REPLY1 + FXT_REPLY_LEN, 0xEE, FXT_AT_REPLY2 - FXT_AT_REPLY1 - FXT_REPLY_LEN);  /* guard bytes */
	memset(out + FXT_AT_REPLY2 + FXT_REPLY_LEN, 0xEE, FXT_OUT_LEN - FXT_AT_REPLY2 - FXT_REPLY_LEN);
}

static void run(const char *call_s)
{
	static const char *const order[] = { "EnableItem", "DisableItem", "CheckItem", "CountMItems", "InvalRect", "ValidRect",
		"OpenDeskAcc", "StandardGetFile", "StandardPutFile", "GetVRefNum" };
	static const struct cfm_qd_source qd = { NULL, fake_port, NULL, NULL, NULL };
	static const struct cfm_toolbox_source tb = { NULL, fake_carbon, fake_scratch, NULL, NULL };
	struct cfm_bridge_env env;
	struct cfm_host th;
	struct cfm_gate gate;
	const struct cfm_host *host = pefrun_cfm_host();
	uint32_t dispatch;
	int rc;
	uint8_t b[FXT_MAX], want[FXT_OUT_LEN];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu, code, toc;
	size_t len = fx_toolbox(b);
	enum cfm_status st;
	char msg[200];
	unsigned i;
	int in_order = 1;

	if (len == 0) {
		printf("the fixture does not fit\n");
		exit(2);
	}
	memset(&env, 0, sizeof env);
	env.qd = &qd;
	env.tb = &tb;
	env.call = fake_call;
	if (call_s != NULL && (rc = pefthunk_assemble(call_s, -1)) != 1) {
		if (rc == 0) {
			printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory)\n");
			exit(77);
		}
		printf("the assembler failed on %s or its text is not %d words\n", call_s, PEFTHUNK_WORDS);
		exit(2);
	}
	pefrun_reset();
	if (call_s != NULL) {
		if (!pefthunk_host(&th) || !pefrun_use_gate(&th, &gate, &env, &dispatch)) {
			printf("cannot set up the guest\n");
			exit(2);
		}
		host = &th;
	} else
		pefrun_set_bridge_env(&env);
	calls_logged = 0;
	st = cfm_prepare(b, len, host, &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves InterfaceLib's ten Toolbox names and StdCLib's write", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	code = pefrun_be32(pefrun_host(f.entries.main.address));
	toc = pefrun_be32(pefrun_host(f.entries.main.address) + 4);
	if (mutate_skip_inval)  /* the bctrl of the InvalRect call becomes a nop */
		pefrun_patch(code + 4 * fxt_bctrl[4], INSN_NOP);
	if (mutate_shift_rect)  /* InvalRect gets a pointer 4 bytes into the rectangle */
		pefrun_patch(code + 4 * fxt_arg_rect, INSN_ADDI_R3_R2_SHIFTED);
	if (mutate_skip_get_file)  /* StandardGetFile never runs: its reply keeps the application's bytes */
		pefrun_patch(code + 4 * fxt_bctrl[7], INSN_NOP);
	if (mutate_vref_out)  /* GetVRefNum is given the two bytes after the short */
		pefrun_patch(code + 4 * fxt_arg_vref_out, INSN_ADDI_R4_R2_VREF_PAD);
	CHECK("cfm_run succeeds", cfm_run(&f, host, 0, &result, &err) == CFM_OK);
	CHECK("main returned 0: write returned 208 and r2 came back", result == 0);
	CHECK("one guest call, which ran and came back", pefrun.call_count == 1 && pefrun.calls[0].returned);
	CHECK("r2 and r1 as they were", pefrun.calls[0].r2 == pefrun.calls[0].r2_in && pefrun.calls[0].r1 == pefrun.calls[0].r1_in);

	if (call_s != NULL)
		CHECK("the gate's entry was written first, so the routines were reached through its thunks", gate.entry != 0
			&& pefrun.flush_count > 0 && gate.entry == pefrun.flushes[0].address);
	CHECK("ten bridge routines were called", pefrun.bridge_call_count == 10);
	for (i = 0; i < pefrun.bridge_call_count && i < 10; i++)
		in_order = in_order && strcmp(pefrun.bridge_calls[i]->name, order[i]) == 0;
	CHECK("in the order of the application's calls", in_order);

	CHECK("EnableItem, DisableItem and CheckItem reached their Carbon routines with the menu, the item and the mark",
		logged(0, C_ENABLE, FXT_MENU, 3, 0) && logged(1, C_DISABLE, FXT_MENU, 5, 0) && logged(2, C_CHECK, FXT_MENU, 2, 1));
	CHECK("CountMItems asked CountMenuItems", logged(3, C_COUNT, FXT_MENU, 0, 0));
	CHECK("InvalWindowRect got the window of the current port and the application's rectangle",
		logged(4, C_WINDOW, PORT, 0, 0) && logged(5, C_INVAL, WINDOW, toc + FXT_RECT_AT, 0));
	CHECK("ValidWindowRect the same", logged(6, C_WINDOW, PORT, 0, 0) && logged(7, C_VALID, WINDOW, toc + FXT_RECT_AT, 0));
	CHECK("PBGetFCBInfoSync got a parameter block with the application's file reference number and ioFCBIndx 0",
		logged(8, C_PB, SCRATCH, 0, 0) && calls_log[8].refnum_seen[0] == 0 && calls_log[8].refnum_seen[1] == FXT_REFNUM
		&& calls_log[8].indx_seen[0] == 0 && calls_log[8].indx_seen[1] == 0);
	CHECK("and nothing else reached Carbon", calls_logged == 9);

	expected_results(want);
	CHECK("the application read back 208 bytes", pefrun.out_len == FXT_OUT_LEN);
	for (i = 0; i < FXT_OUT_LEN && i < pefrun.out_len && pefrun.out[i] == want[i]; i++)
		;
	if (i < FXT_OUT_LEN)
		printf("  first difference at result byte %u: got %02x, want %02x\n", i, i < pefrun.out_len ? pefrun.out[i] : 0, want[i]);
	CHECK("the results the application read back are the Inside Macintosh contracts' (count, desk, volume, cancelled replies)",
		pefrun.out_len == FXT_OUT_LEN && memcmp(pefrun.out, want, FXT_OUT_LEN) == 0);
}

int main(int argc, char **argv)
{
	int i;
	const char *call_s = NULL;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--gate") == 0 && i + 1 < argc)
			call_s = argv[++i];
		else if (strcmp(argv[i], "--mutate=skip-inval") == 0)
			mutate_skip_inval = 1;
		else if (strcmp(argv[i], "--mutate=shift-rect") == 0)
			mutate_shift_rect = 1;
		else if (strcmp(argv[i], "--mutate=skip-get-file") == 0)
			mutate_skip_get_file = 1;
		else if (strcmp(argv[i], "--mutate=vref-out") == 0)
			mutate_vref_out = 1;
		else {
			fprintf(stderr, "usage: test_pef_toolbox [--gate <cfm_call.s>] [--mutate=skip-inval|shift-rect|skip-get-file|vref-out]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_toolbox: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run(call_s);
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
