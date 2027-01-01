// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// SANE: Toolbox Reference 2, chapter 18, and Apple Numerics Manual, 2nd edition, chapters 11 to 17 and appendix D. The arithmetic is that of
// Darling's packages for the 68k. An operation is translated: its operands are laid out as those packages expect them (most significant byte
// first) in a small memory that only exists for the call, and the results are copied back. With an address that is not memory, a call does
// nothing else than take its parameters off the stack.

#include "iigs_handlers.h"
#include "iigs_math.h"

#include <string.h>

enum {
	SPACE_STACK = 0x100, SPACE_OPERANDS = 0x200, OPERAND_ROOM = 0x100, SPACE_SIZE = 0xb00,
	SPACE_ENVIRONMENT = 0xa4a,         /* where the 68k packages keep their environment word */
	SPACE_STRING = 0x40000000,         /* the guest's own string, which is only read */
	STRING_LIMIT = 0x10000,            /* a scanner is not sent further than this through a string without an end */
	PAGE_HALT = 24, PAGE_ENVIRONMENT = 28, PAGE_PENDING = 30, PAGE_X = 32, PAGE_Y = 33, /* fields of SANE's direct page, figure 18-2 */
	EXCEPTIONS = 0x1f, FLAGS = 0x1f00, HALTS = 0x1f,
	RECORD_DIGITS = 28, RECORD_SIZE = 33, SHARED_DIGITS = 19, /* the digits that the shared packages compute with */
};

/* The operand formats in the high byte of the opword (table D-11), and the same ones for the 68k (table E-11) */
enum format { EXTENDED, DOUBLE, SINGLE, LONG, INTEGER, COMP, FORMATS, DECIMAL, DECFORM };
static const uint8_t format_size[FORMATS] = { 10, 8, 4, 4, 2, 8 };
static const uint16_t format_68k[FORMATS] = { 0x0000, 0x0800, 0x1000, 0x2800, 0x2000, 0x3000 };

enum { DST, SRC, SRC2, SRC3 };
#define EXIT_OPWORD 0x0019u

struct space {
	uint8_t bytes[SPACE_SIZE];
	const struct iigs_memory *guest;
	uint32_t string;
};

static uint8_t space_read(void *context, uint32_t address)
{
	const struct space *space = context;
	if (address < SPACE_SIZE)
		return space->bytes[address];
	uint32_t offset = address - SPACE_STRING;
	uint8_t byte = 0;
	if (address >= SPACE_STRING && offset < STRING_LIMIT)
		iigs_guest_read(space->guest, space->string + offset, &byte, 1);
	return byte;
}

static void space_write(void *context, uint32_t address, uint8_t value)
{
	struct space *space = context;
	if (address < SPACE_SIZE)
		space->bytes[address] = value;
}

static uint8_t *operand(struct space *space, unsigned slot)
{
	return space->bytes + SPACE_OPERANDS + slot * OPERAND_ROOM;
}

static void put_big(uint8_t *bytes, unsigned size, uint32_t value)
{
	for (unsigned i = 0; i < size; ++i)
		bytes[i] = (uint8_t)(value >> (8 * (size - 1 - i)));
}

static uint32_t get_big(const uint8_t *bytes, unsigned size)
{
	uint32_t value = 0;
	for (unsigned i = 0; i < size; ++i)
		value = value << 8 | bytes[i];
	return value;
}

static void reverse(uint8_t *to, const uint8_t *from, unsigned size)
{
	for (unsigned i = 0; i < size; ++i)
		to[i] = from[size - 1 - i];
}

/* A decimal record: a word for the sign, a word for the exponent of the last digit, and the digits as a Pascal string, up to 28 of them here
 * and up to 20 for the 68k. The shared packages use 19 digits and only want to know whether there is anything after them.
 */
static void decimal_to_68k(uint8_t *to, const uint8_t *from)
{
	unsigned count = from[4] < RECORD_DIGITS ? from[4] : RECORD_DIGITS;
	int32_t exponent = (int16_t)iigs_read(from + 2, 2);
	bool number = count && from[5] >= '0' && from[5] <= '9', more = false;
	to[0] = (from[0] | from[1]) != 0;
	to[1] = 0;
	if (number && count > SHARED_DIGITS) {
		for (unsigned i = SHARED_DIGITS; i < count; ++i)
			more = more || from[5 + i] != '0';
		exponent += (int32_t)count - SHARED_DIGITS;
		count = SHARED_DIGITS;
	}
	if (count > SHARED_DIGITS)
		count = SHARED_DIGITS;
	memcpy(to + 5, from + 5, count);
	if (more)
		to[5 + count++] = '1';
	to[4] = (uint8_t)count;
	put_big(to + 2, 2, (uint16_t)(exponent > INT16_MAX ? INT16_MAX : exponent));
}

static void decimal_from_68k(uint8_t *to, const uint8_t *from)
{
	unsigned count = from[4] < SHARED_DIGITS + 1 ? from[4] : SHARED_DIGITS + 1;
	int16_t exponent = (int16_t)get_big(from + 2, 2);
	memset(to, 0, RECORD_SIZE);
	/* A 20th digit is beyond the exponent there. */
	if (count == SHARED_DIGITS + 1 && from[5] >= '0' && from[5] <= '9' && exponent > INT16_MIN)
		--exponent;
	to[0] = from[0];
	iigs_write(to + 2, 2, (uint16_t)exponent);
	to[4] = (uint8_t)count;
	memcpy(to + 5, from + 5, count);
}

static unsigned size_of(unsigned format)
{
	return format < FORMATS ? format_size[format] : format == DECIMAL ? RECORD_SIZE : 4;
}

static bool load(const struct iigs_invocation *call, struct space *space, unsigned slot, unsigned format, uint32_t address)
{
	uint8_t bytes[RECORD_SIZE];
	if (!iigs_guest_read(call->memory, address, bytes, size_of(format)))
		return false;
	uint8_t *to = operand(space, slot);
	if (format < FORMATS) {
		reverse(to, bytes, format_size[format]);
	} else if (format == DECIMAL) {
		decimal_to_68k(to, bytes);
	} else {
		to[0] = (bytes[0] | bytes[1]) != 0;
		reverse(to + 2, bytes + 2, 2);
	}
	return true;
}

static void store(struct iigs_invocation *call, struct space *space, unsigned slot, unsigned format, uint32_t address)
{
	uint8_t bytes[RECORD_SIZE];
	if (format < FORMATS)
		reverse(bytes, operand(space, slot), format_size[format]);
	else
		decimal_from_68k(bytes, operand(space, slot));
	iigs_guest_write(call->memory, address, bytes, size_of(format));
}

static struct iigs_sane *sane_of(const struct iigs_invocation *call)
{
	return call->context;
}

/* The environment and the halt vector are in the program's direct page. GUESS: before SANEStartUp and after SANEShutDown the calls work all the
 * same, with an environment that is kept here.
 */
static uint32_t page_read(const struct iigs_invocation *call, unsigned offset, unsigned size, uint32_t other)
{
	uint8_t bytes[4];
	const struct iigs_sane *sane = sane_of(call);
	return sane->active && iigs_guest_read(call->memory, sane->page + offset, bytes, size) ? iigs_read(bytes, size) : other;
}

static void page_write(struct iigs_invocation *call, unsigned offset, unsigned size, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, size, value);
	if (sane_of(call)->active)
		iigs_guest_write(call->memory, sane_of(call)->page + offset, bytes, size);
}

static uint16_t environment(const struct iigs_invocation *call)
{
	return (uint16_t)page_read(call, PAGE_ENVIRONMENT, 2, sane_of(call)->environment);
}

static void set_environment(struct iigs_invocation *call, uint32_t value)
{
	sane_of(call)->environment = (uint16_t)value;
	page_write(call, PAGE_ENVIRONMENT, 2, value);
}

/* Runs a 68k package on the operands and returns the exceptions of the operation. The rounding direction and precision are one bit lower
 * there (tables 14-1 and 22-1). GUESS: the undefined precision is extended.
 */
static bool run(struct iigs_invocation *call, struct space *space, iigs_sane_package *package, uint16_t opword,
	uint16_t *raised, uint8_t *status, uint32_t *d0)
{
	uint16_t word = environment(call);
	uint32_t precision = word & 0xc0;
	put_big(space->bytes + SPACE_ENVIRONMENT, 2, (word & 0xc000u) >> 1 | (precision == 0xc0 ? 0 : precision >> 1));
	uint8_t *stack = space->bytes + SPACE_STACK;
	put_big(stack + 4, 2, opword);
	for (unsigned slot = 0; slot < 4; ++slot)
		put_big(stack + 6 + 4 * slot, 4, slot == SRC3 && space->string ? (uint32_t)SPACE_STRING : (uint32_t)(SPACE_OPERANDS + slot * OPERAND_ROOM));
	struct iigs_sane_memory memory = { space_read, space_write, space };
	if (!package(&memory, SPACE_STACK, status, d0))
		return false;
	*raised = (uint16_t)(get_big(space->bytes + SPACE_ENVIRONMENT, 2) & FLAGS);
	return true;
}

static uint16_t answer(struct iigs_invocation *call, unsigned bytes, uint16_t x, uint16_t y, uint8_t mask, uint8_t status)
{
	call->extra_bytes = bytes;
	call->registers.set = true;
	call->registers.x = x;
	call->registers.y = y;
	call->registers.mask = mask;
	call->registers.status = status;
	return 0;
}

static uint16_t after_halt(struct iigs_invocation *call)
{
	const struct iigs_sane *sane = sane_of(call);
	/* The handler returns the exceptions that are to be set (Apple Numerics Manual, page 114). */
	set_environment(call, environment(call) | (uint32_t)(call->returned->registers.a & EXCEPTIONS) << 8);
	return answer(call, sane->pending.bytes, sane->pending.x, sane->pending.y, sane->pending.mask, sane->pending.status);
}

/* Set the exceptions of an operation, or call the halt handler of the program for them (chapter 15). A vector that is not memory is not
 * called.
 */
static uint16_t finish(struct iigs_invocation *call, uint16_t raised, uint16_t opword, const uint32_t address[3], unsigned bytes,
	uint16_t x, uint16_t y, uint8_t mask, uint8_t status)
{
	struct iigs_sane *sane = sane_of(call);
	uint16_t word = environment(call);
	uint32_t halt = page_read(call, PAGE_HALT, 4, sane->halt) & 0xffffff;
	uint16_t pending = raised >> 8;
	if (!(pending & word & HALTS) || !halt || !iigs_guest_range(call->memory, halt, 1, false) ||
		call->memory->page[halt >> 8] & IIGS_PAGE_TRAP) {
		set_environment(call, word | raised);
		return answer(call, bytes, x, y, mask, status);
	}
	page_write(call, 3, 3, call->report->caller + 3); /* as JSL pushed it; the return address below it would be in the system */
	page_write(call, 6, 2, call->cpu->d);
	page_write(call, 8, 2, call->cpu->dbr);
	page_write(call, 10, 2, opword);
	page_write(call, 12, 4, address[DST]);
	page_write(call, 16, 4, address[SRC]);
	page_write(call, 20, 4, address[SRC2]);
	page_write(call, PAGE_PENDING, 2, pending);
	page_write(call, PAGE_X, 2, x); /* its high byte is the low one of Y */
	page_write(call, PAGE_Y, 2, y);
	sane->pending.x = x;
	sane->pending.y = y;
	sane->pending.mask = mask;
	sane->pending.status = status;
	sane->pending.bytes = bytes;
	call->guest.target = halt;
	call->guest.resume = after_halt;
	call->guest.registers.a = pending;
	call->guest.registers.d = sane->page;
	return 0;
}

struct arguments {
	uint16_t opword;
	unsigned bytes;
	uint32_t address[3]; /* DST, SRC, SRC2; a source passed by value is its value */
};

/* The operands lie above the opword, the destination first. sizes[] ends with a 0. */
static bool take(const struct iigs_invocation *call, struct arguments *arguments, const uint8_t sizes[4])
{
	uint8_t bytes[2 + 3 * 4] = {0};
	unsigned size = 2;
	for (unsigned i = 0; i < 3 && sizes[i]; ++i)
		size += sizes[i];
	if (!iigs_tool_stack(call, 0, bytes, size))
		return false;
	unsigned offset = 2;
	for (unsigned i = 0; i < 3 && sizes[i]; offset += sizes[i++])
		arguments->address[i] = iigs_read(bytes + offset, sizes[i]);
	arguments->bytes = size;
	return true;
}

/* What the operations of FP816 take and give (tables D-11 to D-22) */
enum shape {
	NONE, UNARY, BINARY, COMPARE, REMAINDER, SCALE, COPY_SIGN, NEXT, CLASS, FROM_EXTENDED, TO_DECIMAL, FROM_DECIMAL,
	SET_ENVIRONMENT, GET_ENVIRONMENT, SET_HALT, GET_HALT, SET_EXCEPTION, TEST_EXCEPTION, ENTRY, EXIT
};
static const uint8_t shapes[0x20] = {
	[0x00] = BINARY, [0x02] = BINARY, [0x04] = BINARY, [0x06] = BINARY, [0x08] = COMPARE, [0x0a] = COMPARE, [0x0c] = REMAINDER,
	[0x0e] = BINARY, [0x10] = FROM_EXTENDED, [0x12] = UNARY, [0x14] = UNARY, [0x16] = UNARY, [0x18] = SCALE, [0x1a] = UNARY,
	[0x1c] = CLASS, [0x1e] = NEXT, [0x0d] = UNARY, [0x0f] = UNARY, [0x11] = COPY_SIGN, [0x0b] = TO_DECIMAL, [0x09] = FROM_DECIMAL,
	[0x01] = SET_ENVIRONMENT, [0x03] = GET_ENVIRONMENT, [0x05] = SET_HALT, [0x07] = GET_HALT, [0x15] = SET_EXCEPTION,
	[0x1b] = TEST_EXCEPTION, [0x17] = ENTRY, [0x19] = EXIT,
};
static const uint8_t shape_sizes[][4] = {
	[NONE] = {0}, [UNARY] = {4}, [BINARY] = {4, 4}, [COMPARE] = {4, 4}, [REMAINDER] = {4, 4}, [SCALE] = {4, 2}, [COPY_SIGN] = {4, 4},
	[NEXT] = {4, 4}, [CLASS] = {4}, [FROM_EXTENDED] = {4, 4}, [TO_DECIMAL] = {4, 4, 4}, [FROM_DECIMAL] = {4, 4},
	[SET_ENVIRONMENT] = {2}, [GET_ENVIRONMENT] = {0}, [SET_HALT] = {4}, [GET_HALT] = {0}, [SET_EXCEPTION] = {2},
	[TEST_EXCEPTION] = {2}, [ENTRY] = {4}, [EXIT] = {2},
};

/* An opword that no table has. How much is on the stack is not known, so the program cannot go on. */
static uint16_t unknown(struct iigs_invocation *call)
{
	call->dispatch->result.stop = IIGS_DISPATCH_MISSING;
	return 0;
}

static uint16_t control(struct iigs_invocation *call, enum shape shape, const struct arguments *arguments)
{
	static const uint32_t none[3] = {0};
	uint32_t value = arguments->address[DST];
	uint16_t word = environment(call);
	uint8_t bytes[2];
	switch (shape) {
	case SET_ENVIRONMENT:
		set_environment(call, value);
		break;
	case GET_ENVIRONMENT:
		return answer(call, arguments->bytes, word, word >> 8, 0, 0);
	case SET_HALT:
		sane_of(call)->halt = value;
		page_write(call, PAGE_HALT, 4, value);
		break;
	case GET_HALT:
		value = page_read(call, PAGE_HALT, 4, sane_of(call)->halt);
		return answer(call, arguments->bytes, (uint16_t)value, (uint16_t)(value >> 8), 0, 0);
	case SET_EXCEPTION:
		return finish(call, (uint16_t)((value & EXCEPTIONS) << 8), arguments->opword, none, arguments->bytes, 0, 0, 0, 0);
	case TEST_EXCEPTION:
		return answer(call, arguments->bytes, 0, 0, IIGS_P_Z, word >> 8 & value & EXCEPTIONS ? 0 : IIGS_P_Z);
	case ENTRY:
		iigs_write(bytes, 2, word);
		iigs_guest_write(call->memory, value, bytes, 2);
		set_environment(call, 0);
		break;
	default:
		set_environment(call, value);
		return finish(call, word & FLAGS, arguments->opword, none, arguments->bytes, 0, 0, 0, 0);
	}
	return answer(call, arguments->bytes, 0, 0, 0, 0);
}

/* Table 20-1 has the relation of the destination to the source in the 68k's flags, table 12-1 that of the source to the destination. */
static uint16_t relation(uint8_t status, uint8_t *flags)
{
	if (status & 4) {
		*flags = IIGS_P_Z;
		return 0x0002;
	}
	if (status & 2) {
		*flags = 0;
		return 0x0101;
	}
	*flags = status & 1 ? IIGS_P_V : IIGS_P_N;
	return status & 1 ? 0x4040 : 0x8080;
}

static uint16_t fp816(struct iigs_invocation *call)
{
	struct arguments arguments = {0};
	struct space space = { .guest = call->memory };
	uint8_t head[2];
	if (!iigs_tool_stack(call, 0, head, 2))
		return unknown(call);
	uint16_t opword = arguments.opword = (uint16_t)iigs_read(head, 2);
	unsigned operation = opword & 0xff, format = opword >> 8;
	enum shape shape = operation < sizeof(shapes) ? shapes[operation] : NONE;
	if (shape == NONE || !take(call, &arguments, shape_sizes[shape]))
		return unknown(call);
	if (shape >= SET_ENVIRONMENT)
		return control(call, shape, &arguments);

	const uint32_t *address = arguments.address;
	uint32_t decimal = address[DST];
	uint16_t x = 0, y = 0, raised = 0;
	uint8_t mask = 0, flags = 0, status = 0;
	uint32_t d0 = 0;
	unsigned in[3] = { EXTENDED, format, DECFORM }, out = EXTENDED, result = DST;
	bool reads_destination = true;
	if (format >= FORMATS)
		return unknown(call);
	uint16_t opword_68k = (uint16_t)(format_68k[format] | operation);

	switch (shape) {
	case UNARY:
		break;
	case BINARY:
		reads_destination = operation != 0x0e;
		break;
	case SCALE:
		put_big(operand(&space, SRC), 2, address[SRC]);
		break;
	case COPY_SIGN: {
		/* The destination gets the sign of the source here, and of any format; on the 68k it is the other way round. */
		uint8_t sign, head_byte;
		if (iigs_guest_read(call->memory, address[SRC] + format_size[format] - 1, &sign, 1) &&
			iigs_guest_read(call->memory, address[DST] + 9, &head_byte, 1)) {
			head_byte = (uint8_t)((head_byte & 0x7f) | (sign & 0x80));
			iigs_guest_write(call->memory, address[DST] + 9, &head_byte, 1);
		}
		return answer(call, arguments.bytes, 0, 0, 0, 0);
	}
	case NEXT:
		/* The 68k moves its source toward its destination. */
		opword_68k = (uint16_t)(format_68k[format] | 0x13);
		in[DST] = in[SRC] = out = format;
		result = SRC;
		break;
	case CLASS:
		in[SRC] = format;
		break;
	case FROM_EXTENDED:
		in[SRC] = EXTENDED;
		out = format;
		reads_destination = false;
		break;
	case TO_DECIMAL:
		out = DECIMAL;
		reads_destination = false;
		break;
	case FROM_DECIMAL:
		in[SRC] = DECIMAL;
		out = format;
		reads_destination = false;
		break;
	default:
		break;
	}

	bool good;
	if (shape == NEXT)
		good = load(call, &space, SRC, format, address[DST]) && load(call, &space, DST, format, address[SRC]);
	else if (shape == CLASS)
		good = load(call, &space, SRC, format, address[DST]);
	else
		good = (!reads_destination || load(call, &space, DST, EXTENDED, address[DST])) &&
			(shape == UNARY || shape == SCALE || load(call, &space, SRC, in[SRC], address[SRC])) &&
			(shape != TO_DECIMAL || load(call, &space, SRC2, DECFORM, address[SRC2]));
	if (shape == CLASS && (format == INTEGER || format == LONG)) {
		/* The 68k has no class of an integer; it is that of its value. */
		bool zero = !get_big(operand(&space, SRC), format_size[format]);
		y = operand(&space, SRC)[0] & 0x80;
		return answer(call, arguments.bytes, (uint16_t)((zero ? 0xff : 0) | y << 8), y, IIGS_P_N, (uint8_t)y);
	}
	if (!good)
		return answer(call, arguments.bytes, 0, 0, 0, 0);
	if (!run(call, &space, iigs_sane_fp68k, opword_68k, &raised, &status, &d0))
		return unknown(call);

	switch (shape) {
	case COMPARE:
		x = relation(status, &flags);
		y = x >> 8;
		mask = IIGS_P_Z | IIGS_P_N | IIGS_P_V;
		return finish(call, raised, opword, address, arguments.bytes, x, y, mask, flags);
	case CLASS: {
		/* 1 to 6 and the sign there (table 20-2), -4 to 1 here (table 12-2) */
		int kind = (int16_t)get_big(operand(&space, DST), 2);
		y = operand(&space, SRC)[0] & 0x80;
		x = (uint16_t)((uint8_t)((kind < 0 ? -kind : kind) - 5) | y << 8);
		return finish(call, raised, opword, address, arguments.bytes, x, y, IIGS_P_N, (uint8_t)y);
	}
	case REMAINDER: {
		int quotient = (int16_t)d0;
		uint8_t before = 0, by = 0;
		iigs_guest_read(call->memory, address[DST] + 9, &before, 1);
		iigs_guest_read(call->memory, address[SRC] + format_size[format] - 1, &by, 1);
		/* A quotient of 128 has none of the seven bits: it is still negative if the signs differ and the number changed. */
		uint8_t old[10], new[10];
		reverse(new, operand(&space, DST), 10);
		iigs_guest_read(call->memory, address[DST], old, 10);
		bool negative = quotient < 0 || (!quotient && (before ^ by) & 0x80 && memcmp(old, new, 10));
		y = negative ? 0x80 : 0;
		x = (uint16_t)((quotient < 0 ? -quotient : quotient) | (negative ? 0x8080 : 0));
		mask = IIGS_P_N;
		flags = negative ? IIGS_P_N : 0;
		break;
	}
	case TO_DECIMAL: {
		/* Too large for the fixed style: the digits there are and an exponent (page 102), where the 68k has a question mark. */
		uint8_t *record = operand(&space, DST);
		if (record[4] == 1 && record[5] == '?') {
			operand(&space, SRC2)[0] = 0;
			put_big(operand(&space, SRC2) + 2, 2, SHARED_DIGITS);
			run(call, &space, iigs_sane_fp68k, opword_68k, &raised, &status, &d0);
		}
		break;
	}
	default:
		break;
	}
	store(call, &space, result, out, address[DST]);
	if (shape == TO_DECIMAL) {
		/* A halt handler finds the decimal record under A and the decform record under C (page 113). */
		arguments.address[DST] = address[SRC2];
		arguments.address[SRC2] = decimal;
	}
	return finish(call, raised, opword, address, arguments.bytes, x, y, mask, flags);
}

static uint16_t elems816(struct iigs_invocation *call)
{
	/* The trigonometric functions are in another order there (tables D-23 and E-23). */
	static const uint8_t others[4] = { 0x1e, 0x18, 0x1a, 0x1c };
	struct arguments arguments = {0};
	struct space space = { .guest = call->memory };
	uint8_t head[2], status = 0;
	uint16_t raised = 0;
	uint32_t d0 = 0;
	if (!iigs_tool_stack(call, 0, head, 2) || head[0] > 0x20 || head[0] & 1)
		return unknown(call);
	unsigned operation = head[0];
	bool integer = operation == 0x10, power = operation == 0x12, financial = operation == 0x14 || operation == 0x16;
	const uint8_t sizes[4] = { 4, integer ? 2 : power || financial ? 4 : 0, financial ? 4 : 0, 0 };
	if (!take(call, &arguments, sizes))
		return unknown(call);
	const uint32_t *address = arguments.address;
	static const uint32_t none[3] = {0};
	bool good = financial || load(call, &space, DST, EXTENDED, address[DST]);
	if (integer)
		put_big(operand(&space, SRC), 2, address[SRC]);
	else if (power || financial)
		good = good && load(call, &space, SRC, EXTENDED, address[SRC]);
	if (financial)
		good = good && load(call, &space, SRC2, EXTENDED, address[SRC2]);
	uint16_t opword = operation >= 0x18 && operation <= 0x1e ? others[(operation - 0x18) / 2] : (uint16_t)operation;
	if (!good || !run(call, &space, iigs_sane_elems68k, opword, &raised, &status, &d0))
		return answer(call, arguments.bytes, 0, 0, 0, 0);
	store(call, &space, DST, EXTENDED, address[DST]);
	/* These functions halt in the Procedure-Exit call at their end (chapter 15). */
	return finish(call, raised, EXIT_OPWORD, none, arguments.bytes, 0, 0, 0, 0);
}

static uint16_t scan(struct iigs_invocation *call, bool pascal)
{
	/* Pushed in this order: string, index, decimal record, valid prefix; so the last one is the first here. */
	uint8_t bytes[18], word[2];
	struct space space = { .guest = call->memory };
	uint16_t raised;
	uint8_t status = 0;
	uint32_t d0 = 0, address[4];
	if (!iigs_tool_stack(call, 0, bytes, sizeof(bytes)))
		return unknown(call);
	for (unsigned i = 0; i < 4; ++i)
		address[i] = iigs_read(bytes + 2 + 4 * i, 4);
	space.string = address[SRC3];
	if (iigs_guest_read(call->memory, address[SRC2], word, 2)) {
		reverse(operand(&space, SRC2), word, 2);
		if (run(call, &space, iigs_sane_decstr68k, pascal ? 2 : 4, &raised, &status, &d0)) {
			store(call, &space, SRC, DECIMAL, address[SRC]);
			reverse(word, operand(&space, SRC2), 2);
			iigs_guest_write(call->memory, address[SRC2], word, 2);
			iigs_write(word, 2, operand(&space, DST)[0]);
			iigs_guest_write(call->memory, address[DST], word, 2);
		}
	}
	return answer(call, sizeof(bytes), 0, 0, 0, 0);
}

static uint16_t format_decimal(struct iigs_invocation *call)
{
	static const uint8_t sizes[4] = { 4, 4, 4, 0 };
	struct arguments arguments = {0};
	struct space space = { .guest = call->memory };
	uint16_t raised;
	uint8_t status = 0;
	uint32_t d0 = 0;
	if (!take(call, &arguments, sizes))
		return unknown(call);
	if (load(call, &space, SRC, DECIMAL, arguments.address[SRC]) && load(call, &space, SRC2, DECFORM, arguments.address[SRC2])) {
		uint8_t *digits = operand(&space, SRC) + 4;
		/* The mark for more digits is not one to print. */
		if (digits[0] > SHARED_DIGITS)
			digits[0] = SHARED_DIGITS;
		if (run(call, &space, iigs_sane_decstr68k, 3, &raised, &status, &d0))
			iigs_guest_write(call->memory, arguments.address[DST], operand(&space, DST), operand(&space, DST)[0] + 1u);
	}
	return answer(call, arguments.bytes, 0, 0, 0, 0);
}

/* QUIRK: opword 0 is the Pascal scanner, 1 the formatter and 2 the C scanner. This contradicts table D-24 of the Apple Numerics Manual (second
 * edition, page 260), which prints 2, 3 and 4, the numbers that table E-24 has for the 68000.
 * Evidence: opwords found in calls of several independent third-party programs: 0 in three, 1 in five, 2 in one, 3 and 4 in none. Not observed
 * on the original. That 2 is the C scanner rests on one program and on the order of the other two (inference).
 * Test: quirk_scanner_opwords in tests/iigs/check_sane.c
 */
static uint16_t decstr816(struct iigs_invocation *call)
{
	uint8_t head[2];
	if (!iigs_tool_stack(call, 0, head, 2))
		return unknown(call);
	switch (head[0]) {
	case 0:
		return scan(call, true);
	case 1:
		return format_decimal(call);
	case 2:
		return scan(call, false);
	default:
		return unknown(call);
	}
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_sane *sane = sane_of(call);
	sane->active = true;
	sane->page = (uint16_t)call->arguments[0];
	sane->halt = 0;
	set_environment(call, 0);
	page_write(call, PAGE_HALT, 4, 0);
	return 0;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	struct iigs_sane *sane = sane_of(call);
	sane->active = false;
	sane->environment = 0;
	sane->halt = 0;
	return 0;
}

static uint16_t nothing(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t is_active(struct iigs_invocation *call)
{
	call->value = sane_of(call)->active ? 0xffff : 0;
	return 0;
}

/* Toolbox Reference 2, chapter 18, numbers DecStr816 10 and Elems816 11; a note on page 85 of the Apple Numerics Manual has them the other way
 * round.
 */
static const iigs_handler functions[] = {
	[0x01] = nothing, [0x02] = start_up, [0x03] = shut_down, [0x05] = shut_down, [0x06] = is_active,
	[0x09] = fp816, [0x0a] = decstr816, [0x0b] = elems816,
};
static const struct iigs_handler_table handlers = IIGS_HANDLER_TABLE(functions);

bool iigs_sane_register(struct iigs_sane *sane, struct iigs_dispatch *dispatch)
{
	/* The version of ROM 3 (IIgs Technical Note 100) */
	return iigs_dispatch_register(dispatch, 0x0a, (struct iigs_toolset){.version = 0x0300, .handlers = &handlers, .context = sane});
}
