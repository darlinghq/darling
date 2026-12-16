/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <AppleArchive/AppleArchive.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

/* AA01 header length includes the prefix and fields, and excludes the blobs. */
enum { sample_header_size = 68 };
static const uint8_t sample[] =
    "AA01\x44\0"
    "TYP1F"
    "PATP\x03\0" "foo"
    "OPAB\x02\0\0\0"
    "DAT" "A\x03\0"
    "DAT" "C\x02\0\0\0\0\0\0\0"
    "XAT" "A\0\0"
    "SIZ8\x05\0\0\0\0\0\0\0"
    "END*"
    "12abcde"
    "AA01\x06\0";

static AAByteStream open_pipe(const uint8_t *bytes, size_t count)
{
	int fds[2];
	CHECK(pipe(fds) == 0);
	CHECK(write(fds[1], bytes, count) == (ssize_t)count);
	CHECK(close(fds[1]) == 0);
	AAByteStream input = AAFileStreamOpenWithFD(fds[0], 1);
	CHECK(input);
	return input;
}

static uint32_t field(AAHeader h, AAFieldKey key, AAFieldType type)
{
	int index = AAHeaderGetKeyIndex(h, key);
	CHECK(index >= 0);
	CHECK(AAHeaderGetFieldKey(h, (uint32_t)index).ikey == key.ikey);
	CHECK(AAHeaderGetFieldType(h, (uint32_t)index) == (int)type);
	return (uint32_t)index;
}

static void expect_path_type(AAHeader h, const char *path, uint64_t type)
{
	uint32_t pat = field(h, AA_FIELD_PAT, AA_FIELD_TYPE_STRING);
	size_t length = 99;
	CHECK(AAHeaderGetFieldString(h, pat, 0, NULL, &length) == 0);
	CHECK(length == strlen(path));
	char text[64];
	CHECK(AAHeaderGetFieldString(h, pat, length, text, NULL) < 0);
	CHECK(AAHeaderGetFieldString(h, pat, sizeof(text), text, NULL) == 0);
	CHECK(strcmp(path, text) == 0);
	uint64_t actual;
	CHECK(AAHeaderGetFieldUInt(h, field(h, AA_FIELD_TYP, AA_FIELD_TYPE_UINT), &actual) == 0);
	CHECK(actual == type);
}

static int callback(void *arg, AAEntryMessage message, const char *path, void *data)
{
	(void)arg;
	(void)message;
	(void)path;
	(void)data;
	exit(1);
}

static void test_cursor(void)
{
	AAByteStream input = open_pipe(sample, sizeof(sample) - 1);
	CHECK(!AADecodeArchiveInputStreamOpen(input, NULL, NULL, 1, 0));
	CHECK(!AADecodeArchiveInputStreamOpen(input, NULL, callback, 0, 0));
	AAArchiveStream stream = AADecodeArchiveInputStreamOpen(input, NULL, NULL, 0, 0);
	CHECK(stream);

	AAHeader header = AAHeaderCreate();
	CHECK(header);
	AAHeader original = header;
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1 && header == original);
	expect_path_type(header, "foo", 'F');
	CHECK(AAHeaderGetFieldCount(header) == 8);
	CHECK(AAHeaderGetFieldType(header, 7) == AA_FIELD_TYPE_FLAG);
	CHECK(AAHeaderGetFieldType(header, 8) < 0);
	CHECK(AAHeaderGetFieldKey(header, 8).ikey == 0);
	CHECK(AAHeaderGetKeyIndex(header, AA_FIELD_C("NIL")) == -1);
	CHECK(AAHeaderGetPayloadSize(header) == 7);
	CHECK(AAHeaderGetEncodedSize(header) == sample_header_size);
	CHECK(memcmp(AAHeaderGetEncodedData(header), sample, sample_header_size) == 0);
	uint64_t value, offset;
	CHECK(AAHeaderGetFieldUInt(header, field(header, AA_FIELD_C("SIZ"), AA_FIELD_TYPE_UINT), &value) == 0);
	CHECK(value == 5);
	CHECK(AAHeaderGetFieldUInt(header, 1, &value) < 0);
	CHECK(AAHeaderGetFieldBlob(header, 2, &value, &offset) == 0 && value == 2 && offset == 0);
	CHECK(AAHeaderGetFieldBlob(header, 3, &value, &offset) == 0 && value == 3 && offset == 2);
	CHECK(AAHeaderGetFieldBlob(header, 4, &value, &offset) == 0 && value == 2 && offset == 5);
	CHECK(AAHeaderGetFieldBlob(header, 5, &value, &offset) == 0 && value == 0 && offset == 7);

	AAHeader copied = AAHeaderCreateWithEncodedData(sample_header_size, AAHeaderGetEncodedData(header));
	CHECK(copied);
	AAHeaderDestroy(header);
	header = NULL;
	char blob[5] = {0};
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_C("BAD"), blob, 1) < 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, blob, 4) < 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, blob, 1) == 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, blob + 1, 2) == 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_C("OPA"), blob, 1) < 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, blob + 3, 2) == 0);
	CHECK(memcmp(blob, "abcde", 5) == 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_XAT, NULL, 0) == 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_XAT, NULL, 0) < 0);

	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	CHECK(AAHeaderGetFieldCount(header) == 0);
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 0);
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 0);
	CHECK(AAArchiveStreamClose(stream) == 0);
	CHECK(AAByteStreamRead(input, blob, 1) == 0);
	CHECK(AAByteStreamClose(input) == 0);
	CHECK(AAHeaderGetEncodedSize(header) == 6);
	expect_path_type(copied, "foo", 'F');
	AAHeaderDestroy(copied);
	AAHeaderDestroy(header);
}

static void test_skip_and_cancel(void)
{
	AAByteStream input = open_pipe(sample, sizeof(sample) - 1);
	AAArchiveStream stream = AADecodeArchiveInputStreamOpen(input, NULL, NULL, 0, 1);
	CHECK(stream);
	AAHeader header = NULL;
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	CHECK(AAHeaderGetFieldCount(header) == 0);
	AAArchiveStreamCancel(stream);
	CHECK(AAArchiveStreamReadHeader(stream, &header) < 0);
	CHECK(AAArchiveStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(input) == 0);
	AAHeaderDestroy(header);
}

static void test_bad_header(const uint8_t *bytes, size_t size)
{
	AAByteStream input = open_pipe(bytes, size);
	AAArchiveStream stream = AADecodeArchiveInputStreamOpen(input, NULL, NULL, 0, 0);
	CHECK(stream);
	AAHeader header = AAHeaderCreateWithEncodedData(sample_header_size, sample);
	CHECK(header);
	CHECK(AAArchiveStreamReadHeader(stream, &header) < 0);
	CHECK(AAHeaderGetEncodedSize(header) == sample_header_size);
	CHECK(AAArchiveStreamReadHeader(stream, &header) < 0);
	CHECK(AAArchiveStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(input) == 0);
	AAHeaderDestroy(header);
}

static void test_bad_records(void)
{
	test_bad_header(sample, 5);
	test_bad_header(sample, 10);
	const uint8_t bad_magic[] = "AA00\x06\0";
	test_bad_header(bad_magic, sizeof(bad_magic) - 1);
	const uint8_t unknown[] = "AA01\x0a\0" "TYP?";
	test_bad_header(unknown, sizeof(unknown) - 1);
	const uint8_t short_string[] = "AA01\x0c\0" "PATP\x01\0";
	test_bad_header(short_string, sizeof(short_string) - 1);
	const uint8_t overflowing[] =
	    "AA01\x18\0" "DATC\xff\xff\xff\xff\xff\xff\xff\xff" "XATA\x01\0";
	test_bad_header(overflowing, sizeof(overflowing) - 1);

	AAByteStream input = open_pipe(sample, sample_header_size + 4);
	AAArchiveStream stream = AADecodeArchiveInputStreamOpen(input, NULL, NULL, 0, 0);
	CHECK(stream);
	AAHeader header = NULL;
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	char bytes[3];
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, bytes, sizeof(bytes)) < 0);
	CHECK(AAArchiveStreamReadHeader(stream, &header) < 0);
	CHECK(AAArchiveStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(input) == 0);
	AAHeaderDestroy(header);
}

static void test_metadata(void)
{
	static const uint8_t bytes[] = "AA01\x2a\0"
	    "MTMS\xff\xff\xff\xff\xff\xff\xff\xff"
	    "CTMT\x05\0\0\0\0\0\0\0\x01\0\0\0"
	    "CKSF\x12\x34\x56\x78";
	AAHeader header = AAHeaderCreateWithEncodedData(sizeof(bytes) - 1, bytes);
	CHECK(header);
	struct timespec time;
	CHECK(AAHeaderGetFieldTimespec(header, 0, &time) == 0 && time.tv_sec == -1 && time.tv_nsec == 0);
	CHECK(AAHeaderGetFieldTimespec(header, 1, &time) == 0 && time.tv_sec == 5 && time.tv_nsec == 1);
	AAHashFunction hash;
	CHECK(AAHeaderGetFieldHash(header, 2, 0, &hash, NULL) == 0 && hash == AA_HASH_FUNCTION_CRC32);
	uint8_t value[4];
	CHECK(AAHeaderGetFieldHash(header, 2, 3, NULL, value) < 0);
	CHECK(AAHeaderGetFieldHash(header, 2, sizeof(value), NULL, value) == 0);
	CHECK(memcmp(value, "\x12\x34\x56\x78", 4) == 0);
	AAHeaderDestroy(header);
}

static void test_fixture(const char *archive, bool compressed)
{
	AAByteStream source = AAFileStreamOpenWithPath(archive, O_RDONLY, 0);
	CHECK(source);
	AAByteStream input = compressed ? AADecompressionInputStreamOpen(source, 0, 0) : source;
	CHECK(input);
	AAArchiveStream stream = AADecodeArchiveInputStreamOpen(input, NULL, NULL, 0, 0);
	CHECK(stream);
	AAHeader header = NULL;
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	expect_path_type(header, "hello", 'D');
	CHECK(AAHeaderGetPayloadSize(header) == 36);
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	expect_path_type(header, "hello/greet.txt", 'F');
	uint64_t size, offset;
	CHECK(AAHeaderGetFieldBlob(header, field(header, AA_FIELD_DAT, AA_FIELD_TYPE_BLOB), &size, &offset) == 0);
	CHECK(size == 58 && offset == 0);
	char greeting[58];
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, greeting, 7) == 0);
	CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, greeting + 7, sizeof(greeting) - 7) == 0);
	static const char expected[] = "Hello, AppleArchive fixture.\nSecond line for compression.\n";
	CHECK(sizeof(expected) - 1 == sizeof(greeting));
	CHECK(memcmp(greeting, expected, sizeof(greeting)) == 0);

	CHECK(AAArchiveStreamReadHeader(stream, &header) == 1);
	expect_path_type(header, "hello/repeat.txt", 'F');
	char repeat[100];
	for (size_t block = 0; block < 20; ++block) {
		CHECK(AAArchiveStreamReadBlob(stream, AA_FIELD_DAT, repeat, sizeof(repeat)) == 0);
		for (size_t i = 0; i < sizeof(repeat); ++i)
			CHECK(repeat[i] == 'A');
	}
	CHECK(AAArchiveStreamReadHeader(stream, &header) == 0);
	CHECK(AAArchiveStreamClose(stream) == 0);
	if (compressed)
		CHECK(AAByteStreamClose(input) == 0);
	CHECK(AAByteStreamClose(source) == 0);
	expect_path_type(header, "hello/repeat.txt", 'F');
	AAHeaderDestroy(header);
}

int main(int argc, char **argv)
{
	CHECK(argc == 1 || argc == 3);
	test_cursor();
	test_skip_and_cancel();
	test_bad_records();
	test_metadata();
	if (argc == 3) {
		test_fixture(argv[1], false);
		test_fixture(argv[2], true);
	}
	puts("PASS: Apple Archive entry decoder");
	return 0;
}
