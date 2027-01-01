/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_fragments.h"

#include <stdlib.h>

#include "cfm_initblock.h"
#include "cfm_libmap.h"
#include "cfm_run.h"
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
	if (pthread_cond_init(&f->init_done, NULL) != 0) {
		pthread_mutex_destroy(&f->lock);
		return 0;
	}
	f->resolve.host = host;
	cfm_resolver(&f->resolve, &f->resolver);
	return 1;
}

int cfm_fragments_busy(const struct cfm_fragments *f)
{
	return atomic_load((atomic_int *)&f->in_routine) > 0;
}

int cfm_fragments_own_init(struct cfm_fragments *f)
{
	int own;

	pthread_mutex_lock(&f->lock);
	own = f->init_depth != 0 && pthread_equal(f->init_thread, pthread_self()) && (unsigned)atomic_load(&f->in_routine) == f->init_depth;
	pthread_mutex_unlock(&f->lock);
	return own;
}

/* A connection with all it owns: the cached symbols of a library of the table, or its fragment */
static void free_connection(struct cfm_connection *c)
{
	size_t i;

	for (i = 0; i < c->symbol_count; i++)
		free(c->symbols[i].name);
	free(c->symbols);
	free(c->library);
	free(c->file_spec);
	if (c->fragment != NULL && c->program == NULL) {
		cfm_fragment_free(c->fragment);
		free(c->fragment);
	}
	free(c);
}

void cfm_fragments_destroy(struct cfm_fragments *f)
{
	size_t i;

	for (i = 0; i < f->count; i++)
		free_connection(f->connections[i]);
	free(f->connections);
	pthread_cond_destroy(&f->init_done);
	pthread_mutex_destroy(&f->lock);
}

/* With the lock held, at the start of every call: waits while another thread is inside an initialization routine (GUESS G8). That routine
   runs with the lock let go, so this is what keeps a second thread from finding or closing a fragment whose init has not ended, or from
   loading the same one again. The thread that runs the routine passes, which is how its own calls get in. */
static void await_init(struct cfm_fragments *f)
{
	while (f->init_depth != 0 && !pthread_equal(f->init_thread, pthread_self()))
		pthread_cond_wait(&f->init_done, &f->lock);
}

static struct cfm_connection *connection_of(struct cfm_fragments *f, const char *name)
{
	size_t i;

	for (i = 0; i < f->count; i++)
		if (!f->connections[i]->private_copy && strcmp(f->connections[i]->library, name) == 0)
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

int cfm_fragments_add_program(struct cfm_fragments *f, const struct cfm_fragment *fragment, const uint8_t *container,
	uint32_t length)
{
	struct cfm_connection *c;

	pthread_mutex_lock(&f->lock);
	if ((c = add_connection(f, "")) != NULL) {
		c->fragment = (struct cfm_fragment *)fragment;
		c->program = container;
		c->program_length = length;
	}
	pthread_mutex_unlock(&f->lock);
	return c != NULL;
}

struct cfm_connection *cfm_fragments_library(struct cfm_fragments *f, const char *name)
{
	struct cfm_connection *c = connection_of(f, name);

	return c != NULL && c->fragment != NULL ? c : NULL;
}

struct cfm_connection *cfm_fragments_add_library(struct cfm_fragments *f, const char *name, struct cfm_fragment *fragment)
{
	struct cfm_connection *c = add_connection(f, name);

	if (c != NULL) {
		c->fragment = fragment;
		c->uses = 1;
		c->term = fragment->entries.term.present ? fragment->entries.term.address : 0;
		c->init_pending = 1;
	}
	return c;
}

static uint32_t call_init(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t tvect, uint32_t arg);
static void take_out(struct cfm_fragments *f, const struct cfm_connection *c);
static uint8_t *map_bytes(const struct cfm_host *host, uint32_t length, uint32_t *address);

/* With the lock held. Takes the libraries that still wait for their initialization out of the table. */
static void drop_pending(struct cfm_fragments *f)
{
	size_t i = 0;

	while (i < f->count)
		if (f->connections[i]->init_pending) {
			struct cfm_connection *c = f->connections[i];

			take_out(f, c);
			free_connection(c);
		} else
			i++;
}

/* Whether a library that c must be initialized after is still waiting */
static int waits_for_another(const struct cfm_fragments *f, const struct cfm_connection *c)
{
	struct pef_import_library lib;
	uint32_t i;
	size_t k;

	for (i = 0; i < c->fragment->loader.library_count; i++) {
		if (pef_loader_library(&c->fragment->loader, i, &lib) != PEF_OK || !lib.init_before)
			continue;
		for (k = 0; k < f->count; k++)
			if (f->connections[k] != c && f->connections[k]->init_pending && strcmp(f->connections[k]->library, lib.name) == 0)
				return 1;
	}
	return 0;
}

/* With the lock held, which is let go while a routine runs (as get_fragment does) */
static int16_t run_pending(struct cfm_fragments *f, int at_exit)
{
	const struct cfm_host *host = f->resolve.host;

	for (;;) {
		struct cfm_connection *c = NULL;
		struct cfm_fragment *frag;
		uint32_t block_at;
		uint8_t *block;
		size_t i;
		int code = 0;

		/* in the order they were added, which has a library after the ones it imports; libraries that import each other say
		   with an import's initBefore flag which one is first (chapter 8, "Imported Library Description") */
		for (i = 0; i < f->count && c == NULL; i++)
			if (f->connections[i]->init_pending && !waits_for_another(f, f->connections[i]))
				c = f->connections[i];
		for (i = 0; i < f->count && c == NULL; i++)
			if (f->connections[i]->init_pending)
				c = f->connections[i];
		if (c == NULL)
			return CFM_FRAG_OK;
		c->init_pending = 0;
		frag = c->fragment;
		if (f->loaded != NULL && !f->loaded(f->hook_ctx, frag))
			code = CFM_FRAG_NO_MEMORY;
		else if (frag->entries.init.present) {
			block = map_bytes(host, CFM_INIT_BLOCK_AREA + CFM_FSSPEC_SIZE, &block_at);
			if (block == NULL)
				code = CFM_FRAG_NO_MEMORY;
			else {
				cfm_init_block_fill(block, block_at, c->container_at, c->container_length, c->library);
				if (c->file_spec != NULL) {
					memcpy(block + CFM_INIT_BLOCK_AREA, c->file_spec, CFM_FSSPEC_SIZE);
					cfm_init_block_disk(block, block_at + CFM_INIT_BLOCK_AREA, c->container_offset, c->container_length);
				}
				c->initializing = 1;
				if (f->init_depth++ == 0)
					f->init_thread = pthread_self();
				pthread_mutex_unlock(&f->lock);
				atomic_fetch_add(&f->in_routine, 1);
				code = cfm_init_error(call_init(frag, host, frag->entries.init.address, block_at));
				atomic_fetch_sub(&f->in_routine, 1);
				pthread_mutex_lock(&f->lock);
				c->initializing = 0;
				if (--f->init_depth == 0)
					pthread_cond_broadcast(&f->init_done);
			}
		}
		if (code != 0) {
			take_out(f, c);
			free_connection(c);
			drop_pending(f);
			return (int16_t)code;
		}
		if (at_exit && c->term != 0 && host->at_exit != NULL)
			host->at_exit(host->ctx, c->term);
	}
}

int16_t cfm_fragments_run_inits(struct cfm_fragments *f, int at_exit)
{
	int16_t result;

	pthread_mutex_lock(&f->lock);
	result = run_pending(f, at_exit);
	pthread_mutex_unlock(&f->lock);
	return result;
}

int16_t cfm_get_shared_library(struct cfm_fragments *f, const char *name, uint32_t arch, uint32_t options,
	struct cfm_connection **connection)
{
	struct pef_import_library lib;
	struct cfm_connection *c = NULL;
	int16_t result = CFM_FRAG_OK;
	size_t i;

	if (options != CFM_LOAD_REFERENCE && options != CFM_LOAD_FIND && options != CFM_LOAD_PRIVATE)
		return CFM_FRAG_PARAM;
	if (arch != CFM_ARCH_ANY && !(arch == CFM_ARCH_POWERPC && !f->resolve.host->runs_m68k)
		&& !(arch == CFM_ARCH_M68K && (f->resolve.host->runs_m68k || f->resolve.host->m68k_call != NULL)))
		return CFM_FRAG_NO_LIBRARY;
	memset(&lib, 0, sizeof lib);
	lib.name = name;
	pthread_mutex_lock(&f->lock);
	await_init(f);
	if (options != CFM_LOAD_PRIVATE)
		c = connection_of(f, name);
	if (c == NULL && options == CFM_LOAD_FIND)
		result = CFM_FRAG_NO_LIBRARY;
	else if (c == NULL) {
		const char *why = NULL;
		const struct cfm_fragment *own = NULL;
		size_t before = f->count;

		/* a private copy of a library of the program's files is a new one */
		if (options == CFM_LOAD_PRIVATE && cfm_library_group(name) == NULL && f->resolve.host->app_library != NULL)
			own = f->resolve.host->app_library(f->resolve.host->app_libraries, name, 0, 0, 1, &why);
		if (own == NULL && !f->resolver.find_library(&f->resolve, &lib)) {
			result = f->resolve.miss.reason == CFM_MISS_LOAD ? CFM_FRAG_LIB_CONN : CFM_FRAG_NO_LIBRARY;
			drop_pending(f);
		} else {
			/* a fragment the search loaded is in the table already */
			for (i = before; i < f->count; i++)
				if (f->connections[i]->fragment != NULL && strcmp(f->connections[i]->library, name) == 0)
					c = f->connections[i];
			if (c == NULL && (c = add_connection(f, name)) == NULL)
				result = CFM_FRAG_NO_MEMORY;
			else
				c->private_copy = options == CFM_LOAD_PRIVATE;
		}
		if (result == CFM_FRAG_OK && (result = run_pending(f, 0)) != CFM_FRAG_OK)
			c = NULL;
	} else if (options == CFM_LOAD_REFERENCE && c->fragment != NULL)
		c->uses++;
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
	uint8_t found_class = CFM_SYMBOL_TVECT;
	int16_t result = CFM_FRAG_OK;
	size_t i;

	memset(&lib, 0, sizeof lib);
	memset(&sym, 0, sizeof sym);
	sym.name = name;
	sym.symbol_class = PEF_SYMBOL_TVECT;
	pthread_mutex_lock(&f->lock);
	await_init(f);
	for (i = 0; i < f->count; i++)
		if (f->connections[i] == connection)
			c = f->connections[i];
	if (c == NULL)
		result = CFM_FRAG_CONNECTION;
	else if (c->fragment != NULL)
		result = cfm_find_symbol_export(c->fragment, name, &found, &found_class) ? CFM_FRAG_OK : CFM_FRAG_NO_SYMBOL;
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
		*symbol_class = found_class;
	}
	return result;
}

/* the fragment behind a connection, under the table's lock; NULL (and the result) if it is not a fragment of the table */
static const struct cfm_fragment *fragment_of(struct cfm_fragments *f, const struct cfm_connection *connection, int16_t *result)
{
	const struct cfm_fragment *frag = NULL;
	size_t i;

	*result = CFM_FRAG_CONNECTION;
	for (i = 0; i < f->count; i++)
		if (f->connections[i] == connection) {
			*result = f->connections[i]->fragment != NULL ? CFM_FRAG_OK : CFM_FRAG_PARAM;
			frag = f->connections[i]->fragment;
		}
	return frag;
}

int16_t cfm_count_symbols(struct cfm_fragments *f, const struct cfm_connection *connection, uint32_t *count)
{
	int16_t result;
	const struct cfm_fragment *frag;

	pthread_mutex_lock(&f->lock);
	await_init(f);
	frag = fragment_of(f, connection, &result);
	if (frag != NULL)
		*count = cfm_export_count(frag);
	pthread_mutex_unlock(&f->lock);
	return result;
}

int16_t cfm_get_ind_symbol(struct cfm_fragments *f, const struct cfm_connection *connection, uint32_t index, char *name,
	uint32_t *address, uint8_t *symbol_class)
{
	int16_t result;
	const struct cfm_fragment *frag;

	pthread_mutex_lock(&f->lock);
	await_init(f);
	frag = fragment_of(f, connection, &result);
	if (frag != NULL && (index >= cfm_export_count(frag) || !cfm_export_at(frag, index, name, address, symbol_class)))
		result = CFM_FRAG_NO_SYMBOL;
	pthread_mutex_unlock(&f->lock);
	return result;
}

/* a zeroed region of the host's that holds length bytes, with its guest address; the length is rounded up to whole pages */
static uint8_t *map_bytes(const struct cfm_host *host, uint32_t length, uint32_t *address)
{
	uint8_t *at;
	uint64_t pages = ((uint64_t)length + CFM_PAGE_SIZE - 1) / CFM_PAGE_SIZE * CFM_PAGE_SIZE;

	if (pages == 0 || pages > 0xFFFF0000u || !host->map(host->ctx, (uint32_t)pages, &at, address))
		return NULL;
	return at;
}

/* Takes the connection just added, the last one, out of the table again, and frees it */
static void drop_last(struct cfm_fragments *f, struct cfm_connection *c)
{
	f->count--;
	free_connection(c);
}

/* Takes a connection out of the table, wherever it is; it stays allocated */
static void take_out(struct cfm_fragments *f, const struct cfm_connection *c)
{
	size_t i;

	for (i = 0; i < f->count; i++)
		if (f->connections[i] == c) {
			memmove(f->connections + i, f->connections + i + 1, (f->count - i - 1) * sizeof *f->connections);
			f->count--;
			return;
		}
}

static uint32_t call_init(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t tvect, uint32_t arg)
{
	if (f != NULL && f->arch == PEF_ARCH_M68K && host->m68k_call != NULL)
		return host->m68k_call(host->m68k_ctx, tvect, arg);
	return host->call(host->ctx, tvect, arg);
}

static void call_term(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t tvect)
{
	if (f != NULL && f->arch == PEF_ARCH_M68K) {
		if (host->m68k_call0 != NULL) {
			host->m68k_call0(host->m68k_ctx, tvect);
			return;
		}
		if (host->m68k_call != NULL) {
			host->m68k_call(host->m68k_ctx, tvect, 0);
			return;
		}
	}
	host->call(host->ctx, tvect, 0);
}

static int16_t get_fragment(struct cfm_fragments *f, const uint8_t *memory, uint32_t length, const uint8_t *file_spec, uint32_t offset,
	const char *name, uint32_t options, struct cfm_connection **connection, uint32_t *main_address)
{
	const struct cfm_host *host = f->resolve.host;
	struct cfm_connection *c = NULL;
	struct cfm_fragment *frag;
	struct cfm_error err;
	uint32_t container_at, block_at;
	uint8_t *container, *block;
	int16_t result = CFM_FRAG_OK;
	size_t i;

	if (options != CFM_LOAD_REFERENCE && options != CFM_LOAD_FIND && options != CFM_LOAD_PRIVATE)
		return CFM_FRAG_PARAM;
	pthread_mutex_lock(&f->lock);
	await_init(f);
	f->last_error[0] = 0;
	if (options != CFM_LOAD_PRIVATE && name[0] != 0)
		for (i = 0; i < f->count && c == NULL; i++)
			if (f->connections[i]->fragment != NULL && !f->connections[i]->private_copy && strcmp(f->connections[i]->library, name) == 0)
				c = f->connections[i];
	/* the program is a fragment of the process from its launch: a find of a fragment with no name from its container is it */
	if (options == CFM_LOAD_FIND && name[0] == 0)
		for (i = 0; i < f->count && c == NULL; i++)
			if (f->connections[i]->program != NULL && f->connections[i]->program_length == length
				&& memcmp(f->connections[i]->program, memory, length) == 0)
				c = f->connections[i];
	if (c != NULL) {
		if (options == CFM_LOAD_REFERENCE)
			c->uses++;
		goto done;
	}
	if (options == CFM_LOAD_FIND) {
		result = CFM_FRAG_NO_LIBRARY;
		goto out;
	}
	/* the names the resolver keeps point into the container, so it lives in memory of its own */
	container = map_bytes(host, length, &container_at);
	block = map_bytes(host, CFM_INIT_BLOCK_AREA + CFM_FSSPEC_SIZE, &block_at);
	frag = calloc(1, sizeof *frag);
	if (container == NULL || block == NULL || frag == NULL) {
		free(frag);
		result = CFM_FRAG_NO_MEMORY;
		goto out;
	}
	memcpy(container, memory, length);
	if (cfm_prepare_library(container, length, host, frag, &err) != CFM_OK) {
		cfm_error_message(&err, f->last_error, sizeof f->last_error);
		free(frag);
		drop_pending(f);
		/* an import that is not found is the library or the symbol that is missing (cfragNoLibraryErr, cfragNoSymbolErr: Mac OS Runtime
		   Architectures, "Code Fragment Manager Reference"); a container libpef refuses is a format error */
		if (err.miss.reason == CFM_MISS_LIBRARY || err.miss.reason == CFM_MISS_ABSENT)
			result = CFM_FRAG_NO_LIBRARY;
		else if (err.miss.reason == CFM_MISS_SYMBOL)
			result = CFM_FRAG_NO_SYMBOL;
		else
			result = err.status == CFM_ERR_PEF && err.pef != PEF_ERR_SECTION_CONTENTS_BOUNDS ? CFM_FRAG_FORMAT : CFM_FRAG_LIB_CONN;
		goto out;
	}
	if ((result = run_pending(f, 0)) != CFM_FRAG_OK) {
		cfm_fragment_free(frag);
		free(frag);
		goto out;
	}
	if ((c = add_connection(f, name)) == NULL) {
		cfm_fragment_free(frag);
		free(frag);
		result = CFM_FRAG_NO_MEMORY;
		goto out;
	}
	c->fragment = frag;
	c->uses = 1;
	c->private_copy = options == CFM_LOAD_PRIVATE;
	c->term = frag->entries.term.present ? frag->entries.term.address : 0;
	if (f->loaded != NULL && !f->loaded(f->hook_ctx, frag)) {
		drop_last(f, c);
		result = CFM_FRAG_NO_MEMORY;
		goto out;
	}
	if (frag->entries.init.present) {
		int code;

		cfm_init_block_fill(block, block_at, container_at, length, name);
		if (file_spec != NULL) {
			memcpy(block + CFM_INIT_BLOCK_AREA, file_spec, CFM_FSSPEC_SIZE);
			cfm_init_block_disk(block, block_at + CFM_INIT_BLOCK_AREA, offset, length);
		}
		/* the routine runs with the lock let go, so that it can call back in (await_init keeps the other threads out) */
		c->initializing = 1;
		if (f->init_depth++ == 0)
			f->init_thread = pthread_self();
		pthread_mutex_unlock(&f->lock);
		atomic_fetch_add(&f->in_routine, 1);
		code = cfm_init_error(call_init(frag, host, frag->entries.init.address, block_at));
		atomic_fetch_sub(&f->in_routine, 1);
		pthread_mutex_lock(&f->lock);
		f->last_error[0] = 0;   /* a load the routine made may have left its reason: this container was not refused by preparing it */
		c->initializing = 0;
		if (--f->init_depth == 0)
			pthread_cond_broadcast(&f->init_done);
		if (code != 0) {
			/* out of the table (the routine may have loaded others after it) and the lock let go before the hook, as on the close path */
			take_out(f, c);
			pthread_mutex_unlock(&f->lock);
			if (f->released != NULL)
				f->released(f->hook_ctx, frag);
			free_connection(c);
			return (int16_t)code;
		}
	}
done:
	*connection = c;
	*main_address = c->fragment->entries.main.present ? c->fragment->entries.main.address : 0;
out:
	pthread_mutex_unlock(&f->lock);
	return result;
}

int16_t cfm_get_mem_fragment(struct cfm_fragments *f, const uint8_t *memory, uint32_t length, const char *name, uint32_t options,
	struct cfm_connection **connection, uint32_t *main_address)
{
	return get_fragment(f, memory, length, NULL, 0, name, options, connection, main_address);
}

int16_t cfm_get_disk_fragment(struct cfm_fragments *f, const uint8_t *memory, uint32_t length, const uint8_t *file_spec,
	uint32_t offset, const char *name, uint32_t options, struct cfm_connection **connection, uint32_t *main_address)
{
	return get_fragment(f, memory, length, file_spec, offset, name, options, connection, main_address);
}

/* Ends a connection that the caller took out of the table with the lock held, so that no other thread finds it and it is the caller's
   alone; without the lock. The termination routine and the hook still see its fragment. */
static void end_connection(struct cfm_fragments *f, struct cfm_connection *gone)
{
	const struct cfm_host *host = f->resolve.host;

	if (gone->term != 0) {
		atomic_fetch_add(&f->in_routine, 1);
		call_term(gone->fragment, host, gone->term);
		atomic_fetch_sub(&f->in_routine, 1);
	}
	if (f->released != NULL)
		f->released(f->hook_ctx, gone->fragment);
	free_connection(gone);
}

int16_t cfm_close_connection(struct cfm_fragments *f, struct cfm_connection *connection)
{
	int16_t result = CFM_FRAG_CONNECTION;
	struct cfm_connection *gone = NULL;
	size_t i;

	pthread_mutex_lock(&f->lock);
	await_init(f);
	for (i = 0; i < f->count; i++) {
		struct cfm_connection *c = f->connections[i];

		if (c != connection)
			continue;
		/* the use of the load that is running the initialization routine is not the routine's to end: the load still needs the fragment (GUESS G7) */
		if (c->initializing && c->uses == 1)
			break;
		result = CFM_FRAG_OK;
		if (c->fragment != NULL && c->program == NULL && --c->uses == 0) {
			gone = c;
			take_out(f, c);
		}
		break;
	}
	pthread_mutex_unlock(&f->lock);
	if (gone != NULL)
		end_connection(f, gone);
	return result;
}

/* The process quits (RT 1-36, 1-37): the connections prepared from containers are released oldest first, each with its termination routine
   whatever its use count. The table's own libraries have no fragment and no term, and stay; so does a fragment whose initialization routine
   is still running, when that routine is the caller (GUESS G9). Each one is chosen and taken out of the table in one hold of the lock: a
   connection that is only chosen there can be closed by another thread before it is looked up again, and its address given to a new one (GUESS G10). */
void cfm_fragments_release_all(struct cfm_fragments *f)
{
	for (;;) {
		struct cfm_connection *oldest = NULL;
		size_t i;

		pthread_mutex_lock(&f->lock);
		await_init(f);
		for (i = 0; i < f->count && oldest == NULL; i++)
			if (f->connections[i]->fragment != NULL && f->connections[i]->program == NULL && !f->connections[i]->initializing)
				oldest = f->connections[i];
		if (oldest != NULL)
			take_out(f, oldest);
		pthread_mutex_unlock(&f->lock);
		if (oldest == NULL)
			return;
		end_connection(f, oldest);
	}
}
