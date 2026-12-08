/* SPDX-License-Identifier: GPL-3.0-only */
/* Runs the adapter fixture (fixture_adapt.h) through LaunchCFMApp's core on the PowerPC harness (pefrun.c): a PEF program that
   sorts four numbers with qsort and a comparator of its own. The import resolves to the qsort adapter of cfm_adapt.c, which the
   guest reaches as a bridge routine; the adapter turns the comparator's transition vector into a reverse thunk and calls the
   harness's qsort, which jumps to what it is given, as libSystem's does. Sorted output needs the thunk.
   Usage: test_pef_adapt [--gate] [--mutate=no-pool] [sort|unadapted]
   sort (the default) is the run above. unadapted imports lfind instead, which takes a procedure pointer and has no adapter:
   cfm_prepare must refuse it, naming the symbol and the parameter. --gate serves the adapter through the gate of cfm_gate.c, as
   the PowerPC LaunchCFMApp does (the adapter's number comes after those of cfm_bridge.c). A mutant breaks one thing the run must notice; its ctest
   entry passes only if the message then appears. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cfm_adapt.h"
#include "cfm_gate.h"
#include "cfm_run.h"

#pragma GCC diagnostic ignored "-Wunused-function"  /* fixture.h's fixture_build, which this driver does not use */
#include "fixture_adapt.h"
#include "pefrun.h"

static int checks, failures, mutate_no_pool, use_gate;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: adapt: %s\n", name); \
	else { printf("FAIL: adapt: %s\n", name); failures++; } \
} while (0)

static void run_sort(void)
{
	struct cfm_upp upp;
	struct cfm_bridge_env env;
	struct cfm_host gate_host;
	struct cfm_gate gate;
	const struct cfm_host *host = pefrun_cfm_host();
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	uint32_t dispatch, result = 0xFFFFFFFFu, vector, toc, thunk, words[CFM_THUNK_WORDS];
	size_t len = fx_adapt(b, "qsort");
	enum cfm_status st;
	unsigned i, comparisons;
	char msg[200];

	pefrun_reset();
	CHECK("the thunk pool is set up", cfm_upp_init(&upp, pefrun_cfm_host()));
	memset(&env, 0, sizeof env);
	env.upp = mutate_no_pool ? NULL : &upp;
	env.call = pefrun_invoke;
	pefrun_set_bridge_env(&env);
	if (use_gate) {
		gate_host = *host;
		if (!pefrun_use_gate(&gate_host, &gate, &env, &dispatch)) {
			printf("cannot set up the gate\n");
			exit(2);
		}
		host = &gate_host;
	}
	env.host = host;
	st = cfm_prepare(b, len, host, &f, &err);
	if (st != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("  cfm_prepare: %s\n", msg);
	}
	CHECK("cfm_prepare resolves StdCLib's qsort, which takes a procedure pointer", st == CFM_OK);
	if (st != CFM_OK)
		exit(1);
	vector = f.entries.main.address;
	toc = pefrun_be32(pefrun_host(vector) + 4);
	CHECK("cfm_run succeeds", cfm_run(&f, host, 0, &result, &err) == CFM_OK);
	if (mutate_no_pool) {
		CHECK("the guest stopped in the adapter and did not come back", pefrun.call_count == 1 && !pefrun.calls[0].returned);
		cfm_upp_destroy(&upp);
		return;
	}
	CHECK("main returned 0: the array is 1 2 3 4 and r2 came back", result == 0);
	for (i = 0; i < 4; i++)
		CHECK("the array in the data section is sorted", pefrun_be32(pefrun_host(toc + FX_AD_ARRAY_AT + 4 * i)) == i + 1);
	CHECK("qsort was the one bridge routine called, with the array as its first argument", pefrun.bridge_call_count == 1
		&& strcmp(pefrun.bridge_calls[0]->name, "qsort") == 0 && pefrun.bridge_args[0] == toc + FX_AD_ARRAY_AT);
	CHECK("the pool holds one thunk, the comparator's", upp.count == 1);
	thunk = upp.entries[0].thunk;
	cfm_thunk_words(toc + 8, words);
	for (i = 0; i < CFM_THUNK_WORDS; i++)
		CHECK("whose words load the comparator's transition vector, at 8 in the data section", pefrun_be32(pefrun_host(thunk)
			+ 4 * i) == words[i]);
	CHECK("main came back with r2 and r1 as they were", pefrun.calls[0].returned && pefrun.calls[0].r2 == pefrun.calls[0].r2_in
		&& pefrun.calls[0].r1 == pefrun.calls[0].r1_in);
	CHECK("the adapter called qsort, as a Mach-O caller, from inside main's call", pefrun.call_count >= 2 && pefrun.calls[1].returned
		&& pefrun.calls[1].tvect != thunk && pefrun.calls[1].r2_in != toc);
	comparisons = pefrun.call_count - 2;
	CHECK("then qsort called the comparator through the thunk, three to six times for four numbers", comparisons >= 3
		&& comparisons <= 6);
	for (i = 2; i < pefrun.call_count; i++)
		CHECK("each time as a Mach-O caller, with an r2 that is no TOC base, and it ran and came back", pefrun.calls[i].tvect == thunk
			&& pefrun.calls[i].r2_in != toc && pefrun.calls[i].ran && pefrun.calls[i].returned
			&& pefrun.calls[i].r1 == pefrun.calls[i].r1_in);
	cfm_upp_destroy(&upp);
}

static void run_unadapted(void)
{
	struct cfm_upp upp;
	struct cfm_bridge_env env;
	uint8_t b[FX_MAX];
	struct cfm_fragment f;
	struct cfm_error err;
	size_t len = fx_adapt(b, "lfind");
	char msg[300];

	pefrun_reset();
	cfm_upp_init(&upp, pefrun_cfm_host());
	memset(&env, 0, sizeof env);
	env.host = pefrun_cfm_host();
	env.upp = &upp;
	env.call = pefrun_invoke;
	pefrun_set_bridge_env(&env);
	CHECK("cfm_prepare refuses lfind, which takes a procedure pointer and has no adapter", cfm_prepare(b, len, pefrun_cfm_host(),
		&f, &err) != CFM_OK);
	cfm_error_message(&err, msg, sizeof msg);
	printf("  cfm_prepare: %s\n", msg);
	CHECK("and says which symbol and which parameter", strstr(msg, "parameter 4 of \"lfind\" in \"StdCLib\"") != NULL);
	CHECK("so that nothing ran", pefrun.call_count == 0 && pefrun.bridge_call_count == 0);
	cfm_upp_destroy(&upp);
}

int main(int argc, char **argv)
{
	int i, unadapted = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=no-pool") == 0)
			mutate_no_pool = 1;
		else if (strcmp(argv[i], "--gate") == 0)
			use_gate = 1;
		else if (strcmp(argv[i], "unadapted") == 0)
			unadapted = 1;
		else if (strcmp(argv[i], "sort") != 0) {
			fprintf(stderr, "usage: test_pef_adapt [--gate] [--mutate=no-pool] [sort|unadapted]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_adapt: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	if (unadapted)
		run_unadapted();
	else
		run_sort();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
