/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <AppleArchive/AppleArchive.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
		exit(1); \
	} \
} while (0)

static AAHeader make_header(char type, const char *path, size_t length, int blob_size)
{
	uint8_t bytes[256] = { 'A', 'A', '0', '1', 0, 0, 'T', 'Y', 'P', '1', (uint8_t)type,
	    'P', 'A', 'T', 'P', (uint8_t)length, 0 };
	size_t size = 17 + length;
	CHECK(size + 6 < sizeof(bytes));
	memcpy(bytes + 17, path, length);
	if (blob_size >= 0) {
		memcpy(bytes + size, "DATA", 4);
		bytes[size + 4] = (uint8_t)blob_size;
		bytes[size + 5] = 0;
		size += 6;
	}
	bytes[4] = (uint8_t)size;
	AAHeader header = AAHeaderCreateWithEncodedData(size, bytes);
	CHECK(header);
	return header;
}

static AAHeader regular(const char *path, int size)
{
	return make_header('F', path, strlen(path), size);
}

static AAArchiveStream open_sink(const char *path)
{
	AAArchiveStream s = AAExtractArchiveOutputStreamOpen(path, NULL, NULL, 0, 0);
	CHECK(s);
	return s;
}

static void absent(const char *path)
{
	struct stat st;
	CHECK(lstat(path, &st) < 0 && errno == ENOENT);
}

static void no_staging(const char *path)
{
	DIR *dir = opendir(path);
	CHECK(dir);
	struct dirent *entry;
	while ((entry = readdir(dir)))
		CHECK(strncmp(entry->d_name, ".darling-aa-", 12) != 0);
	CHECK(closedir(dir) == 0);
}

static void expect_file(const char *path, const void *expected, size_t size)
{
	char data[2048];
	CHECK(size < sizeof(data));
	FILE *f = fopen(path, "rb");
	CHECK(f);
	CHECK(fread(data, 1, sizeof(data), f) == size);
	CHECK(!ferror(f));
	CHECK(memcmp(data, expected, size) == 0);
	CHECK(fclose(f) == 0);
}

static void test_sink(void)
{
	CHECK(mkdir("sink", 0700) == 0);
	AAArchiveStream out = open_sink("sink");
	AAHeader header = regular("file", 3);
	CHECK(AAArchiveStreamWriteHeader(out, header) == 0);
	AAHeaderDestroy(header);
	absent("sink/file");
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, "x", 1) < 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "toolong", 7) < 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "a", 1) == 0);
	header = regular("empty", 0);
	CHECK(AAArchiveStreamWriteHeader(out, header) < 0);
	absent("sink/file");
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "bc", 2) == 0);
	CHECK(AAArchiveStreamWriteHeader(out, header) == 0);
	AAHeaderDestroy(header);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, NULL, 0) == 0);
	CHECK(AAArchiveStreamClose(out) == 0);
	expect_file("sink/file", "abc", 3);
	expect_file("sink/empty", "", 0);
	no_staging("sink");

	out = open_sink("sink");
	header = regular("incomplete", 3);
	CHECK(AAArchiveStreamWriteHeader(out, header) == 0);
	AAHeaderDestroy(header);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "a", 1) == 0);
	CHECK(AAArchiveStreamClose(out) < 0);
	absent("sink/incomplete");
	no_staging("sink");

	out = open_sink("sink");
	header = regular("cancelled", 3);
	CHECK(AAArchiveStreamWriteHeader(out, header) == 0);
	AAHeaderDestroy(header);
	AAArchiveStreamCancel(out);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "abc", 3) < 0);
	CHECK(AAArchiveStreamClose(out) < 0);
	absent("sink/cancelled");
	no_staging("sink");
}

static void reject_header(AAHeader header)
{
	AAArchiveStream out = open_sink("sink");
	CHECK(AAArchiveStreamWriteHeader(out, header) < 0);
	AAArchiveStreamClose(out);
	AAHeaderDestroy(header);
}

static void test_confinement(void)
{
	CHECK(mkdir("outside", 0700) == 0);
	FILE *f = fopen("outside/original", "wb");
	CHECK(f && fputs("safe", f) >= 0 && fclose(f) == 0);
	CHECK(symlink("../outside", "sink/jump") == 0);
	CHECK(symlink("../outside/original", "sink/symlink") == 0);
	CHECK(link("outside/original", "sink/hardlink") == 0);
	const char *paths[] = { "../outside/new", "/outside/new", "jump/new", "jump/../new",
	    "file//new", "file/..", "symlink", "hardlink", "file" };
	for (size_t i = 0; i < sizeof(paths) / sizeof(paths[0]); ++i)
		reject_header(regular(paths[i], 1));
	reject_header(make_header('F', "shadow\0tail", 11, 1));
	reject_header(make_header('L', "new", 3, -1));
	absent("outside/new");
	absent("sink/shadow");
	expect_file("outside/original", "safe", 4);
	expect_file("sink/file", "abc", 3);
	no_staging("sink");

	/* A replacement of the caller's root pathname cannot redirect an open sink. */
	CHECK(mkdir("pin", 0700) == 0);
	AAArchiveStream out = open_sink("pin");
	CHECK(rename("pin", "pinned") == 0);
	CHECK(symlink("outside", "pin") == 0);
	AAHeader h = regular("new", 1);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "x", 1) == 0);
	CHECK(AAArchiveStreamClose(out) == 0);
	expect_file("pinned/new", "x", 1);
	absent("outside/new");
	CHECK(!AAExtractArchiveOutputStreamOpen("pin", NULL, NULL, 0, 0));

	/* File creation between WriteHeader and WriteBlob must not be overwritten. */
	out = open_sink("sink");
	h = regular("race", 1);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(link("outside/original", "sink/race") == 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "x", 1) < 0 && errno == EEXIST);
	CHECK(AAArchiveStreamClose(out) < 0);
	expect_file("outside/original", "safe", 4);
	no_staging("sink");

	/* Deferred directory attributes must not be applied to a replacement. */
	out = open_sink("sink");
	h = make_header('D', "dir", 3, -1);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(rename("sink/dir", "sink/saved-dir") == 0);
	CHECK(mkdir("sink/dir", 0755) == 0 && chmod("sink/dir", 0755) == 0);
	CHECK(AAArchiveStreamClose(out) < 0 && errno == ESTALE);
	struct stat st;
	CHECK(stat("sink/dir", &st) == 0 && (st.st_mode & 0777) == 0755);
}

struct selection {
	int calls;
	bool abort;
};

static int select_entry(void *arg, AAEntryMessage message, const char *path, void *data)
{
	struct selection *s = arg;
	CHECK(message == AA_ENTRY_MESSAGE_PROCESS_EXCLUDE);
	CHECK(AAHeaderGetKeyIndex(data, AA_FIELD_TYP) >= 0);
	++s->calls;
	if (s->abort)
		return -1;
	return strcmp(path, "skip") == 0;
}

static AAByteStream open_test_archive(bool truncated)
{
	static const uint8_t bytes[] =
	    "AA01\x1b\0" "TYP1F" "PATP\x04\0" "skip" "DATA\x01\0" "s"
	    "AA01\x1b\0" "TYP1F" "PATP\x04\0" "keep" "DATA\x02\0" "ok";
	int fds[2];
	CHECK(pipe(fds) == 0);
	size_t size = sizeof(bytes) - (truncated ? 2 : 1);
	CHECK(write(fds[1], bytes, size) == (ssize_t)size);
	CHECK(close(fds[1]) == 0);
	AAByteStream input = AAFileStreamOpenWithFD(fds[0], 1);
	CHECK(input);
	return input;
}

static void test_process(void)
{
	for (int scenario = 0; scenario < 3; ++scenario) {
		char dir[] = "process-0";
		dir[8] = (char)('0' + scenario);
		CHECK(mkdir(dir, 0700) == 0);
		AAByteStream bytes = open_test_archive(scenario == 1);
		AAArchiveStream in = AADecodeArchiveInputStreamOpen(bytes, NULL, NULL, 0, 0);
		CHECK(in);
		AAArchiveStream out = open_sink(dir);
		struct selection selection = { .abort = scenario == 2 };
		ssize_t copied = AAArchiveStreamProcess(in, out, &selection, select_entry, 0, 0);
		if (scenario == 0) {
			CHECK(copied == 1 && selection.calls == 2);
			CHECK(AAArchiveStreamProcess(in, out, NULL, NULL, 0, 0) == 0);
			CHECK(AAArchiveStreamClose(out) == 0);
			expect_file("process-0/keep", "ok", 2);
		} else {
			CHECK(copied < 0);
			CHECK(selection.calls == (scenario == 2 ? 1 : 2));
			CHECK(AAArchiveStreamClose(out) < 0);
		}
		CHECK(AAArchiveStreamClose(in) == 0);
		CHECK(AAByteStreamClose(bytes) == 0);
		char path[32];
		snprintf(path, sizeof(path), "%s/skip", dir);
		absent(path);
		no_staging(dir);
	}
	absent("process-1/keep");
	absent("process-2/keep");
}

static void test_fixture(const char *path, bool pbze, bool has_unsupported_xattrs)
{
	const char *dest = has_unsupported_xattrs ? "unsupported" : "fixture";
	CHECK(mkdir(dest, 0700) == 0);
	AAByteStream file = AAFileStreamOpenWithPath(path, O_RDONLY, 0);
	CHECK(file);
	AAByteStream bytes = pbze ? AADecompressionInputStreamOpen(file, 0, 0) : file;
	CHECK(bytes);
	AAArchiveStream in = AADecodeArchiveInputStreamOpen(bytes, NULL, NULL, 0, 0);
	CHECK(in);
	AAArchiveStream out = AAExtractArchiveOutputStreamOpen(dest, NULL, NULL, AA_FLAG_IGNORE_EPERM, 1);
	CHECK(out);
	ssize_t result = AAArchiveStreamProcess(in, out, NULL, NULL, 0, 0);
	if (has_unsupported_xattrs) {
		CHECK(result < 0 && errno == ENOTSUP);
		CHECK(AAArchiveStreamClose(out) < 0);
		absent("unsupported/hello");
	} else {
		CHECK(result == 3 && AAArchiveStreamClose(out) == 0);
		static const char greeting[] = "Hello, AppleArchive fixture.\nSecond line for compression.\n";
		expect_file("fixture/hello/greet.txt", greeting, sizeof(greeting) - 1);
		char repeat[2000];
		memset(repeat, 'A', sizeof(repeat));
		expect_file("fixture/hello/repeat.txt", repeat, sizeof(repeat));
		struct stat st;
		CHECK(stat("fixture/hello", &st) == 0 && (st.st_mode & 0777) == 0755);
		CHECK(stat("fixture/hello/greet.txt", &st) == 0 && (st.st_mode & 0777) == 0644);
		CHECK(st.st_mtime == 1791405044);
	}
	CHECK(AAArchiveStreamClose(in) == 0);
	if (pbze)
		CHECK(AAByteStreamClose(bytes) == 0);
	CHECK(AAByteStreamClose(file) == 0);
	no_staging(dest);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2 || argc == 4);
	CHECK(chdir(argv[1]) == 0);
	CHECK(AAArchiveStreamClose(NULL) == 0);
	test_sink();
	test_confinement();
	test_process();
	if (argc == 4) {
		test_fixture(argv[2], true, true);
		test_fixture(argv[3], true, false);
	}
	puts("PASS: Apple Archive C extraction and processing");
	return 0;
}
