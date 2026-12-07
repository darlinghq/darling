/* SPDX-License-Identifier: GPL-3.0-only */
/* The whole chain of GetSharedLibrary and FindSymbol on the build machine, without Darwin: the dispatch of
   CarbonCore's hook (CFMLoaderHook.c), LaunchCFMApp's adapter (cfm_fragments_carbon.c) and the connection table
   (cfm_fragments.c) on a fake host. Pascal strings go in, a transition vector comes out. */
#include "CFMLoaderHook.h"
#include "cfm_bridge.h"
#include "cfm_fragments_carbon.h"
#include "cfm_test.h"

#define TVECT_AT 0x30000000u

static uint8_t vectors[4][8];
static unsigned vector_calls;
static int library_ok = 1;

static int fake_open(void *ctx, const char *path)
{
	(void)ctx; (void)path;
	return library_ok;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path;
	if (strcmp(name, "write") != 0)
		return 0;
	*address = 0x12345678u;
	return 1;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (vector_calls == 4)
		return 0;
	*host = vectors[vector_calls];
	*address = TVECT_AT + 8 * vector_calls++;
	return 1;
}

static uint32_t be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

int main(void)
{
	static const uint8_t std[] = "\x07" "StdCLib", nothing[] = "\x09" "NoSuchLib", write_name[] = "\x05" "write";
	struct cfm_host host = { .open_library = fake_open, .lookup = fake_lookup, .alloc_tvect = fake_tvect };
	struct cfm_fragments f;
	void *connection, *address, *std_connection, *again;
	uint8_t err[256], cls = 0;

	if (!cfm_fragments_init(&f, &host))
		return 2;
	CHECK("nothing registered: the library is not found", __cfm_get_shared_library(std, 0x70777063, 1,
		&connection, err) == CFM_HOOK_NO_LIBRARY_ERR && connection == NULL);

	cfm_fragments_register_with_carbon(&f, __cfm_register_fragment_loader);
	CHECK("registered: StdCLib connects", __cfm_get_shared_library(std, 0x70777063, 1, &connection,
		err) == 0 && connection != NULL && err[0] == 0);
	std_connection = connection;
	CHECK("FindSymbol finds write: a vector {libSystem's write, 0} of class 2, a transition vector", __cfm_find_symbol(
		connection, write_name, &address, &cls) == 0 && cls == CFM_SYMBOL_TVECT
		&& (uintptr_t)address == TVECT_AT && be32(vectors[0]) == 0x12345678u && be32(vectors[0] + 4) == 0);
	CHECK("the options reach the table: kFindCFrag finds the connection, a private copy is another one",
		__cfm_get_shared_library(std, 0x70777063, 2, &again, err) == 0 && again == std_connection
		&& __cfm_get_shared_library(std, 0x70777063, 5, &again, err) == 0 && again != NULL && again != std_connection);
	CHECK("a library that is not there fails and errMessage names it", __cfm_get_shared_library(nothing,
		0x70777063, 1, &connection, err) == CFM_FRAG_NO_LIBRARY && connection == NULL
		&& err[0] == 9 && memcmp(err + 1, "NoSuchLib", 9) == 0);
	CHECK("a connection that is not the table's is cfragConnectionIDErr", __cfm_find_symbol(&host, write_name,
		&address, &cls) == CFM_FRAG_CONNECTION && address == NULL);
	CHECK("an unknown symbol is not found", __cfm_find_symbol(std_connection, nothing, &address, &cls)
		== CFM_FRAG_NO_SYMBOL);

	__cfm_register_fragment_loader(NULL);
	cfm_fragments_destroy(&f);
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
