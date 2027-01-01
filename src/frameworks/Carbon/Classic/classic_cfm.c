/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_cfm.h"
#include "classic_cfm68k_load.h"
#include "classic_mm.h"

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

struct world_spec {
	uint32_t start, length, a5;
};

/* One transition vector of f: its section becomes a world with the vector's A5, once */
static int add_vector(const struct classic_cfm *c, const struct cfm_fragment *f, uint32_t vector, struct world_spec *w, unsigned *n,
	char *why, size_t cap)
{
	uint32_t code, a5, i;

	for (i = 0; i < f->section_count; i++) {
		unsigned j;

		if (f->section_address[i] == 0 || vector < f->section_address[i] || f->section_size[i] < 8
			|| vector - f->section_address[i] > f->section_size[i] - 8)   /* the whole vector, 8 bytes, lies in the section */
			continue;
		if (!c->read(c->read_ctx, vector, 4, &code) || !c->read(c->read_ctx, vector + 4, 4, &a5)) {
			snprintf(why, cap, "the transition vector at 0x%08x cannot be read", vector);
			return 0;
		}
		if (!classic_cfm68k_in_other_section(f, f->section_address[i], code)) {
			snprintf(why, cap, "the code address 0x%08x of the transition vector at 0x%08x is not in a section other than the one that holds it",
				code, vector);
			return 0;
		}
		for (j = 0; j < *n; j++)
			if (w[j].start == f->section_address[i]) {
				if (w[j].a5 == a5)
					return 1;
				snprintf(why, cap, "the transition vectors of the section at 0x%08x hold A5 0x%08x and 0x%08x", w[j].start, w[j].a5, a5);
				return 0;
			}
		if (*n == CLASSIC_MM_MAX_WORLDS) {
			snprintf(why, cap, "the fragment has vectors in more than %d sections", CLASSIC_MM_MAX_WORLDS);
			return 0;
		}
		w[*n].start = f->section_address[i];
		w[*n].length = f->section_size[i];
		w[(*n)++].a5 = a5;
		return 1;
	}
	snprintf(why, cap, "the transition vector at 0x%08x is in no section of the fragment", vector);
	return 0;
}

/* The worlds of f: the sections of its exported vectors and of its main, init and term */
static int worlds_of(const struct classic_cfm *c, const struct cfm_fragment *f, struct world_spec *w, unsigned *n, char *why, size_t cap)
{
	char name[CFM_EXPORT_NAME_MAX];
	uint32_t i, address;
	uint8_t symbol_class;

	*n = 0;
	for (i = 0; i < cfm_export_count(f); i++)
		if (cfm_export_at(f, i, name, &address, &symbol_class) && symbol_class == CFM_SYMBOL_TVECT
			&& !add_vector(c, f, address, w, n, why, cap))
			return 0;
	return (!f->entries.main.present || add_vector(c, f, f->entries.main.address, w, n, why, cap))
		&& (!f->entries.init.present || add_vector(c, f, f->entries.init.address, w, n, why, cap))
		&& (!f->entries.term.present || add_vector(c, f, f->entries.term.address, w, n, why, cap));
}

static int fragment_loaded(void *ctx, const struct cfm_fragment *f)
{
	struct classic_cfm *c = ctx;
	struct world_spec w[CLASSIC_MM_MAX_WORLDS];
	struct classic_cfm_worlds *set;
	unsigned n, i;

	if (!worlds_of(c, f, w, &n, c->load_error, sizeof c->load_error))
		return 0;
	if (c->registered_count == c->registered_capacity) {
		size_t capacity = c->registered_capacity != 0 ? 2 * c->registered_capacity : 8;
		struct classic_cfm_worlds *grown = realloc(c->registered, capacity * sizeof *grown);

		if (grown == NULL) {
			snprintf(c->load_error, sizeof c->load_error, "no memory for the worlds of a fragment");
			return 0;
		}
		c->registered = grown;
		c->registered_capacity = capacity;
	}
	for (i = 0; i < n; i++)
		if (!classic_mm_register_world(w[i].start, w[i].length, w[i].a5)) {
			snprintf(c->load_error, sizeof c->load_error,
				"the section at 0x%08x (%u bytes) cannot be registered for Mixed Mode: it overlaps a registered one or the table is full",
				w[i].start, w[i].length);
			while (i-- > 0)
				classic_mm_unregister_world(w[i].start);
			return 0;
		}
	set = &c->registered[c->registered_count++];
	set->fragment = f;
	set->count = n;
	for (i = 0; i < n; i++)
		set->starts[i] = w[i].start;
	return 1;
}

static void fragment_released(void *ctx, const struct cfm_fragment *f)
{
	struct classic_cfm *c = ctx;
	size_t i;
	unsigned j;

	for (i = 0; i < c->registered_count; i++) {
		if (c->registered[i].fragment != f)
			continue;
		for (j = 0; j < c->registered[i].count; j++)
			classic_mm_unregister_world(c->registered[i].starts[j]);
		memmove(c->registered + i, c->registered + i + 1, (c->registered_count - i - 1) * sizeof *c->registered);
		c->registered_count--;
		return;
	}
}

int classic_cfm_init(struct classic_cfm *c, const struct cfm_host *host, cfm_rd_read read, void *read_ctx)
{
	memset(c, 0, sizeof *c);
	c->read = read;
	c->read_ctx = read_ctx;
	if (!cfm_fragments_init(&c->fragments, host))
		return 0;
	c->fragments.hook_ctx = c;
	c->fragments.loaded = fragment_loaded;
	c->fragments.released = fragment_released;
	return 1;
}

void classic_cfm_destroy(struct classic_cfm *c)
{
	size_t i;
	unsigned j;

	/* the fragments still open get no released (no term either), so their worlds go here: a later run in the process starts with none */
	for (i = 0; i < c->registered_count; i++)
		for (j = 0; j < c->registered[i].count; j++)
			classic_mm_unregister_world(c->registered[i].starts[j]);
	cfm_fragments_destroy(&c->fragments);
	if (c->ppc_ready)
		cfm_fragments_destroy(&c->ppc);
	free(c->ids);
	free(c->registered);
}

void classic_cfm_set_powerpc(struct classic_cfm *c, const struct cfm_host *host, int addr24)
{
	c->ppc_host = host;
	c->ppc_refused = addr24 != 0;
}

void classic_cfm_set_lowmem(struct classic_cfm *c, uint32_t lowmem_at)
{
	c->lowmem_at = lowmem_at;
}

/* The PowerPC table, made at its first use; NULL when the program has no PowerPC host, runs with 24-bit addressing, or there is no memory. Its
   PowerPC code shares the program's low memory (classic_cfm_set_lowmem); a host that cannot serve the window leaves loads below 0x10000 unserved. */
static struct cfm_fragments *ppc_table(struct classic_cfm *c)
{
	if (c->ppc_host == NULL || c->ppc_refused)
		return NULL;
	if (!c->ppc_ready) {
		if (!cfm_fragments_init(&c->ppc, c->ppc_host))
			return NULL;
		c->ppc_ready = 1;
		if (c->lowmem_at != 0 && c->ppc_host->register_lowmem != NULL)
			(void)c->ppc_host->register_lowmem(c->ppc_host->ctx, c->lowmem_at, CLASSIC_LOWMEM_SIZE);
	}
	return &c->ppc;
}

static int table_free(struct cfm_fragments *f)
{
	return !cfm_fragments_busy(f) || cfm_fragments_own_init(f);
}

void classic_cfm_release_all(struct classic_cfm *c)
{
	if (table_free(&c->fragments))
		cfm_fragments_release_all(&c->fragments);
	if (c->ppc_ready && table_free(&c->ppc))
		cfm_fragments_release_all(&c->ppc);
}

/* The connection and its table for an ID; NULL for 0 and for an ID that was never given */
static struct cfm_connection *lookup(const struct classic_cfm *c, uint32_t id, struct cfm_fragments **table)
{
	size_t i;

	for (i = 0; id != 0 && i < c->count; i++)
		if (c->ids[i].id == id) {
			if (table != NULL)
				*table = c->ids[i].table;
			return c->ids[i].connection;
		}
	return NULL;
}

struct cfm_connection *classic_cfm_connection(const struct classic_cfm *c, uint32_t id)
{
	return lookup(c, id, NULL);
}

/* The ID of a connection: the one it has, else the next of the counter. 0 if there is no memory or the counter is spent (an ID is never reused). */
static uint32_t id_of(struct classic_cfm *c, struct cfm_fragments *table, struct cfm_connection *connection)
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
	c->ids[c->count].table = table;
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

/* Reads the table without its lock: one thread at a time is in here, with the engine lock held (classic_cfm_serve refuses the others).
   A connection of the table that is gone has no ID any more: its memory may come back as another connection (GUESS C93). All the IDs are
   looked at: a load whose init routine failed took its connection away, and the routine may have asked for an ID of it (GUESS C99). */
static void forget_gone(struct classic_cfm *c)
{
	size_t i, j, kept = 0;

	for (i = 0; i < c->count; i++) {
		const struct cfm_fragments *f = c->ids[i].table;

		for (j = 0; j < f->count && f->connections[j] != c->ids[i].connection; j++)
			;
		if (j < f->count)
			c->ids[kept++] = c->ids[i];
	}
	c->count = kept;
}

/* The ID for a connection the core has just made or used. With none, the use that call took is given back before it fails (the call
   with kFindCFrag took none), so that a failed call leaves the table as it was. */
static uint32_t id_or_release(struct classic_cfm *c, struct cfm_fragments *table, struct cfm_connection *connection, uint32_t options)
{
	uint32_t id = id_of(c, table, connection);

	if (id == 0 && options != CFM_LOAD_FIND)
		cfm_close_connection(table, connection);
	return id;
}

/* GetSharedLibrary(library, arch, flags, *connID, *mainAddr, errName): a is the parameters, first to last */
static int16_t get_shared_library(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	const uint8_t *library = cg_ptr(env, a[0]);
	uint8_t *cidp = cg_ptr(env, a[3]), *mainp = cg_ptr(env, a[4]), *err_name = cg_ptr(env, a[5]);
	struct cfm_connection *connection = NULL;
	struct cfm_fragments *table = &c->fragments, *ppc;
	char name[CFM_NAME_MAX + 1];
	uint32_t id;
	int16_t result;

	if (cidp == NULL || !pascal_name(library, CFM_NAME_MAX, name))
		return CFM_FRAG_PARAM;
	/* a PowerPC library goes to the PowerPC side, when the program has one (classic_cfm_set_powerpc) */
	if (a[1] == CFM_ARCH_POWERPC && (ppc = ppc_table(c)) != NULL)
		table = ppc;
	result = cfm_get_shared_library(table, name, a[1], a[2], &connection);
	if (result == CFM_FRAG_OK) {
		if ((id = id_or_release(c, table, connection, a[2])) == 0)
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

/* The tail every load of a container in memory shares: the core's load, the ID, the outputs, and on a failure the reason and errName. load is
   c->loads as the call took it, before its own init routine could load anything. fragment_name is the caller's Pascal name, or NULL. */
static int is_powerpc_container(const uint8_t *memory, uint32_t length)
{
	return memory != NULL && length >= 12 && memcmp(memory, "Joy!peffpwpc", 12) == 0;
}

static int16_t load_container(struct classic_cfm *c, const uint8_t *memory, uint32_t length, const char *name, uint32_t options,
	const uint8_t *fragment_name, uint8_t *cidp, uint8_t *mainp, uint8_t *err_name, unsigned load)
{
	struct cfm_connection *connection = NULL;
	struct cfm_fragments *table = &c->fragments, *ppc;
	uint32_t main_at = 0, id;
	int16_t result;

	if (is_powerpc_container(memory, length) && c->ppc_host != NULL && c->ppc_refused) {
		c->ppc_refusals++;
		snprintf(c->load_error, sizeof c->load_error, "a PowerPC container is not loaded by a program that runs with 24-bit addressing");
		result = CFM_FRAG_ARCHITECTURE;
		goto failed;
	}
	if (is_powerpc_container(memory, length) && (ppc = ppc_table(c)) != NULL)
		table = ppc;
	result = cfm_get_mem_fragment(table, memory, length, name, options, &connection, &main_at);
	/* kFindCFrag has no container: a fragment of that name is looked for on the PowerPC side too */
	if (result == CFM_FRAG_NO_LIBRARY && options == CFM_LOAD_FIND && memory == NULL && c->ppc_ready && !c->ppc_refused) {
		table = &c->ppc;
		result = cfm_get_mem_fragment(table, memory, length, name, options, &connection, &main_at);
	}
	if (result == CFM_FRAG_OK) {
		if (cidp != NULL) {
			if ((id = id_or_release(c, table, connection, options)) == 0)
				return CFM_FRAG_NO_MEMORY;
			classic_put32(cidp, id);
		}
		if (mainp != NULL)
			classic_put32(mainp, main_at);
		return result;
	}
	forget_gone(c);
	if (c->loads != load)
		c->load_error[0] = 0;   /* its init routine ran and loaded something: what is there is that load's reason, and this one's is init's error */
	if (c->load_error[0] == 0)
		snprintf(c->load_error, sizeof c->load_error, "%s", table->last_error);
failed:
	if (err_name != NULL && fragment_name != NULL) {
		err_name[0] = fragment_name[0];
		memcpy(err_name + 1, name, fragment_name[0]);
	}
	return result;
}

/* GetMemFragment(addr, length, name, flags, *connID, *mainAddr, errName): outputs as the PowerPC hook leaves them (the connection and main
   address 0 and errName empty unless it succeeds, and the name in errName for a failure), a NIL name is an unnamed fragment, NIL outputs are
   accepted. The container's first and last byte are probed through the guest memory, so that a wild pointer is paramErr rather than a host fault,
   and a container that cg_ptr would move (an address below 64 KiB goes to the low-memory block, a window of the application's own to Darling's)
   is refused at its first and last byte: the core copies from the host pointer, and the probe reads the address the program gave. */
static int16_t get_mem_fragment(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	const uint8_t *memory = cg_ptr(env, a[0]), *fragment_name = cg_ptr(env, a[2]);
	uint8_t *cidp = cg_ptr(env, a[4]), *mainp = cg_ptr(env, a[5]), *err_name = cg_ptr(env, a[6]);
	const uint32_t guest = env->addr_mask ? a[0] & env->addr_mask : a[0];
	uint32_t probe;
	const unsigned load = ++c->loads;
	char name[CFM_NAME_MAX + 1] = "";

	if (cidp != NULL)
		classic_put32(cidp, 0);
	if (mainp != NULL)
		classic_put32(mainp, 0);
	if (err_name != NULL)
		err_name[0] = 0;
	c->load_error[0] = 0;
	if (memory == NULL || a[1] == 0 || (uint64_t)guest + a[1] > 0x100000000ull || (fragment_name != NULL && !pascal_name(fragment_name, CFM_NAME_MAX, name))
		|| memory != cg_host(env, guest) || cg_ptr(env, a[0] + a[1] - 1) != (void *)(memory + a[1] - 1)
		|| !c->read(c->read_ctx, guest, 1, &probe) || !c->read(c->read_ctx, guest + a[1] - 1, 1, &probe))
		return CFM_FRAG_PARAM;
	return load_container(c, memory, a[1], name, a[3], fragment_name, cidp, mainp, err_name, load);
}

#define FSSPEC_BYTES 70   /* an FSSpec; FSSPEC_SIZE in classic_files.c, which this file does not link with */

/* GetDiskFragment(spec, offset, length, fragName, flags, *connID, *mainAddr, errName): the container is read from the file by the read_fork hook
   into a buffer of ours, which load_container copies from and which is freed here on every path. Outputs and the checks of the pointers are
   GetMemFragment's, with the 70 bytes of the specification probed at their first and last byte; a hook error comes back as it is, with the
   outputs zeroed and errName empty. */
static int16_t get_disk_fragment(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	const uint8_t *spec = cg_ptr(env, a[0]), *fragment_name = cg_ptr(env, a[3]);
	uint8_t *cidp = cg_ptr(env, a[5]), *mainp = cg_ptr(env, a[6]), *err_name = cg_ptr(env, a[7]), *buffer = NULL;
	const uint32_t guest = env->addr_mask ? a[0] & env->addr_mask : a[0];
	uint32_t probe, got = 0;
	const unsigned load = ++c->loads;
	char name[CFM_NAME_MAX + 1] = "";
	int16_t result;

	if (cidp != NULL)
		classic_put32(cidp, 0);
	if (mainp != NULL)
		classic_put32(mainp, 0);
	if (err_name != NULL)
		err_name[0] = 0;
	c->load_error[0] = 0;
	if (spec == NULL || (uint64_t)guest + FSSPEC_BYTES > 0x100000000ull || (fragment_name != NULL && !pascal_name(fragment_name, CFM_NAME_MAX, name))
		|| spec != cg_host(env, guest) || cg_ptr(env, a[0] + FSSPEC_BYTES - 1) != (void *)(spec + FSSPEC_BYTES - 1)
		|| !c->read(c->read_ctx, guest, 1, &probe) || !c->read(c->read_ctx, guest + FSSPEC_BYTES - 1, 1, &probe))
		return CFM_FRAG_PARAM;
	if (a[4] != CFM_LOAD_REFERENCE && a[4] != CFM_LOAD_FIND && a[4] != CFM_LOAD_PRIVATE)
		return CFM_FRAG_PARAM;   /* the core refuses it too, but only after the file was read */
	if (a[4] != CFM_LOAD_FIND && (result = c->read_fork(spec, a[1], a[2], &buffer, &got)) != 0)   /* kFindCFrag never reads the file (GUESS C155) */
		return result;
	result = load_container(c, buffer, got, name, a[4], fragment_name, cidp, mainp, err_name, load);
	free(buffer);
	return result;
}

/* CloseConnection(*connID): the ID is read from, and on success zeroed in, the caller's variable (GUESS C93) */
static int16_t close_connection(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[])
{
	uint8_t *cidp = cg_ptr(env, a[0]);
	struct cfm_connection *connection;
	struct cfm_fragments *table;
	int16_t result;

	if (cidp == NULL)
		return CFM_FRAG_PARAM;
	if ((connection = lookup(c, classic_get32(cidp), &table)) == NULL)
		return CFM_FRAG_CONNECTION;
	result = cfm_close_connection(table, connection);
	if (result == CFM_FRAG_OK) {
		forget_gone(c);
		classic_put32(cidp, 0);
	}
	return result;
}

/* FindSymbol(connID, name, *address, *class) */
static void find_symbol(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[], int16_t *result)
{
	const uint8_t *symbol = cg_ptr(env, a[1]);
	uint8_t *addressp = cg_ptr(env, a[2]), *classp = cg_ptr(env, a[3]);
	struct cfm_fragments *table = NULL;
	struct cfm_connection *connection = lookup(c, a[0], &table);
	char name[CFM_SYMBOL_MAX + 1];
	uint32_t address;
	uint8_t symbol_class;

	if (!pascal_name(symbol, CFM_SYMBOL_MAX, name))
		*result = CFM_FRAG_PARAM;
	else if (connection == NULL)
		*result = CFM_FRAG_CONNECTION;
	else if (connection->fragment == NULL && table == &c->fragments)
		*result = CFM_FRAG_NO_SYMBOL;   /* a library of the 68k table lists and serves nothing (GUESS C94); a PowerPC one has its images' symbols */
	else if ((*result = cfm_find_symbol(table, connection, name, &address, &symbol_class)) == CFM_FRAG_OK) {
		if (addressp != NULL)
			classic_put32(addressp, address);
		if (classp != NULL)
			*classp = symbol_class;
	}
}

/* CountSymbols(connID, *count) */
static void count_symbols(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[], int16_t *result)
{
	uint8_t *countp = cg_ptr(env, a[1]);
	struct cfm_fragments *table = NULL;
	struct cfm_connection *connection = lookup(c, a[0], &table);
	uint32_t count;

	if (countp == NULL)
		*result = CFM_FRAG_PARAM;
	else if (connection == NULL)
		*result = CFM_FRAG_CONNECTION;
	else if (connection->fragment == NULL) {
		classic_put32(countp, 0);   /* a table library lists nothing (GUESS C94) */
		*result = CFM_FRAG_OK;
	} else if ((*result = cfm_count_symbols(table, connection, &count)) == CFM_FRAG_OK)
		classic_put32(countp, count);
}

/* GetIndSymbol(connID, index, *name, *address, *class): the index runs from 0 (GUESS C97); the name is a Pascal string of at most 255 bytes */
static void get_ind_symbol(struct classic_cfm *c, const struct classic_glue_env *env, const uint32_t a[], int16_t *result)
{
	uint8_t *namep = cg_ptr(env, a[2]), *addressp = cg_ptr(env, a[3]), *classp = cg_ptr(env, a[4]);
	struct cfm_fragments *table = NULL;
	struct cfm_connection *connection = lookup(c, a[0], &table);
	char name[CFM_EXPORT_NAME_MAX];
	uint32_t address;
	uint8_t symbol_class;

	if (connection == NULL)
		*result = CFM_FRAG_CONNECTION;
	else if (connection->fragment == NULL)
		*result = CFM_FRAG_NO_SYMBOL;   /* a table library has no symbol at any index (GUESS C94) */
	else if ((*result = cfm_get_ind_symbol(table, connection, a[1], name, &address, &symbol_class)) == CFM_FRAG_OK) {
		if (namep != NULL) {
			namep[0] = (uint8_t)strlen(name);
			memcpy(namep + 1, name, namep[0]);
		}
		if (addressp != NULL)
			classic_put32(addressp, address);
		if (classp != NULL)
			*classp = symbol_class;
	}
}

/* The parameters that are pointers, by selector (bit i is parameter i in the order the call lists them): cg_ptr passes -1 through as a value under a
   24-bit mask, so a program that passes it for one of these would have the core write through host address 0xFFFFFFFF */
static int wild_pointer(unsigned selector, const uint32_t a[], unsigned n)
{
	static const uint8_t pointers[CLASSIC_CFM_MAX_SELECTOR + 1] = { 0, 0x39, 0xE9, 0x75, 0x01, 0x0E, 0x02, 0x1C };
	unsigned i;

	for (i = 0; i < n; i++)
		if ((pointers[selector] >> i & 1) && a[i] == 0xFFFFFFFFu)
			return 1;
	return 0;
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
	if (!table_free(&c->fragments) || (c->ppc_ready && !table_free(&c->ppc))) {
		snprintf(why, cap, "%s was called from a fragment's term routine, or by another thread while an init or term routine runs: "
			"the CFM API is not reentrant there (C99)", classic_cfm_name(selector));
		return 0;
	}
	if (selector == 2 && c->read_fork == NULL) {
		snprintf(why, cap, "%s (CodeFragmentDispatch selector %u) is not served", classic_cfm_name(selector), selector);
		return 0;
	}
	for (i = 0; i < n; i++)
		a[i] = classic_get32(cg_host(env, sp + 6 + 4 * (n - 1 - i)));
	if (env->addr_mask && wild_pointer(selector, a, n))
		result = CFM_FRAG_PARAM;   /* nothing is written: a pointer of -1 under a 24-bit mask would reach the core as a host pointer */
	else if (selector == 1)
		result = get_shared_library(c, env, a);
	else if (selector == 2)
		result = get_disk_fragment(c, env, a);
	else if (selector == 3)
		result = get_mem_fragment(c, env, a);
	else if (selector == 4)
		result = close_connection(c, env, a);
	else if (selector == 5)
		find_symbol(c, env, a, &result);
	else if (selector == 6)
		count_symbols(c, env, a, &result);
	else
		get_ind_symbol(c, env, a, &result);
	classic_put16(cg_host(env, sp + 6 + 4 * n), (uint16_t)result);
	*pop = 2 + 4 * n;
	return 1;
}
