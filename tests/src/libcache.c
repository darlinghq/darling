// libcache: the documented behavior of <cache.h> (return codes, retain counts, callbacks).
// The source of truth is the public header: 0 for success, EINVAL for malformed arguments,
// ENOENT when cache_get_and_retain() finds no key, EAGAIN when cache_destroy() finds retained
// values; a removed or replaced value is released once its retain count is zero.
// Swift's SourceKit cache (lib/Basic/Darwin/Cache-Mac.inc) is one caller: it treats 0 from
// cache_get_and_retain() as "found", so a stub that returns 0 hands out an unset value.
#include <cache/cache.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL: %s (line %d)\n", #c, __LINE__); failures++; } } while (0)

static int key_releases, value_releases, value_retains, key_retains, purgeable_calls, nonpurgeable_calls;
static bool nonpurgeable_result = true;

static uintptr_t hash_int(void* k, void* u) { (void)u; return *(int*)k; }
static bool equal_int(void* a, void* b, void* u) { (void)u; return *(int*)a == *(int*)b; }
static void key_release(void* k, void* u) { (void)u; key_releases++; free(k); }
static void value_release(void* v, void* u) { (void)u; value_releases++; free(v); }
static void value_retain(void* v, void* u) { (void)v; (void)u; value_retains++; }
static void key_retain(void* in, void** out, void* u) { (void)u; key_retains++; *out = in; }
static void key_retain_null(void* in, void** out, void* u) { (void)in; (void)out; (void)u; }
static void make_purgeable(void* v, void* u) { (void)v; (void)u; purgeable_calls++; }
static bool make_nonpurgeable(void* v, void* u) { (void)v; (void)u; return nonpurgeable_result; }
static bool make_nonpurgeable_counted(void* v, void* u) { (void)v; (void)u; nonpurgeable_calls++; return nonpurgeable_result; }

static int* mk(int v) { int* p = malloc(sizeof(*p)); *p = v; return p; }

static cache_attributes_t attrs(void) {
	cache_attributes_t a = { 0 };
	a.version = CACHE_ATTRIBUTES_VERSION_2;
	a.key_hash_cb = hash_int;
	a.key_is_equal_cb = equal_int;
	a.key_release_cb = key_release;
	a.value_release_cb = value_release;
	a.value_retain_cb = value_retain;
	return a;
}

static void reset(void) {
	key_releases = value_releases = value_retains = key_retains = purgeable_calls = nonpurgeable_calls = 0;
	nonpurgeable_result = true;
}

static void test_basics(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	void* out = (void*)(intptr_t)-1;
	int probe = 7;
	int* v = mk(100);

	reset();
	CHECK(cache_create("org.darlinghq.test", &a, &c) == 0 && c);
	CHECK(cache_get_and_retain(c, &probe, &out) == ENOENT);
	CHECK(out == NULL); // QUIRK (see cache_get_and_retain): a miss stores NULL in the output, as the system library does
	CHECK(cache_set_and_retain(c, mk(7), v, 4) == 0);
	CHECK(value_retains == 1);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(cache_get_and_retain(c, &probe, &out) == 0 && out == v);
	CHECK(cache_release_value(c, out) == 0);
	CHECK(value_releases == 0); // the cache still holds it
	CHECK(cache_release_value(c, v) == EINVAL); // nothing left to release
	CHECK(cache_remove(c, &probe) == 0);
	CHECK(key_releases == 1 && value_releases == 1);
	CHECK(cache_get_and_retain(c, &probe, &out) == ENOENT);
	CHECK(cache_remove(c, &probe) == ENOENT);
	CHECK(cache_destroy(c) == 0);
}

static void test_invalid_arguments(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int k = 1;
	void* out = NULL;

	CHECK(cache_create(NULL, &a, &c) == EINVAL);
	CHECK(cache_create("x", NULL, &c) == EINVAL);
	CHECK(cache_create("x", &a, NULL) == EINVAL);
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, NULL, NULL, 0) == EINVAL);
	CHECK(cache_get_and_retain(c, NULL, &out) == EINVAL);
	CHECK(cache_get_and_retain(c, &k, NULL) == EINVAL);
	CHECK(cache_release_value(c, NULL) == EINVAL);
	CHECK(cache_remove(c, NULL) == EINVAL);
	CHECK(cache_destroy(c) == 0);
}

static void test_null_value_and_replace(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int probe = 3;
	void* out = (void*)(intptr_t)-1;
	int* v1 = mk(1);
	int* v2 = mk(2);

	reset();
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(3), NULL, 0) == 0); // key associated with the value NULL
	CHECK(cache_get_and_retain(c, &probe, &out) == 0 && out == NULL);

	CHECK(cache_set_and_retain(c, mk(3), v1, 0) == 0);
	CHECK(key_releases == 1); // the previous key goes at once
	CHECK(cache_get_and_retain(c, &probe, &out) == 0 && out == v1); // retained by this get and the set
	CHECK(cache_set_and_retain(c, mk(3), v2, 0) == 0);
	CHECK(key_releases == 2);
	CHECK(value_releases == 0); // v1 is still retained twice
	CHECK(cache_release_value(c, v1) == 0);
	CHECK(value_releases == 0);
	CHECK(cache_release_value(c, v1) == 0);
	CHECK(value_releases == 1); // only now
	CHECK(cache_release_value(c, v2) == 0);
	CHECK(cache_destroy(c) == 0);
	CHECK(key_releases == 3 && value_releases == 2);
}

static void test_remove_keeps_retained_value_and_destroy_eagain(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int probe = 5;
	int* v = mk(5);

	reset();
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(5), v, 1) == 0); // retained by the set
	CHECK(cache_remove(c, &probe) == 0);
	CHECK(key_releases == 1 && value_releases == 0);
	CHECK(cache_destroy(c) == EAGAIN);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(value_releases == 1);
	CHECK(cache_destroy(c) == 0);
}

static void test_remove_all_and_growth(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	enum { N = 1000 };

	reset();
	CHECK(cache_create("x", &a, &c) == 0);
	for (int i = 0; i < N; i++) {
		int* v = mk(i);
		CHECK(cache_set_and_retain(c, mk(i), v, 1) == 0);
		CHECK(cache_release_value(c, v) == 0);
	}
	for (int i = 0; i < N; i += 7) {
		void* out = NULL;
		CHECK(cache_get_and_retain(c, &i, &out) == 0 && out && *(int*)out == i);
		CHECK(cache_release_value(c, out) == 0);
	}
	CHECK(cache_remove_all(c) == 0);
	CHECK(key_releases == N && value_releases == N);
	CHECK(cache_destroy(c) == 0);
}

static void test_callbacks(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int probe = 9;
	void* out = NULL;
	int* v = mk(9);

	// key retain callback decides which key is stored; NULL means the set fails
	reset();
	a.key_retain_cb = key_retain_null;
	CHECK(cache_create("x", &a, &c) == 0);
	int* k9 = mk(9);
	CHECK(cache_set_and_retain(c, k9, v, 0) != 0);
	free(k9); // the cache never took the key
	CHECK(cache_destroy(c) == 0);
	a.key_retain_cb = key_retain;
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(9), v, 0) == 0 && key_retains == 1);
	CHECK(cache_release_value(c, v) == 0);

	// a purged value is not handed out
	a.value_make_nonpurgeable_cb = make_nonpurgeable;
	a.value_make_purgeable_cb = make_purgeable;
	CHECK(cache_destroy(c) == 0);
	reset();
	v = mk(9);
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(9), v, 0) == 0);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(purgeable_calls == 1);
	nonpurgeable_result = false;
	CHECK(cache_get_and_retain(c, &probe, &out) == ENOENT);
	CHECK(cache_destroy(c) == 0);
}

static void test_reset_of_purgeable_value(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int probe = 2;
	void* out = NULL;
	int* v = mk(1);

	a.key_retain_cb = key_retain;
	a.value_make_nonpurgeable_cb = make_nonpurgeable_counted;
	a.value_make_purgeable_cb = make_purgeable;
	reset();
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(1), v, 0) == 0);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(purgeable_calls == 1 && nonpurgeable_calls == 0);
	CHECK(cache_set_and_retain(c, mk(2), v, 0) == 0); // same value under a second key
	CHECK(nonpurgeable_calls == 1); // made nonpurgeable before it is reused
	CHECK(cache_release_value(c, v) == 0);
	CHECK(purgeable_calls == 2);
	CHECK(cache_get_and_retain(c, &probe, &out) == 0 && out == v);
	CHECK(nonpurgeable_calls == 2);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(purgeable_calls == 3);

	// purged meanwhile: the set fails, the entries holding the value go, and the new key is released
	nonpurgeable_result = false;
	CHECK(cache_set_and_retain(c, mk(3), v, 0) == EINVAL);
	CHECK(value_releases == 1 && key_releases == 3); // both old keys, v is gone, and the failed set's key
	CHECK(cache_get_and_retain(c, &probe, &out) == ENOENT);
	CHECK(cache_destroy(c) == 0);
}

static void test_version_1_ignores_value_retain(void) {
	cache_attributes_t a = attrs();
	cache_t* c = NULL;
	int* v = mk(1);

	reset();
	a.version = CACHE_ATTRIBUTES_VERSION_1;
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, mk(1), v, 0) == 0);
	CHECK(value_retains == 0);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(cache_destroy(c) == 0);
}

static void test_default_callbacks(void) {
	cache_attributes_t a = { 0 };
	cache_t* c = NULL;
	void* out = NULL;
	char probe[] = "alpha";
	char* k = strdup("alpha");
	char* v = strdup("value");

	a.version = CACHE_ATTRIBUTES_VERSION_2;
	a.key_hash_cb = cache_key_hash_cb_cstring;
	a.key_is_equal_cb = cache_key_is_equal_cb_cstring;
	a.key_release_cb = cache_release_cb_free;
	a.value_release_cb = cache_release_cb_free;
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, k, v, 0) == 0);
	CHECK(cache_release_value(c, v) == 0);
	CHECK(cache_get_and_retain(c, probe, &out) == 0 && out == v);
	CHECK(cache_release_value(c, out) == 0);
	CHECK(cache_destroy(c) == 0);

	// no callbacks: keys are compared as pointers
	memset(&a, 0, sizeof(a));
	a.version = CACHE_ATTRIBUTES_VERSION_2;
	CHECK(cache_create("x", &a, &c) == 0);
	CHECK(cache_set_and_retain(c, probe, probe, 0) == 0);
	CHECK(cache_get_and_retain(c, probe, &out) == 0 && out == probe);
	CHECK(cache_release_value(c, out) == 0 && cache_release_value(c, probe) == 0);
	CHECK(cache_destroy(c) == 0);
	CHECK(cache_key_hash_cb_integer((void*)5, NULL) == cache_key_hash_cb_integer((void*)5, NULL));
	CHECK(cache_key_is_equal_cb_integer((void*)5, (void*)5, NULL) && !cache_key_is_equal_cb_integer((void*)5, (void*)6, NULL));
	CHECK(cache_hash_byte_string("ab", 2) == cache_hash_byte_string("ab", 2));
	CHECK(cache_hash_byte_string("ab", 2) != cache_hash_byte_string("ba", 2));
}

int main(void) {
	test_basics();
	test_invalid_arguments();
	test_null_value_and_replace();
	test_remove_keeps_retained_value_and_destroy_eagain();
	test_remove_all_and_growth();
	test_callbacks();
	test_reset_of_purgeable_value();
	test_version_1_ignores_value_retain();
	test_default_callbacks();
	puts(failures ? "FAILED" : "PASSED");
	return failures != 0;
}
