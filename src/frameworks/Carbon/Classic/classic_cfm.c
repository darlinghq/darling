/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_cfm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CFM_NAME_MAX 63   /* Str63 */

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

	if (library == NULL || cidp == NULL || library[0] > CFM_NAME_MAX)
		return CFM_FRAG_PARAM;
	memcpy(name, library + 1, library[0]);
	name[library[0]] = 0;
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

int classic_cfm_serve(struct classic_cfm *c, const struct classic_glue_env *env, uint32_t sp, uint32_t *pop, char *why, size_t cap)
{
	unsigned selector = classic_get16(cg_host(env, sp + 4)), n = classic_cfm_nargs(selector), i;
	uint32_t a[8];
	int16_t result;

	if (n == 0) {
		snprintf(why, cap, "CodeFragmentDispatch selector %u is not a Code Fragment Manager routine", selector);
		return 0;
	}
	if (selector != 1) {
		snprintf(why, cap, "%s (CodeFragmentDispatch selector %u) is not served", classic_cfm_name(selector), selector);
		return 0;
	}
	for (i = 0; i < n; i++)
		a[i] = classic_get32(cg_host(env, sp + 6 + 4 * (n - 1 - i)));
	result = get_shared_library(c, env, a);
	classic_put16(cg_host(env, sp + 6 + 4 * n), (uint16_t)result);
	*pop = 2 + 4 * n;
	return 1;
}
