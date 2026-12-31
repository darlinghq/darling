// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of the Resource Manager, made by a guest program, with files in a folder of the host

#include "tool_test.h"
#include "iigs_os_internal.h"

#include <fcntl.h>
#include <unistd.h>

#define ROUTINE 0x034000u
#define DATA 0x034400u
#define PATH (DATA + 0x100)
#define OTHER_PATH (DATA + 0x200)
#define BUFFER (DATA + 0x300)
#define TYPE 0x1234u
#define NONE 0x401eu
#define CALLER (&f->c)

/* The attributes of a resource */
#define RESOURCE_CHANGED 0x20u
#define RESOURCE_PRELOAD 0x40u
#define RESOURCE_PROTECTED 0x80u
#define RESOURCE_ABSOLUTE 0x400u
#define RESOURCE_CONVERT 0x800u

struct fixture {
	struct machine m;
	struct caller c;
	char root[4096];
	int dir;
};

static struct fixture *start(const char *directory)
{
	struct fixture *f = calloc(1, sizeof(*f));
	CHECK(f);
	f->m = machine();
	f->c.memory = f->m.memory;
	f->c.dispatch.mm = f->m.mm;
	f->c.dispatch.os = iigs_os_create();
	f->c.dispatch.tools = iigs_tools_create((struct iigs_tools_host){0}, NULL);
	CHECK(f->c.dispatch.os && f->c.dispatch.tools);
	int length = snprintf(f->root, sizeof(f->root), "%s/resources-XXXXXX", directory);
	CHECK(length > 0 && (size_t)length < sizeof(f->root) && mkdtemp(f->root));
	CHECK((f->dir = open(f->root, O_RDONLY | O_DIRECTORY)) >= 0);
	CHECK(!iigs_os_register_volume(f->c.dispatch.os, "Test", f->root, false));
	static const char *const paths[] = {":Test:Main", ":Test:Other"};
	for (unsigned i = 0; i < 2; ++i) {
		uint32_t address = i ? OTHER_PATH : PATH;
		put(&f->c, address, 2, (uint32_t)strlen(paths[i]));
		memcpy(f->c.memory->ram + address + 2, paths[i], strlen(paths[i]));
	}
	return f;
}

static void finish(struct fixture *f)
{
	iigs_loader_clear(&f->c.dispatch);
	iigs_tools_destroy(f->c.dispatch.tools);
	iigs_os_destroy(f->c.dispatch.os);
	destroy(&f->m);
	/* The random calls create files with random names. */
	DIR *entries = fdopendir(f->dir);
	CHECK(entries);
	for (const struct dirent *entry; (entry = readdir(entries)); )
		(void)unlinkat(f->dir, entry->d_name, 0);
	CHECK(!closedir(entries) && !rmdir(f->root));
	free(f);
}

static uint8_t *contents(struct fixture *f, uint32_t handle)
{
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(f->m.mm, handle, &block) && block.address);
	return f->c.memory->ram + block.address;
}

static uint32_t block_with(struct fixture *f, const char *text)
{
	uint32_t handle;
	CHECK(!iigs_mm_allocate(f->m.mm, (uint32_t)strlen(text), f->m.id, 0x100, 0, &handle));
	memcpy(contents(f, handle), text, strlen(text));
	return handle;
}

static bool holds(struct fixture *f, uint32_t handle, const char *text)
{
	struct iigs_mm_block block;
	return iigs_mm_info(f->m.mm, handle, &block) && block.size == strlen(text) && block.address &&
		!memcmp(f->c.memory->ram + block.address, text, block.size);
}

/* The resource fork as the host has it */
static uint32_t fork_bytes(struct fixture *f, const char *path, uint8_t *bytes, uint32_t size)
{
	struct os_location location;
	struct os_metadata metadata;
	struct os_fork fork;
	CHECK(!os_resolve(f->c.dispatch.os, path, &location) && !os_metadata_read(&location, &metadata, &fork) && metadata.resource);
	CHECK(fork.size <= size && pread(fork.fd, bytes, fork.size, fork.base) == (ssize_t)fork.size && !close(fork.fd) && !close(location.parent));
	return fork.size;
}

static void set_fork(struct fixture *f, const char *path, const uint8_t *bytes, uint32_t size)
{
	struct os_location location;
	struct os_metadata metadata;
	int fd = os_host_unnamed();
	CHECK(fd >= 0 && write(fd, bytes, size) == (ssize_t)size);
	CHECK(!os_resolve(f->c.dispatch.os, path, &location) && !os_metadata_read(&location, &metadata, NULL));
	metadata.resource = true;
	CHECK(!os_metadata_write(&location, &metadata, &(struct os_fork){.fd = fd, .size = size}) && !close(fd) && !close(location.parent));
}

/* Toolbox Reference 3, figures 45-3 to 45-6: the fork holds these resources of TYPE, one after the other, with IDs from 1. */
static void check_fork(struct fixture *f, const char *path, const char *const *texts, unsigned count)
{
	uint8_t bytes[4096];
	uint32_t size = fork_bytes(f, path, bytes, sizeof(bytes)), map = iigs_read(bytes + 4, 4), end = map + iigs_read(bytes + 8, 4);
	CHECK(!iigs_read(bytes, 4) && map == 0x8c && iigs_read(bytes + map + 6, 4) == map && iigs_read(bytes + map + 10, 4) == end - map);
	const uint8_t *entry = bytes + map + iigs_read(bytes + map + 14, 2);
	CHECK(iigs_read(bytes + map + 24, 4) == count && iigs_read(bytes + map + 20, 4) == count && entry + 20 * count == bytes + end);
	CHECK(iigs_read(bytes + map + 28, 2) == 1 && iigs_read(bytes + map + 30, 2) == 1);
	CHECK(iigs_read(bytes + map + 32, 4) == size && iigs_read(bytes + map + 36, 4) == UINT32_MAX - size);
	for (unsigned i = 0; i < count; ++i, entry += 20) {
		CHECK(iigs_read(entry, 2) == TYPE && iigs_read(entry + 2, 4) == i + 1 && iigs_read(entry + 6, 4) == end && !iigs_read(entry + 16, 4));
		CHECK(iigs_read(entry + 12, 4) == strlen(texts[i]) && !memcmp(bytes + end, texts[i], strlen(texts[i])));
		end += (uint32_t)strlen(texts[i]);
	}
	CHECK(end == size);
}
#define FORK(path, ...) check_fork(f, path, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))

static uint32_t create_and_open(struct fixture *f, uint32_t path)
{
	CHECK(!OK(091e, NORMAL, 0, 6, 0xc3, path));
	return OK(0a1e, NORMAL, 3, 0, path);
}

static void applications(struct fixture *f)
{
	CHECK(!OK(011e, NORMAL) && OK(041e, NORMAL) == 0x0101 && !OK(0f01, NORMAL, 0x1e, 0x0101) && OK(061e, NORMAL));
	CHECK(OK(141e, NORMAL) == NONE && !OK(031e, NORMAL) && !OK(0b1e, NORMAL, 0) && OK(241e, NORMAL, 1) == 1 && OK(251e, NORMAL, 1) == 0xffff);
	ERR(021e, EDGE, 0x0207, f->m.id + 10u);
	ERR(021e, EDGE, 0x0207, 0);
	ERR(121e, EDGE, 0x1e04);
	ERR(131e, EDGE, 0x1e08, f->m.id);
	ERR(131e, EDGE, 0x1e08, 0);
	ERR(111e, EDGE, 0x1e07, 2);
	ERR(0a1e, EDGE, 0x1e08, 1, 0, PATH);
	ERR(281e, EDGE, 0x1e08, ROUTINE, TYPE, 1);
	CHECK(!OK(021e, NORMAL, f->m.id) && OK(141e, NORMAL) == f->m.id && !OK(131e, NORMAL, NONE) && OK(141e, NORMAL) == NONE);
	CHECK(!OK(131e, NORMAL, f->m.id) && !OK(031e, NORMAL) && OK(141e, NORMAL) == NONE && !OK(021e, NORMAL, f->m.id));
}

static void files(struct fixture *f)
{
	ERR(0c1e, EDGE, 0x1e04, 0, 0, TYPE, 1);
	ERR(191e, EDGE, 0x1e04, 0, TYPE);
	ERR(0a1e, EDGE, 0x46, 1, 0, PATH);
	ERR(0a1e, EDGE, 0x53, 1, 0, IIGS_RAM_SIZE - 1);
	ERR(091e, EDGE, 0x53, 0, 6, 0xc3, IIGS_RAM_SIZE - 1);
	uint32_t file = create_and_open(f, PATH);
	check_fork(f, ":Test:Main", NULL, 0);
	ERR(091e, EDGE, 0x1e01, 0, 6, 0xc3, PATH);
	CHECK(file > 1 && OK(121e, NORMAL) == file && !OK(111e, NORMAL, file));
	ERR(111e, EDGE, 0x1e07, 0x7fff);
	/* 0 is the current file, and $FFFF the system's, which is not there. */
	uint32_t reference = OK(1f1e, NORMAL, file), map = OK(261e, NORMAL, file);
	CHECK(reference && OK(1f1e, NORMAL, 0) == reference && map && OK(261e, NORMAL, 0) == map);
	ERR(1f1e, EDGE, 0x1e07, 0xffff);
	ERR(261e, EDGE, 0x1e07, 1);
	const uint8_t *bytes = contents(f, map);
	CHECK(!iigs_read(bytes, 4) && iigs_read(bytes + 4, 2) == 1 && iigs_read(bytes + 16, 2) == reference && iigs_read(bytes + 18, 2) == file);

	uint32_t handle = block_with(f, "one");
	CHECK(OK(191e, NORMAL, 0, TYPE) == 1 && OK(191e, NORMAL, 0xffff, TYPE) == 1 && OK(191e, NORMAL, 0x7fe, TYPE) == 0x7fe0000);
	ERR(191e, EDGE, 0x1e09, 0x7ff, TYPE);
	CHECK(!OK(0c1e, NORMAL, handle, 0, TYPE, 1) && OK(191e, NORMAL, 0, TYPE) == 2);
	ERR(0c1e, EDGE, 0x1e05, block_with(f, "x"), 0, TYPE, 1);
	ERR(0c1e, EDGE, 0x0206, handle, 0, TYPE, 2);
	ERR(0c1e, EDGE, 0x0206, 0, 0, TYPE, 2);
	ERR(0c1e, EDGE, 0x1e02, handle, 0, 0, 2);
	/* What is not written yet cannot be purged. */
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(f->m.mm, handle, &block) && !(block.attrs & 0x300));
	CHECK(OK(1b1e, NORMAL, TYPE, 1) == RESOURCE_CHANGED && !OK(1d1e, NORMAL, TYPE, 1));
	bytes = contents(f, OK(261e, NORMAL, file));
	CHECK(iigs_read(bytes + 4, 2) == 3 && iigs_read(bytes + 24, 4) == 1 && iigs_read(bytes + iigs_read(bytes + 14, 2) + 16, 4) == handle);
	ERR(171e, EDGE, 0x1e0c, 0xffff, TYPE, 1);
	ERR(181e, EDGE, 0x1e0c, TYPE, 1);
	CHECK(!OK(161e, NORMAL, TYPE, 1) && !OK(161e, NORMAL, TYPE, 1) && !OK(1b1e, NORMAL, TYPE, 1) && OK(1d1e, NORMAL, TYPE, 1) == 3);
	FORK(":Test:Main", "one");
	CHECK(iigs_mm_info(f->m.mm, handle, &block) && (block.attrs & 0x300) == 0x100);
}

static void missing_resources(struct fixture *f)
{
	ERR(151e, EDGE, 0x1e06, TYPE, 9);
	ERR(1b1e, EDGE, 0x1e06, TYPE, 9);
	ERR(1d1e, EDGE, 0x1e06, TYPE, 9);
	ERR(0e1e, EDGE, 0x1e06, TYPE + 1, 1);
	ERR(0f1e, EDGE, 0x1e06, TYPE, 9);
	ERR(1a1e, EDGE, 0x1e06, 3, TYPE, 9);
	ERR(1c1e, EDGE, 0x1e06, 0, TYPE, 9);
	ERR(101e, EDGE, 0x1e06, 1, TYPE, 9);
	ERR(161e, EDGE, 0x1e06, TYPE, 9);
	ERR(171e, EDGE, 0x1e06, 0, TYPE, 9);
	ERR(181e, EDGE, 0x1e06, TYPE, 9);
	ERR(271e, EDGE, 0x1e06, BUFFER, 3, TYPE, 9);
	ERR(211e, EDGE, 0x1e0a, 0);
	ERR(211e, EDGE, 0x1e0a, 2);
	ERR(231e, EDGE, 0x1e0a, TYPE, UINT32_MAX);
	ERR(231e, EDGE, 0x1e0a, TYPE, 0);
}

static void changes(struct fixture *f, uint32_t file, uint32_t second)
{
	/* Marked as unchanged, the new resource is not written. */
	CHECK(!OK(101e, NORMAL, 0, TYPE, 2) && !OK(0d1e, NORMAL, file));
	FORK(":Test:Main", "one");
	CHECK(!OK(101e, NORMAL, 1, TYPE, 2) && !OK(0d1e, NORMAL, file) && !OK(0d1e, NORMAL, file));
	FORK(":Test:Main", "one", "second");
	ERR(0d1e, EDGE, 0x1e07, 0xffff);
	/* A protected resource is never written, and only the change of its attributes is. */
	contents(f, second)[0] = 'S';
	CHECK(!OK(1c1e, NORMAL, RESOURCE_PROTECTED | RESOURCE_CHANGED, TYPE, 2) && !OK(161e, NORMAL, TYPE, 2) && !OK(0d1e, NORMAL, file));
	CHECK(!OK(1c1e, NORMAL, 0, TYPE, 2) && !OK(0d1e, NORMAL, file));
	FORK(":Test:Main", "one", "second");
}

static void resources(struct fixture *f)
{
	uint32_t file = OK(121e, NORMAL), handle = OK(0e1e, NORMAL, TYPE, 1), second = block_with(f, "second");
	CHECK(!OK(1a1e, NORMAL, 9, TYPE, 1) && !OK(1a1e, NORMAL, 1, TYPE, 9) && !OK(0c1e, NORMAL, second, 0, TYPE, 2));
	ERR(1a1e, EDGE, 0x1e05, 2, TYPE, 1);
	ERR(1a1e, EDGE, 0x1e02, 0, TYPE, 1);
	missing_resources(f);
	CHECK(OK(151e, NORMAL, TYPE, 1) == file && OK(201e, NORMAL) == 1 && OK(211e, NORMAL, 1) == TYPE);
	CHECK(OK(221e, NORMAL, TYPE) == 2 && !OK(221e, EDGE, 0) && OK(231e, NORMAL, TYPE, 2) == 2);
	CHECK(!OK(1e1e, NORMAL, BUFFER, second));
	CHECK(iigs_read(f->c.memory->ram + BUFFER, 2) == TYPE && iigs_read(f->c.memory->ram + BUFFER + 2, 4) == 2);
	ERR(1e1e, EDGE, 0x0053, IIGS_RAM_SIZE - 4, handle);
	ERR(1e1e, EDGE, 0x1e06, BUFFER, 0);
	changes(f, file, second);

	/* A purged resource comes back with its handle, but as an empty block while loading is off. */
	struct iigs_mm_block block;
	CHECK(!OK(171e, NORMAL, 3, TYPE, 2) && iigs_mm_info(f->m.mm, second, &block) && (block.attrs & 0x300) == 0x300);
	CHECK(!call(&f->m, 0x12, second, 0, 0, 0, 0, NULL)); /* PurgeHandle */
	CHECK(OK(241e, NORMAL, 0) == 1 && !OK(241e, EDGE, 0xffff) && OK(0e1e, NORMAL, TYPE, 2) == second);
	CHECK(iigs_mm_info(f->m.mm, second, &block) && !block.address);
	CHECK(!OK(241e, NORMAL, 1) && OK(0e1e, NORMAL, TYPE, 2) == second && holds(f, second, "second"));
	/* Released with a negative level it gets another one. */
	CHECK(!OK(171e, NORMAL, 0xffff, TYPE, 1) && !iigs_mm_info(f->m.mm, handle, &block));
	handle = OK(0e1e, NORMAL, TYPE, 1);
	CHECK(holds(f, handle, "one") && OK(0e1e, NORMAL, TYPE, 1) == handle);

	ERR(271e, EDGE, 0x0208, BUFFER, 3, TYPE, 1);
	CHECK(!OK(1c1e, NORMAL, RESOURCE_ABSOLUTE, TYPE, 1));
	CHECK(OK(271e, NORMAL, BUFFER, 2, TYPE, 1) == 3 && !memcmp(f->c.memory->ram + BUFFER, "on", 2));
	ERR(271e, EDGE, 0x0053, IIGS_RAM_SIZE - 1, 3, TYPE, 1);
	ERR(0e1e, EDGE, 0x0208, TYPE, 1);
	uint8_t *map = contents(f, OK(261e, NORMAL, file));
	iigs_write(map + iigs_read(map + 14, 2) + 16, 4, BUFFER + 16);
	CHECK(OK(271e, NORMAL, 0, 99, TYPE, 1) == 3 && !memcmp(f->c.memory->ram + BUFFER + 16, "one", 3) && !OK(1c1e, NORMAL, 0, TYPE, 1));

	/* Detached, the block is the program's. */
	CHECK(!OK(181e, NORMAL, TYPE, 1) && holds(f, handle, "one") && OK(0e1e, NORMAL, TYPE, 1) != handle && !iigs_mm_dispose(f->m.mm, handle));
	CHECK(!OK(0f1e, NORMAL, TYPE, 1) && !OK(1a1e, NORMAL, 1, TYPE, 2) && !OK(2f1e, NORMAL, 0, file));
	FORK(":Test:Main", "second");
	ERR(2f1e, EDGE, 0x1e07, 0, 0xffff);
	ERR(2f1e, EDGE, 0x0053, 1, file);
	/* A program that closes all its files does not close this one. */
	put(&f->c, DATA, 2, 1);
	put(&f->c, DATA + 2, 2, 0);
	uint32_t reference = OK(1f1e, NORMAL, file);
	const uint8_t code[] = {0x22, 0xa8, 0, 0xe1, 0x14, 0x20, DATA & 0xff, DATA >> 8 & 0xff, DATA >> 16, 0, 0xdb};
	memcpy(f->c.memory->ram + ENTRY, code, sizeof(code));
	iigs_cpu_reset(&f->c.cpu, f->c.memory);
	iigs_dispatch_install(&f->c.dispatch, &f->c.cpu);
	f->c.cpu.e = false;
	f->c.cpu.s = TOOL_STACK;
	f->c.cpu.pbr = (uint8_t)(ENTRY >> 16);
	f->c.cpu.pc = (uint16_t)ENTRY;
	CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && !f->c.cpu.a && os_open_fork(f->c.dispatch.os, (uint16_t)reference));
	CHECK(!OK(0b1e, NORMAL, file));
	ERR(0b1e, EDGE, 0x1e07, file);
}

/* Several files, their order, and a second application */
static void search(struct fixture *f)
{
	uint32_t main = OK(0a1e, NORMAL, 3, 0, PATH), other = create_and_open(f, OTHER_PATH);
	const uint8_t *map = contents(f, OK(261e, NORMAL, other));
	CHECK(iigs_read(map, 4) == OK(261e, NORMAL, main) && OK(151e, NORMAL, TYPE, 1) == main);
	/* The new ID is one that no file has. */
	CHECK(OK(191e, NORMAL, 0, TYPE) == 2 && !OK(0c1e, NORMAL, block_with(f, "mine"), 0, TYPE, 1) && OK(151e, NORMAL, TYPE, 1) == other);
	CHECK(OK(221e, NORMAL, TYPE) == 2 && !OK(111e, NORMAL, main) && OK(121e, NORMAL) == main && OK(151e, NORMAL, TYPE, 1) == main);
	CHECK(!OK(111e, NORMAL, other) && OK(251e, NORMAL, 1) == 0xffff && OK(221e, NORMAL, TYPE) == 1 && OK(251e, EDGE, 0) == 1);
	CHECK(OK(251e, NORMAL, 0xffff) == 1);
	uint16_t second;
	CHECK(!iigs_id_new(f->m.mm, 0x4000, &second) && !OK(021e, NORMAL, second));
	ERR(121e, EDGE, 0x1e04);
	ERR(111e, EDGE, 0x1e07, main);
	ERR(0a1e, EDGE, 0x50, 3, 0, PATH);
	CHECK(!OK(201e, NORMAL) && !OK(201e, EDGE) && !OK(031e, NORMAL) && OK(141e, NORMAL) == NONE && !OK(131e, NORMAL, f->m.id));
	CHECK(OK(121e, NORMAL) == other && !OK(0b1e, NORMAL, other) && OK(121e, NORMAL) == main);
	FORK(":Test:Other", "mine");
	CHECK(!OK(0b1e, NORMAL, 0));
	ERR(121e, EDGE, 0x1e04);

	/* Read only */
	main = OK(0a1e, NORMAL, 1, 0, PATH);
	uint32_t handle = OK(0e1e, NORMAL, TYPE, 1);
	CHECK(holds(f, handle, "second") && !iigs_read(contents(f, OK(261e, NORMAL, main)) + 4, 2));
	ERR(0c1e, EDGE, 0x4e, block_with(f, "no"), 0, TYPE, 5);
	ERR(0f1e, EDGE, 0x4e, TYPE, 1);
	ERR(101e, EDGE, 0x4e, 1, TYPE, 1);
	ERR(1c1e, EDGE, 0x4e, 0, TYPE, 1);
	ERR(2f1e, EDGE, 0x4e, 0, main);
	CHECK(!OK(101e, NORMAL, 0, TYPE, 1) && !OK(0b1e, NORMAL, main));
	struct iigs_mm_block block;
	CHECK(!iigs_mm_info(f->m.mm, handle, &block));

	/* The file of the program with this user ID */
	struct outcome out = RUN(2e1e, EDGE, 1, f->m.id);
	CHECK(out.error == 0x1101 && iigs_read(out.bytes, 2) == f->m.id);
	CHECK(!iigs_os_set_program(f->c.dispatch.os, ":Test:Main"));
	f->c.dispatch.launch.owner = f->m.id;
	CHECK(!OK(131e, NORMAL, NONE) && OK(2e1e, NORMAL, 3, f->m.id) == NONE && OK(141e, NORMAL) == f->m.id);
	CHECK(holds(f, OK(0e1e, NORMAL, TYPE, 1), "second") && !OK(0b1e, NORMAL, 0));
}

/* A converter routine for resources whose bytes have the highest bit set in the file (Toolbox Reference 3, p. 45-21) */
static const uint8_t converter[] = {
	0x0b, 0x3b, 0x5b,             /* 00 PHD, TSC, TCD: 6 is the reference record, 10 the parameter block, 14 the command, 16 the result */
	0x64, 0x10, 0x64, 0x12,       /* 03 the result is 0 */
	0xa5, 0x0e, 0xf0, 0x11,       /* 07 command 0: read (1c) */
	0xc9, 2, 0, 0xf0, 0x21,       /* 0b command 2: write (31) */
	0xa0, 12, 0, 0xb7, 6, 0x85, 0x10, /* 10 the size on the disk is that in memory, from the reference record */
	0xa9, 0, 0, 0x80, 0x2b,       /* 17 no error; end (47) */
	0xd4, 12, 0xd4, 10, 0xf4, 0x12, 0x20, 0x22, 0xb0, 0, 0xe1, /* 1c read: GS/OS Read with the parameter block */
	0xb0, 0x1e,                   /* 27 an error; end (47) */
	0x20, (ROUTINE + 0x59) & 0xff, (ROUTINE + 0x59) >> 8 & 0xff, 0xa9, 0, 0, 0x80, 0x16, /* 29 convert, no error; end (47) */
	0x20, (ROUTINE + 0x59) & 0xff, (ROUTINE + 0x59) >> 8 & 0xff, /* 31 write: convert, GS/OS Write */
	0xd4, 12, 0xd4, 10, 0xf4, 0x13, 0x20, 0x22, 0xb0, 0, 0xe1,
	0xb0, 0x06,                   /* 3f an error; end (47) */
	0x20, (ROUTINE + 0x59) & 0xff, (ROUTINE + 0x59) >> 8 & 0xff, 0xa9, 0, 0, /* 41 back to what the program has; no error */
	0x2b, 0xaa,                   /* 47 end: PLD, TAX */
	0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11, 0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x8a, 0x6b, /* 49 take the parameters off the stack, RTL */
	0xa0, 4, 0, 0xb7, 10, 0x85, 6, 0xa0, 6, 0, 0xb7, 10, 0x85, 8, /* 59 convert: the buffer to 6 */
	0xa0, 8, 0, 0xb7, 10, 0xa8, 0xf0, 0x10,                       /* 67 its size to Y; none: done (7f) */
	0xe2, 0x20, 0x88, 0xb7, 6, 0x49, 0x80, 0x97, 6, 0xc0, 0, 0, 0xd0, 0xf4, 0xc2, 0x20, 0x60, /* 6f change every byte, RTS */
};
/* LDA #$0027 and the end of the routine above, without its PLD */
static const uint8_t failing[] = {0xa9, 0x27, 0, 0xaa, 0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11, 0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x8a, 0x6b};
/* PHA, then a jump to where the routine should return */
static const uint8_t lost[] = {0x48, 0x5c, 0xfc, 0x01, 0xe1};

static void conversion(struct fixture *f)
{
	uint8_t *routine = f->c.memory->ram + ROUTINE;
	memcpy(routine, converter, sizeof(converter));
	uint32_t file = OK(0a1e, NORMAL, 3, 0, PATH), one = block_with(f, "one"), two = block_with(f, "two");
	ERR(281e, EDGE, 0x0053, ROUTINE, 0, 1);
	ERR(281e, EDGE, 0x0053, ROUTINE, TYPE, 4);
	CHECK(!OK(0f1e, NORMAL, TYPE, 1) && !OK(0c1e, NORMAL, one, RESOURCE_CONVERT, TYPE, 1));
	CHECK(!OK(0c1e, NORMAL, two, RESOURCE_CONVERT | RESOURCE_PRELOAD, TYPE, 2));
	ERR(161e, EDGE, 0x1e03, TYPE, 1);
	/* The program's routine goes before the system's. */
	CHECK(!OK(281e, NORMAL, ROUTINE + 1, TYPE, 3) && !OK(281e, NORMAL, ROUTINE, TYPE, 1) && !OK(281e, NORMAL, ROUTINE, TYPE, 1));
	ERR(281e, EDGE, 0x1e0d, ROUTINE + 1, TYPE, 1);
	ERR(281e, EDGE, 0x1e0d, ROUTINE + 1, TYPE, 0);
	CHECK(!OK(281e, NORMAL, ROUTINE + 1, TYPE, 2) && !OK(281e, NORMAL, ROUTINE + 1, TYPE, 2));

	CHECK(!OK(161e, NORMAL, TYPE, 1) && holds(f, one, "one"));
	FORK(":Test:Main", "\357\356\345");
	CHECK(!OK(0b1e, NORMAL, file));
	FORK(":Test:Main", "\357\356\345", "\364\367\357");
	/* The second one is loaded with the file. */
	file = OK(0a1e, NORMAL, 3, 0, PATH);
	const uint8_t *map = contents(f, OK(261e, NORMAL, file)), *entry = map + iigs_read(map + 14, 2);
	CHECK(!iigs_read(entry + 16, 4) && holds(f, iigs_read(entry + 36, 4), "two"));
	one = OK(0e1e, NORMAL, TYPE, 1);
	CHECK(holds(f, one, "one") && OK(0e1e, NORMAL, TYPE, 1) == one);
	CHECK(!OK(1c1e, NORMAL, RESOURCE_CONVERT | RESOURCE_ABSOLUTE, TYPE, 1) && OK(271e, NORMAL, BUFFER, 99, TYPE, 1) == 3);
	CHECK(!memcmp(f->c.memory->ram + BUFFER, "one", 3));
	contents(f, one)[0] = 'O';
	CHECK(!OK(1c1e, NORMAL, RESOURCE_CONVERT | RESOURCE_ABSOLUTE | RESOURCE_CHANGED, TYPE, 1) && !OK(101e, NORMAL, 1, TYPE, 2));
	/* An error leaves the file as it was, and ResourceShutDown does not go on. */
	memcpy(routine, failing, sizeof(failing));
	ERR(031e, EDGE, 0x27);
	CHECK(OK(141e, NORMAL) == f->m.id);
	FORK(":Test:Main", "\357\356\345", "\364\367\357");
	memcpy(routine, converter, sizeof(converter));
	CHECK(!OK(031e, NORMAL));
	FORK(":Test:Main", "\317\356\345", "\364\367\357");

	/* The converter went with the application. A file whose resource cannot be loaded does not stay open. */
	ERR(2e1e, EDGE, 0x1e03, 3, f->m.id);
	ERR(121e, EDGE, 0x1e04);
	CHECK(!OK(281e, NORMAL, ROUTINE, TYPE, 3));
	memcpy(routine, failing, sizeof(failing));
	ERR(0a1e, EDGE, 0x27, 3, 0, PATH);
	memcpy(routine, lost, sizeof(lost));
	STOP(0a1e, EDGE, IIGS_DISPATCH_BAD_FRAME, 3, 0, PATH);
	CHECK(!OK(0b1e, NORMAL, 0));
	memcpy(routine, converter, sizeof(converter));
	CHECK(OK(2e1e, NORMAL, 3, f->m.id) == f->m.id && holds(f, OK(0e1e, NORMAL, TYPE, 2), "two"));
	CHECK(!OK(0b1e, NORMAL, 0) && !OK(281e, NORMAL, ROUTINE, TYPE, 2));
}

/* A fork with one resource of two bytes, as other programs write it: the map is behind the data, and has room for more entries */
static uint32_t foreign_fork(uint8_t *bytes)
{
	uint8_t *map = bytes + 0x90, *entry = map + 0x30;
	memset(bytes, 0, 0x100);
	iigs_write(bytes + 4, 4, 0x90);
	iigs_write(bytes + 8, 4, 0x30 + 2 * 20);
	memcpy(bytes + 0x8c, "hi", 2);
	iigs_write(map + 6, 4, 0x90);
	iigs_write(map + 10, 4, 0x30 + 2 * 20);
	iigs_write(map + 14, 2, 0x30);
	iigs_write(map + 20, 4, 2);
	iigs_write(map + 24, 4, 1);
	iigs_write(map + 28, 2, 2);
	iigs_write(entry, 2, TYPE);
	iigs_write(entry + 2, 4, 1);
	iigs_write(entry + 6, 4, 0x8c);
	iigs_write(entry + 10, 2, RESOURCE_PRELOAD);
	iigs_write(entry + 12, 4, 2);
	return 0x90 + 0x30 + 2 * 20;
}

static void foreign_files(struct fixture *f)
{
	/* The version, places and sizes of the map, the count of the entries, and an entry's type, ID, place and size */
	static const struct { uint32_t offset, value; uint16_t error; } cases[] = {
		{0, 1, 0x1e02}, {4, 0x80, 0x1e02}, {4, 0x1000, 0x1e02}, {8, 0x1f, 0x1e02}, {8, 0x59, 0x4c}, {0x9e, 0x1000, 0x1e02}, {0x9e, 0x1f, 0x1e02},
		{0xa8, 3, 0x1e02}, {0xa4, 0, 0x1e02}, {0xc0, 0, 0x1e02}, {0xc2, 0x8000000, 0x1e02}, {0xc6, 0x8b, 0x1e02}, {0xcc, 0x100, 0x1e02},
		{0xcc, UINT32_MAX, 0x1e02},
	};
	uint8_t bytes[0x100];
	uint32_t size = foreign_fork(bytes);
	set_fork(f, ":Test:Other", bytes, size);
	uint32_t file = OK(0a1e, NORMAL, 3, 0, OTHER_PATH);
	const uint8_t *map = contents(f, OK(261e, NORMAL, file));
	uint32_t handle = iigs_read(map + iigs_read(map + 14, 2) + 16, 4);
	CHECK(holds(f, handle, "hi") && OK(0e1e, NORMAL, TYPE, 1) == handle && !OK(2f1e, NORMAL, 0, file) && !OK(0b1e, NORMAL, file));
	FORK(":Test:Other", "hi");
	for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		(void)foreign_fork(bytes);
		iigs_write(bytes + cases[i].offset, cases[i].offset == 0x9e || cases[i].offset == 0xc0 ? 2 : 4, cases[i].value);
		set_fork(f, ":Test:Other", bytes, size);
		ERR(0a1e, EDGE, cases[i].error, 3, 0, OTHER_PATH);
	}
	/* The quirk of read_map: the ID 0 is accepted. */
	(void)foreign_fork(bytes);
	iigs_write(bytes + 0xc2, 4, 0);
	set_fork(f, ":Test:Other", bytes, size);
	file = OK(0a1e, NORMAL, 3, 0, OTHER_PATH);
	CHECK(holds(f, OK(0e1e, NORMAL, TYPE, 0), "hi") && !OK(0b1e, NORMAL, file));
	set_fork(f, ":Test:Other", bytes, 0);
	ERR(0a1e, EDGE, 0x4c, 3, 0, OTHER_PATH);

	/* A map in memory, whose resource is there too */
	(void)foreign_fork(bytes);
	handle = block_with(f, "hi");
	iigs_write(bytes + 0xd0, 4, handle);
	memcpy(f->c.memory->ram + BUFFER, bytes + 0x90, size - 0x90);
	file = OK(0a1e, NORMAL, 3, BUFFER, 0);
	CHECK(OK(0e1e, NORMAL, TYPE, 1) == handle && !OK(1f1e, NORMAL, file));
	ERR(0f1e, EDGE, 0x4e, TYPE, 1);
	CHECK(!OK(181e, NORMAL, TYPE, 1) && !OK(0b1e, NORMAL, file) && holds(f, handle, "hi"));
	/* The low byte alone does not make a handle. */
	put(&f->c, BUFFER + 0x40, 4, 0x77);
	put(&f->c, BUFFER + 0x3a, 2, 0);
	file = OK(0a1e, NORMAL, 3, BUFFER, 0);
	ERR(0e1e, EDGE, 0x43, TYPE, 1);
	CHECK(!OK(0b1e, NORMAL, file));
	put(&f->c, BUFFER + 0x40, 4, 0x123456);
	ERR(0a1e, EDGE, 0x1e02, 3, BUFFER, 0);
	ERR(0a1e, EDGE, 0x1e02, 3, IIGS_RAM_SIZE - 8, 0);
	CHECK(!OK(051e, NORMAL) && OK(141e, NORMAL) == NONE && !OK(051e, EDGE) && !OK(011e, EDGE) && OK(141e, EDGE) == NONE);
	CHECK(OK(041e, EDGE) == 0x0101 && OK(061e, EDGE));
}

int main(int argc, char **argv)
{
	CHECK(argc == 3);
	struct fixture *f = start(argv[2]);
	if (!strcmp(argv[1], "calls")) {
		applications(f);
		files(f);
		resources(f);
		search(f);
		conversion(f);
		foreign_files(f);
		check_coverage(&f->c, 0x1e);
	} else {
		CHECK(!strcmp(argv[1], "random") && !OK(021e, NORMAL, f->m.id) && create_and_open(f, PATH));
		for (unsigned i = 0; i < 40; ++i)
			CHECK(!OK(0c1e, NORMAL, block_with(f, "text"), 0, TYPE, i + 1));
		random_calls(&f->c, 0x1e, 6);
	}
	finish(f);
	return 0;
}
