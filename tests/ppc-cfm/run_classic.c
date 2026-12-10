/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the classic-init fixture (fixture_classic.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c):
   an InterfaceLib application whose first calls are InitGraf and its siblings, which resolve to the bridge
   routines of cfm_bridge.c. A fake of Darling's QuickDraw state supplies the values, so that every field of the
   QuickDraw globals the application reads back is distinct. Usage:
   test_pef_classic [--mutate=shift-thePort|skip-init-cursor|nil-thePort]
   test_pef_classic --gate <cfm_call.s> [--mutate=gate-no-bridge|gate-no-r11|gate-no-store-r3|gate-no-lr-save|gate-no-pop|gate-no-index]
   The first runs the core on the harness host, whose bridge routines are trap stubs. The second runs cfm_main as the real
   launcher does, with the call thunk of cfm_call.s and the gate of cfm_gate.c, whose entry and thunks are PowerPC code in guest
   memory and whose dispatch is a function of this process that the guest calls (the routine runs in the guest's own
   process, as it does in the PowerPC LaunchCFMApp); it needs the toolchain's assembler for the thunk (exit 77 without it).
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_gate.h"
#include "cfm_main.h"
#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_classic.h"
#include "pefrun.h"
#include "pefthunk.h"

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

static const char *const order[] = { "InitGraf", "InitFonts", "InitWindows", "InitMenus", "InitDialogs", "MaxApplZone",
	"InitCursor" };
static const struct cfm_qd_source qd = { NULL, fake_port, fake_pattern, fake_arrow, fake_bits };

static void run(void)
{
	uint32_t the_port_at = 0;
	struct cfm_bridge_env env = { .qd = &qd, .init_cursor = fake_init_cursor, .the_port_at = &the_port_at };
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

/* ---- the gate: the entry and the thunks are guest code, the dispatch is this process ---- */

static const struct { const char *name; unsigned word; int in_thunk; } gate_mutants[] = {
	{ "gate-no-r11", 11, 0 },      /* mr r3,r11: the dispatch would get the first argument as the routine number */
	{ "gate-no-store-r3", 3, 0 },  /* stw r3,56(r1): the first argument would be what the stack held */
	{ "gate-no-lr-save", 1, 0 },   /* stw r0,8(r1): the entry would return to what was in the frame */
	{ "gate-no-pop", 17, 0 },      /* addi r1,r1,96: the entry would reload LR from its own, empty frame */
	{ "gate-no-index", 0, 1 },     /* the thunk's li r11,index: r11 would be what the caller left */
};
static int gate_mutant = -1, gate_no_bridge;

/* A host flush that also applies the mutant: a word of the entry (the flush of CFM_GATE_ENTRY_WORDS words) or of a thunk (the
   flush of CFM_GATE_THUNK_WORDS) becomes a nop in guest memory, as a real flush has just made visible to the guest */
static void gate_flush(void *ctx, uint32_t address, uint32_t length)
{
	pefrun_cfm_host()->flush(ctx, address, length);
	if (gate_mutant >= 0 && length == 4u * (gate_mutants[gate_mutant].in_thunk ? CFM_GATE_THUNK_WORDS : CFM_GATE_ENTRY_WORDS))
		pefrun_put32(pefrun_host(address) + 4 * gate_mutants[gate_mutant].word, INSN_NOP);
}

static void run_gate(const char *call_s)
{
	uint32_t the_port_at = 0;
	struct cfm_bridge_env env = { .qd = &qd, .init_cursor = fake_init_cursor, .the_port_at = &the_port_at };
	struct cfm_host th;
	struct cfm_gate gate;
	uint8_t b[FXC_MAX], want[FXC_QD_LEN];
	char path[300], msg[400] = "", *argv[3] = { "LaunchCFMApp", path, NULL };
	const char *tmp = getenv("TMPDIR");
	uint32_t dispatch;
	size_t len = fx_classic_init(b), n;
	unsigned i;
	int status, in_order = 1, rc;
	FILE *f;

	rc = pefthunk_assemble(call_s, -1);
	if (rc == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory)\n");
		exit(77);
	}
	if (rc != 1) {
		printf("the assembler failed on %s or its text is not %d words\n", call_s, PEFTHUNK_WORDS);
		exit(2);
	}
	pefrun_reset();
	cursor_calls = 0;
	if (!pefthunk_host(&th) || !pefrun_use_gate(&th, &gate, &env, &dispatch)) {
		printf("cannot set up the guest\n");
		exit(2);
	}
	th.flush = gate_flush;
	if (gate_no_bridge)  /* the launcher as it was before the gate: a host with no bridge */
		th.bridge = NULL;

	snprintf(path, sizeof path, "%s/classic_gate_%d.pef", tmp != NULL && *tmp != 0 ? tmp : "/tmp", (int)getpid());
	f = fopen(path, "wb");
	if (f == NULL || fwrite(b, 1, len, f) != len || fclose(f) != 0) {
		printf("cannot write %s\n", path);
		unlink(path);
		exit(2);
	}
	f = tmpfile();
	if (f == NULL) {
		unlink(path);
		printf("cannot make a temporary file for cfm_main's messages\n");
		exit(2);
	}
	status = cfm_main(2, argv, &th, f);
	rewind(f);
	n = fread(msg, 1, sizeof msg - 1, f);
	msg[n] = 0;
	fclose(f);
	unlink(path);
	if (msg[0] != 0)
		printf("  cfm_main: %s", msg);

	CHECK("cfm_main said nothing", msg[0] == 0);
	CHECK("main returned 0: write returned 206 and r2 came back", status == 0);
	show_output();
	CHECK("one guest call, through the thunk, which ran and came back", pefrun.call_count == 1 && pefrun.calls[0].returned
		&& pefrun.calls[0].ran);
	CHECK("r2 and r1 as they were", pefrun.calls[0].r2 == pefrun.calls[0].r2_in && pefrun.calls[0].r1 == pefrun.calls[0].r1_in);
	CHECK("seven bridge routines were called", pefrun.bridge_call_count == 7);
	for (i = 0; i < pefrun.bridge_call_count && i < 7; i++)
		in_order = in_order && strcmp(pefrun.bridge_calls[i]->name, order[i]) == 0;
	CHECK("in the order of the initialization sequence", in_order);
	CHECK("InitDialogs got a NIL resume procedure", pefrun.bridge_call_count == 7 && pefrun.bridge_args[4] == 0);
	CHECK("InitCursor reached Darling's InitCursor once", cursor_calls == 1);
	CHECK("InitGraf recorded, through the gate, where the application's thePort is", pefrun.bridge_call_count > 0
		&& the_port_at == pefrun.bridge_args[0] && the_port_at != 0);
	expected_record(want);
	CHECK("the application read back 206 bytes", pefrun.out_len == FXC_QD_LEN);
	CHECK("whose fields are those of Table 2-1 at their documented distances below thePort",
		pefrun.out_len == FXC_QD_LEN && memcmp(pefrun.out, want, FXC_QD_LEN) == 0);

	/* the code the gate wrote comes first: the entry once, then a thunk per import, each in a page that the guest may execute and
	   each flushed whole (cfm_prepare flushes the application's own code section after them) */
	CHECK("the entry and seven thunks were flushed first", pefrun.flush_count >= 8);
	for (i = 0; i < pefrun.flush_count && i < 8; i++)
		if (pefrun.flushes[i].prot != (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC)
			|| pefrun.flushes[i].length != (i == 0 ? 4u * CFM_GATE_ENTRY_WORDS : 4u * CFM_GATE_THUNK_WORDS))
			break;
	CHECK("each of them in a read, write and execute page, whole", i == 8);
	CHECK("the entry is the gate's and calls the dispatch the harness gave", gate.entry != 0 && pefrun.flush_count > 0
		&& gate.entry == pefrun.flushes[0].address
		&& (pefrun_be32(pefrun_host(gate.entry) + 4 * 13) & 0xFFFFu) == (dispatch >> 16));
}

int main(int argc, char **argv)
{
	int i, k;
	const char *call_s = NULL;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--gate") == 0 && i + 1 < argc)
			call_s = argv[++i];
		else if (strcmp(argv[i], "--mutate=gate-no-bridge") == 0)
			gate_no_bridge = 1;
		else if (strncmp(argv[i], "--mutate=gate-", 14) == 0) {
			for (k = 0; k < (int)(sizeof gate_mutants / sizeof gate_mutants[0]); k++)
				if (strcmp(argv[i] + 9, gate_mutants[k].name) == 0)
					gate_mutant = k;
			if (gate_mutant < 0) {
				fprintf(stderr, "test_pef_classic: unknown mutant %s\n", argv[i] + 9);
				return 2;
			}
		} else if (strcmp(argv[i], "--mutate=shift-thePort") == 0)
			mutate_shift = 1;
		else if (strcmp(argv[i], "--mutate=skip-init-cursor") == 0)
			mutate_skip_cursor = 1;
		else if (strcmp(argv[i], "--mutate=nil-thePort") == 0)
			mutate_nil = 1;
		else {
			fprintf(stderr, "usage: test_pef_classic [--gate <cfm_call.s>] [--mutate=<mutant>]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_classic: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	if (call_s != NULL)
		run_gate(call_s);
	else
		run();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
