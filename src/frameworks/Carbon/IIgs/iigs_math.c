// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Integer Math, Toolbox Reference 1, chapter 9. The manual rounds ties to the larger magnitude, which not all functions of the Macintosh do,
// so the products and quotients are made here. A call rounds if its description says so; otherwise the result is the next lower number
// (page 9-3). An address that is not memory gives $0B01.

#include "iigs_handlers.h"
#include "iigs_math.h"

#include <string.h>

enum { BAD_PARAMETER = 0x0b01, ILLEGAL_CHARACTER, NUMBER_OVERFLOW, STRING_OVERFLOW };

static struct iigs_math *math_of(const struct iigs_invocation *call)
{
	return call->context;
}

static uint16_t start_up(struct iigs_invocation *call)
{
	math_of(call)->active = true;
	return 0;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	math_of(call)->active = false;
	return 0;
}

static uint16_t nothing(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t status(struct iigs_invocation *call)
{
	call->value = math_of(call)->active ? 0xffff : 0;
	return 0;
}

/* The largest or smallest number for one that is out of range (page 9-3) */
static int32_t pinned(bool negative, uint64_t magnitude)
{
	if (negative)
		return magnitude >= 0x80000000u ? INT32_MIN : -(int32_t)magnitude;
	return magnitude > INT32_MAX ? INT32_MAX : (int32_t)magnitude;
}

static uint64_t size_of(int64_t value)
{
	return value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
}

/* value / 2^bits */
static int32_t shifted(int64_t value, unsigned bits)
{
	return pinned(value < 0, (size_of(value) + (1ull << (bits - 1))) >> bits);
}

/* dividend * 2^bits / divisor, rounded. GUESS: a division by zero is pinned like an overflow; the manual only says that there is no error. */
static int32_t ratio(int32_t dividend, int32_t divisor, unsigned bits)
{
	bool negative = (dividend < 0) != (divisor < 0);
	uint64_t under = size_of(divisor), over = size_of(dividend) << bits;
	if (!under)
		return pinned(dividend < 0, UINT64_MAX);
	return pinned(negative, over / under + (over % under >= under - over % under));
}

static int32_t signed_argument(const struct iigs_invocation *call, unsigned index)
{
	return (int32_t)call->arguments[index];
}

static uint16_t multiply(struct iigs_invocation *call)
{
	call->value = (uint32_t)((int32_t)(int16_t)call->arguments[0] * (int16_t)call->arguments[1]);
	return 0;
}

/* The remainder is above the quotient on the stack. */
static uint16_t signed_divide(struct iigs_invocation *call)
{
	int32_t dividend = (int16_t)call->arguments[0], divisor = (int16_t)call->arguments[1];
	if (!divisor)
		return BAD_PARAMETER;
	call->value = (uint16_t)(dividend / divisor) | (uint32_t)(uint16_t)(dividend % divisor) << 16;
	return 0;
}

static uint16_t unsigned_divide(struct iigs_invocation *call)
{
	uint32_t dividend = call->arguments[0], divisor = call->arguments[1];
	if (!divisor)
		return BAD_PARAMETER;
	call->value = dividend / divisor | dividend % divisor << 16;
	return 0;
}

static uint16_t answer_longs(struct iigs_invocation *call, uint32_t low, uint32_t high)
{
	uint8_t bytes[8];
	iigs_write(bytes, 4, low);
	iigs_write(bytes + 4, 4, high);
	return iigs_tool_result(call, bytes, sizeof(bytes)) ? 0 : BAD_PARAMETER;
}

static uint16_t long_multiply(struct iigs_invocation *call)
{
	/* GUESS: signed. The text says Longint values, the C declaration has Longword. */
	uint64_t product = (uint64_t)((int64_t)signed_argument(call, 0) * signed_argument(call, 1));
	return answer_longs(call, (uint32_t)product, (uint32_t)(product >> 32));
}

static uint16_t long_divide(struct iigs_invocation *call)
{
	uint32_t dividend = call->arguments[0], divisor = call->arguments[1];
	if (!divisor)
		return BAD_PARAMETER;
	return answer_longs(call, dividend / divisor, dividend % divisor);
}

/* Not rounded, as its description does not say that it is */
static uint16_t fix_ratio(struct iigs_invocation *call)
{
	int64_t numerator = (int64_t)(int16_t)call->arguments[0] * 0x10000;
	int32_t denominator = (int16_t)call->arguments[1];
	if (!denominator) {
		call->value = (uint32_t)pinned(numerator < 0, UINT64_MAX); /* GUESS: as in ratio() */
		return 0;
	}
	int64_t quotient = numerator / denominator;
	if (numerator % denominator && (numerator < 0) != (denominator < 0))
		--quotient;
	call->value = (uint32_t)pinned(quotient < 0, size_of(quotient));
	return 0;
}

/* The middle 32 bits of the product: neither rounded nor pinned (page 9-15) */
static uint16_t fix_multiply(struct iigs_invocation *call)
{
	call->value = (uint32_t)((uint64_t)((int64_t)signed_argument(call, 0) * signed_argument(call, 1)) >> 16);
	return 0;
}

static uint16_t frac_multiply(struct iigs_invocation *call)
{
	call->value = (uint32_t)shifted((int64_t)signed_argument(call, 0) * signed_argument(call, 1), 30);
	return 0;
}

static uint16_t fix_divide(struct iigs_invocation *call)
{
	call->value = (uint32_t)ratio(signed_argument(call, 0), signed_argument(call, 1), 16);
	return 0;
}

static uint16_t frac_divide(struct iigs_invocation *call)
{
	call->value = (uint32_t)ratio(signed_argument(call, 0), signed_argument(call, 1), 30);
	return 0;
}

static uint16_t fix_round(struct iigs_invocation *call)
{
	int32_t rounded = shifted(signed_argument(call, 0), 16);
	/* GUESS: 32767.5 and above are pinned like the other overflows. */
	call->value = (uint16_t)(rounded > INT16_MAX ? INT16_MAX : rounded);
	return 0;
}

static uint16_t frac_root(struct iigs_invocation *call)
{
	/* The root is rounded here, whether or not the function that is called rounds. */
	uint64_t square = (uint64_t)call->arguments[0] << 30;
	uint64_t root = (uint32_t)math_of(call)->root(signed_argument(call, 0));
	if (square > root * root && square - root * root > root)
		++root;
	call->value = (uint32_t)root;
	return 0;
}

static uint16_t frac_cosine(struct iigs_invocation *call)
{
	call->value = (uint32_t)math_of(call)->cosine(signed_argument(call, 0));
	return 0;
}

static uint16_t frac_sine(struct iigs_invocation *call)
{
	call->value = (uint32_t)math_of(call)->sine(signed_argument(call, 0));
	return 0;
}

static uint16_t fix_arctangent(struct iigs_invocation *call)
{
	/* GUESS: the angle of the point (input1, input2), as FixATan2(x, y) on the Mac; the manual does not say which is which. */
	call->value = (uint32_t)math_of(call)->arctangent(signed_argument(call, 0), signed_argument(call, 1));
	return 0;
}

static uint16_t high_word(struct iigs_invocation *call)
{
	call->value = call->arguments[0] >> 16;
	return 0;
}

static uint16_t low_word(struct iigs_invocation *call)
{
	call->value = call->arguments[0] & 0xffff;
	return 0;
}

static uint16_t long_to_fix(struct iigs_invocation *call)
{
	int64_t value = signed_argument(call, 0);
	call->value = (uint32_t)pinned(value < 0, size_of(value) << 16);
	return 0;
}

static uint16_t fix_to_long(struct iigs_invocation *call)
{
	call->value = (uint32_t)shifted(signed_argument(call, 0), 16);
	return 0;
}

static uint16_t fix_to_frac(struct iigs_invocation *call)
{
	int64_t value = signed_argument(call, 0);
	call->value = (uint32_t)pinned(value < 0, size_of(value) << 14);
	return 0;
}

static uint16_t frac_to_fix(struct iigs_invocation *call)
{
	call->value = (uint32_t)shifted(signed_argument(call, 0), 14);
	return 0;
}

/* An extended number is 64 bits of significand with the lowest byte first, the exponent and the sign (Apple Numerics Manual, appendix D). */
static uint16_t to_extended(struct iigs_invocation *call, unsigned fraction)
{
	int64_t value = signed_argument(call, 0);
	uint64_t significand = size_of(value);
	unsigned exponent = significand ? 16383 + 63 - fraction : 0;
	uint8_t bytes[10];
	while (significand && !(significand >> 63)) {
		significand <<= 1;
		--exponent;
	}
	iigs_write(bytes, 4, (uint32_t)significand);
	iigs_write(bytes + 4, 4, (uint32_t)(significand >> 32));
	iigs_write(bytes + 8, 2, exponent | (value < 0 ? 0x8000u : 0));
	return iigs_guest_write(call->memory, call->arguments[1], bytes, sizeof(bytes)) ? 0 : BAD_PARAMETER;
}

static uint16_t from_extended(struct iigs_invocation *call, unsigned fraction)
{
	uint8_t bytes[10];
	if (!iigs_guest_read(call->memory, call->arguments[0], bytes, sizeof(bytes)))
		return BAD_PARAMETER;
	uint64_t significand = iigs_read(bytes, 4) | (uint64_t)iigs_read(bytes + 4, 4) << 32;
	uint32_t head = iigs_read(bytes + 8, 2);
	/* The bits of the significand below the unit of the result. Not a number is pinned by its sign, as an infinity is. */
	int below = 16383 + 63 - (int)fraction - (int)(head & 0x7fff);
	uint64_t magnitude = below > 64 ? 0 : below == 64 ? significand >> 63 :
		below > 0 ? (significand >> below) + (significand >> (below - 1) & 1) : UINT64_MAX;
	if (!significand && (head & 0x7fff) != 0x7fff)
		magnitude = 0;
	call->value = (uint32_t)pinned(head & 0x8000, magnitude);
	return 0;
}

static uint16_t fix_to_extended(struct iigs_invocation *call)
{
	return to_extended(call, 16);
}

static uint16_t frac_to_extended(struct iigs_invocation *call)
{
	return to_extended(call, 30);
}

static uint16_t extended_to_fix(struct iigs_invocation *call)
{
	return from_extended(call, 16);
}

static uint16_t extended_to_frac(struct iigs_invocation *call)
{
	return from_extended(call, 30);
}

/* Writes the digits of a number right justified in a string of a given length. */
static uint16_t put_number(struct iigs_invocation *call, uint32_t address, uint32_t length, uint32_t value,
	unsigned base, bool negative, char pad)
{
	char digits[12];
	unsigned count = 0;
	do
		digits[count++] = "0123456789ABCDEF"[value % base];
	while (value /= base);
	if (negative)
		digits[count++] = '-';
	if (count > length)
		return STRING_OVERFLOW;
	if (!iigs_guest_range(call->memory, address, length, true))
		return BAD_PARAMETER;
	for (uint32_t i = 0; i < length; ++i) {
		uint32_t place = length - 1 - i;
		call->memory->ram[address + i] = (uint8_t)(place < count ? digits[place] : pad);
	}
	return 0;
}

/* GUESS: the manual allows blanks or zeros on the left. Zeros for hexadecimal numbers, as HexIt has them, and blanks for decimal ones. */
static uint16_t put_hex(struct iigs_invocation *call)
{
	return put_number(call, call->arguments[1], call->arguments[2], call->arguments[0], 16, false, '0');
}

static uint16_t put_decimal(struct iigs_invocation *call, int64_t value)
{
	uint32_t address = call->arguments[1], length = call->arguments[2];
	/* The word "zero" and a blank for a zero (Programmer's Reference for System 6.0.1, chapter 1) */
	bool word = address >> 31 && !value && length >= 5;
	address &= 0x7fffffff;
	uint16_t error = put_number(call, address, length, (uint32_t)size_of(value), 10, value < 0, ' ');
	if (word && !error)
		memcpy(call->memory->ram + address + length - 5, "zero ", 5);
	return error;
}

static uint16_t int_to_decimal(struct iigs_invocation *call)
{
	uint32_t value = call->arguments[0];
	return put_decimal(call, call->arguments[3] ? (int16_t)value : (int64_t)value);
}

static uint16_t long_to_decimal(struct iigs_invocation *call)
{
	uint32_t value = call->arguments[0];
	return put_decimal(call, call->arguments[3] ? (int32_t)value : (int64_t)value);
}

static int digit_of(uint8_t character)
{
	character &= 0x7f;
	if (character >= '0' && character <= '9')
		return character - '0';
	character |= 0x20;
	return character >= 'a' && character <= 'f' ? character - 'a' + 10 : 16;
}

/* Reads blanks, a sign if there may be one, and digits. GUESS: only blanks are a zero, and a blank after a digit is illegal, since the string
 * has to be right justified.
 */
static uint16_t get_number(struct iigs_invocation *call, int base, uint64_t limit, bool with_sign)
{
	uint32_t address = call->arguments[0], length = call->arguments[1];
	if (!iigs_guest_range(call->memory, address, length, false))
		return BAD_PARAMETER;
	const uint8_t *text = call->memory->ram + address;
	uint32_t i = 0;
	bool negative = false, sign = false, over = false;
	uint64_t value = 0;
	while (i < length && (text[i] & 0x7f) == ' ')
		++i;
	if (with_sign && i < length && ((text[i] & 0x7f) == '+' || (text[i] & 0x7f) == '-')) {
		negative = (text[i++] & 0x7f) == '-';
		sign = true;
	}
	if (sign && i == length)
		return ILLEGAL_CHARACTER;
	for (; i < length; ++i) {
		int digit = digit_of(text[i]);
		if (digit >= base)
			return ILLEGAL_CHARACTER;
		if (!over)
			value = value * (unsigned)base + (unsigned)digit;
		over = over || value > limit + negative;
	}
	if (over)
		return NUMBER_OVERFLOW;
	call->value = negative ? 0u - (uint32_t)value : (uint32_t)value;
	return 0;
}

static uint16_t hex_to_int(struct iigs_invocation *call)
{
	return get_number(call, 16, UINT16_MAX, false);
}

static uint16_t hex_to_long(struct iigs_invocation *call)
{
	return get_number(call, 16, UINT32_MAX, false);
}

static uint16_t decimal_to_int(struct iigs_invocation *call)
{
	bool is_signed = call->arguments[2] != 0;
	return get_number(call, 10, is_signed ? INT16_MAX : UINT16_MAX, is_signed);
}

static uint16_t decimal_to_long(struct iigs_invocation *call)
{
	bool is_signed = call->arguments[2] != 0;
	return get_number(call, 10, is_signed ? INT32_MAX : UINT32_MAX, is_signed);
}

static uint16_t hex_it(struct iigs_invocation *call)
{
	uint8_t bytes[4];
	for (unsigned i = 0; i < 4; ++i)
		bytes[i] = (uint8_t)"0123456789ABCDEF"[call->arguments[0] >> (12 - 4 * i) & 15];
	return iigs_tool_result(call, bytes, sizeof(bytes)) ? 0 : BAD_PARAMETER;
}

static const iigs_handler functions[] = {
	[0x01] = nothing, [0x02] = start_up, [0x03] = shut_down, [0x05] = start_up, [0x06] = status,
	[0x09] = multiply, [0x0a] = signed_divide, [0x0b] = unsigned_divide, [0x0c] = long_multiply, [0x0d] = long_divide,
	[0x0e] = fix_ratio, [0x0f] = fix_multiply, [0x10] = frac_multiply, [0x11] = fix_divide, [0x12] = frac_divide,
	[0x13] = fix_round, [0x14] = frac_root, [0x15] = frac_cosine, [0x16] = frac_sine, [0x17] = fix_arctangent,
	[0x18] = high_word, [0x19] = low_word, [0x1a] = long_to_fix, [0x1b] = fix_to_long, [0x1c] = fix_to_frac,
	[0x1d] = frac_to_fix, [0x1e] = fix_to_extended, [0x1f] = frac_to_extended, [0x20] = extended_to_fix, [0x21] = extended_to_frac,
	[0x22] = put_hex, [0x23] = put_hex, [0x24] = hex_to_int, [0x25] = hex_to_long,
	[0x26] = int_to_decimal, [0x27] = long_to_decimal, [0x28] = decimal_to_int, [0x29] = decimal_to_long, [0x2a] = hex_it,
};
static const struct iigs_handler_table handlers = IIGS_HANDLER_TABLE(functions);

bool iigs_math_register(struct iigs_math *math, struct iigs_dispatch *dispatch)
{
	/* The Tool Locator starts it when the system starts, so a program finds it active (Toolbox Reference 1, page 9-4). */
	math->active = true;
	/* The version of ROM 3 (IIgs Technical Note 100) */
	return iigs_dispatch_register(dispatch, 0x0b, (struct iigs_toolset){.version = 0x0300, .handlers = &handlers, .context = math});
}
