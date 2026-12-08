/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the port fixture (fixture_port.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c): an application
   that reads its qd.thePort after InitGraf and after each call that changes the current port. A fake of Darling's
   QuickDraw keeps the current port, which InitCursor changes by itself (as Darling's own code does when a dialog call
   calls SetPort) and the port-changing calls set to a value of their own, so the application must read each of them
   in thePort. Usage: test_pef_port [--mutate=skip-init-cursor|no-refresh]
   skip-init-cursor removes the InitCursor call from the fixture; no-refresh sends the 4-byte stores of cfm_bridge_call's
   refresh to a scratch buffer, as if it did not run. Each ctest entry passes only if the check of thePort after the
   call that changed the port then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_port.h"
#include "pefrun.h"

enum { INSN_NOP = 0x60000000, INITIAL_PORT = 0x0BADF00D, CURSOR_PORT = 0x0C0FFEE0 };

static int checks, failures;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: port: %s\n", name); \
	else { printf("FAIL: port: %s\n", name); failures++; } \
} while (0)

/* The current port of the fake Darling, and what the port-changing calls were given */
static uint32_t current_port = INITIAL_PORT, gworld_device;
static unsigned cursor_calls, change_calls;

static uint32_t fake_port(void *ctx)
{
	(void)ctx;
	return current_port;
}

static void fake_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	(void)ctx; (void)which;
	memset(out, 0, CFM_QD_PATTERN_SIZE);
}

static void fake_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	(void)ctx;
	memset(out, 0, CFM_QD_CURSOR_SIZE);
}

static void fake_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	(void)ctx;
	memset(out, 0, CFM_QD_BITMAP_SIZE);
}

static void fake_init_cursor(void *ctx)
{
	(void)ctx;
	cursor_calls++;
	current_port = CURSOR_PORT;
}

static void fake_change_port(void *ctx, enum cfm_port_change how, uint32_t a, uint32_t b)
{
	(void)ctx;
	change_calls++;
	switch (how) {
	case CFM_PORT_SET_PORT: current_port = a; break;
	case CFM_PORT_SET_GWORLD: current_port = a; gworld_device = b; break;
	case CFM_PORT_SET_WINDOW_PORT:
	case CFM_PORT_SET_DIALOG_PORT:
		fprintf(stderr, "test_pef_port: the fixture does not call SetPortWindowPort or SetPortDialogPort\n");
		exit(2);
	}
}

/* The refresh asks for the 4 bytes of thePort; InitGraf asks for 130, so only the refresh is sent elsewhere */
static uint32_t the_port_at;
static int divert_refresh;

static uint8_t *guest_or_scratch(void *ctx, uint32_t address, uint32_t length)
{
	static uint8_t scratch[4];

	(void)ctx;
	if (divert_refresh && length == 4 && address == the_port_at)
		return scratch;
	return pefrun_host(address);
}

static void show_output(void)
{
	size_t i;

	printf("  guest wrote %zu bytes:", pefrun.out_len);
	for (i = 0; i < pefrun.out_len && i < FXP_LOG_LEN; i++)
		printf(" %02x", pefrun.out[i]);
	printf("\n");
}

static void run(int mutate_cursor, int mutate_refresh)
{
	static const char *const order[FXP_STEPS] = { "InitGraf", "InitCursor", "SetPort", "SetGWorld" };
	static const struct cfm_qd_source qd = { NULL, fake_port, fake_pattern, fake_arrow, fake_bits };
	struct cfm_bridge_env env = { .qd = &qd, .init_cursor = fake_init_cursor, .change_port = fake_change_port,
		.the_port_at = &the_port_at };
	/* what the application saw in thePort after each call, from the values above */
	const uint32_t want_log[FXP_STEPS] = { INITIAL_PORT, CURSOR_PORT, FXP_SET_PORT_ARG, FXP_SET_GWORLD_ARG };
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu, code;
	unsigned bctrl[FXP_STEPS], i;
	size_t len = fx_port(b, bctrl);
	enum cfm_status st;
	char msg[200];
	int in_order = 1, log_ok = 1;

	if (len == 0) {
		printf("the fixture does not fit\n");
		exit(2);
	}
	pefrun_reset();
	pefrun_set_bridge_env(&env);
	if (mutate_refresh) {
		divert_refresh = 1;
		env.guest = guest_or_scratch;
	}
	st = cfm_prepare(b, len, pefrun_cfm_host(), &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves the four calls from InterfaceLib and StdCLib's write", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	code = pefrun_be32(pefrun_host(f.entries.main.address));
	if (mutate_cursor)  /* the bctrl of the InitCursor call becomes a nop */
		pefrun_patch(code + 4 * bctrl[1], INSN_NOP);
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	show_output();
	CHECK("main returned 0: write returned 16 and r2 came back", result == 0);
	CHECK("four bridge routines were called", pefrun.bridge_call_count == FXP_STEPS - (unsigned)mutate_cursor);
	for (i = 0; i < pefrun.bridge_call_count && i < FXP_STEPS; i++)
		in_order = in_order && strcmp(pefrun.bridge_calls[i]->name, order[i + (i >= 1 ? (unsigned)mutate_cursor : 0)]) == 0;
	CHECK("in the order of the fixture", in_order);
	CHECK("InitCursor reached Darling's once", cursor_calls == (unsigned)!mutate_cursor);
	CHECK("the two port-changing calls reached Darling's", change_calls == 2);
	CHECK("SetGWorld passed its device", gworld_device == FXP_SET_GWORLD_DEVICE);
	CHECK("InitGraf recorded where the application's thePort is", the_port_at != 0);

	CHECK("the application read back 16 bytes", pefrun.out_len == FXP_LOG_LEN);
	for (i = 0; i < FXP_STEPS && pefrun.out_len == FXP_LOG_LEN; i++) {
		uint32_t got = pefrun_be32(pefrun.out + 4 * i);

		if (got != want_log[i]) {
			printf("  thePort after %s: 0x%08x, wanted 0x%08x\n", order[i], got, want_log[i]);
			log_ok = 0;
		}
	}
	CHECK("thePort was Darling's current port after InitGraf", pefrun.out_len == FXP_LOG_LEN
		&& pefrun_be32(pefrun.out) == want_log[0]);
	CHECK("and after InitCursor changed the port by itself", pefrun.out_len == FXP_LOG_LEN
		&& pefrun_be32(pefrun.out + 4) == want_log[1]);
	CHECK("and after SetPort", pefrun.out_len == FXP_LOG_LEN && pefrun_be32(pefrun.out + 8) == want_log[2]);
	CHECK("and after SetGWorld", pefrun.out_len == FXP_LOG_LEN && pefrun_be32(pefrun.out + 12) == want_log[3]);
	CHECK("so the whole log is Darling's current port at each call", pefrun.out_len == FXP_LOG_LEN && log_ok);
}

int main(int argc, char **argv)
{
	int i, mutate_cursor = 0, mutate_refresh = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=skip-init-cursor") == 0)
			mutate_cursor = 1;
		else if (strcmp(argv[i], "--mutate=no-refresh") == 0)
			mutate_refresh = 1;
		else {
			fprintf(stderr, "usage: test_pef_port [--mutate=skip-init-cursor|no-refresh]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_port: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run(mutate_cursor, mutate_refresh);
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
