/* SPDX-License-Identifier: GPL-3.0-only */

/*
 * Host test of src/tools/codesign/signature.c: reads and verifies the signatures of darlingserver's
 * fixtures, which Apple's `codesign` wrote (the CDHash values are those `codesign -dvvv` printed, kept in
 * codesign-dvvv.txt next to them), and the signatures adhoc-sign writes with every kind of blob. Damaged
 * copies must be refused.
 *
 * Usage: codesign-signature-check <fixtures directory>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../../buildtools/adhoc-sign.h"
#include "../signature.h"

static int checks, failures;

#define CHECK(name, cond) do { ++checks; if (!(cond)) { printf("FAIL: %s\n", name); ++failures; } } while (0)

static const char* fixtures;

static struct adhoc_buffer load(const char* name) {
	char path[1024];
	struct adhoc_buffer buffer = { 0 };
	struct stat st;

	snprintf(path, sizeof(path), "%s/%s", fixtures, name);
	if (adhoc_read_file(path, &buffer, &st) != 0) {
		exit(2);
	}
	return buffer;
}

static void hex(const uint8_t* bytes, size_t length, char* out) {
	for (size_t i = 0; i < length; ++i) {
		sprintf(out + 2 * i, "%02x", bytes[i]);
	}
}

/* reads and verifies one slice; *@p signature is filled in on success */
static int read_and_verify(const struct cs_slice* slice, struct cs_signature* signature, char* error) {
	int result = cs_read_signature(slice->data, slice->length, signature, error);

	return result != 0 ? result : cs_verify_signature(slice->data, slice->length, signature, error);
}

static void expect_cdhash(const char* name, const struct cs_slice* slice, const char* want_identifier, const char* want_cdhash) {
	struct cs_signature signature;
	char error[CS_ERROR_SIZE] = "", text[64], label[128];
	uint8_t cdhash[20];

	snprintf(label, sizeof(label), "%s: reads and verifies", name);
	CHECK(label, read_and_verify(slice, &signature, error) == 0);
	if (read_and_verify(slice, &signature, error) != 0) {
		printf("  %s: %s\n", name, error);
		return;
	}
	CHECK("a thin fixture is ad-hoc", !signature.has_cms);
	snprintf(label, sizeof(label), "%s: identifier %s", name, signature.identifier);
	CHECK(label, strcmp(signature.identifier, want_identifier) == 0);
	CHECK("cdhash computed", cs_cdhash(&signature, cdhash));
	hex(cdhash, 20, text);
	snprintf(label, sizeof(label), "%s: cdhash %s", name, text);
	CHECK(label, strcmp(text, want_cdhash) == 0);
}

static void put_be32(uint8_t* p, uint32_t v) {
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

static void test_apple_fixtures(void) {
	struct cs_slice slices[CS_MAX_SLICES];
	char error[CS_ERROR_SIZE];
	struct adhoc_buffer file;
	int count;

	file = load("adhoc");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("adhoc is thin", count == 1);
	expect_cdhash("adhoc", &slices[0], "org.darlinghq.test.adhoc", "c3e41403df5753a157520767cbf90e56d9ffa33f");
	free(file.data);

	file = load("linker-signed");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("linker-signed is thin", count == 1);
	expect_cdhash("linker-signed", &slices[0], "linker-signed", "1e010f88a0f10df1da428fb53fad98a1637453ba");
	free(file.data);

	/* a SHA-1 CodeDirectory, then a SHA-256 one as an alternate; the entitlements and their DER form */
	file = load("adhoc-runtime-ent");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("adhoc-runtime-ent is thin", count == 1);
	expect_cdhash("adhoc-runtime-ent", &slices[0], "org.darlinghq.test.runtime", "67316e6b715fa9eb830be17fe5e363126d0441db");
	struct cs_signature signature;
	if (read_and_verify(&slices[0], &signature, error) == 0) {
		CHECK("entitlements are found", signature.entitlements && signature.entitlements_length > 8);
		CHECK("DER entitlements are found", signature.der_entitlements && signature.der_entitlements_length > 8);
		CHECK("requirements are found", signature.requirements && signature.requirements_length == 12);
	}
	free(file.data);

	file = load("fat-adhoc");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("fat-adhoc has two slices", count == 2);
	if (count == 2) {
		expect_cdhash("fat-adhoc x86_64", &slices[0], "org.darlinghq.test.fat", "1744200c4dabb96a8f18824726f3468dbfb0c16c");
		expect_cdhash("fat-adhoc arm64", &slices[1], "org.darlinghq.test.fat", "878f5e5d73364fd8b9787492260174038a011f6a");
	}
	free(file.data);

	/* a slice that lies outside the universal file */
	file = load("fat-adhoc");
	put_be32(file.data + 8 + 8, 0x7fffffff);
	CHECK("a slice outside the file is refused", cs_slices(file.data, file.length, slices, error) == -1);
	free(file.data);

	file = load("cms-signed");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("cms-signed is thin", count == 1);
	CHECK("a CMS signature is noticed", cs_read_signature(slices[0].data, slices[0].length, &signature, error) == 0 && signature.has_cms);
	free(file.data);

	file = load("unsigned");
	count = cs_slices(file.data, file.length, slices, error);
	CHECK("unsigned has no signature", count == 1 && cs_read_signature(slices[0].data, slices[0].length, &signature, error) == 1);
	free(file.data);

	file = load("hello.c");
	CHECK("a source file has no slices", cs_slices(file.data, file.length, slices, error) == 0);
	free(file.data);
}

/* flips one bit of @p buffer at @p offset and checks that verification then fails with a message containing @p want */
static void expect_damage(const char* name, struct adhoc_buffer* buffer, size_t offset, const char* want) {
	struct cs_slice slice = { 0, buffer->data, buffer->length };
	struct cs_signature signature;
	char error[CS_ERROR_SIZE] = "", label[128];

	buffer->data[offset] ^= 0x01;
	snprintf(label, sizeof(label), "%s is refused", name);
	int result = read_and_verify(&slice, &signature, error);
	CHECK(label, result != 0 && strstr(error, want) != NULL);
	if (result == 0 || !strstr(error, want)) {
		printf("  %s: result %d, \"%s\"\n", name, result, error);
	}
	buffer->data[offset] ^= 0x01;
}

static void test_damage(void) {
	struct adhoc_buffer file = load("adhoc-runtime-ent");
	struct cs_signature signature;
	char error[CS_ERROR_SIZE];

	CHECK("the copy reads", cs_read_signature(file.data, file.length, &signature, error) == 0);
	if (cs_read_signature(file.data, file.length, &signature, error) == 0) {
		/* a code byte near the start of the code, after the Mach-O header */
		expect_damage("a modified code page", &file, 0x3000, "code page");
		expect_damage("modified entitlements", &file, (size_t)(signature.entitlements - file.data) + 20, "entitlements");
		expect_damage("modified DER entitlements", &file, (size_t)(signature.der_entitlements - file.data) + 20, "DER entitlements");
		expect_damage("modified requirements", &file, (size_t)(signature.requirements - file.data) + 9, "requirements");

		/* the CodeDirectory's code limit (offset 32) moved by one byte: the signature no longer follows the sealed code */
		expect_damage("a code limit that is off by one", &file, (size_t)(signature.cd - file.data) + 32 + 3, "sealed code ends");

		/* a code limit of 2 GiB with the number of hashes it needs (offset 28), more than the CodeDirectory holds */
		{
			size_t cd = (size_t)(signature.cd - file.data);
			uint8_t saved[8];
			struct cs_signature again;
			char message[CS_ERROR_SIZE];

			memcpy(saved, file.data + cd + 28, 8);
			put_be32(file.data + cd + 28, 0x20000);
			put_be32(file.data + cd + 32, 0x20000u << 14);
			CHECK("hashes beyond the CodeDirectory are refused", cs_read_signature(file.data, file.length, &again, message) == -1 &&
			      strstr(message, "not inside"));
			memcpy(file.data + cd + 28, saved, 8);
		}

		/* the DER blob is sealed in the CodeDirectory but its entry in the index is gone (slot 7 turned into slot 9) */
		{
			size_t count = ((size_t)file.data[signature.superblob_offset + 8] << 24) | ((size_t)file.data[signature.superblob_offset + 9] << 16) |
			               ((size_t)file.data[signature.superblob_offset + 10] << 8) | file.data[signature.superblob_offset + 11];
			struct cs_signature again;
			char message[CS_ERROR_SIZE] = "";
			bool seen = false;

			for (size_t i = 0; i < count; ++i) {
				uint8_t* entry = file.data + signature.superblob_offset + 12 + 8 * i;
				if (entry[3] == 7) {
					entry[3] = 9;
					seen = true;
					CHECK("a sealed blob that is missing is refused", cs_read_signature(file.data, file.length, &again, message) == 0 &&
					      cs_verify_signature(file.data, file.length, &again, message) == -1 && strstr(message, "missing"));
					entry[3] = 7;
				}
			}
			CHECK("the DER entry was found", seen);
		}

		/* a requirements blob that is too short to hold its count */
		{
			uint8_t* blob = file.data + (size_t)(signature.requirements - file.data);
			struct cs_signature again;
			char message[CS_ERROR_SIZE] = "";

			put_be32(blob + 4, 8);
			CHECK("short requirements are refused", cs_read_signature(file.data, file.length, &again, message) == -1 && strstr(message, "too short"));
			put_be32(blob + 4, 12);
		}

		/* bytes after the signature: it has to be the last thing in the image */
		{
			struct adhoc_buffer longer = { malloc(file.length + 4096), file.length + 4096 };
			struct cs_slice slice = { 0, longer.data, longer.length };
			struct cs_signature again;
			char message[CS_ERROR_SIZE] = "";

			memcpy(longer.data, file.data, file.length);
			memset(longer.data + file.length, 0, 4096);
			CHECK("bytes after the signature are refused", read_and_verify(&slice, &again, message) != 0 && strstr(message, "last thing"));
			free(longer.data);
		}

		/* the CodeDirectory claims fewer special slots than the sealed DER blob needs (7 -> 5), or more than it can hold */
		{
			size_t cd = (size_t)(signature.cd - file.data);
			struct cs_signature again;
			char message[CS_ERROR_SIZE] = "";

			put_be32(file.data + cd + 24, 5);
			CHECK("a DER blob without its special slot is refused", cs_read_signature(file.data, file.length, &again, message) == 0 &&
			      cs_verify_signature(file.data, file.length, &again, message) == -1 && strstr(message, "DER"));
			put_be32(file.data + cd + 24, 65);
			CHECK("65 special slots are refused", cs_read_signature(file.data, file.length, &again, message) == -1);
			put_be32(file.data + cd + 24, 7);
		}

		/* a truncated file: every length must be refused without reading outside the buffer */
		for (size_t length = 0; length < file.length; length += 97) {
			struct cs_slice slice = { 0, file.data, length };
			struct cs_signature cut;
			char message[CS_ERROR_SIZE];
			int result = cs_read_signature(slice.data, slice.length, &cut, message);
			if (result == 0) {
				result = cs_verify_signature(slice.data, slice.length, &cut, message);
			}
			CHECK("a truncated file is refused", result != 0);
		}
	}
	free(file.data);
}

static void test_adhoc_sign_output(void) {
	struct adhoc_buffer unsigned_file = load("unsigned"), signed_file = { 0 };
	static const uint8_t entitlements[] = "<?xml version=\"1.0\"?><plist version=\"1.0\"><dict/></plist>";
	static const uint8_t der[] = { 0x70, 0x05, 0x02, 0x01, 0x01, 0xb0, 0x00 };
	uint8_t info[32], resources[32];
	struct adhoc_slots slots = {
		.entitlements = entitlements, .entitlements_length = sizeof(entitlements) - 1,
		.der_entitlements = der, .der_entitlements_length = sizeof(der),
		.info_plist_hash = info, .resources_hash = resources,
	};
	struct cs_signature signature;
	char error[CS_ERROR_SIZE] = "";

	memset(info, 0x11, sizeof(info));
	memset(resources, 0x22, sizeof(resources));
	CHECK("adhoc-sign signs with every slot", adhoc_sign_buffer("unsigned", unsigned_file.data, unsigned_file.length, "org.example.id", &slots, &signed_file) == 0);
	if (signed_file.data) {
		CHECK("the output reads", cs_read_signature(signed_file.data, signed_file.length, &signature, error) == 0);
		CHECK("the output verifies", cs_verify_signature(signed_file.data, signed_file.length, &signature, error) == 0);
		CHECK("identifier", strcmp(signature.identifier, "org.example.id") == 0);
		CHECK("seven special slots", signature.special_slots == 7);
		CHECK("the Info.plist hash is returned", cs_info_hash(&signature) && memcmp(cs_info_hash(&signature), info, 32) == 0);
		CHECK("the resources hash is returned", cs_resources_hash(&signature) && memcmp(cs_resources_hash(&signature), resources, 32) == 0);
		CHECK("the DER blob holds the DER", signature.der_entitlements && signature.der_entitlements_length == 8 + sizeof(der) &&
		      memcmp(signature.der_entitlements + 8, der, sizeof(der)) == 0);
		CHECK("the entitlements blob holds the plist", signature.entitlements && signature.entitlements_length == 8 + sizeof(entitlements) - 1 &&
		      memcmp(signature.entitlements + 8, entitlements, sizeof(entitlements) - 1) == 0);
		free(signed_file.data);
	}

	/* no slots: the layout is the one of `codesign -s -` (two special slots, no entitlements) */
	memset(&signed_file, 0, sizeof(signed_file));
	CHECK("adhoc-sign signs with no slot", adhoc_sign_buffer("unsigned", unsigned_file.data, unsigned_file.length, "org.example.id", NULL, &signed_file) == 0);
	if (signed_file.data) {
		CHECK("a plain signature reads", cs_read_signature(signed_file.data, signed_file.length, &signature, error) == 0);
		CHECK("a plain signature verifies", cs_verify_signature(signed_file.data, signed_file.length, &signature, error) == 0);
		CHECK("two special slots", signature.special_slots == 2 && !signature.entitlements && !signature.der_entitlements);
		CHECK("no Info.plist or resources hash", !cs_info_hash(&signature) && !cs_resources_hash(&signature));
		free(signed_file.data);
	}
	free(unsigned_file.data);
}

int main(int argc, char** argv) {
	if (argc != 2) {
		fprintf(stderr, "usage: %s <fixtures directory>\n", argv[0]);
		return 2;
	}
	fixtures = argv[1];
	adhoc_progname = "codesign-signature-check";

	test_apple_fixtures();
	test_damage();
	test_adhoc_sign_output();
	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
