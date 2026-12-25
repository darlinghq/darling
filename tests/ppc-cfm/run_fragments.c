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

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

/* RT chapter 8, the export hash word */
static uint32_t hash_word(const char *name)
{
	uint32_t acc = 0;
	size_t i, n = strlen(name);

	for (i = 0; i < n; i++)
		acc = ((acc << 1) - (uint32_t)((int32_t)acc >> 16)) ^ (uint8_t)name[i];
	return (uint32_t)n << 16 | ((acc ^ (acc >> 16)) & 0xFFFFu);
}

/* A PowerPC library of one 8-byte data section and a loader section that exports four symbols of the data section, one per class:
   data (1, offset 0), TOC (3, offset 4), glue (4, offset 0) and 5, which PEF does not define (Mac OS Runtime Architectures, chapter 8:
   the container, section and loader headers and the export hash table, one slot). Returns its length. */
enum { CLASS_LIB_DATA = 0x0BADCAFEu, CLASS_LIB_TOC = 0x70C0FFEEu, CLASS_LIB_LEN = 320 };
static const struct { const char *name; uint8_t cls; uint32_t value; } class_exports[] = {
	{ "dataSym", 1, 0 }, { "tocSym", 3, 4 }, { "glueSym", 4, 0 }, { "badSym", 5, 0 },
};
#define CLASS_EXPORTS (sizeof class_exports / sizeof class_exports[0])

static size_t class_lib(uint8_t *b)
{
	uint32_t data_at = 96, loader_at = 112, strings_at = 56, names = 0, hash_at, i, n;
	uint8_t *ld = b + loader_at;

	memset(b, 0, CLASS_LIB_LEN);
	memcpy(b, "Joy!peffpwpc", 12);
	put32(b + 12, 1);  /* format version */
	b[32] = 0; b[33] = 2; b[34] = 0; b[35] = 1;  /* two sections, one instantiated */
	/* section 0, data: name -1, default address 0, lengths 8, at data_at, unpacked data, process share, alignment 4 */
	put32(b + 40, 0xFFFFFFFFu); put32(b + 48, 8); put32(b + 52, 8); put32(b + 56, 8); put32(b + 60, data_at);
	b[64] = 1; b[65] = 1; b[66] = 2;
	put32(b + data_at, CLASS_LIB_DATA); put32(b + data_at + 4, CLASS_LIB_TOC);
	for (i = 0; i < CLASS_EXPORTS; i++) {
		n = (uint32_t)strlen(class_exports[i].name);
		memcpy(ld + strings_at + names, class_exports[i].name, n);
		names += n;
	}
	hash_at = (strings_at + names + 3) & ~3u;
	/* section 1, the loader */
	put32(b + 68, 0xFFFFFFFFu); put32(b + 84, hash_at + 4 + 4 * CLASS_EXPORTS + 10 * CLASS_EXPORTS); put32(b + 88, loader_at);
	b[92] = 4; b[93] = 4; b[94] = 2;
	/* the loader header: no main, init or term; no imports or relocations */
	put32(ld + 0, 0xFFFFFFFFu); put32(ld + 8, 0xFFFFFFFFu); put32(ld + 16, 0xFFFFFFFFu);
	put32(ld + 40, strings_at); put32(ld + 44, hash_at); put32(ld + 48, 0); put32(ld + 52, CLASS_EXPORTS);
	put32(ld + hash_at, (uint32_t)CLASS_EXPORTS << 18);  /* the one slot: every export, from index 0 */
	for (i = 0, names = 0; i < CLASS_EXPORTS; i++) {
		uint8_t *sym = ld + hash_at + 4 + 4 * CLASS_EXPORTS + 10 * i;

		put32(ld + hash_at + 4 + 4 * i, hash_word(class_exports[i].name));
		put32(sym, (uint32_t)class_exports[i].cls << 24 | names);
		put32(sym + 4, class_exports[i].value);
		sym[8] = 0; sym[9] = 0;  /* section 0 */
		names += (uint32_t)strlen(class_exports[i].name);
	}
	return loader_at + hash_at + 4 + 4 * CLASS_EXPORTS + 10 * CLASS_EXPORTS;
}

/* The export classes a native PowerPC program sees through FindSymbol and GetIndSymbol (CarbonCore's hook, LaunchCFMApp's table):
   TOC (3) and glue (4) exports with their class, as a 68k program sees them (LaunchCFMApp GUESS G11), and class 5 not at all */
static void run_classes(void)
{
	static uint8_t lib[CLASS_LIB_LEN];
	struct cfm_bridge_env env = { .init_cursor = fake_init_cursor, .the_port_at = &the_port_at };
	struct cfm_fragments f;
	void *conn = NULL, *address = NULL, *main_address = NULL;
	uint8_t err[256], cls = 0xEE, name[256];
	int32_t count = 0, i, toc_seen = 0, glue_seen = 0, bad_seen = 0;
	size_t len = class_lib(lib);

	pefrun_reset();
	pefrun_set_bridge_env(&env);
	if (len > sizeof lib || !cfm_fragments_init(&f, pefrun_cfm_host())) {
		printf("cfm_fragments_init failed\n");
		exit(2);
	}
	cfm_fragments_register_with_carbon(&f, __cfm_register_fragment_loader);
	CHECK("GetMemFragment prepares the library of four export classes", __cfm_get_mem_fragment(lib, (uint32_t)len,
		(const uint8_t *)"\x08" "ClassLib", REFERENCE, &conn, &main_address, err) == 0 && conn != NULL);
	CHECK("FindSymbol: a data export is class 1, at its data", __cfm_find_symbol(conn, (const uint8_t *)"\x07" "dataSym", &address, &cls)
		== 0 && cls == 1 && address != NULL && pefrun_be32(pefrun_host(address_of(address))) == CLASS_LIB_DATA);
	cls = 0xEE;
	CHECK("a TOC export is class 3 (kTOCCFragSymbol), at its data", __cfm_find_symbol(conn, (const uint8_t *)"\x06" "tocSym", &address,
		&cls) == 0 && cls == 3 && address != NULL && pefrun_be32(pefrun_host(address_of(address))) == CLASS_LIB_TOC);
	cls = 0xEE;
	CHECK("a glue export is class 4 (kGlueCFragSymbol)", __cfm_find_symbol(conn, (const uint8_t *)"\x07" "glueSym", &address, &cls) == 0
		&& cls == 4);
	cls = 0xEE;
	CHECK("an export of class 5, which PEF does not define, is not found", __cfm_find_symbol(conn, (const uint8_t *)"\x06" "badSym",
		&address, &cls) == NO_SYMBOL && cls == 0xEE);
	CHECK("CountSymbols counts all four", __cfm_count_symbols(conn, &count) == 0 && count == 4);
	for (i = 0; i < count; i++) {
		if (__cfm_get_ind_symbol(conn, i, name, &address, &cls) != 0)
			continue;
		toc_seen += name[0] == 6 && memcmp(name + 1, "tocSym", 6) == 0 && cls == 3;
		glue_seen += name[0] == 7 && memcmp(name + 1, "glueSym", 7) == 0 && cls == 4;
		bad_seen += name[0] == 6 && memcmp(name + 1, "badSym", 6) == 0;
	}
	CHECK("GetIndSymbol gives the TOC and glue exports with their class, and not the class 5 one", toc_seen == 1 && glue_seen == 1
		&& bad_seen == 0);
	__cfm_close_connection(conn);
	__cfm_register_fragment_loader(NULL);
	cfm_fragments_destroy(&f);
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
	run_classes();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
