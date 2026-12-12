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

#include <cache/cache.h>
#include <errno.h>
#include <os/lock.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int verbose = 0;

// can't use an initializer because we're part of libSystem
//__attribute__((constructor))
static void initme(void) {
	static int inited = 0;
	if (!inited) {
		inited = 1;
		verbose = getenv("STUB_VERBOSE") != NULL;
	}
}

void* cache_get(void)
{
	initme();
	if (verbose) puts("STUB: cache_get called");
	return NULL;
}

void* cache_get_cost_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_cost_hint called");
	return NULL;
}

void* cache_get_count_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_count_hint called");
	return NULL;
}

void* cache_get_info(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_info called");
	return NULL;
}

void* cache_get_info_for_key(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_info_for_key called");
	return NULL;
}

void* cache_get_info_for_keys(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_info_for_keys called");
	return NULL;
}

void* cache_get_minimum_values_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_minimum_values_hint called");
	return NULL;
}

void* cache_get_name(void)
{
	initme();
	if (verbose) puts("STUB: cache_get_name called");
	return NULL;
}

void* cache_invoke(void)
{
	initme();
	if (verbose) puts("STUB: cache_invoke called");
	return NULL;
}

void* cache_print(void)
{
	initme();
	if (verbose) puts("STUB: cache_print called");
	return NULL;
}

void* cache_print_stats(void)
{
	initme();
	if (verbose) puts("STUB: cache_print_stats called");
	return NULL;
}

void* cache_remove_with_block(void)
{
	initme();
	if (verbose) puts("STUB: cache_remove_with_block called");
	return NULL;
}

void* cache_set_cost_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_set_cost_hint called");
	return NULL;
}

void* cache_set_count_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_set_count_hint called");
	return NULL;
}

void* cache_set_minimum_values_hint(void)
{
	initme();
	if (verbose) puts("STUB: cache_set_minimum_values_hint called");
	return NULL;
}

void* cache_set_name(void)
{
	initme();
	if (verbose) puts("STUB: cache_set_name called");
	return NULL;
}

void* cache_simulate_memory_warning_event(void)
{
	initme();
	if (verbose) puts("STUB: cache_simulate_memory_warning_event called");
	return NULL;
}


//
// Implemented part of the documented API (see <cache.h> in the SDK for the contract).
//
// The cache never evicts on its own: the documentation only allows it to ("may remove keys at any
// time"), and cost is recorded but unused. Values are reference counted: one count per
// cache_set_and_retain()/cache_get_and_retain() until cache_release_value(). A value whose key was
// removed or replaced stays alive until its count reaches zero. Callbacks run under the cache lock,
// as the header warns against re-entering the cache from them.
//

struct cache_value {
	struct cache_value* next;
	void* value;
	size_t holders; // entries (live keys) that point at the value
	size_t retains; // outstanding retains of clients
};

struct cache_entry {
	struct cache_entry* next;
	void* key;
	uintptr_t hash;
	struct cache_value* value; // NULL when the key is associated with the value NULL
	cache_cost_t cost;
};

struct cache_s {
	os_unfair_lock lock;
	cache_attributes_t attrs;
	char* name;
	struct cache_entry** buckets;
	size_t bucket_count;
	size_t entry_count;
	struct cache_value* values;
};

static uintptr_t hash_key(cache_t* cache, void* key) {
	return cache->attrs.key_hash_cb ? cache->attrs.key_hash_cb(key, cache->attrs.user_data) : (uintptr_t)key;
}

static bool keys_equal(cache_t* cache, void* a, void* b) {
	if (cache->attrs.key_is_equal_cb) {
		return cache->attrs.key_is_equal_cb(a, b, cache->attrs.user_data);
	}
	return a == b;
}

static struct cache_entry** find_entry(cache_t* cache, void* key, uintptr_t hash) {
	struct cache_entry** link = &cache->buckets[hash % cache->bucket_count];
	for (; *link; link = &(*link)->next) {
		if ((*link)->hash == hash && keys_equal(cache, (*link)->key, key)) {
			return link;
		}
	}
	return NULL;
}

static struct cache_value* find_value(cache_t* cache, void* value) {
	for (struct cache_value* v = cache->values; v; v = v->next) {
		if (v->value == value) {
			return v;
		}
	}
	return NULL;
}

static void destroy_value_if_unused(cache_t* cache, struct cache_value* v) {
	struct cache_value** link;
	if (v->holders || v->retains) {
		return;
	}
	for (link = &cache->values; *link != v; link = &(*link)->next) {
	}
	*link = v->next;
	if (cache->attrs.value_release_cb) {
		cache->attrs.value_release_cb(v->value, cache->attrs.user_data);
	}
	free(v);
}

// Drops the entry's hold on its value; the value is released once nothing else uses it.
static void drop_value(cache_t* cache, struct cache_value* v) {
	if (!v) {
		return;
	}
	v->holders--;
	destroy_value_if_unused(cache, v);
}

static void free_entry(cache_t* cache, struct cache_entry* e) {
	if (cache->attrs.key_release_cb) {
		cache->attrs.key_release_cb(e->key, cache->attrs.user_data);
	}
	drop_value(cache, e->value);
	free(e);
	cache->entry_count--;
}

// Removes every entry that points at v; the value is released with the last one.
static void drop_entries_of_value(cache_t* cache, struct cache_value* v) {
	for (size_t i = 0; i < cache->bucket_count; i++) {
		struct cache_entry** link = &cache->buckets[i];
		while (*link) {
			struct cache_entry* e = *link;
			if (e->value == v) {
				*link = e->next;
				free_entry(cache, e);
			} else {
				link = &e->next;
			}
		}
	}
}

static int grow_buckets(cache_t* cache) {
	size_t count = cache->bucket_count * 2;
	struct cache_entry** buckets = calloc(count, sizeof(*buckets));
	if (!buckets) {
		return ENOMEM;
	}
	for (size_t i = 0; i < cache->bucket_count; i++) {
		struct cache_entry* e = cache->buckets[i];
		while (e) {
			struct cache_entry* next = e->next;
			e->next = buckets[e->hash % count];
			buckets[e->hash % count] = e;
			e = next;
		}
	}
	free(cache->buckets);
	cache->buckets = buckets;
	cache->bucket_count = count;
	return 0;
}

int cache_create(const char* name, const cache_attributes_t* attrs, cache_t** cache_out) {
	cache_t* cache;
	if (!name || !attrs || !cache_out || attrs->version < CACHE_ATTRIBUTES_VERSION_1) {
		return EINVAL;
	}
	cache = calloc(1, sizeof(*cache));
	if (!cache) {
		return ENOMEM;
	}
	cache->lock = OS_UNFAIR_LOCK_INIT;
	if (attrs->version < CACHE_ATTRIBUTES_VERSION_2) {
		// a version 1 struct ends before value_retain_cb: copy only what it has
		memcpy(&cache->attrs, attrs, offsetof(cache_attributes_t, value_retain_cb));
	} else {
		cache->attrs = *attrs;
	}
	cache->name = strdup(name);
	cache->bucket_count = 16;
	cache->buckets = calloc(cache->bucket_count, sizeof(*cache->buckets));
	if (!cache->name || !cache->buckets) {
		free(cache->name);
		free(cache->buckets);
		free(cache);
		return ENOMEM;
	}
	*cache_out = cache;
	return 0;
}

int cache_set_and_retain(cache_t* cache, void* key, void* value, cache_cost_t cost) {
	struct cache_entry** link;
	struct cache_entry* e;
	struct cache_value* v = NULL;
	void* stored_key = key;
	bool key_retained = false; // stored_key came from key_retain_cb and no entry owns it yet
	uintptr_t hash;
	int status = 0;

	if (!cache || !key) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);

	if (cache->attrs.key_retain_cb) {
		stored_key = NULL;
		cache->attrs.key_retain_cb(key, &stored_key, cache->attrs.user_data);
		if (!stored_key) {
			status = EINVAL;
			goto out;
		}
		key_retained = true;
	}

	if (value) {
		v = find_value(cache, value);
		if (!v) {
			v = calloc(1, sizeof(*v));
			if (!v) {
				status = ENOMEM;
				goto out;
			}
			v->value = value;
			v->next = cache->values;
			cache->values = v;
			if (cache->attrs.value_retain_cb) {
				cache->attrs.value_retain_cb(value, cache->attrs.user_data);
			}
		} else if (!v->retains && cache->attrs.value_make_nonpurgeable_cb &&
			!cache->attrs.value_make_nonpurgeable_cb(value, cache->attrs.user_data)) {
			// cache.h: "Purged cache values will be removed". The caller's pointer is no longer
			// valid content, so it cannot be stored again.
			drop_entries_of_value(cache, v);
			status = EINVAL;
			goto out;
		}
		v->holders++;
		v->retains++;
	}

	hash = hash_key(cache, key);
	link = find_entry(cache, key, hash);
	if (link) {
		e = *link;
		if (cache->attrs.key_release_cb) {
			cache->attrs.key_release_cb(e->key, cache->attrs.user_data);
		}
		e->key = stored_key;
		key_retained = false;
		drop_value(cache, e->value);
		e->value = v;
		e->cost = cost;
	} else {
		if (cache->entry_count >= cache->bucket_count * 2) {
			(void)grow_buckets(cache); // on failure the chains just get longer
		}
		e = calloc(1, sizeof(*e));
		if (!e) {
			if (v) {
				v->holders--;
				v->retains--;
				destroy_value_if_unused(cache, v);
			}
			status = ENOMEM;
			goto out;
		}
		e->key = stored_key;
		key_retained = false;
		e->hash = hash;
		e->value = v;
		e->cost = cost;
		e->next = cache->buckets[hash % cache->bucket_count];
		cache->buckets[hash % cache->bucket_count] = e;
		cache->entry_count++;
	}
out:
	if (key_retained && cache->attrs.key_release_cb) {
		cache->attrs.key_release_cb(stored_key, cache->attrs.user_data);
	}
	os_unfair_lock_unlock(&cache->lock);
	return status;
}

int cache_get_and_retain(cache_t* cache, void* key, void** value_out) {
	struct cache_entry** link;
	int status = 0;

	if (!cache || !key || !value_out) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);
	link = find_entry(cache, key, hash_key(cache, key));
	if (!link) {
		status = ENOENT;
	} else if (!(*link)->value) {
		*value_out = NULL;
	} else {
		struct cache_value* v = (*link)->value;
		if (!v->retains && cache->attrs.value_make_nonpurgeable_cb &&
			!cache->attrs.value_make_nonpurgeable_cb(v->value, cache->attrs.user_data)) {
			// the value was purged: forget the entry
			struct cache_entry* e = *link;
			*link = e->next;
			free_entry(cache, e);
			status = ENOENT;
		} else {
			v->retains++;
			*value_out = v->value;
		}
	}
	os_unfair_lock_unlock(&cache->lock);
	// QUIRK: the header only says a missing key gives ENOENT; the system library also stores NULL in *value_out
	// then. Callers that test the output (not only the result) rely on that, so write it too.
	// Evidence: black-box observation on macOS 27.0.1 arm64 (tier 2); other OS versions not checked.
	// Test: test_basics in tests/src/libcache.c
	if (status == ENOENT) {
		*value_out = NULL;
	}
	return status;
}

int cache_release_value(cache_t* cache, void* value) {
	struct cache_value* v;
	int status = 0;

	if (!cache || !value) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);
	v = find_value(cache, value);
	if (!v || !v->retains) {
		status = EINVAL;
	} else {
		v->retains--;
		if (!v->retains && v->holders && cache->attrs.value_make_purgeable_cb) {
			cache->attrs.value_make_purgeable_cb(value, cache->attrs.user_data);
		}
		destroy_value_if_unused(cache, v);
	}
	os_unfair_lock_unlock(&cache->lock);
	return status;
}

int cache_remove(cache_t* cache, void* key) {
	struct cache_entry** link;
	int status = 0;

	if (!cache || !key) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);
	link = find_entry(cache, key, hash_key(cache, key));
	if (!link) {
		status = ENOENT;
	} else {
		struct cache_entry* e = *link;
		*link = e->next;
		free_entry(cache, e);
	}
	os_unfair_lock_unlock(&cache->lock);
	return status;
}

static void remove_all_locked(cache_t* cache) {
	for (size_t i = 0; i < cache->bucket_count; i++) {
		for (struct cache_entry* e; (e = cache->buckets[i]); free_entry(cache, e)) {
			cache->buckets[i] = e->next;
		}
	}
}

int cache_remove_all(cache_t* cache) {
	if (!cache) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);
	remove_all_locked(cache);
	os_unfair_lock_unlock(&cache->lock);
	return 0;
}

int cache_destroy(cache_t* cache) {
	if (!cache) {
		return EINVAL;
	}
	os_unfair_lock_lock(&cache->lock);
	remove_all_locked(cache);
	if (cache->values) {
		// retained values remain: the cache stays valid for their cache_release_value()
		os_unfair_lock_unlock(&cache->lock);
		return EAGAIN;
	}
	os_unfair_lock_unlock(&cache->lock);
	free(cache->buckets);
	free(cache->name);
	free(cache);
	return 0;
}

//
// Predefined callbacks of <cache_callbacks.h>.
//

uintptr_t cache_hash_byte_string(const char* data, size_t bytes) {
	uint64_t hash = 14695981039346656037ULL; // FNV-1a; the contract only asks for a default byte-string hash
	for (size_t i = 0; i < bytes; i++) {
		hash = (hash ^ (unsigned char)data[i]) * 1099511628211ULL;
	}
	// 32-bit hosts (i386 slice) fold the 64-bit result instead of truncating it
	return sizeof(uintptr_t) < sizeof(hash) ? (uintptr_t)(hash ^ (hash >> 32)) : (uintptr_t)hash;
}

uintptr_t cache_key_hash_cb_cstring(void* key, void* unused) {
	return cache_hash_byte_string(key, strlen(key));
}

uintptr_t cache_key_hash_cb_integer(void* key, void* unused) {
	return (uintptr_t)key;
}

bool cache_key_is_equal_cb_cstring(void* key1, void* key2, void* unused) {
	return strcmp(key1, key2) == 0;
}

bool cache_key_is_equal_cb_integer(void* key1, void* key2, void* unused) {
	return key1 == key2;
}

void cache_release_cb_free(void* key_or_value, void* unused) {
	free(key_or_value);
}

void cache_value_make_purgeable_cb(void* value, void* unused) {
}

bool cache_value_make_nonpurgeable_cb(void* value, void* unused) {
	return true;
}
