// Copyright (C) 2026 Darling contributors
//
// The 68k engine's JIT against its interpreter (libdarling-m68k.so, emu/m68k/emu_m68k_jit.h): two contexts over the same
// guest memory, one with DARLING_M68K_JIT=eager and one without. A case runs on one, the memory is put back, it runs on
// the other, and registers, memory, event, fault address and, through the budgets, the instruction count must agree.
//
//   m68k_jit_diff [-n COUNT] sweep|blocks|directed [SEED [CASE]]
//
// sweep: every opcode, COUNT passes. blocks: COUNT random programs; CASE replays one of them. directed: fixed cases.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"

// below 16 MiB, so that 24-bit addresses reach it: the block of low memory, then a window for everything else
#define GUEST_SIZE 0x20000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS (base + 0x10000u)
#define STUBS (base + 0x10100u)
#define CODE (base + 0x14000u)
#define DATA (base + 0x18000u)
#define STACK (base + 0x1F000u)
#define NSTUBS 16u
// a page of code with nothing mapped after it
#define EDGE (base + 0x40000u)
#define ILLEGAL 0x4AFC
#define NOP 0x4E71
#define JMPL 0x4EF9

static int failures;
static uint32_t page;
static uint64_t seed = 1;
static long current_case;
static m68k_ctx* interp;
static m68k_ctx* jit;
static uint8_t pristine[GUEST_SIZE], before[GUEST_SIZE], expected[GUEST_SIZE];
// a page of data outside the window that a case uses, at most 64 KiB, and what it held
static uint32_t extra;
static uint8_t extra_before[0x10000], extra_expected[0x10000];
// the code's page while it is write-protected, so that no store of a random program changes it; 0 when none is
static uint32_t locked;

static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL (seed %llu case %ld): %s\n", (unsigned long long) seed, current_case, what);
		if (++failures >= 10)
			exit(1);
	}
}

static uint64_t rng_state;
static uint32_t rnd(void)
{
	uint64_t z = (rng_state += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (uint32_t) (z ^ (z >> 31));
}
static void reseed(long c) { current_case = c; rng_state = (seed << 32) ^ (uint64_t) c; }

static uint8_t* at(uint32_t a) { return (uint8_t*) (uintptr_t) a; }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(at(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(at(a), &v, 4); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, at(a), 4); return __builtin_bswap32(v); }
static void put(uint32_t a, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(a + 2 * (uint32_t) i, words[i]);
}
#define PUT(a, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(a, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))
#define END(a) PUT(a, JMPL, HI(STUBS), LO(STUBS))

#define R_D(n) (REGS + 4 * (n))
#define R_A(n) (REGS + 32 + 4 * (n))
#define R_PC (REGS + 64)
#define R_SR (REGS + 68)

static m68k_ctx* create(const char* mode, uint32_t model)
{
	if (mode)
		setenv("DARLING_M68K_JIT", mode, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	m68k_ctx* ctx = m68k_create(model, LOWMEM, STUBS, NSTUBS);
	if (!ctx)
		exit(1);
	return ctx;
}

static void fresh(const char* mode, uint32_t bits)
{
	m68k_destroy(interp);
	m68k_destroy(jit);
	interp = create("0", M68K_MODEL_68030);
	jit = create(mode, M68K_MODEL_68030);
	m68k_set_address_bits(interp, bits);
	m68k_set_address_bits(jit, bits);
}

static uint64_t compiled_instructions(void)
{
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	return instructions;
}

// The clock's bytes of the block of low memory, which depend on the time of the run
static void mask_clock(uint8_t* mem)
{
	memset(mem + M68K_LM_TICKS, 0, 4);
	memset(mem + M68K_LM_TIME, 0, 4);
	memset(mem + M68K_LM_PRIVATE, 0, M68K_LOWMEM_SIZE - M68K_LM_PRIVATE);
}

static uint32_t event;

static void restore(const uint8_t* mem)
{
	const uint32_t skip = locked ? locked - base : GUEST_SIZE;
	memcpy(at(base), mem, skip);
	if (locked)
		memcpy(at(locked + page), mem + skip + page, GUEST_SIZE - skip - page);
}

static void lock_code(uint32_t a)
{
	if (locked && mprotect(at(locked), page, PROT_READ | PROT_WRITE))
		exit(1);
	locked = a;
	if (a && mprotect(at(a), page, PROT_READ))
		exit(1);
}

// Runs the state in guest memory on both contexts and compares; the memory is left as the JIT's run left it
static void compare(uint32_t budget)
{
	memcpy(before, at(base), GUEST_SIZE);
	if (extra)
		memcpy(extra_before, at(extra), page);
	const uint32_t want = m68k_run(interp, REGS, budget);
	const uint32_t want_fault = M68K_EVENT_KIND(want) == M68K_EVENT_FAULT ? m68k_fault_address(interp) : 0;
	memcpy(expected, at(base), GUEST_SIZE);
	restore(before);
	if (extra)
	{
		memcpy(extra_expected, at(extra), page);
		memcpy(at(extra), extra_before, page);
	}
	event = m68k_run(jit, REGS, budget);
	const uint32_t fault = M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? m68k_fault_address(jit) : 0;
	static uint8_t got[GUEST_SIZE];
	memcpy(got, at(base), GUEST_SIZE);
	mask_clock(got);
	mask_clock(expected);
	const int extra_differs = extra && memcmp(at(extra), extra_expected, page);
	if (event == want && fault == want_fault && !memcmp(got, expected, GUEST_SIZE) && !extra_differs)
		return;
	if (extra_differs)
		printf("  the page at 0x%08x differs\n", extra);
	printf("budget %u: event %08x/%08x fault %08x/%08x (interpreter/JIT)\n", budget, want, event, want_fault, fault);
	int shown = 0;
	for (uint32_t i = 0; i < GUEST_SIZE && shown < 12; i += 2)
		if (memcmp(got + i, expected + i, 2))
		{
			printf("  at base+0x%05x: %02x%02x/%02x%02x\n", i, expected[i], expected[i + 1], got[i], got[i + 1]);
			shown++;
		}
	printf("  code:");
	for (uint32_t i = 0; i < 24; i += 2)
		printf(" %02x%02x", before[CODE - base + i], before[CODE - base + i + 1]);
	printf("\n");
	check(0, "the JIT and the interpreter differ");
}

static uint32_t value(void)
{
	static const uint32_t edges[] = { 0, 1, 2, 3, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFF, 0x10000,
		0x10001 };
	const uint32_t r = rnd();
	return r & 1 ? edges[(r >> 1) % (sizeof(edges) / sizeof(edges[0]))] : rnd();
}

// Random registers: the address registers and the stacks point into the window. `trace` allows the T bits of SR.
static void random_regs(uint32_t pc, int trace)
{
	memset(at(REGS), 0, sizeof(struct m68k_regs));
	for (int i = 0; i < 8; i++)
	{
		wr32(R_D(i), value());
		wr32(R_A(i), i < 7 ? DATA + (rnd() & 0x3FFF) : STACK - (rnd() & 0x1FE));
	}
	wr32(REGS + 72, STACK - 0x400);
	wr32(REGS + 76, rd32(R_A(7)));
	const uint32_t r = rnd();
	uint16_t sr = 0x2000 | (r & 0x071F);
	if (!(r >> 16 & 15))
		sr = r & (trace ? 0xE71F : 0x271F);
	wr16(R_SR, sr);
	wr32(R_PC, pc);
}

// A random extension word that is no address of the clock
static uint16_t word(void)
{
	const uint16_t w = (uint16_t) rnd();
	return (uint16_t) (w - 0x160) < 0xC0 || w >= 0xFF00 ? 0x1000 : w;
}

// The compiled set, written here from the plan and the programmer's reference manual

struct operand
{
	int mode, reg;
};

// The bytes of the extension words of an effective address in the brief format, or -1 for no address
static int ea_bytes(struct operand o, int size)
{
	if (o.mode < 5)
		return 0;
	if (o.mode < 7)
		return 2;
	static const int sizes[] = { 2, 4, 2, 2 };
	return o.reg < 4 ? sizes[o.reg] : o.reg == 4 ? (size == 4 ? 4 : 2) : -1;
}

// MOVE, MOVEA, LEA, PEA, CLR and TST: the number of effective addresses, the source first, and their size; 0 for others
static int move_form(uint16_t w, struct operand o[2], int* size)
{
	const int line = w >> 12, mode = w >> 3 & 7, reg = w & 7, opmode = w >> 6 & 7, other = w >> 9 & 7;
	o[0].mode = mode;
	o[0].reg = reg;
	o[1].mode = opmode;
	o[1].reg = other;
	const int control = mode == 2 || mode == 5 || mode == 6 || (mode == 7 && reg < 4);
	if (line >= 1 && line <= 3)
	{
		*size = line == 1 ? 1 : line == 3 ? 2 : 4;
		if (ea_bytes(o[0], *size) < 0 || (*size == 1 && (mode == 1 || opmode == 1)) || (opmode == 7 && other > 1))
			return 0;
		return 2;
	}
	*size = 4;
	if (line != 4)
		return 0;
	if (opmode == 7 || (w & 0xFFC0) == 0x4840)          // LEA, PEA
		return control;
	if ((w >> 6 & 3) == 3)
		return 0;
	*size = 1 << (w >> 6 & 3);
	if ((w & 0xFF00) == 0x4200)                         // CLR
		return mode != 1 && (mode != 7 || reg < 2);
	if ((w & 0xFF00) == 0x4A00)                         // TST
		return ea_bytes(o[0], *size) >= 0 && !(mode == 1 && *size == 1);
	return 0;
}

// The length of an instruction of the compiled set that is not one of move_form's, or 0
static int other_length(uint16_t w)
{
	const int line = w >> 12, mode = w >> 3 & 7, opmode = w >> 6 & 7;
	if (line == 7)
		return w & 0x100 ? 0 : 2;                      // MOVEQ
	if ((line == 0x9 || line == 0xB || line == 0xD) && opmode == 2)
		return mode ? 0 : 2;                           // SUB.L, CMP.L, ADD.L Dn,Dn
	if (line == 5 && (w >> 6 & 3) == 2)
		return mode ? 0 : 2;                           // ADDQ.L, SUBQ.L #,Dn
	if (line == 5 && (w & 0xF8) == 0xC8)
		return 4;                                      // DBcc
	if (line == 6)                                     // Bcc and BRA, without BSR and the long form
		return (w >> 8 & 15) == 1 || (w & 0xFF) == 0xFF ? 0 : w & 0xFF ? 2 : 4;
	return 0;
}

// Extension words that keep an address in the window or low memory, away from the clock, for small index registers;
// returns their number. `index_a` allows an An index, whose low word moves the address down by up to 32 KiB.
static int ea_words(struct operand o, int size, int index_a, uint16_t* out)
{
	const uint32_t r = rnd();
	const uint16_t small = (uint16_t) ((int) (r % 0x200) - 0x100);
	const int m = o.mode < 7 ? o.mode : 7 + o.reg;
	switch (m)
	{
		case 5: case 9: out[0] = small; return 1;
		case 6: case 10:
			if (index_a && !(r >> 16 & 7))
				out[0] = (uint16_t) (0x8000 | (r >> 9 & 7) << 12 | (small & 0xFF));
			else
				out[0] = (uint16_t) ((r >> 9 & 7) << 12 | (r >> 12 & 1) << 11 | (r >> 13 & 3) << 9 | (small & 0xFF));
			return 1;
		case 7: out[0] = (uint16_t) (0x1000 + (r & 0x3FFF)); return 1;
		case 8: out[0] = HI(DATA); out[1] = (uint16_t) (LO(DATA) + (r & 0x1FFF)); return 2;
		case 11:
			out[0] = word();
			out[1] = word();
			return size == 4 ? 2 : 1;
		default: return 0;
	}
}

static void sweep(long passes)
{
	long ran = 0;
	for (long pass = 0; pass < passes; pass++)
		for (uint32_t op = 0; op < 0x10000; op++)
		{
			reseed(pass * 0x10000 + op);
			memcpy(at(base), pristine, GUEST_SIZE);
			random_regs(CODE, 0);
			struct operand o[2];
			int size;
			const int operands = move_form((uint16_t) op, o, &size);
			const int length = other_length((uint16_t) op);
			int in_set = operands || length;
			wr16(CODE, (uint16_t) op);
			if (operands)
			{
				uint32_t end = CODE + 2;
				for (int k = 0; k < operands; k++)
				{
					uint16_t ext[2];
					const int n = ea_words(o[k], size, 1, ext);
					if (o[k].mode == 6 || (o[k].mode == 7 && o[k].reg == 3))
					{
						for (int i = 0; i < 8; i++)
							wr32(R_D(i), rnd() % 64);
						// now and then the full format, which is left to the interpreter
						if (!(rnd() % 8))
						{
							ext[0] |= 0x100;
							in_set = 0;
						}
					}
					put(end, ext, n);
					end += 2 * n;
				}
				for (uint32_t i = 0; i < 12; i += 2)
					wr16(end + i, i ? word() : ILLEGAL);
			}
			else if (length == 4)
			{
				// a displacement within the window, odd now and then
				const uint16_t disp = (uint16_t) (((rnd() % 0x1000) - 0x800) & ~1u) | !(rnd() & 7);
				wr16(CODE + 2, disp);
				wr16(CODE + 4, ILLEGAL);
				in_set = !(disp & 1);
			}
			else if (length == 2)
			{
				wr16(CODE + 2, ILLEGAL);
				in_set = !((op & 0xF000) == 0x6000 && (op & 1));
			}
			else
				for (uint32_t i = 2; i < 24; i += 2)
					wr16(CODE + i, word());
			const uint64_t count = compiled_instructions();
			compare(1);
			if (in_set)
			{
				check(compiled_instructions() == count + 1, "an opcode of the compiled set did not run in compiled code");
				ran++;
			}
			// an F-line instruction may leave the MMU on, which no load of the registers ends
			if (op >> 12 == 0xF)
				fresh("eager", 32);
		}
	printf("sweep: %ld passes, %ld cases ran compiled\n", passes, ran);
}

enum { MOVEQ, ADD, SUB, CMP, ADDQ, SUBQ, BCC, DBCC, OTHER, MOVE, MOVEA, LEA, PEA, CLR, TST, KINDS };

// A register that a memory operand goes through: mostly one of three, so that source and destination alias
static int pointer_register(void)
{
	const uint32_t r = rnd();
	return r & 3 ? (int) (r >> 2) % 3 : (int) (r >> 2 & 7);
}

// An effective address for a random program. A store stays above the code, so it is not indexed by an address register;
// `modes` is a set of the 12 modes.
static struct operand random_operand(unsigned modes)
{
	int m;
	do
		m = rnd() % 12;
	while (!(modes >> m & 1));
	struct operand o = { m < 7 ? m : 7, m < 7 ? 0 : m - 7 };
	if (m == 0 || m == 1)
		o.reg = rnd() & 7;
	else if (m < 7)
		o.reg = pointer_register();
	return o;
}

// MOVE and its relatives with memory operands; returns the number of words
static int memory_instruction(int kind, uint16_t* out)
{
	// bits are modes: Dn, An, (An), (An)+, -(An), (d16,An), (d8,An,Xn), abs.W, abs.L, (d16,PC), (d8,PC,Xn), immediate
	const int sz = rnd() % 3, size = 1 << sz;
	const uint16_t move_line = (uint16_t) ((sz == 0 ? 1 : sz == 1 ? 3 : 2) << 12);
	struct operand src = { 0, 0 }, dst = { 0, 0 };
	int operands = 1, n = 1;
	uint16_t op = 0;
	switch (kind)
	{
		case MOVE:
			src = random_operand(size == 1 ? 0xFFD : 0xFFF);
			dst = random_operand(0x1FD);
			operands = 2;
			op = move_line;
			break;
		case MOVEA:
			// mostly from registers and immediates, or the pointers soon point nowhere
			src = random_operand(rnd() % 8 ? 0x802 : 0xFFF);
			dst.mode = 1;
			dst.reg = pointer_register();
			operands = 2;
			op = rnd() & 1 ? 0x2000 : 0x3000;
			break;
		case LEA:
			// not pc-relative: a store through a pointer into the code could hit the two words that follow it
			src = random_operand(0x1E4);
			op = (uint16_t) (0x41C0 | pointer_register() << 9);
			break;
		case PEA:
			src = random_operand(0x1E4);
			op = 0x4840;
			break;
		case CLR:
			src = random_operand(0x1FD);
			op = (uint16_t) (0x4200 | sz << 6);
			break;
		default:
			src = random_operand(size == 1 ? 0xFFD : 0xFFF);
			op = (uint16_t) (0x4A00 | sz << 6);
	}
	op |= (uint16_t) (src.mode << 3 | src.reg);
	const int ea_size = kind == MOVEA ? (op >> 12 == 3 ? 2 : 4) : size;
	const int loads = kind != CLR && kind != LEA && kind != PEA;
	n += ea_words(src, ea_size, kind != CLR && loads, out + n);
	if (operands == 2)
	{
		op |= (uint16_t) (dst.reg << 9 | dst.mode << 6);
		n += ea_words(dst, ea_size, 0, out + n);
	}
	// an immediate that becomes a pointer is one into the window
	if (kind == MOVEA && src.mode == 7 && src.reg == 4 && ea_size == 4)
	{
		out[1] = HI(DATA);
		out[2] = (uint16_t) (LO(DATA) + (rnd() & 0x3FFF));
	}
	out[0] = op;
	return n;
}

// A program of 1 to 32 instructions, most of them compiled ones, with branches between them and an end at stub 0
static void program(uint32_t pc)
{
	const int n = 1 + rnd() % 32;
	int kind[33], length[33];
	static uint16_t words[33][5];
	uint32_t off[34];
	off[0] = 0;
	for (int i = 0; i < n; i++)
	{
		kind[i] = rnd() % KINDS;
		if (kind[i] == OTHER && rnd() % 2)
			kind[i] = rnd() % BCC;
		if (kind[i] >= MOVE)
			length[i] = 2 * memory_instruction(kind[i], words[i]);
		else
			length[i] = kind[i] == DBCC || (kind[i] == BCC && !(rnd() % 4)) ? 4 : 2;
		off[i + 1] = off[i] + length[i];
	}
	for (int i = 0; i < n; i++)
	{
		const uint16_t reg = rnd() & 7, other = rnd() & 7, data = rnd() & 0xFF;
		uint16_t op = 0;
		switch (kind[i])
		{
			case MOVEQ: op = 0x7000 | reg << 9 | data; break;
			case ADD: op = 0xD080 | reg << 9 | other; break;
			case SUB: op = 0x9080 | reg << 9 | other; break;
			case CMP: op = 0xB080 | reg << 9 | other; break;
			case ADDQ: op = 0x5080 | other << 9 | reg; break;
			case SUBQ: op = 0x5180 | other << 9 | reg; break;
			case OTHER: op = rnd() & 1 ? NOP : 0x4840 | reg; break;   // NOP, SWAP
			case BCC:
			case DBCC:
			{
				// DBcc goes back more often than forward, Bcc forward
				const int back = rnd() % 4 < (kind[i] == DBCC ? 3u : 1u);
				int to = back ? (int) (rnd() % (i + 1)) : i + 1 + (int) (rnd() % (n - i));
				int32_t disp = (int32_t) off[to] - (int32_t) (off[i] + 2);
				if (kind[i] == DBCC)
					op = 0x50C8 | (rnd() & 15) << 8 | reg;
				else
				{
					const unsigned cc = rnd() % 15;
					op = 0x6000 | (cc ? cc + 1 : 0) << 8;
					if (length[i] == 2)
					{
						// 0 is the word form: a branch to itself instead
						if (!disp || disp < -126 || disp > 126)
							disp = -2;
						op |= disp & 0xFF;
					}
				}
				if (length[i] == 4)
					wr16(pc + off[i] + 2, (uint16_t) disp);
				break;
			}
			default:
				put(pc + off[i], words[i], length[i] / 2);
				continue;
		}
		wr16(pc + off[i], op);
	}
	END(pc + off[n]);
}

// Runs the code at `pc` on both with the budget until it ends otherwise than by POLL; the registers are set by the caller
static void run_all(uint32_t budget)
{
	for (int runs = 0; runs < 5000; runs++)
	{
		compare(budget);
		if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
			return;
	}
}

static void start(uint32_t pc)
{
	reseed(current_case + 1);
	random_regs(pc, 0);
	wr16(R_SR, 0x2000);
}

// ADDQ.L #1,D1; BEQ.B out; ADDQ.L #2,D2; DBF D0,back; out: end
static void loop_at(uint32_t pc)
{
	PUT(pc, 0x5281, 0x6706, 0x5482, 0x51C8, 0xFFF8);
	END(pc + 10);
}

static int map_at(uint32_t a, size_t n);

// The host's address of the 16 bytes of guest code at pc, or NULL when they are not the case's memory
static const uint8_t* code_at(uint32_t pc)
{
	if (pc < M68K_LOWMEM_SIZE - 16)
		return at(LOWMEM + pc);
	if (pc - base <= GUEST_SIZE - 16 || (extra && pc - extra <= page - 16))
		return at(pc);
	return NULL;
}

// The interpreter runs the words that it has fetched already, so a run that stores into the two words after an
// instruction says nothing about the JIT: whether this one does, one instruction at a time. All is put back.
static int runs_stale(m68k_ctx* scout, uint32_t budget)
{
	static uint8_t window[GUEST_SIZE];
	memcpy(window, at(base), GUEST_SIZE);
	if (extra)
		memcpy(extra_before, at(extra), page);
	int stale = 0;
	for (uint32_t k = 0; k < budget && !stale; k++)
	{
		const uint32_t pc = rd32(R_PC);
		const uint8_t* const code = code_at(pc);
		uint8_t old[16];
		if (code)
			memcpy(old, code, sizeof(old));
		const uint32_t e = m68k_run(scout, REGS, 1);
		const uint32_t length = rd32(R_PC) - pc;
		stale = code && length <= 12 && memcmp(code + length, old + length, 4);
		if (M68K_EVENT_KIND(e) != M68K_EVENT_POLL)
			break;
	}
	memcpy(at(base), window, GUEST_SIZE);
	if (extra)
		memcpy(at(extra), extra_before, page);
	return stale;
}

// A random program that stores into its own code, in the window, in low memory or at 0x10000; returns the runs compared
static long self_modifying_case(void)
{
	const uint32_t places[] = { CODE, LOWMEM + 0x3000, 0x10000 };
	const int place = rnd() % 3;
	const uint32_t pc = places[place];
	long ran = 0;
	// Contexts of its own: what the register block does not carry, such as the master stack pointer and the MMU, stays
	// the same in the two that are compared, and a case replays alone. The scout's runs are no one else's.
	m68k_ctx* const others[] = { interp, jit };
	interp = create("0", M68K_MODEL_68030);
	jit = create("eager", M68K_MODEL_68030);
	m68k_ctx* const scout = create("0", M68K_MODEL_68030);
	memcpy(at(base), pristine, GUEST_SIZE);
	// mapped for this case only: the others expect a fault there
	if (!map_at(0x10000, page))
		return 0;
	for (uint32_t i = 0; i < page; i += 2)
		wr16(0x10000 + i, NOP);
	extra = 0x10000;
	program(pc);
	for (int state = 0; state < 3; state++)
	{
		random_regs(pc, 0);
		for (int i = 0; i < 8; i++)
			if (rnd() & 1)
				wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
		for (int i = 4; i < 8; i++)
			if (rnd() % 4)
				wr32(R_D(i), rnd() % 64);
		// pointers into the program: low memory's through its own addresses, and 0x10000's also from below it
		const uint32_t target = place == 1 ? 0x3000 : place == 2 && rnd() & 1 ? 0xFFF8 : pc;
		for (int i = 0; i < 3; i++)
			if (rnd() % 3)
				wr32(R_A(i), target + rnd() % (target == 0xFFF8 ? 16 : 200));
		for (int step = 0; step < 3; step++)
		{
			const uint32_t budget = rnd() & 1 ? 1 + rnd() % 8 : 1 + rnd() % 300;
			if (runs_stale(scout, budget))
				break;
			compare(budget);
			ran++;
			if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
				break;
		}
	}
	extra = 0;
	munmap(at(0x10000), page);
	m68k_destroy(scout);
	m68k_destroy(interp);
	m68k_destroy(jit);
	interp = others[0];
	jit = others[1];
	return ran;
}

static void blocks(long first, long count)
{
	long modifying = 0;
	for (long c = first; c < first + count; c++)
	{
		reseed(c);
		lock_code(0);
		// every fourth program stores into its own code; the others cannot, so that each of their runs is compared
		if (c % 4 == 3)
		{
			modifying += self_modifying_case();
			continue;
		}
		memcpy(at(base), pristine, GUEST_SIZE);
		program(CODE);
		lock_code(CODE);
		for (int state = 0; state < 3; state++)
		{
			random_regs(CODE, !(rnd() % 8));
			for (int i = 0; i < 8; i++)
				if (rnd() & 1)
					wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
			// the upper data registers are mostly small, to index with
			for (int i = 4; i < 8; i++)
				if (rnd() % 4)
					wr32(R_D(i), rnd() % 64);
			// now and then a pointer into low memory or at its end
			if (!(rnd() % 4))
				wr32(R_A(rnd() % 3), rnd() & 1 ? 0x1000 + (rnd() & 0x3FFF) : 0x10000 - rnd() % 8);
			// the run goes on where the budget ended it, which enters blocks in their middle
			for (int step = 0; step < 4; step++)
			{
				compare(rnd() & 1 ? 1 + rnd() % 8 : 1 + rnd() % 300);
				if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
					break;
			}
		}
	}
	lock_code(0);
	printf("blocks: %ld runs of programs that may store into their own code\n", modifying);
	// after all these blocks, the JIT's memory has been used up many times over and still takes new ones
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(CODE);
	start(CODE);
	wr32(R_D(0), 3);
	const uint64_t count_before = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count_before, "new blocks are still compiled");
	uint64_t compiled = 0, instructions = 0;
	m68k_jit_stats(jit, &compiled, &instructions);
	printf("blocks: cases %ld to %ld, %llu blocks, %llu instructions compiled\n", first, first + count - 1,
		(unsigned long long) compiled, (unsigned long long) instructions);
}

static void directed_budget(void)
{
	static const uint32_t budgets[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 100, 401 };
	for (size_t i = 0; i < sizeof(budgets) / sizeof(budgets[0]); i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		loop_at(CODE);
		start(CODE);
		wr32(R_D(0), 100);
		const uint64_t count = compiled_instructions();
		run_all(budgets[i]);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the loop ended");
		check(budgets[i] == 1 || budgets[i] == 2 || budgets[i] == 3 || compiled_instructions() > count,
			"the DBcc loop ran in compiled code");
	}
}

// The program or the host changes code that was compiled
static void directed_changed_code(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	// MOVEQ #1,D2; BRA.W; (skipped) ILLEGAL; MOVEQ #3,D3
	PUT(CODE, 0x7401, 0x6000, 0x0004, ILLEGAL, 0x7603);
	END(CODE + 10);
	static const struct { uint32_t off; uint16_t word; } changes[] = {
		{ 0, 0x7402 }, { 8, 0x7604 }, { 4, 0x0006 }, { 0, NOP }, { 0, 0x7405 },
	};
	for (size_t i = 0; i <= sizeof(changes) / sizeof(changes[0]); i++)
	{
		start(CODE);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() > count, "changed code is compiled again");
		if (i < sizeof(changes) / sizeof(changes[0]))
			wr16(CODE + changes[i].off, changes[i].word);
	}
}

// Fetch faults: jumps into and code up to the edge of an unmapped page
static void directed_edges(void)
{
	const uint32_t end = EDGE + page;
	const uint32_t code = end - 0x80;
	static const int32_t targets[] = { 0, 0x40, -2 };
	static const uint16_t jumps[] = { 0x6000 /* BRA.W */, 0x6600 /* BNE.W */, 0x51C8 /* DBF D0 */ };
	for (size_t j = 0; j < 3; j++)
		for (size_t t = 0; t < 3; t++)
			for (uint32_t budget = 0; budget < 4; budget++)
				for (uint32_t counter = 0; counter < 2; counter++)
				{
					memcpy(at(base), pristine, GUEST_SIZE);
					// MOVEQ #1,D1; jump; MOVEQ #2,D2
					PUT(code, 0x7201, jumps[j], (uint16_t) (end + targets[t] - (code + 4)), 0x7402);
					END(code + 8);
					wr16(end - 2, NOP);
					start(code);
					wr32(R_D(0), 0x12340000 | counter);
					const uint64_t count = compiled_instructions();
					compare(budget);
					if (!budget)
						check(compiled_instructions() == count + (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : 3),
							"the instructions before the faulting jump");
					if (budget != 1)
						check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT || (j == 2 && !counter), "the jump faulted");
				}
	// code that runs into the unmapped page, from every distance
	for (uint32_t back = 2; back <= 16; back += 2)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 16; i >= 2; i -= 2)
			wr16(end - i, 0x5281);   // ADDQ.L #1,D1
		start(end - back);
		compare(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the code ran into the unmapped page");
	}
	// a block whose page goes away after it was compiled, in a context that knows nothing of these addresses
	fresh("eager", 32);
	uint8_t* const second = at(end);
	for (int mapped = 1; mapped >= 0; mapped--)
	{
		if (mapped && mmap(second, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			!= second)
		{
			check(0, "cannot map the page after the edge");
			return;
		}
		if (!mapped)
			munmap(second, page);
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 8; i >= 2; i -= 2)
			wr16(end - i, 0x5281);
		if (mapped)
			END(end);
		start(end - 8);
		compare(0);
		check(M68K_EVENT_KIND(event) == (mapped ? M68K_EVENT_RETURN : M68K_EVENT_FAULT), "the block's page");
	}
}

static void directed_odd(void)
{
	static const uint16_t programs[][2] = { { 0x6003, NOP }, { 0x6000, 0x0005 }, { 0x6605, NOP }, { 0x51C8, 0x0005 } };
	for (size_t i = 0; i < 4; i++)
		for (uint32_t budget = 1; budget < 4; budget++)
		{
			memcpy(at(base), pristine, GUEST_SIZE);
			put(CODE, programs[i], 2);
			for (uint32_t off = 4; off < 32; off += 2)
				wr16(CODE + off, NOP);
			start(CODE);
			wr32(R_D(0), 1);
			const uint64_t count = compiled_instructions();
			compare(budget);
			check(compiled_instructions() == count || budget > 1, "a branch to an odd address is not compiled");
		}
	// the interpreter goes on at an odd address, where the bytes make MOVEQ #1,D0: nothing is compiled there
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x6003, NOP, 0x0070, 0x014A, 0xFC00);   // BRA.B CODE+5
	start(CODE);
	compare(3);
}

// Code in the block of low memory is never compiled, and a branch may go there
static void directed_lowmem(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(LOWMEM + 0x2000);
	start(0x2000);
	wr32(R_D(0), 20);
	const uint64_t count = compiled_instructions();
	run_all(0);
	check(compiled_instructions() == count, "code in low memory is not compiled");

	uint8_t* const first = at(0x10000);
	if (mmap(first, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != first)
	{
		check(0, "cannot map the page at 0x10000");
		return;
	}
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(0x10000, 0x7201, 0x6000, 0xEFFC);   // MOVEQ #1,D1; BRA.W 0xF000
	END(LOWMEM + 0xF000);
	start(0x10000);
	compare(0);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && compiled_instructions() == count + 2,
		"a compiled branch into low memory");
	munmap(first, page);
}

static void directed_trace(void)
{
	for (int bit = 14; bit <= 15; bit++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		loop_at(CODE);
		start(CODE);
		wr16(R_SR, 0x2000 | 1u << bit);
		wr32(R_D(0), 3);
		const uint64_t count = compiled_instructions();
		compare(20);
		check(compiled_instructions() == count, "nothing is compiled while tracing");
	}
}

// MOVE of 1, 2 or 4 bytes from effective address (sm, sr) to (dm, dr)
static uint16_t move_op(int size, int dm, int dr, int sm, int sr)
{
	return (uint16_t) ((size == 1 ? 1 : size == 2 ? 3 : 2) << 12 | dr << 9 | dm << 6 | sm << 3 | sr);
}

static int map_at(uint32_t a, size_t n)
{
	const int ok = mmap(at(a), n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == at(a);
	if (!ok)
		check(0, "cannot map a page for a directed case");
	return ok;
}

// One instruction between two others, with A0 and A1 as given. It must run in compiled code unless it faults, and then
// the instruction before it must have.
static void one_access(const uint16_t* words, size_t n, uint32_t a0, uint32_t a1)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	if (extra)
		memset(at(extra), 0x5A, page);
	PUT(CODE, 0x5282);                 // ADDQ.L #1,D2
	put(CODE + 2, words, n);
	PUT(CODE + 2 + 2 * (uint32_t) n, 0x5283);   // ADDQ.L #1,D3
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	wr32(R_A(0), a0);
	wr32(R_A(1), a1);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : 3),
		"an access ran in compiled code");
}

// Accesses that wrap around the address space, with its last page mapped and without it
static void directed_wrap(uint32_t bits)
{
	const uint32_t last = (bits == 24 ? 0x1000000u : 0u) - page;
	for (int mapped = 0; mapped < 2; mapped++)
	{
		if (mapped && !map_at(last, page))
			return;
		extra = mapped ? last : 0;
		for (int size = 1; size <= 4; size *= 2)
		{
			const uint16_t ops[] = { move_op(size, 0, 0, 2, 0), move_op(size, 2, 0, 0, 1), move_op(size, 3, 1, 3, 0) };
			for (size_t k = 0; k < 3; k++)
				for (int d = -4; d <= 3; d++)
				{
					const uint32_t a = last + page + d;
					one_access(&ops[k], 1, k == 2 && d & 1 ? DATA : a, a);
				}
		}
		extra = 0;
		if (mapped)
			munmap(at(last), page);
	}
}

static void directed_24bit(void)
{
	fresh("eager", 24);
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(CODE);
	start(0xAB000000u | CODE);
	wr32(R_D(0), 20);
	uint64_t count = compiled_instructions();
	compare(0);
	// 21 passes of 4 instructions
	check(compiled_instructions() == count + 84, "24-bit code is compiled, its branches too");

	// the data's addresses lose their top byte too
	memcpy(at(base), pristine, GUEST_SIZE);
	const uint16_t copy = move_op(4, 3, 1, 3, 0);
	one_access(&copy, 1, 0xAB000000u | DATA, 0xCD000000u | (DATA + 0x100));
	directed_wrap(24);

	// code at the top of the 24-bit address space goes on at address 0, not at what the host has above it
	const uint32_t top = 0x1000000u - page;
	if (mmap(at(top), 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != at(top))
	{
		check(0, "cannot map the pages around 16 MiB");
		return;
	}
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(0xFFFFF8, 0x5281, 0x5281, 0x5281, 0x5281);   // ADDQ.L #1,D1
	wr16(0x1000000, 0x5282);         // ADDQ.L #1,D2
	END(0x1000002);
	wr16(LOWMEM, 0x5283);            // ADDQ.L #1,D3
	END(LOWMEM + 2);
	// with 32 bits and then 24 on the same contexts: the blocks of one width are not those of the other
	for (uint32_t bits = 32; bits >= 24; bits -= 8)
	{
		m68k_set_address_bits(interp, bits);
		m68k_set_address_bits(jit, bits);
		start(0xFFFFF8);
		count = compiled_instructions();
		compare(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && compiled_instructions() > count, "code up to the top");
	}
	munmap(at(top), 2 * page);
	fresh("eager", 32);
}

static void directed_switch(void)
{
	static const char* const off[] = { NULL, "0", "2", "" };
	uint64_t b, i;
	for (size_t m = 0; m < 4; m++)
	{
		m68k_ctx* ctx = create(off[m], M68K_MODEL_68030);
		check(!m68k_jit_stats(ctx, &b, &i), "the JIT is off");
		m68k_destroy(ctx);
	}
	for (uint32_t model = M68K_MODEL_68000; model <= M68K_MODEL_68040; model++)
	{
		m68k_ctx* ctx = create("eager", model);
		check(m68k_jit_stats(ctx, &b, &i) == (model >= M68K_MODEL_68020), "the models with a JIT");
		m68k_destroy(ctx);
	}
	setenv("DARLING_M68K_TRACE", "traps", 1);
	m68k_ctx* traced = create("eager", M68K_MODEL_68030);
	check(!m68k_jit_stats(traced, &b, &i), "no JIT for a traced program");
	m68k_destroy(traced);
	unsetenv("DARLING_M68K_TRACE");
	// with 1, a block is compiled once it has been reached often enough
	fresh("1", 32);
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x7401);   // MOVEQ #1,D2
	END(CODE + 2);
	for (int run = 0; run < 20; run++)
	{
		start(CODE);
		compare(0);
		check((compiled_instructions() != 0) == (run >= 15), "compiled at the sixteenth visit");
	}
	fresh("eager", 32);
}

// The arena starts over, and the blocks whose code it held go with it
static void directed_restart(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	// not DATA+0x100, which shares its place in the table with stub 0
	loop_at(DATA + 0x300);
	for (uint32_t i = 0; i < 3000; i++)
	{
		if (!(i % 10))
		{
			start(DATA + 0x300);
			wr32(R_D(0), 5);
			compare(0);
		}
		// a new block of 64 ADDQ.L each time
		for (uint32_t k = 0; k < 64; k++)
			wr16(CODE + 2 * k, (uint16_t) (0x5280 | (k & 7) << 9 | (i >> (k % 8) & 7)));
		END(CODE + 128);
		start(CODE);
		compare(0);
	}
}

// The interpreter runs the words that it has fetched already, even when a store has changed them since
static void directed_stale(void)
{
	for (uint32_t off = 2; off <= 4; off += 2)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0xD150, 0x7401, 0x7601);   // ADD.W D0,(A0) over either of MOVEQ #1,D2; MOVEQ #1,D3
		END(CODE + 6);
		start(CODE);
		wr32(R_D(0), 1);
		wr32(R_A(0), CODE + off);
		compare(0);
	}
}

// A store across the end of low memory, or of the address space, into the block that runs: it goes on as changed
static void directed_store_across(uint32_t bits)
{
	const uint32_t last = (bits == 24 ? 0x1000000u : 0u) - page;
	const struct { uint32_t pc, a0, extra; } cases[] = {
		// into the block at 0x10000 from below, and into the one at the start of low memory's host address
		{ 0x10000, 0xFFFE, 0x10000 }, { LOWMEM, last + page - 2, last },
	};
	fresh("eager", bits);
	for (size_t i = 0; i < 2; i++)
	{
		if (!map_at(cases[i].extra, page))
			return;
		extra = cases[i].extra;
		memcpy(at(base), pristine, GUEST_SIZE);
		memset(at(extra), 0, page);
		// MOVEQ #1,D1; ADD.L D1,D3; MOVE.L D0,(A0); ADDQ.L #1,D4; ADDQ.L #1,D5; DBF D2 back: D0 makes the first MOVEQ #5,D1
		PUT(cases[i].pc, 0x7201, 0xD681, 0x2080, 0x5284, 0x5285, 0x51CA, 0xFFF4);
		END(cases[i].pc + 14);
		start(cases[i].pc);
		wr32(R_D(0), 0x00007205);
		wr32(R_D(2), 3);
		wr32(R_D(3), 0);
		wr32(R_A(0), cases[i].a0);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(rd32(R_D(3)) == 16 && compiled_instructions() > count, "the changed instruction ran");
		extra = 0;
		munmap(at(cases[i].extra), page);
	}
	fresh("eager", 32);
}

// Stores that change only the first byte of the block, from below it; the loop comes back to that byte
static void directed_store_low_end(void)
{
	const uint32_t pc = CODE + 0x100;
	// MOVE.W D0,(A0) from one byte below, MOVE.L D0,(A0) from three
	const struct { uint16_t store; uint32_t below; } cases[] = { { 0x3080, 1 }, { 0x2080, 3 } };
	for (size_t i = 0; i < 2; i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		// MOVEQ #1,D1, which the store makes MOVEQ #1,D4; MOVE D0,(A0); ADDQ.L #1,D3; DBF D2 back
		PUT(pc, 0x7201, cases[i].store, 0x5283, 0x51CA, 0xFFF8);
		END(pc + 10);
		start(pc);
		wr32(R_D(0), 0x4E714E78);
		wr32(R_D(2), 3);
		wr32(R_D(4), 0);
		wr32(R_A(0), pc - cases[i].below);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(rd32(R_D(4)) == 1 && compiled_instructions() > count, "the changed instruction ran");
	}
}

// With 24 address bits, a pc and pointers with a top byte keep it in what an instruction computes from them
static void directed_top_byte(void)
{
	fresh("eager", 24);
	const uint32_t pc = 0xAB000000u | CODE;
	memcpy(at(base), pristine, GUEST_SIZE);
	// LEA (8,PC),A0; PEA (8,PC); LEA (A1),A2; PEA (A1); LEA (4,PC,D0.W),A3
	PUT(CODE, 0x41FA, 0x0008, 0x487A, 0x0008, 0x45D1, 0x4851, 0x47FB, 0x0004);
	END(CODE + 16);
	start(pc);
	wr32(R_D(0), 0);
	wr32(R_A(1), 0xCD000000u | DATA);
	uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count + 5 && rd32(R_A(0)) == pc + 10 && rd32(R_A(2)) == (0xCD000000u | DATA),
		"addresses keep their top byte");

	// a store into the block that runs at such a pc: MOVE.W D0,(A0) makes MOVEQ #1,D2 a MOVEQ #5,D2
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x3080, 0x5283, 0x5284, 0x7401, 0x5285);
	END(CODE + 10);
	start(pc);
	wr32(R_D(0), 0x7405);
	wr32(R_A(0), CODE + 6);
	count = compiled_instructions();
	compare(0);
	check(rd32(R_D(2)) == 5 && compiled_instructions() > count, "the changed instruction ran");
	fresh("eager", 32);
}

// Every access of instructions with one and two of them, at every alignment around both ends of a page with nothing
// mapped on either side, and across a page boundary inside the window
static void directed_access_faults(void)
{
	const uint32_t lone = base + 0x80000u;
	if (!map_at(lone, page))
		return;
	extra = lone;
	uint32_t places[32];
	size_t nplaces = 0;
	for (int d = -4; d <= 4; d++)
	{
		places[nplaces++] = lone + d;
		places[nplaces++] = lone + page + d;
	}
	places[nplaces++] = DATA + 0x100;
	places[nplaces++] = DATA + 0x4000 - 3;
	places[nplaces++] = DATA + 0x4000 - 1;

	// MOVE between two places
	static const int modes[][2] = { { 2, 2 }, { 3, 3 }, { 4, 4 }, { 3, 4 }, { 4, 3 } };
	for (size_t m = 0; m < sizeof(modes) / sizeof(modes[0]); m++)
		for (int size = 1; size <= 4; size *= 2)
			for (size_t i = 0; i < nplaces; i++)
				for (size_t j = 0; j < nplaces; j++)
				{
					const uint16_t op = move_op(size, modes[m][1], 1, modes[m][0], 0);
					one_access(&op, 1, places[i], places[j]);
				}
	// the same register on both sides, and one access
	for (int size = 1; size <= 4; size *= 2)
	{
		const uint16_t sz = (uint16_t) ((size == 1 ? 0 : size == 2 ? 1 : 2) << 6);
		const uint16_t ops[] = {
			move_op(size, 3, 0, 3, 0), move_op(size, 4, 0, 4, 0), move_op(size, 3, 0, 4, 0), move_op(size, 4, 0, 3, 0),
			move_op(size, 2, 0, 3, 0), move_op(size, 3, 0, 2, 0),
			move_op(size, 0, 1, 3, 0), move_op(size, 0, 1, 4, 0), move_op(size, 3, 0, 0, 1), move_op(size, 4, 0, 0, 1),
			(uint16_t) (0x4200 | sz | 0x18), (uint16_t) (0x4200 | sz | 0x20),   // CLR (A0)+, -(A0)
			(uint16_t) (0x4A00 | sz | 0x18), (uint16_t) (0x4A00 | sz | 0x20),   // TST (A0)+, -(A0)
		};
		for (size_t k = 0; k < sizeof(ops) / sizeof(ops[0]); k++)
			for (size_t i = 0; i < nplaces; i++)
				one_access(&ops[k], 1, places[i], DATA);
		if (size == 1)
			continue;
		const uint16_t movea[] = { move_op(size, 1, 0, 3, 0), move_op(size, 1, 0, 4, 0), move_op(size, 3, 0, 1, 0),
			move_op(size, 4, 0, 1, 0) };
		for (size_t k = 0; k < sizeof(movea) / sizeof(movea[0]); k++)
			for (size_t i = 0; i < nplaces; i++)
				one_access(&movea[k], 1, places[i], DATA);
	}
	// the destination's index is the register that the source advances: (A0)+ or -(A0) to (d8,A1,A0.L) and (d8,A1,A0.W)
	for (size_t i = 0; i < nplaces; i++)
		for (int k = 0; k < 4; k++)
		{
			const uint16_t words[] = { move_op(4, 6, 1, k & 1 ? 4 : 3, 0), (uint16_t) (k & 2 ? 0x8804 : 0x8004) };
			const uint32_t a0 = places[i];
			one_access(words, 2, a0, DATA + 0x2000 - (k & 2 ? a0 : (uint32_t) (int16_t) a0));
		}
	// PEA, the store of which goes through A7
	for (size_t i = 0; i < nplaces; i++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x5282, 0x486F, 0x0010, 0x5283);   // ADDQ.L #1,D2; PEA (16,A7); ADDQ.L #1,D3
		END(CODE + 8);
		start(CODE);
		wr32(R_A(7), places[i]);
		compare(0);
	}
	// A7 moves by 2 for a byte
	const uint16_t bytes[] = { 0x1F00 /* MOVE.B D0,-(A7) */, 0x101F /* MOVE.B (A7)+,D0 */, 0x4227 /* CLR.B -(A7) */,
		0x4A1F /* TST.B (A7)+ */, 0x1F1F /* MOVE.B (A7)+,-(A7) */, 0x1EDF /* MOVE.B (A7)+,(A7)+ */ };
	for (size_t k = 0; k < sizeof(bytes) / sizeof(bytes[0]); k++)
		one_access(&bytes[k], 1, DATA, DATA);
	extra = 0;
	munmap(at(lone), page);
}

// Low memory, the address masks, and the forms that the compiled set ends at
static void directed_addresses(void)
{
	// (xxx).W and pointers into low memory, and across its end
	if (!map_at(0x10000, page))
		return;
	extra = 0x10000;
	for (uint32_t a = 0xFFFA; a <= 0x10001; a++)
	{
		const uint16_t ops[] = { move_op(4, 2, 1, 2, 0), move_op(2, 2, 1, 2, 0) };
		one_access(&ops[0], 1, a, 0x2000);
		one_access(&ops[0], 1, 0x2000, a);
		one_access(&ops[1], 1, a, a - 0x1000);
	}
	const uint16_t absw[] = { 0x21F8, 0x1000, 0x2001 };   // MOVE.L ($1000).W,($2001).W
	one_access(absw, 3, DATA, DATA);
	extra = 0;
	munmap(at(0x10000), page);

	// the clock: what is written to Ticks is read back, but for the ticks that pass
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x21C1, 0x016A, 0x2038, 0x016A);   // MOVE.L D1,($16A).W; MOVE.L ($16A).W,D0
	END(CODE + 8);
	start(CODE);
	wr32(R_D(1), 0x01020000);
	uint64_t count = compiled_instructions();
	m68k_run(jit, REGS, 0);
	check(compiled_instructions() == count + 2 && rd32(R_D(0)) - 0x01020000 < 60, "Ticks through compiled code");

	// a full-format extension word ends the block
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, 0x2030, 0x0110);   // MOVE.L (A0,D0.W),D0 in the full format
	END(CODE + 4);
	start(CODE);
	wr32(R_D(0), 0);
	count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count, "the full format is not compiled");

	// blocks of the longest and of the most code
	for (int form = 0; form < 2; form++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 0; i < 64; i++)
			if (form)
				PUT(CODE + 6 * i, 0x13B0, 0x0800, 0x1810);   // MOVE.B (0,A0,D0.L),(16,A1,D1.L)
			else
				wr16(CODE + 2 * i, 0x22D8);                  // MOVE.L (A0)+,(A1)+
		const uint32_t length = form ? 6 * 40 : 2 * 64;
		END(CODE + length);
		start(CODE);
		wr32(R_D(0), 3);
		wr32(R_D(1), 5);
		wr32(R_A(0), DATA);
		wr32(R_A(1), DATA + 0x1000);
		count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + (form ? 40 : 64), "a large block is compiled whole");
	}
}

// Runs a case of a program that stores into its own code at `pc`, with A0 as given
static void store_into_code(uint32_t pc, const uint16_t* words, size_t n, uint32_t a0, uint32_t d0)
{
	for (uint32_t budget = 0; budget < 7; budget++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		put(pc, words, n);
		END(pc + 2 * (uint32_t) n);
		start(pc);
		wr16(R_SR, 0x201F);
		wr32(R_D(0), d0);
		wr32(R_D(1), 0);
		wr32(R_A(0), a0);
		wr32(R_A(1), 0x4E714E71u);        // what PEA (A1) pushes: two NOPs
		wr32(R_A(7), pc + 12);
		wr32(REGS + 76, pc + 12);
		const uint64_t count = compiled_instructions();
		run_all(budget);
		// a smaller budget than the block's length leaves it to the interpreter
		check(budget || compiled_instructions() > count, "the storing block ran compiled");
	}
}

// Self-modifying code: the running block, the slow path to it, and another block
static void directed_self_modifying(void)
{
	// the store, two instructions that it must leave alone, and MOVEQ #1,D2 that becomes a NOP or MOVEQ #5,D2: after the
	// NOP the flags are the store's, which the MOVEQ would have overwritten
	static const uint16_t stores[] = {
		0x30C0 /* MOVE.W D0,(A0)+ */, 0x3080 /* MOVE.W D0,(A0) */, 0x3100 /* MOVE.W D0,-(A0) */,
		0x2080 /* MOVE.L D0,(A0) */,
	};
	for (size_t i = 0; i < sizeof(stores) / sizeof(stores[0]); i++)
		for (uint32_t in_lowmem = 0; in_lowmem < 2; in_lowmem++)
		{
			// MOVEA.L A0,An around it: no flags
			const uint16_t words[] = { stores[i], 0x2448, 0x2648, 0x7401, 0x2848 };
			// the block in the window is also where low memory is, so a low address reaches it through the slow path
			const uint32_t pc = in_lowmem ? LOWMEM + 0x3000 : CODE;
			const uint32_t target = (in_lowmem ? 0x3000 : CODE) + 6;
			const int lng = stores[i] == 0x2080;
			store_into_code(pc, words, 5, target + (stores[i] == 0x3100 ? 2 : 0), lng ? 0x4E712848u : 0x4E71);
			store_into_code(pc, words, 5, target + (stores[i] == 0x3100 ? 2 : 0), lng ? 0x74052848u : 0x7405);
		}
	// a store whose 24-bit address has a top byte
	const uint16_t top[] = { 0x3080 /* MOVE.W D0,(A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	fresh("eager", 24);
	store_into_code(CODE, top, 5, 0xAB000000u | (CODE + 6), 0x7405);
	fresh("eager", 32);

	// a byte that changes the immediate, CLR, and pushes: PEA and MOVE.L to -(A7), with A7 in the code
	const uint16_t byte[] = { 0x1080 /* MOVE.B D0,(A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, byte, 5, CODE + 7, 9);
	const uint16_t clr[] = { 0x4250 /* CLR.W (A0) */, 0x5283, 0x5284, 0x7401, 0x5285 };
	store_into_code(CODE, clr, 5, CODE + 6, 0);
	const uint16_t pea[] = { 0x4851 /* PEA (A1) */, 0x5283, 0x5284, 0x7401, 0x7601, 0x7801, 0x5285 };
	store_into_code(CODE, pea, 7, 0, 0);
	const uint16_t push[] = { 0x2F00 /* MOVE.L D0,-(A7) */, 0x5283, 0x5284, 0x7401, 0x7601, 0x7801, 0x5285 };
	store_into_code(CODE, push, 7, 0, 0x74054E71u);
	// a loop that stores into its own body: ADDQ.L #1,D2; MOVE.W D0,(A0); ADDQ.L #1,D3; ADDQ.L #1,D4; DBF D1
	const uint16_t loop[] = { 0x323C, 0x0005, 0x5282, 0x3080, 0x5283, 0x5284, 0x5285, 0x51C9, 0xFFF4 };
	store_into_code(CODE, loop, 9, CODE + 10, 0x7A07);
	// a store to the block's first instruction, which the loop comes back to
	store_into_code(CODE, loop, 9, CODE + 4, 0x7407);

	// a block that was compiled, changed by the block that then jumps to it
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE + 0x100, 0x7401, 0x6000, 0x000A);   // MOVEQ #1,D2; BRA.W end
	END(CODE + 0x10E);
	PUT(CODE, 0x3080, 0x6000, 0x00FC);           // MOVE.W D0,(A0); BRA.W CODE+0x100
	for (uint32_t i = 1; i <= 3; i++)
	{
		start(CODE);
		wr32(R_D(0), 0x7400 + i);
		wr32(R_A(0), CODE + 0x100);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + 4, "the changed block was compiled again");
	}
}

static void directed(void)
{
	if (mmap(at(EDGE), page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != at(EDGE))
	{
		check(0, "cannot map the edge page");
		return;
	}
	current_case = 0;
	directed_budget();
	directed_changed_code();
	directed_edges();
	directed_odd();
	directed_lowmem();
	directed_trace();
	directed_24bit();
	directed_switch();
	directed_restart();
	directed_stale();
	directed_access_faults();
	directed_wrap(32);
	directed_addresses();
	directed_self_modifying();
	directed_store_across(32);
	directed_store_across(24);
	directed_store_low_end();
	directed_top_byte();
}

int main(int argc, char** argv)
{
	long count = 0;
	if (argc > 2 && !strcmp(argv[1], "-n"))
	{
		count = atol(argv[2]);
		argc -= 2;
		argv += 2;
	}
	const char* mode = argc > 1 ? argv[1] : "";
	if (strcmp(mode, "sweep") && strcmp(mode, "blocks") && strcmp(mode, "directed"))
	{
		fprintf(stderr, "usage: m68k_jit_diff [-n COUNT] sweep|blocks|directed [SEED [CASE]]\n");
		return 2;
	}
	if (argc > 2)
		seed = strtoull(argv[2], NULL, 0);
	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("%s, seed %llu\n", mode, (unsigned long long) seed);
	page = (uint32_t) sysconf(_SC_PAGESIZE);
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && !base; i++)
		if (mmap(at(bases[i]), GUEST_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			== at(bases[i]))
			base = bases[i];
	if (!base)
	{
		perror("mmap");
		return 1;
	}

	// random memory, every vector to stub 0, and the stubs
	reseed(-1);
	for (uint32_t i = 0; i < GUEST_SIZE; i += 4)
		wr32(base + i, rnd());
	for (uint32_t i = 0; i < 0x400; i += 4)
		wr32(LOWMEM + i, STUBS);
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUBS + 2 * i, ILLEGAL);

	interp = create("0", M68K_MODEL_68030);
	jit = create("eager", M68K_MODEL_68030);
	uint64_t b, i;
	if (!m68k_jit_stats(jit, &b, &i))
	{
#ifdef M68K_JIT
		printf("FAIL: the engine is built with the JIT and made none\n");
		return 1;
#else
		printf("SKIP: the engine has no JIT\n");
		return 77;
#endif
	}
	memcpy(pristine, at(base), GUEST_SIZE);

	if (!strcmp(mode, "sweep"))
		sweep(count ? count : 3);
	else if (!strcmp(mode, "blocks"))
		blocks(argc > 3 ? atol(argv[3]) : 0, argc > 3 ? 1 : count ? count : 100000);
	else
		directed();
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
