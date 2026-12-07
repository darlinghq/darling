/* SPDX-License-Identifier: GPL-3.0-only */
/* The real call thunk of LaunchCFMApp (cfm_call.s, assembled here by the ppc toolchain's as) run by Dolphin's PowerPC
   interpreter (pefrun.c), under cfm_main: the file is read, prepared and started as the launcher does it, and every call
   into the fragment goes through the thunk, with the fragment initialization block in r3 of init. Usage:
   test_pef_thunk <cfm_call.s> [--mutate=thunk-no-lr-save|thunk-no-save-r2|thunk-no-r2-load|thunk-no-arg|thunk-no-restore-r2]
   [scenario...]; scenarios: hello, lifecycle, init-high, init-fails, args (all by default). Exits 77 (SKIP) if the assembler
   is not found. A mutant replaces one word of the thunk by a nop; its ctest entry passes only if a named check then fails. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_initblock.h"
#include "cfm_launch.h"
#include "cfm_main.h"
#include "fixture.h"
#include "pefrun.h"
#include "ppc_as.h"

enum { THUNK_WORDS = 15, INSN_NOP = 0x60000000, INSN_ORIS_R3 = 0x64630001, INIT_CODE = FX_CODE_AT + 96 };

static const struct { const char *name; unsigned word; } mutants[] = {
	{ "thunk-no-lr-save", 1 },     /* stw r0,8(r1): the thunk would return to what was in the frame */
	{ "thunk-no-save-r2", 3 },     /* stw r2,20(r1) */
	{ "thunk-no-r2-load", 6 },     /* lwz r2,4(r12): the callee would run with the caller's r2 */
	{ "thunk-no-arg", 8 },         /* mr r3,r4: the callee would get the vector in r3 */
	{ "thunk-no-restore-r2", 10 }, /* lwz r2,20(r1) */
};
static int mutant = -1;

/* The PEF procedure of the args scenario, in hello's container as its main: stores its r2 at 8(r2) and its r3 at 12(r2),
   and returns the word at 28 of the block r3 points to (the fragment initialization block's library name pointer).
   stw r2,8(r2); stw r3,12(r2); lwz r3,28(r3); blr. */
static const uint32_t args_callee[4] = { 0x90420008, 0x9062000C, 0x8063001C, 0x4E800020 };

static int checks, failures;
static const char *scenario;
static uint32_t thunk_at;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: %s: %s\n", scenario, name); \
	else { printf("FAIL: %s: %s\n", scenario, name); failures++; } \
} while (0)

static uint32_t thunk_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	uint32_t args[2] = { tvect, arg };

	(void)ctx;
	return pefrun_call_macho_n(thunk_at, args, 2);
}

/* The assembler's words, with the mutant applied */
static uint8_t thunk_bytes[4 * THUNK_WORDS];

static int assemble_thunk(const char *source)
{
	uint8_t text[512];
	size_t size = 0;
	int rc = ppc_assemble_file(source, text, sizeof text, &size);

	if (rc != 1 || size != sizeof thunk_bytes)
		return rc;
	memcpy(thunk_bytes, text, size);
	if (mutant >= 0)
		pefrun_put32(thunk_bytes + 4 * mutants[mutant].word, INSN_NOP);
	return 1;
}

/* A host over the harness whose call is the thunk, loaded into a page of guest memory that is read and execute */
static int thunk_host(struct cfm_host *th)
{
	const struct cfm_host *h = pefrun_cfm_host();
	uint8_t *page;

	*th = *h;
	th->call = thunk_call;
	if (!h->map(h->ctx, CFM_PAGE_SIZE, &page, &thunk_at))
		return 0;
	memcpy(page, thunk_bytes, sizeof thunk_bytes);
	return h->protect(h->ctx, page, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_EXEC);
}

static void show_output(void)
{
	size_t i;

	printf("  guest wrote %zu bytes: \"", pefrun.out_len);
	for (i = 0; i < pefrun.out_len; i++) {
		unsigned char ch = pefrun.out[i];

		if (ch == '\n')
			printf("\\n");
		else if (ch >= 0x20 && ch < 0x7f)
			putchar(ch);
		else
			printf("\\x%02x", ch);
	}
	printf("\"\n");
}

static int output_is(const char *want)
{
	return pefrun.out_len == strlen(want) && memcmp(pefrun.out, want, pefrun.out_len) == 0;
}

/* The thunk calls so far, each entered as a Mach-O caller enters a function: it ran, came back, balanced r1, and r2 is the
   caller's again (the thunk restored it, whatever the fragment did to it) */
static void check_calls(unsigned want)
{
	unsigned i;
	int ok = pefrun.call_count == want;

	CHECK("thunk calls made", ok);
	for (i = 0; ok && i < want; i++) {
		const struct pefrun_call *c = &pefrun.calls[i];

		printf("  call %u: r3 0x%08x, r2 0x%08x (was 0x%08x), r1 0x%08x\n", i, c->r3, c->r2, c->r2_in, c->r1);
		CHECK("the guest ran and came back", c->returned && c->ran);
		CHECK("r1 aligned on entry and balanced on return", c->r1_in % 16 == 0 && c->r1 == c->r1_in);
		CHECK("r2 restored by the thunk", c->r2 == c->r2_in);
	}
}

/* The file of a fixture in the temporary directory, run by cfm_main on host th; the exit status, and what cfm_main said on
   err in msg */
static int launch(const uint8_t *b, size_t len, const struct cfm_host *th, char *msg, size_t cap)
{
	char path[300], *argv[3] = { "LaunchCFMApp", path, NULL };
	const char *tmp = getenv("TMPDIR");
	FILE *f;
	int status;
	size_t n;

	snprintf(path, sizeof path, "%s/thunk_%s_%d.pef", tmp != NULL && *tmp != 0 ? tmp : "/tmp", scenario, (int)getpid());
	f = fopen(path, "wb");
	if (f == NULL || fwrite(b, 1, len, f) != len || fclose(f) != 0) {
		printf("cannot write %s\n", path);
		exit(2);
	}
	f = tmpfile();
	status = cfm_main(2, argv, th, f);
	rewind(f);
	n = fread(msg, 1, cap - 1, f);
	msg[n] = 0;
	fclose(f);
	unlink(path);
	return status;
}

static void run_exit_handlers(const struct cfm_host *th)
{
	unsigned i;

	for (i = 0; i < pefrun.exit_handler_count; i++)
		th->call(th->ctx, pefrun.exit_handlers[i], 0);
}

static size_t build(const char *name, uint8_t *b)
{
	size_t len = fixture_build(name, b, FX_MAX);

	if (len == 0) {
		printf("%s: no such fixture\n", name);
		exit(2);
	}
	return len;
}

static void run_hello(const struct cfm_host *th)
{
	uint8_t b[FX_MAX];
	char msg[400];
	size_t len = build("hello", b);
	int status = launch(b, len, th, msg, sizeof msg);

	show_output();
	CHECK("cfm_main said nothing", msg[0] == 0);
	CHECK("main returned 0: the exit status", status == 0);
	CHECK("output is hello's message", output_is("hello from PEF\n"));
	check_calls(1);
}

static void run_lifecycle(const struct cfm_host *th, int high_init)
{
	uint8_t b[FX_MAX];
	char msg[400];
	size_t len = build("lifecycle", b);
	int status;

	if (high_init) {  /* beq becomes a nop, ori r3,r3,1 becomes oris r3,r3,1: r3 is 0x00010000 on success */
		fx_put32(b + INIT_CODE + 4 * 17, INSN_NOP);
		fx_put32(b + INIT_CODE + 4 * 18, INSN_ORIS_R3);
	}
	status = launch(b, len, th, msg, sizeof msg);
	CHECK("cfm_main said nothing", msg[0] == 0);
	CHECK("main returned 0: the exit status", status == 0);
	CHECK("term is registered, not yet run", pefrun.exit_handler_count == 1 && pefrun.call_count == 2);
	run_exit_handlers(th);
	check_calls(3);
	CHECK("init returned the fixture's value", pefrun.calls[0].r3 == (high_init ? 0x00010000u : 0));
	show_output();
	CHECK("output, init then main then term", output_is("I\nM\nT\n"));
}

static void run_init_fails(const struct cfm_host *th)
{
	uint8_t b[FX_MAX];
	char msg[400];
	size_t len = build("init-fails", b);
	int status = launch(b, len, th, msg, sizeof msg);

	printf("  cfm_main: %s", msg);
	CHECK("the exit status is 1", status == 1);
	CHECK("the message names init and its error", strstr(msg, "initialization routine failed (error 1)") != NULL);
	check_calls(1);
	show_output();
	CHECK("main did not run: no output", output_is(""));
	CHECK("term was not registered", pefrun.exit_handler_count == 0);
}

/* What the guest sees through the thunk: its main, which stores r2 and r3 and returns a word of the block, is called with
   the fragment initialization block as its argument */
static void run_args(const struct cfm_host *th)
{
	uint8_t b[FX_MAX], *block;
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t block_address, result, toc, saved;
	const struct pefrun_call *c;
	size_t len = build("hello", b);
	unsigned i;

	for (i = 0; i < 24; i++)
		fx_put32(b + FX_CODE_AT + 4 * i, i < 4 ? args_callee[i] : INSN_NOP);
	CHECK("the fragment is prepared", cfm_prepare(b, len, th, &f, &err) == CFM_OK);
	CHECK("the block is mapped", th->map(th->ctx, CFM_PAGE_SIZE, &block, &block_address));
	cfm_init_block_fill(block, block_address, 0x30000000u, 0x1234, "args.pef");
	result = th->call(th->ctx, f.entries.main.address, block_address);
	c = &pefrun.calls[0];
	toc = pefrun_be32(pefrun_host(f.entries.main.address + 4));
	saved = pefrun_be32(pefrun_host(c->r1_in - 64 + 20));
	printf("  result 0x%08x, block at 0x%08x, vector's TOC 0x%08x\n", result, block_address, toc);
	check_calls(1);
	CHECK("r2 in the callee is the second word of the vector", pefrun_be32(pefrun_host(toc + 8)) == toc);
	CHECK("r3 in the callee is the argument: the block", pefrun_be32(pefrun_host(toc + 12)) == block_address);
	CHECK("the thunk returns the callee's r3: the name pointer of the block", result == block_address + CFM_INIT_BLOCK_SIZE);
	CHECK("which points to the file's name as a Pascal string", result == block_address + CFM_INIT_BLOCK_SIZE
		&& pefrun_host(result)[0] == 8
		&& memcmp(pefrun_host(result) + 1, "args.pef", 8) == 0);
	CHECK("the caller's r2 was saved at 20(SP) of the thunk's frame", saved == c->r2_in && saved != 0);
}

static void run_scenario(const char *name)
{
	struct cfm_host th;

	scenario = name;
	pefrun_reset();
	if (!thunk_host(&th)) {
		printf("cannot load the thunk into guest memory\n");
		exit(2);
	}
	if (strcmp(name, "hello") == 0)
		run_hello(&th);
	else if (strcmp(name, "lifecycle") == 0)
		run_lifecycle(&th, 0);
	else if (strcmp(name, "init-high") == 0)
		run_lifecycle(&th, 1);
	else if (strcmp(name, "init-fails") == 0)
		run_init_fails(&th);
	else if (strcmp(name, "args") == 0)
		run_args(&th);
	else {
		printf("unknown scenario \"%s\"\n", name);
		exit(2);
	}
}

int main(int argc, char **argv)
{
	static const char *all[] = { "hello", "lifecycle", "init-high", "init-fails", "args" };
	int i, from = 2, rc;
	unsigned m;

	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc < 2) {
		fprintf(stderr, "usage: test_pef_thunk <cfm_call.s> [--mutate=<thunk mutant>] [scenario...]\n");
		return 2;
	}
	for (; from < argc && strncmp(argv[from], "--mutate=", 9) == 0; from++) {
		for (m = 0; m < sizeof mutants / sizeof mutants[0]; m++)
			if (strcmp(argv[from] + 9, mutants[m].name) == 0)
				mutant = (int)m;
		if (mutant < 0) {
			fprintf(stderr, "test_pef_thunk: unknown mutant %s\n", argv[from] + 9);
			return 2;
		}
	}
	rc = assemble_thunk(argv[1]);
	if (rc == 0) {
		printf("SKIP: no powerpc-apple-darwin8-as (set DARLING_PPC_TOOLCHAIN to the toolchain directory)\n");
		return 77;
	}
	if (rc != 1) {
		printf("the assembler failed on %s or its text is not %d words\n", argv[1], THUNK_WORDS);
		return 2;
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_thunk: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	if (from == argc)
		for (i = 0; i < (int)(sizeof all / sizeof all[0]); i++)
			run_scenario(all[i]);
	else
		for (i = from; i < argc; i++)
			run_scenario(argv[i]);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
