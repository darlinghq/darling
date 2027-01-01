/* SPDX-License-Identifier: GPL-3.0-only */
/* The registration hook of CarbonCore's PowerPC slice (src/frameworks/CoreServices/src/CarbonCore/CFMLoaderHook.c):
   what GetSharedLibrary and FindSymbol answer with no loader, how they hand a registered loader the call, and what
   they report back. Runs on the build machine; CodeFragments.cpp only forwards to these functions. */
#include <stdio.h>
#include <string.h>

#include "CFMLoaderHook.h"

static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

enum { SYMBOL_CLASS_TVECT = 2, CONNECTION = 0x1000 };

struct seen {
	unsigned get_calls, find_calls;
	char name[300];
	uint32_t arch, options;
	void *connection;
	int16_t get_result, find_result;
};

static char connection_object[8];

static int16_t fake_get(void *ctx, const char *name, uint32_t arch, uint32_t options, void **connection)
{
	struct seen *s = ctx;

	s->get_calls++;
	snprintf(s->name, sizeof s->name, "%s", name);
	s->arch = arch;
	s->options = options;
	if (s->get_result == 0)
		*connection = connection_object;
	return s->get_result;
}

static int16_t fake_find(void *ctx, void *connection, const char *name, void **address, uint8_t *symbol_class)
{
	struct seen *s = ctx;

	s->find_calls++;
	s->connection = connection;
	snprintf(s->name, sizeof s->name, "%s", name);
	if (s->find_result == 0) {
		*address = (void *)(uintptr_t)0x12345678u;
		*symbol_class = SYMBOL_CLASS_TVECT;
	}
	return s->find_result;
}

static int16_t fake_count(void *ctx, void *connection, uint32_t *count)
{
	(void)ctx;
	if (connection != connection_object)
		return CFM_HOOK_CONNECTION_ID_ERR;
	*count = 3;
	return 0;
}

static int16_t fake_ind(void *ctx, void *connection, uint32_t index, char name[256], void **address, uint8_t *symbol_class)
{
	(void)ctx; (void)connection;
	if (index >= 3)
		return CFM_HOOK_NO_SYMBOL_ERR;
	strcpy(name, "main");
	*address = (void *)(uintptr_t)(0x100u + index);
	*symbol_class = SYMBOL_CLASS_TVECT;
	return 0;
}

/* CountSymbols and GetIndSymbol, with a loader that lists three */
static void symbol_lists(void)
{
	static const struct cfm_fragment_loader lists = { .count_symbols = fake_count, .get_ind_symbol = fake_ind };
	uint8_t name[256], cls = 0xEE;
	void *address = NULL;
	int32_t count = -1;

	__cfm_register_fragment_loader(NULL);
	CHECK("no loader: CountSymbols has no connection", __cfm_count_symbols(connection_object, &count) == CFM_HOOK_CONNECTION_ID_ERR
		&& count == -1);
	__cfm_register_fragment_loader(&lists);
	CHECK("CountSymbols", __cfm_count_symbols(connection_object, &count) == 0 && count == 3);
	CHECK("CountSymbols with no place for the count", __cfm_count_symbols(connection_object, NULL) == CFM_HOOK_PARAM_ERR);
	CHECK("GetIndSymbol gives a Pascal name", __cfm_get_ind_symbol(connection_object, 2, name, &address, &cls) == 0 && name[0] == 4
		&& memcmp(name + 1, "main", 4) == 0 && address == (void *)(uintptr_t)0x102u && cls == SYMBOL_CLASS_TVECT);
	CHECK("GetIndSymbol past the end", __cfm_get_ind_symbol(connection_object, 3, name, &address, &cls) == CFM_HOOK_NO_SYMBOL_ERR);
	CHECK("GetIndSymbol of a negative index", __cfm_get_ind_symbol(connection_object, -1, name, &address, &cls)
		== CFM_HOOK_NO_SYMBOL_ERR);
	__cfm_register_fragment_loader(NULL);
}

/* a Pascal string of n bytes of c */
static void pascal_of(uint8_t *out, unsigned n, char c)
{
	out[0] = (uint8_t)n;
	memset(out + 1, c, n);
}

int main(void)
{
	static const uint8_t lib[] = "\x08" "StdCLib!";
	static const uint8_t sym[] = "\x05" "write";
	struct seen seen;
	struct cfm_fragment_loader loader = { &seen, fake_get, fake_find };
	void *connection = (void *)1, *address = (void *)1;
	uint8_t err[256], cls = 0xEE, long_name[257];

	/* no loader registered */
	memset(err, 0xEE, sizeof err);
	CHECK("no loader: the library is not found", __cfm_get_shared_library(lib, 0x70777063, 1, &connection,
		err) == CFM_HOOK_NO_LIBRARY_ERR);
	CHECK("and the outputs are cleared", connection == NULL && 1);
	CHECK("and errMessage names the library", err[0] == 8 && memcmp(err + 1, "StdCLib!", 8) == 0);
	CHECK("no loader: the connection is not valid", __cfm_find_symbol((void *)CONNECTION, sym, &address, &cls)
		== CFM_HOOK_CONNECTION_ID_ERR && address == NULL && cls == 0xEE);
	CHECK("errMessage and symClass may be NULL", __cfm_get_shared_library(lib, 0x70777063, 1, &connection,
		NULL) == CFM_HOOK_NO_LIBRARY_ERR && __cfm_find_symbol((void *)CONNECTION, sym, &address,
		NULL) == CFM_HOOK_CONNECTION_ID_ERR);

	/* a registered loader gets the call */
	memset(&seen, 0, sizeof seen);
	__cfm_register_fragment_loader(&loader);
	connection = NULL;
	memset(err, 0xEE, sizeof err);
	CHECK("registered: the call goes through", __cfm_get_shared_library(lib, 0x70777063, 5, &connection,
		err) == 0 && seen.get_calls == 1);
	CHECK("with the name as a C string, the architecture and the options", strcmp(seen.name, "StdCLib!") == 0
		&& seen.arch == 0x70777063 && seen.options == 5);
	CHECK("and its connection comes back, with no main address", connection == connection_object
		&& 1);
	CHECK("errMessage is empty on success", err[0] == 0);
	CHECK("FindSymbol reaches the loader with the connection and the name", __cfm_find_symbol(connection, sym,
		&address, &cls) == 0 && seen.find_calls == 1 && seen.connection == connection_object
		&& strcmp(seen.name, "write") == 0);
	CHECK("the address and the symbol class are reported", address == (void *)(uintptr_t)0x12345678u
		&& cls == SYMBOL_CLASS_TVECT);
	CHECK("a NULL symClass is allowed", __cfm_find_symbol(connection, sym, &address, NULL) == 0);

	/* a loader's error is the call's, and nothing leaks out */
	seen.get_result = -2804 + 1;
	CHECK("the loader's error comes back", __cfm_get_shared_library(lib, 0x70777063, 1, &connection,
		err) == -2803 && connection == NULL && err[0] == 8);
	seen.find_result = -2802;
	address = (void *)1; cls = 0xEE;
	CHECK("FindSymbol's too, with no address and the class untouched", __cfm_find_symbol(connection_object, sym,
		&address, &cls) == -2802 && address == NULL && cls == 0xEE);

	/* names that are not strings the loader may see */
	seen.get_result = seen.find_result = 0;
	seen.get_calls = seen.find_calls = 0;
	pascal_of(long_name, 63, 'a');
	CHECK("a Str63 of 63 bytes is accepted", __cfm_get_shared_library(long_name, 0x3F3F3F3F, 1, &connection,
		err) == 0 && strlen(seen.name) == 63);
	pascal_of(long_name, 64, 'a');
	CHECK("64 bytes are not a Str63: paramErr, and the loader is not called", __cfm_get_shared_library(long_name,
		0x3F3F3F3F, 1, &connection, err) == CFM_HOOK_PARAM_ERR && seen.get_calls == 1
		&& connection == NULL && err[0] == 0);
	CHECK("no name is paramErr", __cfm_get_shared_library(NULL, 0x3F3F3F3F, 1, &connection, err)
		== CFM_HOOK_PARAM_ERR && seen.get_calls == 1);
	pascal_of(long_name, 4, 'a');
	long_name[3] = 0;
	CHECK("a NUL inside the name is paramErr: a C string would cut it", __cfm_get_shared_library(long_name,
		0x3F3F3F3F, 1, &connection, err) == CFM_HOOK_PARAM_ERR && seen.get_calls == 1);
	pascal_of(long_name, 255, 'b');
	CHECK("a Str255 symbol name of 255 bytes is accepted", __cfm_find_symbol(connection_object, long_name,
		&address, &cls) == 0 && strlen(seen.name) == 255);
	CHECK("no symbol name is paramErr", __cfm_find_symbol(connection_object, NULL, &address, &cls)
		== CFM_HOOK_PARAM_ERR && seen.find_calls == 1);
	long_name[1] = 0;
	CHECK("a NUL inside the symbol name is cfragNoSymbolErr: no symbol has one", __cfm_find_symbol(connection_object,
		long_name, &address, &cls) == CFM_HOOK_NO_SYMBOL_ERR && seen.find_calls == 1);

	/* errMessage may be the buffer that holds libName: the name is read before errMessage is cleared */
	{
		uint8_t shared[64] = "\x08" "StdCLib!";

		seen.get_result = -2803;
		CHECK("errMessage that is libName's own buffer still ends up holding the name", __cfm_get_shared_library(shared,
			0x70777063, 1, &connection, shared) == -2803 && strcmp(seen.name, "StdCLib!") == 0 && shared[0] == 8
			&& memcmp(shared + 1, "StdCLib!", 8) == 0);
		seen.get_result = 0;
	}

	/* NULL removes the loader */
	__cfm_register_fragment_loader(NULL);
	CHECK("unregistered again: the errors of no loader", __cfm_get_shared_library(lib, 0x70777063, 1,
		&connection, err) == CFM_HOOK_NO_LIBRARY_ERR && __cfm_find_symbol(connection_object, sym,
		&address, &cls) == CFM_HOOK_CONNECTION_ID_ERR);

	symbol_lists();
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
