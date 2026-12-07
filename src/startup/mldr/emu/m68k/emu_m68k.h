/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _MLDR_EMU_M68K_H_
#define _MLDR_EMU_M68K_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// The 68k engine of the classic Mac OS layer (libdarling-m68k.so): Moira, a 68000 to 68040 interpreter, behind a C
// interface. The guest's memory is the low 4 GiB of the process (a guest address is the host address), big-endian, with
// one exception: the addresses below 0x10000, which Linux does not let a process map, go to a 64 KiB block of the
// low-memory globals at guest address `lowmem` (m68k_create).
//
// The engine never calls guest code. m68k_run runs 68k code until it reaches an event, and the caller serves it and calls
// m68k_run again, with the same registers or with another block (a nested run).

// The CPU models of m68k_create. The 68020 and the 68030 come with an FPU (68881, 68882); the 68LC040 has none, the
// 68040 its own.
#define M68K_MODEL_68000 0U
#define M68K_MODEL_68010 1U
#define M68K_MODEL_68020 2U
#define M68K_MODEL_68030 3U
#define M68K_MODEL_68LC040 4U
#define M68K_MODEL_68040 5U

// The size of the block of low-memory globals
#define M68K_LOWMEM_SIZE 0x10000U

// The registers of a 68k thread, in guest memory in big-endian byte order, as m68k_run loads and stores them. The
// block is at an address of 4-byte alignment, above M68K_LOWMEM_SIZE.
struct m68k_regs {
	uint32_t d[8];
	// a[7] is the active stack pointer. On a load it overrides the one of usp and ssp that sr makes the active one; the
	// other one is the inactive stack pointer. On a store usp and ssp are both the stack pointers of their modes.
	uint32_t a[8];
	// the address of the next instruction
	uint32_t pc;
	uint16_t sr;
	uint16_t reserved;
	// ssp is the interrupt stack pointer; the master stack pointer of the 68020 and later models is not carried, so the
	// M bit of sr must be clear
	uint32_t usp;
	uint32_t ssp;
	uint32_t vbr;
	// fp0 to fp7 in the 96-bit extended format of the memory: the sign and the exponent in the first 16 bits, 16 zero
	// bits, then the 64-bit mantissa with its integer bit. Models without an FPU leave them and the registers below as
	// they are.
	uint8_t fp[8][12];
	uint32_t fpcr;
	uint32_t fpsr;
	uint32_t fpiar;
};

#ifdef __cplusplus
#define M68K_STATIC_ASSERT(c) static_assert(c, #c)
#else
#define M68K_STATIC_ASSERT(c) _Static_assert(c, #c)
#endif
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, a) == 32);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, pc) == 64);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, sr) == 68);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, usp) == 72);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, ssp) == 76);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, vbr) == 80);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fp) == 84);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fpcr) == 180);
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, fpiar) == 188);
M68K_STATIC_ASSERT(sizeof(struct m68k_regs) == 192);

// What m68k_run returns: the kind in the top byte, an argument in the low 24 bits
#define M68K_EVENT(kind, arg) (((uint32_t) (kind) << 24) | ((arg) & 0xffffffU))
#define M68K_EVENT_KIND(event) ((event) >> 24)
#define M68K_EVENT_ARG(event) ((event) & 0xffffffU)

// The ILLEGAL instruction (0x4AFC) at the stub with the number n, 1 <= n < nstubs: a native routine of the caller's
// is to run. The registers are those at the instruction; pc is the one after it. The arguments of the routine are on
// the 68k stack.
#define M68K_EVENT_NATIVE 1U
// The ILLEGAL instruction at stub 0: the end of a nested run
#define M68K_EVENT_RETURN 2U
// The instruction budget of m68k_run is used up
#define M68K_EVENT_POLL 3U
// The CPU executed STOP, and nothing can wake it: there is nothing to run until the caller changes the registers. The
// argument is 1 (other values are reserved).
#define M68K_EVENT_HALT 4U

typedef struct m68k_ctx m68k_ctx;

// Creates an engine for CPU model `model` (M68K_MODEL_*), or returns NULL, after a message on stderr, for an unknown
// model or an address that does not fit.
// - `lowmem` is the address of the M68K_LOWMEM_SIZE bytes (at least M68K_LOWMEM_SIZE itself, 4-byte aligned, the whole
//   block below 4 GiB) that stand for the guest addresses below M68K_LOWMEM_SIZE. It is read, not interpreted, while
//   the engine is created.
// - The stub page: the nstubs 16-bit words at `stubs` (even, at least M68K_LOWMEM_SIZE, the page below 4 GiB, and below
//   16 MiB for the 68000 and the 68010, whose addresses have 24 bits) are the entries of native routines. The caller
//   fills them with ILLEGAL; stub 0 is the RETURN stub and stub n the one of native routine n. Fetching the instruction
//   of the last stub reads the word after it; the engine reads nothing beyond that.
// The engine's own memory, Moira's included, is above 4 GiB, where no guest address reaches.
m68k_ctx* m68k_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs);

// Loads the registers at guest address `regs` (a struct m68k_regs), runs until an event, stores the registers back and
// returns the event. A `budget` other than 0 ends the run with POLL after that many instructions (an exception counts
// as one); 0 is no budget. The CPU starts in the mode sr says: classic Mac OS ran its programs in supervisor mode.
//
// An ILLEGAL instruction outside the stubs, and every other exception, is the guest's: it goes through the guest's vector
// table (vbr, at the guest's low memory with vbr 0).
uint32_t m68k_run(m68k_ctx* ctx, uint32_t regs, uint32_t budget);

void m68k_destroy(m68k_ctx* ctx);

// The lowest address and the number of the blocks that the engine's operator new has returned since the library was
// loaded, for tests; the lowest address is 0 when there were none. A block below 4 GiB is a fatal error.
uint64_t m68k_alloc_lowest(void);
uint64_t m68k_alloc_count(void);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_H_
