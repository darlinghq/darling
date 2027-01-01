// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The dispatcher: small guest programs run on the processor and call the Memory Manager as the manuals say, and the frames that
// they cannot make by themselves are written into memory.

#include "iigs_handlers.h"
#include "iigs_test.h"

#define CODE 0x020400u
#define CALLBACK 0x026000u
#define STACK 0x3000u
#define BLOCK 0x050000u

static const uint8_t allocate_program[] = {
	0xf4, 0, 0, 0xf4, 0, 0,               /* PEA twice: space for the handle */
	0xf4, 0, 0, 0xf4, 0, 2,               /* a size of $200 */
	0xf4, 0x01, 0x10,                     /* the first ID of the type $1000 */
	0xf4, IIGS_MM_ADDRESS, 0,
	0xf4, BLOCK >> 16, 0, 0xf4, 0, 0,
	0xa2, 0x02, 0x09, 0x22, 0, 0, 0xe1,   /* LDX NewHandle, JSL $E10000 */
	0xdb,                                 /* STP */
};

struct system {
	struct machine m;
	struct iigs_dispatch dispatch;
	struct iigs_cpu cpu;
};

static struct system *start(void)
{
	struct system *s = calloc(1, sizeof(*s));
	CHECK(s);
	s->m = machine();
	s->dispatch.mm = s->m.mm;
	return s;
}

static void finish(struct system *s)
{
	destroy(&s->m);
	free(s);
}

/* Run a program from CODE, in the full native mode, until the processor stops. */
static enum iigs_stop run(struct system *s, const uint8_t *bytes, uint32_t size)
{
	CHECK(iigs_guest_write(s->m.memory, CODE, bytes, size));
	s->cpu = (struct iigs_cpu){.memory = s->m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16};
	iigs_dispatch_install(&s->dispatch, &s->cpu);
	return iigs_cpu_run(&s->cpu, 1000);
}

/* Have the processor at a vector, with this stack. */
static void enter(struct system *s, uint32_t vector, uint16_t number, uint16_t stack)
{
	s->cpu = (struct iigs_cpu){.memory = s->m.memory, .s = stack, .x = number, .pc = (uint16_t)vector, .pbr = (uint8_t)(vector >> 16)};
}

static uint16_t eight_bytes(struct iigs_invocation *call)
{
	const uint8_t bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	CHECK(call->context == &call->dispatch->mm && !iigs_tool_result(call, bytes, 4));
	CHECK(iigs_tool_result(call, bytes, sizeof(bytes)));
	return 0;
}

/* Parameters that are not in the table, as those of SANE: one word that the program has pushed before the others */
static uint16_t in_registers(struct iigs_invocation *call)
{
	uint8_t word[2];
	CHECK(iigs_tool_stack(call, 0, word, sizeof(word)) && iigs_read(word, 2) == 0xabcd);
	call->extra_bytes = 2;
	call->registers.set = true;
	call->registers.x = 0x1234;
	call->registers.y = 0x5678;
	call->registers.mask = IIGS_P_Z | IIGS_P_N;
	call->registers.status = IIGS_P_N | IIGS_P_V;
	return 0;
}

/* Tool sets that the embedder adds. The table has no rows for them here, so the calls start at the return of a routine of the guest. */
static void registered(void)
{
	struct system *s = start();
	static const iigs_handler functions[] = {[9] = eight_bytes, [10] = in_registers};
	static const struct iigs_handler_table handlers = IIGS_HANDLER_TABLE(functions), none = {0};
	const struct iigs_toolset toolset = {.version = 0x0302, .handlers = &handlers, .context = &s->dispatch.mm};
	const struct iigs_call version = {IIGS_CALL_TOOL, 0x04fe, "Version", 2, 0, {0}}, eight = {IIGS_CALL_TOOL, 0x09fe, "Eight", 8, 1, {2}};
	const struct iigs_call registers = {IIGS_CALL_TOOL, 0x0afe, "Registers", 0, 1, {2}}, absent = {IIGS_CALL_TOOL, 0x0bfe, "Absent", 0, 0, {0}};

	CHECK(!iigs_handler_for(&s->dispatch, &version) && !iigs_handler_for(&s->dispatch, &eight));
	CHECK(!iigs_dispatch_register(&s->dispatch, 0, toolset) && !iigs_dispatch_register(&s->dispatch, 2, toolset));
	CHECK(!iigs_dispatch_register(&s->dispatch, 0xfe, (struct iigs_toolset){.version = 1}));
	CHECK(!iigs_dispatch_register(&s->dispatch, 0xfe, (struct iigs_toolset){.handlers = &none}));
	CHECK(iigs_dispatch_register(&s->dispatch, 0xfe, toolset) && !iigs_dispatch_register(&s->dispatch, 0xfe, toolset));
	CHECK(iigs_handler_for(&s->dispatch, &eight) == eight_bytes && !iigs_handler_for(&s->dispatch, &absent));

	const struct {
		const struct iigs_call *row;
		uint32_t vector;
		unsigned parameters, extra;
	} calls[] = {{&version, 0xe10000, 0, 0}, {&eight, 0xe10000, 2, 0}, {&eight, 0xe10004, 2, 0}, {&registers, 0xe10000, 2, 2}, {&registers, 0xe10004, 2, 2}};
	for (size_t i = 0; i < sizeof(calls) / sizeof(*calls); ++i) {
		struct iigs_cpu *cpu = &s->cpu;
		uint8_t *ram = s->m.memory->ram;
		unsigned header = calls[i].vector & 4 ? 6 : 3, parameters = calls[i].parameters + calls[i].extra;
		enter(s, calls[i].vector, calls[i].row->number, 0x2000);
		iigs_dispatch_install(&s->dispatch, cpu);
		cpu->p = IIGS_P_Z | IIGS_P_D | IIGS_P_C;
		iigs_write(ram + 0x2001, 3, CODE - 1);
		if (header == 6)
			iigs_write(ram + 0x2004, 3, CODE - 1);
		iigs_write(ram + 0x2001 + header, 2, 0x1111);
		iigs_write(ram + 0x2003 + header, 2, 0xabcd);
		s->dispatch.result = (struct iigs_dispatch_result){.vector = calls[i].vector, .number = calls[i].row->number, .call = calls[i].row,
			.stack_size = calls[i].parameters + calls[i].row->result_bytes};
		ram[CALLBACK] = 0x6b;
		struct iigs_guest_request request = {.target = CALLBACK, .resume = iigs_handler_for(&s->dispatch, calls[i].row)};
		CHECK(iigs_guest_enter(&s->dispatch, cpu, &request));
		CHECK(iigs_cpu_run(cpu, 1) != IIGS_STOP_TRAP && iigs_dispatch_trap(&s->dispatch, cpu));
		CHECK(cpu->pbr == CODE >> 16 && cpu->pc == (uint16_t)CODE && cpu->a == 0 && !(cpu->p & (IIGS_P_C | IIGS_P_D)));
		/* Of two return addresses the outer one is still on the stack. */
		CHECK(cpu->s == 0x2003 + parameters);
		uint32_t answer = 0x2001 + header + parameters;
		if (calls[i].row == &version)
			CHECK(iigs_read(ram + answer, 2) == 0x0302);
		if (calls[i].row == &eight)
			CHECK(iigs_read(ram + answer, 4) == 0x04030201 && iigs_read(ram + answer + 4, 4) == 0x08070605);
		if (calls[i].row == &registers)
			CHECK(cpu->x == 0x1234 && cpu->y == 0x5678 && (cpu->p & (IIGS_P_Z | IIGS_P_N | IIGS_P_V)) == IIGS_P_N);
	}
	finish(s);
}

/* Each function of the tool set that the Memory Manager answers has a row, and each of its rows a handler. */
static void table(void)
{
	const struct iigs_dispatch dispatch = {0};
	unsigned rows = 0;
	for (uint32_t number = 0; number < 0x10000; ++number) {
		const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, (uint16_t)number);
		CHECK(!iigs_call_lookup(IIGS_CALL_USER, (uint16_t)number));
		CHECK(!row || row->number == number);
		if (row && (number & 0xff) == 2) {
			CHECK(iigs_handler_for(&dispatch, row));
			++rows;
		}
	}
	unsigned handlers = 0;
	for (size_t i = 0; i < iigs_memory_handlers.count; ++i)
		handlers += iigs_memory_handlers.handlers[i] != NULL;
	CHECK(rows == handlers && rows == 34);
	CHECK(!iigs_handler_for(&dispatch, NULL));

	const struct iigs_call *row = iigs_call_lookup(IIGS_CALL_TOOL, 0x0a02);
	CHECK(strcmp(row->name, "ReAllocHandle") == 0 && row->result_bytes == 0 && row->parameter_count == 5);
	CHECK(row->parameter_bytes[0] == 4 && row->parameter_bytes[1] == 2 && row->parameter_bytes[2] == 2);
	CHECK(row->parameter_bytes[3] == 4 && row->parameter_bytes[4] == 4);
}

static void frames(void)
{
	struct system *s = start();
	struct iigs_cpu *cpu = &s->cpu;
	const struct iigs_dispatch_result *result = &s->dispatch.result;
	uint8_t *ram = s->m.memory->ram;

	CHECK(s->m.id == 0x1001);
	CHECK(run(s, allocate_program, sizeof(allocate_program)) == IIGS_STOP_STP);
	CHECK(cpu->a == 0 && !(cpu->p & IIGS_P_C) && cpu->s == STACK - 4);
	CHECK(result->number == 0x0902 && strcmp(result->call->name, "NewHandle") == 0 && result->caller == CODE + 27);
	CHECK(result->stack_size == 16 && result->error == 0 && result->stop == IIGS_DISPATCH_NONE);
	uint32_t handle = iigs_read(ram + STACK - 3, 4);
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(s->m.mm, handle, &block));
	CHECK(block.address == BLOCK && block.size == 0x200 && block.owner == s->m.id && block.attrs == IIGS_MM_ADDRESS);

	/* The place is taken now. An error leaves the stack as success does, and SED is undone. */
	uint8_t again[sizeof(allocate_program) + 1] = {0xf8};
	memcpy(again + 1, allocate_program, sizeof(allocate_program));
	CHECK(run(s, again, sizeof(again)) == IIGS_STOP_STP);
	CHECK(cpu->a == IIGS_MM_MEMORY && (cpu->p & IIGS_P_C) && !(cpu->p & IIGS_P_D) && cpu->s == STACK - 4);
	CHECK(iigs_read(ram + STACK - 3, 4) == 0 && result->error == IIGS_MM_MEMORY);

	/* Technical Note 73: a routine that makes the call for the program goes through the second vector. */
	const uint8_t glue[] = {
		0xf4, 0, 0, 0xf4, 0, 0,
		0xf4, (uint8_t)(handle >> 16), 0, 0xf4, (uint8_t)handle, (uint8_t)(handle >> 8),
		0x22, (uint8_t)(CODE + 17), (uint8_t)((CODE + 17) >> 8), CODE >> 16, 0xdb,
		0xa2, 0x02, 0x18, 0x22, 4, 0, 0xe1, 0x6b,   /* LDX GetHandleSize, JSL $E10004, RTL */
	};
	CHECK(run(s, glue, sizeof(glue)) == IIGS_STOP_STP);
	CHECK(cpu->a == 0 && cpu->s == STACK - 4 && iigs_read(ram + STACK - 3, 4) == 0x200);
	CHECK(result->caller == CODE + 12);

	/* The stack goes on at the bottom of bank zero. */
	enter(s, 0xe10000, 0x1002, 0xffff);
	iigs_write(ram, 3, 0x020103);
	iigs_write(ram + 3, 4, 0xfffffffcu);
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(cpu->a == IIGS_MM_HANDLE && (cpu->p & IIGS_P_C) && cpu->s == 6 && cpu->pbr == 2 && cpu->pc == 0x0104);

	/* Calls that are not served stop at the vector, with the processor as it was. */
	const uint8_t unknown[] = {0xa2, 0x25, 0x02, 0x22, 0, 0, 0xe1, 0xdb};
	CHECK(run(s, unknown, sizeof(unknown)) == IIGS_STOP_TRAP);
	CHECK(result->stop == IIGS_DISPATCH_MISSING && !result->call && result->family == IIGS_CALL_TOOL);
	CHECK(result->number == 0x0225 && result->caller == CODE + 3 && cpu->s == STACK - 3);
	/* So do those of the tool sets that need a state, when there is none. */
	enter(s, 0xe10000, 0x0403, 0x2000);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && result->stop == IIGS_DISPATCH_MISSING && result->call);
	enter(s, 0xe1000c, 0x0902, 0x2000);
	iigs_write(ram + 0x2001, 3, 0x020203);
	iigs_write(ram + 0x2004, 3, 0x030303);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(result->stop == IIGS_DISPATCH_MISSING && result->family == IIGS_CALL_USER && result->caller == 0x030300);

	/* No vector, a stack in a page without memory, one that cannot be written, and no Memory Manager */
	enter(s, 0xe10002, 0x0402, 0x2000);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && result->stop == IIGS_DISPATCH_BAD_FRAME);
	enter(s, 0xe10000, 0x0402, 0x2000);
	s->m.memory->page[0x20] = IIGS_PAGE_UNMAPPED;
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && result->stop == IIGS_DISPATCH_BAD_FRAME);
	s->m.memory->page[0x20] = IIGS_PAGE_READONLY;
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && result->stop == IIGS_DISPATCH_BAD_FRAME && cpu->s == 0x2000);
	s->m.memory->page[0x20] = 0;
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu));
	enter(s, 0xe10000, 0x0402, 0x2000);
	s->dispatch.mm = NULL;
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && result->stop == IIGS_DISPATCH_BAD_FRAME);
	finish(s);
}

/* The routines of the out-of-memory queue, with their returns modelled: what they get, and when. */
static void memory(void)
{
	struct system *s = start();
	struct iigs_cpu *cpu = &s->cpu;
	uint8_t *ram = s->m.memory->ram;
	uint32_t occupied;
	const uint32_t length = 0x200;
	CHECK(iigs_mm_allocate(s->m.mm, length, s->m.id, IIGS_MM_ADDRESS, BLOCK, &occupied) == 0);
	iigs_write(ram + CALLBACK + 6, 2, 0xa55a);
	CHECK(call(&s->m, 0x0c, CALLBACK, 0, 0, 0, 0, NULL) == 0);
	enter(s, 0xe10000, 0x0902, 0x2000);
	iigs_write(ram + 0x2001, 3, 0x020103);
	iigs_write(ram + 0x2004, 4, BLOCK);
	iigs_write(ram + 0x2008, 2, IIGS_MM_ADDRESS);
	iigs_write(ram + 0x200a, 2, s->m.id);
	iigs_write(ram + 0x200c, 4, length);
	struct iigs_cpu caller = *cpu;
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(cpu->pbr == 2 && cpu->pc == 0x6008 && cpu->s == 0x1ff3 && s->dispatch.guest_depth == 1);
	uint32_t rtl = iigs_read(ram + cpu->s + 1, 3);
	CHECK(iigs_read(ram + cpu->s + 4, 2) == 0 && iigs_read(ram + cpu->s + 6, 4) == length);

	/* The first time the routine frees nothing, so it is asked again after a purge. */
	cpu->s = 0x1ffc;
	cpu->pbr = (uint8_t)(rtl >> 16);
	cpu->pc = (uint16_t)(rtl + 1);
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(cpu->pbr == 2 && cpu->pc == 0x6008 && cpu->s == 0x1ff3 && iigs_read(ram + cpu->s + 4, 2) == 1);

	/* Then it releases the block and reports the amount. */
	CHECK(iigs_mm_dispose(s->m.mm, occupied) == 0);
	cpu->s = 0x1ffc;
	cpu->pbr = (uint8_t)(rtl >> 16);
	cpu->pc = (uint16_t)(rtl + 1);
	iigs_write(ram + cpu->s + 1, 4, length);
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(cpu->pbr == 2 && cpu->pc == 0x0104 && cpu->s == 0x200f && cpu->a == 0);
	CHECK(iigs_read(ram + iigs_read(ram + 0x2010, 4), 4) == BLOCK);
	CHECK(!s->dispatch.oom.active && !s->dispatch.guest_depth);

	/* A program that overwrites the header of its routine: the system's failure $0209 */
	iigs_write(ram + CALLBACK + 6, 2, 0);
	*cpu = caller;
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu));
	CHECK(s->dispatch.result.stop == IIGS_DISPATCH_SYSTEM_FAILURE && s->dispatch.result.error == 0x0209);
	CHECK(!s->dispatch.oom.active);

	/* Without a routine in the queue the call just fails. */
	iigs_write(ram + CALLBACK + 6, 2, 0xa55a);
	CHECK(call(&s->m, 0x0d, CALLBACK, 0, 0, 0, 0, NULL) == 0);
	*cpu = caller;
	CHECK(iigs_dispatch_trap(&s->dispatch, cpu) && cpu->a == IIGS_MM_MEMORY && cpu->s == 0x200f);
	finish(s);
}

static uint16_t resume(struct iigs_invocation *call)
{
	CHECK(call->returned->registers.a == 0x4321 && call->returned->registers.x == 0x1234);
	CHECK(call->returned->bytes[0] == 0x99 && call->arguments[0] == 0x1122334);
	return 0x030b;
}

/* A routine of the guest on the processor, which calls the system itself while the first call waits */
static void guest(void)
{
	struct system *s = start();
	struct iigs_cpu *cpu = &s->cpu;
	uint8_t *ram = s->m.memory->ram;
	uint32_t handle;
	CHECK(iigs_mm_allocate(s->m.mm, 0x200, s->m.id, IIGS_MM_ADDRESS | IIGS_MM_FIXED, BLOCK, &handle) == 0);
	const uint8_t callback[] = {
		0, 0, 0, 0, 0, 0, 0x5a, 0xa5,
		0xf4, (uint8_t)(handle >> 16), 0, 0xf4, (uint8_t)handle, (uint8_t)(handle >> 8),
		0xa2, 0x02, 0x10, 0x22, 0, 0, 0xe1,          /* LDX DisposeHandle, JSL $E10000 */
		0xa9, 0, 2, 0x83, 10,                        /* LDA #$200, STA 10,S: the result */
		0xa3, 1, 0x83, 7,                            /* move the return address over the arguments */
		0xe2, 0x20, 0xa3, 3, 0x83, 9, 0xc2, 0x20,
		0x3b, 0x18, 0x69, 6, 0, 0x1b, 0x6b,          /* TSC, CLC, ADC #6, TCS, RTL */
	};
	CHECK(iigs_guest_write(s->m.memory, CALLBACK, callback, sizeof(callback)));
	CHECK(call(&s->m, 0x0c, CALLBACK, 0, 0, 0, 0, NULL) == 0);
	CHECK(run(s, allocate_program, sizeof(allocate_program)) == IIGS_STOP_STP);
	CHECK(cpu->a == 0 && cpu->x == 0x0902 && !(cpu->p & IIGS_P_C) && cpu->s == STACK - 4 && cpu->cycles > 40);
	CHECK(s->dispatch.result.number == 0x0902 && !s->dispatch.oom.active && !s->dispatch.guest_depth);
	struct iigs_mm_block block;
	CHECK(iigs_mm_info(s->m.mm, iigs_read(ram + STACK - 3, 4), &block) && block.address == BLOCK);

	/* A routine that leaves its arguments on the stack: the call cannot go on. */
	ram[CALLBACK + 8] = 0x6b;
	CHECK(run(s, allocate_program, sizeof(allocate_program)) == IIGS_STOP_TRAP);
	CHECK(s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME && s->dispatch.result.number == 0x0902);
	CHECK(!s->dispatch.guest_depth && !s->dispatch.oom.active);
	enter(s, 0xe101fc, 0, 0x2000);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);

	/* Registers and result of a routine, which has the status that the handler asks for */
	enter(s, CODE, 0x2002, STACK);
	iigs_dispatch_install(&s->dispatch, cpu);
	ram[CODE] = 0xdb;
	iigs_write(ram + STACK + 1, 3, CODE - 1);
	iigs_write(ram + STACK + 4, 4, 0x1122334);
	s->dispatch.result = (struct iigs_dispatch_result){
		.vector = 0xe10000, .number = 0x2002, .stack_size = 4, .stack_bytes = {0x34, 0x23, 0x12, 0x01},
		.call = iigs_call_lookup(IIGS_CALL_TOOL, 0x2002),
	};
	const uint8_t routine[] = {0xe2, 0x20, 0xa9, 0x99, 0x83, 4, 0xc2, 0x20, 0xa9, 0x21, 0x43, 0x6b};
	CHECK(iigs_guest_write(s->m.memory, CALLBACK, routine, sizeof(routine)));
	struct iigs_guest_request request = {
		.target = CALLBACK, .resume = resume, .registers = {.x = 0x1234, .p = IIGS_P_I}, .result_size = 1,
	};
	cpu->p = IIGS_P_I;
	CHECK(iigs_guest_enter(&s->dispatch, cpu, &request));
	CHECK(iigs_cpu_run(cpu, 1000) == IIGS_STOP_STP);
	CHECK(!s->dispatch.guest_depth && cpu->s == STACK + 7);
	CHECK(cpu->x == 0x2002 && cpu->p == (IIGS_P_I | IIGS_P_C) && cpu->a == 0x030b);

	/* What cannot be entered changes nothing. */
	struct iigs_cpu before = *cpu;
	request.target = IIGS_RAM_SIZE;
	CHECK(!iigs_guest_enter(&s->dispatch, cpu, &request));
	request.target = 0xe10000;
	CHECK(!iigs_guest_enter(&s->dispatch, cpu, &request));
	request.target = CALLBACK;
	s->m.memory->page[cpu->s >> 8] = IIGS_PAGE_READONLY;
	CHECK(!iigs_guest_enter(&s->dispatch, cpu, &request));
	CHECK(!s->dispatch.guest_depth && cpu->s == before.s && cpu->pc == before.pc);
	s->m.memory->page[cpu->s >> 8] = 0;
	for (unsigned i = 0; i < IIGS_GUEST_DEPTH; ++i)
		CHECK(iigs_guest_enter(&s->dispatch, cpu, &request));
	CHECK(!iigs_guest_enter(&s->dispatch, cpu, &request));
	s->dispatch.guest_depth = 0;
	cpu->e = true;
	cpu->s = 0x0103;
	CHECK(!iigs_guest_enter(&s->dispatch, cpu, &request));
	finish(s);
}

static enum iigs_dispatch_stop wait_for;

static uint16_t waiting(struct iigs_invocation *call)
{
	call->dispatch->result.stop = wait_for;
	return 0;
}

/* A routine that a handler runs while it works: it takes its parameter off the stack and calls the system */
static void runs(void)
{
	struct system *s = start();
	struct iigs_cpu *cpu = &s->cpu;
	uint8_t *ram = s->m.memory->ram;
	const uint8_t routine[] = {
		0xa3, 4, 0x8f, 0x00, 0x70, 0x02, 0xa3, 6, 0x8f, 0x02, 0x70, 0x02, /* note the parameter */
		0xf4, 0, 0, 0xf4, 0, 0, 0xa2, 0x02, 0x1c, 0x22, 0, 0, 0xe1,       /* MaxBlock */
		0x68, 0x8f, 0x04, 0x70, 0x02, 0x68, 0x0b, 0x68, 0x8f, 0x06, 0x70, 0x02, /* its low word, and the direct page */
		0xa3, 2, 0x83, 6, 0xa3, 1, 0x83, 5, 0x3b, 0x18, 0x69, 4, 0, 0x1b, 0x6b,
	};
	CHECK(iigs_guest_write(s->m.memory, CALLBACK, routine, sizeof(routine)));
	enter(s, CODE, 0x1234, STACK);
	iigs_dispatch_install(&s->dispatch, cpu);
	cpu->e = false;
	cpu->d = 0x1500;
	cpu->p = IIGS_P_M | IIGS_P_D | IIGS_P_I;
	const struct iigs_cpu before = *cpu;
	const struct iigs_dispatch_result report = {.vector = 0xe10000, .number = 0x1b0e, .stack_size = 6};
	s->dispatch.result = report;
	struct iigs_invocation nested = {.dispatch = &s->dispatch, .memory = s->m.memory, .report = &s->dispatch.result, .cpu = cpu};
	const uint8_t parameter[4] = {0x78, 0x56, 0x34, 0x12};
	uint32_t largest;
	CHECK(call(&s->m, 0x1c, 0, 0, 0, 0, 0, &largest) == 0);
	CHECK(iigs_guest_run(&nested, 0xff000000u | CALLBACK, parameter, 4));
	CHECK(iigs_read(ram + 0x27000, 4) == 0x12345678 && iigs_read(ram + 0x27004, 2) == (largest & 0xffff));
	CHECK(iigs_read(ram + 0x27006, 2) == 0x1500);
	CHECK(cpu->s == before.s && cpu->pc == before.pc && cpu->p == before.p && cpu->x == before.x && cpu->cycles > before.cycles);
	CHECK(s->dispatch.result.number == report.number && s->dispatch.result.stop == IIGS_DISPATCH_NONE && !s->dispatch.runs);

	/* A call of a tool set, with a result and with an error */
	uint32_t value;
	uint16_t error;
	CHECK(iigs_tool_run(&nested, 0x1c02, NULL, 0, 4, &value, &error) && value == largest && !error);
	const struct iigs_tool_argument request[] = {{4, 0x100}, {2, 0x7fff}, {2, 0}, {4, 0}};
	CHECK(iigs_tool_run(&nested, 0x0902, request, 4, 4, &value, &error) && error == 0x0207);
	CHECK(cpu->s == before.s && cpu->pc == before.pc && cpu->x == before.x && s->dispatch.result.stop == IIGS_DISPATCH_NONE);

	/* What cannot be run stops the program. */
	CHECK(!iigs_guest_run(&nested, 0xe10000, NULL, 0) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	CHECK(!iigs_guest_run(&nested, CALLBACK, parameter, 4)); /* It has stopped already. */
	s->dispatch.result = report;
	s->dispatch.runs = 8;
	CHECK(!iigs_guest_run(&nested, CALLBACK, parameter, 4) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	s->dispatch.runs = 0;
	s->dispatch.result = report;
	ram[CALLBACK] = 0xdb;
	CHECK(!iigs_guest_run(&nested, CALLBACK, parameter, 4) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME && !s->dispatch.runs);
	/* Nobody can bring what a call in it waits for. */
	const enum iigs_dispatch_stop reasons[] = {IIGS_DISPATCH_TEXT_INPUT, IIGS_DISPATCH_MIDI_OUTPUT, IIGS_DISPATCH_SPEECH};
	const uint8_t waits[] = {0xa2, 0x0e, 0x25, 0x22, 0, 0, 0xe1, 0x6b};
	static const iigs_handler functions[] = {[0x25] = waiting};
	static const struct iigs_handler_table table = IIGS_HANDLER_TABLE(functions);
	const struct iigs_dispatch_result stopped = {.vector = 0xe10000, .number = 0x1b0e, .stack_size = 6};
	CHECK(iigs_dispatch_register(&s->dispatch, 0x0e, (struct iigs_toolset){.version = 1, .handlers = &table}));
	CHECK(iigs_guest_write(s->m.memory, CALLBACK, waits, sizeof(waits)));
	for (unsigned i = 0; i < sizeof(reasons) / sizeof(*reasons); ++i) {
		*cpu = before;
		s->dispatch.result = stopped;
		wait_for = reasons[i];
		CHECK(iigs_dispatch_waits(wait_for));
		CHECK(!iigs_guest_run(&nested, CALLBACK, NULL, 0) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME && !s->dispatch.runs);
	}
	CHECK(!iigs_dispatch_waits(IIGS_DISPATCH_NONE) && !iigs_dispatch_waits(IIGS_DISPATCH_QUIT) && !iigs_dispatch_waits(IIGS_DISPATCH_BAD_FRAME));
	/* The address where a routine ends is none for a program. */
	enter(s, 0xe101e8, 0, 0x2000);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && s->dispatch.result.stop != IIGS_DISPATCH_RETURNED);
	finish(s);
}

static struct iigs_omf *load(const char *path, uint8_t **bytes)
{
	FILE *stream = fopen(path, "rb");
	CHECK(stream);
	*bytes = malloc(0x10000);
	CHECK(*bytes);
	size_t size = fread(*bytes, 1, 0x10000, stream);
	CHECK(size && size < 0x10000 && fclose(stream) == 0);
	struct iigs_omf_error error;
	struct iigs_omf *file = iigs_omf_parse(*bytes, size, &error);
	CHECK(file);
	return file;
}

static void launch(void)
{
	struct system *s = start();
	struct iigs_cpu *cpu = &s->cpu;
	uint8_t *ram = s->m.memory->ram, *bytes;
	struct iigs_omf_error error;
	struct iigs_omf_image image;
	struct iigs_omf *file = load("startup.omf", &bytes);
	uint32_t memory_before = summary(&s->m, 0x1b);
	*cpu = (struct iigs_cpu){.s = 0x0700, .a = 0x0123, .x = 0x45, .p = 0x30, .memory = s->m.memory};
	CHECK(iigs_dispatch_launch(&s->dispatch, cpu, file, s->m.id, &image, &error));
	CHECK(cpu->pbr == 2 && cpu->pc == 0x7000 && cpu->s == 0x06fd && !(cpu->p & (IIGS_P_M | IIGS_P_X)));
	CHECK(ram[0x027000] == 0x6b && ram[0x02800b] == 0 && ram[0x029000] == 0 && ram[0x02a001] == 0);
	struct iigs_omf_image other;
	CHECK(!iigs_dispatch_launch(&s->dispatch, cpu, file, s->m.id, &other, &error));

	/* Each RTL loads what comes up to the next initialization segment, and the last one starts the program (table 2-3). */
	CHECK(iigs_cpu_run(cpu, 1) != IIGS_STOP_TRAP);
	while (cpu->pbr != 2)
		CHECK(iigs_cpu_run(cpu, 1) != IIGS_STOP_TRAP);
	CHECK(cpu->pc == 0x9000 && cpu->s == 0x06fd && ram[0x02800b] == 'a' && ram[0x02a001] == 0);
	CHECK(iigs_cpu_run(cpu, 1000) == IIGS_STOP_STP);
	CHECK(cpu->a == s->m.id && !cpu->x && !cpu->y && !cpu->e && !(cpu->p & (IIGS_P_M | IIGS_P_X)));
	CHECK(cpu->s == image.stack && cpu->d == image.direct_page && cpu->pbr == 2 && ram[0x02a001] == 0xdb);
	enter(s, 0xe101f4, 0, 0x0700);
	CHECK(!iigs_dispatch_trap(&s->dispatch, cpu) && s->dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	iigs_omf_unload(s->m.mm, &image);
	CHECK(summary(&s->m, 0x1b) == memory_before);

	/* No room for the return address of the first initialization segment */
	*cpu = (struct iigs_cpu){.s = 0x0700, .memory = s->m.memory};
	s->m.memory->page[6] = s->m.memory->page[7] = IIGS_PAGE_READONLY;
	CHECK(!iigs_dispatch_launch(&s->dispatch, cpu, file, s->m.id, &image, &error));
	CHECK(cpu->s == 0x0700 && !s->dispatch.image && summary(&s->m, 0x1b) == memory_before);
	s->m.memory->page[6] = s->m.memory->page[7] = 0;
	iigs_omf_free(file);
	free(bytes);

	file = load("dynamic.omf", &bytes);
	*cpu = (struct iigs_cpu){.s = 0x0700, .memory = s->m.memory};
	CHECK(iigs_dispatch_launch(&s->dispatch, cpu, file, s->m.id, &image, &error));
	CHECK(ram[0x058000] == 0);
	CHECK(iigs_cpu_run(cpu, 1000) == IIGS_STOP_STP);
	CHECK(cpu->y == 2 && cpu->s == image.stack && ram[0x058000] == 0xc8);
	CHECK(s->dispatch.result.vector == IIGS_JUMP_LOAD_VECTOR && s->dispatch.result.caller == 0x059012);
	iigs_omf_unload(s->m.mm, &image);
	s->dispatch.image = NULL;
	iigs_omf_free(file);
	free(bytes);
	finish(s);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	if (strcmp(argv[1], "table") == 0)
		table();
	else if (strcmp(argv[1], "frames") == 0)
		frames();
	else if (strcmp(argv[1], "memory") == 0)
		memory();
	else if (strcmp(argv[1], "guest") == 0)
		guest();
	else if (strcmp(argv[1], "runs") == 0)
		runs();
	else if (strcmp(argv[1], "launch") == 0)
		launch();
	else if (strcmp(argv[1], "registered") == 0)
		registered();
	else
		return 1;
	return 0;
}
