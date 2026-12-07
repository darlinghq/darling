/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_fragments.h"

#include <stdlib.h>
#include <string.h>

static char *copy_string(const char *s)
{
	size_t n = strlen(s) + 1;
	char *copy = malloc(n);

	return copy != NULL ? memcpy(copy, s, n) : NULL;
}

int cfm_fragments_init(struct cfm_fragments *f, const struct cfm_host *host)
{
	memset(f, 0, sizeof *f);
	if (pthread_mutex_init(&f->lock, NULL) != 0)
		return 0;
	f->resolve.host = host;
	cfm_resolver(&f->resolve, &f->resolver);
	return 1;
}

void cfm_fragments_destroy(struct cfm_fragments *f)
{
	size_t i, j;

	for (i = 0; i < f->count; i++) {
		for (j = 0; j < f->connections[i]->symbol_count; j++)
			free(f->connections[i]->symbols[j].name);
		free(f->connections[i]->symbols);
		free(f->connections[i]->library);
		free(f->connections[i]);
	}
	free(f->connections);
	pthread_mutex_destroy(&f->lock);
}

static struct cfm_connection *connection_of(struct cfm_fragments *f, const char *name)
{
	size_t i;

	for (i = 0; i < f->count; i++)
		if (strcmp(f->connections[i]->library, name) == 0)
			return f->connections[i];
	return NULL;
}

/* A new connection to the library called name, appended to the table; NULL if out of memory */
static struct cfm_connection *add_connection(struct cfm_fragments *f, const char *name)
{
	struct cfm_connection *c, **grown;

	if (f->count == f->capacity) {
		size_t capacity = f->capacity != 0 ? 2 * f->capacity : 8;

		grown = realloc(f->connections, capacity * sizeof *grown);
		if (grown == NULL)
			return NULL;
		f->connections = grown;
		f->capacity = capacity;
	}
	c = calloc(1, sizeof *c);
	if (c == NULL)
		return NULL;
	c->library = copy_string(name);
	if (c->library == NULL) {
		free(c);
		return NULL;
	}
	f->connections[f->count++] = c;
	return c;
}

int16_t cfm_get_shared_library(struct cfm_fragments *f, const char *name, uint32_t arch, uint32_t options,
	struct cfm_connection **connection)
{
	struct pef_import_library lib;
	struct cfm_connection *c = NULL;
	int16_t result = CFM_FRAG_OK;

	if (options != CFM_LOAD_REFERENCE && options != CFM_LOAD_FIND && options != CFM_LOAD_PRIVATE)
		return CFM_FRAG_PARAM;
	if (arch != CFM_ARCH_POWERPC && arch != CFM_ARCH_ANY)
		return CFM_FRAG_NO_LIBRARY;
	memset(&lib, 0, sizeof lib);
	lib.name = name;
	pthread_mutex_lock(&f->lock);
	if (options != CFM_LOAD_PRIVATE)
		c = connection_of(f, name);
	if (c == NULL && options == CFM_LOAD_FIND)
		result = CFM_FRAG_NO_LIBRARY;
	else if (c == NULL) {
		if (!f->resolver.find_library(&f->resolve, &lib))
			result = f->resolve.miss.reason == CFM_MISS_LOAD ? CFM_FRAG_LIB_CONN : CFM_FRAG_NO_LIBRARY;
		else if ((c = add_connection(f, name)) == NULL)
			result = CFM_FRAG_NO_MEMORY;
	}
	pthread_mutex_unlock(&f->lock);
	if (result == CFM_FRAG_OK)
		*connection = c;
	return result;
}

static int is_runtime_name(const struct cfm_connection *c, const char *name)
{
	return strcmp(c->library, "StdCLib") == 0 && cfm_stdclib_kind(name) != CFM_STDCLIB_NONE;
}

/* Remembers the vector for name, so that asking again answers with it and the host's vectors are not used up */
static int cache_symbol(struct cfm_connection *c, const char *name, uint32_t address)
{
	struct cfm_symbol_cache *grown;
	char *copy = copy_string(name);

	if (copy == NULL)
		return 0;
	if (c->symbol_count == c->symbol_capacity) {
		size_t capacity = c->symbol_capacity != 0 ? 2 * c->symbol_capacity : 8;

		grown = realloc(c->symbols, capacity * sizeof *grown);
		if (grown == NULL) {
			free(copy);
			return 0;
		}
		c->symbols = grown;
		c->symbol_capacity = capacity;
	}
	c->symbols[c->symbol_count].name = copy;
	c->symbols[c->symbol_count++].address = address;
	return 1;
}

int16_t cfm_find_symbol(struct cfm_fragments *f, const struct cfm_connection *connection, const char *name,
	uint32_t *address, uint8_t *symbol_class)
{
	struct pef_import_library lib;
	struct pef_import_symbol sym;
	struct cfm_connection *c = NULL;
	uint32_t found = 0;
	int16_t result = CFM_FRAG_OK;
	size_t i;

	memset(&lib, 0, sizeof lib);
	memset(&sym, 0, sizeof sym);
	sym.name = name;
	sym.symbol_class = PEF_SYMBOL_TVECT;
	pthread_mutex_lock(&f->lock);
	for (i = 0; i < f->count; i++)
		if (f->connections[i] == connection)
			c = f->connections[i];
	if (c == NULL)
		result = CFM_FRAG_CONNECTION;
	else if (is_runtime_name(c, name))
		result = CFM_FRAG_NO_SYMBOL;
	else {
		for (i = 0; i < c->symbol_count; i++)
			if (strcmp(c->symbols[i].name, name) == 0)
				found = c->symbols[i].address;
		if (found == 0) {
			lib.name = c->library;
			if (!f->resolver.find_symbol(&f->resolve, &lib, &sym, &found))
				result = f->resolve.miss.reason == CFM_MISS_MEMORY ? CFM_FRAG_NO_MEMORY : CFM_FRAG_NO_SYMBOL;
			else if (!cache_symbol(c, name, found))
				result = CFM_FRAG_NO_MEMORY;
		}
	}
	pthread_mutex_unlock(&f->lock);
	if (result == CFM_FRAG_OK) {
		*address = found;
		*symbol_class = CFM_SYMBOL_TVECT;
	}
	return result;
}
