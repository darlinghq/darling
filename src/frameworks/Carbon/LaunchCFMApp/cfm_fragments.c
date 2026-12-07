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
	size_t i;

	for (i = 0; i < f->count; i++) {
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
