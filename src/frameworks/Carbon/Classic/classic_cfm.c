/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_cfm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CFM_NAME_MAX 63      /* Str63 */
#define CFM_SYMBOL_MAX 255   /* Str255 */

static const struct { const char *name; unsigned nargs; } selectors[CLASSIC_CFM_MAX_SELECTOR + 1] = {
	{ NULL, 0 },
	{ "GetSharedLibrary", 6 }, { "GetDiskFragment", 8 }, { "GetMemFragment", 7 }, { "CloseConnection", 1 },
	{ "FindSymbol", 4 }, { "CountSymbols", 2 }, { "GetIndSymbol", 5 },
};

const char *classic_cfm_name(unsigned selector)
{
	return selector >= 1 && selector <= CLASSIC_CFM_MAX_SELECTOR ? selectors[selector].name : NULL;
}

unsigned classic_cfm_nargs(unsigned selector)
{
	return selector >= 1 && selector <= CLASSIC_CFM_MAX_SELECTOR ? selectors[selector].nargs : 0;
}

int classic_cfm_init(struct classic_cfm *c, const struct cfm_host *host)
{
	memset(c, 0, sizeof *c);
	return cfm_fragments_init(&c->fragments, host);
}

void classic_cfm_destroy(struct classic_cfm *c)
{
	cfm_fragments_destroy(&c->fragments);
	free(c->ids);
}

struct cfm_connection *classic_cfm_connection(const struct classic_cfm *c, uint32_t id)
{
	size_t i;

	for (i = 0; id != 0 && i < c->count; i++)
		if (c->ids[i].id == id)
			return c->ids[i].connection;
	return NULL;
}

/* The ID of a connection: the one it has, else the next of the counter. 0 if there is no memory or the counter is spent (an ID is never reused). */
static uint32_t id_of(struct classic_cfm *c, struct cfm_connection *connection)
{
	struct classic_cfm_id *grown;
	size_t i;

	for (i = 0; i < c->count; i++)
		if (c->ids[i].connection == connection)
			return c->ids[i].id;
	if (c->last_id == UINT32_MAX)
		return 0;
	if (c->count == c->capacity) {
		size_t capacity = c->capacity != 0 ? 2 * c->capacity : 8;

		grown = realloc(c->ids, capacity * sizeof *grown);
		if (grown == NULL)
			return 0;
		c->ids = grown;
		c->capacity = capacity;
	}
	c->ids[c->count].id = ++c->last_id;
	c->ids[c->count++].connection = connection;
	return c->last_id;
}

/* The name in the Pascal string at p, of at most max bytes, as a C string in out (max + 1 bytes). Zero for NIL, a longer one and one
   with a NUL inside, which a C string would cut short (the PowerPC hook refuses the same). */
static int pascal_name(const uint8_t *p, unsigned max, char *out)
{
	if (p == NULL || p[0] > max || memchr(p + 1, 0, p[0]) != NULL)
		return 0;
	memcpy(out, p + 1, p[0]);
	out[p[0]] = 0;
	return 1;
}

/* Reads the table without its lock: the engine thread is the only caller, with the engine lock held.
   A connection of the table that is gone has no ID any more: its memory may come back as another connection (GUESS C93) */
static void forget_if_gone(struct classic_cfm *c, struct cfm_connection *connection)
{
	size_t i;

	for (i = 0; i < c->fragments.count; i++)
		if (c->fragments.connections[i] == connection)
			return;
	for (i = 0; i < c->count; i++)
		if (c->ids[i].connection == connection) {
			memmove(c->ids + i, c->ids + i + 1, (c->count - i - 1) * sizeof *c->ids);
			c->count--;
			return;
		}
}

/* The ID for a connection the core has just made or used. With none, the use that call took is given back before it fails (the call
   with kFindCFrag took none), so that a failed call leaves the table as it was. */
static uint32_t id_or_release(struct classic_cfm *c, struct cfm_connection *connection, uint32_t options)
{
	uint32_t id = id_of(c, connection);

	if (id == 0 && options != CFM_LOAD_FIND)
		cfm_close_connection(&c->fragments, connection);
	return id;
}

/* GetSharedLibrary(library, arch, flags, *connID, *mainAddr, errName): a is the parameters, first to last */
static int16_t get_shared_library(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	const uint8_t *library = cg_ptr(env, a[0]);
	uint8_t *cidp = cg_ptr(env, a[3]), *mainp = cg_ptr(env, a[4]), *err_name = cg_ptr(env, a[5]);
	struct cfm_connection *connection = NULL;
	char name[CFM_NAME_MAX + 1];
	uint32_t id;
	int16_t result;

	if (cidp == NULL || !pascal_name(library, CFM_NAME_MAX, name))
		return CFM_FRAG_PARAM;
	result = cfm_get_shared_library(&c->fragments, name, a[1], a[2], &connection);
	if (result == CFM_FRAG_OK) {
		if ((id = id_or_release(c, connection, a[2])) == 0)
			return CFM_FRAG_NO_MEMORY;
		classic_put32(cidp, id);
		if (mainp != NULL)
			classic_put32(mainp, 0);   /* "not used" (GUESS C92) */
	} else if (err_name != NULL) {
		err_name[0] = library[0];
		memcpy(err_name + 1, name, library[0]);
	}
	return result;
}

/* CloseConnection(*connID): the ID is read from, and on success zeroed in, the caller's variable (GUESS C93) */
static int16_t close_connection(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	uint8_t *cidp = cg_ptr(env, a[0]);
	struct cfm_connection *connection;
	int16_t result;

	if (cidp == NULL)
		return CFM_FRAG_PARAM;
	if ((connection = classic_cfm_connection(c, classic_get32(cidp))) == NULL)
		return CFM_FRAG_CONNECTION;
	result = cfm_close_connection(&c->fragments, connection);
	if (result == CFM_FRAG_OK) {
		forget_if_gone(c, connection);
		classic_put32(cidp, 0);
	}
	return result;
}

/* FindSymbol(connID, name, *address, *class); 0 for a call that is not served, with why */
static int find_symbol(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[], int16_t *result, char *why, size_t cap)
{
	const uint8_t *symbol = cg_ptr(env, a[1]);
	uint8_t *addressp = cg_ptr(env, a[2]), *classp = cg_ptr(env, a[3]);
	struct cfm_connection *connection = classic_cfm_connection(c, a[0]);
	char name[CFM_SYMBOL_MAX + 1];
	uint32_t address;
	uint8_t symbol_class;

	if (!pascal_name(symbol, CFM_SYMBOL_MAX, name))
		*result = CFM_FRAG_PARAM;
	else if (connection == NULL)
		*result = CFM_FRAG_CONNECTION;
	else if (connection->fragment == NULL) {
		snprintf(why, cap, "FindSymbol \"%s\" of the library %s: the classic image has no import stubs for its symbols yet", name,
			connection->library);
		return 0;
	} else if ((*result = cfm_find_symbol(&c->fragments, connection, name, &address, &symbol_class)) == CFM_FRAG_OK) {
		if (addressp != NULL)
			classic_put32(addressp, address);
		if (classp != NULL)
			*classp = symbol_class;
	}
	return 1;
}

int classic_cfm_serve(struct classic_cfm *c, const struct classic_glue_env *env, uint32_t sp, uint32_t *pop, char *why, size_t cap)
{
	unsigned selector = classic_get16(cg_host(env, sp + 4)), n = classic_cfm_nargs(selector), i;
	uint32_t a[8];
	int16_t result;

	if (n == 0) {
		snprintf(why, cap, "CodeFragmentDispatch selector %u is not a Code Fragment Manager routine", selector);
		return 0;
	}
	if (selector != 1 && selector != 4 && selector != 5) {
		snprintf(why, cap, "%s (CodeFragmentDispatch selector %u) is not served", classic_cfm_name(selector), selector);
		return 0;
	}
	for (i = 0; i < n; i++)
		a[i] = classic_get32(cg_host(env, sp + 6 + 4 * (n - 1 - i)));
	if (selector == 1)
		result = get_shared_library(c, env, a);
	else if (selector == 4)
		result = close_connection(c, env, a);
	else if (!find_symbol(c, env, a, &result, why, cap))
		return 0;
	classic_put16(cg_host(env, sp + 6 + 4 * n), (uint16_t)result);
	*pop = 2 + 4 * n;
	return 1;
}
