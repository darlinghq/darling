// Copyright (C) 2026 Darling contributors
//
// MULU, MULS, DIVU and DIVS with word and long operands

#include "m68k_jit_diff.h"

// the extension word of the long forms
#define SIGNED 0x800
#define WIDE 0x400
#define EXT(dl, dh, flags) ((uint16_t) ((dl) << 12 | (flags) | (dh)))
// all effective addresses but An
#define DATA_MODES 0xFFD

static const uint32_t limits[] = { 0, 1, 2, 3, 0x7F, 0x80, 0x7FFF, 0x8000, 0x8001, 0xFFFF, 0x10000, 0x10001,
	0x40000000, 0x7FFFFFFF, 0x80000000, 0x80000001, 0xFFFF0000, 0xFFFF7FFF, 0xFFFF8000, 0xFFFFFFFE, 0xFFFFFFFF };
#define NLIMITS (sizeof(limits) / sizeof(limits[0]))

static uint32_t limit(void)
{
	return rnd() % 4 ? limits[rnd() % NLIMITS] : rnd();
}

static int muldiv_sweep(uint16_t op)
{
	const int line = op >> 12, mode = op >> 3 & 7, reg = op & 7;
	const int word_form = (line == 0x8 || line == 0xC) && (op & 0xC0) == 0xC0;
	if ((!word_form && (op & 0xFF80) != 0x4C00) || mode == 1 || (mode == 7 && reg > 4))
		return -1;
	const int divide = word_form ? line == 0x8 : op >> 6 & 1;
	const uint16_t ext = (uint16_t) rnd();
	const int dh = ext & 7, wide = !word_form && ext & WIDE;
	const struct operand o = { mode, reg };
	const int compiled = sweep_operands(&o, 1, word_form ? 2 : 4);
	if (!word_form)
	{
		memmove(at(CODE + 4), at(CODE + 2), 12);
		wr16(CODE + 2, ext);
	}
	if (!divide)
		return compiled;
	// a small dividend and a divisor that is not zero, so that the quotient fits
	for (int i = 0; i < 8; i++)
		wr32(R_D(i), 1 + rnd() % 63);
	if (wide)
		wr32(R_D(dh), 0);
	return compiled && !(wide && !mode && reg == dh);
}

enum { MULUW, MULSW, DIVUW, DIVSW, MULL32, MULL64, DIVL32, DIVL64, KINDS };

// MOVE.L #value,Dn
static int load(uint16_t* out, int n, uint32_t value)
{
	out[0] = (uint16_t) (0x203C | n << 9);
	out[1] = HI(value);
	out[2] = LO(value);
	return 3;
}

// A division by an immediate whose quotient is at an end of its range, or just outside it
static int boundary(uint16_t* words)
{
	const int lng = rnd() & 1, sign = rnd() & 1, wide = lng && rnd() & 1;
	const int dl = rnd() & 7, dh = (dl + 1) & 7;
	const uint64_t top = 1ull << (lng ? 32 : 16);
	const int64_t ends[] = { (int64_t) (sign ? top / 2 : top) - 1, -(int64_t) (sign ? top / 2 : 0) };
	const int end = sign && rnd() & 1;
	const int64_t q = ends[end] + (rnd() & 1 ? (end ? -1 : 1) : 0);
	int64_t d = 1 + rnd() % 100;
	if (sign && rnd() & 1)
		d = -d;
	const int64_t rest = (int64_t) (rnd() % (uint32_t) (d < 0 ? -d : d));
	const uint64_t dividend = (uint64_t) (q * d + (q * d < 0 ? -rest : rest));
	int n = load(words, dl, (uint32_t) dividend);
	const int64_t high = (int32_t) (dividend >> 32);
	if (wide && high >= -128 && high < 128)
		words[n++] = (uint16_t) (0x7000 | dh << 9 | (high & 0xFF));
	if (!lng)
	{
		words[n++] = (uint16_t) (0x80FC | dl << 9 | sign << 8);
		words[n++] = (uint16_t) d;
		return n;
	}
	words[n++] = 0x4C7C;
	words[n++] = EXT(dl, wide ? dh : (int) (rnd() & 7), (sign ? SIGNED : 0) | (wide ? WIDE : 0));
	words[n++] = HI((uint32_t) d);
	words[n++] = LO((uint32_t) d);
	return n;
}

static int muldiv_random(uint16_t* words)
{
	if (!(rnd() % 6))
		return boundary(words);
	const int kind = rnd() % KINDS;
	const int word_form = kind < MULL32;
	const int divide = kind == DIVUW || kind == DIVSW || kind >= DIVL32;
	const int size = word_form ? 2 : 4;
	const struct operand o = random_operand(DATA_MODES);
	const int dl = rnd() & 7, dh = rnd() % 4 ? (int) (rnd() & 7) : dl;
	int n = 0;
	// a register operand, a factor or the dividend at a limit
	if (!(rnd() % 3))
		n = load(words, !o.mode && rnd() & 1 ? o.reg : rnd() & 3 ? dl : dh, limit());
	uint16_t* const op = words + n;
	int length = 1;
	if (word_form)
		op[0] = (uint16_t) ((divide ? 0x80C0 : 0xC0C0) | dl << 9 | (kind == MULSW || kind == DIVSW) << 8);
	else
	{
		op[0] = divide ? 0x4C40 : 0x4C00;
		// with the reserved bits as they come
		op[1] = EXT(dl, dh, (rnd() & 1 ? SIGNED : 0) | (kind == MULL64 || kind == DIVL64 ? WIDE : 0) | (rnd() & 0x83F8));
		length = 2;
	}
	op[0] |= (uint16_t) (o.mode << 3 | o.reg);
	const int ext = ea_words(o, size, 1, op + length);
	if (o.mode == 7 && o.reg == 4)
	{
		const uint32_t v = limit();
		op[length] = word_form ? LO(v) : HI(v);
		op[length + 1] = LO(v);
	}
	return n + length + ext;
}

// The instruction after MOVEQ, whose flags a division left to the interpreter must find, and before MOVEA, which keeps
// its flags; D0 to D2 and A0 as given. Returns the instructions that ran in compiled code.
static uint64_t run_one(const uint16_t* words, size_t n, uint32_t d0, uint32_t d1, uint32_t d2, uint32_t a0)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	if (extra)
		memset(at(extra), 0x5A, page);
	wr16(CODE, rnd() & 1 ? 0x7A00 : 0x7AFF);   // MOVEQ #0 or #-1,D5
	put(CODE + 2, words, n);
	wr16(CODE + 2 + 2 * (uint32_t) n, 0x2448);   // MOVEA.L A0,A2
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	wr32(R_D(0), d0);
	wr32(R_D(1), d1);
	wr32(R_D(2), d2);
	wr32(R_A(0), a0);
	const uint64_t count = compiled_instructions();
	compare(0);
	return compiled_instructions() - count;
}

// Dl, Dh and the operand register, apart and the same
static const int registers[][3] = { { 0, 1, 2 }, { 0, 0, 2 }, { 0, 1, 0 }, { 0, 1, 1 }, { 0, 0, 0 } };
#define NREGISTERS (sizeof(registers) / sizeof(registers[0]))

static void directed_products(void)
{
	for (size_t i = 0; i < NLIMITS; i++)
		for (size_t j = 0; j < NLIMITS; j++)
			for (int sign = 0; sign < 2; sign++)
			{
				const uint16_t word_form = (uint16_t) (0xC0C2 | sign << 8);   // MULx.W D2,D0
				check(run_one(&word_form, 1, limits[i], 0, limits[j], 0) == 3, "a word product ran in compiled code");
				for (int wide = 0; wide < 2; wide++)
				{
					const int* const r = registers[rnd() % NREGISTERS];
					const uint16_t words[] = { (uint16_t) (0x4C00 | r[2]),
						EXT(r[0], r[1], (sign ? SIGNED : 0) | (wide ? WIDE : 0)) };
					uint32_t d[3] = { limits[i], limits[j], limits[j] };
					d[r[2]] = limits[j];
					d[r[0]] = limits[i];
					check(run_one(words, 2, d[0], d[1], d[2], 0) == 3, "a long product ran in compiled code");
				}
			}
}

// A division with D2 or the register of `r` as divisor: compiled when the quotient fits, else left to the interpreter,
// which after an overflow goes on into compiled code
static void divide(int lng, int sign, int wide, const int* r, uint64_t dividend, uint32_t divisor)
{
	uint32_t d[3] = { 0, 0, 0 };
	d[r[0]] = (uint32_t) dividend;
	if (wide)
		d[r[1]] = (uint32_t) (dividend >> 32);
	if (r[0] == r[1] && wide)
		d[r[0]] = (uint32_t) dividend;
	d[r[2]] = divisor;
	// what the registers then hold
	const __int128 top = (__int128) 1 << (lng ? 32 : 16);
	const uint64_t whole = wide ? (uint64_t) d[r[1]] << 32 | d[r[0]] : d[r[0]];
	const __int128 n = !sign ? (__int128) whole : wide ? (__int128) (int64_t) whole : (__int128) (int32_t) whole;
	const uint32_t low = lng ? d[r[2]] : d[r[2]] & 0xFFFF;
	const __int128 by = !sign ? (__int128) low : lng ? (__int128) (int32_t) low : (__int128) (int16_t) low;
	uint64_t want = 1;
	if (by)
		want = n / by >= (sign ? -top / 2 : 0) && n / by < (sign ? top / 2 : top) ? 3 : 2;
	uint16_t words[2] = { (uint16_t) (0x80C0 | r[0] << 9 | sign << 8 | r[2]) };
	if (lng)
	{
		words[0] = (uint16_t) (0x4C40 | r[2]);
		words[1] = EXT(r[0], r[1], (sign ? SIGNED : 0) | (wide ? WIDE : 0));
	}
	check(run_one(words, lng ? 2 : 1, d[0], d[1], d[2], 0) == want, "the quotients that are compiled");
}

static void directed_quotients(void)
{
	static const int32_t divisors[] = { 1, -1, 2, -2, 3, 7, -7, 0x7FFF, -0x7FFF, 0x8000, -0x8000, 0xFFFF, 0x10001,
		0x7FFFFFFF, INT32_MIN, 0 };
	for (int lng = 0; lng < 2; lng++)
		for (int sign = 0; sign < 2; sign++)
			for (int wide = 0; wide <= lng; wide++)
				for (size_t k = 0; k < sizeof(divisors) / sizeof(divisors[0]); k++)
				{
					const __int128 top = (__int128) 1 << (lng ? 32 : 16);
					const __int128 high = sign ? top / 2 : top, low = sign ? -top / 2 : 0;
					const __int128 quotients[] = { 0, 1, -1, high - 1, high, low, low - 1 };
					const int32_t d = divisors[k];
					const __int128 by = !sign ? (__int128) (lng ? (uint32_t) d : (uint16_t) d)
						: (__int128) (lng ? d : (int16_t) d);
					for (size_t q = 0; q < sizeof(quotients) / sizeof(quotients[0]); q++)
						for (int rest = 0; rest < 2; rest++)
						{
							const __int128 product = quotients[q] * by;
							const __int128 most = by < 0 ? -by - 1 : by - 1;
							const __int128 n = product + (rest ? (product < 0 ? -most : most) : 0);
							divide(lng, sign, wide, registers[0], (uint64_t) n, (uint32_t) d);
						}
				}
	// the ends of the dividends, and the registers shared
	static const uint64_t dividends[] = { 0, 1, 5, 0x7FFF, 0x8000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x100000000,
		0x7FFFFFFFFFFFFFFF, 0x8000000000000000, 0x8000000000000001, 0xFFFFFFFF00000000, 0xFFFFFFFF80000000,
		0xFFFFFFFF7FFFFFFF, 0xFFFFFFFFFFFFFFFF };
	for (int lng = 0; lng < 2; lng++)
		for (int sign = 0; sign < 2; sign++)
			for (int wide = 0; wide <= lng; wide++)
				for (size_t r = 0; r < NREGISTERS; r++)
					for (size_t i = 0; i < sizeof(dividends) / sizeof(dividends[0]); i++)
						for (size_t j = 0; j < NLIMITS; j++)
							if (!r || !(j % 3))
								divide(lng, sign, wide, registers[r], dividends[i], limits[j]);
}

// Operands in memory: faults of each size, and (A0)+ and -(A0) with a divisor that is zero or too small
static void directed_operands(void)
{
	// a page with nothing mapped on either side
	const uint32_t lone = base + 0xA0000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	static const int modes[] = { 2, 3, 4 };
	// MULU.W, MULS.W, DIVU.W, DIVS.W, then MULx.L and DIVx.L with their extension words
	static const uint16_t forms[][2] = { { 0xC0C0, 0 }, { 0xC1C0, 0 }, { 0x80C0, 0 }, { 0x81C0, 0 },
		{ 0x4C00, EXT(0, 1, 0) }, { 0x4C00, EXT(0, 1, SIGNED | WIDE) }, { 0x4C40, EXT(0, 1, SIGNED) },
		{ 0x4C40, EXT(0, 1, WIDE) } };
	for (size_t f = 0; f < sizeof(forms) / sizeof(forms[0]); f++)
		for (size_t m = 0; m < sizeof(modes) / sizeof(modes[0]); m++)
		{
			const uint16_t words[] = { (uint16_t) (forms[f][0] | modes[m] << 3), forms[f][1] };
			const size_t n = f < 4 ? 1 : 2;
			for (int d = -4; d <= 5; d++)
				for (uint32_t end = lone; end <= lone + page; end += page)
				{
					const uint64_t ran = run_one(words, n, 100, 0, 0, end + d);
					check(M68K_EVENT_KIND(event) != M68K_EVENT_FAULT || ran == 1, "the fault is the interpreter's");
				}
			check(run_one(words, n, 0, 0, 0, DATA + 0x800) == 3, "a memory operand ran in compiled code");
		}
	extra = 0;
	munmap(at(lone), page);

	for (int lng = 0; lng < 2; lng++)
		for (int sign = 0; sign < 2; sign++)
			for (int by = 0; by < 2; by++)
				for (int mode = 3; mode <= 4; mode++)
				{
					const uint16_t words[] = { (uint16_t) (lng ? 0x4C40 | mode << 3 : 0x80C0 | sign << 8 | mode << 3),
						EXT(0, 1, (sign ? SIGNED : 0) | WIDE) };
					memcpy(at(base), pristine, GUEST_SIZE);
					PUT(CODE, 0x7401, words[0]);   // MOVEQ #1,D2
					if (lng)
						wr16(CODE + 4, words[1]);
					END(CODE + 4 + 2 * lng);
					start(CODE);
					wr32(R_D(0), 0x7FFFFFFF);
					wr32(R_D(1), 0x7FFFFFFF);
					wr32(R_A(0), DATA + 0x800);
					wr32(DATA + 0x800 - (mode == 4 ? 2 << lng : 0), by ? (lng ? 1 : 0x00010001) : 0);
					compare(0);
				}
	// (d16,PC) of a long form counts from behind the extension word
	const uint16_t pc_relative[] = { 0x4C3A, EXT(0, 1, WIDE), 0x0002 };
	check(run_one(pc_relative, 3, 0x12345678, 0, 0, 0) == 3, "a pc-relative operand");
}

// ADD.L D6,D5, which sets or clears X, before a MUL and around a division by zero: neither writes X, and the exception
// stacks it
static void directed_extend(void)
{
	static const uint16_t product[] = { 0xDA86, 0xC0C1 };               // ADD.L D6,D5; MULU.W D1,D0
	static const uint16_t by_zero[] = { 0xDA86, 0x80FC, 0, 0xDA86 };    // ADD.L; DIVU.W #0,D0; ADD.L
	for (int x = 0; x < 2; x++)
		for (int divide = 0; divide < 2; divide++)
		{
			const uint32_t n = divide ? 4 : 2;
			memcpy(at(base), pristine, GUEST_SIZE);
			put(CODE, divide ? by_zero : product, n);
			END(CODE + 2 * n);
			start(CODE);
			wr16(R_SR, 0x2000 | x << 4);
			// the ADD carries when X is clear, and only then
			wr32(R_D(5), x ? 1 : 0xFFFFFFFF);
			wr32(R_D(6), 1);
			const uint64_t count = compiled_instructions();
			compare(0);
			check(compiled_instructions() == count + (divide ? 1 : 2), "ADD and MUL ran in compiled code, DIVU #0 did not");
		}
}

static void muldiv_directed(void)
{
	directed_extend();
	directed_products();
	directed_quotients();
	directed_operands();
	// DIVS.L (An)+,D1: a 32-bit quotient always fits
	static const uint16_t largest[] = { 0x4C58, 0x1801 };
	large_blocks(largest, 2, 7);
}

const struct family muldiv_family = { "muldiv", KINDS, muldiv_sweep, muldiv_random, NULL, muldiv_directed };
