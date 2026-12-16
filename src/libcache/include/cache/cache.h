/**
 * This file is part of Darling.
 *
 * Copyright (C) 2020 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef _CACHE_CACHE_H_
#define _CACHE_CACHE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The documented API of <cache.h>: return 0 for success and non-zero for failure.
typedef struct cache_s cache_t;
typedef size_t cache_cost_t;
typedef struct cache_attributes_s cache_attributes_t;

typedef uintptr_t (*cache_key_hash_cb_t)(void* key, void* user_data);
typedef bool (*cache_key_is_equal_cb_t)(void* key1, void* key2, void* user_data);
typedef void (*cache_key_retain_cb_t)(void* key_in, void** key_out, void* user_data);
typedef void (*cache_value_retain_cb_t)(void* value_in, void* user_data);
typedef void (*cache_release_cb_t)(void* key_or_value, void* user_data);
typedef bool (*cache_value_make_nonpurgeable_cb_t)(void* value, void* user_data);
typedef void (*cache_value_make_purgeable_cb_t)(void* value, void* user_data);

struct cache_attributes_s {
	uint32_t version;
	cache_key_hash_cb_t key_hash_cb;
	cache_key_is_equal_cb_t key_is_equal_cb;
	cache_key_retain_cb_t key_retain_cb;
	cache_release_cb_t key_release_cb;
	cache_release_cb_t value_release_cb;
	cache_value_make_nonpurgeable_cb_t value_make_nonpurgeable_cb;
	cache_value_make_purgeable_cb_t value_make_purgeable_cb;
	void* user_data;
	// added in version 2
	cache_value_retain_cb_t value_retain_cb;
};
#define CACHE_ATTRIBUTES_VERSION_1 1
#define CACHE_ATTRIBUTES_VERSION_2 2

int cache_create(const char* name, const cache_attributes_t* attrs, cache_t** cache_out);
int cache_set_and_retain(cache_t* cache, void* key, void* value, cache_cost_t cost);
int cache_get_and_retain(cache_t* cache, void* key, void** value_out);
int cache_release_value(cache_t* cache, void* value);
int cache_remove(cache_t* cache, void* key);
int cache_remove_all(cache_t* cache);
int cache_destroy(cache_t* cache);

uintptr_t cache_key_hash_cb_cstring(void* key, void* unused);
uintptr_t cache_key_hash_cb_integer(void* key, void* unused);
bool cache_key_is_equal_cb_cstring(void* key1, void* key2, void* unused);
bool cache_key_is_equal_cb_integer(void* key1, void* key2, void* unused);
void cache_release_cb_free(void* key_or_value, void* unused);
void cache_value_make_purgeable_cb(void* value, void* unused);
bool cache_value_make_nonpurgeable_cb(void* value, void* unused);
uintptr_t cache_hash_byte_string(const char* data, size_t bytes);

// Not implemented yet: these only log when STUB_VERBOSE is set.
void* cache_get(void);
void* cache_get_cost_hint(void);
void* cache_get_count_hint(void);
void* cache_get_info(void);
void* cache_get_info_for_key(void);
void* cache_get_info_for_keys(void);
void* cache_get_minimum_values_hint(void);
void* cache_get_name(void);
void* cache_invoke(void);
void* cache_print(void);
void* cache_print_stats(void);
void* cache_remove_with_block(void);
void* cache_set_cost_hint(void);
void* cache_set_count_hint(void);
void* cache_set_minimum_values_hint(void);
void* cache_set_name(void);
void* cache_simulate_memory_warning_event(void);

#ifdef __cplusplus
};
#endif

#endif // _CACHE_CACHE_H_
