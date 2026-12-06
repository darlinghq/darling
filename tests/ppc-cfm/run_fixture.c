/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the PEF fixtures of tests/ppc-cfm through LaunchCFMApp's core (cfm_prepare, cfm_run) on a host whose guest
   is Dolphin's PowerPC interpreter (pefrun.c); no Darling build is needed. Usage:
   test_pef_run [--mutate=skip-r2-restore|break-reloc] [scenario...]
   Scenarios: hello (all by default).
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails.
   The expected outputs are written out here, not taken from fixture.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"
#include "fixture.h"
#include "pefrun.h"

enum {
	INSN_NOP = 0x60000000,
	MAIN_R2_RESTORE = 56,       /* byte offset of "lwz r2,20(r1)" in hello's main: the caller's restore after the call */
};

static int checks, failures;
static const char *scenario;
static int mutate_skip_r2, mutate_break_reloc;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: %s: %s\n", scenario, name); \
	else { printf("FAIL: %s: %s\n", scenario, name); failures++; } \
} while (0)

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

/* The guest calls so far: each ran, came back, was entered with r1 16-byte aligned, and returned r1 as it was.
   A fixture's main also restores r2 after its own calls, so it must come back with the r2 it was given. */
static void check_calls(unsigned want)
{
	unsigned i;
	int ok = pefrun.call_count == want;

	CHECK("guest calls made", ok);
	for (i = 0; ok && i < want; i++) {
		const struct pefrun_call *c = &pefrun.calls[i];

		printf("  call %u: vector 0x%08x, entry r2 0x%08x; returned r3 0x%08x, r2 0x%08x, r1 0x%08x\n", i, c->tvect,
			c->r2_in, c->r3, c->r2, c->r1);
		CHECK("the guest ran and came back", c->returned && c->ran);
		CHECK("r1 aligned on entry and balanced on return", c->r1_in % 16 == 0 && c->r1 == c->r1_in);
		CHECK("r2 restored by the fixture", c->r2 == c->r2_in);
	}
}

/* The fixture's bytes; break-reloc turns the third relocation block of the loader, RelocSmBySection of section 1,
   into one of section 0 */
static size_t build(const char *name, uint8_t *b)
{
	size_t len = fixture_build(name, b, FX_MAX);

	if (len == 0) {
		printf("%s: no such fixture\n", name);
		exit(2);
	}
	if (mutate_break_reloc)
		b[pefrun_be32(b + 40 + 2 * 28 + 20) + FX_RELOC_AREA + 5] = 0x00;
	return len;
}

/* cfm_prepare of a fixture; b is the caller's, as the core keeps pointers into it. Prints the message of a failure. */
static enum cfm_status prepare(const char *name, uint8_t *b, struct cfm_fragment *f, struct cfm_error *err)
{
	size_t len = build(name, b);
	enum cfm_status st;
	char msg[200];

	pefrun_reset();
	st = cfm_prepare(b, len, pefrun_cfm_host(), f, err);
	if (st != CFM_OK) {
		cfm_error_message(err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	return st;
}

/* cfm_prepare of a fixture that must succeed; exits otherwise, as nothing can be run */
static void prepare_ok(const char *name, uint8_t *b, struct cfm_fragment *f)
{
	struct cfm_error err;
	enum cfm_status st = prepare(name, b, f, &err);

	CHECK("cfm_prepare succeeds", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	if (mutate_skip_r2)  /* the CFM caller's restore of r2 after the call becomes a nop */
		pefrun_patch(pefrun_be32(pefrun_host(f->entries.main.address)) + MAIN_R2_RESTORE, INSN_NOP);
}

static void run_hello(void)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu;

	scenario = "hello";
	prepare_ok("hello", b, &f);
	CHECK("main is present, no init, no term", f.entries.main.present && !f.entries.init.present
		&& !f.entries.term.present);
	CHECK("code is read and execute, data stays read and write", pefrun.region_count == 2
		&& pefrun.regions[0].prot == (CFM_PROT_READ | CFM_PROT_EXEC)
		&& pefrun.regions[1].prot == (CFM_PROT_READ | CFM_PROT_WRITE));
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	check_calls(1);
	show_output();
	CHECK("output", output_is("hello from PEF\n"));
	CHECK("exit value 0 (write returned 15, r2 restored)", result == 0);
}

static void scenario_run(const char *name)
{
	if (strcmp(name, "hello") == 0)
		run_hello();
	else {
		printf("unknown scenario \"%s\"\n", name);
		exit(2);
	}
}

int main(int argc, char **argv)
{
	static const char *all[] = { "hello" };
	int i, from = 1;

	setvbuf(stdout, NULL, _IOLBF, 0);  /* a crash must not lose the lines before it */
	for (; from < argc && strncmp(argv[from], "--mutate=", 9) == 0; from++) {
		const char *m = argv[from] + 9;

		if (strcmp(m, "skip-r2-restore") == 0)
			mutate_skip_r2 = 1;
		else if (strcmp(m, "break-reloc") == 0)
			mutate_break_reloc = 1;
		else {
			fprintf(stderr, "usage: test_pef_run [--mutate=skip-r2-restore|break-reloc] [scenario...]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_run: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);  /* a mutant that loops must end the test, not hang it */
	if (from == argc)
		for (i = 0; i < (int)(sizeof all / sizeof all[0]); i++)
			scenario_run(all[i]);
	else
		for (i = from; i < argc; i++)
			scenario_run(argv[i]);
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
