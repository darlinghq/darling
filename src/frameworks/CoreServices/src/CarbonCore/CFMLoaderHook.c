/* SPDX-License-Identifier: GPL-3.0-only */
#include "CFMLoaderHook.h"

#include <string.h>

enum { LIBRARY_NAME_MAX = 63, SYMBOL_NAME_MAX = 255 };  /* Str63 and Str255 */

static const struct cfm_fragment_loader *loader;

void __cfm_register_fragment_loader(const struct cfm_fragment_loader *l)
{
	__atomic_store_n(&loader, l, __ATOMIC_RELEASE);
}

/* The C string of a Pascal string of at most max bytes in out (max + 1 bytes). 0 if it is longer or has a NUL. */
static int to_c_string(const uint8_t *pascal, unsigned max, char *out)
{
	unsigned length = pascal[0];

	if (length > max || memchr(pascal + 1, 0, length) != NULL)
		return 0;
	memcpy(out, pascal + 1, length);
	out[length] = 0;
	return 1;
}

int16_t __cfm_get_shared_library(const uint8_t *lib_name, uint32_t arch, uint32_t options, void **connection,
	uint8_t *err_message)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);
	char name[LIBRARY_NAME_MAX + 1];
	uint8_t saved[LIBRARY_NAME_MAX + 1];
	void *found = NULL;
	int too_long = lib_name != NULL && lib_name[0] > LIBRARY_NAME_MAX;
	int16_t result;

	*connection = NULL;
	if (lib_name != NULL) {
		/* errMessage may be the buffer that holds libName, so the name is copied before it is cleared */
		saved[0] = too_long ? LIBRARY_NAME_MAX : lib_name[0];
		memcpy(saved + 1, lib_name + 1, saved[0]);
	}
	if (err_message != NULL)
		err_message[0] = 0;
	if (lib_name == NULL || too_long || !to_c_string(saved, LIBRARY_NAME_MAX, name))
		return CFM_HOOK_PARAM_ERR;
	result = l != NULL ? l->get_shared_library(l->ctx, name, arch, options, &found) : CFM_HOOK_NO_LIBRARY_ERR;
	if (result != 0) {
		/* "the name of the fragment that could not successfully be loaded" */
		if (err_message != NULL)
			memcpy(err_message, saved, 1u + saved[0]);
		return result;
	}
	*connection = found;
	return 0;
}

int16_t __cfm_find_symbol(void *connection, const uint8_t *sym_name, void **address, uint8_t *symbol_class)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);
	char name[SYMBOL_NAME_MAX + 1];
	void *found = NULL;
	uint8_t found_class = 0;
	int16_t result;

	*address = NULL;
	if (sym_name == NULL)
		return CFM_HOOK_PARAM_ERR;
	if (!to_c_string(sym_name, SYMBOL_NAME_MAX, name))
		return CFM_HOOK_NO_SYMBOL_ERR;
	result = l != NULL ? l->find_symbol(l->ctx, connection, name, &found, &found_class) : CFM_HOOK_CONNECTION_ID_ERR;
	if (result != 0)
		return result;
	*address = found;
	if (symbol_class != NULL)
		*symbol_class = found_class;
	return 0;
}

static int16_t get_fragment(const void *memory, uint32_t length, const void *file_spec, uint32_t offset, const uint8_t *frag_name,
	uint32_t options, void **connection, void **main_address, uint8_t *err_message)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);
	char name[LIBRARY_NAME_MAX + 1];
	void *found = NULL, *main_found = NULL;
	int16_t result;

	*connection = NULL;
	*main_address = NULL;
	if (err_message != NULL)
		err_message[0] = 0;
	name[0] = 0;
	if (memory == NULL || length == 0 || (frag_name != NULL && !to_c_string(frag_name, LIBRARY_NAME_MAX, name)))
		return CFM_HOOK_PARAM_ERR;
	if (l == NULL || l->get_mem_fragment == NULL)
		return CFM_HOOK_NO_LIBRARY_ERR;
	result = file_spec != NULL && l->get_disk_fragment != NULL
		? l->get_disk_fragment(l->ctx, memory, length, file_spec, offset, name, options, &found, &main_found)
		: l->get_mem_fragment(l->ctx, memory, length, name, options, &found, &main_found);
	if (result != 0) {
		if (err_message != NULL && frag_name != NULL)
			memcpy(err_message, frag_name, 1u + frag_name[0]);
		return result;
	}
	*connection = found;
	*main_address = main_found;
	return 0;
}

int16_t __cfm_get_mem_fragment(const void *memory, uint32_t length, const uint8_t *frag_name, uint32_t options, void **connection,
	void **main_address, uint8_t *err_message)
{
	return get_fragment(memory, length, NULL, 0, frag_name, options, connection, main_address, err_message);
}

int16_t __cfm_get_disk_fragment(const void *memory, uint32_t length, const void *file_spec, uint32_t offset, const uint8_t *frag_name,
	uint32_t options, void **connection, void **main_address, uint8_t *err_message)
{
	return get_fragment(memory, length, file_spec, offset, frag_name, options, connection, main_address, err_message);
}

int16_t __cfm_close_connection(void *connection)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);

	if (l == NULL || l->close_connection == NULL)
		return CFM_HOOK_CONNECTION_ID_ERR;
	return l->close_connection(l->ctx, connection);
}

int16_t __cfm_count_symbols(void *connection, int32_t *count)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);
	uint32_t n;
	int16_t err;

	if (count == NULL)
		return CFM_HOOK_PARAM_ERR;
	if (l == NULL || l->count_symbols == NULL)
		return CFM_HOOK_CONNECTION_ID_ERR;
	if ((err = l->count_symbols(l->ctx, connection, &n)) == 0)
		*count = (int32_t)n;
	return err;
}

int16_t __cfm_get_ind_symbol(void *connection, int32_t index, uint8_t *sym_name, void **address, uint8_t *symbol_class)
{
	const struct cfm_fragment_loader *l = __atomic_load_n(&loader, __ATOMIC_ACQUIRE);
	char name[SYMBOL_NAME_MAX + 1];
	void *at;
	uint8_t kind;
	int16_t err;

	if (l == NULL || l->get_ind_symbol == NULL)
		return CFM_HOOK_CONNECTION_ID_ERR;
	if (index < 0)
		return CFM_HOOK_NO_SYMBOL_ERR;
	if ((err = l->get_ind_symbol(l->ctx, connection, (uint32_t)index, name, &at, &kind)) != 0)
		return err;
	if (sym_name != NULL) {
		const char *end = memchr(name, 0, SYMBOL_NAME_MAX);
		size_t length = end != NULL ? (size_t)(end - name) : SYMBOL_NAME_MAX;

		sym_name[0] = (uint8_t)length;
		memcpy(sym_name + 1, name, length);
	}
	if (address != NULL)
		*address = at;
	if (symbol_class != NULL)
		*symbol_class = kind;
	return 0;
}
