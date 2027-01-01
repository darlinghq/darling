// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The types and the resource forks of files for Apple IIgs programs, in the guest: what the File Manager and ditto make of them, and
// the other way round. tests/iigs has the tests of the file layer itself.

#include "../iigs/file_types.h"
#include "iigs_os_internal.h"

#include <CoreServices/CoreServices.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s (errno %d)\n", __FILE__, __LINE__, #condition, errno); \
		exit(1); \
	} \
} while (0)

extern char **environ;
static struct iigs_os *os;

static void make(const char *name)
{
	int fd = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0 && write(fd, "data", 4) == 4 && close(fd) == 0);
}

static struct os_location locate(const char *name)
{
	char path[128];
	struct os_location location;
	snprintf(path, sizeof(path), ":Work:%s", name);
	CHECK(os_resolve(os, path, &location) == 0 && location.exists);
	return location;
}

static void expect(const char *name, unsigned type, unsigned aux, const uint8_t *bytes, uint32_t size)
{
	struct os_location location = locate(name);
	struct os_metadata metadata;
	struct os_fork fork;
	CHECK(os_metadata_read(&location, &metadata, &fork) == 0);
	if (metadata.type.type != type || metadata.type.aux != aux) {
		fprintf(stderr, "%s: type $%02X, auxiliary type $%04X\n", name, metadata.type.type, (unsigned)metadata.type.aux);
		exit(1);
	}
	CHECK(metadata.resource == (bytes != NULL) && metadata.resource_eof == size);
	if (bytes) {
		uint8_t *data = malloc(size);
		CHECK(data && pread(fork.fd, data, size, fork.base) == (ssize_t)size && !memcmp(data, bytes, size));
		free(data);
		close(fork.fd);
	}
	close(location.parent);
}

static void change(const char *name, unsigned type, unsigned aux, const uint8_t *bytes, uint32_t size)
{
	struct os_location location = locate(name);
	struct os_metadata metadata;
	CHECK(os_metadata_read(&location, &metadata, NULL) == 0);
	metadata.type = (struct iigs_file_type){(uint16_t)type, aux};
	int fd = os_host_unnamed();
	CHECK(fd >= 0 && pwrite(fd, bytes, size, 0) == (ssize_t)size);
	metadata.resource = true;
	CHECK(os_metadata_write(&location, &metadata, &(struct os_fork){.fd = fd, .size = size}) == 0);
	close(fd);
	close(location.parent);
}

static FSRef reference(const char *name)
{
	char path[PATH_MAX];
	FSRef ref;
	CHECK(realpath(name, path) && FSPathMakeRef((const UInt8 *)path, &ref, NULL) == noErr);
	return ref;
}

static void ditto(const char *from, const char *to)
{
	char *arguments[] = {"ditto", (char *)from, (char *)to, NULL};
	pid_t pid;
	int status;
	CHECK(posix_spawn(&pid, "/usr/bin/ditto", NULL, NULL, arguments, environ) == 0);
	CHECK(waitpid(pid, &status, 0) == pid && status == 0);
}

#define BLOCK 0x1000u
#define NAME 0x2000u
#define DATA 0x3000u

/* A call of a program, without the program: its number and the fields of its parameter block, each with its size */
struct field { uint8_t size; uint32_t value; };
static struct iigs_memory memory;

static uint16_t call(unsigned number, unsigned count, struct field *fields)
{
	struct iigs_call row = {.parameter_count = (uint8_t)count};
	struct iigs_dispatch dispatch = {.os = os};
	struct iigs_dispatch_result report = {.number = (uint16_t)number, .parameter_block = BLOCK, .call = &row};
	struct iigs_invocation inv = {.dispatch = &dispatch, .memory = &memory, .report = &report};
	uint32_t at = BLOCK + 2;
	iigs_write(memory.ram + BLOCK, 2, count);
	for (unsigned i = 0; i < count; ++i) {
		row.parameter_bytes[i] = fields[i].size;
		iigs_write(memory.ram + at, fields[i].size, fields[i].value);
		at += fields[i].size;
	}
	uint16_t error = iigs_os_handler(&inv);
	at = BLOCK + 2;
	for (unsigned i = 0; i < count; ++i) {
		fields[i].value = iigs_read(memory.ram + at, fields[i].size);
		at += fields[i].size;
	}
	return error;
}

static uint32_t open_guest(const char *path, unsigned access, unsigned resource)
{
	iigs_write(memory.ram + NAME, 2, (uint32_t)strlen(path));
	memcpy(memory.ram + NAME + 2, path, strlen(path));
	struct field fields[] = {{2, 0}, {4, NAME}, {2, access}, {2, resource}};
	CHECK(call(0x2010, 4, fields) == 0);
	return fields[0].value;
}

static void close_guest(uint32_t number)
{
	CHECK(call(0x2014, 1, (struct field[]){{2, number}}) == 0);
}

/* What a program does with open files, and what the File Manager sees of it */
static void open_files(const uint8_t *large)
{
	CHECK((memory.ram = calloc(IIGS_RAM_SIZE, 1)));
	make("Text");
	change("Text", 0xb3, 0xdb03, large, 100);
	FSRef ref = reference("Text");
	uint32_t number = open_guest(":Work:Text", 3, 1);
	memcpy(memory.ram + DATA, large, 40000);
	struct field transfer[] = {{2, number}, {4, DATA}, {4, 40000}, {4, 0}};
	CHECK(call(0x2013, 4, transfer) == 0 && transfer[3].value == 40000);
	FSCatalogInfo info;
	CHECK(call(0x2015, 1, (struct field[]){{2, number}}) == 0);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoRsrcSizes, &info, NULL, NULL, NULL) == noErr && info.rsrcLogicalSize == 40000);
	CHECK(call(0x2018, 3, (struct field[]){{2, number}, {2, 0}, {4, 50000}}) == 0);
	close_guest(number);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoRsrcSizes, &info, NULL, NULL, NULL) == noErr && info.rsrcLogicalSize == 50000);
	memset(memory.ram + DATA + 40000, 0, 10000);
	expect("Text", 0xb3, 0xdb03, memory.ram + DATA, 50000);

	/* The data of the file, and the folder: there is no sidecar in it for the guest. */
	number = open_guest(":Work:Text", 3, 0);
	CHECK(call(0x2013, 4, (struct field[]){{2, number}, {4, DATA}, {4, 10}, {4, 0}}) == 0);
	CHECK(call(0x2015, 1, (struct field[]){{2, number}}) == 0);
	close_guest(number);
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoDataSizes, &info, NULL, NULL, NULL) == noErr && info.dataLogicalSize == 10);
	number = open_guest(":Work", 1, 0);
	struct field entry[] = {{2, number}, {2, 0}, {2, 1}, {2, 1}, {4, NAME}, {2, 0}, {2, 0}, {4, 0}};
	iigs_write(memory.ram + NAME, 2, 64);
	CHECK(call(0x201c, 8, entry) == 0 && entry[5].value == 1 && entry[6].value == 0xb3 && entry[7].value == 10);
	CHECK(iigs_read(memory.ram + NAME + 2, 2) == 4 && !memcmp(memory.ram + NAME + 4, "Text", 4));
	CHECK(call(0x201c, 8, entry) == 0x61);
	close_guest(number);
	CHECK(unlink("Text") == 0);
	free(memory.ram);
}

int main(int argc, char **argv)
{
	char root[] = "/tmp/iigs-files.XXXXXX";
	struct file_type_row row = {0};
	FILE *table = argc == 2 ? fopen(argv[1], "r") : NULL;
	CHECK(table && mkdtemp(root) && chdir(root) == 0);
	os = iigs_os_create();
	CHECK(os && iigs_os_register_volume(os, "Work", ".", false) == 0);

	/* The table of types, with Finder information from the system call that copies use */
	while (file_types_next(table, &row)) {
		if (row.has_prodos)
			continue;
		uint8_t info[32] = {0};
		memcpy(info, row.finder, 8);
		make(row.name);
		CHECK(!row.has_finder || !strcmp(row.source, "none") || setxattr(row.name, XATTR_FINDERINFO_NAME, info, sizeof(info), 0, 0) == 0);
		size_t length = iigs_file_type_suffix(row.name, NULL);
		char name[64];
		snprintf(name, sizeof(name), "%.*s", (int)(length ? length : strlen(row.name)), row.name);
		expect(name, row.type, row.aux, NULL, 0);
		CHECK(unlink(row.name) == 0);
	}
	fclose(table);

	/* Written here, read by the File Manager: a small fork, and one that the attributes of most Linux file systems have no room for */
	static uint8_t large[300000];
	for (unsigned i = 0; i < sizeof(large); ++i)
		large[i] = (uint8_t)(i * 7 + (i >> 8));
	for (unsigned pass = 0; pass < 2; ++pass) {
		uint32_t size = pass ? sizeof(large) : 1000;
		make("Tool");
		change("Tool", 0xb3, 0xdb03, large, size);
		expect("Tool", 0xb3, 0xdb03, large, size);
		FSRef ref = reference("Tool");
		FSCatalogInfo info;
		CHECK(FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo | kFSCatInfoRsrcSizes, &info, NULL, NULL, NULL) == noErr);
		const OSType *finder = (const OSType *)&info.finderInfo; /* the type and the creator */
		CHECK(finder[0] == 0x70b3db03 && finder[1] == 'pdos' && info.rsrcLogicalSize == size);

		/* A copy has all of it. */
		ditto("Tool", "Copy");
		expect("Copy", 0xb3, 0xdb03, large, size);
		CHECK(unlink("Tool") == 0 && unlink("Copy") == 0);
	}

	/* Written by the File Manager, read here */
	make("Text");
	FSRef ref = reference("Text");
	FSCatalogInfo info;
	CHECK(FSGetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info, NULL, NULL, NULL) == noErr);
	((OSType *)&info.finderInfo)[0] = 0x70045000;
	((OSType *)&info.finderInfo)[1] = 'pdos';
	CHECK(FSSetCatalogInfo(&ref, kFSCatInfoFinderInfo, &info) == noErr);
	HFSUniStr255 fork;
	FSIORefNum file;
	ByteCount written;
	CHECK(FSGetResourceForkName(&fork) == noErr && FSOpenFork(&ref, fork.length, fork.unicode, fsRdWrPerm, &file) == noErr);
	CHECK(FSWriteFork(file, fsFromStart, 0, 500, large, &written) == noErr && written == 500 && FSCloseFork(file) == noErr);
	expect("Text", 0x04, 0x5000, large, 500);
	/* What the File Manager writes over what is written here */
	change("Text", 0x06, 0x2000, large + 1, 300);
	CHECK(FSOpenFork(&ref, fork.length, fork.unicode, fsRdWrPerm, &file) == noErr);
	CHECK(FSWriteFork(file, fsFromStart, 0, 500, large, &written) == noErr && FSCloseFork(file) == noErr);
	expect("Text", 0x06, 0x2000, large, 500);
	CHECK(unlink("Text") == 0);

	open_files(large);

	iigs_os_destroy(os);
	/* Nothing is left over, sidecars included. */
	CHECK(chdir("/") == 0 && rmdir(root) == 0);
	return 0;
}
