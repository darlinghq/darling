// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of the System Loader, made by a guest program, with load files in a folder of the host

#include "tool_test.h"
#include "iigs_os_internal.h"

#include <fcntl.h>
#include <unistd.h>

#define DATA 0x034400u
#define PATH (DATA + 0x100)
#define PASCAL_PATH (DATA + 0x200)
#define OTHER_PATH (DATA + 0x300)
#define NAME (DATA + 0x400)
#define COUNTER (DATA + 0x58)
#define CALLER (&f->c)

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
	int length = snprintf(f->root, sizeof(f->root), "%s/loader-XXXXXX", directory);
	CHECK(length > 0 && (size_t)length < sizeof(f->root) && mkdtemp(f->root));
	CHECK((f->dir = open(f->root, O_RDONLY | O_DIRECTORY)) >= 0);
	CHECK(!iigs_os_register_volume(f->c.dispatch.os, "Test", f->root, false));
	return f;
}

static void finish(struct fixture *f)
{
	static const char *const names[] = {"Main", "._Main", "Other", "._Other", "Text", "._Text"};
	iigs_loader_clear(&f->c.dispatch);
	iigs_tools_destroy(f->c.dispatch.tools);
	iigs_os_destroy(f->c.dispatch.os);
	destroy(&f->m);
	for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i)
		(void)unlinkat(f->dir, names[i], 0);
	CHECK(!close(f->dir) && !rmdir(f->root));
	free(f);
}

static uint8_t *at(struct fixture *f, uint32_t address)
{
	return f->c.memory->ram + address;
}

/* A string with a length of width bytes */
static uint32_t string(struct fixture *f, uint32_t address, unsigned width, const char *text)
{
	put(&f->c, address, width, (uint32_t)strlen(text));
	memcpy(at(f, address + width), text, strlen(text));
	return address;
}

/* GS/OS Reference, appendix F, figure F-2 and the records LCONST and END */
static uint32_t segment(uint8_t *bytes, uint16_t number, uint16_t kind, const char *name, const void *data, uint32_t size)
{
	uint32_t length = (uint32_t)strlen(name), body = 55 + length, count = body + size + 6;
	memset(bytes, 0, count);
	iigs_write(bytes, 4, count);
	iigs_write(bytes + 8, 4, size);
	bytes[14] = 4;
	bytes[15] = 2;
	iigs_write(bytes + 20, 2, kind);
	iigs_write(bytes + 34, 2, number);
	iigs_write(bytes + 40, 2, 44);
	iigs_write(bytes + 42, 2, body);
	bytes[54] = (uint8_t)length;
	memcpy(bytes + 55, name, length);
	bytes[body] = 0xf2;
	iigs_write(bytes + body + 1, 4, size);
	memcpy(bytes + body + 5, data, size);
	return count;
}

static const uint8_t code[] = {0xdb};
/* Count the runs of the initialization segment: LDA counter, INC, STA counter, RTL */
static const uint8_t init[] = {0xaf, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16, 0x1a,
	0x8f, COUNTER & 0xff, COUNTER >> 8 & 0xff, COUNTER >> 16, 0x6b};
static const uint8_t reload[] = {0x32, 0x33};

/* 1 initialization, 2 code, 3 reload, 4 dynamic, 5 jump table with an entry for 4 */
static uint32_t program(uint8_t *bytes, bool direct_page)
{
	static const uint8_t space[0x400];
	uint8_t jumps[8 + 14 + 14] = {0};
	iigs_write(jumps + 8 + 2, 2, 1);
	iigs_write(jumps + 8 + 4, 2, 4);
	jumps[8 + 10] = 0x22;
	uint32_t size = segment(bytes, 1, 0x10, "Init", init, sizeof(init));
	size += segment(bytes + size, 2, 0, "Start", code, sizeof(code));
	size += segment(bytes + size, 3, 0x0401, "Reload", reload, sizeof(reload));
	size += segment(bytes + size, 4, 0x8000, "Dynamic", code, sizeof(code));
	size += segment(bytes + size, 5, 2, "Jumps", jumps, sizeof(jumps));
	if (direct_page)
		size += segment(bytes + size, 6, 0x12, "Stack", space, sizeof(space));
	return size;
}

static void write_file(struct fixture *f, const char *name, unsigned type, const uint8_t *bytes, uint32_t size)
{
	int fd = openat(f->dir, name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	CHECK(fd >= 0 && write(fd, bytes, size) == (ssize_t)size && !close(fd));
	char path[64];
	snprintf(path, sizeof(path), ":Test:%s", name);
	struct os_location location;
	struct os_metadata metadata;
	CHECK(!os_resolve(f->c.dispatch.os, path, &location) && !os_metadata_read(&location, &metadata, NULL));
	metadata.type.type = (uint8_t)type;
	metadata.access = OS_READ | OS_WRITE | OS_RENAME | OS_DESTROY;
	CHECK(!os_metadata_write(&location, &metadata, NULL) && !close(location.parent));
}

static void strings(struct fixture *f)
{
	string(f, PATH, 2, ":Test:Main");
	string(f, PASCAL_PATH, 1, ":Test:Main");
	string(f, OTHER_PATH, 2, ":Test:Other");
	string(f, NAME, 1, "Dynamic");
	f->c.memory->ram[IIGS_RAM_SIZE - 1] = 5; /* a string that memory ends in */
}

struct loaded {
	uint32_t entry;
	uint16_t owner, direct_page, size;
};

static struct loaded result(struct outcome out)
{
	(void)ok_impl(out, 2);
	return (struct loaded){
		.owner = (uint16_t)iigs_read(out.bytes, 2), .entry = iigs_read(out.bytes + 2, 4),
		.direct_page = (uint16_t)iigs_read(out.bytes + 6, 2), .size = (uint16_t)iigs_read(out.bytes + 8, 2),
	};
}

static bool present(struct fixture *f, uint32_t handle)
{
	struct iigs_mm_block block;
	return iigs_mm_info(f->m.mm, handle, &block) && block.address;
}

static uint32_t block_of(struct fixture *f, uint32_t owner, uint32_t size)
{
	uint32_t handle;
	CHECK(!iigs_mm_allocate(f->m.mm, size, (uint16_t)owner, 0, 0, &handle));
	return handle;
}

static void purge(struct fixture *f, uint32_t owner)
{
	(void)call(&f->m, 0x13, owner, 0, 0, 0, 0, NULL); /* PurgeAll; the error is for the blocks that are locked */
}

static void housekeeping(struct fixture *f)
{
	CHECK(!OK(0111, NORMAL) && !OK(0211, NORMAL) && !OK(0311, NORMAL) && !OK(0511, NORMAL));
	CHECK(OK(0411, NORMAL) == IIGS_OS_VERSION && OK(0611, NORMAL) == 1 && !OK(0f01, NORMAL, 0x11, IIGS_OS_VERSION));
	f->c.alternate = true;
	CHECK(!OK(0111, EDGE) && !OK(0211, EDGE) && !OK(0311, EDGE) && !OK(0511, EDGE));
	CHECK(OK(0411, EDGE) == IIGS_OS_VERSION && OK(0611, EDGE) == 1);
	f->c.alternate = false;
}

static void segments(struct fixture *f, uint16_t owner)
{
	/* The jump table loads the dynamic segment, and jumps to the vector again when it is unloaded. */
	uint32_t jumps = OK(0b11, NORMAL, owner, 1, 5);
	const uint8_t *jump = at(f, jumps + 8 + 10);
	CHECK(jump[0] == 0x22 && iigs_read(jump + 1, 3) == IIGS_JUMP_LOAD_VECTOR && iigs_read(at(f, jumps + 8), 2) == owner);
	iigs_cpu_reset(&f->c.cpu, f->c.memory);
	iigs_dispatch_install(&f->c.dispatch, &f->c.cpu);
	f->c.cpu.e = false;
	f->c.cpu.s = TOOL_STACK;
	f->c.cpu.pbr = (uint8_t)((jumps + 18) >> 16);
	f->c.cpu.pc = (uint16_t)(jumps + 18);
	CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && jump[0] == 0x5c && f->c.cpu.s == TOOL_STACK);
	uint32_t dynamic = OK(0b11, NORMAL, owner, 1, 4);
	CHECK(iigs_read(jump + 1, 3) == dynamic && *at(f, dynamic) == 0xdb);
	struct outcome out = RUN(0e11, NORMAL, dynamic);
	CHECK(ok_impl(out, 2) == owner && iigs_read(out.bytes + 2, 2) == 1 && iigs_read(out.bytes + 4, 2) == 4 && jump[0] == 0x22);
	ERR(0e11, EDGE, 0x1101, dynamic);
	/* An address in the jump table means the segment that its entry jumps to. */
	CHECK(OK(0b11, NORMAL, owner, 1, 4));
	out = RUN(0e11, NORMAL, jumps + 8);
	CHECK(ok_impl(out, 2) == owner && iigs_read(out.bytes + 4, 2) == 4 && jump[0] == 0x22);
	ERR(0e11, EDGE, 0x1101, jumps + 9);
	ERR(0e11, EDGE, 0x1101, UINT32_MAX);

	out = RUN(0d11, NORMAL, owner, PASCAL_PATH, NAME);
	CHECK(ok_impl(out, 4) && iigs_read(out.bytes + 4, 2) == owner && iigs_read(out.bytes + 6, 2) == 1 && iigs_read(out.bytes + 8, 2) == 4);
	ERR(0d11, EDGE, 0x1101, owner, PASCAL_PATH, PASCAL_PATH);
	ERR(0d11, EDGE, 0x1108, 0, PASCAL_PATH, NAME);
	CHECK(!OK(0c11, NORMAL, owner, 1, 4));
	ERR(0c11, EDGE, 0x1101, owner, 1, 4);
	/* Without a segment or a file number only dynamic segments go. */
	ERR(0c11, EDGE, 0x1101, owner, 1, 0);
	ERR(0c11, EDGE, 0x1101, owner, 0, 2);
	CHECK(OK(0b11, NORMAL, owner, 1, 4) && !OK(0c11, NORMAL, owner, 0, 0) && jump[0] == 0x22);
	CHECK(OK(0b11, NORMAL, owner, 1, 4) && !OK(0c11, NORMAL, owner, 1, 0) && jump[0] == 0x22);
	ERR(0b11, EDGE, 0x1101, owner, 1, 0);
	ERR(0b11, EDGE, 0x1101, owner, 1, 7);
	ERR(0b11, EDGE, 0x1101, owner, 2, 1);

	/* A static segment that is unloaded and purged comes back to its place. */
	uint32_t place = OK(0b11, NORMAL, owner, 1, 3);
	CHECK(!OK(0c11, NORMAL, owner, 1, 3));
	purge(f, owner);
	CHECK(OK(0b11, NORMAL, owner, 1, 3) == place && !memcmp(at(f, place), reload, 2));
}

static void shut_down(struct fixture *f, uint16_t owner)
{
	/* With $8000 the memory goes and the path stays, so Restart reads the file again. */
	uint32_t mine = block_of(f, owner, 4);
	CHECK(OK(1211, NORMAL, owner, 0x8000) == owner && !present(f, mine));
	ERR(0b11, EDGE, 0x1101, owner, 1, 2);
	CHECK(OK(2111, NORMAL, PATH) == owner && result(RUN(0a11, NORMAL, owner)).owner == owner && *at(f, COUNTER) == 3);
	/* With another flag what was loaded stays until somebody needs the memory, and everything else goes. */
	mine = block_of(f, owner | 0x100u, 4);
	uint32_t entry = result(RUN(0a11, NORMAL, owner)).entry;
	CHECK(*at(f, COUNTER) == 4 && OK(1211, NORMAL, owner, 0x4000) == owner && !present(f, mine) && *at(f, entry) == 0xdb);
	CHECK(result(RUN(0a11, NORMAL, owner)).entry == entry && *at(f, COUNTER) == 5);
	CHECK(OK(1211, NORMAL, owner, 0x4000) == owner);
	purge(f, owner);
	CHECK(result(RUN(0a11, NORMAL, owner)).owner == owner && *at(f, COUNTER) == 6);
	/* The user ID 0 is the program that was loaded last. */
	CHECK(OK(1211, NORMAL, 0, 0) == owner && iigs_id_status(f->m.mm, owner));
	ERR(1211, EDGE, 0x1101, owner, 0);
	ERR(2111, EDGE, 0x1101, PATH);
}

static void loading(struct fixture *f)
{
	uint8_t bytes[4096];
	uint32_t size = program(bytes, false);
	strings(f);
	write_file(f, "Main", 0xb3, bytes, size);
	housekeeping(f);

	ERR(0911, EDGE, 0x0053, 0, IIGS_RAM_SIZE - 1, 0);
	ERR(0a11, EDGE, 0x1108, 0);
	ERR(0a11, EDGE, 0x1101, f->m.id);
	/* Without a user ID the program gets a new one, of an application. It has no direct-page segment. */
	struct loaded main = result(RUN(0911, NORMAL, 0, PASCAL_PATH, 1));
	CHECK(main.owner >> 12 == 1 && main.owner != f->m.id && !main.direct_page && !main.size);
	CHECK(main.entry >= 0x20000 && *at(f, main.entry) == 0xdb && *at(f, COUNTER) == 1);
	uint16_t owner = main.owner;
	ERR(0911, EDGE, 0x50, owner, PASCAL_PATH, 1);
	ERR(0911, EDGE, 0x1108, owner + 1u, PASCAL_PATH, 1);

	/* Restart runs the initialization segment and reads the reload segment again. */
	uint32_t data = OK(0b11, NORMAL, owner, 1, 3);
	CHECK(data && !memcmp(at(f, data), reload, 2));
	*at(f, data) = 0;
	struct loaded again = result(RUN(0a11, NORMAL, owner));
	CHECK(again.entry == main.entry && again.owner == owner && *at(f, data) == 0x32 && *at(f, COUNTER) == 2);

	CHECK(OK(1011, NORMAL, PASCAL_PATH) == owner && OK(2111, NORMAL, PATH) == owner);
	ERR(1011, EDGE, 0x1101, string(f, DATA, 1, ":Test:Other"));
	ERR(2111, EDGE, 0x1101, OTHER_PATH);
	uint32_t path = OK(1111, NORMAL, owner, 1);
	CHECK(!memcmp(at(f, path), "\012:Test:Main", 11) && OK(1111, NORMAL, owner, 1) == path);
	path = OK(2211, NORMAL, owner, 1);
	CHECK(!memcmp(at(f, path), "\012\0:Test:Main", 12));
	ERR(1111, EDGE, 0x1101, owner, 3);
	ERR(2211, EDGE, 0x1101, owner, 3);
	segments(f, owner);

	CHECK(!OK(1311, NORMAL, PATH, OTHER_PATH) && OK(2111, NORMAL, OTHER_PATH) == owner);
	ERR(1311, EDGE, 0x0053, IIGS_RAM_SIZE - 1, OTHER_PATH);
	CHECK(!OK(1311, NORMAL, OTHER_PATH, PATH) && OK(2111, NORMAL, PATH) == owner);
	shut_down(f, owner);
}

static void second_file(struct fixture *f)
{
	uint8_t bytes[4096];
	strings(f);
	write_file(f, "Main", 0xb3, bytes, program(bytes, true));
	write_file(f, "Other", 0xb4, bytes, program(bytes, false));
	struct loaded main = result(RUN(2011, NORMAL, 0, PATH, 0, 1));
	CHECK(main.direct_page && main.direct_page < 0xc000 && !(main.direct_page & 0xff) && main.size == 0x400);
	string(f, DATA, 1, ":Test:Other");
	unsigned runs = *at(f, COUNTER);
	struct outcome out = RUN(0d11, NORMAL, main.owner, DATA, NAME);
	uint32_t dynamic = ok_impl(out, 4);
	CHECK(iigs_read(out.bytes + 6, 2) == 2 && *at(f, COUNTER) == runs && OK(0b11, NORMAL, main.owner, 2, 4) == dynamic);
	/* A file that has changed is not the one that was linked against. */
	CHECK(!OK(0c11, NORMAL, main.owner, 2, 4));
	const struct timespec times[2] = {{.tv_sec = 1000000000}, {.tv_sec = 1000000000}};
	CHECK(!utimensat(f->dir, "Other", times, 0));
	ERR(0b11, EDGE, 0x1107, main.owner, 2, 4);
	/* A file that was opened only for this call is forgotten when it fails. */
	write_file(f, "Text", 0x04, bytes, 4);
	string(f, DATA, 1, ":Test:Text");
	ERR(0d11, EDGE, 0x1104, main.owner, DATA, NAME);
	ERR(1111, EDGE, 0x1101, main.owner, 3);
	string(f, DATA, 1, ":Test:Nothing");
	ERR(0d11, EDGE, 0x46, main.owner, DATA, NAME);
	CHECK(OK(1211, NORMAL, main.owner, 0) == main.owner);
}

static void bad_files(struct fixture *f)
{
	/* In the header of the first or the second segment, or the first record after it */
	enum { RECORD = 1000 };
	static const struct { uint32_t offset; uint8_t value; uint16_t error; } cases[] = {
		{15, 3, 0x1102}, {14, 2, 0x110b}, {32, 1, 0x110b}, {34, 9, 0x1109}, {RECORD, 0xee, 0x110a},
	};
	uint8_t bytes[4096], good[4096];
	uint32_t size = program(good, false);
	strings(f);
	for (unsigned i = 0; i < 2 * sizeof(cases) / sizeof(*cases); ++i) {
		uint32_t header = i & 1 ? iigs_read(good, 4) : 0, offset = cases[i / 2].offset;
		memcpy(bytes, good, size);
		bytes[header + (offset == RECORD ? 55u + good[header + 54] : offset)] = cases[i / 2].value;
		write_file(f, "Main", 0xb3, bytes, size);
		ERR(0911, EDGE, cases[i / 2].error, 0, PASCAL_PATH, 0);
	}
}

static void from_memory(struct fixture *f)
{
	uint8_t bytes[4096];
	uint32_t size = program(bytes, false);
	memcpy(at(f, DATA + 0x800), bytes, size);
	put(&f->c, DATA, 4, DATA + 0x800);
	put(&f->c, DATA + 4, 2, size);
	uint16_t owner = result(RUN(2011, NORMAL, 0, DATA, 0, 2)).owner;
	ERR(1111, EDGE, 0x1101, owner, 1);
	CHECK(OK(0b11, NORMAL, owner, 1, 4) && OK(1211, NORMAL, owner, 0) == owner);
	/* The blocks of type 4 belong to the user ID, and the loader knows nothing of them. */
	struct loaded kept = result(RUN(2011, NORMAL, f->m.id, DATA, 0, 4));
	CHECK(kept.owner == f->m.id && *at(f, kept.entry) == 0xdb);
	ERR(0b11, EDGE, 0x1101, f->m.id, 1, 2);
	ERR(2011, EDGE, 0x0053, 0, IIGS_RAM_SIZE - 1, 0, 2);
	ERR(2011, EDGE, 0x1101, 0, DATA, 0, 3);
	ERR(2011, EDGE, 0x0053, 0, DATA, 0, 5);
	put(&f->c, DATA + 4, 2, 40);
	ERR(2011, EDGE, 0x110a, 0, DATA, 0, 2);
}

/* An initialization segment that comes back with another stack: PHA, then a jump to where it should return */
static void abandoned(struct fixture *f)
{
	static const uint8_t lost[] = {0x48, 0x5c, 0xfc, 0x01, 0xe1};
	uint8_t bytes[1024];
	uint32_t size = segment(bytes, 1, 0x10, "Init", lost, sizeof(lost));
	size += segment(bytes + size, 2, 0, "Start", code, sizeof(code));
	strings(f);
	write_file(f, "Main", 0xb3, bytes, size);
	uint32_t before = summary(&f->m, 0x1b); /* FreeMem */
	STOP(0911, EDGE, IIGS_DISPATCH_BAD_FRAME, 0, PASCAL_PATH, 0);
	CHECK(summary(&f->m, 0x1b) == before && !f->c.dispatch.guest_depth);
	ERR(2111, EDGE, 0x1101, PATH);
}

/* The program that the embedder has launched is file 1 of its user ID. */
static void launched(struct fixture *f)
{
	uint8_t bytes[4096];
	uint32_t size = program(bytes, false);
	strings(f);
	write_file(f, "Main", 0xb3, bytes, size);
	struct iigs_omf *file = iigs_omf_parse(bytes, size, NULL);
	struct iigs_omf_image image;
	CHECK(file && !iigs_os_set_program(f->c.dispatch.os, ":Test:Main"));
	iigs_cpu_reset(&f->c.cpu, f->c.memory);
	f->c.cpu.e = false;
	f->c.cpu.s = TOOL_STACK;
	CHECK(iigs_dispatch_launch(&f->c.dispatch, &f->c.cpu, file, f->m.id, &image, NULL));
	CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && f->c.cpu.a == f->m.id && image.stack_handle);
	CHECK(OK(2111, NORMAL, PATH) == f->m.id && !memcmp(at(f, OK(1111, NORMAL, f->m.id, 1)), "\012:Test:Main", 11));
	struct outcome out = RUN(0d11, NORMAL, f->m.id, PASCAL_PATH, NAME);
	CHECK(ok_impl(out, 4) && iigs_read(out.bytes + 6, 2) == 1);
	CHECK((OK(0e11, NORMAL, iigs_read(out.bytes, 4)) & 0xffff) == f->m.id);
	struct loaded same = result(RUN(0a11, NORMAL, f->m.id));
	CHECK(same.entry == image.entry && !same.size);
	CHECK(!OK(1311, NORMAL, PATH, OTHER_PATH) && OK(2111, NORMAL, OTHER_PATH) == f->m.id);
	CHECK(OK(1211, NORMAL, 0, 0) == f->m.id && !f->c.dispatch.image);
	ERR(2111, EDGE, 0x1101, OTHER_PATH);
	iigs_omf_free(file);
}

int main(int argc, char **argv)
{
	CHECK(argc == 3);
	struct fixture *f = start(argv[2]);
	if (!strcmp(argv[1], "calls")) {
		loading(f);
		second_file(f);
		bad_files(f);
		from_memory(f);
		abandoned(f);
		check_coverage(&f->c, 0x11);
	} else if (!strcmp(argv[1], "launched")) {
		launched(f);
	} else {
		uint8_t bytes[4096];
		CHECK(!strcmp(argv[1], "random"));
		write_file(f, "Main", 0xb3, bytes, program(bytes, false));
		string(f, IIGS_RAM_SIZE - 0x40, 1, ":Test:Main");
		random_calls(&f->c, 0x11, 1);
	}
	finish(f);
	return 0;
}
