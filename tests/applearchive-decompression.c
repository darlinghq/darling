/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <AppleArchive/AppleArchive.h>
#include <compression.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
		exit(1); \
	} \
} while (0)

static void put_be64(uint8_t *bytes, uint64_t value)
{
	for (int i = 7; i >= 0; --i) {
		bytes[i] = (uint8_t)value;
		value >>= 8;
	}
}

static void expect_read(AAByteStream stream, const uint8_t *bytes, size_t size)
{
	uint8_t buffer[33];
	while (size) {
		size_t count = size < sizeof(buffer) ? size : sizeof(buffer);
		ssize_t n = AAByteStreamRead(stream, buffer, count);
		CHECK(n > 0 && (size_t)n <= count);
		CHECK(memcmp(buffer, bytes, (size_t)n) == 0);
		bytes += n;
		size -= (size_t)n;
	}
}

static AAByteStream pipe_stream(const uint8_t *bytes, size_t size)
{
	int fds[2];
	CHECK(pipe(fds) == 0);
	CHECK(write(fds[1], bytes, size) == (ssize_t)size);
	CHECK(close(fds[1]) == 0);
	AAByteStream input = AAFileStreamOpenWithFD(fds[0], 1);
	CHECK(input);
	return input;
}

static void check_bad_block(const uint8_t *bytes, size_t size, size_t valid_prefix)
{
	uint8_t buffer[32];
	AAByteStream input = pipe_stream(bytes, size);
	AAByteStream stream = AADecompressionInputStreamOpen(input, 0, 0);
	CHECK(stream);
	while (valid_prefix) {
		ssize_t n = AAByteStreamRead(stream, buffer, sizeof(buffer));
		CHECK(n > 0 && (size_t)n <= valid_prefix);
		valid_prefix -= (size_t)n;
	}
	CHECK(AAByteStreamRead(stream, buffer, sizeof(buffer)) == -1);
	CHECK(AAByteStreamRead(stream, buffer, sizeof(buffer)) == -1);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(input) == 0);
}

static void check_blocks(void)
{
	uint8_t first[1024];
	memset(first, 'x', sizeof(first));
	const uint8_t last[] = "AA01";
	uint8_t bytes[12 + 16 + sizeof(first) + 16 + sizeof(last)] = "pbze";
	put_be64(bytes + 4, sizeof(first));
	put_be64(bytes + 12, sizeof(first));
	size_t packed = compression_encode_buffer(bytes + 28, sizeof(first),
	    first, sizeof(first), NULL, COMPRESSION_LZFSE);
	CHECK(packed > 0 && packed < sizeof(first));
	put_be64(bytes + 20, packed);
	size_t second = 28 + packed;
	put_be64(bytes + second, sizeof(last));
	put_be64(bytes + second + 8, sizeof(last));
	memcpy(bytes + second + 16, last, sizeof(last));
	size_t size = second + 16 + sizeof(last);

	AAByteStream input = pipe_stream(bytes, size);
	CHECK(!AADecompressionInputStreamOpen(input, 1, 0));
	CHECK(!AADecompressionInputStreamOpen(input, 0, 2));
	AAByteStream stream = AADecompressionInputStreamOpen(input, 0, 1);
	CHECK(stream);
	char byte;
	CHECK(AAByteStreamRead(stream, NULL, 0) == 0);
	CHECK(AAByteStreamSeek(stream, 0, SEEK_CUR) == -1);
	CHECK(AAByteStreamPRead(stream, &byte, 1, 0) == -1);
	CHECK(AAByteStreamWrite(stream, "x", 1) == -1);
	CHECK(AAByteStreamPWrite(stream, "x", 1, 0) == -1);
	expect_read(stream, first, sizeof(first));
	expect_read(stream, last, sizeof(last));
	CHECK(AAByteStreamRead(stream, &byte, 1) == 0);
	CHECK(AAByteStreamRead(stream, &byte, 1) == 0);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamRead(input, &byte, 1) == 0);
	CHECK(AAByteStreamClose(input) == 0);

	check_bad_block(bytes, 15, 0);                 /* Partial block header. */
	check_bad_block(bytes, size - 1, sizeof(first)); /* Partial stored payload. */
	bytes[size] = 0;
	check_bad_block(bytes, size + 1, sizeof(first) + sizeof(last));
	put_be64(bytes + second + 8, 0);
	check_bad_block(bytes, size, sizeof(first));
	put_be64(bytes + 12, sizeof(first) + 1);
	check_bad_block(bytes, size, 0);
	put_be64(bytes + 12, sizeof(first) - 1);
	check_bad_block(bytes, size, 0);               /* Codec output exceeds frame size. */
	put_be64(bytes + 12, sizeof(first));
	memset(bytes + 28, 0, packed);
	check_bad_block(bytes, size, 0);               /* Invalid LZFSE payload. */
	put_be64(bytes + 4, UINT64_MAX);
	input = pipe_stream(bytes, size);
	CHECK(!AADecompressionInputStreamOpen(input, 0, 0));
	CHECK(AAByteStreamClose(input) == 0);
}

static void check_fixture(const char *archive, const char *plain)
{
	AAByteStream input = AAFileStreamOpenWithPath(archive, O_RDONLY, 0);
	CHECK(input);
	AAByteStream stream = AADecompressionInputStreamOpen(input, 0, 0);
	CHECK(stream);
	FILE *expected = fopen(plain, "rb");
	CHECK(expected);
	uint8_t bytes[256];
	size_t n;
	while ((n = fread(bytes, 1, sizeof(bytes), expected)) != 0)
		expect_read(stream, bytes, n);
	CHECK(!ferror(expected) && fclose(expected) == 0);
	CHECK(AAByteStreamRead(stream, bytes, sizeof(bytes)) == 0);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(input) == 0);
}

int main(int argc, char **argv)
{
	CHECK(argc == 1 || argc == 3);
	check_blocks();
	if (argc == 3)
		check_fixture(argv[1], argv[2]);
	puts("PASS: Apple Archive decompression byte streams");
	return 0;
}
