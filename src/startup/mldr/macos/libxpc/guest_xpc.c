// SPDX-License-Identifier: GPL-3.0-only
// Guest test of the object part of libxpc (arm64, run by run_guest_xpc.sh). No connection is made; nothing leaves the process.
#include <xpc/xpc.h>
xpc_object_t xpc_copy(xpc_object_t object); // private, in the library
#include <objc/message.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, total;
#define CHECK(what, cond) do { total++; if (cond) printf("ok   %s\n", what); else { printf("FAIL %s (line %d)\n", what, __LINE__); fails++; } } while (0)

static unsigned long rc(xpc_object_t o) { return ((unsigned long (*)(id, SEL))objc_msgSend)((id)o, sel_registerName("retainCount")); }

int main(void)
{
	// each type, made and read back
	xpc_object_t i = xpc_int64_create(-42), u = xpc_uint64_create(1ULL << 63), d = xpc_double_create(2.5), s = xpc_string_create("h\xc3\xa4llo");
	const uint8_t raw[5] = {1, 2, 3, 0, 255};
	xpc_object_t da = xpc_data_create(raw, 5), dt = xpc_date_create(123456789), n = xpc_null_create();
	uuid_t id = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
	xpc_object_t uu = xpc_uuid_create(id), b = xpc_bool_create(true);
	CHECK("int64: type and value", xpc_get_type(i) == XPC_TYPE_INT64 && xpc_int64_get_value(i) == -42);
	CHECK("uint64: type and value", xpc_get_type(u) == XPC_TYPE_UINT64 && xpc_uint64_get_value(u) == (1ULL << 63));
	CHECK("double: type and value", xpc_get_type(d) == XPC_TYPE_DOUBLE && xpc_double_get_value(d) == 2.5);
	CHECK("string: type, bytes and length", xpc_get_type(s) == XPC_TYPE_STRING && xpc_string_get_length(s) == 6 && !strcmp(xpc_string_get_string_ptr(s), "h\xc3\xa4llo"));
	CHECK("data: type, length and bytes", xpc_get_type(da) == XPC_TYPE_DATA && xpc_data_get_length(da) == 5 && !memcmp(xpc_data_get_bytes_ptr(da), raw, 5));
	CHECK("date: type and value", xpc_get_type(dt) == XPC_TYPE_DATE && xpc_date_get_value(dt) == 123456789);
	CHECK("null: type", xpc_get_type(n) == XPC_TYPE_NULL);
	CHECK("uuid: type and bytes", xpc_get_type(uu) == XPC_TYPE_UUID && !memcmp(xpc_uuid_get_bytes(uu), id, 16));
	CHECK("bool: true and false are the global objects", xpc_get_type(b) == XPC_TYPE_BOOL && b == XPC_BOOL_TRUE && xpc_bool_get_value(b) && xpc_bool_create(false) == XPC_BOOL_FALSE && !xpc_bool_get_value(XPC_BOOL_FALSE));

	// reference counts
	CHECK("a new object has one reference", rc(i) == 1);
	xpc_retain(i); CHECK("retain adds one", rc(i) == 2);
	xpc_release(i); CHECK("release takes one", rc(i) == 1);
	unsigned long t0 = rc(XPC_BOOL_TRUE); xpc_retain(XPC_BOOL_TRUE); xpc_release(XPC_BOOL_TRUE); xpc_release(XPC_BOOL_TRUE); xpc_release(XPC_BOOL_TRUE);
	CHECK("a global object is never counted or freed", rc(XPC_BOOL_TRUE) == t0 && xpc_bool_get_value(xpc_bool_create(true)));

	// a dictionary holds its values; set, get, count, replace, remove, apply
	xpc_object_t dict = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_int64(dict, "i", 7); xpc_dictionary_set_uint64(dict, "u", 8); xpc_dictionary_set_double(dict, "d", 1.25);
	xpc_dictionary_set_bool(dict, "b", true); xpc_dictionary_set_string(dict, "s", "text"); xpc_dictionary_set_data(dict, "x", raw, 5);
	xpc_dictionary_set_value(dict, "obj", s);
	CHECK("dictionary: count", xpc_dictionary_get_count(dict) == 7);
	CHECK("dictionary: int64, uint64, bool", xpc_dictionary_get_int64(dict, "i") == 7 && xpc_dictionary_get_uint64(dict, "u") == 8 && xpc_dictionary_get_bool(dict, "b"));
	CHECK("dictionary: double, string", xpc_dictionary_get_double(dict, "d") == 1.25 && !strcmp(xpc_dictionary_get_string(dict, "s"), "text"));
	size_t dl = 0; const void *dp = xpc_dictionary_get_data(dict, "x", &dl);
	CHECK("dictionary: data", dp && dl == 5 && !memcmp(dp, raw, 5));
	CHECK("dictionary: a set value is the same object and holds a reference", xpc_dictionary_get_value(dict, "obj") == s && rc(s) == 2);
	xpc_dictionary_set_int64(dict, "i", 9); CHECK("dictionary: replace", xpc_dictionary_get_int64(dict, "i") == 9 && xpc_dictionary_get_count(dict) == 7);
	xpc_dictionary_set_value(dict, "obj", NULL); CHECK("dictionary: remove gives the reference back", xpc_dictionary_get_value(dict, "obj") == NULL && rc(s) == 1 && xpc_dictionary_get_count(dict) == 6);
	__block int seen = 0; __block long sum = 0;
	xpc_dictionary_apply(dict, ^bool(const char *k, xpc_object_t v) { seen++; if (xpc_get_type(v) == XPC_TYPE_INT64) sum += xpc_int64_get_value(v); return true; });
	CHECK("dictionary: apply visits every entry", seen == 6 && sum == 9);

	// a wrong type or a missing key gives the default
	CHECK("wrong type: int64 of a string is 0, of a missing key 0", xpc_dictionary_get_int64(dict, "s") == 0 && xpc_dictionary_get_int64(dict, "nothing") == 0);
	CHECK("wrong type: string of an int is NULL", xpc_dictionary_get_string(dict, "i") == NULL && xpc_dictionary_get_string(dict, "nothing") == NULL);
	CHECK("wrong type: bool of an int is false, uint64 of a string 0", !xpc_dictionary_get_bool(dict, "i") && xpc_dictionary_get_uint64(dict, "s") == 0);
	CHECK("wrong type: data of a string is NULL with length 0", (dl = 99, xpc_dictionary_get_data(dict, "s", &dl) == NULL) && dl == 0);

	// arrays and nested containers
	xpc_object_t arr = xpc_array_create(NULL, 0);
	xpc_array_append_value(arr, i); xpc_array_set_string(arr, XPC_ARRAY_APPEND, "two"); xpc_array_set_int64(arr, XPC_ARRAY_APPEND, 3);
	CHECK("array: count, int64, string, value", xpc_array_get_count(arr) == 3 && xpc_array_get_int64(arr, 0) == -42 && !strcmp(xpc_array_get_string(arr, 1), "two") && xpc_array_get_value(arr, 2) != NULL);
	CHECK("array: wrong type gives the default", xpc_array_get_string(arr, 0) == NULL && xpc_array_get_int64(arr, 1) == 0);
	xpc_object_t inner = xpc_dictionary_create(NULL, NULL, 0); xpc_dictionary_set_value(inner, "list", arr);
	xpc_object_t outer = xpc_dictionary_create(NULL, NULL, 0); xpc_dictionary_set_value(outer, "inner", inner);
	xpc_object_t got = xpc_dictionary_get_value(xpc_dictionary_get_value(outer, "inner"), "list");
	CHECK("nested: dictionary in dictionary in array", got == arr && xpc_get_type(got) == XPC_TYPE_ARRAY && xpc_array_get_count(got) == 3);
	xpc_release(inner); xpc_release(arr);
	CHECK("nested: the outer dictionary keeps the inner ones alive", xpc_array_get_count(xpc_dictionary_get_value(xpc_dictionary_get_value(outer, "inner"), "list")) == 3);
	xpc_object_t ks[2] = {i, s}; const char *kn[2] = {"a", "b"};
	xpc_object_t made = xpc_dictionary_create(kn, ks, 2);
	CHECK("dictionary_create with keys and values", xpc_dictionary_get_count(made) == 2 && xpc_dictionary_get_value(made, "b") == s);

	// copy, equal, hash, description
	xpc_object_t c = xpc_copy(s);
	CHECK("copy and equal of strings", xpc_equal(c, s) && xpc_hash(c) == xpc_hash(s) && !xpc_equal(s, i));
	char *desc = xpc_copy_description(dict);
	CHECK("copy_description of a dictionary", desc && strstr(desc, "dictionary") && strstr(desc, "text")); if (desc) free(desc);

	// no connection, no service
	CHECK("xpc_connection_create_mach_service answers NULL", xpc_connection_create_mach_service("com.apple.pboard", NULL, 0) == NULL);
	CHECK("a dictionary that did not come over a connection has no reply", xpc_dictionary_create_reply(dict) == NULL);
	CHECK("such a dictionary has no remote connection", xpc_dictionary_get_remote_connection(dict) == NULL);
	CHECK("the error objects are errors", xpc_get_type(XPC_ERROR_CONNECTION_INVALID) == XPC_TYPE_ERROR && XPC_ERROR_CONNECTION_INVALID != XPC_ERROR_CONNECTION_INTERRUPTED && xpc_dictionary_get_string(XPC_ERROR_CONNECTION_INVALID, XPC_ERROR_KEY_DESCRIPTION) != NULL);
	CHECK("xpc_get_type of NULL is NULL", xpc_get_type(NULL) == NULL);

	// objects go away: 20000 nested dictionaries made and released, and a use after that still works
	for (int k = 0; k < 20000; k++) {
		xpc_object_t a = xpc_dictionary_create(NULL, NULL, 0), z = xpc_array_create(NULL, 0);
		xpc_array_set_string(z, XPC_ARRAY_APPEND, "x"); xpc_dictionary_set_value(a, "z", z); xpc_dictionary_set_data(a, "d", raw, 5);
		xpc_release(z); xpc_release(a);
	}
	CHECK("20000 containers made and released", xpc_dictionary_get_int64(dict, "i") == 9);

	printf("%d checks, %d failed\n", total, fails);
	return fails;
}
