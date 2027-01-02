// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The operating system calls that work with open files and devices, and those that end a program

#include "os_test.h"

static void host_contents(struct context *ctx, const char *name, const void *bytes, size_t size)
{
	uint8_t found[64];
	int fd = openat(ctx->dir, name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
	CHECK(fd >= 0 && size < sizeof(found));
	CHECK(read(fd, found, sizeof(found)) == (ssize_t)size && !memcmp(found, bytes, size) && close(fd) == 0);
}

static uint32_t opened(struct context *ctx, const char *path, unsigned access, unsigned fork)
{
	uint32_t number;
	CHECK(open_path(ctx, path, access, fork, &number) == 0 && number);
	return number;
}

static unsigned class_of(const struct context *ctx)
{
	return ctx->standard ? 0x2000 : 0;
}

static uint16_t close_number(struct context *ctx, uint32_t number)
{
	(void)ref_block(ctx, 1, number);
	return run(ctx, class_of(ctx) | 0x14);
}

static uint16_t read_bytes(struct context *ctx, uint32_t number, uint32_t count, uint32_t *done)
{
	uint32_t pb = ref_block(ctx, 4, number);
	put(ctx, pb + 2, 4, OUTPUT);
	put(ctx, pb + 6, 4, count);
	put(ctx, pb + 10, 4, 0x55);
	uint16_t error = run(ctx, class_of(ctx) | 0x12);
	*done = get(ctx, pb + 10, 4);
	return error;
}

static void expect_read(struct context *ctx, uint32_t number, uint32_t count, const char *bytes)
{
	uint32_t done, size = (uint32_t)strlen(bytes);
	memset(ctx->memory->ram + OUTPUT, 0xaa, count < 256 ? count + 1 : 256);
	CHECK(read_bytes(ctx, number, count, &done) == 0 && done == size);
	CHECK(!memcmp(ctx->memory->ram + OUTPUT, bytes, size) && ctx->memory->ram[OUTPUT + size] == 0xaa);
}

static uint16_t write_bytes(struct context *ctx, uint32_t number, const char *bytes)
{
	uint32_t pb = ref_block(ctx, 4, number), size = (uint32_t)strlen(bytes);
	CHECK(iigs_guest_write(ctx->memory, SECOND, bytes, size));
	put(ctx, pb + 2, 4, SECOND);
	put(ctx, pb + 6, 4, size);
	uint16_t error = run(ctx, class_of(ctx) | 0x13);
	CHECK(get(ctx, pb + 10, 4) == (error ? 0 : size));
	return error;
}

/* GetMark and GetEOF */
static uint32_t where(struct context *ctx, uint32_t number, unsigned operation)
{
	uint32_t pb = ref_block(ctx, 2, number);
	CHECK(run(ctx, class_of(ctx) | operation) == 0);
	return get(ctx, pb + 2, 4);
}

/* SetMark and SetEOF */
static uint16_t set_position(struct context *ctx, uint32_t number, unsigned operation, unsigned base, uint32_t displacement)
{
	uint32_t pb = ref_block(ctx, 3, number);
	if (ctx->standard)
		put(ctx, pb + 2, 2, base);
	put(ctx, pb + (ctx->standard ? 4 : 2), 4, displacement);
	return run(ctx, class_of(ctx) | operation);
}

static void transfer(struct context *ctx)
{
	uint32_t done;
	host_file(ctx, "Data", "one\rtwo\nthree");
	for (unsigned standard = 0; standard < 2; ++standard) {
		ctx->standard = standard;
		uint32_t number = opened(ctx, "/work/data", 3, 0);
		/* A count for all of the file needs no memory behind the end of it. */
		expect_read(ctx, number, 0xffffff, "one\rtwo\nthree");
		CHECK(read_bytes(ctx, number, 1, &done) == 0x4c && done == 0);
		CHECK(read_bytes(ctx, number, 0, &done) == 0 && done == 0);
		CHECK(read_bytes(ctx, number, 0x1000000, &done) == 0x53 && done == 0);
		CHECK(set_position(ctx, number, 0x16, 0, 4) == 0 && where(ctx, number, 0x17) == 4);
		expect_read(ctx, number, 3, "two");

		/* Lines that end in a carriage return, or in either character after the mask */
		uint32_t pb = ref_block(ctx, 4, number);
		put(ctx, pb + 2, 2, 0x7f);
		put(ctx, pb + 4, 2, standard ? 2 : 0x550d);
		if (standard)
			put(ctx, pb + 6, 4, SECOND);
		put(ctx, SECOND, 2, 0x0a0d);
		CHECK(run(ctx, class_of(ctx) | 0x11) == 0);
		CHECK(set_position(ctx, number, 0x16, 0, 0) == 0);
		expect_read(ctx, number, 100, "one\r");
		expect_read(ctx, number, 2, "tw");
		expect_read(ctx, number, 100, standard ? "o\n" : "o\nthree");
		pb = ref_block(ctx, 4, number);
		CHECK(run(ctx, class_of(ctx) | 0x11) == 0 && set_position(ctx, number, 0x16, 0, 0) == 0);
		expect_read(ctx, number, 5, "one\rt");
		if (standard) {
			pb = ref_block(ctx, 4, number);
			put(ctx, pb + 2, 2, 0xff);
			put(ctx, pb + 6, 4, SECOND);
			CHECK(run(ctx, 0x2011) == 0x53);
			put(ctx, pb + 4, 2, 257);
			CHECK(run(ctx, 0x2011) == 0x53);
		}
		CHECK(close_number(ctx, number) == 0 && close_number(ctx, number) == 0x43);
		CHECK(read_bytes(ctx, number, 1, &done) == 0x43);
	}

	/* What the guest writes is in the file of the host at once. */
	uint32_t number = opened(ctx, ":Work:Data", 3, 0);
	CHECK(set_position(ctx, number, 0x16, 0, 4) == 0 && write_bytes(ctx, number, "TWO") == 0);
	host_contents(ctx, "Data", "one\rTWO\nthree", 13);
	CHECK(set_position(ctx, number, 0x16, 1, 0) == 0 && write_bytes(ctx, number, "!") == 0 && where(ctx, number, 0x19) == 14);
	CHECK(write_bytes(ctx, number, "") == 0);
	/* Memory that is not there, and one that is only for reading */
	uint32_t pb = ref_block(ctx, 4, number);
	put(ctx, pb + 2, 4, IIGS_RAM_SIZE - 1);
	put(ctx, pb + 6, 4, 2);
	CHECK(run(ctx, 0x2013) == 0x53);
	CHECK(set_position(ctx, number, 0x16, 0, 0) == 0);
	ctx->memory->page[0x700] = IIGS_PAGE_READONLY;
	pb = ref_block(ctx, 4, number);
	put(ctx, pb + 2, 4, 0x070000);
	put(ctx, pb + 6, 4, 1);
	CHECK(run(ctx, 0x2012) == 0x53 && get(ctx, pb + 10, 4) == 0 && where(ctx, number, 0x17) == 0);
	ctx->memory->page[0x700] = 0;
	/* The highest byte of the address of a buffer means nothing. */
	pb = ref_block(ctx, 4, number);
	put(ctx, pb + 2, 4, 0x80000000 | OUTPUT);
	put(ctx, pb + 6, 4, 3);
	CHECK(run(ctx, 0x2012) == 0 && !memcmp(ctx->memory->ram + OUTPUT, "one", 3));
	CHECK(close_number(ctx, number) == 0);
	CHECK(!exists(ctx, "._Data"));

	/* More than one piece of what is read at a time */
	number = opened(ctx, ":Work:Data", 3, 0);
	CHECK(set_position(ctx, number, 0x18, 0, 40000) == 0);
	for (unsigned i = 0; i < 40000; ++i)
		ctx->memory->ram[0x40000 + i] = (uint8_t)(i * 7 + (i >> 8));
	for (unsigned op = 0x13; op >= 0x12; --op) {
		CHECK(set_position(ctx, number, 0x16, 0, 0) == 0);
		pb = ref_block(ctx, 5, number);
		put(ctx, pb + 2, 4, op == 0x13 ? 0x40000 : 0x50000);
		put(ctx, pb + 6, 4, 40000);
		put(ctx, pb + 14, 2, 1);
		CHECK(run(ctx, 0x2000 | op) == 0 && get(ctx, pb + 10, 4) == 40000);
	}
	CHECK(!memcmp(ctx->memory->ram + 0x40000, ctx->memory->ram + 0x50000, 40000));
}

static void positions(struct context *ctx)
{
	host_file(ctx, "Data", "0123456789");
	uint32_t number = opened(ctx, ":Work:Data", 3, 0);
	static const struct { unsigned operation, base; uint32_t displacement; uint16_t error; uint32_t mark, eof; } steps[] = {
		{0x16, 0, 4, 0, 4, 10}, {0x16, 1, 3, 0, 7, 10}, {0x16, 2, 2, 0, 9, 10}, {0x16, 3, 4, 0, 5, 10}, {0x16, 0, 10, 0, 10, 10},
		{0x16, 0, 11, 0x4d, 10, 10}, {0x16, 2, 1, 0x4d, 10, 10}, {0x16, 3, 11, 0x4d, 10, 10}, {0x16, 1, 11, 0x4d, 10, 10},
		{0x16, 4, 0, 0x53, 10, 10}, {0x16, 0, 6, 0, 6, 10},
		{0x18, 0, 8, 0, 6, 8}, {0x18, 1, 1, 0, 6, 7}, {0x18, 2, 6, 0, 6, 12}, {0x18, 3, 0, 0, 6, 6}, {0x18, 3, 1, 0x4d, 6, 6},
		{0x18, 0, 5, 0x4d, 6, 6}, {0x18, 0, 0x1000000, 0x4d, 6, 6}, {0x18, 4, 0, 0x53, 6, 6}, {0x18, 0, 0xffffff, 0, 6, 0xffffff},
		{0x16, 0, 0xffffff, 0, 0xffffff, 0xffffff},
	};
	for (unsigned i = 0; i < sizeof(steps) / sizeof(*steps); ++i) {
		uint16_t error = set_position(ctx, number, steps[i].operation, steps[i].base, steps[i].displacement);
		if (error != steps[i].error || where(ctx, number, 0x17) != steps[i].mark || where(ctx, number, 0x19) != steps[i].eof) {
			fprintf(stderr, "step %u: error $%02X\n", i, error);
			exit(1);
		}
	}
	/* A ProDOS file has no more than 16 MB. */
	CHECK(write_bytes(ctx, number, "x") == 0x4d);
	ctx->standard = false;
	CHECK(set_position(ctx, number, 0x18, 0, 0xffffff) == 0 && set_position(ctx, number, 0x16, 0, 7) == 0);
	CHECK(set_position(ctx, number, 0x18, 0, 7) == 0 && where(ctx, number, 0x17) == 7 && where(ctx, number, 0x19) == 7);
	CHECK(close_number(ctx, number) == 0);
	host_contents(ctx, "Data", "012345\0", 7);

	ctx->standard = true;
	number = opened(ctx, ":Work:Data", 1, 0);
	CHECK(set_position(ctx, number, 0x18, 0, 9) == 0x4e && write_bytes(ctx, number, "x") == 0x4e);
	number = opened(ctx, ":Work", 0, 0);
	uint32_t done;
	CHECK(set_position(ctx, number, 0x16, 0, 0) == 0x4b && read_bytes(ctx, number, 1, &done) == 0x4e);
}

static uint16_t name_call(struct context *ctx, unsigned number, const char *path, const char *next)
{
	uint32_t pb = block(ctx, next ? 2 : 1);
	input(ctx, INPUT, path);
	put(ctx, pb, 4, INPUT);
	if (next) {
		input(ctx, SECOND, next);
		put(ctx, pb + 4, 4, SECOND);
	}
	return run(ctx, number);
}

static void access_rules(struct context *ctx)
{
	uint32_t first, second, number;
	host_file(ctx, "File", "file");
	CHECK(open_path(ctx, ":Work:Missing", 1, 0, &number) == 0x46);
	CHECK(open_path(ctx, ":Work:File", 4, 0, &number) == 0x53 && open_path(ctx, ":Work:File", 1, 2, &number) == 0x53);
	CHECK(open_path(ctx, ":Work:File", 1, 1, &number) == 0x63);
	CHECK(open_path(ctx, ":Work", 2, 0, &number) == 0x4e);

	/* What the second of two gets after the first: GS/OS Reference, table 4-1, and appendix A, OPEN. standard, access */
	static const struct { bool standard; unsigned access; } ways[] = {{true, 0}, {true, 1}, {true, 2}, {true, 3}, {false, 0}};
	static const uint16_t second_error[5][5] = {
		{0x4e, 0x50, 0x50, 0x50, 0x4e}, {0x4e, 0, 0x50, 0x50, 0}, {0x4e, 0x50, 0x50, 0x50, 0x4e}, {0x4e, 0x50, 0x50, 0x50, 0x4e},
		{0x4e, 0x50, 0x50, 0x50, 0},
	};
	for (unsigned i = 0; i < 5; ++i) {
		for (unsigned j = 0; j < 5; ++j) {
			ctx->standard = ways[i].standard;
			CHECK(open_path(ctx, "/Work/File", ways[i].access, 0, &first) == 0);
			ctx->standard = ways[j].standard;
			uint16_t error = open_path(ctx, "/Work/File", ways[j].access, 0, &second);
			if (error != second_error[i][j]) {
				fprintf(stderr, "%u, then %u: error $%02X\n", i, j, error);
				exit(1);
			}
			/* An open file cannot be deleted or renamed. */
			CHECK(name_call(ctx, class_of(ctx) | 2, "/Work/File", NULL) == 0x50);
			CHECK(name_call(ctx, class_of(ctx) | 4, "/Work/File", "/Work/New") == 0x50);
			CHECK(close_number(ctx, 0) == 0 && close_number(ctx, first) == 0x43);
		}
	}

	/* The access word of the file, and a volume that is only for reading */
	ctx->standard = true;
	uint32_t pb = block(ctx, 2);
	input(ctx, INPUT, ":Work:File");
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xc1);
	CHECK(run(ctx, 0x2005) == 0);
	CHECK(open_path(ctx, ":Work:File", 2, 0, &number) == 0x4e && open_path(ctx, ":Work:File", 0, 0, &number) == 0);
	CHECK(write_bytes(ctx, number, "x") == 0x4e && close_number(ctx, number) == 0);
	host_file(ctx, "Free", "free");
	CHECK(iigs_os_register_volume(ctx->dispatch.os, "Locked", ctx->root, true) == 0);
	CHECK(open_path(ctx, ":Locked:Free", 3, 0, &number) == 0x2b && open_path(ctx, ":Locked:Free", 0, 0, &number) == 0);
	CHECK(write_bytes(ctx, number, "x") == 0x4e && close_number(ctx, number) == 0);

	/* The permissions of the host; they do not stop root. */
	if (geteuid() != 0) {
		CHECK(fchmodat(ctx->dir, "Free", 0444, 0) == 0);
		CHECK(open_path(ctx, ":Work:Free", 3, 0, &number) == 0x4e && open_path(ctx, ":Work:Free", 0, 0, &number) == 0);
		expect_read(ctx, number, 9, "free");
	}

	/* The third field of the ProDOS 16 call may have anything. */
	ctx->standard = false;
	(void)block(ctx, 0);
	input(ctx, INPUT, "/Work/File");
	put(ctx, BLOCK + 2, 4, INPUT);
	put(ctx, BLOCK + 6, 4, 0x02ccaf40);
	CHECK(run(ctx, 0x0010) == 0);

	/* As many files as there are numbers */
	ctx->standard = true;
	CHECK(close_number(ctx, 0) == 0);
	for (unsigned i = 0; i < OS_FILES; ++i)
		CHECK(opened(ctx, ":Work:File", 1, 0) == i + 1);
	CHECK(open_path(ctx, ":Work:File", 1, 0, &number) == 0x54);
	CHECK(close_number(ctx, 7) == 0 && opened(ctx, ":Work:File", 1, 0) == 7);
}

static void information(struct context *ctx)
{
	host_file(ctx, "Text,040123", "0123456789");
	struct timespec times[2] = {{.tv_sec = 1}, {.tv_sec = 946782245}};
	CHECK(utimensat(ctx->dir, "Text,040123", times, 0) == 0);
	(void)opened(ctx, ":Work:TEXT", 1, 0);
	uint32_t pb = BLOCK + 2;
	CHECK(get(ctx, pb + 10, 2) == 0xe3 && get(ctx, pb + 12, 2) == 4 && get(ctx, pb + 14, 4) == 0x123 && get(ctx, pb + 18, 2) == 1);
	/* 2 January 2000, a Sunday, 3:04:05 */
	static const uint8_t date[8] = {5, 4, 3, 100, 1, 0, 0, 1};
	CHECK(!memcmp(ctx->memory->ram + pb + 28, date, 8));
	CHECK(get(ctx, pb + 40, 4) == 10 && get(ctx, pb + 44, 4) >= 1 && get(ctx, pb + 48, 4) == 0 && get(ctx, pb + 52, 4) == 0);
	(void)opened(ctx, ":Work", 1, 0);
	CHECK(get(ctx, pb + 12, 2) == 0x0f && get(ctx, pb + 18, 2) == 0x0d);
	/* An option list that is too small: nothing is opened. */
	input(ctx, INPUT, ":Work:Text");
	pb = block(ctx, 11);
	put(ctx, pb + 2, 4, INPUT);
	put(ctx, pb + 6, 2, 1);
	put(ctx, pb + 36, 4, SECOND);
	put(ctx, SECOND, 2, 3);
	CHECK(run(ctx, 0x2010) == 0x53 && close_number(ctx, 3) == 0x43);
}

static void levels(struct context *ctx)
{
	host_file(ctx, "File", "file");
	uint32_t pb = block(ctx, 1);
	CHECK(run(ctx, 0x201b) == 0 && get(ctx, pb, 2) == 0);
	uint32_t low = opened(ctx, ":Work:File", 1, 0);
	(void)ref_block(ctx, 1, 7);
	CHECK(run(ctx, 0x201a) == 0);
	uint32_t high = opened(ctx, ":Work:File", 1, 0);
	pb = block(ctx, 1);
	CHECK(run(ctx, 0x201b) == 0 && get(ctx, pb, 2) == 7);
	(void)ref_block(ctx, 1, 256);
	CHECK(run(ctx, 0x201a) == 0x59);
	/* At level 7 the file of level 0 stays open. */
	CHECK(close_number(ctx, 0) == 0 && close_number(ctx, high) == 0x43 && where(ctx, low, 0x17) == 0);

	/* A file of an internal level is closed only by its number. */
	(void)ref_block(ctx, 2, 0x80);
	CHECK(run(ctx, 0x201a) == 0);
	high = opened(ctx, ":Work:File", 1, 0);
	pb = block(ctx, 2);
	put(ctx, pb + 2, 2, 1);
	CHECK(run(ctx, 0x201b) == 0x59 && run(ctx, 0x201a) == 0x59);
	(void)ref_block(ctx, 2, 0);
	CHECK(run(ctx, 0x201a) == 0);
	CHECK(close_number(ctx, 0) == 0 && close_number(ctx, low) == 0x43 && close_number(ctx, high) == 0);
	ctx->standard = false;
	(void)ref_block(ctx, 1, 3);
	pb = BLOCK;
	CHECK(run(ctx, 0x001a) == 0);
	put(ctx, pb, 2, 0);
	CHECK(run(ctx, 0x001b) == 0 && get(ctx, pb, 2) == 3);
}

static void references(struct context *ctx)
{
	host_file(ctx, "File", "file");
	CHECK(iigs_os_set_prefix(ctx->dispatch.os, 10, ":Work:File") == 0);
	uint32_t pb = ref_block(ctx, 2, 10);
	CHECK(run(ctx, 0x2037) == 0x60);
	CHECK(iigs_os_set_prefix(ctx->dispatch.os, 11, ":Work") == 0);
	uint32_t folder = opened(ctx, "11:", 1, 0), file = opened(ctx, ":Work:File", 1, 0), other = opened(ctx, ":Work:File", 1, 0);
	pb = ref_block(ctx, 2, 11);
	CHECK(run(ctx, 0x2037) == 0 && get(ctx, pb + 2, 2) == folder);
	put(ctx, pb, 2, 13);
	CHECK(run(ctx, 0x2037) == 0x60);
	CHECK(close_number(ctx, folder) == 0);
	(void)ref_block(ctx, 2, 11);
	CHECK(run(ctx, 0x2037) == 0x60);

	input(ctx, INPUT, "*:file");
	pb = block(ctx, 3);
	put(ctx, pb, 4, INPUT);
	CHECK(run(ctx, 0x2038) == 0 && get(ctx, pb + 4, 2) == file && get(ctx, pb + 6, 2) == 1);
	pb = block(ctx, 6);
	put(ctx, pb, 4, INPUT);
	CHECK(run(ctx, 0x2038) == 0 && get(ctx, pb + 4, 2) == 2);
	put(ctx, pb + 12, 2, 2);
	CHECK(run(ctx, 0x2038) == 0 && get(ctx, pb + 4, 2) == other);
	put(ctx, pb + 12, 2, 3);
	CHECK(run(ctx, 0x2038) == 0x60);
	put(ctx, pb + 12, 2, 1);
	put(ctx, pb + 10, 2, 1);
	CHECK(run(ctx, 0x2038) == 0x60);
	put(ctx, pb + 10, 2, 0);
	put(ctx, pb + 8, 2, 1);
	CHECK(run(ctx, 0x2038) == 0x60);
	input(ctx, INPUT, ".D1:File");
	CHECK(run(ctx, 0x2038) == 0x40);

	pb = ref_block(ctx, 3, file);
	put(ctx, pb + 4, 4, OUTPUT);
	CHECK(run(ctx, 0x2039) == 0 && get(ctx, pb + 2, 2) == 1);
	expect_string(ctx, OUTPUT, ":Work:File");
	put(ctx, pb, 2, 99);
	CHECK(run(ctx, 0x2039) == 0x43);
}

static void fork_contents(struct context *ctx, const char *path, const char *bytes)
{
	uint32_t number = opened(ctx, path, 1, 1);
	CHECK(where(ctx, number, 0x19) == strlen(bytes));
	expect_read(ctx, number, 100, bytes);
	CHECK(close_number(ctx, number) == 0);
}

static void resources(struct context *ctx)
{
	/* An extended file whose fork is empty */
	uint32_t pb = block(ctx, 5), done;
	input(ctx, INPUT, ":Work:Forked");
	put(ctx, pb, 4, INPUT);
	put(ctx, pb + 4, 2, 0xc3);
	put(ctx, pb + 6, 2, 0xb3);
	put(ctx, pb + 12, 2, 5);
	CHECK(run(ctx, 0x2001) == 0);
	uint32_t data = opened(ctx, ":Work:Forked", 3, 0), fork = opened(ctx, ":Work:Forked", 3, 1), number;
	CHECK(open_path(ctx, ":Work:Forked", 1, 1, &number) == 0x50);
	CHECK(read_bytes(ctx, fork, 1, &done) == 0x4c);
	CHECK(write_bytes(ctx, fork, "resources") == 0 && write_bytes(ctx, data, "data") == 0);
	CHECK(set_position(ctx, fork, 0x18, 0, 12) == 0 && set_position(ctx, fork, 0x16, 0, 2) == 0 && write_bytes(ctx, fork, "S") == 0);
	/* Flush gives it to the host, with the file still open. */
	struct os_location location;
	struct os_metadata metadata;
	for (unsigned kind = 0; kind < 2; ++kind) {
		pb = ref_block(ctx, 2, kind ? 0 : fork);
		put(ctx, pb + 2, 2, kind ? 0x8000 : 0);
		CHECK(run(ctx, 0x2015) == 0);
		CHECK(os_resolve(ctx->dispatch.os, ":Work:Forked", &location) == 0);
		CHECK(os_metadata_read(&location, &metadata, NULL) == 0 && metadata.resource && metadata.resource_eof == (kind ? 13 : 12));
		CHECK(close(location.parent) == 0);
		CHECK(set_position(ctx, fork, 0x18, 0, 13) == 0);
	}
	pb = ref_block(ctx, 2, fork);
	put(ctx, pb + 2, 2, 1);
	CHECK(run(ctx, 0x2015) == 0x53);
	(void)ref_block(ctx, 2, 99);
	CHECK(run(ctx, 0x2015) == 0x43);
	CHECK(set_position(ctx, fork, 0x16, 0, 9) == 0 && set_position(ctx, fork, 0x18, 0, 9) == 0);
	CHECK(close_number(ctx, 0) == 0);
	fork_contents(ctx, ":Work:Forked", "reSources");
	host_contents(ctx, "Forked", "data", 4);

	/* Reading changes nothing. */
	struct stat before, after;
	CHECK(fstatat(ctx->dir, "Forked", &before, 0) == 0);
	fork = opened(ctx, ":Work:Forked", 0, 1);
	CHECK(close_number(ctx, fork) == 0 && fstatat(ctx->dir, "Forked", &after, 0) == 0);
	struct timespec before_ctim = os_test_ctim(&before), after_ctim = os_test_ctim(&after);
	CHECK(before_ctim.tv_sec == after_ctim.tv_sec && before_ctim.tv_nsec == after_ctim.tv_nsec);

	/* The fork that it had before is there while it is written to. */
	fork = opened(ctx, ":Work:Forked", 3, 1);
	CHECK(set_position(ctx, fork, 0x16, 1, 0) == 0 && write_bytes(ctx, fork, "+") == 0 && close_number(ctx, fork) == 0);
	fork_contents(ctx, ":Work:Forked", "reSources+");

	/* Close also closes a file that cannot take its fork, and says so. */
	fork = opened(ctx, ":Work:Forked", 3, 1);
	CHECK(write_bytes(ctx, fork, "lost") == 0 && unlinkat(ctx->dir, "Forked", 0) == 0);
	CHECK(close_number(ctx, fork) == 0x4e && close_number(ctx, fork) == 0x43);
}

static void backup(struct context *ctx)
{
	host_file(ctx, "File", "file");
	CHECK(name_call(ctx, 0x200b, ":Work:File", NULL) == 0);
	uint32_t number = opened(ctx, ":Work:File", 3, 0);
	CHECK(get(ctx, BLOCK + 2 + 10, 2) == 0xc3);
	/* The file changes, so it needs a new backup. A date that is set before it is closed stays. */
	CHECK(write_bytes(ctx, number, "x") == 0);
	struct timespec times[2] = {{.tv_sec = 1}, {.tv_sec = 946684800}};
	CHECK(utimensat(ctx->dir, "File", times, 0) == 0 && close_number(ctx, number) == 0);
	number = opened(ctx, ":Work:File", 1, 0);
	struct stat st;
	CHECK(get(ctx, BLOCK + 2 + 10, 2) == 0xe3 && fstatat(ctx->dir, "File", &st, 0) == 0 && st.st_mtime == 946684800);
}

static uint16_t entry(struct context *ctx, uint32_t number, unsigned base, unsigned displacement)
{
	uint32_t pb = ref_block(ctx, 17, number);
	put(ctx, pb + 4, 2, base);
	put(ctx, pb + 6, 2, displacement);
	put(ctx, pb + 8, 4, OUTPUT);
	return run(ctx, class_of(ctx) | 0x1c);
}

static void directory(struct context *ctx)
{
	static const char *const names[] = {"Apple,b3db03", "Letter", "Map", "Zebra"};
	for (unsigned i = 0; i < 4; ++i)
		host_file(ctx, names[i], names[i]);
	host_file(ctx, "._Other", "");
	CHECK(symlinkat("Map", ctx->dir, "Link") == 0 && mkdirat(ctx->dir, "Folder", 0755) == 0);
	uint32_t number = opened(ctx, ":Work", 1, 0), pb = BLOCK + 2;
	CHECK(entry(ctx, number, 0, 0) == 0 && get(ctx, pb + 12, 2) == 5);
	char found[5][32];
	unsigned seen = 0;
	for (unsigned i = 0; i < 5; ++i) {
		CHECK(entry(ctx, number, 1, 1) == 0 && get(ctx, pb + 12, 2) == i + 1 && get(ctx, pb + 46, 2) == 1);
		uint32_t length = get(ctx, OUTPUT + 2, 2);
		CHECK(length < 32);
		memcpy(found[i], ctx->memory->ram + OUTPUT + 4, length);
		found[i][length] = 0;
		bool folder = !strcmp(found[i], "Folder"), typed = !strcmp(found[i], "Apple");
		CHECK(get(ctx, pb + 14, 2) == (folder ? 0x0f : typed ? 0xb3 : 0) && get(ctx, pb + 42, 4) == (typed ? 0xdb03 : 0));
		CHECK(folder || get(ctx, pb + 16, 4) == (typed ? 12 : length));
		CHECK(get(ctx, pb + 2, 2) == 0 && get(ctx, pb + 40, 2) == 0xe3);
		seen |= folder ? 16 : 1u << (found[i][0] == 'A' ? 0 : found[i][0] == 'L' ? 1 : found[i][0] == 'M' ? 2 : 3);
	}
	CHECK(seen == 31);
	CHECK(entry(ctx, number, 1, 1) == 0x61 && entry(ctx, number, 1, 1) == 0x61);
	/* Any entry by its number, the same one again, and steps back */
	static const struct { unsigned base, displacement, index; } steps[] = {{0, 4, 4}, {1, 0, 4}, {2, 2, 2}, {2, 1, 1}, {1, 3, 4}, {0, 5, 5}, {0, 1, 1}};
	for (unsigned i = 0; i < 7; ++i) {
		CHECK(entry(ctx, number, steps[i].base, steps[i].displacement) == 0 && get(ctx, pb + 12, 2) == steps[i].index);
		expect_string(ctx, OUTPUT, found[steps[i].index - 1]);
	}
	CHECK(entry(ctx, number, 2, 1) == 0x61 && entry(ctx, number, 0, 6) == 0x61 && entry(ctx, number, 3, 1) == 0x53);

	/* The beginning of a name that has no room, and its length, and the call goes on from there. The same in the ProDOS 16 call */
	for (unsigned standard = 0; standard < 2; ++standard) {
		ctx->standard = standard;
		pb = standard ? BLOCK + 2 : BLOCK;
		(void)ref_block(ctx, 14, number);
		put(ctx, pb + 6, 2, 2);
		put(ctx, pb + 8, 4, OUTPUT);
		put(ctx, OUTPUT, 2, 6);
		memset(ctx->memory->ram + OUTPUT + 4, 0xaa, 4);
		CHECK(run(ctx, class_of(ctx) | 0x1c) == 0x4f && get(ctx, OUTPUT + 2, 2) == strlen(found[1]));
		CHECK(!memcmp(ctx->memory->ram + OUTPUT + 4, found[1], 2) && ctx->memory->ram[OUTPUT + 6] == 0xaa);
		CHECK(entry(ctx, number, 1, 1) == 0 && get(ctx, pb + 12, 2) == 3);
		CHECK(!memcmp(ctx->memory->ram + OUTPUT + 4, found[2], strlen(found[2])));
	}

	/* A program that deletes what it finds gets to see everything. */
	CHECK(entry(ctx, number, 0, 0) == 0);
	for (unsigned i = 0; i < 5; ++i) {
		CHECK(entry(ctx, number, 1, 1) == 0);
		char path[256];
		(void)snprintf(path, sizeof(path), ":Work:%s", found[i]);
		expect_string(ctx, OUTPUT, found[i]);
		CHECK(name_call(ctx, 0x2002, path, NULL) == 0);
	}
	CHECK(entry(ctx, number, 1, 1) == 0x61 && entry(ctx, number, 0, 0) == 0 && get(ctx, pb + 12, 2) == 0);

	host_file(ctx, "File", "");
	uint32_t file = opened(ctx, ":Work:File", 1, 0);
	CHECK(entry(ctx, file, 1, 1) == 0x4b && entry(ctx, 99, 1, 1) == 0x43);
}

static void file_system(struct context *ctx)
{
	uint32_t pb = ref_block(ctx, 8, 1);
	put(ctx, pb + 4, 4, OUTPUT);
	CHECK(run(ctx, 0x202b) == 0 && get(ctx, pb + 2, 2) == 1 && get(ctx, pb + 12, 2) == 512);
	CHECK(get(ctx, pb + 14, 4) == 65535 && get(ctx, pb + 18, 4) == 0xffffff);
	expect_string(ctx, OUTPUT, "ProDOS");
	put(ctx, pb, 2, 2);
	CHECK(run(ctx, 0x202b) == 0x53);

	/* FSTSpecific: which folders get a new date */
	CHECK(mkdirat(ctx->dir, "Outer", 0755) == 0 && mkdirat(ctx->dir, "Outer/Inner", 0755) == 0);
	static const char *const folders[] = {".", "Outer", "Outer/Inner"};
	pb = ref_block(ctx, 3, 1);
	put(ctx, pb + 2, 2, 0x8001);
	CHECK(run(ctx, 0x2033) == 0 && get(ctx, pb + 4, 2) == 2);
	for (unsigned option = 0; option < 3; ++option) {
		pb = ref_block(ctx, 3, 1);
		put(ctx, pb + 2, 2, 1);
		put(ctx, pb + 4, 2, option);
		CHECK(run(ctx, 0x2033) == 0);
		put(ctx, pb + 2, 2, 0x8001);
		put(ctx, pb + 4, 2, 9);
		CHECK(run(ctx, 0x2033) == 0 && get(ctx, pb + 4, 2) == option);
		if (!option)
			host_file(ctx, "Outer/Inner/File", "");
		struct timespec times[2] = {{.tv_sec = 1}, {.tv_sec = 1}};
		for (unsigned i = 0; i < 3; ++i)
			CHECK(utimensat(ctx->dir, folders[i], times, 0) == 0);
		uint32_t number = opened(ctx, ":Work:Outer:Inner:File", 3, 0);
		CHECK(write_bytes(ctx, number, "x") == 0 && close_number(ctx, number) == 0);
		for (unsigned i = 0; i < 3; ++i) {
			struct stat st;
			CHECK(fstatat(ctx->dir, folders[i], &st, 0) == 0 && (st.st_mtime > 1) == (option + i >= 3 || (option == 2)));
		}
	}

	/* Names in capital letters */
	pb = ref_block(ctx, 3, 1);
	put(ctx, pb + 2, 2, 2);
	CHECK(run(ctx, 0x2033) == 0);
	put(ctx, pb + 2, 2, 0x8002);
	put(ctx, pb + 4, 2, 9);
	CHECK(run(ctx, 0x2033) == 0 && get(ctx, pb + 4, 2) == 0);
	CHECK(name_call(ctx, 0x2001, ":Work:small", NULL) == 0 && exists(ctx, "SMALL"));
	CHECK(name_call(ctx, 0x2004, ":Work:Small", ":Work:Outer:other") == 0 && exists(ctx, "Outer/OTHER"));
	CHECK(entry(ctx, opened(ctx, ":Work", 1, 0), 1, 1) == 0);
	expect_string(ctx, OUTPUT, "OUTER");

	static const struct { unsigned count, system, command, value; uint16_t error; } bad[] = {
		{3, 2, 1, 0, 0x64}, {2, 1, 1, 0, 4}, {3, 1, 1, 3, 0x53}, {3, 1, 2, 2, 0x53}, {3, 1, 3, 0, 0x53},
	};
	for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
		pb = ref_block(ctx, bad[i].count, bad[i].system);
		put(ctx, pb + 2, 2, bad[i].command);
		put(ctx, pb + 4, 2, bad[i].value);
		CHECK(run(ctx, 0x2033) == bad[i].error);
	}
}

/* DStatus and DControl */
static uint16_t device_list(struct context *ctx, unsigned number, unsigned code, uint32_t count, uint32_t *done)
{
	uint32_t pb = ref_block(ctx, 5, 1);
	put(ctx, pb + 2, 2, code);
	put(ctx, pb + 4, 4, SECOND);
	put(ctx, pb + 8, 4, count);
	put(ctx, pb + 12, 4, 0x55);
	uint16_t error = run(ctx, number);
	*done = get(ctx, pb + 12, 4);
	return error;
}

static void devices(struct context *ctx)
{
	uint32_t pb = ref_block(ctx, 1, 0), done;
	ctx->standard = false;
	CHECK(run(ctx, 0x0021) == 0x60);
	CHECK(iigs_os_register_volume(ctx->dispatch.os, "Locked", ctx->root, true) == 0);
	static const struct { const char *name; uint16_t error, number; } lookups[] = {
		{".D1", 0, 1}, {".d2", 0, 2}, {"/work", 0, 1}, {":Locked:", 0, 2}, {".D3", 0x10, 0}, {"/None", 0x45, 0}, {"/", 0x40, 0},
		{"/Work/File", 0x40, 0}, {"Work", 0x10, 0},
	};
	for (unsigned standard = 0; standard < 2; ++standard) {
		ctx->standard = standard;
		for (unsigned i = 0; i < sizeof(lookups) / sizeof(*lookups); ++i) {
			pb = block(ctx, 2);
			input(ctx, INPUT, lookups[i].name);
			put(ctx, pb, 4, INPUT);
			CHECK(run(ctx, class_of(ctx) | 0x20) == lookups[i].error && get(ctx, pb + 4, 2) == lookups[i].number);
		}
		for (unsigned number = 1; number <= 3; ++number) {
			pb = ref_block(ctx, 2, number);
			put(ctx, pb + 2, 4, OUTPUT);
			CHECK(run(ctx, class_of(ctx) | 0x2c) == (number == 3 ? 0x11 : 0));
			if (number < 3)
				expect_string(ctx, OUTPUT, number == 1 ? ".D1" : ".D2");
		}
		pb = block(ctx, 5);
		input(ctx, INPUT, ".D2");
		put(ctx, pb, 4, INPUT);
		put(ctx, pb + 4, 4, OUTPUT);
		CHECK(run(ctx, class_of(ctx) | 0x08) == 0);
		expect_string(ctx, OUTPUT, standard ? ":Locked" : "/Locked");
		CHECK(get(ctx, pb + 8, 4) > 0 && get(ctx, pb + 12, 4) == 0 && get(ctx, pb + 16, 2) == 1);
		input(ctx, INPUT, ":Work");
		CHECK(run(ctx, class_of(ctx) | 0x08) == 0x10);
		input(ctx, INPUT, ".D1");
		CHECK(run(ctx, class_of(ctx) | 0x08) == 0 && get(ctx, pb + 12, 4) <= get(ctx, pb + 8, 4));
		for (unsigned op = 0x24; op <= 0x25; ++op) {
			pb = block(ctx, 3);
			put(ctx, pb, 4, INPUT);
			CHECK(run(ctx, class_of(ctx) | op) == 0x5d);
		}
		/* No handler can be bound to an interrupt. */
		(void)block(ctx, 3);
		CHECK(run(ctx, class_of(ctx) | 0x31) == 0x25);
		(void)block(ctx, 1);
		CHECK(run(ctx, class_of(ctx) | 0x32) == 0x53);
	}
	ctx->standard = false;
	CHECK(run(ctx, 0x0021) == 0 && get(ctx, BLOCK, 2) == 1);
	for (unsigned op = 0x22; op <= 0x23; ++op) {
		(void)ref_block(ctx, 3, 1);
		CHECK(run(ctx, op) == 0x28);
		(void)ref_block(ctx, 3, 9);
		CHECK(run(ctx, op) == 0x11);
	}

	ctx->standard = true;
	for (unsigned number = 1; number <= 2; ++number) {
		pb = ref_block(ctx, 11, number);
		put(ctx, pb + 2, 4, OUTPUT);
		CHECK(run(ctx, 0x202c) == 0 && get(ctx, pb + 6, 2) == (number == 1 ? 0xe0 : 0xa0));
		CHECK(get(ctx, pb + 8, 4) > 0 && get(ctx, pb + 16, 2) == 0x1000 && get(ctx, pb + 18, 2) == 0x13);
		put(ctx, pb + 24, 4, SECOND);
		CHECK(run(ctx, 0x202c) == 0x60);
	}
	CHECK(device_list(ctx, 0x202d, 0, 6, &done) == 0 && done == 6 && get(ctx, SECOND, 2) == 0x10 && get(ctx, SECOND + 2, 4) > 0);
	CHECK(device_list(ctx, 0x202d, 0, 2, &done) == 0 && done == 2 && device_list(ctx, 0x202d, 0, 1, &done) == 0x22 && done == 0);
	CHECK(device_list(ctx, 0x202d, 1, 2, &done) == 0 && done == 2 && get(ctx, SECOND, 2) == 0);
	CHECK(device_list(ctx, 0x202d, 2, 2, &done) == 0 && done == 2 && device_list(ctx, 0x202d, 3, 2, &done) == 0 && done == 0);
	CHECK(device_list(ctx, 0x202d, 4, 2, &done) == 0x21);
	pb = ref_block(ctx, 5, 2);
	put(ctx, pb + 4, 4, OUTPUT);
	put(ctx, pb + 8, 4, 2);
	CHECK(run(ctx, 0x202d) == 0 && get(ctx, OUTPUT, 2) == 0x14);

	put(ctx, SECOND, 2, 0);
	CHECK(device_list(ctx, 0x202e, 0, 0, &done) == 0 && done == 0 && device_list(ctx, 0x202e, 4, 2, &done) == 0 && done == 2);
	CHECK(device_list(ctx, 0x202e, 3, 2, &done) == 0 && done == 2 && device_list(ctx, 0x202e, 6, 2, &done) == 0);
	put(ctx, SECOND, 2, 0x8000);
	CHECK(device_list(ctx, 0x202e, 4, 2, &done) == 0x53 && device_list(ctx, 0x202e, 4, 1, &done) == 0x22);
	CHECK(device_list(ctx, 0x202e, 3, 2, &done) == 0x22 && done == 0);
	CHECK(device_list(ctx, 0x202e, 1, 0, &done) == 0x21 && device_list(ctx, 0x202e, 2, 0, &done) == 0x21);
	for (unsigned op = 0x202f; op <= 0x2030; ++op) {
		pb = ref_block(ctx, 6, 1);
		put(ctx, pb + 16, 4, 1);
		CHECK(run(ctx, op) == 0x20 && get(ctx, pb + 16, 4) == 0);
	}

	static const struct { const char *name; uint16_t error; } renames[] = {
		{".D2", 0x67}, {"", 0x53}, {".small", 0x53}, {".A:B", 0x53}, {".A2345678901234567890123456789012", 0x53},
		{".A234567890123456789012345678901", 0x53}, {".A23456789012345678901234567890", 0}, {".DISK", 0},
	};
	for (unsigned i = 0; i < sizeof(renames) / sizeof(*renames); ++i) {
		pb = ref_block(ctx, 2, 1);
		input(ctx, INPUT, renames[i].name);
		put(ctx, pb + 2, 4, INPUT);
		CHECK(run(ctx, 0x2036) == renames[i].error);
	}
	host_file(ctx, "File", "file");
	expect_read(ctx, opened(ctx, ".disk/File", 1, 0), 9, "file");
}

static void sessions(struct context *ctx)
{
	static const struct { unsigned call; bool session; } steps[] = {
		{0x200d, false}, {0x201d, true}, {0x201d, true}, {0x201e, false}, {0x201d, true}, {0x2026, false},
	};
	for (unsigned i = 0; i < sizeof(steps) / sizeof(*steps); ++i) {
		(void)block(ctx, 0);
		CHECK(run(ctx, steps[i].call) == 0);
		uint32_t pb = block(ctx, 1);
		put(ctx, pb, 2, 9);
		CHECK(run(ctx, 0x201f) == 0 && get(ctx, pb, 2) == steps[i].session);
	}
}

static const struct iigs_os_quit *end_program(struct context *ctx, const char *path, unsigned flags)
{
	uint32_t pb = block(ctx, 2);
	if (path)
		input(ctx, INPUT, path);
	put(ctx, pb, 4, path ? INPUT : 0);
	put(ctx, pb + 4, 2, flags);
	ctx->may_stop = true;
	CHECK(run(ctx, class_of(ctx) | 0x29) == 0 && ctx->dispatch.result.stop == IIGS_DISPATCH_QUIT);
	ctx->may_stop = false;
	return iigs_os_quit_result(ctx->dispatch.os);
}

static void start_next(struct context *ctx, const struct iigs_os_quit *next, const char *path, bool first)
{
	CHECK(next->error == 0 && next->path && !strcmp(next->path, path) && next->first == first);
	CHECK(iigs_os_set_program(ctx->dispatch.os, next->path) == 0);
}

static void quit(struct context *ctx)
{
	host_file(ctx, "File", "file");
	(void)ref_block(ctx, 1, 5);
	CHECK(run(ctx, 0x201a) == 0 && iigs_os_set_prefix(ctx->dispatch.os, 11, ":Work") == 0);
	uint32_t number = opened(ctx, "11:File", 3, 0);
	/* A shell starts a second one, and that a program. Files are closed, the level is 0, and the standard prefixes stay if asked. */
	const struct iigs_os_quit *next = end_program(ctx, "*/Apps/Second", 0xa000);
	CHECK(next->flags == 0xa000);
	start_next(ctx, next, ":Work:Apps:Second", false);
	CHECK(close_number(ctx, number) == 0x43);
	uint32_t pb = block(ctx, 1);
	CHECK(run(ctx, 0x201b) == 0 && get(ctx, pb, 2) == 0);
	CHECK(open_path(ctx, "11:File", 1, 0, &number) == 0);
	start_next(ctx, end_program(ctx, ":Work:Apps:Third", 0x8000), ":Work:Apps:Third", false);
	pb = ref_block(ctx, 2, 11);
	put(ctx, pb + 2, 4, OUTPUT);
	CHECK(run(ctx, 0x200a) == 0);
	expect_string(ctx, OUTPUT, ".CONSOLE");
	/* Each comes back when the next is done, then the first program of all. */
	start_next(ctx, end_program(ctx, NULL, 0), ":Work:Apps:Second", false);
	start_next(ctx, end_program(ctx, ":Work:Last", 0), ":Work:Last", false);
	ctx->standard = false;
	start_next(ctx, end_program(ctx, "", 0), ":Work:Apps:Test", false);
	start_next(ctx, end_program(ctx, "/Work/Last", 0), ":Work:Last", false);
	start_next(ctx, end_program(ctx, NULL, 0), ":Work:Apps:Test", true);
	ctx->standard = true;
	/* A program can also wait for itself. */
	start_next(ctx, end_program(ctx, ":Work:Last", 0), ":Work:Last", false);
	start_next(ctx, end_program(ctx, NULL, 0x8000), ":Work:Last", false);
	/* A pathname that is none: the program has ended all the same. */
	next = end_program(ctx, ":Work::Bad", 0);
	CHECK(next->error == 0x40 && !next->path && !next->first);
	/* More programs that wait than there are user IDs */
	for (unsigned i = 0; i < 300; ++i)
		start_next(ctx, end_program(ctx, ":Work:Deep", 0x8000), ":Work:Deep", false);
	for (unsigned i = 0; i < 299; ++i)
		start_next(ctx, end_program(ctx, NULL, 0), ":Work:Deep", false);
	start_next(ctx, end_program(ctx, NULL, 0), ":Work:Last", false);
	start_next(ctx, end_program(ctx, NULL, 0), ":Work:Apps:Test", true);
	pb = block(ctx, 1);
	put(ctx, pb, 4, IIGS_RAM_SIZE - 1);
	CHECK(run(ctx, 0x2029) == 0x53);
}

/* A routine that keeps the registers and tries a call of its own: at address, with its results from there on. */
static void add_routine(struct context *ctx, uint32_t address, uint32_t results, uint32_t events)
{
	uint8_t code[] = {
		0, 0, 0, 0, 0, 0, 0x5a, 0xa5, 0, 0, 0, 0, 0, 0, 0, 0,
		0x8f, 0, 0, 0, 0x8a, 0x8f, 0, 0, 0, /* STA results; TXA; STA results + 2 */
		0x22, 0xa8, 0, 0xe1, 0x0d, 0x20, 0, 0, 0, 0, /* Null */
		0x8f, 0, 0, 0, 0x6b, /* STA results + 4; RTL */
	};
	iigs_write(code + 8, 4, events);
	iigs_write(code + 17, 3, results);
	iigs_write(code + 22, 3, results + 2);
	iigs_write(code + 31, 4, results + 0x80);
	iigs_write(code + 36, 3, results + 4);
	CHECK(iigs_guest_write(ctx->memory, address, code, sizeof(code)));
	put(ctx, results, 4, 0);
	put(ctx, results + 4, 2, 0);
	uint32_t pb = block(ctx, 1);
	put(ctx, pb, 4, 0x55000000 | address);
	CHECK(run(ctx, 0x2034) == 0 && run(ctx, 0x2034) == 0);
}

static void notifications(struct context *ctx)
{
	const uint32_t first = 0x060000, second = 0x061000, results = 0x062000, others = 0x063000;
	add_routine(ctx, first, results, 0x40);
	add_routine(ctx, second, others, 0x60);
	CHECK(ctx->dispatch.os->notify.count == 2);
	/* A call that writes nothing */
	host_file(ctx, "File", "file");
	uint32_t number = opened(ctx, ":Work:File", 3, 0);
	CHECK(get(ctx, results, 4) == 0);
	/* Both routines hear of a volume that has changed, and the call still returns its own error and results. */
	CHECK(write_bytes(ctx, number, "x") == 0);
	for (unsigned i = 0; i < 2; ++i) {
		uint32_t at = i ? others : results;
		CHECK(get(ctx, at, 2) == 0x2013 && get(ctx, at + 2, 2) == 1 && get(ctx, at + 4, 2) == 7);
		CHECK(get(ctx, (i ? second : first) + 12, 4) == 0x40);
		put(ctx, at, 4, 0);
	}
	CHECK(!ctx->dispatch.os->notify.running && ctx->dispatch.guest_depth == 0);

	/* From a program in emulation mode too: it goes on in that mode, with its stack. */
	uint8_t code[] = {0x22, 0xa8, 0, 0xe1, 1, 0x20, 0, 0, 0, 0, 0xdb};
	uint32_t pb = block(ctx, 1);
	input(ctx, INPUT, ":Work:New");
	put(ctx, pb, 4, INPUT);
	iigs_write(code + 6, 4, BLOCK);
	CHECK(iigs_guest_write(ctx->memory, 0x0800, code, sizeof(code)));
	ctx->cpu = (struct iigs_cpu){.pc = 0x0800, .s = 0x01f0, .e = true, .p = IIGS_P_I | IIGS_P_M | IIGS_P_X, .x = 0x12, .memory = ctx->memory};
	iigs_dispatch_install(&ctx->dispatch, &ctx->cpu);
	CHECK(iigs_cpu_run(&ctx->cpu, 1000) == IIGS_STOP_STP && ctx->cpu.a == 0 && ctx->cpu.e && ctx->cpu.s == 0x01f0 && ctx->cpu.x == 0x12);
	CHECK(exists(ctx, "New") && get(ctx, results, 2) == 0x2001 && get(ctx, others, 2) == 0x2001);

	/* One that is removed, and one whose memory has other contents now */
	pb = block(ctx, 1);
	put(ctx, pb, 4, first);
	CHECK(run(ctx, 0x2035) == 0 && run(ctx, 0x2035) == 0 && ctx->dispatch.os->notify.count == 1);
	put(ctx, results, 4, 0);
	put(ctx, others, 4, 0);
	put(ctx, second + 6, 2, 0);
	CHECK(write_bytes(ctx, number, "y") == 0 && get(ctx, results, 4) == 0 && get(ctx, others, 4) == 0);
	pb = block(ctx, 1);
	put(ctx, pb, 4, second);
	CHECK(run(ctx, 0x2034) == 0x53);
	put(ctx, second + 6, 2, 0xa55a);

	/* The end of the system: files are closed, the routines hear of it, and then the machine stops. */
	(void)ref_block(ctx, 1, 3);
	ctx->may_stop = true;
	CHECK(run(ctx, 0x2003) == 0 && ctx->dispatch.result.stop == IIGS_DISPATCH_SHUTDOWN);
	CHECK(iigs_os_shutdown_flags(ctx->dispatch.os) == 3 && get(ctx, second + 12, 4) == 0x20 && get(ctx, others + 4, 2) == 7);
	CHECK(close_number(ctx, number) == 0x43);

	/* A routine that leaves the stack in disorder stops the machine; the next program can make calls. */
	put(ctx, second + 16, 1, 0x48);
	put(ctx, second + 17, 1, 0x6b);
	number = opened(ctx, ":Work:File", 3, 0);
	CHECK(iigs_guest_write(ctx->memory, second + 16, "\xf4\x00\x00\x5c\xfc\x01\xe1", 7));
	iigs_write(code + 4, 2, 0x2002);
	pb = block(ctx, 1);
	input(ctx, INPUT, ":Work:New");
	put(ctx, pb, 4, INPUT);
	CHECK(iigs_guest_write(ctx->memory, CODE, code, sizeof(code)));
	ctx->cpu = (struct iigs_cpu){.pc = (uint16_t)CODE, .pbr = CODE >> 16, .s = STACK, .memory = ctx->memory};
	CHECK((iigs_dispatch_install(&ctx->dispatch, &ctx->cpu), iigs_cpu_run(&ctx->cpu, 1000)) == IIGS_STOP_TRAP);
	CHECK(ctx->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	CHECK(close_number(ctx, number) == 0);
}

static void replaced(struct context *ctx, const char *directory)
{
	struct outside outside;
	outside_start(&outside, directory);
	CHECK(symlinkat(outside.file, ctx->dir, "Link") == 0 && linkat(outside.fd, "Guard", ctx->dir, "Hard", 0) == 0);
	CHECK(symlinkat(outside.directory, ctx->dir, "Folder") == 0);
	outside_snapshot(&outside);
	uint32_t number, done;
	static const struct { const char *path; uint16_t error; } bad[] = {
		{":Work:Link", 0x4e}, {":Work:Hard", 0x4e}, {":Work:Folder", 0x4e}, {":Work:Folder:Guard", 0x4e}, {":Work:..:Guard", 0x40},
		{":Work:Folder/Guard", 0x40},
	};
	for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i)
		CHECK(open_path(ctx, bad[i].path, 1, 0, &number) == bad[i].error);
	/* An open file that a program of the host replaces */
	host_file(ctx, "Inside", "inside");
	number = opened(ctx, ":Work:Inside", 3, 0);
	CHECK(renameat(ctx->dir, "Inside", ctx->dir, "Original") == 0 && symlinkat(outside.file, ctx->dir, "Inside") == 0);
	CHECK(write_bytes(ctx, number, "x") == 0x4e && read_bytes(ctx, number, 1, &done) == 0x4e);
	CHECK(close_number(ctx, number) == 0);
	host_contents(ctx, "Original", "inside", 6);
	outside_finish(&outside);
}

int main(int argc, char **argv)
{
	CHECK(argc == 3 && setenv("TZ", "UTC0", 1) == 0);
	static const struct { const char *name; void (*check)(struct context *ctx); } checks[] = {
		{"transfer", transfer}, {"positions", positions}, {"access", access_rules}, {"information", information}, {"levels", levels},
		{"references", references}, {"resources", resources}, {"backup", backup}, {"directory", directory}, {"filesystem", file_system},
		{"devices", devices}, {"sessions", sessions}, {"quit", quit}, {"notifications", notifications},
	};
	struct context *ctx = start(argv[2]);
	bool found = strcmp(argv[1], "replaced") == 0;
	if (found)
		replaced(ctx, argv[2]);
	for (unsigned i = 0; i < sizeof(checks) / sizeof(*checks); ++i) {
		if (strcmp(argv[1], checks[i].name) == 0) {
			checks[i].check(ctx);
			found = true;
		}
	}
	CHECK(found);
	finish(ctx);
	return 0;
}
