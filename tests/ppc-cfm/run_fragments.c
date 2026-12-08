/* SPDX-License-Identifier: GPL-3.0-only */
/* GetSharedLibrary and FindSymbol, end to end on the PowerPC harness (pefrun.c): the dispatch of CarbonCore's hook,
   LaunchCFMApp's adapter and its connection table, with Pascal strings in, and the transition vector that comes out
   called through the interpreter the way a CFM caller calls it. The routines behind the vectors are the harness's:
   InterfaceLib's InitCursor is the bridge routine of cfm_bridge.c, StdCLib's write the trap stub of pefrun.c.
   Usage: test_pef_fragments [--mutate=skip-trap|bad-toc]
   A mutant breaks one thing a run must notice; its ctest entry passes only if the named check then fails. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "CFMLoaderHook.h"
#include "cfm_fragments_carbon.h"
#include "pefrun.h"

static int checks, failures, mutate_skip_trap, mutate_bad_toc;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: fragments: %s\n", name); \
	else { printf("FAIL: fragments: %s\n", name); failures++; } \
} while (0)

static unsigned cursor_calls;
static uint32_t the_port_at;

static void fake_init_cursor(void *ctx)
{
	(void)ctx;
	cursor_calls++;
}

static const uint8_t interface_lib[] = "\x0C" "InterfaceLib", std_lib[] = "\x07" "StdCLib",
	init_cursor[] = "\x0A" "InitCursor", write_name[] = "\x05" "write", no_such[] = "\x06" "Nothing";

enum { ARCH_PPC = 0x70777063, REFERENCE = 1, TVECT = 2, NO_SYMBOL = -2802 };
#define WRITE_STUB_FAILS 0xFFFFFFFFu  /* also what a guest that did not return gives; pefrun.calls[0].ran tells them apart */

static uint32_t address_of(const void *p)
{
	return (uint32_t)(uintptr_t)p;
}

/* a vector as the guest finds it: its first word is the entry, the second the TOC base */
static void mutate_vector(uint32_t vector)
{
	if (mutate_skip_trap)  /* the entry is two instructions late: the stub's sc never runs */
		pefrun_put32(pefrun_host(vector), pefrun_be32(pefrun_host(vector)) + 8);
	if (mutate_bad_toc)
		pefrun_put32(pefrun_host(vector + 4), 0x1234u);
}

static void run(void)
{
	struct cfm_bridge_env env = { .init_cursor = fake_init_cursor, .the_port_at = &the_port_at };
	struct cfm_fragments f;
	void *conn, *address;
	uint8_t err[256], cls = 0xEE;
	uint32_t vector, entry;

	pefrun_reset();
	pefrun_set_bridge_env(&env);
	if (!cfm_fragments_init(&f, pefrun_cfm_host())) {
		printf("cfm_fragments_init failed\n");
		exit(2);
	}
	cfm_fragments_register_with_carbon(&f, __cfm_register_fragment_loader);

	/* InterfaceLib: bridge routines, no Mach-O image */
	CHECK("GetSharedLibrary finds InterfaceLib", __cfm_get_shared_library(interface_lib, ARCH_PPC, REFERENCE,
		&conn, err) == 0 && conn != NULL);
	CHECK("FindSymbol finds InitCursor as a transition vector", __cfm_find_symbol(conn, init_cursor, &address,
		&cls) == 0 && cls == TVECT && address != NULL);
	CHECK("and a name it has no bridge routine for is fragSymbolNotFound", __cfm_find_symbol(conn, no_such,
		&address, &cls) == NO_SYMBOL);
	CHECK("no call has run yet", pefrun.call_count == 0 && cursor_calls == 0);
	__cfm_find_symbol(conn, init_cursor, &address, &cls);
	vector = address_of(address);
	mutate_vector(vector);
	pefrun_cfm_host()->call(NULL, vector, 0);
	CHECK("the guest call ran and came back", pefrun.call_count == 1 && pefrun.calls[0].returned);
	CHECK("the vector's TOC word is 0, as for any import of a Mach-O routine", pefrun_be32(pefrun_host(vector + 4))
		== 0 && pefrun.calls[0].r2_in == 0);
	CHECK("it reached the bridge routine InitCursor once", pefrun.bridge_call_count == 1
		&& strcmp(pefrun.bridge_calls[0]->name, "InitCursor") == 0 && cursor_calls == 1);

	/* StdCLib: libSystem's write, a stub of the harness that answers -1 for the arguments the harness gives */
	pefrun_reset();
	pefrun_set_bridge_env(&env);
	__cfm_register_fragment_loader(NULL);
	cfm_fragments_destroy(&f);
	if (!cfm_fragments_init(&f, pefrun_cfm_host())) {
		printf("cfm_fragments_init failed\n");
		exit(2);
	}
	cfm_fragments_register_with_carbon(&f, __cfm_register_fragment_loader);
	CHECK("GetSharedLibrary finds StdCLib", __cfm_get_shared_library(std_lib, ARCH_PPC, REFERENCE, &conn,
		err) == 0);
	CHECK("FindSymbol finds write", __cfm_find_symbol(conn, write_name, &address, &cls) == 0 && cls == TVECT);
	vector = address_of(address);
	entry = pefrun_be32(pefrun_host(vector));
	CHECK("whose entry is the harness's stub for write: li r0,1 then sc", pefrun_be32(pefrun_host(entry))
		== (0x38000000u | 1) && pefrun_be32(pefrun_host(entry + 4)) == 0x44000002u);
	mutate_vector(vector);
	CHECK("calling the vector reaches the stub, whose write fails on the harness's arguments",
		pefrun_cfm_host()->call(NULL, vector, 1) == WRITE_STUB_FAILS && pefrun.calls[0].ran);
	CHECK("and the guest came back with no output", pefrun.calls[0].returned && pefrun.out_len == 0);

	__cfm_register_fragment_loader(NULL);
	cfm_fragments_destroy(&f);
}

int main(int argc, char **argv)
{
	int i;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--mutate=skip-trap") == 0)
			mutate_skip_trap = 1;
		else if (strcmp(argv[i], "--mutate=bad-toc") == 0)
			mutate_bad_toc = 1;
		else {
			fprintf(stderr, "usage: test_pef_fragments [--mutate=skip-trap|bad-toc]\n");
			return 2;
		}
	}
	if (!pefrun_init()) {
		fprintf(stderr, "test_pef_fragments: cannot map guest memory or the backend's ABI version differs\n");
		return 2;
	}
	alarm(20);
	run();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
