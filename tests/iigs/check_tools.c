// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Tool Locator, the Miscellaneous Tool Set, the Text Tool Set and the Apple Desktop Bus Tool Set: each call is made by a guest program, through both vectors, with what the manuals
// allow and with what they do not

#include "tool_test.h"

#define DATA 0x022000u
#define ROUTINE 0x023000u
#define CALLER (&f->c)

struct fixture {
	struct machine m;
	struct caller c;
	struct iigs_clock_time time;
	uint64_t ticks;
	uint16_t missing;
	unsigned mounts, beeps;
	bool accept, text, expect_prompt, mouse, down;
	uint16_t x, y;
	struct {
		uint8_t input[8], output[64], byte;
		unsigned read, available, written, stream;
		uint32_t slot;
		bool pascal;
		enum iigs_text_action action;
		uint16_t error;
	} device;
};

static void missing(void *context, uint16_t number)
{
	struct fixture *f = context;
	f->missing = number;
}

static bool read_time(void *context, struct iigs_clock_time *time)
{
	const struct fixture *f = context;
	*time = f->time;
	return true;
}

static bool write_time(void *context, const struct iigs_clock_time *time)
{
	struct fixture *f = context;
	f->time = *time;
	return true;
}

static uint64_t ticks(void *context)
{
	const struct fixture *f = context;
	return f->ticks;
}

static uint16_t mount(void *context, const struct iigs_mount_prompt *prompt)
{
	struct fixture *f = context;
	++f->mounts;
	f->text = prompt->text;
	if (f->expect_prompt) {
		CHECK(!memcmp(prompt->strings[0], "\003One", 4));
		CHECK(prompt->text || (prompt->x == 10 && prompt->y == -1));
	}
	return f->accept ? 1 : 2;
}

static void beep(void *context)
{
	struct fixture *f = context;
	++f->beeps;
}

static bool mouse(void *context, uint16_t *x, uint16_t *y, bool *down)
{
	struct fixture *f = context;
	*x = f->x;
	*y = f->y;
	*down = f->down;
	return f->mouse;
}

static bool text_state(void *context, bool restore, uint32_t *token)
{
	struct fixture *f = context;
	if (restore) {
		CHECK(*token == 0x23456789);
		f->text = false;
	} else {
		*token = 0x23456789;
		f->text = true;
	}
	return true;
}

static void checksum(void *context, const uint8_t bytes[252], uint8_t result[4])
{
	(void)context;
	/* This synthetic checksum only verifies callback ownership. */
	uint32_t sum = 0;
	for (unsigned i = 0; i < 252; ++i)
		sum += bytes[i];
	iigs_write(result, 4, sum);
}

static uint16_t text_device(void *context, unsigned stream, bool pascal, uint32_t slot, enum iigs_text_action action, uint8_t *byte)
{
	struct fixture *f = context;
	f->device.stream = stream;
	f->device.pascal = pascal;
	f->device.slot = slot;
	f->device.action = action;
	f->device.byte = *byte;
	if (f->device.error)
		return f->device.error;
	if (action == IIGS_TEXT_READ) {
		if (f->device.read == f->device.available)
			return IIGS_TEXT_WAIT;
		*byte = f->device.input[f->device.read++];
	} else if (action == IIGS_TEXT_WRITE && f->device.written < sizeof(f->device.output)) {
		f->device.output[f->device.written++] = *byte;
	}
	return 0;
}

static struct fixture *make_fixture(void)
{
	struct fixture *f = calloc(1, sizeof(*f));
	CHECK(f);
	f->m = machine();
	f->c.memory = f->m.memory;
	f->c.dispatch.mm = f->m.mm;
	struct iigs_tools_host host = {
		.context = f, .missing_toolset = missing, .read_time = read_time, .write_time = write_time, .ticks = ticks, .beep = beep,
		.mouse = mouse, .mount_volume = mount, .battery_checksum = checksum, .text_state = text_state,
		.text_device = text_device,
	};
	uint8_t battery[256] = {[0x20] = 0x28, [0x29] = 2, [0x2a] = 1, [0x2c] = 3, [0x2d] = 4};
	f->c.dispatch.tools = iigs_tools_create(host, battery);
	CHECK(f->c.dispatch.tools);
	f->time = (struct iigs_clock_time){.year = 1986, .month = 2, .day = 5, .hour = 10, .minute = 25};
	return f;
}

static void free_fixture(struct fixture *f)
{
	iigs_tools_destroy(f->c.dispatch.tools);
	iigs_os_destroy(f->c.dispatch.os);
	destroy(&f->m);
	free(f);
}

/* The Status call of a tool set that is not there, here the MIDI Synth ($23): an error and FALSE, through both vectors. */
static void absent_tool_set(struct fixture *f)
{
	static const struct iigs_call status = {.result_bytes = 2};
	static const struct iigs_call other = {.result_bytes = 2};
	for (int alternate = 0; alternate < 2; ++alternate) {
		f->c.alternate = alternate;
		struct outcome out = execute(&f->c, IIGS_CALL_TOOL, 0x0623, &status, NULL);
		error_impl(out, 0x0001);
		CHECK(!iigs_read(out.bytes, 2));
		/* What else such a tool set has cannot be answered, since the sizes of its parameters are not known. */
		stopped_impl(execute(&f->c, IIGS_CALL_TOOL, 0x0923, &other, NULL), IIGS_DISPATCH_MISSING);
	}
	f->c.alternate = false;
}

static void registration(struct fixture *f)
{
	static const struct iigs_handler_table table;
	CHECK(!iigs_dispatch_register(&f->c.dispatch, 1, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(!iigs_dispatch_register(&f->c.dispatch, 3, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(iigs_dispatch_register(&f->c.dispatch, 0x7f, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(!OK(0f01, NORMAL, 0x7f, 0x0201));
	ERR(0f01, EDGE, 0x10, 0x7f, 0x0202);
	CHECK(!f->missing);
	ERR(0f01, EDGE, 1, 0x110, 0);
	CHECK(f->missing == 0x110);
	CHECK(!OK(0f01, NORMAL, 1, 0x0300) && !OK(0f01, NORMAL, 2, 0x0301) && !OK(0f01, NORMAL, 3, 0x0301));
	ERR(0f01, EDGE, 0x10, 3, 0x0302);
	put(&f->c, DATA, 2, 2);
	put(&f->c, DATA + 2, 2, 1);
	put(&f->c, DATA + 4, 2, 0x0300);
	put(&f->c, DATA + 6, 2, 0x7f);
	put(&f->c, DATA + 8, 2, 0x0200);
	CHECK(!OK(0e01, NORMAL, DATA));
	put(&f->c, DATA + 6, 2, 0x2a);
	ERR(0e01, EDGE, 1, DATA);
	CHECK(f->missing == 0x2a);
	ERR(0e01, EDGE, 1, IIGS_RAM_SIZE - 1);
	CHECK(!OK(1001, NORMAL, 0x7f));
	ERR(1001, EDGE, 1, 0xff);
}

static void guest_tools(struct fixture *f)
{
	struct iigs_memory *memory = f->c.memory;
	const uint8_t boot[] = {0xa2, 0, 0, 0xa0, 0, 0, 0x5c, 0x84, 0x01, 0xe1}; /* LDX #0, LDY #0, JMP ToStrip */
	CHECK(iigs_guest_write(memory, ROUTINE, boot, sizeof(boot)));
	/* The low word of the work area is the result: STA 7,S, above two return addresses. */
	const uint8_t function[] = {0x83, 7, 0xa2, 0, 0, 0xa0, 0, 0, 0x5c, 0x84, 0x01, 0xe1};
	CHECK(iigs_guest_write(memory, ROUTINE + 0x20, function, sizeof(function)));
	/* A word of parameters is taken off, and an error returned: LDX #$2301, LDY #2, JMP ToBusyStrip. */
	const uint8_t failing[] = {0xa2, 1, 0x23, 0xa0, 2, 0, 0x5c, 0x80, 0x01, 0xe1};
	CHECK(iigs_guest_write(memory, ROUTINE + 0x40, failing, sizeof(failing)));
	put(&f->c, DATA, 4, 11);
	put(&f->c, DATA + 4, 4, ROUTINE - 1);
	put(&f->c, DATA + 36, 4, ROUTINE + 0x20 - 1);
	put(&f->c, DATA + 40, 4, ROUTINE + 0x40 - 1);
	CHECK(!OK(0a01, NORMAL, 0x8000, 1, DATA));
	ERR(0a01, EDGE, 1, 0x8000, 1, IIGS_RAM_SIZE - 3);
	ERR(0a01, EDGE, 1, 0x4000, 1, DATA);
	ERR(0a01, EDGE, 1, 0x8000, 0x100, DATA);
	CHECK(OK(0901, NORMAL, 0x8000, 1) == DATA);
	/* The table of our own tool set has one routine for each function. */
	uint32_t native = OK(0901, NORMAL, 0, 1);
	CHECK(native && iigs_read(memory->ram + native, 4) == 0x1a && OK(0901, NORMAL, 0, 1) == native);
	CHECK(OK(0b01, NORMAL, 0, 0x0401) == iigs_read(memory->ram + native + 16, 4));
	ERR(0b01, EDGE, 2, 0, 0x0701);
	ERR(0901, EDGE, 1, 0x8000, 2);
	CHECK(OK(0b01, NORMAL, 0x8000, 0x0901) == ROUTINE + 0x20 - 1);
	ERR(0b01, EDGE, 2, 0x8000, 0x0b01);
	CHECK(!OK(0d01, NORMAL, 0x8000, 1, DATA + 0x80));
	ERR(0d01, EDGE, 1, 0x8000, 2, 0);
	CHECK(OK(0c01, NORMAL, 0x8000, 1) == DATA + 0x80);
	ERR(0c01, EDGE, 1, 0x8000, 0);
	/* The program calls its functions, through both vectors. */
	const struct iigs_call result = {.result_bytes = 2}, parameter = {.parameter_count = 1, .parameter_bytes = {2}};
	const uint32_t argument = 0x1234;
	for (unsigned i = 0; i < 2; ++i) {
		f->c.alternate = i;
		CHECK(ok_impl(execute(&f->c, IIGS_CALL_USER, 0x0901, &result, NULL), 2) == ((DATA + 0x80) & 0xffff));
		error_impl(execute(&f->c, IIGS_CALL_USER, 0x0a01, &parameter, &argument), 0x2301);
	}
	f->c.alternate = false;
	stopped_impl(execute(&f->c, IIGS_CALL_USER, 0x0c01, &result, NULL), IIGS_DISPATCH_MISSING);

	/* A table for a system's tool set that replaces two functions; the others stay. MTVersion is then the program's, for LoadOneTool too. */
	const uint8_t version[] = {0xa9, 0x00, 0x09, 0x83, 7, 0xa9, 0, 0, 0x18, 0x6b}; /* LDA #$900, STA 7,S, LDA #0, CLC, RTL */
	CHECK(iigs_guest_write(memory, ROUTINE + 0x60, version, sizeof(version)));
	memset(memory->ram + DATA + 0x100, 0, 28);
	put(&f->c, DATA + 0x100, 4, 7);
	put(&f->c, DATA + 0x104, 4, ROUTINE - 1);
	CHECK(!OK(0a01, NORMAL, 0, 3, DATA + 0x100));
	CHECK(OK(0403, NORMAL) == 0x0301 && !OK(0203, NORMAL) && OK(0603, NORMAL) == 1 && OK(2503, NORMAL) == 0);
	CHECK(iigs_read(memory->ram + DATA + 0x110, 4) != 0);
	put(&f->c, DATA + 0x110, 4, ROUTINE + 0x60 - 1);
	CHECK(OK(0403, NORMAL) == 0x0900 && !OK(0f01, NORMAL, 3, 0x0900));
	ERR(0f01, EDGE, 0x10, 3, 0x0901);
	put(&f->c, DATA + 0x200, 2, 2);
	put(&f->c, DATA + 0x202, 4, 0x08000003);
	put(&f->c, DATA + 0x206, 4, 0x09010003);
	ERR(0e01, EDGE, 0x10, DATA + 0x200);
	CHECK(!f->c.dispatch.guest_depth);

	/* The default tables come back with TLShutDown. */
	CHECK(!OK(1601, NORMAL) && !OK(0301, NORMAL) && OK(0403, NORMAL) == 0x0900);
	ERR(0901, EDGE, 1, 0x8000, 1);
	f->c.alternate = true;
	CHECK(!OK(1601, EDGE) && !OK(0301, EDGE));
	f->c.alternate = false;
	put(&f->c, DATA + 0x100, 4, 0);
	CHECK(!OK(0a01, NORMAL, 0, 3, DATA + 0x100) && !OK(1601, NORMAL) && !OK(0301, NORMAL) && OK(0403, NORMAL) == 0x0301);
}

static void locator_message(struct fixture *f)
{
	uint32_t src, dst;
	CHECK(iigs_mm_allocate(f->c.dispatch.mm, 10, f->m.id, IIGS_MM_LOCKED, 0, &src) == 0);
	CHECK(iigs_mm_allocate(f->c.dispatch.mm, 1, f->m.id, 0, 0, &dst) == 0);
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(f->c.dispatch.mm, src, &block));
	put(&f->c, block.address + 6, 4, 0x11223344);
	CHECK(!OK(1501, NORMAL, 1, 17, src));
	CHECK(!OK(1501, NORMAL, 2, 17, dst));
	CHECK(iigs_mm_info(f->c.dispatch.mm, dst, &block) && block.size == 10);
	CHECK(iigs_read(f->c.memory->ram + block.address + 4, 2) == 17);
	CHECK(iigs_read(f->c.memory->ram + block.address + 6, 4) == 0x11223344);
	CHECK(!OK(1501, NORMAL, 3, 17, 0xffffffff));
	ERR(1501, EDGE, 0x0111, 2, 17, dst);
	ERR(1501, EDGE, IIGS_MM_HANDLE, 1, 17, 0xffffffff);
	const uint8_t name[] = {6, 0, 2, 'I' | 0x80, 'D', 0x55};
	CHECK(iigs_guest_write(f->c.memory, DATA, name, sizeof(name)));
	uint32_t created = OK(1701, NORMAL, 1, DATA);
	CHECK(created >> 16 == 1);
	put(&f->c, DATA + 3, 1, 'I');
	CHECK(OK(1701, NORMAL, 0, DATA) == (created & 0xffff));
	CHECK(!OK(1501, NORMAL, 2, created & 0xffff, dst));
	CHECK(iigs_mm_info(f->c.dispatch.mm, dst, &block) && block.size == 7);
	CHECK(f->c.memory->ram[block.address + 6] == 0x55);
	/* The documents that the user has opened with the program; the next ones take the place of them. */
	struct iigs_tools *tools = f->c.dispatch.tools;
	const char *const paths[] = {":Disk:Letter", ":Disk:Folder:Second"}, *const wrong[] = {":Disk:Letter", ""};
	char long_path[257];
	memset(long_path, 'a', 256);
	long_path[256] = 0;
	const char *const too_long[] = {long_path};
	CHECK(iigs_tools_open_files(tools, paths, 1, false) && iigs_tools_open_files(tools, paths, 2, true));
	CHECK(!iigs_tools_open_files(tools, wrong, 2, false) && !iigs_tools_open_files(tools, too_long, 1, false));
	CHECK(!OK(1501, NORMAL, 2, 1, dst) && iigs_mm_info(f->c.dispatch.mm, dst, &block) && block.size == 6 + 2 + 13 + 20 + 1);
	CHECK(!memcmp(f->c.memory->ram + block.address + 4, "\1\0\1\0\14:Disk:Letter\23:Disk:Folder:Second", 38));
	CHECK(!f->c.memory->ram[block.address + 41]);
	long_path[255] = 0;
	CHECK(iigs_tools_open_files(tools, too_long, 1, false) && !OK(1501, NORMAL, 3, 1, 0));
	put(&f->c, DATA + 2, 1, 65);
	ERR(1701, EDGE, 0x0113, 0, DATA);
	CHECK(!iigs_mm_dispose(f->c.dispatch.mm, dst));
	CHECK(!iigs_mm_dispose(f->c.dispatch.mm, src));
}

static void locator(struct fixture *f)
{
	CHECK(!OK(0101, NORMAL));
	CHECK(!OK(0201, NORMAL));
	CHECK(OK(0401, NORMAL) == 0x0300);
	CHECK(OK(0601, NORMAL) == 1);
	CHECK(!OK(0501, NORMAL));
	f->c.alternate = true;
	CHECK(!OK(0101, EDGE));
	CHECK(!OK(0201, EDGE));
	CHECK(OK(0401, EDGE) == 0x0300);
	CHECK(OK(0601, EDGE) == 1);
	CHECK(!OK(0501, EDGE));
	f->c.alternate = false;
	registration(f);
	guest_tools(f);
	locator_message(f);
	CHECK(iigs_guest_write(f->c.memory, DATA, "\003One", 4));
	f->expect_prompt = f->accept = true;
	CHECK(OK(1101, NORMAL, 10, 0xffff, DATA, DATA, DATA, DATA) == 1 && !f->text);
	CHECK(OK(1201, NORMAL, DATA, DATA, DATA, DATA) == 1 && f->text);
	f->accept = false;
	CHECK(OK(1101, EDGE, 10, 0xffff, DATA, DATA, DATA, DATA) == 2);
	unsigned mounts = f->mounts;
	CHECK(OK(1201, EDGE, IIGS_RAM_SIZE, DATA, DATA, DATA) == 2 && f->mounts == mounts);

	f->c.memory->ram[0x0401] = 0x11;
	f->c.memory->ram[0xe10800] = 0x22;
	uint32_t state = OK(1301, NORMAL);
	CHECK(state && f->text);
	f->c.memory->ram[0x0401] = f->c.memory->ram[0xe10800] = 0;
	CHECK(!OK(1401, NORMAL, state) && !f->text);
	CHECK(f->c.memory->ram[0x0401] == 0x11 && f->c.memory->ram[0xe10800] == 0x22);
	STOP(1401, EDGE, IIGS_DISPATCH_BAD_FRAME, state);
	f->c.memory->page[0x04] = IIGS_PAGE_UNMAPPED;
	ERR(1301, EDGE, IIGS_MM_MEMORY);
	f->c.memory->page[0x04] = 0;
}

static void battery_and_time(struct fixture *f)
{
	CHECK(OK(0c03, NORMAL, 0x20) == 0x28);
	CHECK(!OK(0b03, NORMAL, 0x1283, 0x20));
	CHECK(OK(0c03, NORMAL, 0x20) == 0x83);
	STOP(0c03, EDGE, IIGS_DISPATCH_BAD_FRAME, 256);
	STOP(0b03, EDGE, IIGS_DISPATCH_BAD_FRAME, 0, 252);
	memset(f->c.memory->ram + DATA, 1, 252);
	CHECK(!OK(0903, NORMAL, DATA));
	CHECK(!OK(0a03, NORMAL, DATA + 0x100));
	uint8_t image[256];
	iigs_tools_save_battery(f->c.dispatch.tools, image);
	CHECK(image[0x20] == 1 && iigs_read(image + 252, 4) == 252);
	CHECK(!memcmp(image, f->c.memory->ram + DATA + 0x100, sizeof(image)));
	STOP(0903, EDGE, IIGS_DISPATCH_BAD_FRAME, IIGS_RAM_SIZE - 200);
	STOP(0a03, EDGE, IIGS_DISPATCH_BAD_FRAME, IIGS_RAM_SIZE - 255);
	CHECK(!OK(0b03, NORMAL, 0, 0x34));
	CHECK(!OK(0b03, NORMAL, 0, 0x35));

	CHECK(!OK(0e03, NORMAL, 0x0104, 0x560a, 0x1900));
	CHECK(f->time.year == 1986 && f->time.month == 2 && f->time.day == 5 && f->time.weekday == 4);
	ERR(0e03, EDGE, 0x31, 0x011d, 0x560a, 0x1900);
	CHECK(!OK(0f03, NORMAL, DATA));
	const char expected[] = "02/05/86 10:25:00 AM";
	for (unsigned i = 0; i < sizeof(expected) - 1; ++i)
		CHECK(f->c.memory->ram[DATA + i] == ((uint8_t)expected[i] | 0x80));
	STOP(0f03, EDGE, IIGS_DISPATCH_BAD_FRAME, IIGS_RAM_SIZE - 19);
	struct outcome out = RUN(0d03, NORMAL);
	CHECK(ok_impl(out, 4) == 0x560a1900);
	CHECK(iigs_read(out.bytes + 4, 4) == 0x04000104);
	f->time.year = 1800;
	STOP(0d03, EDGE, IIGS_DISPATCH_MISSING);
	f->time.year = 1986;
}

static void heartbeat(struct fixture *f)
{
	const uint8_t task[] = {0, 0, 0, 0, 2, 0, 0x5a, 0xa5,
		0xa9, 0x55, 0x8f, 0x00, 0x21, 0x02, 0x6b};
	CHECK(iigs_guest_write(f->c.memory, ROUTINE, task, sizeof(task)));
	f->ticks = 20;
	CHECK(OK(2503, NORMAL) == 20);
	uint32_t tick = OK(1603, NORMAL, 5);
	CHECK(tick < IIGS_RAM_SIZE - 3 && iigs_read(f->c.memory->ram + tick, 4) == 20);
	ERR(1603, EDGE, 0x0301, 0xffff);
	CHECK(!OK(1203, NORMAL, ROUTINE));
	ERR(1203, EDGE, 0x0303, ROUTINE);
	ERR(1203, EDGE, 0x0304, IIGS_RAM_SIZE - 3);
	CHECK(!OK(2303, NORMAL, 2));
	CHECK(OK(2903, NORMAL) == 2);
	CHECK(!OK(2303, EDGE, 0) && OK(2903, NORMAL) == 3);
	CHECK(!OK(2303, NORMAL, 12) && OK(2903, NORMAL) == 0x43 && !OK(2303, NORMAL, 13) && OK(2903, NORMAL) == 3);
	CHECK(!OK(2303, EDGE, 1) && !OK(2303, EDGE, 16) && !OK(2303, EDGE, 8) && OK(2903, NORMAL) == 2);
	f->ticks = 21;
	f->c.cpu.fault_address = 0; /* go on after STP */
	f->c.cpu.pc = (uint16_t)(ENTRY + 4);
	f->c.cpu.pbr = (uint8_t)(ENTRY >> 16);
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu));
	CHECK(!f->c.dispatch.guest_depth);
	f->ticks = 22;
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu));
	CHECK(f->c.dispatch.guest_depth == 1);
	CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP);
	CHECK(f->c.memory->ram[0x022100] == 0x55 && !f->c.dispatch.guest_depth);
	CHECK(!OK(1303, NORMAL, ROUTINE));
	ERR(1303, EDGE, 0x0306, ROUTINE);
	CHECK(OK(2903, EDGE) == 0);
	CHECK(!OK(1403, NORMAL));
	f->c.alternate = true;
	CHECK(!OK(1403, EDGE));
	f->c.alternate = false;

	/* Of two tasks that are due at once, the first removes the second. */
	const uint32_t second = ROUTINE + 0x100;
	const uint8_t removing[] = {0, 0, 0, 0, 1, 0, 0x5a, 0xa5, 0xc2, 0x30, 0xf4, second >> 16, 0, 0xf4, (uint8_t)second, (uint8_t)(second >> 8),
		0xa2, 0x03, 0x13, 0x22, 0, 0, 0xe1, 0x6b}; /* REP #$30, PEA twice, LDX DelHeartBeat, JSL $E10000, RTL */
	const uint8_t removed[] = {0, 0, 0, 0, 1, 0, 0x5a, 0xa5, 0xa9, 0x66, 0x8f, 0x00, 0x21, 0x02, 0x6b};
	CHECK(iigs_guest_write(f->c.memory, ROUTINE, removing, sizeof(removing)));
	CHECK(iigs_guest_write(f->c.memory, second, removed, sizeof(removed)));
	CHECK(!OK(1203, NORMAL, ROUTINE) && !OK(1203, NORMAL, second) && !OK(2303, NORMAL, 2));
	CHECK(iigs_read(f->c.memory->ram + ROUTINE, 4) == second && iigs_read(f->c.memory->ram + second, 4) == 0);
	f->ticks = 23;
	for (unsigned i = 0; i < 3; ++i) {
		f->c.cpu.fault_address = 0;
		f->c.cpu.pc = (uint16_t)(ENTRY + 4);
		CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu) && f->c.dispatch.guest_depth == !i);
		CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && !f->c.dispatch.guest_depth);
	}
	CHECK(f->c.memory->ram[0x022100] == 0x55 && iigs_read(f->c.memory->ram + ROUTINE, 4) == 0);
	put(&f->c, ROUTINE, 4, second);
	ERR(1303, EDGE, 0x0305, ROUTINE);
	CHECK(!OK(1403, NORMAL) && OK(2903, NORMAL) == 0);

	/* With the Event Manager active, each blank leaves the mouse in the screen holes. */
	const uint8_t *holes = f->c.memory->ram + 0xe00000;
	const uint16_t limits[] = {0, 639, 0, 199};
	iigs_misc_start_events(f->c.dispatch.tools, f->c.memory, limits);
	f->mouse = true;
	f->x = 700;
	f->y = 100;
	f->down = true;
	++f->ticks;
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu));
	CHECK(holes[0x47c] == (639 & 0xff) && holes[0x57c] == 639 >> 8 && holes[0x4fc] == 100 && !holes[0x5fc] && holes[0x77c] == 0xa0);
	++f->ticks;
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu) && holes[0x77c] == 0xc0);
	f->down = false;
	++f->ticks;
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu) && holes[0x77c] == 0x40);
	iigs_misc_stop_events(f->c.dispatch.tools);
	f->down = true;
	++f->ticks;
	CHECK(iigs_tools_poll(&f->c.dispatch, &f->c.cpu) && holes[0x77c] == 0x40);
	f->mouse = f->down = false;
	f->ticks = UINT64_C(0x100000000);
	CHECK(OK(2503, EDGE) == 0);
}

static void packing(struct fixture *f)
{
	put(&f->c, DATA, 4, DATA + 0x10);
	put(&f->c, DATA + 4, 2, 8);
	memset(f->c.memory->ram + DATA + 0x10, 'A', 8);
	CHECK(OK(2603, NORMAL, DATA, DATA + 4, DATA + 0x100, 8) == 2);
	CHECK(iigs_read(f->c.memory->ram + DATA + 4, 2) == 0);
	CHECK(OK(2603, EDGE, DATA, DATA + 4, DATA + 0x100, 0) == 0);
	put(&f->c, DATA, 4, DATA + 0x20);
	put(&f->c, DATA + 4, 2, 7);
	CHECK(OK(2703, EDGE, DATA + 0x100, 2, DATA, DATA + 4) == 0);
	put(&f->c, DATA + 4, 2, 8);
	CHECK(OK(2703, NORMAL, DATA + 0x100, 2, DATA, DATA + 4) == 2);
	CHECK(!memcmp(f->c.memory->ram + DATA + 0x10, f->c.memory->ram + DATA + 0x20, 8));
	/* Eight of a byte in the packet of a repeated byte, which files have though PackBytes does not make it, and 64 of a byte */
	put(&f->c, DATA, 4, DATA + 0x20);
	put(&f->c, DATA + 4, 2, 76);
	CHECK(iigs_guest_write(f->c.memory, DATA + 0x100, "\x47" "B" "\x01" "12" "\x7f" "C", 7));
	CHECK(OK(2703, NORMAL, DATA + 0x100, 7, DATA, DATA + 4) == 7);
	CHECK(!memcmp(f->c.memory->ram + DATA + 0x20, "BBBBBBBB12CC", 12) && f->c.memory->ram[DATA + 0x20 + 73] == 'C');
	CHECK(iigs_read(f->c.memory->ram + DATA + 4, 2) == 2 && iigs_read(f->c.memory->ram + DATA, 4) == DATA + 0x20 + 74);
	put(&f->c, DATA, 4, DATA + 0x20);
	put(&f->c, DATA + 4, 2, 8);
	CHECK(iigs_guest_write(f->c.memory, DATA + 0x20, "ababc123", 8));
	CHECK(iigs_guest_write(f->c.memory, DATA + 0x30, "abcZ.", 5));
	CHECK(OK(2803, NORMAL, DATA, DATA + 4, DATA + 0x30, 3, DATA + 0x33, 1, DATA + 0x34) == 2);
	CHECK(!memcmp(f->c.memory->ram + DATA + 0x20, "abZ123..", 8));
	CHECK(OK(2803, EDGE, DATA, DATA + 4, DATA + 0x30, 3, DATA + 0x33, 1, DATA + 0x34) == 0xffff);
}

static void misc(struct fixture *f)
{
	CHECK(!OK(0103, NORMAL));
	CHECK(!OK(0203, NORMAL));
	CHECK(OK(0603, NORMAL) == 1);
	CHECK(OK(0403, NORMAL) == 0x0301);
	CHECK(!OK(0303, NORMAL));
	CHECK(!OK(0503, NORMAL));
	f->c.alternate = true;
	CHECK(OK(0603, EDGE) == 0);
	CHECK(!OK(0103, EDGE));
	CHECK(!OK(0203, EDGE));
	CHECK(OK(0403, EDGE) == 0x0301);
	CHECK(!OK(0303, EDGE));
	CHECK(!OK(0503, EDGE));
	f->c.alternate = false;
	battery_and_time(f);
	heartbeat(f);

	CHECK(!OK(1003, NORMAL, 0x1b, ROUTINE));
	STOP(1003, EDGE, IIGS_DISPATCH_BAD_FRAME, 0x100, ROUTINE);
	CHECK(OK(1103, NORMAL, 0x1b) == ROUTINE);
	STOP(1103, EDGE, IIGS_DISPATCH_BAD_FRAME, 0xffff);
	CHECK(!OK(1003, NORMAL, 0x1b, 0));
	/* Each vector has a routine from the start, but not the numbers after table 14-9. */
	CHECK(OK(1103, NORMAL, 0x1b) == 0xe1026c && OK(1103, NORMAL, 0) == 0xe10200 && OK(1103, NORMAL, 0x2a) == 0xe102a8 && !OK(1103, NORMAL, 0x40));
	CHECK(!OK(1003, NORMAL, 0x40, ROUTINE) && OK(1103, NORMAL, 0x40) == ROUTINE);
	/* FWEntry: SETINV leaves $3F in Y. $F801 is no entry. */
	CHECK(OK(2403, NORMAL, 0x12ab, 0x34cd, 0x56ef, 0xfe80) == 0x00cd003f);
	STOP(2403, EDGE, IIGS_DISPATCH_BAD_FRAME, 0, 0, 0, 0xf801);
	CHECK(!OK(2c03, NORMAL) && f->beeps == 1);
	const uint8_t bell[] = {0x18, 0x6b}, silent[] = {0x38, 0x6b}; /* CLC or SEC, RTL */
	CHECK(iigs_guest_write(f->c.memory, ROUTINE, bell, sizeof(bell)));
	CHECK(!OK(1003, NORMAL, 0x1b, ROUTINE));
	CHECK(!OK(2c03, EDGE) && f->beeps == 1);
	CHECK(iigs_guest_write(f->c.memory, ROUTINE, silent, sizeof(silent)));
	CHECK(!OK(2c03, EDGE) && f->beeps == 2);

	struct outcome failure = RUN(1503, NORMAL, 0x1234, 0);
	stopped_impl(failure, IIGS_DISPATCH_SYSTEM_FAILURE);
	CHECK(failure.error == 0x1234);
	STOP(1503, EDGE, IIGS_DISPATCH_BAD_FRAME, 0x1234, IIGS_RAM_SIZE);
	ERR(1803, NORMAL, 0x0302, 0);
	ERR(1803, EDGE, 0x0302, 0xffff);
	CHECK(!OK(1903, NORMAL, 0));
	CHECK(!OK(1903, EDGE, 0xff));
	CHECK(!OK(1e03, NORMAL, 10, 20));
	CHECK(!OK(1e03, EDGE, 0x8000, 0x7fff));
	CHECK(!OK(1c03, NORMAL, 1, 30, 2, 50));
	struct outcome limits = RUN(1d03, NORMAL);
	CHECK(ok_impl(limits, 4) == 0x00020032 && iigs_read(limits.bytes + 4, 4) == 0x0001001e);
	CHECK(!OK(1c03, EDGE, 0x8000, 0x7fff, 0xffff, 0));
	limits = RUN(1d03, EDGE);
	CHECK(ok_impl(limits, 4) == 0xffff0000 && iigs_read(limits.bytes + 4, 4) == 0x80007fff);
	CHECK(!OK(2a03, NORMAL, 1, 30, 2, 50));
	limits = RUN(2b03, NORMAL);
	CHECK(ok_impl(limits, 4) == 0x00020032 && iigs_read(limits.bytes + 4, 4) == 0x0001001e);
	CHECK(!OK(2a03, EDGE, 0x8000, 0x7fff, 0xffff, 0));
	limits = RUN(2b03, EDGE);
	CHECK(ok_impl(limits, 4) == 0xffff0000 && iigs_read(limits.bytes + 4, 4) == 0x80007fff);
	ERR(1703, NORMAL, 0x0309);
	ERR(3303, NORMAL, 0x0309);
	f->c.alternate = true;
	ERR(1703, EDGE, 0x0309);
	ERR(3303, EDGE, 0x0309);
	f->c.alternate = false;
	ERR(1803, NORMAL, 0x0302, 4);
	f->mouse = true;
	f->x = 300;
	f->y = 150;
	CHECK(!OK(1803, NORMAL, 4) && !OK(1903, NORMAL, 1));
	struct outcome place = RUN(1703, NORMAL);
	CHECK(ok_impl(place, 4) == 0x00962001 && iigs_read(place.bytes + 4, 2) == 300);
	f->down = true;
	CHECK(OK(1f03, NORMAL) == 0x80);
	place = RUN(3303, NORMAL);
	CHECK(ok_impl(place, 4) == 0x00968001);
	f->down = false;
	place = RUN(1703, NORMAL);
	CHECK(ok_impl(place, 4) == 0x00964001);
	/* The mouse stays between its clamps, and InitMouse puts the first ones back */
	CHECK(!OK(1c03, NORMAL, 0, 0x4e, 160, 160));
	place = RUN(1703, NORMAL);
	CHECK((ok_impl(place, 4) & 0xffff00ff) == 0x00a00001 && iigs_read(place.bytes + 4, 2) == 0x4e);
	CHECK(!OK(1c03, NORMAL, 0xfff0, 0xffff, 0x1000, 0x8000));
	place = RUN(1703, NORMAL);
	CHECK(ok_impl(place, 4) >> 16 == 0x1000 && iigs_read(place.bytes + 4, 2) == 0xffff);
	CHECK(!OK(1803, NORMAL, 4));
	limits = RUN(1d03, NORMAL);
	CHECK(ok_impl(limits, 4) == 0x000003ff && iigs_read(limits.bytes + 4, 4) == 0x000003ff);
	place = RUN(1703, NORMAL);
	CHECK((ok_impl(place, 4) & 0xffff00ff) == 0x00960000 && iigs_read(place.bytes + 4, 2) == 300);
	CHECK(!OK(1903, NORMAL, 0));
	f->mouse = false;
	CHECK(!OK(1f03, NORMAL));
	CHECK(!OK(1a03, NORMAL));
	CHECK(!OK(1b03, NORMAL));
	f->c.alternate = true;
	CHECK(!OK(1f03, EDGE));
	CHECK(!OK(1a03, EDGE));
	CHECK(!OK(1b03, EDGE));
	f->c.alternate = false;

	uint32_t id = OK(2003, NORMAL, 0x5000);
	CHECK(id >= 0x5001 && id <= 0x50ff);
	ERR(2003, EDGE, 0x0301, 0);
	CHECK(!OK(2203, NORMAL, id));
	CHECK(!OK(2103, NORMAL, id));
	CHECK(!OK(2103, EDGE, id));
	ERR(2203, EDGE, 0x030b, id);

	put(&f->c, DATA + 6, 2, 0xa55a);
	put(&f->c, DATA + 0x16, 2, 0xa55a);
	put(&f->c, DATA, 4, 0);
	CHECK(!OK(2e03, NORMAL, DATA + 0x10, DATA));
	CHECK(iigs_read(f->c.memory->ram + DATA, 4) == DATA + 0x10);
	ERR(2e03, EDGE, 0x0382, DATA + 0x10, DATA);
	CHECK(!OK(2f03, NORMAL, DATA + 0x10, DATA));
	CHECK(iigs_read(f->c.memory->ram + DATA, 4) == 0);
	ERR(2f03, EDGE, 0x0380, DATA + 0x10, DATA);

	/* A queue in a circle that does not have the element ends. */
	put(&f->c, DATA, 4, DATA);
	put(&f->c, DATA + 0x26, 2, 0xa55a);
	ERR(2f03, EDGE, 0x0381, DATA + 0x20, DATA);

	put(&f->c, DATA + 0x100, 4, 0x56781234);
	CHECK(!OK(3003, NORMAL, DATA + 0x100, 4));
	CHECK(!OK(3103, NORMAL, DATA + 0x104, 4));
	CHECK(iigs_read(f->c.memory->ram + DATA + 0x104, 4) == 0x56781234);
	CHECK(!OK(3003, EDGE, IIGS_RAM_SIZE, 0));
	STOP(3103, EDGE, IIGS_DISPATCH_BAD_FRAME, IIGS_RAM_SIZE - 19, 255);
	CHECK(OK(3203, NORMAL) == 20);
	f->c.alternate = true;
	CHECK(OK(3203, EDGE) == 20);
	f->c.alternate = false;
	ERR(3f03, EDGE, 0x0301, 0, 0);
	f->c.dispatch.os = iigs_os_create();
	CHECK(f->c.dispatch.os);
	CHECK(OK(3f03, NORMAL, 0, 0x8000) == 0);
	CHECK(OK(3f03, NORMAL, 0xffff, 0x4000) == 0x8000);
	CHECK(OK(3f03, NORMAL, 0, 0) == 0x4000);
}

static void supply(struct fixture *f, const char *text)
{
	f->device.read = f->device.written = 0;
	f->device.available = (unsigned)strlen(text);
	memcpy(f->device.input, text, strlen(text));
}

static bool written(struct fixture *f, const char *text)
{
	bool equal = f->device.written == strlen(text) && !memcmp(f->device.output, text, strlen(text));
	f->device.written = 0;
	return equal;
}

static void text_settings(struct fixture *f)
{
	CHECK(!OK(010c, NORMAL) && !OK(060c, NORMAL) && !OK(020c, NORMAL) && OK(060c, NORMAL) == 1);
	CHECK(OK(040c, NORMAL) == 0x0300 && !OK(0f01, NORMAL, 12, 0x0300));
	/* The defaults of TextBootInit, and values of which only the low bytes count */
	CHECK(OK(0c0c, NORMAL) == 0x00ff0080 && OK(0d0c, NORMAL) == 0x00ff0080 && OK(0e0c, NORMAL) == 0x00ff0080);
	CHECK(!OK(090c, NORMAL, 0xab7f, 0xcd01) && !OK(0a0c, NORMAL, 0, 0xffff) && !OK(0b0c, NORMAL, 0xabff, 0xcd7f));
	CHECK(OK(0c0c, EDGE) == 0x007f0001 && OK(0d0c, EDGE) == 0xff && OK(0e0c, EDGE) == 0x00ff007f);
	CHECK(!OK(090c, EDGE, 0x7f, 0) && !OK(0a0c, EDGE, 0xff, 0) && !OK(0b0c, EDGE, 0xff, 0));
	CHECK(OK(120c, NORMAL) == 3 && OK(130c, NORMAL) == 3 && OK(140c, NORMAL) == 3);
	CHECK(!OK(0f0c, NORMAL, 0, 2) && !OK(100c, NORMAL, 1, 4) && !OK(110c, NORMAL, 0, 5));
	ERR(0f0c, EDGE, 0x0c01, 3, 0);
	ERR(100c, EDGE, 0x0c01, 3, 0);
	ERR(110c, EDGE, 0x0c01, 0xffff, 0);
	struct outcome device = RUN(130c, EDGE);
	CHECK(ok_impl(device, 4) == 4 && iigs_read(device.bytes + 4, 2) == 1 && OK(120c, EDGE) == 2 && OK(140c, EDGE) == 5);
	/* A BASIC device can only be initialized, read and written. */
	CHECK(!OK(150c, NORMAL, 1) && f->device.action == IIGS_TEXT_INIT && f->device.slot == 4 && f->device.pascal);
	CHECK(!OK(160c, NORMAL, 1, 0x1240) && f->device.action == IIGS_TEXT_CONTROL && f->device.stream == 1 && f->device.byte == 0x40);
	CHECK(!OK(170c, NORMAL, 1, 0x3490) && f->device.action == IIGS_TEXT_STATUS && f->device.byte == 0x90);
	ERR(150c, EDGE, 0x0c01, 3);
	ERR(160c, EDGE, 0x0c01, 0, 0);
	ERR(160c, EDGE, 0x0c02, 3, 0);
	ERR(170c, EDGE, 0x0c02, 3, 0);
}

static void text_writes(struct fixture *f)
{
	supply(f, "");
	CHECK(!OK(180c, NORMAL, 0x1341) && f->device.stream == 1 && !OK(190c, NORMAL, 0x1342) && f->device.stream == 2 && written(f, "AB"));
	memcpy(f->c.memory->ram + DATA, "\002xy", 4);
	/* Output is a Pascal device here, and error output a BASIC one. */
	CHECK(!OK(1a0c, NORMAL, DATA) && written(f, "xy\r\n") && !OK(1b0c, NORMAL, DATA) && written(f, "xy\r"));
	CHECK(!OK(1c0c, NORMAL, DATA) && f->device.stream == 1 && !OK(1d0c, NORMAL, DATA) && f->device.stream == 2 && written(f, "xyxy"));
	CHECK(!OK(1e0c, NORMAL, DATA, 1, 1) && !OK(1f0c, NORMAL, DATA, 2, 1) && !OK(1e0c, NORMAL, DATA, 1, 0) && written(f, "xy"));
	CHECK(!OK(200c, NORMAL, DATA + 1) && !OK(210c, NORMAL, DATA + 2) && !OK(200c, NORMAL, DATA + 3) && written(f, "xyy"));
	CHECK(!OK(0a0c, NORMAL, 0x5f, 0x20) && !OK(180c, NORMAL, 0xc1) && written(f, "a") && !OK(0a0c, NORMAL, 0xff, 0));
	f->c.memory->ram[IIGS_RAM_SIZE - 1] = 'z';
	ERR(1a0c, EDGE, 0x0c40, IIGS_RAM_SIZE - 1);
	ERR(1b0c, EDGE, 0x0c40, UINT32_MAX);
	ERR(1c0c, EDGE, 0x0c40, IIGS_RAM_SIZE);
	ERR(1d0c, EDGE, 0x0c40, IIGS_RAM_SIZE);
	ERR(1e0c, EDGE, 0x0c40, IIGS_RAM_SIZE - 1, 0, 2);
	ERR(1f0c, EDGE, 0x0c40, UINT32_MAX, 0, 1);
	ERR(200c, EDGE, 0x0c40, IIGS_RAM_SIZE - 1);
	ERR(210c, EDGE, 0x0c40, IIGS_RAM_SIZE - 1);
	CHECK(written(f, ""));
	f->device.error = 0x0c05;
	ERR(170c, EDGE, 0x0c05, 1, 0);
	ERR(180c, EDGE, 0x0c05, 'q');
	ERR(190c, EDGE, 0x0c05, 'q');
	ERR(220c, EDGE, 0x0c05, 0);
	f->device.error = 0;
}

static void text_reads(struct fixture *f)
{
	uint8_t *buffer = f->c.memory->ram + DATA + 16;
	supply(f, "\303de");
	CHECK(OK(220c, NORMAL, 0) == 'C' && !OK(230c, NORMAL, DATA, 16, 2, 0) && !memcmp(buffer, "de", 2) && written(f, ""));
	supply(f, "ab\rc");
	CHECK(OK(240c, NORMAL, DATA + 16, 8, '\r', 1) == 3 && !memcmp(buffer, "ab\r", 3) && written(f, "ab\r"));
	CHECK(OK(240c, NORMAL, DATA + 16, 1, '\r', 0) == 1 && buffer[0] == 'c' && !OK(240c, EDGE, DATA + 16, 0, '\r', 0));
	ERR(230c, EDGE, 0x0c40, IIGS_RAM_SIZE - 1, 0, 2, 0);
	ERR(240c, EDGE, 0x0c40, IIGS_RAM_SIZE, 1, '\r', 0);

	/* The processor stops until there is a character, and the call goes on where it was. */
	supply(f, "h");
	STOP(240c, NORMAL, IIGS_DISPATCH_TEXT_INPUT, DATA + 16, 8, '\r', 1);
	CHECK(!iigs_dispatch_resume_text(&f->c.dispatch, &f->c.cpu) && f->c.dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
	CHECK(written(f, "h"));
	supply(f, "i\r");
	CHECK(iigs_dispatch_resume_text(&f->c.dispatch, &f->c.cpu) && iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP);
	CHECK(!f->c.cpu.a && iigs_read(f->c.memory->ram + TOOL_STACK - 1, 2) == 3 && !memcmp(buffer, "hi\r", 3) && written(f, "i\r"));
	CHECK(!iigs_dispatch_resume_text(&f->c.dispatch, &f->c.cpu));
}

/* A driver of the guest: INIT, STATUS and CONTROL store the code, READ returns Q, WRITE stores the character. */
static void text_driver(struct fixture *f)
{
	const uint8_t driver[] = {
		0x80, 13, 0, 0x80, 17, 0, 0x80, 7, 0, 0x80, 4, 0, 0x80, 1, 0, /* BRA to one of the two */
		0x8f, (DATA + 64) & 0xff, (DATA + 64) >> 8 & 0xff, DATA >> 16, 0x6b, /* STA DATA+64, RTL */
		0xea, 0xea, 0xa9, 'Q', 0, 0x6b,
	};
	CHECK(iigs_guest_write(f->c.memory, ROUTINE, driver, sizeof(driver)));
	uint8_t *stored = f->c.memory->ram + DATA + 64;
	for (unsigned i = 0; i < 2; ++i) {
		f->c.alternate = i;
		CHECK(!OK(0f0c, NORMAL, 2, ROUTINE) && !OK(100c, NORMAL, 2, ROUTINE) && !OK(110c, NORMAL, 2, ROUTINE));
		CHECK(OK(120c, NORMAL) == ROUTINE && OK(220c, NORMAL, 1) == 'Q' && *stored == 'Q');
		CHECK(!OK(1a0c, NORMAL, DATA) && *stored == '\r');
		CHECK(!OK(170c, NORMAL, 2, 0x1234) && *stored == 0x34 && !OK(160c, NORMAL, 2, 0x56) && *stored == 0x56);
		CHECK(!OK(230c, NORMAL, DATA + 16, 0, 3, 0) && !memcmp(f->c.memory->ram + DATA + 16, "QQQ", 3));
		CHECK(!f->c.dispatch.guest_depth);
	}
	CHECK(!OK(100c, NORMAL, 2, IIGS_RAM_SIZE - 3));
	ERR(180c, EDGE, 0x0c01, 'q');
	CHECK(!OK(050c, NORMAL) && OK(120c, NORMAL) == 3 && OK(130c, NORMAL) == 3 && OK(140c, NORMAL) == 3);
	CHECK(!OK(030c, NORMAL) && !OK(060c, EDGE) && !OK(010c, EDGE) && !OK(020c, EDGE) && !OK(050c, EDGE) && !OK(030c, EDGE));
	CHECK(OK(040c, EDGE) == 0x0300);
	f->c.alternate = false;
}

/* Toolbox Reference 1, chapter 3, and 3, page 26-2: puzzle and other programs ask the keyboard's microcontroller how it is set. */
static void desktop_bus(struct fixture *f)
{
	const uint8_t *data = f->c.memory->ram + DATA;
	CHECK(!OK(0109, NORMAL) && !OK(0109, EDGE));
	CHECK(!OK(0609, NORMAL) && !OK(0209, NORMAL) && OK(0609, EDGE) == 0xffff);
	CHECK(OK(0409, NORMAL) == 0x0300 && OK(0409, EDGE) == 0x0300);
	/* The configuration is what the battery RAM says, until the program sends another one. */
	put(&f->c, DATA, 4, 0x55555555);
	CHECK(!OK(0a09, NORMAL, 3, DATA, 0x0b));
	CHECK(data[0] == 0x32 && data[1] == 0x21 && data[2] == 0x43 && data[3] == 0x55);
	put(&f->c, DATA + 0x10, 4, 0x00563412);
	CHECK(!OK(0909, NORMAL, 3, DATA + 0x10, 6));
	CHECK(!OK(0a09, NORMAL, 3, DATA, 0x0b) && data[0] == 0x12 && data[1] == 0x34 && data[2] == 0x56);
	/* Set and cleared modes, and no more bytes than are asked for */
	put(&f->c, DATA + 0x10, 1, 0x0c);
	CHECK(!OK(0909, EDGE, 1, DATA + 0x10, 4));
	put(&f->c, DATA + 0x10, 1, 0x04);
	CHECK(!OK(0909, EDGE, 1, DATA + 0x10, 5));
	put(&f->c, DATA, 4, 0x55555555);
	CHECK(!OK(0a09, NORMAL, 1, DATA, 0x0a) && data[0] == 0x08 && data[1] == 0x55);
	CHECK(!OK(0a09, EDGE, 0, DATA, 0x0a) && !OK(0a09, EDGE, 1, DATA, 0x0c) && !data[0]);
	CHECK(!OK(0a09, EDGE, 1, DATA, 0x0d) && data[0] == 6);
	/* Nothing is on the bus; a command that is not known is not completed. */
	CHECK(!OK(0909, EDGE, 0, 0, 0x52));
	ERR(0909, EDGE, 0x0910, 0, 0, 0x11);
	ERR(0909, EDGE, 0x0910, 0, DATA, 4);
	ERR(0a09, EDGE, 0x0910, 1, DATA, 0x0e);
	CHECK(!OK(0509, NORMAL) && !OK(0509, EDGE) && !OK(0609, NORMAL));
	CHECK(!OK(0a09, NORMAL, 3, DATA, 0x0b) && data[1] == 0x21);
	CHECK(!OK(0209, EDGE) && !OK(0309, NORMAL) && !OK(0309, EDGE));
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	struct fixture *f = make_fixture();
	if (!strcmp(argv[1], "locator")) {
		locator(f);
		absent_tool_set(f);
		f->c.coverage[0x18][1] = f->c.coverage[0x19][1] = NORMAL | EDGE; /* check_desk.c tests them. */
		check_coverage(&f->c, 1);
	} else if (!strcmp(argv[1], "misc")) {
		misc(f);
		packing(f);
		check_coverage(&f->c, 3);
	} else if (!strcmp(argv[1], "text")) {
		text_settings(f);
		text_writes(f);
		text_reads(f);
		text_driver(f);
		check_coverage(&f->c, 12);
	} else if (!strcmp(argv[1], "adb")) {
		desktop_bus(f);
		check_coverage(&f->c, 9);
	} else if (!strcmp(argv[1], "packing")) {
		packing(f);
	} else {
		CHECK(!strcmp(argv[1], "random"));
		random_calls(&f->c, 1, 1);
		random_calls(&f->c, 3, 1);
		random_calls(&f->c, 9, 1);
		random_calls(&f->c, 12, 1);
	}
	free_fixture(f);
	return 0;
}
