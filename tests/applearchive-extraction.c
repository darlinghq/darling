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
#include <sys/xattr.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "line %d: %s (errno %d)\n", __LINE__, #condition, errno); \
		exit(1); \
	} \
} while (0)

static const uint8_t provenance[] = {
	0x01, 0x02, 0x00, 0x66, 0x97, 0xd0, 0x7a, 0xbb, 0x10, 0x2c, 0x73,
};

#ifdef AA_TEST_WRAP_FSETXATTR
/* Linux cannot store Darwin's com.apple namespace. Interpose that syscall
 * in host tests, and send user.* attributes through the real filesystem. */
static size_t file_provenance_calls;
static size_t directory_provenance_calls;
static int xattr_error;

int __real_fsetxattr(int fd, const char *name, const void *value, size_t size, int flags);
int __wrap_fsetxattr(int fd, const char *name, const void *value, size_t size, int flags)
{
	if (strcmp(name, "com.apple.provenance") == 0) {
		CHECK(size == sizeof(provenance) && memcmp(value, provenance, size) == 0);
		CHECK(flags == 0);
		struct stat st;
		CHECK(fstat(fd, &st) == 0);
		if (S_ISDIR(st.st_mode))
			++directory_provenance_calls;
		else {
			CHECK(S_ISREG(st.st_mode));
			++file_provenance_calls;
		}
		errno = EPERM;
		return -1;
	}
	if (xattr_error) {
		errno = xattr_error;
		return -1;
	}
	return __real_fsetxattr(fd, name, value, size, flags);
}
#endif

static ssize_t get_attr(int fd, const char *name, void *value, size_t size)
{
#ifdef __APPLE__
	return fgetxattr(fd, name, value, size, 0, 0);
#else
	return fgetxattr(fd, name, value, size);
#endif
}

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

static AAHeader with_xat(char type, const char *path, int size, size_t xat_size, bool xat_first)
{
	AAHeader base = make_header(type, path, strlen(path), size);
	uint8_t bytes[256];
	size_t length = AAHeaderGetEncodedSize(base);
	CHECK(length + 6 < sizeof(bytes) && xat_size <= UINT16_MAX);
	memcpy(bytes, AAHeaderGetEncodedData(base), length);
	AAHeaderDestroy(base);

	size_t offset = length;
	if (xat_first && size >= 0) {
		offset -= 6;
		memmove(bytes + offset + 6, bytes + offset, 6);
	}
	memcpy(bytes + offset, "XATA", 4);
	bytes[offset + 4] = (uint8_t)xat_size;
	bytes[offset + 5] = (uint8_t)(xat_size >> 8);
	length += 6;
	bytes[4] = (uint8_t)length;
	bytes[5] = (uint8_t)(length >> 8);
	AAHeader header = AAHeaderCreateWithEncodedData(length, bytes);
	CHECK(header);
	return header;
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

static const uint8_t test_xat[] = {
	0x16, 0, 0, 0, 'u', 's', 'e', 'r', '.', 'a', 'r', 'c', 'h', 'i', 'v', 'e', '.', 'a', 'a', 0,
	0xff, 0x00,
};

static void expect_xat(const char *path, bool present)
{
	int fd = open(path, O_RDONLY | O_NOFOLLOW);
	CHECK(fd >= 0);
	uint8_t value[2];
	ssize_t size = get_attr(fd, "user.archive.aa", value, sizeof(value));
	if (present)
		CHECK(size == 2 && value[0] == 0xff && value[1] == 0);
	else {
#ifdef __APPLE__
		CHECK(size < 0 && errno == ENOATTR);
#else
		CHECK(size < 0 && errno == ENODATA);
#endif
	}
	CHECK(close(fd) == 0);
}

static void test_xat_order_and_confinement(void)
{
	CHECK(mkdir("xats", 0700) == 0);
	AAArchiveStream out = open_sink("xats");
	AAHeader h = with_xat('D', "dir", -1, sizeof(test_xat), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, sizeof(test_xat)) == 0);
	expect_xat("xats/dir", true);

	for (int first = 0; first < 2; ++first) {
		const char *leaf = first ? "dir/before" : "dir/after";
		const char *full = first ? "xats/dir/before" : "xats/dir/after";
		h = with_xat('F', leaf, 3, sizeof(test_xat), first);
		CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
		AAHeaderDestroy(h);
		if (first)
			CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "abc", 3) < 0);
		else
			CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "abc", 3) == 0);
		absent(full);
		CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, 3) == 0);
		absent(full);
		CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat + 3, sizeof(test_xat) - 3) == 0);
		if (first) {
			absent(full);
			CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "abc", 3) == 0);
		}
		expect_xat(full, true);
		expect_file(full, "abc", 3);
	}

	/* Two records in one blob, including a zero-length attribute value. */
	static const uint8_t empty_value[] = "\x17\0\0\0" "user.archive.empty";
	uint8_t multiple[sizeof(test_xat) + sizeof(empty_value)];
	memcpy(multiple, test_xat, sizeof(test_xat));
	memcpy(multiple + sizeof(test_xat), empty_value, sizeof(empty_value));
	h = with_xat('F', "multiple", 0, sizeof(multiple), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, NULL, 0) == 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, multiple, sizeof(multiple)) == 0);
	expect_xat("xats/multiple", true);
	int fd = open("xats/multiple", O_RDONLY | O_NOFOLLOW);
	CHECK(fd >= 0);
	CHECK(get_attr(fd, "user.archive.empty", NULL, 0) == 0 && close(fd) == 0);

	h = with_xat('F', "empty-xat", 0, 0, true);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, NULL, 0) == 0);
	absent("xats/empty-xat");
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, NULL, 0) == 0);
	expect_file("xats/empty-xat", "", 0);
	expect_xat("xats/empty-xat", false);
	h = with_xat('D', ".", -1, sizeof(test_xat), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, sizeof(test_xat)) == 0);
	CHECK(AAArchiveStreamClose(out) == 0);
	expect_xat("xats", false);
	no_staging("xats");

	out = open_sink("xats");
	h = with_xat('D', "movable", -1, sizeof(test_xat), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(rename("xats/movable", "xats/original") == 0);
	CHECK(symlink("../outside", "xats/movable") == 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, sizeof(test_xat)) == 0);
	CHECK(AAArchiveStreamClose(out) < 0);
	expect_xat("outside", false);
	expect_xat("xats/original", true);
}

static void test_malformed_xat(void)
{
	static const uint8_t overrun[] = { 12, 0, 0, 0, 'x', 0 };
	static const uint8_t too_small[] = { 5, 0, 0, 0, 'x', 0 };
	static const uint8_t no_terminator[] = { 6, 0, 0, 0, 'x', 'y' };
	static const uint8_t empty_name[] = { 6, 0, 0, 0, 0, 'x' };
	static const uint8_t short_prefix[] = { 6, 0, 0 };
	uint8_t long_name[134];
	memset(long_name, 'x', sizeof(long_name));
	memset(long_name, 0, 4);
	long_name[0] = sizeof(long_name);
	long_name[sizeof(long_name) - 1] = 0;
	const struct { const uint8_t *bytes; size_t size; } cases[] = {
		{ overrun, sizeof(overrun) }, { too_small, sizeof(too_small) },
		{ no_terminator, sizeof(no_terminator) }, { empty_name, sizeof(empty_name) },
		{ short_prefix, sizeof(short_prefix) }, { long_name, sizeof(long_name) },
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		AAArchiveStream out = AAExtractArchiveOutputStreamOpen("xats", NULL, NULL,
		    AA_FLAG_IGNORE_EPERM, 1);
		CHECK(out);
		AAHeader h = with_xat('F', "malformed", 3, cases[i].size, false);
		CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
		AAHeaderDestroy(h);
		CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "abc", 3) == 0);
		CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, cases[i].bytes, cases[i].size) < 0
		    && errno == EBADMSG);
		CHECK(AAArchiveStreamClose(out) < 0 && errno == EBADMSG);
		absent("xats/malformed");
		no_staging("xats");
	}

	uint8_t two_records[sizeof(test_xat) + sizeof(overrun)];
	memcpy(two_records, test_xat, sizeof(test_xat));
	memcpy(two_records + sizeof(test_xat), overrun, sizeof(overrun));
	AAArchiveStream out = open_sink("xats");
	AAHeader h = with_xat('D', "bad-dir", -1, sizeof(two_records), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, two_records, sizeof(two_records)) < 0);
	CHECK(AAArchiveStreamClose(out) < 0);
	expect_xat("xats/bad-dir", false);

	out = open_sink("xats");
	h = with_xat('F', "truncated-xat", 1, sizeof(test_xat), false);
	CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
	AAHeaderDestroy(h);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "x", 1) == 0);
	CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, sizeof(test_xat) - 1) == 0);
	CHECK(AAArchiveStreamClose(out) < 0);
	absent("xats/truncated-xat");
	no_staging("xats");
}

#ifdef AA_TEST_WRAP_FSETXATTR
static void test_permission_policy(void)
{
	const int errors[] = { EPERM, EPERM, EACCES, ENOTSUP, EINVAL };
	for (size_t i = 0; i < sizeof(errors) / sizeof(errors[0]); ++i) {
		bool ignored = i == 1;
		AAArchiveStream out = AAExtractArchiveOutputStreamOpen("xats", NULL, NULL,
		    i ? AA_FLAG_IGNORE_EPERM : 0, 0);
		CHECK(out);
		AAHeader h = with_xat('F', "policy", 1, sizeof(test_xat), false);
		CHECK(AAArchiveStreamWriteHeader(out, h) == 0);
		AAHeaderDestroy(h);
		CHECK(AAArchiveStreamWriteBlob(out, AA_FIELD_DAT, "x", 1) == 0);
		xattr_error = errors[i];
		int result = AAArchiveStreamWriteBlob(out, AA_FIELD_XAT, test_xat, sizeof(test_xat));
		if (ignored) {
			CHECK(result == 0 && AAArchiveStreamClose(out) == 0);
			expect_file("xats/policy", "x", 1);
			expect_xat("xats/policy", false);
			CHECK(unlink("xats/policy") == 0);
		} else {
			CHECK(result < 0 && errno == errors[i]);
			CHECK(AAArchiveStreamClose(out) < 0 && errno == errors[i]);
			absent("xats/policy");
		}
		xattr_error = 0;
		no_staging("xats");
	}
}
#endif

static void expect_provenance(const char *path)
{
	int fd = open(path, O_RDONLY | O_NOFOLLOW);
	CHECK(fd >= 0);
	uint8_t bytes[sizeof(provenance)];
	ssize_t length = get_attr(fd, "com.apple.provenance", bytes, sizeof(bytes));
	if (length >= 0)
		CHECK(length == sizeof(provenance) && memcmp(bytes, provenance, sizeof(bytes)) == 0);
	else {
#ifdef __APPLE__
		CHECK(errno == ENOATTR || errno == EPERM);
#else
		CHECK(errno == ENOTSUP || errno == ENODATA);
#endif
	}
	CHECK(close(fd) == 0);
}

static void test_fixture(const char *path, bool original)
{
	const char *dest = original ? "fixture" : "projection";
	CHECK(mkdir(dest, 0700) == 0);
	AAByteStream file = AAFileStreamOpenWithPath(path, O_RDONLY, 0);
	CHECK(file);
	AAByteStream bytes = AADecompressionInputStreamOpen(file, 0, 0);
	CHECK(bytes);
	AAArchiveStream in = AADecodeArchiveInputStreamOpen(bytes, NULL, NULL, 0, 0);
	CHECK(in);
	AAArchiveStream out = AAExtractArchiveOutputStreamOpen(dest, NULL, NULL, AA_FLAG_IGNORE_EPERM, 1);
	CHECK(out);
	CHECK(AAArchiveStreamProcess(in, out, NULL, NULL, 0, 0) == 3);
	CHECK(AAArchiveStreamClose(out) == 0);
	CHECK(AAArchiveStreamClose(in) == 0);
	CHECK(AAByteStreamClose(bytes) == 0);
	CHECK(AAByteStreamClose(file) == 0);

	static const char greeting[] = "Hello, AppleArchive fixture.\nSecond line for compression.\n";
	char name[64];
	snprintf(name, sizeof(name), "%s/hello", dest);
	struct stat st;
	CHECK(stat(name, &st) == 0 && (st.st_mode & 0777) == 0755);
	if (original)
		expect_provenance(name);
	snprintf(name, sizeof(name), "%s/hello/greet.txt", dest);
	expect_file(name, greeting, sizeof(greeting) - 1);
	CHECK(stat(name, &st) == 0 && (st.st_mode & 0777) == 0644 && st.st_mtime == 1791405044);
	if (original)
		expect_provenance(name);
	snprintf(name, sizeof(name), "%s/hello/repeat.txt", dest);
	char repeat[2000];
	memset(repeat, 'A', sizeof(repeat));
	expect_file(name, repeat, sizeof(repeat));
	if (original)
		expect_provenance(name);
	no_staging(dest);
}

int main(int argc, char **argv)
{
	CHECK(argc >= 2 && argc <= 4);
	CHECK(chdir(argv[1]) == 0);
	CHECK(AAArchiveStreamClose(NULL) == 0);
	test_sink();
	test_confinement();
	test_process();
	test_xat_order_and_confinement();
	test_malformed_xat();
#ifdef AA_TEST_WRAP_FSETXATTR
	test_permission_policy();
#endif
	if (argc >= 3)
		test_fixture(argv[2], true);
	if (argc == 4)
		test_fixture(argv[3], false);
#ifdef AA_TEST_WRAP_FSETXATTR
	if (argc >= 3)
		CHECK(directory_provenance_calls == 1 && file_provenance_calls == 2);
#endif
	puts("PASS: Apple Archive C extraction and processing");
	return 0;
}
