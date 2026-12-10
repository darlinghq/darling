/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// An i386 program that uses the host's libdbus-1 through Darling's wrapper (libdbus.dylib, src/native), as AppKit's
// D-Bus integrations do: in process through the bridge (src/startup/mldr/emu/emu_hostlib32.c and the iterator thunks
// of emu_hostlib32_dbus.c). It covers DBusError (its bitfields and strings), a private connection
// to a bus, a method call with a reply (ListNames: an array of strings read with a recursing iterator), and a signal
// the program sends itself with arguments of every basic type, an array of int32 (fixed array), a variant and a
// dictionary, which it reads back. Built against the host's headers, as Darling's own i386 code is (their
// dbus-arch-deps.h is the host's, whose dbus_int64_t is a long: the 64-bit values here are int64_t and uint64_t):
//
//   N=$DESTDIR/usr/libexec/darling/usr/lib/native   # the installed wrappers
//   clang -target i386-apple-macos10.13 -isysroot $SDK -I/usr/include/dbus-1.0 -I/usr/lib/dbus-1.0/include \
//     -o i386_dbus tests/mldr/i386_dbus.c $N/libdbus.dylib
//
// Run it in Darling with the address of a bus it may use (a private dbus-daemon's): i386_dbus <address>.
// tests/ppc-hostlibs/build.sh builds it for ppc.

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <dbus/dbus.h>

static int failures;
#define CHECK(c, ...) do { int ok_ = !!(c); printf("%s: ", ok_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
	if (!ok_) failures++; } while (0)

#define PATH "/org/darlinghq/Test"
#define IFACE "org.darlinghq.Test"

static void test_error(void)
{
	DBusError err;
	dbus_error_init(&err);
	CHECK(!dbus_error_is_set(&err) && err.name == NULL, "dbus_error_init");
	DBusConnection* c = dbus_connection_open_private("nosuchtransport:", &err);
	CHECK(c == NULL && dbus_error_is_set(&err) && err.name != NULL && err.message != NULL,
		"an error from a bad address: %s: %s", err.name ? err.name : "-", err.message ? err.message : "-");
	CHECK(dbus_error_has_name(&err, DBUS_ERROR_BAD_ADDRESS), "its name");
	dbus_error_free(&err);
	CHECK(!dbus_error_is_set(&err), "dbus_error_free");
}

static DBusConnection* connect_to(const char* address)
{
	DBusError err;
	dbus_error_init(&err);
	DBusConnection* c = dbus_connection_open_private(address, &err);
	CHECK(c != NULL, "dbus_connection_open_private%s%s", err.message ? ": " : "", err.message ? err.message : "");
	dbus_error_free(&err);
	if (c == NULL)
		return NULL;
	dbus_connection_set_exit_on_disconnect(c, FALSE);
	CHECK(dbus_bus_register(c, &err), "dbus_bus_register");
	dbus_error_free(&err);
	const char* name = dbus_bus_get_unique_name(c);
	CHECK(name != NULL && name[0] == ':', "unique name %s", name ? name : "-");
	int fd = -1;
	CHECK(dbus_connection_get_unix_fd(c, &fd) && fd >= 0, "dbus_connection_get_unix_fd: %d", fd);
	return c;
}

static void test_list_names(DBusConnection* c)
{
	DBusMessage* m = dbus_message_new_method_call(DBUS_SERVICE_DBUS, DBUS_PATH_DBUS, DBUS_INTERFACE_DBUS, "ListNames");
	DBusError err;
	dbus_error_init(&err);
	DBusMessage* reply = dbus_connection_send_with_reply_and_block(c, m, 5000, &err);
	dbus_message_unref(m);
	CHECK(reply != NULL, "ListNames%s%s", err.message ? ": " : "", err.message ? err.message : "");
	dbus_error_free(&err);
	if (reply == NULL)
		return;
	DBusMessageIter it, names;
	int found_bus = 0, found_self = 0, count = 0;
	const char* self = dbus_bus_get_unique_name(c);
	if (dbus_message_iter_init(reply, &it) && dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY &&
	    dbus_message_iter_get_element_type(&it) == DBUS_TYPE_STRING) {
		dbus_message_iter_recurse(&it, &names);
		while (dbus_message_iter_get_arg_type(&names) == DBUS_TYPE_STRING) {
			const char* s = NULL;
			dbus_message_iter_get_basic(&names, &s);
			count++;
			found_bus |= s != NULL && strcmp(s, DBUS_SERVICE_DBUS) == 0;
			found_self |= s != NULL && self != NULL && strcmp(s, self) == 0;
			dbus_message_iter_next(&names);
		}
	}
	CHECK(found_bus && found_self, "ListNames: %d names, the bus's and this connection's among them", count);
	dbus_message_unref(reply);
}

struct values {
	unsigned char y;
	dbus_bool_t b;
	dbus_int16_t n;
	dbus_uint16_t q;
	dbus_int32_t i;
	dbus_uint32_t u;
	int64_t x;
	uint64_t t;
	double d;
	const char* s;
	const char* o;
	const char* g;
};

static void append_all(DBusMessage* m, const struct values* v, const dbus_int32_t* array, int n)
{
	DBusMessageIter it, sub, var, dict, entry;
	dbus_message_iter_init_append(m, &it);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_BYTE, &v->y);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_BOOLEAN, &v->b);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_INT16, &v->n);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT16, &v->q);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_INT32, &v->i);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT32, &v->u);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_INT64, &v->x);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_UINT64, &v->t);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_DOUBLE, &v->d);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_STRING, &v->s);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_OBJECT_PATH, &v->o);
	dbus_message_iter_append_basic(&it, DBUS_TYPE_SIGNATURE, &v->g);
	dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, DBUS_TYPE_INT32_AS_STRING, &sub);
	dbus_message_iter_append_fixed_array(&sub, DBUS_TYPE_INT32, &array, n);
	dbus_message_iter_close_container(&it, &sub);
	dbus_message_iter_open_container(&it, DBUS_TYPE_VARIANT, DBUS_TYPE_STRING_AS_STRING, &var);
	dbus_message_iter_append_basic(&var, DBUS_TYPE_STRING, &v->s);
	dbus_message_iter_close_container(&it, &var);
	// a{sv} with two entries, and one more opened and abandoned
	dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, "{sv}", &dict);
	for (int k = 0; k < 2; k++) {
		const char* key = k ? "second" : "first";
		dbus_message_iter_open_container(&dict, DBUS_TYPE_DICT_ENTRY, NULL, &entry);
		dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
		dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, DBUS_TYPE_UINT32_AS_STRING, &var);
		dbus_uint32_t value = 100 + k;
		dbus_message_iter_append_basic(&var, DBUS_TYPE_UINT32, &value);
		dbus_message_iter_close_container(&entry, &var);
		dbus_message_iter_close_container(&dict, &entry);
	}
	dbus_message_iter_close_container(&it, &dict);
}

static void read_all(DBusMessage* m, const struct values* v, const dbus_int32_t* array, int n)
{
	DBusMessageIter it, sub, var, dict, entry;
	struct values r;
	memset(&r, 0, sizeof(r));
	CHECK(dbus_message_iter_init(m, &it), "dbus_message_iter_init");
	CHECK(dbus_message_iter_get_signature(&it) != NULL, "a signature");
	const int types[] = { DBUS_TYPE_BYTE, DBUS_TYPE_BOOLEAN, DBUS_TYPE_INT16, DBUS_TYPE_UINT16, DBUS_TYPE_INT32,
		DBUS_TYPE_UINT32, DBUS_TYPE_INT64, DBUS_TYPE_UINT64, DBUS_TYPE_DOUBLE, DBUS_TYPE_STRING, DBUS_TYPE_OBJECT_PATH,
		DBUS_TYPE_SIGNATURE };
	void* const out[] = { &r.y, &r.b, &r.n, &r.q, &r.i, &r.u, &r.x, &r.t, &r.d, &r.s, &r.o, &r.g };
	int types_ok = 1;
	for (size_t k = 0; k < sizeof(types) / sizeof(types[0]); k++) {
		types_ok &= dbus_message_iter_get_arg_type(&it) == types[k];
		dbus_message_iter_get_basic(&it, out[k]);
		dbus_message_iter_next(&it);
	}
	CHECK(types_ok, "the types of the basic arguments");
	CHECK(r.y == v->y && r.b == v->b && r.n == v->n && r.q == v->q && r.i == v->i && r.u == v->u, "small integers");
	CHECK(r.x == v->x && r.t == v->t && r.d == v->d, "64-bit integers and a double");
	CHECK(r.s && r.o && r.g && strcmp(r.s, v->s) == 0 && strcmp(r.o, v->o) == 0 && strcmp(r.g, v->g) == 0,
		"string, object path and signature");

	CHECK(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY &&
		dbus_message_iter_get_element_type(&it) == DBUS_TYPE_INT32, "an array of int32");
	dbus_message_iter_recurse(&it, &sub);
	const dbus_int32_t* got = NULL;
	int got_n = 0;
	dbus_message_iter_get_fixed_array(&sub, &got, &got_n);
	CHECK(got != NULL && got_n == n && memcmp(got, array, n * sizeof(*got)) == 0, "its %d elements", got_n);
	dbus_message_iter_next(&it);

	CHECK(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_VARIANT, "a variant");
	dbus_message_iter_recurse(&it, &var);
	const char* vs = NULL;
	if (dbus_message_iter_get_arg_type(&var) == DBUS_TYPE_STRING)
		dbus_message_iter_get_basic(&var, &vs);
	CHECK(vs != NULL && strcmp(vs, v->s) == 0, "the string in it");
	dbus_message_iter_next(&it);

	CHECK(dbus_message_iter_get_arg_type(&it) == DBUS_TYPE_ARRAY, "a dictionary");
	dbus_message_iter_recurse(&it, &dict);
	int entries = 0, entries_ok = 1;
	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY) {
		// a copy of the iterator, by assignment, reads on from where the original was
		DBusMessageIter copy = dict;
		dbus_message_iter_recurse(&copy, &entry);
		const char* key = NULL;
		dbus_uint32_t value = 0;
		dbus_message_iter_get_basic(&entry, &key);
		dbus_message_iter_next(&entry);
		dbus_message_iter_recurse(&entry, &var);
		dbus_message_iter_get_basic(&var, &value);
		entries_ok &= key != NULL && strcmp(key, entries ? "second" : "first") == 0 && value == 100u + entries;
		entries++;
		dbus_message_iter_next(&dict);
	}
	CHECK(entries == 2 && entries_ok, "its %d entries", entries);
	CHECK(!dbus_message_iter_has_next(&it), "nothing after it");
}

static void test_signal(DBusConnection* c)
{
	DBusError err;
	dbus_error_init(&err);
	dbus_bus_add_match(c, "type='signal',interface='" IFACE "'", &err);
	CHECK(!dbus_error_is_set(&err), "dbus_bus_add_match");
	dbus_error_free(&err);

	const struct values v = { 0xa5, TRUE, -1234, 54321, -12345678, 0xdeadbeefu, -1234567890123LL,
		0xfedcba9876543210ULL, 3.25, "a string", "/an/object/path", "a{sv}" };
	static const dbus_int32_t array[] = { 1, -2, 3, 0x7fffffff };
	DBusMessage* m = dbus_message_new_signal(PATH, IFACE, "Values");
	dbus_message_set_destination(m, dbus_bus_get_unique_name(c));
	append_all(m, &v, array, 4);
	// a container opened and then abandoned leaves the message as it was
	DBusMessage* other = dbus_message_new_signal(PATH, IFACE, "Abandoned");
	DBusMessageIter it, sub;
	dbus_message_iter_init_append(other, &it);
	dbus_message_iter_open_container(&it, DBUS_TYPE_ARRAY, DBUS_TYPE_STRING_AS_STRING, &sub);
	dbus_message_iter_abandon_container(&it, &sub);
	CHECK(strcmp(dbus_message_get_signature(other), "") == 0, "an abandoned container");
	dbus_message_unref(other);

	dbus_uint32_t serial = 0;
	CHECK(dbus_connection_send(c, m, &serial) && serial != 0, "dbus_connection_send: serial %u", serial);
	dbus_message_unref(m);
	dbus_connection_flush(c);

	DBusMessage* in = NULL;
	for (int tries = 0; tries < 50 && in == NULL; tries++) {
		dbus_connection_read_write(c, 100);
		while ((in = dbus_connection_pop_message(c)) != NULL) {
			if (dbus_message_is_signal(in, IFACE, "Values"))
				break;
			dbus_message_unref(in);
		}
	}
	CHECK(in != NULL, "the signal came back");
	if (in == NULL)
		return;
	CHECK(dbus_message_get_type(in) == DBUS_MESSAGE_TYPE_SIGNAL && strcmp(dbus_message_get_path(in), PATH) == 0 &&
		strcmp(dbus_message_get_interface(in), IFACE) == 0 && strcmp(dbus_message_get_member(in), "Values") == 0,
		"its header");
	read_all(in, &v, array, 4);
	dbus_message_unref(in);
}

int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		fprintf(stderr, "usage: %s <bus address>\n", argv[0]);
		return 2;
	}
	test_error();
	DBusConnection* c = connect_to(argv[1]);
	if (c != NULL) {
		test_list_names(c);
		test_signal(c);
		dbus_connection_close(c);
		dbus_connection_unref(c);
	}
	printf("%s (%d failures)\n", failures ? "FAILED" : "ALL PASSED", failures);
	return failures != 0;
}
