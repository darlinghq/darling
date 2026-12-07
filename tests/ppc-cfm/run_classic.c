/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the classic-init fixture (fixture_classic.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c):
   an InterfaceLib application whose first calls are InitGraf and its siblings, which resolve to the bridge
   routines of cfm_bridge.c. A fake of Darling's QuickDraw state supplies the values, so that every field of the
   QuickDraw globals the application reads back is distinct. Usage:
   test_pef_classic [--mutate=shift-thePort|skip-init-cursor|nil-thePort]
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_classic.h"
#include "pefrun.h"

enum { INSN_ADDI_R3_R2_SHIFTED = 0x38620000u | (FXC_THEPORT_AT - 4), INSN_NOP = 0x60000000, INSN_LI_R3_0 = 0x38600000 };

static int checks, failures, mutate_shift, mutate_skip_cursor, mutate_nil;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: classic-init: %s\n", name); \
	else { printf("FAIL: classic-init: %s\n", name); failures++; } \
} while (0)

/* The values of the fake QuickDraw, each distinct: pattern n is 0x10n0 + byte index, the arrow 0x70 + index and so on */
#define THE_PORT 0x0BADF00Du

static unsigned cursor_calls;

static uint32_t fake_port(void *ctx)
{
	(void)ctx;
	return THE_PORT;
}

static void fake_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < CFM_QD_PATTERN_SIZE; i++)
		out[i] = (uint8_t)(0x10 * (1 + (unsigned)which) + i);
}

static void fake_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < CFM_QD_CURSOR_SIZE; i++)
		out[i] = (uint8_t)(0x70 + i);
}

static void fake_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < CFM_QD_BITMAP_SIZE; i++)
		out[i] = (uint8_t)(0xB0 + i);
}

static void fake_init_cursor(void *ctx)
{
	(void)ctx;
	cursor_calls++;
}

/* The record the application must read back, from Inside Macintosh: Imaging With QuickDraw, Table 2-1 and the
   description of InitGraf: 76 bytes of privates (untouched, so 0), then below thePort, which is the last 4 bytes:
   white -8, black -16, gray -24, ltGray -32, dkGray -40, arrow -108, screenBits -122, randSeed -126. Written out
   from those distances, in the order white, black, gray, ltGray, dkGray, which are patterns 0 to 4 of the fake. */
static void expected_record(uint8_t rec[FXC_QD_LEN])
{
	enum { THEPORT = 202 };
	unsigned i, p;

	memset(rec, 0, FXC_QD_LEN);
	rec[THEPORT] = 0x0B; rec[THEPORT + 1] = 0xAD; rec[THEPORT + 2] = 0xF0; rec[THEPORT + 3] = 0x0D;  /* THE_PORT */
	for (p = 0; p < 5; p++)
		for (i = 0; i < 8; i++)
			rec[THEPORT - 8 * (p + 1) + i] = (uint8_t)(0x10 * (1 + p) + i);
	for (i = 0; i < 68; i++)
		rec[THEPORT - 108 + i] = (uint8_t)(0x70 + i);
	for (i = 0; i < 14; i++)
		rec[THEPORT - 122 + i] = (uint8_t)(0xB0 + i);
	rec[THEPORT - 126 + 3] = 1;
}

static void show_output(void)
{
	size_t i;

	printf("  guest wrote %zu bytes:", pefrun.out_len);
	for (i = 0; i < pefrun.out_len && i < 24; i++)
		printf(" %02x", pefrun.out[i]);
	printf(" ...\n");
}

static void run(void)
{
	static const char *const order[] = { "InitGraf", "InitFonts", "InitWindows", "InitMenus", "InitDialogs",
		"MaxApplZone", "InitCursor" };
	static const struct cfm_qd_source qd = { NULL, fake_port, fake_pattern, fake_arrow, fake_bits };
	uint32_t the_port_at = 0;
	struct cfm_bridge_env env = { NULL, NULL, &qd, fake_init_cursor, NULL, NULL, NULL, &the_port_at, NULL };
	uint8_t b[FXC_MAX], want[FXC_QD_LEN];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu, code;
	size_t len = fx_classic_init(b);
	enum cfm_status st;
	char msg[200];
	unsigned i;
	int in_order = 1;

	if (len == 0) {
		printf("the fixture does not fit\n");
		exit(2);
	}
	pefrun_reset();
	pefrun_set_bridge_env(&env);
	cursor_calls = 0;
	st = cfm_prepare(b, len, pefrun_cfm_host(), &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves InterfaceLib's seven Toolbox names and StdCLib's write", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	code = pefrun_be32(pefrun_host(f.entries.main.address));
	if (mutate_shift)  /* InitGraf gets a pointer 4 bytes lower: every field lands 4 bytes early */
		pefrun_patch(code + 4 * FXC_INITGRAF_ADDI, INSN_ADDI_R3_R2_SHIFTED);
	if (mutate_nil)  /* InitGraf gets NIL: the routine refuses, which stops the guest with its message */
		pefrun_patch(code + 4 * FXC_INITGRAF_ADDI, INSN_LI_R3_0);
	if (mutate_skip_cursor)  /* the bctrl of the InitCursor call becomes a nop */
		pefrun_patch(code + 4 * FXC_INITCURSOR_BCTRL, INSN_NOP);
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	show_output();
	CHECK("main returned 0: write returned 206 and r2 came back", result == 0);
	CHECK("one guest call, which ran and came back", pefrun.call_count == 1 && pefrun.calls[0].returned);
	CHECK("r2 and r1 as they were", pefrun.calls[0].r2 == pefrun.calls[0].r2_in
		&& pefrun.calls[0].r1 == pefrun.calls[0].r1_in);

	CHECK("seven bridge routines were called", pefrun.bridge_call_count == 7);
	for (i = 0; i < pefrun.bridge_call_count && i < 7; i++)
		in_order = in_order && strcmp(pefrun.bridge_calls[i]->name, order[i]) == 0;
	CHECK("in the order of the initialization sequence", in_order);
	CHECK("InitDialogs got a NIL resume procedure", pefrun.bridge_call_count == 7 && pefrun.bridge_args[4] == 0);
	CHECK("InitCursor reached Darling's InitCursor once", cursor_calls == 1);

	expected_record(want);
	CHECK("the application read back 206 bytes", pefrun.out_len == FXC_QD_LEN);
	CHECK("whose fields are those of Table 2-1 at their documented distances below thePort",
		pefrun.out_len == FXC_QD_LEN && memcmp(pefrun.out, want, FXC_QD_LEN) == 0);
}

int main(int argc, char **argv)
{
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=shift-thePort") == 0)
			mutate_shift = 1;
		else if (strcmp(argv[i], "--mutate=skip-init-cursor") == 0)
			mutate_skip_cursor = 1;
		else if (strcmp(argv[i], "--mutate=nil-thePort") == 0)
			mutate_nil = 1;
		else {
			fprintf(stderr, "usage: test_pef_classic [--mutate=shift-thePort|skip-init-cursor|nil-thePort]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_classic: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
