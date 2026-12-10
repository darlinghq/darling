/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the Mixed Mode fixture (fixture_mm.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c): a classic
   application that makes a routine descriptor for one of its own procedures with NewRoutineDescriptor and calls it
   through CallUniversalProc. Both resolve to the bridge routines of cfm_bridge.c; the descriptor is the reverse thunk
   of cfm_upp.c, and CallUniversalProc enters it as a Mach-O caller would, from inside the guest call that reached it.
   Usage: test_pef_mixedmode [--gate] [--mutate=plain-pointer|register-procinfo] [m68k]
   --gate serves the two routines through the gate of cfm_gate.c, as the PowerPC LaunchCFMApp does: the routine reads r3 to r8 from
   the words that the gate's entry stored, and the nested call of the descriptor runs inside that entry's frame.
   m68k runs the fixture with ISA 0, which must stop the guest with the routine's message. A mutant breaks one thing
   the run must notice; its ctest entry passes only if the named check or message then appears. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_mm.h"
#include "pefrun.h"

static const uint32_t INSN_LWZ_R3_24_R2 = 0x80620018;  /* lwz r3,24(r2): the address of proc's vector */
static const uint32_t INSN_LI_R4_REGISTER_BASED = 0x38800008;  /* a dispatched procInfo: register based ones are served (GUESS M5) */
enum { MAIN_MR_R30_R3 = 16, MAIN_LI_R4_SECOND = 17 };  /* words of main: mr r30,r3 and the second li r4,0x3F1 */

static int checks, failures, mutate_plain, mutate_register, m68k, use_gate, nop_entry_word = -1;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: mixedmode: %s\n", name); \
	else { printf("FAIL: mixedmode: %s\n", name); failures++; } \
} while (0)

/* The host's flush, which also replaces a word of the gate's entry by a nop once the entry is flushed (a mutant) */
static void entry_flush(void *ctx, uint32_t address, uint32_t length)
{
	pefrun_cfm_host()->flush(ctx, address, length);
	if (nop_entry_word >= 0 && length == 4 * CFM_GATE_ENTRY_WORDS)
		pefrun_put32(pefrun_host(address) + 4 * nop_entry_word, 0x60000000);
}

static int named(unsigned i, const char *name)
{
	return i < pefrun.bridge_call_count && strcmp(pefrun.bridge_calls[i]->name, name) == 0;
}

static void run(void)
{
	struct cfm_upp upp;
	struct cfm_bridge_env env;
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	struct cfm_host gate_host;
	struct cfm_gate gate;
	const struct cfm_host *host = pefrun_cfm_host();
	uint32_t dispatch, result = 0xFFFFFFFFu, vector, toc, code;
	size_t len = fx_mixedmode(b, m68k ? CFM_ISA_M68K : CFM_ISA_POWERPC);
	enum cfm_status st;
	char msg[200];

	pefrun_reset();
	CHECK("the thunk pool is set up", cfm_upp_init(&upp, pefrun_cfm_host()));
	memset(&env, 0, sizeof env);
	env.upp = &upp;
	env.call = pefrun_invoke;
	pefrun_set_bridge_env(&env);
	if (use_gate) {
		gate_host = *host;
		if (!pefrun_use_gate(&gate_host, &gate, &env, &dispatch)) {
			printf("cannot set up the gate\n");
			exit(2);
		}
		gate_host.flush = entry_flush;
		host = &gate_host;
	}
	st = cfm_prepare(b, len, host, &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves InterfaceLib's NewRoutineDescriptor and CallUniversalProc", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	vector = f.entries.main.address;
	toc = pefrun_be32(pefrun_host(vector) + 4);
	code = pefrun_be32(pefrun_host(vector));
	if (mutate_plain)  /* CallUniversalProc gets proc's own vector, which no descriptor made, as the pointer */
		pefrun_patch(code + 4 * MAIN_MR_R30_R3, INSN_LWZ_R3_24_R2);
	if (mutate_register)  /* and a register based procInfo */
		pefrun_patch(code + 4 * MAIN_LI_R4_SECOND, INSN_LI_R4_REGISTER_BASED);
	CHECK("cfm_run succeeds", cfm_run(&f, host, 0, &result, &err) == CFM_OK);
	if (m68k || mutate_plain || mutate_register) {
		CHECK("the guest stopped in the refusing routine and did not come back", pefrun.call_count >= 1
			&& !pefrun.calls[0].returned);
		CHECK("so CallUniversalProc ran no procedure", pefrun.call_count == 1);
		cfm_upp_destroy(&upp);
		return;
	}
	CHECK("main returned 0: the call gave 1018, the descriptor is neither NULL nor the vector, r2 came back", result == 0);
	CHECK("NewRoutineDescriptor, then CallUniversalProc", pefrun.bridge_call_count == 2 && named(0, "NewRoutineDescriptor")
		&& named(1, "CallUniversalProc"));
	CHECK("NewRoutineDescriptor got proc's vector, at 8 in the data section", pefrun.bridge_args[0] == toc + 8);
	CHECK("CallUniversalProc got a descriptor of the pool", cfm_upp_is_thunk(&upp, pefrun.bridge_args[1])
		&& pefrun.bridge_args[1] != toc + 8);
	CHECK("two guest calls: main, and the nested call of the descriptor", pefrun.call_count == 2);
	CHECK("main came back with r2 and r1 as they were", pefrun.calls[0].returned && pefrun.calls[0].r2 == pefrun.calls[0].r2_in
		&& pefrun.calls[0].r1 == pefrun.calls[0].r1_in);
	CHECK("the nested call entered the descriptor as a Mach-O caller, with an r2 that is no TOC base", pefrun.calls[1].tvect
		== pefrun.bridge_args[1] && pefrun.calls[1].r2_in != toc && pefrun.calls[1].returned && pefrun.calls[1].ran);
	CHECK("and returned proc's result in r3, 30 - 12 + 1000", pefrun.calls[1].r3 == 1018);
	CHECK("on a stack below main's frame (64 bytes from its entry r1) and the red zone under it (224)", pefrun.calls[1].r1_in
		<= pefrun.calls[0].r1_in - 64 - 224 && pefrun.calls[1].r1 == pefrun.calls[1].r1_in);
	cfm_upp_destroy(&upp);
}

int main(int argc, char **argv)
{
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--gate") == 0)
			use_gate = 1;
		else if (strncmp(argv[i], "--mutate=gate-no-store-r", 24) == 0)  /* stw r(n),56+4(n-3)(r1): word n of the entry */
			nop_entry_word = atoi(argv[i] + 24);
		else if (strcmp(argv[i], "--mutate=plain-pointer") == 0)
			mutate_plain = 1;
		else if (strcmp(argv[i], "--mutate=register-procinfo") == 0)
			mutate_register = 1;
		else if (strcmp(argv[i], "m68k") == 0)
			m68k = 1;
		else {
			fprintf(stderr, "usage: test_pef_mixedmode [--gate [--mutate=gate-no-store-rN]] [--mutate=plain-pointer|register-procinfo] [m68k]\n");
			return 2;
		}
	}
	if (nop_entry_word >= 0 && (!use_gate || nop_entry_word < 3 || nop_entry_word > 10)) {
		fprintf(stderr, "test_pef_mixedmode: gate-no-store-rN needs --gate and N from 3 to 10\n");
		return 2;
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_mixedmode: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
