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

	iigs_os_destroy(os);
	/* Nothing is left over, sidecars included. */
	CHECK(chdir("/") == 0 && rmdir(root) == 0);
	return 0;
}
