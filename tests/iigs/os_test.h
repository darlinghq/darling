// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// What the tests of the operating system calls share. Each call is made by a guest program, with a folder of the host as its volume.
#ifndef IIGS_OS_TEST_H
#define IIGS_OS_TEST_H

#include "iigs_os_internal.h"
#include "iigs_test.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#define CODE 0x020400u
#define BLOCK 0x030000u
#define INPUT 0x031000u
#define OUTPUT 0x033000u
#define SECOND 0x035000u
#define STACK 0x3000u

struct context {
	struct iigs_memory *memory;
	struct iigs_cpu cpu;
	struct iigs_dispatch dispatch;
	char root[4096];
	int dir;
	bool standard;
	bool may_stop; /* the calls that end a program are among those that run gets */
};

static inline struct context *start(const char *directory)
{
	struct context *ctx = calloc(1, sizeof(*ctx));
	CHECK(ctx);
	ctx->standard = true;
	ctx->memory = calloc(1, sizeof(*ctx->memory));
	CHECK(ctx->memory && (ctx->memory->ram = calloc(IIGS_RAM_SIZE, 1)));
	int length = snprintf(ctx->root, sizeof(ctx->root), "%s/volume-XXXXXX", directory);
	CHECK(length > 0 && (size_t)length < sizeof(ctx->root) && mkdtemp(ctx->root));
	ctx->dir = open(ctx->root, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	CHECK(ctx->dir >= 0);
	ctx->dispatch.os = iigs_os_create();
	CHECK(ctx->dispatch.os);
	CHECK(iigs_os_register_volume(ctx->dispatch.os, "Work", ctx->root, false) == 0);
	CHECK(iigs_os_set_program(ctx->dispatch.os, ":Work:Apps:Test") == 0);
	return ctx;
}

static inline void remove_fixture(int parent)
{
	int fd = openat(parent, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	CHECK(fd >= 0);
	DIR *dir = fdopendir(fd);
	CHECK(dir);
	struct dirent *entry;
	while ((entry = readdir(dir))) {
		const char *name = entry->d_name;
		if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0)
			continue;
		struct stat st;
		CHECK(fstatat(parent, name, &st, AT_SYMLINK_NOFOLLOW) == 0);
		if (S_ISDIR(st.st_mode)) {
			int child = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
			CHECK(child >= 0);
			remove_fixture(child);
			CHECK(close(child) == 0 && unlinkat(parent, name, AT_REMOVEDIR) == 0);
		} else {
			CHECK(unlinkat(parent, name, 0) == 0);
		}
	}
	CHECK(closedir(dir) == 0);
}

static inline void finish(struct context *ctx)
{
	iigs_os_destroy(ctx->dispatch.os);
	free(ctx->memory->ram);
	free(ctx->memory);
	remove_fixture(ctx->dir);
	CHECK(close(ctx->dir) == 0 && rmdir(ctx->root) == 0);
	free(ctx);
}

static inline void put(struct context *ctx, uint32_t address, unsigned width, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, width, value);
	CHECK(iigs_guest_write(ctx->memory, address, bytes, width));
}

static inline uint32_t get(struct context *ctx, uint32_t address, unsigned width)
{
	uint8_t bytes[4];
	CHECK(iigs_guest_read(ctx->memory, address, bytes, width));
	return iigs_read(bytes, width);
}

static inline void input(struct context *ctx, uint32_t address, const char *string)
{
	unsigned width = ctx->standard ? 2u : 1u;
	uint32_t length = (uint32_t)strlen(string);
	CHECK(length <= (ctx->standard ? UINT16_MAX : UINT8_MAX));
	put(ctx, address, width, length);
	CHECK(iigs_guest_write(ctx->memory, address + width, string, length));
}

static inline void expect_string(struct context *ctx, uint32_t address, const char *string)
{
	unsigned header = ctx->standard ? 4u : 1u;
	unsigned width = ctx->standard ? 2u : 1u;
	uint32_t length = (uint32_t)strlen(string);
	CHECK(get(ctx, address + header - width, width) == length);
	CHECK(!memcmp(ctx->memory->ram + address + header, string, length));
}

static inline uint32_t block(struct context *ctx, unsigned count)
{
	uint8_t clean[96] = {0};
	CHECK(iigs_guest_write(ctx->memory, BLOCK, clean, sizeof(clean)));
	if (ctx->standard)
		put(ctx, BLOCK, 2, count);
	put(ctx, OUTPUT, 2, 256);
	return BLOCK + (ctx->standard ? 2u : 0u);
}

static inline uint16_t invoke(struct context *ctx, unsigned selector, uint32_t parameter, bool stack)
{
	uint8_t direct[] = {0x22, 0xa8, 0, 0xe1, 0, 0, 0, 0, 0, 0, 0xdb};
	uint8_t stacked[] = {0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0x22, 0xb0, 0, 0xe1, 0xdb};
	if (stack) {
		iigs_write(stacked + 1, 2, parameter >> 16);
		iigs_write(stacked + 4, 2, parameter & 0xffffu);
		iigs_write(stacked + 7, 2, selector);
		CHECK(iigs_guest_write(ctx->memory, CODE, stacked, sizeof(stacked)));
	} else {
		iigs_write(direct + 4, 2, selector);
		iigs_write(direct + 6, 4, parameter);
		CHECK(iigs_guest_write(ctx->memory, CODE, direct, sizeof(direct)));
	}
	ctx->cpu = (struct iigs_cpu){.pc = (uint16_t)CODE, .pbr = CODE >> 16, .s = STACK,
		.memory = ctx->memory, .x = 0x5050, .y = 0x6080};
	iigs_dispatch_install(&ctx->dispatch, &ctx->cpu);
	enum iigs_stop stop = iigs_cpu_run(&ctx->cpu, 2000);
	CHECK(ctx->dispatch.result.number == selector && ctx->dispatch.result.call);
	if (ctx->may_stop && stop == IIGS_STOP_TRAP) {
		CHECK((selector & 0x1fff) == 0x29 || selector == 0x2003);
		CHECK(ctx->dispatch.result.stop == (selector == 0x2003 ? IIGS_DISPATCH_SHUTDOWN : IIGS_DISPATCH_QUIT));
		return ctx->dispatch.result.error;
	}
	CHECK(stop == IIGS_STOP_STP && ctx->dispatch.result.stop == IIGS_DISPATCH_NONE);
	CHECK(ctx->cpu.s == STACK && ctx->cpu.x == 0x5050 && ctx->cpu.y == 0x6080);
	CHECK(ctx->cpu.pc == (uint16_t)(CODE + (stack ? sizeof(stacked) : sizeof(direct))));
	CHECK(!!(ctx->cpu.p & IIGS_P_C) == (ctx->cpu.a != 0));
	CHECK(!!(ctx->cpu.p & IIGS_P_Z) == (ctx->cpu.a == 0));
	return ctx->cpu.a;
}

static inline uint16_t run(struct context *ctx, unsigned selector)
{
	return invoke(ctx, selector, BLOCK, false);
}

static inline uint16_t run_stack(struct context *ctx, unsigned selector)
{
	return invoke(ctx, selector, BLOCK, true);
}

/* A block whose first field is a reference number */
static inline uint32_t ref_block(struct context *ctx, unsigned count, uint32_t number)
{
	uint32_t pb = block(ctx, count);
	put(ctx, pb, 2, number);
	return pb;
}

/* Open a file and return the error; *number is 0 if there is one. fork is that of the GS/OS call. */
static inline uint16_t open_path(struct context *ctx, const char *path, unsigned access, unsigned fork, uint32_t *number)
{
	uint32_t pb = block(ctx, 15);
	input(ctx, INPUT, path);
	put(ctx, pb + 2, 4, INPUT);
	if (ctx->standard) {
		put(ctx, pb + 6, 2, access);
		put(ctx, pb + 8, 2, fork);
	}
	uint16_t error = run(ctx, ctx->standard ? 0x2010 : 0x0010);
	*number = get(ctx, pb, 2);
	return error;
}

static inline void host_file(struct context *ctx, const char *name, const char *contents)
{
	int fd = openat(ctx->dir, name, O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_EXCL | O_CREAT, 0644);
	CHECK(fd >= 0);
	size_t length = strlen(contents);
	CHECK(write(fd, contents, length) == (ssize_t)length && close(fd) == 0);
}

static inline bool exists(struct context *ctx, const char *name)
{
	struct stat st;
	return fstatat(ctx->dir, name, &st, AT_SYMLINK_NOFOLLOW) == 0;
}

/* A file outside of the volume, and links to it in the volume: whatever the guest does, it stays as it is. */
struct outside {
	char directory[4096], file[4096];
	int fd;
	struct stat before;
};

static inline void outside_start(struct outside *outside, const char *directory)
{
	int length = snprintf(outside->directory, sizeof(outside->directory), "%s/outside-XXXXXX", directory);
	CHECK(length > 0 && (size_t)length < sizeof(outside->directory));
	CHECK(mkdtemp(outside->directory));
	length = snprintf(outside->file, sizeof(outside->file), "%s/Guard", outside->directory);
	CHECK(length > 0 && (size_t)length < sizeof(outside->file));
	outside->fd = open(outside->directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
	CHECK(outside->fd >= 0);
	int sentinel = openat(outside->fd, "Guard", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
	CHECK(sentinel >= 0 && write(sentinel, "outside", 7) == 7);
	struct timespec times[2] = {{.tv_sec = 1}, {.tv_sec = 2}};
	CHECK(futimens(sentinel, times) == 0 && close(sentinel) == 0);
}

static inline void outside_snapshot(struct outside *outside)
{
	CHECK(fstatat(outside->fd, "Guard", &outside->before, AT_SYMLINK_NOFOLLOW) == 0);
}

static inline struct timespec os_test_atim(const struct stat *st)
{
#ifdef __APPLE__
	return st->st_atimespec;
#else
	return st->st_atim;
#endif
}

static inline struct timespec os_test_mtim(const struct stat *st)
{
#ifdef __APPLE__
	return st->st_mtimespec;
#else
	return st->st_mtim;
#endif
}

static inline struct timespec os_test_ctim(const struct stat *st)
{
#ifdef __APPLE__
	return st->st_ctimespec;
#else
	return st->st_ctim;
#endif
}

static inline void outside_finish(const struct outside *outside)
{
	struct stat after;
	const struct stat *before = &outside->before;
	CHECK(fstatat(outside->fd, "Guard", &after, AT_SYMLINK_NOFOLLOW) == 0);
	CHECK(after.st_ino == before->st_ino && after.st_size == before->st_size && after.st_mode == before->st_mode);
	struct timespec before_atim = os_test_atim(before), after_atim = os_test_atim(&after);
	struct timespec before_mtim = os_test_mtim(before), after_mtim = os_test_mtim(&after);
	CHECK(after_atim.tv_sec == before_atim.tv_sec && after_atim.tv_nsec == before_atim.tv_nsec);
	CHECK(after_mtim.tv_sec == before_mtim.tv_sec && after_mtim.tv_nsec == before_mtim.tv_nsec);
	int reader = openat(outside->fd, "Guard", O_RDONLY | O_NOFOLLOW);
	char contents[8] = {0};
	CHECK(reader >= 0 && read(reader, contents, sizeof(contents)) == 7 && close(reader) == 0);
	CHECK(!strcmp(contents, "outside"));
	int copy = openat(outside->fd, ".", O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
	CHECK(copy >= 0);
	DIR *listing = fdopendir(copy);
	CHECK(listing);
	unsigned entries = 0;
	struct dirent *entry;
	while ((entry = readdir(listing))) {
		if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
			continue;
		CHECK(!strcmp(entry->d_name, "Guard"));
		++entries;
	}
	CHECK(entries == 1 && closedir(listing) == 0);
	CHECK(unlinkat(outside->fd, "Guard", 0) == 0);
	CHECK(close(outside->fd) == 0 && rmdir(outside->directory) == 0);
}

#endif
