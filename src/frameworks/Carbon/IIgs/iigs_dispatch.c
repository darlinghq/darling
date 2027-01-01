// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_firmware.h"

#include <string.h>

static const struct iigs_call calls[] = {
#include "iigs_calls.inc"
};

/* The vectors of the system's and of the user's tool sets. The second of each pair is for a routine that was itself called by JSL to
 * make the call: there are two return addresses on the stack (IIgs Technical Note 73).
 */
#define TOOL_VECTOR 0xe10000u
#define TOOL_VECTOR_2 0xe10004u
#define USER_VECTOR 0xe10008u
#define USER_VECTOR_2 0xe1000cu
/* Operating system calls (GS/OS Reference, chapter 3): the call's number and the address of its parameter block follow the JSL, or are on
 * the stack. */
#define OS_VECTOR 0xe100a8u
#define OS_VECTOR_STACK 0xe100b0u
/* Where a function of a tool set can jump to when it is done, with the error in X and the size of its parameters in Y (IIgs Technical
 * Note 73). The first one also takes back the busy flag of the Scheduler, which this system does not need. */
#define TO_BUSY_STRIP 0xe10180u
#define TO_STRIP 0xe10184u
#define MIDI_INPUT_POLL 0xe101b2u /* Toolbox Reference 3, page 38-22 */

/* GUESS: where a routine of the guest, a function of a tool set of the guest and an initialization segment return to, and
 * IIGS_NATIVE_TOOL_VECTOR. The addresses are ours, in the page of the system's vectors that native code answers; Apple's manuals name
 * none for this.
 */
#define GUEST_RETURN 0xe101fcu
#define TOOL_RETURN 0xe101f0u
#define INIT_RETURN 0xe101f4u
#define RUN_RETURN 0xe101e8u /* of iigs_guest_run */

const struct iigs_call *iigs_call_lookup(enum iigs_call_family family, uint16_t number)
{
	size_t lower = 0, upper = sizeof(calls) / sizeof(*calls);
	while (lower < upper) {
		size_t index = lower + (upper - lower) / 2;
		const struct iigs_call *call = &calls[index];
		if (family < call->family || (family == call->family && number < call->number))
			upper = index;
		else if (family > call->family || number > call->number)
			lower = index + 1;
		else
			return call;
	}
	return NULL;
}

static const struct iigs_handler_table *const own_toolsets[256] = {
	[1] = &iigs_locator_handlers,
	[2] = &iigs_memory_handlers,
	[3] = &iigs_misc_handlers,
	[5] = &iigs_desk_handlers,
	[7] = &iigs_scheduler_handlers,
	[9] = &iigs_adb_handlers,
	[12] = &iigs_text_handlers,
	[17] = &iigs_loader_handlers,
	[30] = &iigs_resource_handlers,
};

/* All but the Memory Manager need the state in dispatch->tools. */
static const struct iigs_handler_table *own_toolset(const struct iigs_dispatch *dispatch, uint8_t number)
{
	return number == 2 || (dispatch->tools && dispatch->mm) ? own_toolsets[number] : NULL;
}

bool iigs_dispatch_register(struct iigs_dispatch *dispatch, uint8_t number, struct iigs_toolset toolset)
{
	if (!number || !toolset.version || !toolset.handlers || own_toolsets[number] || dispatch->toolsets[number].handlers)
		return false;
	dispatch->toolsets[number] = toolset;
	return true;
}

static uint16_t toolset_version(struct iigs_invocation *call)
{
	call->value = call->dispatch->toolsets[call->report->number & 0xff].version;
	return 0;
}

iigs_handler iigs_handler_for(const struct iigs_dispatch *dispatch, const struct iigs_call *call)
{
	if (!call || call->family == IIGS_CALL_USER)
		return NULL;
	if (call->family == IIGS_CALL_OS)
		return iigs_os_handler;
	const struct iigs_handler_table *table = dispatch->toolsets[call->number & 0xff].handlers;
	unsigned function = call->number >> 8;
	if (table && function == 4) /* the version call of every tool set (Toolbox Reference 1, chapter 2) */
		return toolset_version;
	if (!table)
		table = own_toolset(dispatch, (uint8_t)call->number);
	return table && function < table->count ? table->handlers[function] : NULL;
}

bool iigs_tool_native(const struct iigs_dispatch *dispatch, uint16_t number)
{
	return iigs_handler_for(dispatch, iigs_call_lookup(IIGS_CALL_TOOL, number)) != NULL;
}

bool iigs_tool_present(const struct iigs_dispatch *dispatch, uint16_t set)
{
	return set && set < 256 && (dispatch->toolsets[set].handlers || own_toolset(dispatch, (uint8_t)set) ||
		(dispatch->tools && dispatch->tools->slots[0][set].table));
}

uint16_t iigs_tool_version(const struct iigs_dispatch *dispatch, uint8_t set)
{
	static const uint16_t versions[256] = {
		[1] = IIGS_TOOL_LOCATOR_VERSION, [2] = IIGS_MM_VERSION, [3] = IIGS_MISC_TOOLS_VERSION, [5] = IIGS_DESK_VERSION,
		[7] = IIGS_SCHEDULER_VERSION, [9] = IIGS_ADB_VERSION, [12] = IIGS_TEXT_TOOLS_VERSION, [17] = IIGS_LOADER_VERSION, [30] = IIGS_RESOURCE_VERSION,
	};
	if (dispatch->toolsets[set].handlers)
		return dispatch->toolsets[set].version;
	return own_toolset(dispatch, set) ? versions[set] : 0;
}

bool iigs_tool_target(const struct iigs_memory *memory, uint32_t address)
{
	return address && iigs_guest_range(memory, address, 1, false) && !(memory->page[address >> 8] & IIGS_PAGE_TRAP);
}

/* W65C816S data sheet, stack pointer: in emulation mode the stack stays in page one. offset 1 is the byte pushed last. */
static uint16_t stack_address(const struct iigs_cpu *cpu, unsigned offset)
{
	uint16_t value = (uint16_t)(cpu->s + offset);
	return cpu->e ? (uint16_t)(0x100u | (value & 0xffu)) : value;
}

static bool stack_read(const struct iigs_cpu *cpu, unsigned offset, uint8_t *bytes, unsigned size)
{
	for (unsigned i = 0; i < size; ++i) {
		if (!iigs_guest_read(cpu->memory, stack_address(cpu, offset + i), bytes + i, 1))
			return false;
	}
	return true;
}

static bool stack_writable(const struct iigs_cpu *cpu, unsigned offset, unsigned size)
{
	for (unsigned i = 0; i < size; ++i) {
		if (!iigs_guest_range(cpu->memory, stack_address(cpu, offset + i), 1, true))
			return false;
	}
	return true;
}

/* Writes all bytes or none. */
static bool stack_write(const struct iigs_cpu *cpu, unsigned offset, const uint8_t *bytes, unsigned size)
{
	if (!stack_writable(cpu, offset, size))
		return false;
	for (unsigned i = 0; i < size; ++i)
		iigs_guest_write(cpu->memory, stack_address(cpu, offset + i), bytes + i, 1);
	return true;
}

static bool stop(struct iigs_dispatch *dispatch, enum iigs_dispatch_stop reason)
{
	dispatch->result.stop = reason;
	return false;
}

static bool bad_guest(struct iigs_dispatch *dispatch)
{
	dispatch->guest_depth = 0;
	dispatch->oom.active = false;
	if (dispatch->os)
		iigs_os_abandon(dispatch->os);
	iigs_loader_abandon(dispatch);
	iigs_resources_abandon(dispatch);
	iigs_desk_abandon(dispatch);
	return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
}

void iigs_dispatch_install(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	cpu->memory->page[TOOL_VECTOR >> 8] |= IIGS_PAGE_TRAP;
	cpu->memory->page[GUEST_RETURN >> 8] |= IIGS_PAGE_TRAP;
	iigs_firmware_install(dispatch, cpu->memory);
	cpu->context = dispatch;
	cpu->trap = iigs_dispatch_trap;
	if (dispatch->tools)
		iigs_misc_install(dispatch->tools, cpu->memory);
}

/* Take the parameters off the stack, leave the result there and go back to the program. The accumulator gets the error, the carry flag
 * says whether there is one, and the decimal flag is clear (Toolbox Reference 1, chapter 2).
 */
static bool complete_tool(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t error, const struct iigs_invocation *call)
{
	const struct iigs_dispatch_result *report = &dispatch->result;
	uint8_t returns[6], result[sizeof(call->result)] = {0};
	bool second = (report->vector & 4) != 0;
	unsigned header = second ? 6u : 3u;
	unsigned result_size = report->call->result_bytes;
	unsigned length = (unsigned)report->stack_size - result_size + call->extra_bytes;
	if (call->result_size)
		memcpy(result, call->result, result_size);
	else
		iigs_write(result, result_size < 4 ? result_size : 4, call->value);
	if (!stack_read(cpu, 1, returns, header) || !stack_write(cpu, header + length + 1, result, result_size) ||
		(second && !stack_write(cpu, length + 4, returns + 3, 3)))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	uint32_t rtl = iigs_read(returns, 3);
	cpu->s = stack_address(cpu, length + 3);
	cpu->pc = (uint16_t)(rtl + 1);
	cpu->pbr = (uint8_t)(rtl >> 16);
	cpu->a = error;
	cpu->p = (uint8_t)((cpu->p & ~(IIGS_P_C | IIGS_P_D)) | (error ? IIGS_P_C : 0));
	if (call->registers.set) {
		uint16_t mask = cpu->p & IIGS_P_X ? 0xff : 0xffff;
		cpu->x = call->registers.x & mask;
		cpu->y = call->registers.y & mask;
		cpu->p = (uint8_t)((cpu->p & ~call->registers.mask) | (call->registers.status & call->registers.mask));
	}
	return true;
}

bool iigs_tool_result(struct iigs_invocation *call, const void *bytes, unsigned size)
{
	if (!size || size > sizeof(call->result) || size != call->report->call->result_bytes)
		return false;
	memcpy(call->result, bytes, size);
	call->result_size = size;
	return true;
}

bool iigs_tool_stack(const struct iigs_invocation *call, unsigned offset, void *bytes, unsigned size)
{
	const struct iigs_dispatch_result *report = call->report;
	unsigned header = report->vector & 4 ? 6u : 3u;
	return offset < 0x10000 && size < 0x10000 &&
		stack_read(call->cpu, header + (unsigned)report->stack_size - report->call->result_bytes + 1 + offset, bytes, size);
}

/* A JSL in emulation mode pushes its three bytes one after the other, also below page one; only then does the stack pointer go back
 * into the page (W65C816S data sheet, stack pointer). PEA does the same with its two.
 */
static bool os_return_address(const struct iigs_cpu *cpu, uint8_t bytes[3])
{
	if (!cpu->e)
		return stack_read(cpu, 1, bytes, 3);
	return iigs_guest_read(cpu->memory, (uint16_t)(stack_address(cpu, 3) - 2), bytes, 3);
}

/* The number and the address that the program has pushed before the JSL */
static bool os_stack_arguments(const struct iigs_cpu *cpu, uint8_t bytes[6])
{
	if (!cpu->e)
		return stack_read(cpu, 4, bytes, 6);
	for (unsigned i = 0; i < 6; i += 2) {
		if (!iigs_guest_read(cpu->memory, (uint16_t)(stack_address(cpu, 5 + i) - 1), bytes + i, 2))
			return false;
	}
	return true;
}

/* Go back behind the call. The accumulator has the error, the carry flag says whether there is one, and the zero flag that there is none
 * (GS/OS Reference, table 3-2).
 */
static bool complete_os(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t error)
{
	uint8_t returns[3];
	if (!os_return_address(cpu, returns))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	bool on_stack = dispatch->result.vector == OS_VECTOR_STACK;
	/* GUESS: the call takes the parameters off the stack. The book says nothing of it, but its example has no code after the JSL that
	 * would. */
	cpu->s = stack_address(cpu, on_stack ? 9u : 3u);
	cpu->pc = (uint16_t)(iigs_read(returns, 2) + (on_stack ? 1u : 7u));
	cpu->pbr = returns[2];
	cpu->a = error;
	cpu->p = (uint8_t)((cpu->p & ~(IIGS_P_C | IIGS_P_Z)) | (error ? IIGS_P_C : IIGS_P_Z));
	return true;
}

static struct iigs_guest_registers registers(const struct iigs_cpu *cpu)
{
	return (struct iigs_guest_registers){cpu->a, cpu->x, cpu->y, cpu->d, cpu->dbr, cpu->p};
}

/* GS/OS Reference, table 2-1: the high bit of the word at $E100BE says that a call is not finished. Only a routine that the call has
 * the guest run can see it. */
static void show_os_busy(const struct iigs_dispatch *dispatch, struct iigs_memory *memory, bool busy)
{
	for (size_t i = 0; i < dispatch->guest_depth; ++i)
		busy |= dispatch->guest[i].report.family == IIGS_CALL_OS && dispatch->guest[i].report.call;
	memory->ram[0xe100bf] = busy ? 0x80 : 0;
}

static bool invoke(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu,
	iigs_handler handler, const struct iigs_guest_result *returned)
{
	struct iigs_dispatch_result *report = &dispatch->result;
	const struct iigs_call *call = report->call;
	struct iigs_invocation request = {
		.dispatch = dispatch, .memory = cpu->memory, .report = report, .returned = returned, .cpu = cpu,
		.context = call && call->family == IIGS_CALL_TOOL ? dispatch->toolsets[call->number & 0xff].context : NULL,
		.guest.registers = registers(cpu),
	};
	if (!call) { /* a routine that interrupted the program */
		handler(&request);
		return report->stop == IIGS_DISPATCH_NONE;
	}
	/* A program pushes the first parameter first, so it is at the highest address. */
	unsigned offset = (unsigned)report->stack_size - call->result_bytes;
	for (unsigned i = 0; call->family == IIGS_CALL_TOOL && i < call->parameter_count; ++i) {
		offset -= call->parameter_bytes[i];
		request.arguments[i] = iigs_read(report->stack_bytes + offset, call->parameter_bytes[i]);
	}
	uint16_t error = handler(&request);
	report->error = error;
	if (call->family == IIGS_CALL_OS)
		show_os_busy(dispatch, cpu->memory, request.guest.resume != NULL);
	if (report->stop != IIGS_DISPATCH_NONE)
		return false;
	if (request.guest.resume)
		return iigs_guest_enter(dispatch, cpu, &request.guest) || bad_guest(dispatch);
	return call->family == IIGS_CALL_OS ? complete_os(dispatch, cpu, error) : complete_tool(dispatch, cpu, error, &request);
}

/* The firmware is not there while the program has the memory of the language card in its place, and then neither is the way back. */
static bool can_jsr(const struct iigs_memory *memory, uint32_t target)
{
	return target <= 0xffff && !(memory->page[target >> 8] & IIGS_PAGE_UNMAPPED) && memory->page[IIGS_FIRMWARE_RETURN >> 8] & IIGS_PAGE_TRAP;
}

bool iigs_guest_enter(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, const struct iigs_guest_request *request)
{
	uint8_t frame[6 + 2 * IIGS_GUEST_STACK_BYTES] = {0};
	if (!request->resume || request->argument_size > IIGS_GUEST_STACK_BYTES ||
		request->result_size > IIGS_GUEST_STACK_BYTES || dispatch->guest_depth == IIGS_GUEST_DEPTH ||
		!(request->jsr ? can_jsr(cpu->memory, request->target) :
			request->makes_call ? request->target == TOOL_VECTOR : iigs_tool_target(cpu->memory, request->target)))
		return false;
	unsigned header = request->jsr ? 2 : request->tool_entry ? 6 : 3;
	unsigned size = header + request->argument_size + request->result_size;
	/* Do not let the frame wrap in page one over the stack that is there. */
	bool emulation = request->jsr || (cpu->e && !request->native);
	if (emulation && !request->jsr && size > (cpu->s & 0xffu))
		return false;
	if (request->jsr) {
		iigs_write(frame, 2, IIGS_FIRMWARE_RETURN - 1);
	} else {
		iigs_write(frame, 3, TOOL_RETURN - 1);
		iigs_write(frame + header - 3, 3, GUEST_RETURN - 1);
	}
	memcpy(frame + header, request->arguments, request->argument_size + request->result_size);
	struct iigs_cpu entry = *cpu;
	entry.e = emulation;
	uint16_t expected = stack_address(&entry, 0u - request->result_size);
	entry.s = stack_address(&entry, 0u - size);
	if (!stack_write(&entry, 1, frame, size))
		return false;
	dispatch->guest[dispatch->guest_depth++] = (struct iigs_guest_frame){
		.cpu = *cpu, .report = dispatch->result, .resume = request->resume, .token = request->token,
		.stack = expected, .result_size = request->result_size, .emulation = emulation, .jsr = request->jsr,
	};
	entry.pc = (uint16_t)request->target;
	entry.pbr = (uint8_t)(request->target >> 16);
	entry.a = request->registers.a;
	entry.x = request->registers.x;
	entry.y = request->registers.y;
	entry.d = request->registers.d;
	entry.dbr = request->registers.dbr;
	entry.p = request->registers.p;
	if (entry.e)
		entry.p |= IIGS_P_M | IIGS_P_X;
	if (entry.p & IIGS_P_X) {
		entry.x &= 0xffu;
		entry.y &= 0xffu;
	}
	*cpu = entry;
	return true;
}

void iigs_tool_invoke(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, iigs_handler resume)
{
	struct iigs_guest_request *request = &call->guest;
	request->argument_size = 0;
	for (unsigned i = count; i-- > 0; ) {
		iigs_write(request->arguments + request->argument_size, arguments[i].size, arguments[i].value);
		request->argument_size += arguments[i].size;
	}
	request->result_size = result_size;
	request->target = TOOL_VECTOR;
	request->resume = resume;
	request->native = request->makes_call = true;
	request->registers.x = number;
	request->registers.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
}

bool iigs_dispatch_waits(enum iigs_dispatch_stop stop)
{
	return stop == IIGS_DISPATCH_TEXT_INPUT || stop == IIGS_DISPATCH_MIDI_OUTPUT || stop == IIGS_DISPATCH_SPEECH;
}

/* What a routine that iigs_guest_run or iigs_tool_run enters has done */
struct run_result {
	uint16_t a;
	bool carry;
	uint8_t bytes[4];
};

/* size bytes go on the stack; the routine takes them off but for the last result_size ones, which it changes. */
static bool run(struct iigs_invocation *call, uint32_t target, uint16_t x, const void *arguments, unsigned size, unsigned result_size,
	struct run_result *result, bool bounded)
{
	enum { MOST_RUNS = 8, SLICE = 10000000 }; /* Each run takes native stack. */
	struct iigs_dispatch *dispatch = call->dispatch;
	struct iigs_cpu *cpu = call->cpu;
	uint8_t frame[3 + IIGS_GUEST_STACK_BYTES];
	if (size > IIGS_GUEST_STACK_BYTES || dispatch->runs == MOST_RUNS)
		return bad_guest(dispatch);
	const struct iigs_cpu saved = *cpu;
	const struct iigs_dispatch_result report = dispatch->result;
	size_t outer = dispatch->run_depth;
	iigs_write(frame, 3, RUN_RETURN - 1);
	if (size)
		memcpy(frame + 3, arguments, size);
	/* The handler still needs the stack of its call, so an emulation-mode program gets the frame below it in the same page. */
	if (cpu->e && size + 3 > (cpu->s & 0xffu))
		return bad_guest(dispatch);
	struct iigs_cpu entry = *cpu;
	entry.e = false;
	entry.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X | IIGS_P_D);
	entry.x = x;
	entry.s = (uint16_t)(cpu->s - size - 3);
	entry.pc = (uint16_t)target;
	entry.pbr = (uint8_t)(target >> 16);
	if (!stack_write(&entry, 1, frame, size + 3))
		return bad_guest(dispatch);
	*cpu = entry;
	++dispatch->runs;
	bool outer_bounded = dispatch->bounded_run;
	dispatch->bounded_run |= bounded;
	dispatch->run_depth = dispatch->guest_depth;
	enum iigs_stop stopped;
	do
		stopped = iigs_cpu_run(cpu, SLICE);
	while (!dispatch->bounded_run && stopped == IIGS_STOP_BUDGET);
	dispatch->bounded_run = outer_bounded;
	--dispatch->runs;
	dispatch->run_depth = outer;
	/* What waits for the embedder can't be gone on with from here. */
	if (stopped != IIGS_STOP_TRAP || iigs_dispatch_waits(dispatch->result.stop))
		return bad_guest(dispatch);
	if (dispatch->result.stop != IIGS_DISPATCH_RETURNED)
		return false;
	if (result) {
		result->a = cpu->a;
		result->carry = (cpu->p & IIGS_P_C) != 0;
		if (cpu->s != (uint16_t)(saved.s - result_size) || !stack_read(cpu, 1, result->bytes, result_size))
			return bad_guest(dispatch);
	}
	struct iigs_cpu restored = saved;
	restored.cycles = cpu->cycles;
	restored.irq = cpu->irq;
	restored.nmi = cpu->nmi;
	*cpu = restored;
	dispatch->result = report;
	return true;
}

bool iigs_guest_run(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size)
{
	if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
		return false;
	target &= 0xffffff;
	if (!iigs_tool_target(call->cpu->memory, target))
		return bad_guest(call->dispatch);
	return run(call, target, call->cpu->x, arguments, size, 0, NULL, false);
}

bool iigs_guest_run_filter(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size, uint16_t *value)
{
	struct run_result result;
	unsigned answer = value ? 2 : 0;
	if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
		return false;
	if (target >= IIGS_RAM_SIZE || !iigs_tool_target(call->cpu->memory, target))
		return bad_guest(call->dispatch);
	if (!run(call, target, call->cpu->x, arguments, size, answer, &result, true))
		return false;
	if (value)
		*value = (uint16_t)iigs_read(result.bytes, 2);
	return true;
}

bool iigs_guest_run_carry(struct iigs_invocation *call, uint32_t target, const void *arguments, unsigned size, bool *carry)
{
	struct run_result result;
	if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
		return false;
	if (target >= IIGS_RAM_SIZE || !iigs_tool_target(call->cpu->memory, target))
		return bad_guest(call->dispatch);
	if (!run(call, target, call->cpu->x, arguments, size, 0, &result, true))
		return false;
	*carry = result.carry;
	return true;
}

static bool tool_run(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, uint32_t *value, uint16_t *error, bool bounded)
{
	uint8_t bytes[IIGS_GUEST_STACK_BYTES] = {0};
	struct run_result result;
	unsigned size = 0;
	*value = 0;
	if (call->dispatch->result.stop != IIGS_DISPATCH_NONE)
		return false;
	for (unsigned i = count; i-- > 0; size += arguments[i].size)
		iigs_write(bytes + size, arguments[i].size, arguments[i].value);
	if (!run(call, TOOL_VECTOR, number, bytes, size + result_size, result_size, &result, bounded))
		return false;
	if (result_size)
		*value = iigs_read(result.bytes, result_size);
	*error = result.carry ? result.a : 0;
	return true;
}

bool iigs_tool_run(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, uint32_t *value, uint16_t *error)
{
	return tool_run(call, number, arguments, count, result_size, value, error, false);
}

bool iigs_tool_run_filter(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned result_size, uint32_t *value, uint16_t *error)
{
	return tool_run(call, number, arguments, count, result_size, value, error, true);
}

static bool return_from_guest(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint32_t vector)
{
	if (!dispatch->guest_depth)
		return bad_guest(dispatch);
	const struct iigs_guest_frame *saved = &dispatch->guest[--dispatch->guest_depth];
	iigs_handler resume = saved->resume;
	struct iigs_guest_result returned = {.registers = registers(cpu), .token = saved->token};
	dispatch->result = saved->report;
	if (cpu->s != saved->stack || cpu->e != saved->emulation || saved->jsr != (vector == IIGS_FIRMWARE_RETURN) || !stack_read(cpu, 1, returned.bytes, saved->result_size))
		return bad_guest(dispatch);
	/* The time and the interrupt lines are those of the running machine. */
	struct iigs_cpu restored = saved->cpu;
	restored.cycles = cpu->cycles;
	restored.irq = cpu->irq;
	restored.nmi = cpu->nmi;
	*cpu = restored;
	return invoke(dispatch, cpu, resume, &returned);
}

bool iigs_dispatch_resume_text(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	if (dispatch->result.stop != IIGS_DISPATCH_TEXT_INPUT || dispatch->result.vector != ((uint32_t)cpu->pbr << 16 | cpu->pc))
		return false;
	if (dispatch->result.firmware)
		return iigs_dispatch_trap(dispatch, cpu);
	dispatch->result.stop = IIGS_DISPATCH_NONE;
	return invoke(dispatch, cpu, iigs_text_continue, NULL);
}

static bool continue_launch(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, struct iigs_omf_error *error)
{
	struct iigs_omf_image *image = dispatch->image;
	/* GS/OS Reference, chapter 8, InitialLoad: an initialization segment runs as soon as it is loaded. */
	while (dispatch->launch.next < image->count) {
		size_t index = dispatch->launch.next++;
		if (!iigs_omf_materialize_static(dispatch->mm, image, index, error))
			goto invalid;
		const struct iigs_omf_segment *segment = iigs_omf_segment(image->file, index);
		uint32_t address = image->segments[index].address;
		if (!address || (segment->kind & IIGS_OMF_TYPE) != IIGS_OMF_INIT)
			continue;
		uint8_t rtl[3];
		struct iigs_cpu entry = *cpu;
		iigs_write(rtl, sizeof(rtl), INIT_RETURN - 1);
		entry.s = stack_address(cpu, 0u - (unsigned)sizeof(rtl));
		if (!stack_write(&entry, 1, rtl, sizeof(rtl))) {
			if (error)
				*error = (struct iigs_omf_error){.message = "cannot push initialization return frame"};
			goto invalid;
		}
		/* GUESS: the loader runs in the full native mode, as a program does; the manual leaves the registers of the segment open. */
		if (!entry.e)
			entry.p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
		entry.pbr = (uint8_t)((address + segment->entry) >> 16);
		entry.pc = (uint16_t)(address + segment->entry);
		*cpu = entry;
		return true;
	}
	/* GS/OS Reference, chapter 2, table 2-3 */
	dispatch->launch.active = false;
	cpu->a = image->owner;
	cpu->x = cpu->y = 0;
	cpu->d = image->direct_page;
	cpu->s = image->stack;
	cpu->pbr = (uint8_t)(image->entry >> 16);
	cpu->pc = (uint16_t)image->entry;
	cpu->e = false;
	cpu->p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
	return true;
invalid:
	dispatch->launch.active = false;
	iigs_omf_unload(dispatch->mm, image);
	dispatch->image = NULL;
	return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
}

bool iigs_dispatch_launch(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu,
	const struct iigs_omf *file, uint16_t owner, struct iigs_omf_image *image, struct iigs_omf_error *error)
{
	if (dispatch->guest_depth || dispatch->launch.active) {
		if (error)
			*error = (struct iigs_omf_error){.message = "another dispatch operation is in progress"};
		return false;
	}
	if (!iigs_omf_prepare(file, dispatch->mm, owner, 0, image, error))
		return false;
	if (!image->entry) {
		iigs_omf_unload(dispatch->mm, image);
		if (error)
			*error = (struct iigs_omf_error){.message = "load file has no main entry"};
		return false;
	}
	if (!iigs_omf_default_stack(dispatch->mm, image, error)) {
		iigs_omf_unload(dispatch->mm, image);
		return false;
	}
	iigs_dispatch_install(dispatch, cpu);
	dispatch->image = image;
	image->libraries = dispatch->libraries;
	dispatch->launch.next = 0;
	dispatch->launch.owner = owner;
	dispatch->launch.stack = cpu->s;
	dispatch->launch.emulation = cpu->e;
	dispatch->launch.active = true;
	return continue_launch(dispatch, cpu, error);
}

/* The instruction that a return address of a JSL belongs to */
static uint32_t jsl(uint32_t rtl)
{
	return (rtl & 0xff0000u) | (uint16_t)(rtl - 3);
}

/* The jump-table entry of a segment that is not in memory: load it, and go on in it as if the program had jumped there itself. */
static bool jump_load(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	uint32_t target;
	if (!dispatch->mm || !iigs_loader_jump(dispatch, dispatch->result.caller, &target))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	cpu->s = stack_address(cpu, 3);
	cpu->pc = (uint16_t)target;
	cpu->pbr = (uint8_t)(target >> 16);
	return true;
}

/* Go back to an RTL address that is on the stack, and take pop bytes off. */
static bool long_return(struct iigs_cpu *cpu, uint32_t rtl, unsigned pop)
{
	cpu->s = stack_address(cpu, pop);
	cpu->pc = (uint16_t)(rtl + 1);
	cpu->pbr = (uint8_t)(rtl >> 16);
	return true;
}

/* Take the parameters from under the two return addresses. */
static bool strip(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	uint8_t returns[6];
	if (!stack_read(cpu, 1, returns, 6) || !stack_write(cpu, cpu->y + 4u, returns + 3, 3))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	cpu->a = cpu->x;
	cpu->p = (uint8_t)((cpu->p & ~IIGS_P_C) | (cpu->x ? IIGS_P_C : 0));
	return long_return(cpu, iigs_read(returns, 3), cpu->y + 3u);
}

/* Have the guest's own tool set answer a call: the function gets its work area in A and Y, and finds two return addresses on the stack
 * (Toolbox Reference 2, appendix A).
 */
static bool enter_tool(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, const struct iigs_tool_slot *slot, uint32_t target, bool second)
{
	if (!second) {
		uint8_t rtl[3];
		struct iigs_cpu entry = *cpu;
		iigs_write(rtl, sizeof(rtl), TOOL_RETURN - 1);
		entry.s = stack_address(cpu, 0u - (unsigned)sizeof(rtl));
		if (!stack_write(&entry, 1, rtl, sizeof(rtl)))
			return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		cpu->s = entry.s;
	}
	cpu->a = (uint16_t)slot->work_area;
	cpu->y = (uint16_t)(slot->work_area >> 16);
	cpu->p &= (uint8_t)~(IIGS_P_M | IIGS_P_X);
	cpu->pc = (uint16_t)target;
	cpu->pbr = (uint8_t)(target >> 16);
	return true;
}

static bool dispatch_os(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_dispatch_result *report = &dispatch->result;
	uint8_t returns[3], bytes[6];
	if (!os_return_address(cpu, returns))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	uint32_t rtl = iigs_read(returns, 3);
	report->caller = jsl(rtl);
	if (report->vector == OS_VECTOR_STACK) {
		if (!os_stack_arguments(cpu, bytes))
			return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		memcpy(report->stack_bytes, bytes, sizeof(bytes));
		report->stack_size = sizeof(bytes);
	} else {
		for (unsigned i = 0; i < sizeof(bytes); ++i) {
			if (!iigs_guest_read(cpu->memory, (rtl & 0xff0000u) | (uint16_t)(rtl + 1 + i), bytes + i, 1))
				return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		}
	}
	report->family = IIGS_CALL_OS;
	report->number = (uint16_t)iigs_read(bytes, 2);
	report->parameter_block = iigs_read(bytes + 2, 4);
	report->call = iigs_call_lookup(report->family, report->number);
	if (!dispatch->os)
		return stop(dispatch, IIGS_DISPATCH_MISSING);
	if (report->call)
		return invoke(dispatch, cpu, iigs_os_handler, NULL);
	report->error = 0x01; /* a bad call number (GS/OS Reference, table 3-3) */
	if (dispatch->unserved)
		dispatch->unserved(dispatch->unserved_context, report);
	return complete_os(dispatch, cpu, report->error);
}

static bool absent_status(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool second)
{
	uint8_t rtl[3];
	const uint8_t inactive[2] = {0};
	if (!stack_read(cpu, 1, rtl, 3) || !stack_write(cpu, (second ? 6u : 3u) + 1, inactive, 2))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	cpu->a = 0x0001; /* toolNotFoundErr */
	cpu->p = (uint8_t)((cpu->p & ~IIGS_P_D) | IIGS_P_C);
	return long_return(cpu, iigs_read(rtl, 3), 3);
}

bool iigs_dispatch_trap(void *context, struct iigs_cpu *cpu)
{
	struct iigs_dispatch *dispatch = context;
	struct iigs_dispatch_result *report = &dispatch->result;
	uint8_t returns[6];
	*report = (struct iigs_dispatch_result){.vector = (uint32_t)cpu->pbr << 16 | cpu->pc};
	if (!cpu->memory || !cpu->memory->ram)
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	/* A routine that the program has put in the place of a vector, or the usual one that such a routine goes on to */
	uint32_t vector = iigs_firmware_saved(report->vector), target;
	if (vector != report->vector)
		report->vector = vector;
	else if (vector >> 8 == TOOL_VECTOR >> 8 && !(vector & 3) && iigs_firmware_patched(cpu->memory, vector, &target)) {
		if (!iigs_tool_target(cpu->memory, target))
			return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		cpu->pc = (uint16_t)target;
		cpu->pbr = (uint8_t)(target >> 16);
		return true;
	}
	if (vector == GUEST_RETURN || (vector == IIGS_FIRMWARE_RETURN && dispatch->guest_depth))
		return return_from_guest(dispatch, cpu, vector);
	if (iigs_firmware_owns(vector))
		return iigs_firmware_trap(dispatch, cpu);
	if (report->vector == RUN_RETURN && dispatch->runs && dispatch->guest_depth == dispatch->run_depth)
		return stop(dispatch, IIGS_DISPATCH_RETURNED);
	if (report->vector == INIT_RETURN) {
		if (!dispatch->launch.active || cpu->s != dispatch->launch.stack || cpu->e != dispatch->launch.emulation)
			return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		return continue_launch(dispatch, cpu, NULL);
	}
	if (report->vector == OS_VECTOR || report->vector == OS_VECTOR_STACK)
		return dispatch_os(dispatch, cpu);
	if (!stack_read(cpu, 1, returns, 3))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	report->caller = jsl(iigs_read(returns, 3));
	bool second = false;
	switch (report->vector) {
	case TOOL_RETURN:
		return long_return(cpu, iigs_read(returns, 3), 3);
	case TO_BUSY_STRIP:
	case TO_STRIP:
		return strip(dispatch, cpu);
	case MIDI_INPUT_POLL:
		if (dispatch->midi_poll.run)
			dispatch->midi_poll.run(dispatch->midi_poll.context);
		return long_return(cpu, iigs_read(returns, 3), 3);
	case IIGS_JUMP_LOAD_VECTOR:
		return jump_load(dispatch, cpu);
	case TOOL_VECTOR_2:
	case USER_VECTOR_2:
	case IIGS_NATIVE_TOOL_VECTOR:
		second = true;
		if (!stack_read(cpu, 4, returns + 3, 3))
			return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
		report->caller = jsl(iigs_read(returns + 3, 3));
		break;
	case TOOL_VECTOR:
	case USER_VECTOR:
		break;
	default:
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	}
	report->family = report->vector == USER_VECTOR || report->vector == USER_VECTOR_2 ? IIGS_CALL_USER : IIGS_CALL_TOOL;
	report->number = cpu->x;
	const struct iigs_call *call = report->call = iigs_call_lookup(report->family, report->number);
	if (dispatch->tools && !cpu->e && report->vector != IIGS_NATIVE_TOOL_VECTOR) {
		const struct iigs_tool_slot *slot = &dispatch->tools->slots[report->family == IIGS_CALL_USER][report->number & 0xff];
		uint32_t entry = iigs_tool_entry(cpu->memory, slot, report->number >> 8);
		if (entry && iigs_tool_target(cpu->memory, entry + 1))
			return enter_tool(dispatch, cpu, slot, entry + 1, second);
	}
	/* A Status call is how a program asks whether a tool set is there, also one that it has not loaded. The Tool Locator answers that
	 * there is none (Toolbox Reference 3, page 49-66), and the program finds FALSE in the room it has made for the result.
	 */
	if (!call && report->family == IIGS_CALL_TOOL && report->number >> 8 == 6 && dispatch->tools &&
		!iigs_tool_present(dispatch, report->number & 0xff))
		return absent_status(dispatch, cpu, second);
	if (!call)
		return stop(dispatch, IIGS_DISPATCH_MISSING);
	unsigned header = second ? 6u : 3u;
	unsigned length = 0;
	for (unsigned i = 0; i < call->parameter_count; ++i)
		length += call->parameter_bytes[i];
	unsigned total = length + call->result_bytes;
	if (!stack_read(cpu, header + 1, report->stack_bytes, total))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	report->stack_size = total;
	iigs_handler handler = iigs_handler_for(dispatch, call);
	if (!handler)
		return stop(dispatch, IIGS_DISPATCH_MISSING);
	/* Check now what complete_tool will write: the handler's work could not be taken back. */
	if (!stack_writable(cpu, header + length + 1, call->result_bytes) || (second && !stack_writable(cpu, length + 4, 3)))
		return stop(dispatch, IIGS_DISPATCH_BAD_FRAME);
	return invoke(dispatch, cpu, handler, NULL);
}
