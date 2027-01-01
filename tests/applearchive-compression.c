/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

/* AACompressionOutputStreamOpen writes the pbze framing that AADecompressionInputStreamOpen reads, and
 * AACompressionOutputStreamOpenExisting resumes a stream, also in the middle of a partial last block. */
#include <AppleArchive/AppleArchive.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
		exit(1); \
	} \
} while (0)

#define BLOCK 4096

/* Callers built against the SDK pass these values (AADefs.h), so they are ABI. */
_Static_assert(AA_COMPRESSION_ALGORITHM_ZLIB == 0x505, "AA_COMPRESSION_ALGORITHM_ZLIB is zlib level 5");
_Static_assert(AA_COMPRESSION_ALGORITHM_NONE == 0 && AA_COMPRESSION_ALGORITHM_LZ4 == 0x100 && AA_COMPRESSION_ALGORITHM_LZMA == 0x306 &&
    AA_COMPRESSION_ALGORITHM_LZFSE == 0x801 && AA_COMPRESSION_ALGORITHM_LZBITMAP == 0x702,
    "AACompressionAlgorithm values match the SDK");

static uint8_t *make_data(size_t size, unsigned seed, int compressible)
{
	uint8_t *data = malloc(size);
	CHECK(data);
	for (size_t i = 0; i < size; ++i) {
		seed = seed * 1664525u + 1013904223u;
		data[i] = compressible ? (uint8_t)("abcdefgh"[(i / 7) & 7]) : (uint8_t)(seed >> 24);
	}
	return data;
}

static AAByteStream open_file(const char *path, int flags)
{
	AAByteStream stream = AAFileStreamOpenWithPath(path, flags, 0600);
	CHECK(stream);
	return stream;
}

static void write_all(AAByteStream stream, const uint8_t *data, size_t size)
{
	size_t done = 0;
	while (done < size) {
		size_t count = size - done < 1000 ? size - done : 1000; /* odd sizes, across block edges */
		ssize_t n = AAByteStreamWrite(stream, data + done, count);
		CHECK(n == (ssize_t)count);
		done += count;
	}
}

/* A compression stream is write-only (AAByteStream.h). Call it in a child: a crash then fails the check. */
static void expect_unreadable(AAByteStream stream)
{
	pid_t child = fork();
	CHECK(child >= 0);
	if (child == 0) {
		uint8_t byte;
		errno = 0;
		CHECK(AAByteStreamRead(stream, &byte, 1) == -1 && errno == EBADF);
		_exit(0);
	}
	int status;
	CHECK(waitpid(child, &status, 0) == child);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static void expect_decompressed(const char *path, const uint8_t *expected, size_t size)
{
	AAByteStream file = open_file(path, O_RDONLY);
	AAByteStream stream = AADecompressionInputStreamOpen(file, 0, 0);
	CHECK(stream);
	uint8_t *got = malloc(size + 1);
	size_t total = 0;
	ssize_t n;
	CHECK(got);
	while ((n = AAByteStreamRead(stream, got + total, size + 1 - total)) > 0)
		total += (size_t)n;
	CHECK(n == 0);
	CHECK(total == size && memcmp(got, expected, size) == 0);
	free(got);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(file) == 0);
}

static void append(const char *path, const uint8_t *data, size_t size)
{
	AAByteStream file = open_file(path, O_RDWR);
	AAByteStream stream = AACompressionOutputStreamOpenExisting(file, 0, 0);
	CHECK(stream);
	expect_unreadable(stream);
	write_all(stream, data, size);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(file) == 0);
}

int main(void)
{
	char path[] = "/tmp/applearchive-compression.XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	CHECK(close(fd) == 0);

	/* two compressible blocks, one block of random bytes (not smaller, so stored), a partial last block */
	size_t size = 3 * BLOCK + 1234;
	uint8_t *data = malloc(size + 20000);
	CHECK(data);
	uint8_t *a = make_data(2 * BLOCK, 1, 1), *b = make_data(BLOCK, 2, 0), *c = make_data(1234, 3, 1);
	memcpy(data, a, 2 * BLOCK);
	memcpy(data + 2 * BLOCK, b, BLOCK);
	memcpy(data + 3 * BLOCK, c, 1234);

	AAByteStream file = open_file(path, O_RDWR | O_TRUNC);
	AAByteStream stream = AACompressionOutputStreamOpen(file, AA_COMPRESSION_ALGORITHM_LZFSE, BLOCK, 0, 0);
	CHECK(stream);
	write_all(stream, data, size);
	CHECK(AAByteStreamClose(stream) == 0);
	CHECK(AAByteStreamClose(file) == 0);
	expect_decompressed(path, data, size);

	/* the framing: magic, block size, and the random block is stored as it is */
	uint8_t raw[12 + 16];
	fd = open(path, O_RDONLY);
	CHECK(fd >= 0 && read(fd, raw, 12) == 12);
	CHECK(memcmp(raw, "pbze", 4) == 0 && raw[4 + 6] == (BLOCK >> 8) && raw[4 + 7] == (BLOCK & 255));
	off_t offset = 12;
	int blocks = 0, stored_blocks = 0;
	for (;;) {
		ssize_t n = pread(fd, raw, 16, offset);
		if (n == 0)
			break;
		CHECK(n == 16);
		uint64_t decoded = 0, stored = 0;
		for (int i = 0; i < 8; ++i) {
			decoded = (decoded << 8) | raw[i];
			stored = (stored << 8) | raw[8 + i];
		}
		stored_blocks += decoded == stored;
		blocks++;
		offset += 16 + (off_t)stored;
	}
	CHECK(close(fd) == 0);
	CHECK(blocks == 4 && stored_blocks == 1);

	/* resuming in the middle of the partial block: the old end of the block must not be left behind */
	uint8_t *more = make_data(5000, 4, 1);
	append(path, more, 5000);
	memcpy(data + size, more, 5000);
	size += 5000;
	expect_decompressed(path, data, size);
	/* and again at a block boundary and with a small piece */
	uint8_t *tail = make_data(BLOCK * 2 - (size % BLOCK) + 10, 5, 0);
	size_t tail_size = BLOCK * 2 - (size % BLOCK) + 10;
	data = realloc(data, size + tail_size);
	CHECK(data);
	memcpy(data + size, tail, tail_size);
	append(path, tail, tail_size);
	size += tail_size;
	expect_decompressed(path, data, size);

	/* what is not supported or invalid */
	file = open_file(path, O_RDWR | O_TRUNC);
	CHECK(AACompressionOutputStreamOpen(file, AA_COMPRESSION_ALGORITHM_ZLIB, BLOCK, 0, 0) == NULL && errno == ENOTSUP);
	CHECK(AACompressionOutputStreamOpen(file, AA_COMPRESSION_ALGORITHM_LZFSE, BLOCK, 1, 0) == NULL && errno == ENOTSUP);
	CHECK(AACompressionOutputStreamOpen(file, AA_COMPRESSION_ALGORITHM_LZFSE, (size_t)1 << 30, 0, 0) == NULL && errno == EINVAL);
	CHECK(AACompressionOutputStreamOpen(NULL, AA_COMPRESSION_ALGORITHM_LZFSE, BLOCK, 0, 0) == NULL && errno == EINVAL);
	CHECK(AACompressionOutputStreamOpenExisting(file, 0, 0) == NULL); /* empty: no stream to resume */
	CHECK(AAByteStreamClose(file) == 0);

	unlink(path);
	free(data); free(a); free(b); free(c); free(more); free(tail);
	printf("PASS: applearchive-compression\n");
	return 0;
}
