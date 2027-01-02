/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_fragments_carbon.h"

static int16_t get_shared_library(void *ctx, const char *name, uint32_t arch, uint32_t options, void **connection)
{
	struct cfm_connection *c;
	int16_t err = cfm_get_shared_library(ctx, name, arch, options, &c);

	if (err == 0)
		*connection = c;
	return err;
}

static int16_t find_symbol(void *ctx, void *connection, const char *name, void **address, uint8_t *symbol_class)
{
	uint32_t found;
	int16_t err = cfm_find_symbol(ctx, connection, name, &found, symbol_class);

	if (err == 0)
		*address = (void *)(uintptr_t)found;
	return err;
}

static int16_t get_mem_fragment(void *ctx, const void *memory, uint32_t length, const char *name, uint32_t options, void **connection,
	void **main_address)
{
	struct cfm_connection *c;
	uint32_t main_found = 0;
	int16_t err = cfm_get_mem_fragment(ctx, memory, length, name, options, &c, &main_found);

	if (err == 0) {
		*connection = c;
		*main_address = (void *)(uintptr_t)main_found;
	}
	return err;
}

static int16_t get_disk_fragment(void *ctx, const void *memory, uint32_t length, const void *file_spec, uint32_t offset,
	const char *name, uint32_t options, void **connection, void **main_address)
{
	struct cfm_connection *c;
	uint32_t main_found = 0;
	int16_t err = cfm_get_disk_fragment(ctx, memory, length, file_spec, offset, name, options, &c, &main_found);

	if (err == 0) {
		*connection = c;
		*main_address = (void *)(uintptr_t)main_found;
	}
	return err;
}

static int16_t close_connection(void *ctx, void *connection)
{
	return cfm_close_connection(ctx, connection);
}

static int16_t count_symbols(void *ctx, void *connection, uint32_t *count)
{
	return cfm_count_symbols(ctx, connection, count);
}

static int16_t get_ind_symbol(void *ctx, void *connection, uint32_t index, char name[256], void **address, uint8_t *symbol_class)
{
	uint32_t found;
	int16_t err = cfm_get_ind_symbol(ctx, connection, index, name, &found, symbol_class);

	if (err == 0)
		*address = (void *)(uintptr_t)found;
	return err;
}

static struct cfm_fragment_loader loader = { NULL, get_shared_library, find_symbol, get_mem_fragment, close_connection, count_symbols,
	get_ind_symbol, get_disk_fragment };

void cfm_fragments_register_with_carbon(struct cfm_fragments *f, cfm_register_loader_fn register_loader)
{
	loader.ctx = f;
	register_loader(&loader);
}
