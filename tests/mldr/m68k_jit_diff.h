// Copyright (C) 2026 Darling contributors
//
// What m68k_jit_diff.c, the harness and the cases of the engine, shares with the files of the instruction families,
// m68k_jit_diff_<family>.c.

#ifndef M68K_JIT_DIFF_H
#define M68K_JIT_DIFF_H

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <sys/mman.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"

// Linux only: where it is missing the address of mmap is a hint, and map_exact refuses a map that the kernel put elsewhere
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0
#endif

// N bytes of zeroed memory at exactly A, or MAP_FAILED. A place that is taken is EEXIST on both systems: with the flag the kernel says so; without it
// (macOS) the block lands elsewhere, and that one is given back at once. Never MAP_FIXED, so that nothing is overwritten.
static inline void* map_exact(void* a, size_t n)
{
	void* p = mmap(a, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (p == MAP_FAILED || p == a)
		return p;
	munmap(p, n);
	errno = EEXIST;
	return MAP_FAILED;
}

// below 16 MiB, so that 24-bit addresses reach it: the block of low memory, then a window for everything else
#define GUEST_SIZE 0x20000u
extern uint32_t base;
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

#define PUT(a, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(a, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))
// JMP (bd.L), in the full format, which is not compiled: the counts of the cases hold
#define END(a) PUT(a, 0x4EF0, 0x01F0, HI(STUBS), LO(STUBS))

#define R_D(n) (REGS + 4 * (n))
#define R_A(n) (REGS + 32 + 4 * (n))
#define R_PC (REGS + 64)
#define R_SR (REGS + 68)

// The compiled set of a family, written from the plan and the programmer's reference manual
struct family
{
	const char* name;
	// how often a random program takes one of its instructions: the number of its kinds of instruction
	unsigned weight;
	// -1 when `op`, already at CODE, is not of the set. Otherwise lays out what follows it, sets the registers that it
	// needs, and returns whether it must run in compiled code.
	int (*sweep)(uint16_t op);
	// an instruction of a random program into `words`; returns their number, at most 8
	int (*random)(uint16_t* words);
	// NULL, or completes `words`, which random made, as the i-th of n instructions at CODE + off[0..n]
	void (*place)(uint16_t* words, int i, int n, const uint32_t* off);
	// NULL, or the family's fixed cases
	void (*directed)(void);
};

extern uint32_t page;
// a page of data outside the window that a case uses, at most 64 KiB; 0 when none is
extern uint32_t extra;
// the memory as every case starts
extern uint8_t pristine[GUEST_SIZE];
extern m68k_ctx* interp;
extern m68k_ctx* jit;
// the JIT's event of the last compare
extern uint32_t event;

void check(int ok, const char* what);
// The host's monotonic clock in seconds. time() and clock_gettime() stand still in this test, for the engine's sake.
long real_seconds(void);
// the random numbers from now on are those of case c
void reseed(long c);
// Random registers: the address registers and the stacks point into the window. `trace` allows the T bits of SR.
void random_regs(uint32_t pc, int trace);
// Whether a run of `budget` stores into the two words after an instruction, which the interpreter has fetched already and
// so says nothing about the JIT; asked of the context `scout`, one instruction at a time. All is put back.
int runs_stale(m68k_ctx* scout, uint32_t budget);
// m68k_jit_diff_chain.c
void chain_directed(void);
void chain_blocks(long count);
uint32_t rnd(void);
uint8_t* at(uint32_t a);
void wr16(uint32_t a, uint16_t v);
void wr32(uint32_t a, uint32_t v);
uint32_t rd32(uint32_t a);
void put(uint32_t a, const uint16_t* words, size_t n);
// contexts with 32 or 24 address bits, in place of the current ones
void fresh(const char* mode, uint32_t bits);
uint64_t compiled_instructions(void);
// Runs the state in guest memory on both contexts and compares; the memory is left as the JIT's run left it
void compare(uint32_t budget);
// Runs the code at `pc` on both with the budget until it ends otherwise than by POLL; the registers are set by the caller
void run_all(uint32_t budget);
// ADDQ.L #1,D1; BEQ.B out; ADDQ.L #2,D2; DBF D0,back; out: end
void loop_at(uint32_t pc);
// registers for a case at `pc`, SR 0x2000
void start(uint32_t pc);
int map_at(uint32_t a, size_t n);
// One instruction between two others, with A0 and A1 as given; returns the instructions that ran in compiled code
uint64_t run_access(const uint16_t* words, size_t n, uint32_t a0, uint32_t a1);
// run_access, where the instruction must run in compiled code unless it faults, and then the one before it must have
void one_access(const uint16_t* words, size_t n, uint32_t a0, uint32_t a1);
// Runs a case of a program that stores into its own code at `pc`, with A0 and D0 as given
void store_into_code(uint32_t pc, const uint16_t* words, size_t n, uint32_t a0, uint32_t d0);

// Blocks of up to 64 of the n `words`, the JIT's largest instruction, until the arena has started over many times:
// each is compiled, whatever is left of it. The bits `vary` of the first word, together, take any value.
void large_blocks(const uint16_t* words, size_t n, uint16_t vary);

// A random extension word that is no address of the clock
uint16_t word(void);

struct operand
{
	int mode, reg;
};

// The bytes of the extension words of an effective address in the brief format, or -1 for no address
int ea_bytes(struct operand o, int size);
// Extension words for an effective address that keep it in the window or in low memory, away from the clock, when the
// data registers that index it are small; returns their number. An address register indexes only with its low word,
// which `index_a` allows: it moves the address down by up to 32 KiB.
int ea_words(struct operand o, int size, int index_a, uint16_t* out);
// The sweep's layout of an instruction whose operands follow the opcode in order, from CODE + 2 on; returns 0 when one of
// them is in the full format, which is left to the interpreter, and 1 otherwise
int sweep_operands(const struct operand* o, int count, int size);
// A register that a memory operand goes through: mostly one of three, so that source and destination alias
int pointer_register(void);
// An effective address for a random program; `modes` is a set of the 12 modes
struct operand random_operand(unsigned modes);

#endif
