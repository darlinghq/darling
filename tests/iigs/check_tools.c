// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Tool Locator and the Miscellaneous Tool Set: each call is made by a guest program, through both vectors, with what the manuals
// allow and with what they do not

#include "iigs_os.h"
#include "iigs_tools_internal.h"
#include "iigs_test.h"

#define ENTRY 0x030000u
#define STACK 0x5fffu
#define DATA 0x022000u
#define ROUTINE 0x023000u

enum test_case { NORMAL = 1, EDGE = 2 };

struct fixture {
	struct machine m;
	struct iigs_memory *memory;
	struct iigs_cpu cpu;
	struct iigs_dispatch dispatch;
	struct iigs_clock_time time;
	uint64_t ticks;
	uint16_t missing;
	unsigned mounts, beeps;
	bool accept, alternate, text, expect_prompt, mouse, down;
	uint16_t x, y;
	uint8_t coverage[0x40][4];
	unsigned trapped;
};

struct outcome {
	enum iigs_stop cpu_stop;
	enum iigs_dispatch_stop stop;
	uint16_t selector, error;
	uint8_t bytes[128];
};

static void put(struct fixture *f, uint32_t address, unsigned size, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, size, value);
	CHECK(iigs_guest_write(f->memory, address, bytes, size));
}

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

static struct fixture *make_fixture(void)
{
	struct fixture *f = calloc(1, sizeof(*f));
	CHECK(f);
	f->m = machine();
	f->memory = f->m.memory;
	f->dispatch.mm = f->m.mm;
	struct iigs_tools_host host = {
		.context = f, .missing_toolset = missing, .read_time = read_time, .write_time = write_time, .ticks = ticks, .beep = beep,
		.mouse = mouse, .mount_volume = mount, .battery_checksum = checksum, .text_state = text_state,
	};
	uint8_t battery[256] = {[0x20] = 0x28};
	f->dispatch.tools = iigs_tools_create(host, battery);
	CHECK(f->dispatch.tools);
	f->time = (struct iigs_clock_time){.year = 1986, .month = 2, .day = 5, .hour = 10, .minute = 25};
	return f;
}

static void free_fixture(struct fixture *f)
{
	iigs_tools_destroy(f->dispatch.tools);
	iigs_os_destroy(f->dispatch.os);
	destroy(&f->m);
	free(f);
}

static struct outcome execute(struct fixture *f, enum iigs_call_family family, uint16_t number,
	const struct iigs_call *sig, const uint32_t *args)
{
	uint8_t *ram = f->memory->ram;
	iigs_cpu_reset(&f->cpu, f->memory);
	iigs_dispatch_install(&f->dispatch, &f->cpu);
	f->cpu.e = false;
	f->cpu.p = 0;
	f->cpu.s = STACK;
	f->cpu.x = number;
	f->cpu.pc = (uint16_t)ENTRY;
	f->cpu.pbr = (uint8_t)(ENTRY >> 16);
	unsigned whole = sig->result_bytes;
	f->cpu.s = (uint16_t)(f->cpu.s - whole);
	memset(ram + f->cpu.s + 1, 0, whole);
	for (unsigned i = 0; i < sig->parameter_count; ++i) {
		unsigned size = sig->parameter_bytes[i];
		f->cpu.s = (uint16_t)(f->cpu.s - size);
		iigs_write(ram + f->cpu.s + 1, size, args[i]);
	}
	uint8_t vector = family == IIGS_CALL_USER ? 8 : 0;
	if (f->alternate) {
		/* The alternate entry leaves one RTL address for the dispatch stub. */
		f->cpu.s -= 3;
		iigs_write(ram + f->cpu.s + 1, 3, ENTRY + 3);
		vector |= 4;
	}
	const uint8_t code[] = {0x22, vector, 0, 0xe1, 0xdb};
	memcpy(ram + ENTRY, code, sizeof(code));
	struct outcome out = {.selector = number};
	out.cpu_stop = iigs_cpu_run(&f->cpu, 2000);
	out.stop = f->dispatch.result.stop;
	out.error = out.cpu_stop == IIGS_STOP_STP ? f->cpu.a : f->dispatch.result.error;
	memcpy(out.bytes, ram + STACK + 1 - whole, whole);
	++f->trapped;
	if (out.cpu_stop == IIGS_STOP_STP) {
		uint16_t expected = (uint16_t)(STACK - whole - (f->alternate ? 3 : 0));
		CHECK(f->cpu.s == expected);
		CHECK(!!(f->cpu.p & IIGS_P_C) == !!out.error);
	}
	return out;
}

static struct outcome run(struct fixture *f, uint16_t number, enum test_case test,
	const uint32_t *args, size_t count)
{
	const struct iigs_call *sig = iigs_call_lookup(IIGS_CALL_TOOL, number);
	CHECK(sig && sig->parameter_count == count);
	f->coverage[number >> 8][number & 0xff] |= (uint8_t)test;
	return execute(f, IIGS_CALL_TOOL, number, sig, args);
}

static uint32_t ok_impl(struct outcome out, unsigned size)
{
	if (out.cpu_stop != IIGS_STOP_STP || out.stop != IIGS_DISPATCH_NONE || out.error)
		fprintf(stderr, "%04x stopped with CPU state %d, dispatch state %d, error %04x\n",
			out.selector, out.cpu_stop, out.stop, out.error);
	CHECK(out.cpu_stop == IIGS_STOP_STP && out.stop == IIGS_DISPATCH_NONE && !out.error);
	return iigs_read(out.bytes, size);
}

static void error_impl(struct outcome out, uint16_t error)
{
	CHECK(out.cpu_stop == IIGS_STOP_STP && out.stop == IIGS_DISPATCH_NONE && out.error == error);
}

static void stopped_impl(struct outcome out, enum iigs_dispatch_stop stop)
{
	CHECK(out.cpu_stop == IIGS_STOP_TRAP && out.stop == stop);
}

#define TOOL_ARGS(...) ((const uint32_t[]){0, ##__VA_ARGS__})
#define RUN(n, t, ...) run(f, 0x##n, t, TOOL_ARGS(__VA_ARGS__) + 1, \
	sizeof(TOOL_ARGS(__VA_ARGS__)) / sizeof(uint32_t) - 1)
#define OK(n, t, ...) ok_impl(RUN(n, t, ##__VA_ARGS__), 4)
#define ERR(n, t, e, ...) error_impl(RUN(n, t, ##__VA_ARGS__), e)
#define STOP(n, t, s, ...) stopped_impl(RUN(n, t, ##__VA_ARGS__), s)

static void registration(struct fixture *f)
{
	static const struct iigs_handler_table table;
	CHECK(!iigs_dispatch_register(&f->dispatch, 1, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(!iigs_dispatch_register(&f->dispatch, 3, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(iigs_dispatch_register(&f->dispatch, 0x7f, (struct iigs_toolset){0x0201, &table, NULL}));
	CHECK(!OK(0f01, NORMAL, 0x7f, 0x0201));
	ERR(0f01, EDGE, 0x10, 0x7f, 0x0202);
	CHECK(!f->missing);
	ERR(0f01, EDGE, 1, 0x110, 0);
	CHECK(f->missing == 0x110);
	CHECK(!OK(0f01, NORMAL, 1, 0x0300) && !OK(0f01, NORMAL, 2, 0x0301) && !OK(0f01, NORMAL, 3, 0x0301));
	ERR(0f01, EDGE, 0x10, 3, 0x0302);
	put(f, DATA, 2, 2);
	put(f, DATA + 2, 2, 1);
	put(f, DATA + 4, 2, 0x0300);
	put(f, DATA + 6, 2, 0x7f);
	put(f, DATA + 8, 2, 0x0200);
	CHECK(!OK(0e01, NORMAL, DATA));
	put(f, DATA + 6, 2, 0x2a);
	ERR(0e01, EDGE, 1, DATA);
	CHECK(f->missing == 0x2a);
	ERR(0e01, EDGE, 1, IIGS_RAM_SIZE - 1);
	CHECK(!OK(1001, NORMAL, 0x7f));
	ERR(1001, EDGE, 1, 0xff);
}

static void guest_tools(struct fixture *f)
{
	struct iigs_memory *memory = f->memory;
	const uint8_t boot[] = {0xa2, 0, 0, 0xa0, 0, 0, 0x5c, 0x84, 0x01, 0xe1}; /* LDX #0, LDY #0, JMP ToStrip */
	CHECK(iigs_guest_write(memory, ROUTINE, boot, sizeof(boot)));
	/* The low word of the work area is the result: STA 7,S, above two return addresses. */
	const uint8_t function[] = {0x83, 7, 0xa2, 0, 0, 0xa0, 0, 0, 0x5c, 0x84, 0x01, 0xe1};
	CHECK(iigs_guest_write(memory, ROUTINE + 0x20, function, sizeof(function)));
	/* A word of parameters is taken off, and an error returned: LDX #$2301, LDY #2, JMP ToBusyStrip. */
	const uint8_t failing[] = {0xa2, 1, 0x23, 0xa0, 2, 0, 0x5c, 0x80, 0x01, 0xe1};
	CHECK(iigs_guest_write(memory, ROUTINE + 0x40, failing, sizeof(failing)));
	put(f, DATA, 4, 11);
	put(f, DATA + 4, 4, ROUTINE - 1);
	put(f, DATA + 36, 4, ROUTINE + 0x20 - 1);
	put(f, DATA + 40, 4, ROUTINE + 0x40 - 1);
	CHECK(!OK(0a01, NORMAL, 0x8000, 1, DATA));
	ERR(0a01, EDGE, 1, 0x8000, 1, IIGS_RAM_SIZE - 3);
	ERR(0a01, EDGE, 1, 0x4000, 1, DATA);
	ERR(0a01, EDGE, 1, 0x8000, 0x100, DATA);
	CHECK(OK(0901, NORMAL, 0x8000, 1) == DATA);
	/* The table of our own tool set has one routine for each function. */
	uint32_t native = OK(0901, NORMAL, 0, 1);
	CHECK(native && iigs_read(memory->ram + native, 4) == 0x18 && OK(0901, NORMAL, 0, 1) == native);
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
		f->alternate = i;
		CHECK(ok_impl(execute(f, IIGS_CALL_USER, 0x0901, &result, NULL), 2) == ((DATA + 0x80) & 0xffff));
		error_impl(execute(f, IIGS_CALL_USER, 0x0a01, &parameter, &argument), 0x2301);
	}
	f->alternate = false;
	stopped_impl(execute(f, IIGS_CALL_USER, 0x0c01, &result, NULL), IIGS_DISPATCH_MISSING);

	/* A table for a system's tool set that replaces two functions; the others stay. MTVersion is then the program's, for LoadOneTool too. */
	const uint8_t version[] = {0xa9, 0x00, 0x09, 0x83, 7, 0xa9, 0, 0, 0x18, 0x6b}; /* LDA #$900, STA 7,S, LDA #0, CLC, RTL */
	CHECK(iigs_guest_write(memory, ROUTINE + 0x60, version, sizeof(version)));
	memset(memory->ram + DATA + 0x100, 0, 28);
	put(f, DATA + 0x100, 4, 7);
	put(f, DATA + 0x104, 4, ROUTINE - 1);
	CHECK(!OK(0a01, NORMAL, 0, 3, DATA + 0x100));
	CHECK(OK(0403, NORMAL) == 0x0301 && !OK(0203, NORMAL) && OK(0603, NORMAL) == 1 && OK(2503, NORMAL) == 0);
	CHECK(iigs_read(memory->ram + DATA + 0x110, 4) != 0);
	put(f, DATA + 0x110, 4, ROUTINE + 0x60 - 1);
	CHECK(OK(0403, NORMAL) == 0x0900 && !OK(0f01, NORMAL, 3, 0x0900));
	ERR(0f01, EDGE, 0x10, 3, 0x0901);
	put(f, DATA + 0x200, 2, 2);
	put(f, DATA + 0x202, 4, 0x08000003);
	put(f, DATA + 0x206, 4, 0x09010003);
	ERR(0e01, EDGE, 0x10, DATA + 0x200);
	CHECK(!f->dispatch.guest_depth);

	/* The default tables come back with TLShutDown. */
	CHECK(!OK(1601, NORMAL) && !OK(0301, NORMAL) && OK(0403, NORMAL) == 0x0900);
	ERR(0901, EDGE, 1, 0x8000, 1);
	f->alternate = true;
	CHECK(!OK(1601, EDGE) && !OK(0301, EDGE));
	f->alternate = false;
	put(f, DATA + 0x100, 4, 0);
	CHECK(!OK(0a01, NORMAL, 0, 3, DATA + 0x100) && !OK(1601, NORMAL) && !OK(0301, NORMAL) && OK(0403, NORMAL) == 0x0301);
}

static void locator_message(struct fixture *f)
{
	uint32_t src, dst;
	CHECK(iigs_mm_allocate(f->dispatch.mm, 10, f->m.id, IIGS_MM_LOCKED, 0, &src) == 0);
	CHECK(iigs_mm_allocate(f->dispatch.mm, 1, f->m.id, 0, 0, &dst) == 0);
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(f->dispatch.mm, src, &block));
	put(f, block.address + 6, 4, 0x11223344);
	CHECK(!OK(1501, NORMAL, 1, 17, src));
	CHECK(!OK(1501, NORMAL, 2, 17, dst));
	CHECK(iigs_mm_info(f->dispatch.mm, dst, &block) && block.size == 10);
	CHECK(iigs_read(f->memory->ram + block.address + 4, 2) == 17);
	CHECK(iigs_read(f->memory->ram + block.address + 6, 4) == 0x11223344);
	CHECK(!OK(1501, NORMAL, 3, 17, 0xffffffff));
	ERR(1501, EDGE, 0x0111, 2, 17, dst);
	ERR(1501, EDGE, IIGS_MM_HANDLE, 1, 17, 0xffffffff);
	const uint8_t name[] = {6, 0, 2, 'I' | 0x80, 'D', 0x55};
	CHECK(iigs_guest_write(f->memory, DATA, name, sizeof(name)));
	uint32_t created = OK(1701, NORMAL, 1, DATA);
	CHECK(created >> 16 == 1);
	put(f, DATA + 3, 1, 'I');
	CHECK(OK(1701, NORMAL, 0, DATA) == (created & 0xffff));
	CHECK(!OK(1501, NORMAL, 2, created & 0xffff, dst));
	CHECK(iigs_mm_info(f->dispatch.mm, dst, &block) && block.size == 7);
	CHECK(f->memory->ram[block.address + 6] == 0x55);
	put(f, DATA + 2, 1, 65);
	ERR(1701, EDGE, 0x0113, 0, DATA);
	CHECK(!iigs_mm_dispose(f->dispatch.mm, dst));
	CHECK(!iigs_mm_dispose(f->dispatch.mm, src));
}

static void locator(struct fixture *f)
{
	CHECK(!OK(0101, NORMAL));
	CHECK(!OK(0201, NORMAL));
	CHECK(OK(0401, NORMAL) == 0x0300);
	CHECK(OK(0601, NORMAL) == 1);
	CHECK(!OK(0501, NORMAL));
	f->alternate = true;
	CHECK(!OK(0101, EDGE));
	CHECK(!OK(0201, EDGE));
	CHECK(OK(0401, EDGE) == 0x0300);
	CHECK(OK(0601, EDGE) == 1);
	CHECK(!OK(0501, EDGE));
	f->alternate = false;
	registration(f);
	guest_tools(f);
	locator_message(f);
	CHECK(iigs_guest_write(f->memory, DATA, "\003One", 4));
	f->expect_prompt = f->accept = true;
	CHECK(OK(1101, NORMAL, 10, 0xffff, DATA, DATA, DATA, DATA) == 1 && !f->text);
	CHECK(OK(1201, NORMAL, DATA, DATA, DATA, DATA) == 1 && f->text);
	f->accept = false;
	CHECK(OK(1101, EDGE, 10, 0xffff, DATA, DATA, DATA, DATA) == 2);
	unsigned mounts = f->mounts;
	CHECK(OK(1201, EDGE, IIGS_RAM_SIZE, DATA, DATA, DATA) == 2 && f->mounts == mounts);

	f->memory->ram[0x0401] = 0x11;
	f->memory->ram[0xe10800] = 0x22;
	uint32_t state = OK(1301, NORMAL);
	CHECK(state && f->text);
	f->memory->ram[0x0401] = f->memory->ram[0xe10800] = 0;
	CHECK(!OK(1401, NORMAL, state) && !f->text);
	CHECK(f->memory->ram[0x0401] == 0x11 && f->memory->ram[0xe10800] == 0x22);
	STOP(1401, EDGE, IIGS_DISPATCH_BAD_FRAME, state);
	f->memory->page[0x04] = IIGS_PAGE_UNMAPPED;
	ERR(1301, EDGE, IIGS_MM_MEMORY);
	f->memory->page[0x04] = 0;
}

static void battery_and_time(struct fixture *f)
{
	CHECK(OK(0c03, NORMAL, 0x20) == 0x28);
	CHECK(!OK(0b03, NORMAL, 0x1283, 0x20));
	CHECK(OK(0c03, NORMAL, 0x20) == 0x83);
	STOP(0c03, EDGE, IIGS_DISPATCH_BAD_FRAME, 256);
	STOP(0b03, EDGE, IIGS_DISPATCH_BAD_FRAME, 0, 252);
	memset(f->memory->ram + DATA, 1, 252);
	CHECK(!OK(0903, NORMAL, DATA));
	CHECK(!OK(0a03, NORMAL, DATA + 0x100));
	uint8_t image[256];
	iigs_tools_save_battery(f->dispatch.tools, image);
	CHECK(image[0x20] == 1 && iigs_read(image + 252, 4) == 252);
	CHECK(!memcmp(image, f->memory->ram + DATA + 0x100, sizeof(image)));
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
		CHECK(f->memory->ram[DATA + i] == ((uint8_t)expected[i] | 0x80));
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
	CHECK(iigs_guest_write(f->memory, ROUTINE, task, sizeof(task)));
	f->ticks = 20;
	CHECK(OK(2503, NORMAL) == 20);
	uint32_t tick = OK(1603, NORMAL, 5);
	CHECK(tick < IIGS_RAM_SIZE - 3 && iigs_read(f->memory->ram + tick, 4) == 20);
	ERR(1603, EDGE, 0x0301, 0xffff);
	CHECK(!OK(1203, NORMAL, ROUTINE));
	ERR(1203, EDGE, 0x0303, ROUTINE);
	ERR(1203, EDGE, 0x0304, IIGS_RAM_SIZE - 3);
	CHECK(!OK(2303, NORMAL, 2));
	CHECK(OK(2903, NORMAL) == 2);
	CHECK(!OK(2303, EDGE, 0) && OK(2903, NORMAL) == 3);
	CHECK(!OK(2303, EDGE, 1) && !OK(2303, EDGE, 16) && !OK(2303, EDGE, 8) && OK(2903, NORMAL) == 2);
	f->ticks = 21;
	f->cpu.fault_address = 0; /* go on after STP */
	f->cpu.pc = (uint16_t)(ENTRY + 4);
	f->cpu.pbr = (uint8_t)(ENTRY >> 16);
	CHECK(iigs_tools_poll(&f->dispatch, &f->cpu));
	CHECK(!f->dispatch.guest_depth);
	f->ticks = 22;
	CHECK(iigs_tools_poll(&f->dispatch, &f->cpu));
	CHECK(f->dispatch.guest_depth == 1);
	CHECK(iigs_cpu_run(&f->cpu, 1000) == IIGS_STOP_STP);
	CHECK(f->memory->ram[0x022100] == 0x55 && !f->dispatch.guest_depth);
	CHECK(!OK(1303, NORMAL, ROUTINE));
	ERR(1303, EDGE, 0x0306, ROUTINE);
	CHECK(OK(2903, EDGE) == 0);
	CHECK(!OK(1403, NORMAL));
	f->alternate = true;
	CHECK(!OK(1403, EDGE));
	f->alternate = false;

	/* Of two tasks that are due at once, the first removes the second. */
	const uint32_t second = ROUTINE + 0x100;
	const uint8_t removing[] = {0, 0, 0, 0, 1, 0, 0x5a, 0xa5, 0xc2, 0x30, 0xf4, second >> 16, 0, 0xf4, (uint8_t)second, (uint8_t)(second >> 8),
		0xa2, 0x03, 0x13, 0x22, 0, 0, 0xe1, 0x6b}; /* REP #$30, PEA twice, LDX DelHeartBeat, JSL $E10000, RTL */
	const uint8_t removed[] = {0, 0, 0, 0, 1, 0, 0x5a, 0xa5, 0xa9, 0x66, 0x8f, 0x00, 0x21, 0x02, 0x6b};
	CHECK(iigs_guest_write(f->memory, ROUTINE, removing, sizeof(removing)));
	CHECK(iigs_guest_write(f->memory, second, removed, sizeof(removed)));
	CHECK(!OK(1203, NORMAL, ROUTINE) && !OK(1203, NORMAL, second) && !OK(2303, NORMAL, 2));
	CHECK(iigs_read(f->memory->ram + ROUTINE, 4) == second && iigs_read(f->memory->ram + second, 4) == 0);
	f->ticks = 23;
	for (unsigned i = 0; i < 3; ++i) {
		f->cpu.fault_address = 0;
		f->cpu.pc = (uint16_t)(ENTRY + 4);
		CHECK(iigs_tools_poll(&f->dispatch, &f->cpu) && f->dispatch.guest_depth == !i);
		CHECK(iigs_cpu_run(&f->cpu, 1000) == IIGS_STOP_STP && !f->dispatch.guest_depth);
	}
	CHECK(f->memory->ram[0x022100] == 0x55 && iigs_read(f->memory->ram + ROUTINE, 4) == 0);
	put(f, ROUTINE, 4, second);
	ERR(1303, EDGE, 0x0305, ROUTINE);
	CHECK(!OK(1403, NORMAL) && OK(2903, NORMAL) == 0);
	f->ticks = UINT64_C(0x100000000);
	CHECK(OK(2503, EDGE) == 0);
}

static void packing(struct fixture *f)
{
	put(f, DATA, 4, DATA + 0x10);
	put(f, DATA + 4, 2, 8);
	memset(f->memory->ram + DATA + 0x10, 'A', 8);
	CHECK(OK(2603, NORMAL, DATA, DATA + 4, DATA + 0x100, 8) == 2);
	CHECK(iigs_read(f->memory->ram + DATA + 4, 2) == 0);
	CHECK(OK(2603, EDGE, DATA, DATA + 4, DATA + 0x100, 0) == 0);
	put(f, DATA, 4, DATA + 0x20);
	put(f, DATA + 4, 2, 7);
	CHECK(OK(2703, EDGE, DATA + 0x100, 2, DATA, DATA + 4) == 0);
	put(f, DATA + 4, 2, 8);
	CHECK(OK(2703, NORMAL, DATA + 0x100, 2, DATA, DATA + 4) == 2);
	CHECK(!memcmp(f->memory->ram + DATA + 0x10, f->memory->ram + DATA + 0x20, 8));
	/* Eight of a byte in the packet of a repeated byte, which files have though PackBytes does not make it, and 64 of a byte */
	put(f, DATA, 4, DATA + 0x20);
	put(f, DATA + 4, 2, 76);
	CHECK(iigs_guest_write(f->memory, DATA + 0x100, "\x47" "B" "\x01" "12" "\x7f" "C", 7));
	CHECK(OK(2703, NORMAL, DATA + 0x100, 7, DATA, DATA + 4) == 7);
	CHECK(!memcmp(f->memory->ram + DATA + 0x20, "BBBBBBBB12CC", 12) && f->memory->ram[DATA + 0x20 + 73] == 'C');
	CHECK(iigs_read(f->memory->ram + DATA + 4, 2) == 2 && iigs_read(f->memory->ram + DATA, 4) == DATA + 0x20 + 74);
	put(f, DATA, 4, DATA + 0x20);
	put(f, DATA + 4, 2, 8);
	CHECK(iigs_guest_write(f->memory, DATA + 0x20, "ababc123", 8));
	CHECK(iigs_guest_write(f->memory, DATA + 0x30, "abcZ.", 5));
	CHECK(OK(2803, NORMAL, DATA, DATA + 4, DATA + 0x30, 3, DATA + 0x33, 1, DATA + 0x34) == 2);
	CHECK(!memcmp(f->memory->ram + DATA + 0x20, "abZ123..", 8));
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
	f->alternate = true;
	CHECK(OK(0603, EDGE) == 0);
	CHECK(!OK(0103, EDGE));
	CHECK(!OK(0203, EDGE));
	CHECK(OK(0403, EDGE) == 0x0301);
	CHECK(!OK(0303, EDGE));
	CHECK(!OK(0503, EDGE));
	f->alternate = false;
	battery_and_time(f);
	heartbeat(f);

	CHECK(!OK(1003, NORMAL, 0x1b, ROUTINE));
	STOP(1003, EDGE, IIGS_DISPATCH_BAD_FRAME, 0x100, ROUTINE);
	CHECK(OK(1103, NORMAL, 0x1b) == ROUTINE);
	STOP(1103, EDGE, IIGS_DISPATCH_BAD_FRAME, 0xffff);
	CHECK(!OK(1003, NORMAL, 0x1b, 0));
	CHECK(!OK(2c03, NORMAL) && f->beeps == 1);
	const uint8_t bell[] = {0x18, 0x6b}, silent[] = {0x38, 0x6b}; /* CLC or SEC, RTL */
	CHECK(iigs_guest_write(f->memory, ROUTINE, bell, sizeof(bell)));
	CHECK(!OK(1003, NORMAL, 0x1b, ROUTINE));
	CHECK(!OK(2c03, EDGE) && f->beeps == 1);
	CHECK(iigs_guest_write(f->memory, ROUTINE, silent, sizeof(silent)));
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
	f->alternate = true;
	ERR(1703, EDGE, 0x0309);
	ERR(3303, EDGE, 0x0309);
	f->alternate = false;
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
	f->alternate = true;
	CHECK(!OK(1f03, EDGE));
	CHECK(!OK(1a03, EDGE));
	CHECK(!OK(1b03, EDGE));
	f->alternate = false;

	uint32_t id = OK(2003, NORMAL, 0x5000);
	CHECK(id >= 0x5001 && id <= 0x50ff);
	ERR(2003, EDGE, 0x0301, 0);
	CHECK(!OK(2203, NORMAL, id));
	CHECK(!OK(2103, NORMAL, id));
	CHECK(!OK(2103, EDGE, id));
	ERR(2203, EDGE, 0x030b, id);

	put(f, DATA + 6, 2, 0xa55a);
	put(f, DATA + 0x16, 2, 0xa55a);
	put(f, DATA, 4, 0);
	CHECK(!OK(2e03, NORMAL, DATA + 0x10, DATA));
	CHECK(iigs_read(f->memory->ram + DATA, 4) == DATA + 0x10);
	ERR(2e03, EDGE, 0x0382, DATA + 0x10, DATA);
	CHECK(!OK(2f03, NORMAL, DATA + 0x10, DATA));
	CHECK(iigs_read(f->memory->ram + DATA, 4) == 0);
	ERR(2f03, EDGE, 0x0380, DATA + 0x10, DATA);

	/* A queue in a circle that does not have the element ends. */
	put(f, DATA, 4, DATA);
	put(f, DATA + 0x26, 2, 0xa55a);
	ERR(2f03, EDGE, 0x0381, DATA + 0x20, DATA);

	put(f, DATA + 0x100, 4, 0x56781234);
	CHECK(!OK(3003, NORMAL, DATA + 0x100, 4));
	CHECK(!OK(3103, NORMAL, DATA + 0x104, 4));
	CHECK(iigs_read(f->memory->ram + DATA + 0x104, 4) == 0x56781234);
	CHECK(!OK(3003, EDGE, IIGS_RAM_SIZE, 0));
	STOP(3103, EDGE, IIGS_DISPATCH_BAD_FRAME, IIGS_RAM_SIZE - 19, 255);
	CHECK(OK(3203, NORMAL) == 20);
	f->alternate = true;
	CHECK(OK(3203, EDGE) == 20);
	f->alternate = false;
	ERR(3f03, EDGE, 0x0301, 0, 0);
	f->dispatch.os = iigs_os_create();
	CHECK(f->dispatch.os);
	CHECK(OK(3f03, NORMAL, 0, 0x8000) == 0);
	CHECK(OK(3f03, NORMAL, 0xffff, 0x4000) == 0x8000);
	CHECK(OK(3f03, NORMAL, 0, 0) == 0x4000);
}

static void check_coverage(struct fixture *f, unsigned set)
{
	unsigned covered = 0;
	for (unsigned fn = 0; fn < 0x40; ++fn) {
		const struct iigs_call *call = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)((fn << 8) | set));
		if (call) {
			if (f->coverage[fn][set] != (NORMAL | EDGE))
				fprintf(stderr, "%04x %s has missing cases\n", call->number, call->name);
			CHECK(f->coverage[fn][set] == (NORMAL | EDGE));
			++covered;
		}
	}
	printf("Toolset %02x: %u implemented calls with normal and edge cases, %u trap invocations\n",
		set, covered, f->trapped);
}

static void random_blocks(struct fixture *f)
{
	const struct iigs_call *calls[128];
	size_t call_count = 0;
	for (unsigned set = 1; set <= 3; set += 2)
		for (unsigned fn = 0; fn < 0x40; ++fn) {
			const struct iigs_call *call = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)((fn << 8) | set));
			if (call)
				{
				CHECK(call_count < sizeof(calls) / sizeof(*calls));
				calls[call_count++] = call;
			}
		}
	uint32_t seed = 0x1234af7b;
	for (unsigned test = 0; test < 100000; ++test) {
		const struct iigs_call *sig = calls[random_value(&seed) % call_count];
		uint32_t args[32];
		for (unsigned i = 0; i < sig->parameter_count; ++i) {
			uint32_t value = random_value(&seed);
			args[i] = value;
			if (sig->parameter_bytes[i] == 4 && value % 3 == 0)
				args[i] = value & 0xffffff;
			if (sig->parameter_bytes[i] == 4 && value % 3 == 1)
				args[i] = IIGS_RAM_SIZE - (value & 0xffu) + 32;
		}
		size_t i = random_value(&seed) & 255;
		f->memory->ram[IIGS_RAM_SIZE - 256 + i] = (uint8_t)random_value(&seed);
		f->alternate = (random_value(&seed) & 1) != 0;
		struct outcome out = execute(f, IIGS_CALL_TOOL, sig->number, sig, args);
		CHECK(out.cpu_stop >= IIGS_STOP_BUDGET && out.cpu_stop <= IIGS_STOP_FAULT);
		/* What the bell vector points to can run to the cycle budget. The next block starts a fresh CPU frame. */
		f->dispatch.guest_depth = 0;
	}
	CHECK(f->trapped == 100000);
	printf("%u random parameter blocks across %zu known call signatures\n", f->trapped, call_count);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	struct fixture *f = make_fixture();
	if (!strcmp(argv[1], "locator")) {
		locator(f);
		check_coverage(f, 1);
	} else if (!strcmp(argv[1], "misc")) {
		misc(f);
		packing(f);
		check_coverage(f, 3);
	} else if (!strcmp(argv[1], "packing")) {
		packing(f);
	} else {
		CHECK(!strcmp(argv[1], "random"));
		random_blocks(f);
	}
	free_fixture(f);
	return 0;
}
