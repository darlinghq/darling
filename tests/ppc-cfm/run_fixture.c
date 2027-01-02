/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the PEF fixtures of tests/ppc-cfm through LaunchCFMApp's core (cfm_prepare, cfm_run) on a host whose guest
   is Dolphin's PowerPC interpreter (pefrun.c); no Darling build is needed. Usage:
   test_pef_run [--mutate=skip-r2-restore|swap-init-main|break-reloc|thunk-no-toc|<a runtime mutant>] [scenario...]
   Scenarios: hello, lifecycle, init-high, init-fails, missing-lib, missing-sym, weak-lib, thunk, setjmp, foreign-range, foreign-key, slots (all by default).
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails.
   The expected outputs are written out here, not taken from fixture.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"
#include "cfm_callable.h"
#include "cfm_upp.h"
#include "fixture.h"
#include "pefrun.h"

enum {
	INSN_NOP = 0x60000000,
	INSN_ORIS_R3 = 0x64630001,  /* oris r3,r3,1 */
	MAIN_R2_RESTORE = 56,       /* byte offset of "lwz r2,20(r1)" in hello's main: the caller's restore after the call */
};

/* Mutants of the StdCLib runtime that cfm_prepare installed (cfm_setjmp.s): the word is the index in the code
   page, the instruction replaces it. Each breaks one thing a scenario that imports the runtime must notice. */
static const struct { const char *name; unsigned word; uint32_t insn; } runtime_mutants[] = {
	{ "setjmp-toc", 51, INSN_NOP },        /* __setjmp no longer returns with the caller's TOC in r2 */
	{ "longjmp-toc", 88, INSN_NOP },       /* nor does the second return */
	{ "longjmp-gprs", 64, INSN_NOP },      /* longjmp restores no r13 to r31 */
	{ "longjmp-sp", 87, INSN_NOP },        /* nor r1 */
	{ "longjmp-low-gprs", 64, 0xBAA90034 },/* lmw 21,52(9): longjmp restores r21 to r31 but not r13 to r20 */
	{ "longjmp-f14", 65, INSN_NOP },       /* nor f14 */
	{ "longjmp-f22", 73, INSN_NOP },       /* nor f22 */
	{ "longjmp-f30", 81, INSN_NOP },       /* nor f30 */
	{ "longjmp-f31", 82, INSN_NOP },       /* nor f31 */
	{ "setjmp-cr", 30, INSN_NOP },         /* __setjmp saves no CR */
	{ "longjmp-cr", 84, INSN_NOP },        /* longjmp restores none */
	{ "longjmp-cr2-only", 84, 0x7D820120 },/* mtcrf 0x20: only CR2 */
	{ "setjmp-cap", 14, 0x39800002 },      /* li 12,2: the claim loop sees 2 slots, so the third distinct jmp_buf traps */
	{ "longjmp-zero", 92, INSN_NOP },      /* longjmp(buf, 0) makes setjmp return 0 again */
	{ "setjmp-no-reuse", 11, INSN_NOP },   /* every __setjmp takes a new slot, so the 65th on one jmp_buf traps */
	{ "setjmp-overflow", 41, 0x91230008 }, /* the save of f23 (never checked) becomes a store 8 bytes into the jmp_buf */
	{ "longjmp-no-range", 60, INSN_NOP },  /* longjmp reads the key of any address */
	{ "longjmp-no-key", 63, INSN_NOP },    /* and jumps through a slot that is not for this jmp_buf */
};
static int runtime_mutant = -1;

static int checks, failures;
static const char *scenario;
static int mutate_skip_r2, mutate_swap_init_main, mutate_break_reloc, mutate_thunk_no_toc;

/* The main of the thunk scenario, a PEF procedure that a Mach-O caller reaches through a reverse thunk, in the container
   of hello: r3 += (the message address at 12(r2)) - r2, which is 16 only if r2 is the data section; then it stores r2
   at 8(r2), so the test sees the r2 the procedure ran with. Our own encodings, checked against the toolchain's as:
   lwz r4,12(r2); subf r4,r2,r4; add r3,r3,r4; stw r2,8(r2); blr. */
static const uint32_t thunk_callee_code[5] = { 0x8082000C, 0x7C822050, 0x7C632214, 0x90420008, 0x4E800020 };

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
	int thunk = strcmp(name, "thunk") == 0;
	size_t len = fixture_build(thunk ? "hello" : name, b, FX_MAX);

	if (len == 0) {
		printf("%s: no such fixture\n", name);
		exit(2);
	}
	if (thunk) {
		unsigned i;

		for (i = 0; i < 24; i++)
			fx_put32(b + FX_CODE_AT + 4 * i, i < 5 ? thunk_callee_code[i] : INSN_NOP);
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

/* How many times the core flushed exactly the region number r (its address and length), and the last such flush */
static unsigned flushes_of_region(unsigned r, unsigned *last)
{
	unsigned i, n = 0;

	for (i = 0; i < pefrun.flush_count; i++)
		if (pefrun.flushes[i].address == pefrun_guest(pefrun.regions[r].host)
			&& pefrun.flushes[i].length == pefrun.regions[r].length) {
			n++;
			*last = i;
		}
	return n;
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
	{
		unsigned flush = 0, n = flushes_of_region(0, &flush);

		CHECK("the application's code section was flushed once, over its whole region", n == 1);
		CHECK("the flush came while the region was still writable: before it was made executable",
			n == 1 && pefrun.flushes[flush].prot == (CFM_PROT_READ | CFM_PROT_WRITE));
		CHECK("the flush saw the code loaded, the bytes the guest will fetch", n == 1
			&& pefrun.flushes[flush].checksum == pefrun_checksum(pefrun_guest(pefrun.regions[0].host), pefrun.regions[0].length));
	}
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	check_calls(1);
	show_output();
	CHECK("output", output_is("hello from PEF\n"));
	CHECK("exit value 0 (write returned 15, r2 restored)", result == 0);
}

/* init, main, term: cfm_run runs init and main, the term routine waits for the exit handlers. high_init patches
   init to return 0x00010000, which is a success (its low 16 bits are 0). */
static void run_lifecycle(const char *name, int high_init, int init_must_fail)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu, init, main_, term;
	enum cfm_status st;

	scenario = name;
	prepare_ok(high_init ? "lifecycle" : name, b, &f);
	CHECK("init, main and term are present", f.entries.init.present && f.entries.main.present
		&& f.entries.term.present);
	init = f.entries.init.address; main_ = f.entries.main.address; term = f.entries.term.address;
	if (high_init) {  /* beq becomes a nop, ori r3,r3,1 becomes oris r3,r3,1: r3 is 0x00010000 on success */
		uint32_t code = pefrun_be32(pefrun_host(init));

		pefrun_patch(code + 4 * 17, INSN_NOP);
		pefrun_patch(code + 4 * 18, INSN_ORIS_R3);
	}
	if (mutate_swap_init_main) {
		f.entries.init.address = main_;
		f.entries.main.address = init;
	}
	st = cfm_run(&f, pefrun_cfm_host(), 0, &result, &err);
	if (init_must_fail) {
		printf("  cfm_run: %s, code %d\n", cfm_status_string(st), (int)err.value);
		CHECK("init failed with its error code 1", st == CFM_ERR_INIT && (int)err.value == 1);
		check_calls(1);
		show_output();
		CHECK("main did not run: no output", output_is(""));
		CHECK("term was not registered", pefrun.exit_handler_count == 0);
		return;
	}
	CHECK("cfm_run succeeds", st == CFM_OK);
	CHECK("term is registered, not yet run", pefrun.exit_handler_count == 1 && pefrun.exit_handlers[0] == term
		&& pefrun.call_count == 2);
	CHECK("main returned 0", result == 0);
	pefrun_run_exit_handlers();
	check_calls(3);
	CHECK("init returned the fixture's value", pefrun.calls[0].r3 == (high_init ? 0x00010000u : 0));
	show_output();
	CHECK("output, init then main then term", output_is("I\nM\nT\n"));
	CHECK("vectors called in the order init, main, term", pefrun.calls[0].tvect == init && pefrun.calls[1].tvect == main_
		&& pefrun.calls[2].tvect == term);
}

/* After cfm_prepare of a fragment that imports the runtime: its code is read and execute and its data read and
   write; the mutant, if any, is applied to the code */
static void runtime_installed(void)
{
	CHECK("the runtime's code is read and execute, its data read and write", pefrun.region_count == 4
		&& pefrun.regions[2].prot == (CFM_PROT_READ | CFM_PROT_EXEC)
		&& pefrun.regions[3].prot == (CFM_PROT_READ | CFM_PROT_WRITE));
	if (runtime_mutant >= 0 && pefrun.region_count == 4)
		pefrun_patch(pefrun_guest(pefrun.regions[2].host) + 4 * runtime_mutants[runtime_mutant].word,
			runtime_mutants[runtime_mutant].insn);
}

/* setjmp and longjmp, __C_phase and __target_for_exit of StdCLib, from the code and data cfm_prepare installs;
   the fixture (fixture.h, fx_setjmp_main) checks r1, r2, r13, r20, r30, f14, f22, f30, f31, CR2 to CR4, a canary after a 4-byte jmp_buf and the values, and
   returns what went wrong */
static void run_setjmp(void)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu;

	scenario = "setjmp";
	prepare_ok("setjmp", b, &f);
	runtime_installed();
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	check_calls(1);
	show_output();
	CHECK("output", output_is("A\nB\nC\nD\n"));
	if (pefrun.calls[0].returned)
		printf("  main returned 0x%08x\n", result);
	CHECK("exit value 0 (both setjmp returns and both longjmps right, r2 the TOC, no overflow)", result == 0);
}

/* longjmp on a jmp_buf that __setjmp never filled traps: the guest stops on the trap instruction and writes nothing */
static void run_foreign(const char *name)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0;

	scenario = name;
	prepare_ok(name, b, &f);
	runtime_installed();
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	printf("  guest call: returned %d, fault \"%s\"\n", pefrun.calls[0].returned, pefrun_fault());
	CHECK("the guest stopped on a trap instruction, in the runtime", pefrun.call_count == 1 && !pefrun.calls[0].returned
		&& strstr(pefrun_fault(), "(cause 0x20000,") != NULL);
	CHECK("longjmp did not return: nothing written", output_is(""));
}

/* 65 distinct jmp_bufs: 64 setjmps return (64 times "A\n"), the 65th traps */
static void run_slots(void)
{
	static const char sixty_four[] = "A\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\n"
		"A\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\nA\n";
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0;

	scenario = "slots";
	prepare_ok("slots", b, &f);
	runtime_installed();
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	printf("  guest call: returned %d, fault \"%s\"; %zu bytes written\n", pefrun.calls[0].returned, pefrun_fault(),
		pefrun.out_len);
	CHECK("64 setjmps returned, one for each slot", output_is(sixty_four));
	CHECK("the 65th distinct jmp_buf trapped", !pefrun.calls[0].returned && strstr(pefrun_fault(), "(cause 0x20000,") != NULL);
}

static void run_import_failure(const char *name, enum pef_status want, enum cfm_miss_reason reason,
	const char *library, const char *symbol)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;

	scenario = name;
	CHECK("cfm_prepare fails in libpef", prepare(name, b, &f, &err) == CFM_ERR_PEF && err.pef == want);
	CHECK("the miss is the expected one", err.miss.reason == reason && err.miss.library != NULL
		&& strcmp(err.miss.library, library) == 0 && (symbol == NULL ? err.miss.symbol == NULL
		: err.miss.symbol != NULL && strcmp(err.miss.symbol, symbol) == 0));
	CHECK("nothing ran", pefrun.call_count == 0);
}

static void run_weak(void)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t result = 0xFFFFFFFFu;

	scenario = "weak-lib";
	prepare_ok("weak-lib", b, &f);
	CHECK("the import slot of the missing weak library is 0", pefrun_be32(pefrun.regions[1].host + 8) == 0);
	CHECK("cfm_run succeeds", cfm_run(&f, pefrun_cfm_host(), 0, &result, &err) == CFM_OK);
	check_calls(1);
	show_output();
	CHECK("main saw 0 and returned 0", result == 0);
	CHECK("output is empty", output_is(""));
}

/* A Mach-O caller reaches a PEF procedure through its reverse thunk (cfm_upp.c): the thunk must make r2 the vector's
   TOC base before the procedure reads it, hand the procedure the caller's arguments and let it return to the caller.
   thunk-no-toc turns the thunk's load of r2 into a nop. */
static void run_thunk(void)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_upp u;
	uint32_t thunk = 0, again = 0, vector = 0, toc, result;
	const struct pefrun_call *c;

	scenario = "thunk";
	prepare_ok("thunk", b, &f);
	vector = f.entries.main.address;
	toc = pefrun_be32(pefrun_host(vector) + 4);
	CHECK("the thunk pool is set up", cfm_upp_init(&u, pefrun_cfm_host()));
	CHECK("a thunk is made for main's vector", cfm_upp_thunk(&u, vector, &thunk) && thunk != 0 && thunk != vector);
	CHECK("the thunk is in an executable page", pefrun.region_count == 3
		&& pefrun.regions[2].prot == (CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC));
	if (mutate_thunk_no_toc)
		pefrun_patch(thunk + 12, INSN_NOP);  /* lwz r2,4(r12) */
	result = pefrun_call_macho(thunk, 1000);
	c = &pefrun.calls[0];
	printf("  call: entry 0x%08x, r2 on entry 0x%08x, returned r3 0x%08x, r2 0x%08x, r1 0x%08x\n", c->tvect, c->r2_in, c->r3,
		c->r2, c->r1);
	CHECK("the guest came back to its caller", pefrun.call_count == 1 && c->returned);
	CHECK("the caller's r2 was no vector's TOC base", c->r2_in != toc);
	CHECK("inside the procedure r2 was the vector's TOC base", pefrun_be32(pefrun.regions[1].host + 8) == toc);
	CHECK("the procedure got the caller's r3 and its TOC loads worked: 1000 + 16", result == 1016);
	CHECK("r1 balanced", c->r1 == c->r1_in);
	CHECK("the same vector gives the same thunk", cfm_upp_thunk(&u, vector, &again) && again == thunk);
	cfm_upp_destroy(&u);
}

/* The procedure pointers the Toolbox calls later (a dialog's user item, a Time Manager task, a sound channel's callback): the converter of
   cfm_callable.c gives the Mach-O caller something it can call as a function. A transition vector and a static routine descriptor give
   the thunk that runs the procedure (the one a bridge routine would have made), a thunk, NULL and a function of a Mach-O image stay as
   they are, and the answer for the same pointer is always the same. The callback runs here on the interpreter, as the Toolbox's thread
   would run it. */
static const void *native_function_marker;

static int fake_is_native(const void *address)
{
	return address == native_function_marker;
}

static void run_callable(void)
{
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_upp u;
	struct cfm_callable c;
	static struct cfm_bridge_env env;  /* only for the harness's view of guest memory */
	uint32_t vector, toc, descriptor_at, result;
	uint8_t *descriptor;
	void *vector_thunk, *descriptor_thunk;
	char native_function;

	scenario = "callable";
	prepare_ok("thunk", b, &f);
	vector = f.entries.main.address;
	toc = pefrun_be32(pefrun_host(vector) + 4);
	CHECK("the thunk pool is set up", cfm_upp_init(&u, pefrun_cfm_host()));
	pefrun_set_bridge_env(&env);
	c = (struct cfm_callable){ .upp = &u, .is_native = fake_is_native, .guest = env.guest, .guest_ctx = env.ctx };
	native_function_marker = &native_function;

	CHECK("NULL stays NULL", cfm_callable_proc(&c, NULL) == NULL);
	CHECK("a function of a Mach-O image stays as it is", cfm_callable_proc(&c, &native_function) == &native_function);
	vector_thunk = cfm_callable_proc(&c, (void *)(uintptr_t)vector);
	CHECK("a transition vector gives a thunk", vector_thunk != NULL && (uintptr_t)vector_thunk != vector && cfm_upp_is_thunk(&u, (uint32_t)(uintptr_t)vector_thunk));
	CHECK("the same vector gives the same thunk", cfm_callable_proc(&c, (void *)(uintptr_t)vector) == vector_thunk);
	CHECK("a thunk stays as it is", cfm_callable_proc(&c, vector_thunk) == vector_thunk);
	result = pefrun_call_macho((uint32_t)(uintptr_t)vector_thunk, 1000);
	CHECK("the thunk runs the procedure with its TOC and the caller's argument: 1000 + 16", result == 1016);
	CHECK("inside the procedure r2 was the vector's TOC base", pefrun_be32(pefrun.regions[1].host + 8) == toc);

	/* a routine descriptor built as static data: the trap word of the Mixed Mode Manager, the ISA at 17, the vector of the routine at 20 */
	descriptor_at = f.entries.main.address + 64 * 1024;
	if (pefrun_host(descriptor_at) == NULL)
		descriptor_at = vector + 256;
	descriptor = pefrun_host(descriptor_at);
	CHECK("room for a descriptor in guest memory", descriptor != NULL);
	if (descriptor != NULL) {
		memset(descriptor, 0, 24);
		descriptor[0] = 0xAA;
		descriptor[1] = 0xFE;
		descriptor[17] = 1;  /* kPowerPCISA */
		pefrun_put32(descriptor + 20, vector);
		descriptor_thunk = cfm_callable_proc(&c, (void *)(uintptr_t)descriptor_at);
		CHECK("a static descriptor gives the thunk of its vector", descriptor_thunk == vector_thunk);
	}
	cfm_upp_destroy(&u);
}

static void scenario_run(const char *name)
{
	if (strcmp(name, "hello") == 0)
		run_hello();
	else if (strcmp(name, "lifecycle") == 0)
		run_lifecycle("lifecycle", 0, 0);
	else if (strcmp(name, "init-high") == 0)
		run_lifecycle("init-high", 1, 0);
	else if (strcmp(name, "init-fails") == 0)
		run_lifecycle("init-fails", 0, 1);
	else if (strcmp(name, "missing-lib") == 0)
		run_import_failure("missing-lib", PEF_ERR_IMPORT_LIBRARY, CFM_MISS_LIBRARY, "NoSuchLib", NULL);
	else if (strcmp(name, "missing-sym") == 0)
		run_import_failure("missing-sym", PEF_ERR_IMPORT_SYMBOL, CFM_MISS_SYMBOL, "StdCLib", "nosuch");
	else if (strcmp(name, "weak-lib") == 0)
		run_weak();
	else if (strcmp(name, "thunk") == 0)
		run_thunk();
	else if (strcmp(name, "callable") == 0)
		run_callable();
	else if (strcmp(name, "setjmp") == 0)
		run_setjmp();
	else if (strcmp(name, "foreign-range") == 0 || strcmp(name, "foreign-key") == 0)
		run_foreign(name);
	else if (strcmp(name, "slots") == 0)
		run_slots();
	else {
		printf("unknown scenario \"%s\"\n", name);
		exit(2);
	}
}

int main(int argc, char **argv)
{
	static const char *all[] = { "hello", "lifecycle", "init-high", "init-fails", "missing-lib", "missing-sym", "weak-lib", "thunk", "callable", "setjmp", "foreign-range", "foreign-key", "slots" };
	int i, from = 1;

	setvbuf(stdout, NULL, _IOLBF, 0);  /* a crash must not lose the lines before it */
	for (; from < argc && strncmp(argv[from], "--mutate=", 9) == 0; from++) {
		const char *m = argv[from] + 9;

		if (strcmp(m, "skip-r2-restore") == 0)
			mutate_skip_r2 = 1;
		else if (strcmp(m, "swap-init-main") == 0)
			mutate_swap_init_main = 1;
		else if (strcmp(m, "break-reloc") == 0)
			mutate_break_reloc = 1;
		else if (strcmp(m, "thunk-no-toc") == 0)
			mutate_thunk_no_toc = 1;
		else {
			unsigned which;

			for (which = 0; which < sizeof runtime_mutants / sizeof runtime_mutants[0]; which++)
				if (strcmp(m, runtime_mutants[which].name) == 0)
					runtime_mutant = (int)which;
			if (runtime_mutant < 0) {
				fprintf(stderr, "usage: test_pef_run [--mutate=skip-r2-restore|swap-init-main|break-reloc|thunk-no-toc|<runtime mutant: see runtime_mutants>] [scenario...]\n");
				return 2;
			}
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
