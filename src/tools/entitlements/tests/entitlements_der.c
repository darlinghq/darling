/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Host test of the entitlements DER encoder. The expected bytes were put together by hand from the
 * ASN.1 DER rules (X.690): APPLICATION 16 { INTEGER 1, CONTEXT 16 { SEQUENCE { UTF8String key, value } ... } }.
 * The single-key vectors also agree with those in the test suite of the open-source apple-codesign tool
 * (https://github.com/indygreg/apple-platform-rs, apple-codesign/src/plist_der.rs, MPL-2.0), whose
 * authors captured them from Apple's own tool; they were not copied from it.
 */

#include "../entitlements-der.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;

#define CHECK(name, cond) do { ++checks; if (!(cond)) { printf("FAIL: %s\n", name); ++failures; } } while (0)

static const uint8_t want_empty[] = {
	0x70, 0x05, 0x02, 0x01, 0x01, 0xb0, 0x00,
};
static const uint8_t want_false[] = {
	0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x01, 0x01, 0x00,
};
static const uint8_t want_true[] = {
	0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x01, 0x01, 0xff,
};
static const uint8_t want_string[] = {
	0x70, 0x13, 0x02, 0x01, 0x01, 0xb0, 0x0e, 0x30, 0x0c, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x0c, 0x05, 0x76, 0x61, 0x6c, 0x75, 0x65,
};
static const uint8_t want_empty_string[] = {
	0x70, 0x0e, 0x02, 0x01, 0x01, 0xb0, 0x09, 0x30, 0x07, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x0c, 0x00,
};
static const uint8_t want_array[] = {
	0x70, 0x19, 0x02, 0x01, 0x01, 0xb0, 0x14, 0x30, 0x12, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x30, 0x0b, 0x01, 0x01, 0xff, 0x0c, 0x03, 0x66, 0x6f, 0x6f,
	0x02, 0x01, 0x07,
};
static const uint8_t want_empty_array[] = {
	0x70, 0x0e, 0x02, 0x01, 0x01, 0xb0, 0x09, 0x30, 0x07, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x30, 0x00,
};
static const uint8_t want_nested_dict[] = {
	0x70, 0x1a, 0x02, 0x01, 0x01, 0xb0, 0x15, 0x30, 0x13, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0xb0, 0x0c, 0x30, 0x0a, 0x0c, 0x05, 0x69, 0x6e, 0x6e, 0x65,
	0x72, 0x01, 0x01, 0x00,
};
static const uint8_t want_empty_nested_dict[] = {
	0x70, 0x0e, 0x02, 0x01, 0x01, 0xb0, 0x09, 0x30, 0x07, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0xb0, 0x00,
};
static const uint8_t want_sorted[] = {
	0x70, 0x25, 0x02, 0x01, 0x01, 0xb0, 0x20, 0x30, 0x08, 0x0c, 0x03, 0x6b,
	0x65, 0x79, 0x01, 0x01, 0x00, 0x30, 0x09, 0x0c, 0x04, 0x6b, 0x65, 0x79,
	0x32, 0x01, 0x01, 0xff, 0x30, 0x09, 0x0c, 0x04, 0x6b, 0x65, 0x79, 0x33,
	0x02, 0x01, 0x2a,
};
static const uint8_t want_bytewise[] = {
	0x70, 0x27, 0x02, 0x01, 0x01, 0xb0, 0x22, 0x30, 0x06, 0x0c, 0x01, 0x42,
	0x01, 0x01, 0xff, 0x30, 0x06, 0x0c, 0x01, 0x61, 0x01, 0x01, 0xff, 0x30,
	0x08, 0x0c, 0x03, 0x61, 0x2e, 0x62, 0x01, 0x01, 0xff, 0x30, 0x06, 0x0c,
	0x01, 0x62, 0x01, 0x01, 0xff,
};
static const uint8_t want_build_entitlements[] = {
	0x70, 0x53, 0x02, 0x01, 0x01, 0xb0, 0x4e, 0x30, 0x24, 0x0c, 0x20, 0x63,
	0x6f, 0x6d, 0x2e, 0x61, 0x70, 0x70, 0x6c, 0x65, 0x2e, 0x61, 0x70, 0x70,
	0x6c, 0x69, 0x63, 0x61, 0x74, 0x69, 0x6f, 0x6e, 0x2d, 0x69, 0x64, 0x65,
	0x6e, 0x74, 0x69, 0x66, 0x69, 0x65, 0x72, 0x0c, 0x00, 0x30, 0x26, 0x0c,
	0x21, 0x63, 0x6f, 0x6d, 0x2e, 0x61, 0x70, 0x70, 0x6c, 0x65, 0x2e, 0x73,
	0x65, 0x63, 0x75, 0x72, 0x69, 0x74, 0x79, 0x2e, 0x67, 0x65, 0x74, 0x2d,
	0x74, 0x61, 0x73, 0x6b, 0x2d, 0x61, 0x6c, 0x6c, 0x6f, 0x77, 0x01, 0x01,
	0xff,
};
static const uint8_t want_array_of_dicts[] = {
	0x70, 0x20, 0x02, 0x01, 0x01, 0xb0, 0x1b, 0x30, 0x19, 0x0c, 0x01, 0x6b,
	0x30, 0x14, 0xb0, 0x08, 0x30, 0x06, 0x0c, 0x01, 0x78, 0x02, 0x01, 0x01,
	0xb0, 0x08, 0x30, 0x06, 0x0c, 0x01, 0x79, 0x0c, 0x01, 0x7a,
};
/*
 * The DER entitlements blob that Apple's `codesign` embedded in the ad-hoc signed fixture
 * src/external/darlingserver/tests/fixtures/codesign/adhoc-runtime-ent, for the entitlements plist
 * ent.plist next to it (get-task-allow true, cs.disable-library-validation false, a string).
 */
static const uint8_t want_apple_fixture[] = {
	0x70, 0x81, 0x89, 0x02, 0x01, 0x01, 0xb0, 0x81, 0x83, 0x30, 0x35, 0x0c,
	0x30, 0x63, 0x6f, 0x6d, 0x2e, 0x61, 0x70, 0x70, 0x6c, 0x65, 0x2e, 0x73,
	0x65, 0x63, 0x75, 0x72, 0x69, 0x74, 0x79, 0x2e, 0x63, 0x73, 0x2e, 0x64,
	0x69, 0x73, 0x61, 0x62, 0x6c, 0x65, 0x2d, 0x6c, 0x69, 0x62, 0x72, 0x61,
	0x72, 0x79, 0x2d, 0x76, 0x61, 0x6c, 0x69, 0x64, 0x61, 0x74, 0x69, 0x6f,
	0x6e, 0x01, 0x01, 0x00, 0x30, 0x26, 0x0c, 0x21, 0x63, 0x6f, 0x6d, 0x2e,
	0x61, 0x70, 0x70, 0x6c, 0x65, 0x2e, 0x73, 0x65, 0x63, 0x75, 0x72, 0x69,
	0x74, 0x79, 0x2e, 0x67, 0x65, 0x74, 0x2d, 0x74, 0x61, 0x73, 0x6b, 0x2d,
	0x61, 0x6c, 0x6c, 0x6f, 0x77, 0x01, 0x01, 0xff, 0x30, 0x22, 0x0c, 0x19,
	0x6f, 0x72, 0x67, 0x2e, 0x64, 0x61, 0x72, 0x6c, 0x69, 0x6e, 0x67, 0x68,
	0x71, 0x2e, 0x74, 0x65, 0x73, 0x74, 0x2e, 0x73, 0x74, 0x72, 0x69, 0x6e,
	0x67, 0x0c, 0x05, 0x76, 0x61, 0x6c, 0x75, 0x65,
};

static const uint8_t want_long_prefix_127[] = { 0x70, 0x81, 0x8f, 0x02, 0x01, 0x01, 0xb0, 0x81, 0x89, 0x30, 0x81, 0x86, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x7f };
static const uint8_t want_long_prefix_128[] = { 0x70, 0x81, 0x91, 0x02, 0x01, 0x01, 0xb0, 0x81, 0x8b, 0x30, 0x81, 0x88, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x81, 0x80 };
static const uint8_t want_long_prefix_65535[] = { 0x70, 0x83, 0x01, 0x00, 0x15, 0x02, 0x01, 0x01, 0xb0, 0x83, 0x01, 0x00, 0x0d, 0x30, 0x83, 0x01, 0x00, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x82, 0xff, 0xff };
static const uint8_t want_long_prefix_65536[] = { 0x70, 0x83, 0x01, 0x00, 0x17, 0x02, 0x01, 0x01, 0xb0, 0x83, 0x01, 0x00, 0x0f, 0x30, 0x83, 0x01, 0x00, 0x0a, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x83, 0x01, 0x00, 0x00 };

static const uint8_t want_long_prefix_200[] = {
	0x70, 0x81, 0xd9, 0x02, 0x01, 0x01, 0xb0, 0x81, 0xd3, 0x30, 0x81, 0xd0,
	0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x81, 0xc8,
};
static const uint8_t want_long_prefix_300[] = {
	0x70, 0x82, 0x01, 0x40, 0x02, 0x01, 0x01, 0xb0, 0x82, 0x01, 0x39, 0x30,
	0x82, 0x01, 0x35, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x0c, 0x82, 0x01, 0x2c,
};
static const struct { int64_t value; size_t length; uint8_t der[24]; } integers[] = {
	{ 0, 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0x00 } },
	{ 1, 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0x01 } },
	{ 42, 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0x2a } },
	{ 127, 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0x7f } },
	{ 128, 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0x00, 0x80 } },
	{ 255, 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0x00, 0xff } },
	{ 256, 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0x01, 0x00 } },
	{ (-1), 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0xff } },
	{ (-128), 17, { 0x70, 0x0f, 0x02, 0x01, 0x01, 0xb0, 0x0a, 0x30, 0x08, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x01, 0x80 } },
	{ (-129), 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0xff, 0x7f } },
	{ 32767, 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0x7f, 0xff } },
	{ 32768, 19, { 0x70, 0x11, 0x02, 0x01, 0x01, 0xb0, 0x0c, 0x30, 0x0a, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x03, 0x00, 0x80, 0x00 } },
	{ (-32768), 18, { 0x70, 0x10, 0x02, 0x01, 0x01, 0xb0, 0x0b, 0x30, 0x09, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x02, 0x80, 0x00 } },
	{ (-32769), 19, { 0x70, 0x11, 0x02, 0x01, 0x01, 0xb0, 0x0c, 0x30, 0x0a, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x03, 0xff, 0x7f, 0xff } },
	{ 2147483647, 20, { 0x70, 0x12, 0x02, 0x01, 0x01, 0xb0, 0x0d, 0x30, 0x0b, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x04, 0x7f, 0xff, 0xff, 0xff } },
	{ 2147483648, 21, { 0x70, 0x13, 0x02, 0x01, 0x01, 0xb0, 0x0e, 0x30, 0x0c, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x05, 0x00, 0x80, 0x00, 0x00, 0x00 } },
	{ INT64_MAX, 24, { 0x70, 0x16, 0x02, 0x01, 0x01, 0xb0, 0x11, 0x30, 0x0f, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x08, 0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff } },
	{ INT64_MIN, 24, { 0x70, 0x16, 0x02, 0x01, 0x01, 0xb0, 0x11, 0x30, 0x0f, 0x0c, 0x03, 0x6b, 0x65, 0x79, 0x02, 0x08, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
};

static struct ent_value boolean(bool value) { return (struct ent_value){ .kind = ENT_BOOL, .boolean = value }; }
static struct ent_value integer(int64_t value) { return (struct ent_value){ .kind = ENT_INT, .integer = value }; }
static struct ent_value string(const char* value) { return (struct ent_value){ .kind = ENT_STRING, .string = value }; }

static struct ent_value array(struct ent_value* elements, size_t count) {
	return (struct ent_value){ .kind = ENT_ARRAY, .elements = elements, .count = count };
}

static struct ent_value dict(struct ent_member* members, size_t count) {
	return (struct ent_value){ .kind = ENT_DICT, .members = members, .count = count };
}

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* encodes @p root and compares with @p want */
static void expect(const char* name, const struct ent_value* root, const uint8_t* want, size_t want_length) {
	uint8_t* der = NULL;
	size_t length = 0;
	const char* error = NULL;

	if (ent_der_encode(root, &der, &length, &error) != 0) {
		printf("FAIL: %s: encoding failed: %s\n", name, error);
		++checks;
		++failures;
		return;
	}
	CHECK(name, length == want_length && memcmp(der, want, want_length) == 0);
	if (length != want_length || memcmp(der, want, want_length) != 0) {
		printf("  got %zu bytes:", length);
		for (size_t i = 0; i < length; ++i) {
			printf(" %02x", der[i]);
		}
		printf("\n");
	}
	free(der);
}

#define EXPECT(name, root, want) expect(name, root, want, sizeof(want))

static void expect_failure(const char* name, const struct ent_value* root, const char* want_error) {
	uint8_t* der = NULL;
	size_t length = 0;
	const char* error = NULL;

	CHECK(name, ent_der_encode(root, &der, &length, &error) == -1 && error && strstr(error, want_error));
}

static void test_scalars(void) {
	struct ent_member m[1];
	struct ent_value root = dict(m, 1);

	root = dict(NULL, 0);
	EXPECT("empty dictionary", &root, want_empty);

	root = dict(m, 1);
	m[0] = (struct ent_member){ "key", boolean(false) };
	EXPECT("boolean false", &root, want_false);
	m[0].value = boolean(true);
	EXPECT("boolean true", &root, want_true);
	m[0].value = string("value");
	EXPECT("string", &root, want_string);
	m[0].value = string("");
	EXPECT("empty string", &root, want_empty_string);

	for (size_t i = 0; i < COUNT(integers); ++i) {
		char name[48];
		snprintf(name, sizeof(name), "integer %lld", (long long)integers[i].value);
		m[0].value = integer(integers[i].value);
		expect(name, &root, integers[i].der, integers[i].length);
	}
}

static void test_containers(void) {
	struct ent_value elements[3] = { boolean(true), string("foo"), integer(7) };
	struct ent_member inner[1] = { { "inner", boolean(false) } };
	struct ent_member m[1];
	struct ent_value root = dict(m, 1);

	m[0] = (struct ent_member){ "key", array(elements, 3) };
	EXPECT("array of mixed values", &root, want_array);
	m[0].value = array(NULL, 0);
	EXPECT("empty array", &root, want_empty_array);
	m[0].value = dict(inner, 1);
	EXPECT("nested dictionary", &root, want_nested_dict);
	m[0].value = dict(NULL, 0);
	EXPECT("empty nested dictionary", &root, want_empty_nested_dict);

	struct ent_member x[1] = { { "x", integer(1) } }, y[1] = { { "y", string("z") } };
	struct ent_value dicts[2] = { dict(x, 1), dict(y, 1) };
	m[0] = (struct ent_member){ "k", array(dicts, 2) };
	EXPECT("array of dictionaries", &root, want_array_of_dicts);
}

static void test_ordering(void) {
	/* the members are given out of order; the output sorts them by the key's bytes */
	struct ent_member three[3] = { { "key3", integer(42) }, { "key", boolean(false) }, { "key2", boolean(true) } };
	struct ent_value root = dict(three, 3);
	EXPECT("keys sorted", &root, want_sorted);

	/* an upper-case letter sorts before a lower-case one, and a key before the keys it prefixes */
	struct ent_member four[4] = { { "b", boolean(true) }, { "B", boolean(true) }, { "a.b", boolean(true) }, { "a", boolean(true) } };
	root = dict(four, 4);
	EXPECT("keys compared bytewise", &root, want_bytewise);

	struct ent_member build[2] = { { "com.apple.security.get-task-allow", boolean(true) }, { "com.apple.application-identifier", string("") } };
	root = dict(build, 2);
	EXPECT("entitlements of a debug build", &root, want_build_entitlements);
}

static void test_apple_fixture(void) {
	struct ent_member m[3] = {
		{ "org.darlinghq.test.string", string("value") },
		{ "com.apple.security.get-task-allow", boolean(true) },
		{ "com.apple.security.cs.disable-library-validation", boolean(false) },
	};
	struct ent_value root = dict(m, 3);

	EXPECT("entitlements as Apple's codesign encoded them", &root, want_apple_fixture);
}

/* lengths of 128 bytes and more use the long form: 127 is the last short one, and 65536 needs three length bytes */
static void test_long_lengths(void) {
	static const struct { const uint8_t* prefix; size_t prefix_length; size_t size; char fill; } cases[] = {
		{ want_long_prefix_127, sizeof(want_long_prefix_127), 127, 'a' },
		{ want_long_prefix_128, sizeof(want_long_prefix_128), 128, 'b' },
		{ want_long_prefix_200, sizeof(want_long_prefix_200), 200, 'x' },
		{ want_long_prefix_300, sizeof(want_long_prefix_300), 300, 'y' },
		{ want_long_prefix_65535, sizeof(want_long_prefix_65535), 65535, 'c' },
		{ want_long_prefix_65536, sizeof(want_long_prefix_65536), 65536, 'd' },
	};

	for (size_t i = 0; i < COUNT(cases); ++i) {
		struct ent_member m[1];
		struct ent_value root = dict(m, 1);
		char* text = malloc(cases[i].size + 1);
		uint8_t* der = NULL;
		size_t length = 0;
		const char* error = NULL;

		memset(text, cases[i].fill, cases[i].size);
		text[cases[i].size] = 0;
		m[0] = (struct ent_member){ "key", string(text) };
		CHECK("long string encodes", ent_der_encode(&root, &der, &length, &error) == 0);
		CHECK("long string header", length == cases[i].prefix_length + cases[i].size && memcmp(der, cases[i].prefix, cases[i].prefix_length) == 0);
		CHECK("long string content", length == cases[i].prefix_length + cases[i].size && memcmp(der + cases[i].prefix_length, text, cases[i].size) == 0);
		free(der);
		free(text);
	}
}

static void test_errors(void) {
	struct ent_member twice[2] = { { "key", boolean(true) }, { "key", boolean(false) } };
	struct ent_value root = dict(twice, 2);
	expect_failure("duplicate key", &root, "duplicate");

	struct ent_member empty_key[] = { { "", boolean(true) } };
	root = dict(empty_key, 1);
	expect_failure("empty key", &root, "empty key");

	root = boolean(true);
	expect_failure("top level is not a dictionary", &root, "dictionary");
	root = array(NULL, 0);
	expect_failure("top level is an array", &root, "dictionary");

	/* chain[k] is an array holding chain[k + 1]; chain[ENT_MAX_DEPTH + 1] is a scalar. Counting the top-level
	 * dictionary, chain[1] makes ENT_MAX_DEPTH + 1 containers nested (too many); chain[2] makes ENT_MAX_DEPTH. */
	struct ent_value chain[ENT_MAX_DEPTH + 2];
	struct ent_member m[1] = { { "key", { 0 } } };
	chain[ENT_MAX_DEPTH + 1] = boolean(true);
	for (int i = ENT_MAX_DEPTH; i >= 0; --i) {
		chain[i] = array(&chain[i + 1], 1);
	}
	m[0].value = chain[1];
	root = dict(m, 1);
	expect_failure("nesting too deep", &root, "too deeply");

	/* one array fewer is accepted */
	m[0].value = chain[2];
	uint8_t* der = NULL;
	size_t length = 0;
	const char* error = NULL;
	CHECK("deepest allowed nesting", ent_der_encode(&root, &der, &length, &error) == 0);
	free(der);
}

static void expect_read(const char* name, const uint8_t* bytes, size_t length) {
	struct ent_value root;
	bool decoded = ent_der_decode(bytes, length, &root) == ENT_DER_OK;
	CHECK(name, decoded);
	if (decoded) {
		uint8_t* encoded = NULL;
		size_t encoded_length = 0;
		const char* error = NULL;
		CHECK("canonical round trip", ent_der_encode(&root, &encoded, &encoded_length, &error) == 0 &&
		      encoded_length == length && memcmp(encoded, bytes, length) == 0);
		free(encoded);
	}
	ent_value_free(&root);
}

static void test_decoder(void) {
	expect_read("read version 1", want_empty, sizeof(want_empty));
	expect_read("read nested containers", want_array_of_dicts, sizeof(want_array_of_dicts));
	expect_read("read long lengths", want_apple_fixture, sizeof(want_apple_fixture));
	for (size_t i = 0; i < COUNT(integers); ++i) {
		expect_read("read signed integer", integers[i].der, integers[i].length);
	}

	struct ent_value root;
	for (size_t i = 0; i < sizeof(want_apple_fixture); ++i) {
		CHECK("reject truncated dictionary", ent_der_decode(want_apple_fixture, i, &root) == ENT_DER_MALFORMED);
	}

	/* Synthetic vectors checked with CEManagedContextFromCFData on macOS 26.7.3. */
	static const uint8_t legacy[] = {
		0x31, 0x18, 0x30, 0x06, 0x0c, 0x01, 'b', 0x0c, 0x01, 'x',
		0x30, 0x06, 0x0c, 0x01, 'a', 0x0c, 0x01, 'x',
		0x30, 0x06, 0x0c, 0x01, 'a', 0x0c, 0x01, 'y',
	};
	static const uint8_t legacy_nested[] = {
		0x31, 0x0f, 0x30, 0x0d, 0x0c, 0x01, 'a', 0x31, 0x08,
		0x30, 0x06, 0x0c, 0x01, 'b', 0x0c, 0x01, 'x',
	};
	static const uint8_t long_form[] = {
		0x70, 0x81, 0x05, 0x02, 0x01, 0x01, 0xb0, 0x00,
	};
	static const uint8_t trailing[] = {
		0x70, 0x08, 0x02, 0x01, 0x01, 0xb0, 0x00, 0x02, 0x01, 0x01, 0x00,
	};
	static const uint8_t unusual_scalars[] = {
		0x70, 0x25, 0x02, 0x01, 0x01, 0xb0, 0x20,
		0x30, 0x06, 0x0c, 0x01, 'a', 0x01, 0x01, 0x01,
		0x30, 0x07, 0x0c, 0x01, 'b', 0x02, 0x02, 0xff, 0xff,
		0x30, 0x05, 0x0c, 0x01, 'c', 0x02, 0x00,
		0x30, 0x06, 0x0c, 0x01, 'd', 0x0c, 0x01, 0xff,
	};
	static const struct {
		const char* name;
		const char* bytes;
		size_t length;
	} invalid[] = {
#define INVALID(name, bytes) { name, bytes, sizeof(bytes) - 1 }
		INVALID("reject indefinite lengths", "\x70\x80\x02\x01\x01\xb0\x00\x00\x00"),
		INVALID("reject oversize length", "\x70\x88\xff\xff\xff\xff\xff\xff\xff\xff"),
		INVALID("reject wrong version", "\x70\x05\x02\x01\x02\xb0\x00"),
		INVALID("reject legacy root in version 1", "\x70\x05\x02\x01\x01\x31\x00"),
		INVALID("reject modern dictionary in legacy form", "\x31\x07\x30\x05\x0c\x01\x61\xb0\x00"),
		INVALID("reject unknown tag", "\x70\x0d\x02\x01\x01\xb0\x08\x30\x06\x0c\x01\x61\x04\x01\x78"),
		INVALID("reject empty key", "\x70\x0c\x02\x01\x01\xb0\x07\x30\x05\x0c\x00\x01\x01\xff"),
		INVALID("reject embedded NUL", "\x70\x0f\x02\x01\x01\xb0\x0a\x30\x08\x0c\x01\x61\x0c\x03\x61\x00\x62"),
		INVALID("reject duplicate keys", "\x70\x15\x02\x01\x01\xb0\x10\x30\x06\x0c\x01\x61\x01\x01\xff\x30\x06\x0c\x01\x61\x01\x01\x00"),
		INVALID("reject unsorted keys", "\x70\x15\x02\x01\x01\xb0\x10\x30\x06\x0c\x01\x62\x01\x01\xff\x30\x06\x0c\x01\x61\x01\x01\x00"),
		INVALID("reject an extra entry value", "\x70\x10\x02\x01\x01\xb0\x0b\x30\x09\x0c\x01\x61\x0c\x01\x78\x0c\x01\x79"),
		INVALID("reject a wide integer", "\x70\x15\x02\x01\x01\xb0\x10\x30\x0e\x0c\x01\x61\x02\x09\x01\x00\x00\x00\x00\x00\x00\x00\x00"),
#undef INVALID
	};

	CHECK("read legacy dictionary and preserve entry order",
	      ent_der_decode(legacy, sizeof(legacy), &root) == ENT_DER_OK && root.count == 3 &&
	      strcmp(root.members[0].key, "b") == 0 && strcmp(root.members[1].key, "a") == 0 &&
	      strcmp(root.members[2].key, "a") == 0 && strcmp(root.members[2].value.string, "y") == 0);
	ent_value_free(&root);
	CHECK("read nested legacy dictionary",
	      ent_der_decode(legacy_nested, sizeof(legacy_nested), &root) == ENT_DER_OK &&
	      root.count == 1 && root.members[0].value.kind == ENT_DICT);
	ent_value_free(&root);
	CHECK("accept long-form short length", ent_der_decode(long_form, sizeof(long_form), &root) == ENT_DER_OK);
	ent_value_free(&root);
	CHECK("read only the first dictionary", ent_der_decode(trailing, sizeof(trailing), &root) == ENT_DER_OK);
	ent_value_free(&root);
	CHECK("accept native scalar representations",
	      ent_der_decode(unusual_scalars, sizeof(unusual_scalars), &root) == ENT_DER_OK && root.count == 4 &&
	      root.members[0].value.boolean && root.members[1].value.integer == -1 &&
	      root.members[2].value.integer == 0 && (uint8_t)root.members[3].value.string[0] == 0xff);
	ent_value_free(&root);
	for (size_t i = 0; i < COUNT(invalid); ++i) {
		CHECK(invalid[i].name, ent_der_decode((const uint8_t*)invalid[i].bytes, invalid[i].length, &root) == ENT_DER_MALFORMED);
		ent_value_free(&root);
	}
}

static void test_decoder_depth(void) {
	struct ent_value levels[13] = { boolean(true) };
	for (size_t i = 1; i < COUNT(levels); ++i) {
		levels[i] = array(&levels[i - 1], 1);
	}

	for (size_t i = 11; i <= 12; ++i) {
		struct ent_member member = { "key", levels[i] };
		struct ent_value input = dict(&member, 1), output;
		uint8_t* der = NULL;
		size_t length;
		const char* error;
		CHECK("encode nested arrays for decoder", ent_der_encode(&input, &der, &length, &error) == 0);
		if (der) {
			CHECK("decoder nesting limit", ent_der_decode(der, length, &output) ==
			      (i == 11 ? ENT_DER_OK : ENT_DER_MALFORMED));
			ent_value_free(&output);
			free(der);
		}
	}
}

int main(void) {
	test_scalars();
	test_containers();
	test_ordering();
	test_apple_fixture();
	test_long_lengths();
	test_decoder();
	test_decoder_depth();
	test_errors();
	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
