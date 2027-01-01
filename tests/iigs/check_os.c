// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The operating system calls that work with the names, the types and the dates of files

#include "file_types.h"
#include "os_test.h"

#include <errno.h>

#define FINDER_INFO "com.apple.FinderInfo"
#define RESOURCE_FORK "com.apple.ResourceFork"
#define DAY 86400

/* The linker sends the calls for attributes here: with this set, the file system does not have them. */
static bool no_attributes;
ssize_t __real_os_host_attribute(int fd, const char *name, void *value, size_t size);
int __real_os_host_set_attribute(int fd, const char *name, const void *value, size_t size);
ssize_t __wrap_os_host_attribute(int fd, const char *name, void *value, size_t size);
int __wrap_os_host_set_attribute(int fd, const char *name, const void *value, size_t size);

ssize_t __wrap_os_host_attribute(int fd, const char *name, void *value, size_t size)
{
	errno = ENOTSUP;
	return no_attributes ? -1 : __real_os_host_attribute(fd, name, value, size);
}

int __wrap_os_host_set_attribute(int fd, const char *name, const void *value, size_t size)
{
	errno = ENOTSUP;
	return no_attributes ? -1 : __real_os_host_set_attribute(fd, name, value, size);
}


struct info {
	uint16_t error, access, type, storage;
	uint32_t aux, eof, resource_eof;
};

static struct info get_info(struct context *ctx, const char *path)
{
	uint32_t pb = block(ctx, 12);
	input(ctx, INPUT, path);
	put(ctx, pb, 4, INPUT);
	uint16_t error = run(ctx, ctx->standard ? 0x2006 : 0x0006);
	return (struct info){
		.error = error, .access = (uint16_t)get(ctx, pb + 4, 2), .type = (uint16_t)get(ctx, pb + 6, 2),
		.aux = get(ctx, pb + 8, 4), .storage = (uint16_t)get(ctx, pb + 12, 2),
		.eof = ctx->standard ? get(ctx, pb + 34, 4) : 0, .resource_eof = ctx->standard ? get(ctx, pb + 42, 4) : 0,
	};
}

static uint16_t set_info(struct context *ctx, const char *path, unsigned access, unsigned type, uint32_t aux)
{
	uint32_t pb = block(ctx, 4);
	input(ctx, INPUT, path);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, access);
	put(ctx, pb + 6, 2, type);
	put(ctx, pb + 8, 4, aux);
	return run(ctx, 0x2005);
}

static uint16_t create(struct context *ctx, const char *path, unsigned type, uint32_t aux, unsigned storage)
{
	uint32_t pb = block(ctx, 5);
	input(ctx, INPUT, path);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xc3);
	put(ctx, pb + 6, 2, type);
	put(ctx, pb + 8, 4, aux);
	put(ctx, pb + 12, 2, storage);
	return run(ctx, 0x2001);
}

static uint16_t one_path(struct context *ctx, unsigned selector, const char *path)
{
	uint32_t pb = block(ctx, 1);
	input(ctx, INPUT, path);
	put(ctx, pb, 4, INPUT);
	return run(ctx, selector);
}

static uint16_t change_path(struct context *ctx, const char *from, const char *to)
{
	uint32_t pb = block(ctx, 2);
	input(ctx, INPUT, from);
	input(ctx, SECOND, to);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 4, SECOND);
	return run(ctx, 0x2004);
}

static ssize_t attribute(struct context *ctx, const char *file, const char *name, void *value, size_t size)
{
	int fd = openat(ctx->dir, file, O_RDONLY | O_CLOEXEC);
	CHECK(fd >= 0);
	ssize_t length = __real_os_host_attribute(fd, name, value, size);
	close(fd);
	return length;
}

static void set_attribute(struct context *ctx, const char *file, const char *name, const void *value, size_t size)
{
	int fd = openat(ctx->dir, file, O_RDONLY | O_CLOEXEC);
	CHECK(fd >= 0 && __real_os_host_set_attribute(fd, name, value, size) == 0 && close(fd) == 0);
}

static void set_finder(struct context *ctx, const char *file, const uint8_t type[8])
{
	uint8_t info[32] = {0};
	memcpy(info, type, 8);
	memcpy(info + 8, "the rest of the record..", 24);
	set_attribute(ctx, file, FINDER_INFO, info, sizeof(info));
}

static bool finder_is(struct context *ctx, const char *file, const char *type, const char *rest)
{
	uint8_t info[32];
	return attribute(ctx, file, FINDER_INFO, info, sizeof(info)) == 32 && !memcmp(info, type, 8) && !memcmp(info + 8, rest, 24);
}

static const char zeroes[24];

struct entry {
	uint32_t id, size;
	const void *bytes;
};

/* An AppleDouble file */
static void write_double(struct context *ctx, const char *name, const struct entry *entries, unsigned count)
{
	uint8_t header[26 + 12 * 8] = {0, 5, 0x16, 7, 0, 2};
	uint32_t offset = 26 + 12 * count;
	CHECK(count <= 8);
	header[25] = (uint8_t)count;
	memcpy(header + 8, "Mac OS X        ", 16);
	int fd = openat(ctx->dir, name, O_WRONLY | O_CLOEXEC | O_TRUNC | O_CREAT, 0644);
	CHECK(fd >= 0);
	for (unsigned i = 0; i < count; ++i) {
		const uint32_t values[] = {entries[i].id, offset, entries[i].size};
		for (unsigned j = 0; j < 12; ++j)
			header[26 + 12 * i + j] = (uint8_t)(values[j / 4] >> (24 - 8 * (j % 4)));
		CHECK(pwrite(fd, entries[i].bytes, entries[i].size, offset) == (ssize_t)entries[i].size);
		offset += entries[i].size;
	}
	CHECK(pwrite(fd, header, 26 + 12 * count, 0) == (ssize_t)(26 + 12 * count) && close(fd) == 0);
}

/* The size of an entry of an AppleDouble file, and up to size bytes of it; -1 if there is none. */
static long double_entry(struct context *ctx, const char *name, uint32_t id, void *bytes, size_t size)
{
	uint8_t data[4096];
	int fd = openat(ctx->dir, name, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	CHECK(read(fd, data, sizeof(data)) >= 26);
	long found = -1;
	for (unsigned i = 0; i < data[25]; ++i) {
		const uint8_t *entry = data + 26 + 12 * i;
		if (entry[3] == id) {
			found = entry[8] << 24 | entry[9] << 16 | entry[10] << 8 | entry[11];
			uint32_t offset = (uint32_t)(entry[4] << 24 | entry[5] << 16 | entry[6] << 8 | entry[7]);
			if (size)
				CHECK(pread(fd, bytes, size, offset) == (ssize_t)size);
		}
	}
	close(fd);
	return found;
}

/* Each file of the table, as the guest sees it */
static void types(struct context *ctx, const char *path)
{
	struct file_type_row row = {0};
	FILE *table = fopen(path, "r");
	CHECK(table);
	while (file_types_next(table, &row)) {
		char guest[80] = ":Work:", companion[80] = "._";
		size_t length = iigs_file_type_suffix(row.name, NULL);
		strncat(guest, row.name, length ? length : sizeof(row.name));
		strcat(companion, row.name);
		for (unsigned pass = 0; pass < 2; ++pass) {
			/* The Finder information in the attribute, and then in the AppleDouble file */
			host_file(ctx, row.name, "");
			struct entry entries[2];
			unsigned count = 0;
			uint8_t info[32] = {0};
			memcpy(info, row.finder, 8);
			if (row.has_finder && pass == 1)
				entries[count++] = (struct entry){9, sizeof(info), info};
			else if (row.has_finder)
				set_finder(ctx, row.name, row.finder);
			if (row.has_prodos)
				entries[count++] = (struct entry){11, 8, row.prodos};
			if (count)
				write_double(ctx, companion, entries, count);
			struct info found = get_info(ctx, guest);
			if (found.error || found.type != row.type || found.aux != row.aux) {
				fprintf(stderr, "line %u: error $%02X, type $%02X, auxiliary type $%04X\n", row.line, found.error, found.type, found.aux);
				exit(1);
			}
			CHECK(found.access == (row.has_prodos ? 0xc3 : 0xe3) && found.storage == 1);
			/* The same type again changes nothing, whoever has made the file. */
			CHECK(set_info(ctx, guest, found.access, found.type, found.aux) == 0);
			if (row.has_finder && pass == 0 && strcmp(row.source, "none") != 0)
				CHECK(finder_is(ctx, row.name, (const char *)row.finder, "the rest of the record.."));
			CHECK(unlinkat(ctx->dir, row.name, 0) == 0);
			(void)unlinkat(ctx->dir, companion, 0);
		}
	}
	fclose(table);
}

/* What the guest sets is where macOS and the File Manager look for it. */
static void written(struct context *ctx)
{
	static const struct { uint16_t type; uint32_t aux; const char *finder; } files[] = {
		{0x04, 0, "TEXTpdos"}, {0x04, 0x50, "p\x04\0\x50pdos"}, {0x00, 0, "BINApdos"}, {0xb3, 0, "PS16pdos"},
		{0xb3, 0xdb03, "p\xb3\xdb\x03pdos"}, {0xff, 0, "PSYSpdos"}, {0xff, 0x2000, "p\xff\x20\0pdos"}, {0xb0, 3, "p\xb0\0\3pdos"},
	};
	mode_t mask = umask(022);
	for (unsigned i = 0; i < sizeof(files) / sizeof(*files); ++i) {
		CHECK(create(ctx, ":Work:New", files[i].type, files[i].aux, 1) == 0);
		CHECK(finder_is(ctx, "New", files[i].finder, zeroes) && !exists(ctx, "._New"));
		struct info info = get_info(ctx, ":Work:New");
		CHECK(!info.error && info.type == files[i].type && info.aux == files[i].aux && info.access == 0xe3);
		/* A program can be started from the host. */
		struct stat st;
		CHECK(fstatat(ctx->dir, "New", &st, 0) == 0 && (st.st_mode & 0777) == (files[i].type == 0xb3 ? 0755 : 0644));
		CHECK(create(ctx, ":Work:New", 0, 0, 1) == 0x47 && one_path(ctx, 0x2002, ":Work:New") == 0 && !exists(ctx, "New"));
	}

	/* A file becomes a program; the rest of its Finder information stays. */
	host_file(ctx, "Tool", "");
	CHECK(fchmodat(ctx->dir, "Tool", 0640, 0) == 0);
	set_finder(ctx, "Tool", (const uint8_t *)"APPLabcd");
	CHECK(set_info(ctx, ":Work:Tool", 0xc3, 0xb3, 0xdb03) == 0);
	CHECK(finder_is(ctx, "Tool", "p\xb3\xdb\3pdos", "the rest of the record..") && !exists(ctx, "._Tool"));
	struct stat st;
	CHECK(fstatat(ctx->dir, "Tool", &st, 0) == 0 && (st.st_mode & 0777) == 0750);
	/* What another user has taken away stays away. */
	CHECK(fchmodat(ctx->dir, "Tool", 0640, 0) == 0 && set_info(ctx, ":Work:Tool", 0xc3, 0xb3, 0) == 0);
	CHECK(fstatat(ctx->dir, "Tool", &st, 0) == 0 && (st.st_mode & 0777) == 0640);

	/* What the Finder information cannot say goes to the ProDOS entry. */
	uint8_t prodos[8];
	CHECK(set_info(ctx, ":Work:Tool", 0x21, 0x1b3, 0x12345) == 0);
	CHECK(double_entry(ctx, "._Tool", 11, prodos, 8) == 8 && !memcmp(prodos, "\0\x21\x01\xb3\0\x01\x23\x45", 8));
	struct info info = get_info(ctx, ":Work:Tool");
	CHECK(info.access == 0x21 && info.type == 0x1b3 && info.aux == 0x12345);
	/* The access word is what the guest goes by. */
	CHECK(one_path(ctx, 0x2002, ":Work:Tool") == 0x4e && change_path(ctx, ":Work:Tool", ":Work:Other") == 0x4e);
	CHECK(set_info(ctx, ":Work:Tool", 0xc3, 0x06, 0) == 0);
	info = get_info(ctx, ":Work:Tool");
	CHECK(info.access == 0xe3 && info.type == 6 && info.aux == 0 && finder_is(ctx, "Tool", "p\6\0\0pdos", "the rest of the record.."));

	/* A type at the end of the name comes before the Finder information. */
	host_file(ctx, "One,B31234", "");
	CHECK(set_info(ctx, ":Work:One", 0xc3, 6, 0x5566) == 0 && exists(ctx, "One,B31234"));
	info = get_info(ctx, ":Work:One");
	CHECK(info.type == 6 && info.aux == 0x5566 && double_entry(ctx, "._One,B31234", 11, NULL, 0) == 8);
	/* A new name does not have it, and the type stays. */
	host_file(ctx, "Two,B31234", "");
	host_file(ctx, "Read.txt", "");
	CHECK(change_path(ctx, ":Work:Two", ":Work:Next") == 0 && finder_is(ctx, "Next", "p\xb3\x12\x34pdos", zeroes));
	CHECK(change_path(ctx, ":Work:Read.txt", ":Work:Read") == 0 && finder_is(ctx, "Read", "TEXTpdos", zeroes));
	CHECK(change_path(ctx, ":Work:One", ":Work:Last") == 0 && !exists(ctx, "._One,B31234") && !exists(ctx, "One,B31234"));
	info = get_info(ctx, ":Work:Last");
	CHECK(info.type == 6 && info.aux == 0x5566);

	/* ClearBackupBit */
	CHECK(one_path(ctx, 0x200b, ":Work:Next") == 0 && get_info(ctx, ":Work:Next").access == 0xc3);
	CHECK(double_entry(ctx, "._Next", 11, prodos, 8) == 8 && prodos[1] == 0xc3);
	CHECK(one_path(ctx, 0x2002, ":Work:Next") == 0 && !exists(ctx, "Next") && !exists(ctx, "._Next"));

	/* A folder */
	CHECK(create(ctx, ":Work:Folder", 0x0f, 0, 0x0d) == 0 && !exists(ctx, "._Folder"));
	info = get_info(ctx, ":Work:Folder");
	CHECK(info.type == 0x0f && info.storage == 0x0d && info.access == 0xe3);
	CHECK(create(ctx, ":Work:Folder:In", 4, 0, 1) == 0 && one_path(ctx, 0x2002, ":Work:Folder") == 0x50);
	CHECK(one_path(ctx, 0x2002, ":Work:Folder:In") == 0 && one_path(ctx, 0x2002, ":Work:Folder") == 0);
	umask(mask);
}

/* A file system without extended attributes: all of it is in the AppleDouble file, in the entries that macOS reads. */
static void sidecar(struct context *ctx)
{
	uint8_t bytes[32];
	no_attributes = true;
	CHECK(create(ctx, ":Work:New", 0xb3, 0xdb03, 5) == 0);
	CHECK(attribute(ctx, "New", FINDER_INFO, NULL, 0) < 0);
	CHECK(double_entry(ctx, "._New", 9, bytes, 32) == 32 && !memcmp(bytes, "p\xb3\xdb\3pdos", 8));
	CHECK(double_entry(ctx, "._New", 11, bytes, 8) == 8 && !memcmp(bytes, "\0\xe3\0\xb3\0\0\xdb\3", 8));
	CHECK(double_entry(ctx, "._New", 2, NULL, 0) == 0);
	struct info info = get_info(ctx, ":Work:New");
	CHECK(info.type == 0xb3 && info.aux == 0xdb03 && info.storage == 5 && info.resource_eof == 0);
	CHECK(change_path(ctx, ":Work:New", ":Work:Moved") == 0 && !exists(ctx, "._New"));
	info = get_info(ctx, ":Work:Moved");
	CHECK(info.type == 0xb3 && info.aux == 0xdb03 && info.storage == 5);

	/* Entries of other programs stay, and a type that is the same already leaves the file alone. */
	host_file(ctx, "Mac", "");
	const struct entry entries[] = {{9, 32, "TEXTttxtflags and folder........"}, {4, 7, "comment"}, {2, 4, "fork"}};
	write_double(ctx, "._Mac", entries, 3);
	struct stat before, after;
	CHECK(fstatat(ctx->dir, "._Mac", &before, 0) == 0 && set_info(ctx, ":Work:Mac", 0xc3, 4, 0) == 0);
	CHECK(fstatat(ctx->dir, "._Mac", &after, 0) == 0 && before.st_ino == after.st_ino);
	CHECK(set_info(ctx, ":Work:Mac", 0xc3, 4, 0x50) == 0);
	CHECK(double_entry(ctx, "._Mac", 9, bytes, 32) == 32 && !memcmp(bytes, "p\4\0\x50pdosflags and folder........", 32));
	CHECK(double_entry(ctx, "._Mac", 4, bytes, 7) == 7 && !memcmp(bytes, "comment", 7));
	CHECK(double_entry(ctx, "._Mac", 2, bytes, 4) == 4 && !memcmp(bytes, "fork", 4));
	info = get_info(ctx, ":Work:Mac");
	CHECK(info.type == 4 && info.aux == 0x50 && info.storage == 5 && info.resource_eof == 4);
	no_attributes = false;

	/* The other attributes of macOS are in the same entry; they do not get lost for an access word. */
	uint8_t attributes[120] = "TEXTttxt";
	memcpy(attributes + 34, "ATTR", 4);
	attributes[69] = 1;
	const struct entry with[] = {{9, sizeof(attributes), attributes}, {2, 4, "fork"}};
	host_file(ctx, "Named", "");
	write_double(ctx, "._Named", with, 2);
	CHECK(set_info(ctx, ":Work:Named", 0xe3, 0xb3, 0x1234) == 0 && get_info(ctx, ":Work:Named").aux == 0x1234);
	CHECK(set_info(ctx, ":Work:Named", 0x01, 0xb3, 0x1234) == 0x4a);
	CHECK(double_entry(ctx, "._Named", 9, NULL, 0) == (long)sizeof(attributes) && double_entry(ctx, "._Named", 11, NULL, 0) == -1);

	/* Files that are no AppleDouble files */
	static const struct { const char *bytes; size_t size; } bad[] = {
		{"", 0}, {"text", 4}, {"\0\5\x16\7\0\2\0\0                \0\1\0\0\0\2\0\0\0\x26\0\0\1\0", 38},
		{"\0\5\x16\7\0\2\0\0                \0\1\0\0\0\x0b\0\0\0\x26\0\0\0\4abcd", 42},
	};
	for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
		int fd = openat(ctx->dir, "._Moved", O_WRONLY | O_TRUNC | O_CLOEXEC);
		CHECK(fd >= 0 && write(fd, bad[i].bytes, bad[i].size) == (ssize_t)bad[i].size && close(fd) == 0);
		CHECK(get_info(ctx, ":Work:Moved").error == 0x4a && set_info(ctx, ":Work:Moved", 0x01, 4, 0) == 0x4a);
	}
}

static struct os_location locate(struct context *ctx, const char *path)
{
	struct os_location location;
	CHECK(os_resolve(ctx->dispatch.os, path, &location) == 0 && location.exists);
	return location;
}

static void check_fork(struct context *ctx, const char *path, const uint8_t *bytes, uint32_t size)
{
	struct os_location location = locate(ctx, path);
	struct os_metadata metadata;
	struct os_fork fork;
	uint8_t *data = malloc(size + 1);
	CHECK(data && os_metadata_read(&location, &metadata, &fork) == 0 && metadata.resource && metadata.resource_eof == size);
	CHECK(fork.fd >= 0 && fork.size == size && pread(fork.fd, data, size, fork.base) == (ssize_t)size);
	CHECK(!size || !memcmp(data, bytes, size));
	free(data);
	close(fork.fd);
	close(location.parent);
}

static void write_fork(struct context *ctx, const char *path, const uint8_t *bytes, uint32_t size)
{
	struct os_location location = locate(ctx, path);
	struct os_metadata metadata;
	CHECK(os_metadata_read(&location, &metadata, NULL) == 0);
	int fd = os_host_unnamed();
	CHECK(fd >= 0 && pwrite(fd, "xx", 2, 0) == 2 && (!size || pwrite(fd, bytes, size, 2) == (ssize_t)size));
	metadata.resource = true;
	CHECK(os_metadata_write(&location, &metadata, &(struct os_fork){.fd = fd, .base = 2, .size = size}) == 0);
	close(fd);
	close(location.parent);
}

static void forks(struct context *ctx)
{
	/* The attribute, the AppleDouble file, and the attribute before it */
	host_file(ctx, "Mac", "data");
	CHECK(get_info(ctx, ":Work:Mac").storage == 1);
	const struct entry entry = {2, 5, "other"};
	write_double(ctx, "._Mac", &entry, 1);
	check_fork(ctx, ":Work:Mac", (const uint8_t *)"other", 5);
	set_attribute(ctx, "Mac", RESOURCE_FORK, "resources", 9);
	check_fork(ctx, ":Work:Mac", (const uint8_t *)"resources", 9);
	/* A fork can be read where nothing can be written. */
	CHECK(fchmod(ctx->dir, 0555) == 0);
	check_fork(ctx, ":Work:Mac", (const uint8_t *)"resources", 9);
	CHECK(fchmod(ctx->dir, 0755) == 0);
	struct info info = get_info(ctx, ":Work:Mac");
	CHECK(info.storage == 5 && info.eof == 4 && info.resource_eof == 9);
	ctx->standard = false;
	info = get_info(ctx, "/Work/Mac");
	CHECK(info.error == 0 && info.storage == 5);
	ctx->standard = true;

	/* The empty fork that macOS writes for a file without one */
	uint8_t blank[286] = {0};
	memcpy(blank + 16, "This resource fork intentionally left blank   ", 47);
	host_file(ctx, "Blank", "");
	const struct entry none = {2, sizeof(blank), blank};
	write_double(ctx, "._Blank", &none, 1);
	CHECK(get_info(ctx, ":Work:Blank").storage == 1);

	/* Create makes an empty fork, also in a file that is there; macOS has none, so the AppleDouble file says it. */
	CHECK(create(ctx, ":Work:New", 0xb3, 0, 5) == 0 && double_entry(ctx, "._New", 2, NULL, 0) == 0);
	CHECK(create(ctx, ":Work:Blank", 0, 0, 0x8005) == 0 && get_info(ctx, ":Work:Blank").storage == 5);
	CHECK(create(ctx, ":Work:Blank", 0, 0, 0x8005) == 0x70 && create(ctx, ":Work:None", 0, 0, 0x8005) == 0x46);
	check_fork(ctx, ":Work:New", NULL, 0);
	write_fork(ctx, ":Work:New", (const uint8_t *)"RSC", 3);
	char bytes[8];
	CHECK(attribute(ctx, "New", RESOURCE_FORK, bytes, 8) == 3 && !memcmp(bytes, "RSC", 3));
	check_fork(ctx, ":Work:New", (const uint8_t *)"RSC", 3);

	/* A fork that is too large for an attribute, and one that is small again */
	uint32_t size = 0x40000;
	uint8_t *large = malloc(size);
	CHECK(large);
	for (uint32_t i = 0; i < size; ++i)
		large[i] = (uint8_t)(i * 7 + (i >> 8));
	write_fork(ctx, ":Work:New", large, size);
	check_fork(ctx, ":Work:New", large, size);
	CHECK(get_info(ctx, ":Work:New").type == 0xb3);
	write_fork(ctx, ":Work:New", (const uint8_t *)"small", 5);
	check_fork(ctx, ":Work:New", (const uint8_t *)"small", 5);
	write_fork(ctx, ":Work:New", NULL, 0);
	check_fork(ctx, ":Work:New", NULL, 0);
	CHECK(attribute(ctx, "New", RESOURCE_FORK, NULL, 0) < 0);
	no_attributes = true;
	write_fork(ctx, ":Work:New", large, size);
	check_fork(ctx, ":Work:New", large, size);
	free(large);
	no_attributes = false;
}

static uint32_t info_dates(struct context *ctx, const char *path)
{
	CHECK(get_info(ctx, path).error == 0);
	return BLOCK + 2 + 14;
}

static void dates(struct context *ctx)
{
	/* The dates are the host's: 2 January 2000, 03:04:05, a Sunday (table 4-2) */
	host_file(ctx, "File", "");
	struct timespec times[2] = {{.tv_nsec = UTIME_OMIT}, {.tv_sec = 946684800 + DAY + 3 * 3600 + 4 * 60 + 5}};
	CHECK(utimensat(ctx->dir, "File", times, 0) == 0);
	static const uint8_t when[8] = {5, 4, 3, 100, 1, 0, 0, 1};
	uint32_t at = info_dates(ctx, ":Work:File");
	CHECK(!memcmp(ctx->memory->ram + at + 8, when, 8));

	/* A modification date goes to the host's file, a creation date to the AppleDouble file. */
	static const uint8_t later[8] = {0, 30, 12, 101, 27, 1, 0, 0}, never[8] = {0, 0, 0, 101, 29, 1, 0, 0};
	uint32_t pb = block(ctx, 7);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xe3);
	CHECK(iigs_guest_write(ctx->memory, pb + 14, when, 8) && iigs_guest_write(ctx->memory, pb + 22, later, 8));
	CHECK(run(ctx, 0x2005) == 0);
	struct stat st;
	CHECK(fstatat(ctx->dir, "File", &st, 0) == 0 && st.st_mtime == 983363400);
	at = info_dates(ctx, ":Work:File");
	CHECK(!memcmp(ctx->memory->ram + at, when, 8) && !memcmp(ctx->memory->ram + at + 8, later, 6));
	uint8_t entry[16];
	CHECK(double_entry(ctx, "._File", 8, entry, 16) == 16 && !memcmp(entry, "\0\1\x7c\xa5", 4));
	/* The 30th of February */
	pb = block(ctx, 7);
	put(ctx, pb, 4, INPUT);
	CHECK(iigs_guest_write(ctx->memory, pb + 14, never, 8) && run(ctx, 0x2005) == 0x53);
	/* A write by a program of the host counts, too. */
	times[1].tv_sec = 946684800;
	CHECK(utimensat(ctx->dir, "File", times, 0) == 0);
	at = info_dates(ctx, ":Work:File");
	CHECK(get(ctx, at + 8, 4) == 0x64000000 && !memcmp(ctx->memory->ram + at, when, 8));

	/* A modification date of zeroes is now; so is that of the folder in which something changes. */
	times[1].tv_sec = 1;
	CHECK(futimens(ctx->dir, times) == 0);
	pb = block(ctx, 7);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xe3);
	CHECK(run(ctx, 0x2005) == 0);
	CHECK(fstatat(ctx->dir, "File", &st, 0) == 0 && st.st_mtime > 1700000000);
	CHECK(fstat(ctx->dir, &st) == 0 && st.st_mtime > 1700000000);

	/* ProDOS 16: day, month and year in one word, minutes and hours in the other */
	ctx->standard = false;
	pb = block(ctx, 0);
	input(ctx, INPUT, "/Work/Old");
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xe3);
	put(ctx, pb + 6, 2, 4);
	put(ctx, pb + 12, 2, 1);
	put(ctx, pb + 14, 2, 88u << 9 | 9u << 5 | 15u);
	put(ctx, pb + 16, 2, 13u << 8 | 37u);
	CHECK(run(ctx, 1) == 0 && get(ctx, pb + 12, 2) == 1 && get_info(ctx, "/Work/Old").error == 0);
	CHECK(get(ctx, BLOCK + 14, 2) == (88u << 9 | 9u << 5 | 15u) && get(ctx, BLOCK + 16, 2) == (13u << 8 | 37u));
	/* A word of zero: the creation date or time stays, the modification date or time is that of the clock. */
	pb = block(ctx, 0);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xe3);
	put(ctx, pb + 6, 2, 4);
	put(ctx, pb + 16, 2, 9u << 8 | 1u);
	CHECK(run(ctx, 5) == 0 && get_info(ctx, "/Work/Old").error == 0);
	CHECK(get(ctx, BLOCK + 14, 2) == (88u << 9 | 9u << 5 | 15u) && get(ctx, BLOCK + 16, 2) == (9u << 8 | 1u));
	CHECK(fstatat(ctx->dir, "Old", &st, 0) == 0 && st.st_mtime > 1700000000);

	/* Dates are those of the time zone, and a day that a zone does not have at some hour is no error. */
	ctx->standard = true;
	CHECK(setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1) == 0);
	tzset();
	times[1].tv_sec = 946684800;
	CHECK(utimensat(ctx->dir, "File", times, 0) == 0);
	at = info_dates(ctx, ":Work:File");
	CHECK(get(ctx, at + 8, 4) == 0x64010000);
	static const uint8_t spring[8] = {0, 30, 2, 101, 24, 2, 0, 0};
	pb = block(ctx, 7);
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xe3);
	CHECK(iigs_guest_write(ctx->memory, pb + 22, spring, 8) && run(ctx, 0x2005) == 0);
}

/* The calls that are not about a file */
static void system_calls(struct context *ctx)
{
	for (unsigned legacy = 0; legacy < 2; ++legacy) {
		ctx->standard = !legacy;
		unsigned family = legacy ? 0 : 0x2000;
		const char *boot = legacy ? "/Work/" : ":Work:", *folder = legacy ? "/Work/Documents/" : ":Work:Documents:";
		uint32_t pb = block(ctx, 1);
		put(ctx, pb, 4, OUTPUT);
		CHECK(run_stack(ctx, family | 0x27) == 0);
		expect_string(ctx, OUTPUT, "Test");
		CHECK(run_stack(ctx, family | 0x28) == 0);
		expect_string(ctx, OUTPUT, boot);
		if (!legacy) {
			/* A buffer that is too small gets the length. */
			put(ctx, OUTPUT, 2, 9);
			CHECK(run(ctx, 0x2028) == 0x4f && get(ctx, OUTPUT + 2, 2) == 6);
			put(ctx, OUTPUT, 2, 3);
			CHECK(run(ctx, 0x2028) == 0x4f);
		}
		put(ctx, pb, 4, IIGS_RAM_SIZE - 1);
		CHECK(run(ctx, family | 0x27) == 0x53);
		CHECK(run(ctx, family | 0x2a) == 0 && get(ctx, pb, 2) == 0x0402);
		ctx->memory->page[BLOCK >> 8] = IIGS_PAGE_READONLY;
		CHECK(run(ctx, family | 0x2a) == 0x53);
		ctx->memory->page[BLOCK >> 8] = 0;

		/* Prefixes; the highest byte of a pointer means nothing. */
		pb = block(ctx, 2);
		put(ctx, pb, 2, 3);
		put(ctx, pb + 2, 4, 0xa5000000 | INPUT);
		input(ctx, INPUT, "*/Documents");
		CHECK(run(ctx, family | 9) == 0);
		put(ctx, pb + 2, 4, OUTPUT);
		CHECK(run(ctx, family | 0x0a) == 0);
		expect_string(ctx, OUTPUT, folder);
		put(ctx, pb, 2, legacy ? 8 : 32);
		CHECK(run(ctx, family | 0x0a) == 0x53 && run(ctx, family | 9) == 0x40);

		/* ExpandPath */
		pb = block(ctx, 3);
		put(ctx, pb, 4, INPUT);
		put(ctx, pb + 4, 4, OUTPUT);
		input(ctx, INPUT, "1/notes");
		CHECK(run(ctx, family | 0x0e) == 0);
		expect_string(ctx, OUTPUT, ":Work:Apps:notes");
		put(ctx, pb + 8, 2, 0x8000);
		input(ctx, INPUT, legacy ? "1/notes" : "@:notes");
		CHECK(run(ctx, family | 0x0e) == 0);
		expect_string(ctx, OUTPUT, ":WORK:APPS:NOTES");
		static const char *const bad[] = {"", "*:a::b", ":", "3:..:x", "3:._x", "45:x", "*:a/b"};
		for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
			input(ctx, INPUT, bad[i]);
			CHECK(run(ctx, family | 0x0e) == 0x40);
		}
	}
	/* The bits that have a meaning */
	ctx->standard = true;
	uint32_t pb = block(ctx, 1);
	put(ctx, pb, 2, 0xa123);
	CHECK(run(ctx, 0x200c) == 0 && run(ctx, 0x200f) == 0 && get(ctx, pb, 2) == 0xa000);
	(void)block(ctx, 0);
	CHECK(run(ctx, 0x200d) == 0);
}

static void unserved(void *context, const struct iigs_dispatch_result *result)
{
	CHECK(result->error == 1 && !result->call);
	*(uint16_t *)context = result->number;
}

/* Parameter counts, addresses and call frames */
static void bounds(struct context *ctx)
{
	static const struct { unsigned number, least, most; } counts[] = {
		{0x2001, 1, 7}, {0x2002, 1, 1}, {0x2003, 1, 1}, {0x2004, 2, 2}, {0x2005, 2, 12}, {0x2006, 2, 12}, {0x2008, 2, 6},
		{0x2009, 2, 2}, {0x200a, 2, 2}, {0x200b, 1, 1}, {0x200c, 1, 1}, {0x200d, 0, 0}, {0x200e, 2, 3}, {0x200f, 1, 1},
		{0x2010, 2, 15}, {0x2011, 4, 4}, {0x2012, 4, 5}, {0x2013, 4, 5}, {0x2014, 1, 1}, {0x2015, 1, 2}, {0x2016, 3, 3},
		{0x2017, 2, 2}, {0x2018, 3, 3}, {0x2019, 2, 2}, {0x201a, 1, 2}, {0x201b, 1, 2}, {0x201c, 5, 17}, {0x201d, 0, 0},
		{0x201e, 0, 0}, {0x201f, 1, 1}, {0x2020, 2, 2}, {0x2024, 3, 4}, {0x2025, 3, 4}, {0x2026, 0, 0}, {0x2027, 1, 1},
		{0x2028, 1, 1}, {0x2029, 0, 2}, {0x202a, 1, 1}, {0x202b, 2, 8}, {0x202c, 2, 11}, {0x202d, 5, 5}, {0x202e, 5, 5},
		{0x202f, 6, 6}, {0x2030, 6, 6}, {0x2031, 3, 3}, {0x2032, 1, 1}, {0x2033, 1, 3}, {0x2034, 1, 1}, {0x2035, 1, 1},
		{0x2036, 2, 2}, {0x2037, 2, 2}, {0x2038, 2, 6}, {0x2039, 2, 3},
	};
	unsigned rows = 0;
	ctx->may_stop = true;
	for (unsigned number = 0; number < 0x10000; ++number)
		rows += number >> 13 == 1 && iigs_call_lookup(IIGS_CALL_OS, (uint16_t)number) != NULL;
	CHECK(rows == sizeof(counts) / sizeof(*counts));
	for (unsigned i = 0; i < rows; ++i) {
		(void)block(ctx, counts[i].most + 1);
		CHECK(run(ctx, counts[i].number) == 4 && run_stack(ctx, counts[i].number) == 4);
		if (counts[i].least) {
			(void)block(ctx, counts[i].least - 1);
			CHECK(run(ctx, counts[i].number) == 4);
		}
		for (unsigned count = counts[i].least; count <= counts[i].most; ++count) {
			(void)block(ctx, count);
			CHECK(run(ctx, counts[i].number) != 4);
		}
	}
	/* A block that memory does not have all of, and a pointer to nothing */
	CHECK(invoke(ctx, 0x2002, IIGS_RAM_SIZE - 1, false) == 0x53 && invoke(ctx, 0x0002, IIGS_RAM_SIZE - 2, true) == 0x53);
	(void)block(ctx, 1);
	CHECK(run(ctx, 0x2002) == 0x53);

	/* A call that the table does not have gets an error, and the embedder hears of it. Without a file system every call stops the machine. */
	static const uint8_t missing[] = {0x22, 0xa8, 0, 0xe1, 0xff, 0x20, 0, 0, 3, 0, 0xdb}, null[] = {0x22, 0xa8, 0, 0xe1, 0x0d, 0x20, 0, 0, 3, 0, 0xdb};
	struct iigs_os *os = ctx->dispatch.os;
	uint16_t told = 0;
	for (unsigned i = 0; i < 2; ++i) {
		CHECK(iigs_guest_write(ctx->memory, CODE, i ? null : missing, sizeof(null)));
		ctx->cpu = (struct iigs_cpu){.pc = (uint16_t)CODE, .pbr = CODE >> 16, .s = STACK, .memory = ctx->memory};
		iigs_dispatch_install(&ctx->dispatch, &ctx->cpu);
		ctx->dispatch.os = i ? NULL : os;
		ctx->dispatch.unserved = unserved;
		ctx->dispatch.unserved_context = &told;
		CHECK(iigs_cpu_run(&ctx->cpu, 100) == (i ? IIGS_STOP_TRAP : IIGS_STOP_STP) && told == 0x20ff);
		CHECK(ctx->dispatch.result.stop == (i ? IIGS_DISPATCH_MISSING : IIGS_DISPATCH_NONE));
		CHECK(i || (ctx->cpu.a == 1 && ctx->cpu.p & IIGS_P_C && !(ctx->cpu.p & IIGS_P_Z) && ctx->cpu.s == STACK));
		CHECK(ctx->dispatch.result.family == IIGS_CALL_OS && ctx->dispatch.result.caller == CODE);
		CHECK(ctx->dispatch.result.number == (i ? 0x200d : 0x20ff) && ctx->dispatch.result.parameter_block == BLOCK);
	}
	ctx->dispatch.os = os;

	/* In emulation mode, the end of page one is in the middle of the return address or of the parameters. */
	static const uint8_t stacked[] = {0xf4, 3, 0, 0xf4, 0, 0, 0xf4, 0x0d, 0x20, 0x22, 0xb0, 0, 0xe1, 0xdb};
	(void)block(ctx, 0);
	for (unsigned stack = 0x100; stack < 0x10a; ++stack) {
		for (unsigned i = 0; i < 2; ++i) {
			CHECK(iigs_guest_write(ctx->memory, 0x0800, i ? stacked : null, i ? sizeof(stacked) : sizeof(null)));
			ctx->cpu = (struct iigs_cpu){.pc = 0x0800, .s = (uint16_t)stack, .e = true, .p = IIGS_P_I | IIGS_P_M | IIGS_P_X, .memory = ctx->memory};
			iigs_dispatch_install(&ctx->dispatch, &ctx->cpu);
			CHECK(iigs_cpu_run(&ctx->cpu, 100) == IIGS_STOP_STP);
			CHECK(ctx->dispatch.result.number == 0x200d && ctx->cpu.s == stack && ctx->cpu.a == 0);
		}
	}
}

static void confinement(struct context *ctx, const char *directory)
{
	struct outside outside;
	outside_start(&outside, directory);
	CHECK(symlinkat(outside.directory, ctx->dir, "LinkFolder") == 0 && symlinkat(outside.file, ctx->dir, "LinkFile") == 0);
	CHECK(symlinkat(outside.file, ctx->dir, "._Metadata") == 0 && symlinkat(outside.file, ctx->dir, "._Fresh") == 0);
	CHECK(linkat(outside.fd, "Guard", ctx->dir, "HardLink", 0) == 0 && linkat(outside.fd, "Guard", ctx->dir, "._Hard", 0) == 0);
	host_file(ctx, "Inside", "inside");
	host_file(ctx, "Metadata", "original");
	host_file(ctx, "Hard", "original");
	outside_snapshot(&outside);

	static const struct { const char *path; uint16_t error; } paths[] = {
		{":Work:..:Guard", 0x40}, {":Work:LinkFile", 0x4e}, {":Work:LinkFolder:Guard", 0x4e}, {":Work:LinkFolder/Guard", 0x40},
		{":Work:HardLink", 0x4e}, {":Work:._Metadata", 0x40}, {":Work:Metadata", 0x40}, {":Work:Hard", 0x4e},
	};
	for (unsigned i = 0; i < sizeof(paths) / sizeof(*paths); ++i) {
		CHECK(get_info(ctx, paths[i].path).error == paths[i].error);
		CHECK(set_info(ctx, paths[i].path, 0xc3, 4, 0) == paths[i].error);
		CHECK(one_path(ctx, 0x2002, paths[i].path) == paths[i].error);
		CHECK(change_path(ctx, paths[i].path, ":Work:Elsewhere") == paths[i].error);
		/* The last two are files of the volume, and only what goes with them is not. */
		int fd = iigs_os_open_path(ctx->dispatch.os, paths[i].path);
		CHECK((fd >= 0) == (i >= sizeof(paths) / sizeof(*paths) - 2) && (fd < 0 || close(fd) == 0));
	}
	CHECK(get_info(ctx, outside.file).error == 0x45);
	CHECK(iigs_os_set_prefix(ctx->dispatch.os, 3, ":Work:LinkFolder:") == 0 && get_info(ctx, "3/Guard").error == 0x4e);
	CHECK(create(ctx, ":Work:LinkFolder:New", 4, 0, 1) == 0x4e && create(ctx, ":Work:Fresh", 4, 0, 1) == 0x4e && !exists(ctx, "Fresh"));
	CHECK(change_path(ctx, ":Work:Inside", ":Work:LinkFile") == 0x4e && change_path(ctx, ":Work:Inside", ":Work:LinkFolder:New") == 0x4e);
	CHECK(change_path(ctx, ":Work:Inside", ":Work:Fresh") == 0x4e && exists(ctx, "Inside"));

	/* Names that are too long, and one with a zero in it */
	char name[9000];
	memset(name, 'A', sizeof(name) - 1);
	name[sizeof(name) - 1] = 0;
	CHECK(get_info(ctx, name).error == 0x40);
	name[300] = 0;
	CHECK(get_info(ctx, name).error == 0x40);
	uint32_t pb = block(ctx, 2);
	static const char zero[] = ":Work:Inside\0extra";
	put(ctx, pb, 4, INPUT);
	put(ctx, INPUT, 2, sizeof(zero) - 1);
	CHECK(iigs_guest_write(ctx->memory, INPUT + 2, zero, sizeof(zero) - 1) && run(ctx, 0x2006) == 0x40);
	outside_finish(&outside);

	/* A volume that is only for reading, and two volumes */
	CHECK(iigs_os_register_volume(ctx->dispatch.os, "ReadOnly", ctx->root, true) == 0);
	CHECK(iigs_os_register_volume(ctx->dispatch.os, "readonly", ctx->root, false) == 0x57);
	CHECK(get_info(ctx, ":ReadOnly:Inside").error == 0 && create(ctx, ":ReadOnly:New", 4, 0, 1) == 0x2b);
	CHECK(one_path(ctx, 0x2002, ":ReadOnly:Inside") == 0x2b && set_info(ctx, ":ReadOnly:Inside", 0xc3, 4, 0) == 0x2b);
	CHECK(change_path(ctx, ":Work:Inside", ":ReadOnly:Inside") == 0x5b && change_path(ctx, ":Work:", ":Work:New") == 0x4e);
}

/* Names: letters of any size, the letters with a high bit, UTF-8, two that differ in size only */
static void names(struct context *ctx)
{
	host_file(ctx, "Opened", "12345");
	host_file(ctx, "\xc3\xb6", "1");
	CHECK(get_info(ctx, ":WORK:opened").eof == 5 && get_info(ctx, ".d1:OPENED").eof == 5);
	CHECK(get_info(ctx, ":Work:\xcf\xf0\xe5\xee\xe5\xe4").eof == 5 && get_info(ctx, ":Work:\xc3\xb6").eof == 1);
	int fd = iigs_os_open_path(ctx->dispatch.os, ":work:OPENED");
	char bytes[8];
	CHECK(fd >= 0 && read(fd, bytes, sizeof(bytes)) == 5 && write(fd, bytes, 1) < 0 && close(fd) == 0);
	CHECK((fd = iigs_os_open_path(ctx->dispatch.os, ":Work:")) >= 0 && close(fd) == 0);
	CHECK(iigs_os_open_path(ctx->dispatch.os, ":Work:Missing") < 0 && iigs_os_open_path(ctx->dispatch.os, ":None:File") < 0);
	host_file(ctx, "OPENED", "1234567");
	CHECK(get_info(ctx, ":Work:OPENED").eof == 7 && get_info(ctx, ":Work:Opened").eof == 5);
	CHECK(get_info(ctx, ":Work:Missing").error == 0x46 && get_info(ctx, ":Work:Missing:File").error == 0x44);
	CHECK(get_info(ctx, ":Work:Opened:File").error == 0x44 && get_info(ctx, ":None:File").error == 0x45 && get_info(ctx, ".x9:File").error == 0x10);
	/* The size of the letters alone changes. */
	host_file(ctx, "readme", "");
	CHECK(change_path(ctx, ":Work:readme", ":Work:ReadMe") == 0 && exists(ctx, "ReadMe") && !exists(ctx, "readme"));
	CHECK(change_path(ctx, ":Work:ReadMe", ":Work:Opened") == 0x47);
	CHECK(create(ctx, ":Work:New,B30000", 4, 0, 1) == 0x40 && create(ctx, ":Work:New", 4, 0, 4) == 0x4b);
	CHECK(create(ctx, ":Work:Folder", 15, 0, 0x0d) == 0 && change_path(ctx, ":Work:Folder", ":Work:Folder:In") == 0x5b);
	/* The program and the prefixes that it starts with */
	CHECK(iigs_os_set_program(ctx->dispatch.os, ":Work:") == 0x40 && iigs_os_set_program(ctx->dispatch.os, ":Work:Other") == 0);
	CHECK(iigs_os_set_program(ctx->dispatch.os, ".CONSOLE") == 0x40);
}

/* Blocks of random bytes, with the pointers and the counts of real ones in some of them */
static void random_blocks(struct context *ctx, const char *directory)
{
	struct outside outside;
	outside_start(&outside, directory);
	CHECK(symlinkat(outside.directory, ctx->dir, "Link") == 0);
	outside_snapshot(&outside);
	const struct iigs_call *calls[128];
	unsigned count = 0;
	for (unsigned number = 0; number < 0x4000; ++number) {
		const struct iigs_call *call = iigs_call_lookup(IIGS_CALL_OS, (uint16_t)number);
		if (call)
			calls[count++] = call;
	}
	CHECK(count == 89);
	ctx->may_stop = true;
	uint32_t seed = 0xb47c5ff3;
	for (unsigned i = 0; i < 120000; ++i) {
		const struct iigs_call *call = calls[i % count];
		ctx->standard = call->number >> 13 != 0;
		uint8_t bytes[96];
		for (unsigned j = 0; j < sizeof(bytes); j += 4)
			iigs_write(bytes + j, 4, random_value(&seed));
		static const char *const paths[] = {":Work:Link:Guard", ":Work:Link:New", ":Work:a", "*/b", ":Work:c:d", ":Work:c"};
		input(ctx, INPUT, paths[random_value(&seed) % 6]);
		input(ctx, SECOND, paths[random_value(&seed) % 6]);
		put(ctx, OUTPUT, 2, 256);
		unsigned offset = ctx->standard ? 2 : 0;
		if (i % 4) {
			if (ctx->standard)
				iigs_write(bytes, 2, i % 3 ? call->parameter_count : random_value(&seed) % (call->parameter_count + 2u));
			for (unsigned j = 0; j < call->parameter_count; offset += call->parameter_bytes[j++]) {
				static const uint32_t pointers[] = {INPUT, OUTPUT, SECOND, IIGS_RAM_SIZE - 1};
				if (call->parameter_bytes[j] == 4)
					iigs_write(bytes + offset, 4, pointers[random_value(&seed) % 4]);
			}
		}
		if ((call->number & 0x1f) == 1 && i % 5 == 0)
			iigs_write(bytes + (ctx->standard ? 14 : 12), 2, i % 2 ? 0x0d : 1);
		CHECK(iigs_guest_write(ctx->memory, BLOCK, bytes, sizeof(bytes)));
		(void)invoke(ctx, call->number, BLOCK, (i & 1) != 0);
	}
	outside_finish(&outside);
}

static const char *at(const struct context *ctx, char path[PATH_MAX], const char *name)
{
	CHECK(snprintf(path, PATH_MAX, "%s/%s", ctx->root, name) < PATH_MAX);
	return path;
}

/* The entries that the host's dialogs give back as paths */
static void host_paths(struct context *ctx)
{
	struct iigs_os_entry entry;
	struct iigs_os *os = ctx->dispatch.os;
	char path[PATH_MAX], real[PATH_MAX];
	host_file(ctx, "Plain", "12345");
	host_file(ctx, "Letter.txt", "1");
	host_file(ctx, "Typed,B3DB03", "1");
	CHECK(mkdirat(ctx->dir, "Folder", 0755) == 0 && create(ctx, ":Work:Folder:Inside", 0xb3, 0xdb03, 5) == 0);
	CHECK(realpath(at(ctx, path, "Plain"), real));
	CHECK(!iigs_os_find(os, real, &entry) && !strcmp(entry.path, ":Work:Plain") && !strcmp(entry.path + entry.name, "Plain"));
	const struct info info = get_info(ctx, ":Work:Plain");
	CHECK(entry.exists && !entry.folder && !entry.resource && entry.eof == 5 && entry.type == info.type && entry.aux == info.aux);
	CHECK(entry.access == info.access && entry.storage == 1 && entry.created && entry.modified_long[3] >= 126);

	CHECK(!iigs_os_find(os, at(ctx, path, "Letter.txt"), &entry) && !strcmp(entry.path, ":Work:Letter.txt") && entry.type == 4);
	CHECK(!iigs_os_find(os, at(ctx, path, "Typed,B3DB03"), &entry) && !strcmp(entry.path, ":Work:Typed") && entry.aux == 0xdb03);
	CHECK(!iigs_os_find(os, at(ctx, path, "Folder//Inside"), &entry) && !strcmp(entry.path, ":Work:Folder:Inside"));
	CHECK(entry.type == 0xb3 && entry.aux == 0xdb03 && entry.resource && entry.storage == 5);
	CHECK(!iigs_os_find(os, at(ctx, path, "Folder/"), &entry) && !strcmp(entry.path, ":Work:Folder") && entry.folder && entry.storage == 0x0d);
	CHECK(!iigs_os_find(os, ctx->root, &entry) && !strcmp(entry.path, ":Work") && !entry.name && entry.folder);
	/* new ones, whose names stay as they are */
	CHECK(!iigs_os_find(os, at(ctx, path, "Folder/New,B3DB03"), &entry) && !strcmp(entry.path, ":Work:Folder:New,B3DB03") && !entry.exists);
	CHECK(iigs_os_find(os, at(ctx, path, "Folder/._New"), &entry) && iigs_os_find(os, at(ctx, path, "Folder/a:b"), &entry));
	/* links, and what is outside */
	CHECK(symlinkat("Plain", ctx->dir, "Link") == 0 && symlinkat("Folder", ctx->dir, "Other") == 0);
	CHECK(iigs_os_find(os, at(ctx, path, "Link"), &entry) && iigs_os_find(os, at(ctx, path, "Other/Inside"), &entry));
	CHECK(iigs_os_find(os, "/", &entry) == 0x45 && iigs_os_find(os, "", &entry) == 0x45 && iigs_os_find(os, "Plain", &entry) == 0x45);
	CHECK(!iigs_os_describe(at(ctx, path, "Folder/Inside"), &entry) && !strcmp(entry.path, "Inside") && !entry.name && entry.type == 0xb3);
	CHECK(iigs_os_describe(at(ctx, path, "Link"), &entry) && iigs_os_describe(at(ctx, path, "Missing"), &entry) == 0x46);
	/* A folder inside of another can be a volume too, and is nearer. */
	CHECK(iigs_os_register_volume(os, "Second", at(ctx, path, "Folder"), false) == 0);
	CHECK(!iigs_os_find(os, at(ctx, path, "Folder/Inside"), &entry) && !strcmp(entry.path, ":Second:Inside"));
}

int main(int argc, char **argv)
{
	CHECK(argc == 4);
	CHECK(setenv("TZ", "UTC0", 1) == 0);
	struct context *ctx = start(argv[2]);
	host_file(ctx, "Probe", "");
	int fd = openat(ctx->dir, "Probe", O_RDONLY);
	if (__real_os_host_set_attribute(fd, FINDER_INFO, zeroes, sizeof(zeroes)) < 0) {
		printf("skipped: %s has no extended attributes\n", argv[2]);
		finish(ctx);
		return 77;
	}
	CHECK(close(fd) == 0 && unlinkat(ctx->dir, "Probe", 0) == 0);
	if (strcmp(argv[1], "types") == 0)
		types(ctx, argv[3]);
	else if (strcmp(argv[1], "written") == 0)
		written(ctx);
	else if (strcmp(argv[1], "sidecar") == 0)
		sidecar(ctx);
	else if (strcmp(argv[1], "forks") == 0)
		forks(ctx);
	else if (strcmp(argv[1], "dates") == 0)
		dates(ctx);
	else if (strcmp(argv[1], "system") == 0)
		system_calls(ctx);
	else if (strcmp(argv[1], "bounds") == 0)
		bounds(ctx);
	else if (strcmp(argv[1], "confinement") == 0)
		confinement(ctx, argv[2]);
	else if (strcmp(argv[1], "names") == 0)
		names(ctx);
	else if (strcmp(argv[1], "host_paths") == 0)
		host_paths(ctx);
	else if (strcmp(argv[1], "random") == 0)
		random_blocks(ctx, argv[2]);
	else
		CHECK(argv[1][0] == 0);
	finish(ctx);
	return 0;
}
