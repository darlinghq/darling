/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef _MLDR_TSD_REWRITE_H_
#define _MLDR_TSD_REWRITE_H_

// Instruction-level helpers for the ARM64 Darwin thread-specific data (TSD)
// base. On Darwin the base lives in TPIDRRO_EL0 together with the CPU number
// in the low 3 bits, and code reads it as a pair of adjacent instructions:
//
//     mrs Xt, TPIDRRO_EL0
//     and Xt, Xt, #~7          (the documented _os_tsd_get_base() sequence)
//
// A Linux process cannot set TPIDRRO_EL0 (it reads as zero), so mldr turns the
// pair into
//
//     mrs Xt, TPIDR_EL0
//     ldr Xt, [Xt, #slot]
//
// where `slot` is the thread-pointer-relative offset of an ELF TLS slot that
// libsystem_kernel fills with the Darwin TSD base. Both rewritten words keep
// their position, so no branch or relocation in the image changes.
//
// Compilers also emit the AND into a different register, `and Xd, Xt, #~7`
// (Xd != Xt, for example Bun on arm64). That form is rewritten as well, to
//
//     mrs Xt, TPIDR_EL0
//     ldr Xd, [Xt, #slot]
//
// Xd gets the TSD base as on macOS. Xt is left holding the native thread
// pointer instead of the raw TPIDRRO_EL0 value; the pointer is 8-byte aligned
// so its low 3 bits are 0, and a later CPU number mask of Xt still yields the
// valid CPU 0, the same as a lone TPIDRRO_EL0 read does today.
//
// A lone TPIDRRO_EL0 read (for example an older CPU number read, which masks
// with #7) is left alone: it already yields zero, which is a valid CPU number.
// CPU number reads from TPIDR_EL0 are handled further below.
//
// Encodings are from the Arm Architecture Reference Manual for A-profile
// (DDI 0487): the MRS (register) instruction with TPIDRRO_EL0 (op0=3, op1=3,
// CRn=13, CRm=0, op2=3) and TPIDR_EL0 (op2=2), AND (immediate) and
// LDR (immediate, unsigned offset). The AND bitmask immediate for ~7 is
// N=1, immr=61, imms=60.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MLDR_A64_MRS_TPIDRRO_EL0     0xD53BD060u
#define MLDR_A64_MRS_TPIDR_EL0       0xD53BD040u
#define MLDR_A64_MRS_MASK            0xFFFFFFE0u // all but Rt
#define MLDR_A64_MRS_TPIDR_ANY_MASK  0xFFFFFFC0u // matches both TPIDR_EL0 and TPIDRRO_EL0 (differ only in op2 bit 0)
#define MLDR_A64_MRS_TPIDR_ANY_VAL   0xD53BD040u
#define MLDR_A64_AND_X_CLEAR_LOW3    0x927DF000u // AND Xd, Xn, #~7
#define MLDR_A64_AND_X_MASK          0xFFFFFC00u // all but Rn and Rd
#define MLDR_A64_LDR_X_UOFFSET       0xF9400000u // LDR Xt, [Xn, #imm]

// The load's scaled 12-bit unsigned offset limits the slot offset.
#define MLDR_TSD_SLOT_OFFSET_MAX     32760u

static inline bool mldr_tsd_slot_offset_valid(uintptr_t offset)
{
	// 8-byte aligned, within the LDR range, and past the thread control block
	// header that the host's thread pointer points at.
	return offset >= 16 && offset <= MLDR_TSD_SLOT_OFFSET_MAX && (offset & 7) == 0;
}

// Returns true when `first` is `mrs Xt, TPIDRRO_EL0` and `second` is
// `and Xd, Xt, #~7` (Xd may equal Xt; neither is XZR/SP), and stores Xd, the
// register that receives the TSD base, in `*reg`. Xt is `first & 0x1F`.
static inline bool mldr_tsd_read_pair(uint32_t first, uint32_t second, uint32_t* reg)
{
	if ((first & MLDR_A64_MRS_MASK) != MLDR_A64_MRS_TPIDRRO_EL0)
		return false;
	uint32_t rt = first & 0x1F;
	if (rt == 31)
		return false;
	if ((second & MLDR_A64_AND_X_MASK) != MLDR_A64_AND_X_CLEAR_LOW3)
		return false;
	uint32_t rd = second & 0x1F;
	if (rd == 31 || ((second >> 5) & 0x1F) != rt)
		return false;
	*reg = rd;
	return true;
}

// Rewrites a validated TSD pair; `dest` is what mldr_tsd_read_pair() reported.
static inline void mldr_tsd_patch_pair(uint32_t* pair, uint32_t dest, uintptr_t slot_offset)
{
	uint32_t base = pair[0] & 0x1F;
	pair[0] = MLDR_A64_MRS_TPIDR_EL0 | base;
	pair[1] = MLDR_A64_LDR_X_UOFFSET | (uint32_t)((slot_offset / 8) << 10) | (base << 5) | dest;
}

// Number of TSD base read pairs in `insns`; changes nothing.
static inline size_t mldr_tsd_count_reads(const uint32_t* insns, size_t count)
{
	size_t found = 0;
	uint32_t rt;
	for (size_t i = 0; i + 1 < count; i++)
	{
		if (mldr_tsd_read_pair(insns[i], insns[i + 1], &rt))
		{
			found++;
			i++;
		}
	}
	return found;
}

// Rewrites every TSD base read pair in `insns` to read the native TLS slot at
// `slot_offset` and returns how many were rewritten. The caller makes the
// memory writable first and invalidates the instruction cache afterwards.
static inline size_t mldr_tsd_rewrite_reads(uint32_t* insns, size_t count, uintptr_t slot_offset)
{
	size_t rewritten = 0;
	uint32_t rt;
	if (!mldr_tsd_slot_offset_valid(slot_offset))
		return 0;
	for (size_t i = 0; i + 1 < count; i++)
	{
		if (mldr_tsd_read_pair(insns[i], insns[i + 1], &rt))
		{
			mldr_tsd_patch_pair(insns + i, rt, slot_offset);
			rewritten++;
			i++;
		}
	}
	return rewritten;
}

// --- CPU number reads ---------------------------------------------------------
//
// Darwin keeps the CPU number in bits 0-11 of TPIDR_EL0 and nothing else in
// that register for user code; xnu's public libsyscall os/tsd.h reads it as
//
//     mrs Xt, TPIDR_EL0
//     and Rd, Xt, #0xfff       (Rd is Wd or Xd)
//
// Under Linux TPIDR_EL0 is the thread pointer, so the pair would yield the low
// bits of a TLS address. mldr keeps the MRS (Xt still receives the thread
// pointer, as it would without the rewrite) and replaces the AND with a 32-bit
// load of the cpu_id_start field of the thread's rseq area, which Linux keeps
// at a fixed offset from the thread pointer and always holds a possible CPU
// number (0 before registration):
//
//     mrs Xt, TPIDR_EL0
//     ldr Wd, [Xt, #offset]    (LDUR for small negative offsets)
//
// When that offset is unknown or out of range of a single load, the AND
// becomes `movz Wd, #0`, i.e. CPU 0, which every caller has to accept.
//
// Encodings (DDI 0487): AND (immediate) with N:immr:imms = 1:0:11 (64-bit) or
// 0:0:11 (32-bit) for #0xfff, LDR (immediate, unsigned offset, 32-bit), LDUR
// (32-bit) and MOVZ (32-bit).

#define MLDR_A64_AND_X_LOW12         0x92402C00u // AND Xd, Xn, #0xfff
#define MLDR_A64_AND_W_LOW12         0x12002C00u // AND Wd, Wn, #0xfff
#define MLDR_A64_LDR_W_UOFFSET       0xB9400000u // LDR Wt, [Xn, #imm12*4]
#define MLDR_A64_LDUR_W              0xB8400000u // LDUR Wt, [Xn, #simm9]
#define MLDR_A64_MOVZ_W              0x52800000u // MOVZ Wd, #imm16

// How the AND of a CPU number read pair is replaced.
struct mldr_cpu_number_source
{
	bool rseq;        // load from the rseq area, else the constant 0
	intptr_t offset;  // thread-pointer-relative offset of cpu_id_start
};

// Returns the source to use for an rseq cpu_id_start field at `offset` from
// the thread pointer (`known` false: no rseq area). Offsets a single load
// cannot reach fall back to the constant.
static inline struct mldr_cpu_number_source mldr_cpu_number_source_for(bool known, intptr_t offset)
{
	struct mldr_cpu_number_source src = { false, 0 };
	if (!known || (offset & 3) != 0)
		return src;
	if ((offset >= 0 && offset <= 4095 * 4) || (offset >= -256 && offset <= 255))
	{
		src.rseq = true;
		src.offset = offset;
	}
	return src;
}

// Returns true when `first` and `second` are a CPU number read pair: the MRS
// writes Xt (never XZR) and the AND masks that register to its low 12 bits
// into a general register (never SP). Stores the AND's destination in `*dest`.
static inline bool mldr_cpu_read_pair(uint32_t first, uint32_t second, uint32_t* dest)
{
	if ((first & MLDR_A64_MRS_MASK) != MLDR_A64_MRS_TPIDR_EL0)
		return false;
	uint32_t rt = first & 0x1F;
	if (rt == 31)
		return false;
	uint32_t op = second & MLDR_A64_AND_X_MASK;
	if (op != MLDR_A64_AND_X_LOW12 && op != MLDR_A64_AND_W_LOW12)
		return false;
	if (((second >> 5) & 0x1F) != rt || (second & 0x1F) == 31)
		return false;
	*dest = second & 0x1F;
	return true;
}

// The instruction that replaces the AND: Wd = CPU number, with Xbase holding
// the thread pointer.
static inline uint32_t mldr_cpu_number_load(struct mldr_cpu_number_source src, uint32_t base, uint32_t dest)
{
	if (!src.rseq)
		return MLDR_A64_MOVZ_W | dest;
	if (src.offset >= 0)
		return MLDR_A64_LDR_W_UOFFSET | (uint32_t)((src.offset / 4) << 10) | (base << 5) | dest;
	return MLDR_A64_LDUR_W | (((uint32_t)src.offset & 0x1FF) << 12) | (base << 5) | dest;
}

// Number of CPU number read pairs in `insns`; changes nothing.
static inline size_t mldr_cpu_count_reads(const uint32_t* insns, size_t count)
{
	size_t found = 0;
	uint32_t rd;
	for (size_t i = 0; i + 1 < count; i++)
	{
		if (mldr_cpu_read_pair(insns[i], insns[i + 1], &rd))
		{
			found++;
			i++;
		}
	}
	return found;
}

// Rewrites the AND of every CPU number read pair in `insns` and returns how
// many were rewritten. Same caller duties as mldr_tsd_rewrite_reads().
static inline size_t mldr_cpu_rewrite_reads(uint32_t* insns, size_t count, struct mldr_cpu_number_source src)
{
	size_t rewritten = 0;
	uint32_t rd;
	for (size_t i = 0; i + 1 < count; i++)
	{
		if (mldr_cpu_read_pair(insns[i], insns[i + 1], &rd))
		{
			insns[i + 1] = mldr_cpu_number_load(src, insns[i] & 0x1F, rd);
			rewritten++;
			i++;
		}
	}
	return rewritten;
}

enum mldr_thread_reg_kind
{
	MLDR_THREAD_REG_TSD = 1,
	MLDR_THREAD_REG_CPU = 2,
};

struct mldr_thread_reg_hit
{
	size_t index;
	uint32_t reg;
	uint8_t kind;
};

typedef bool (*mldr_thread_reg_hit_fn)(size_t index, uint8_t kind, uint32_t reg, void* ctx);

// Scans `insns[0..count)` in one pass for both TSD base read pairs (when
// `scan_tsd` is true) and CPU number read pairs, invoking `on_hit` with
// instruction index `base_index + i`. When `has_prev` is true, also checks the
// boundary pair `(prev_insn, insns[0])` at `base_index - 1`. Stops early if
// `on_hit` returns false; returns the number of hits reported.
size_t mldr_thread_reg_scan_chunk(const uint32_t* insns, size_t count, size_t base_index,
	bool has_prev, uint32_t prev_insn, bool scan_tsd, mldr_thread_reg_hit_fn on_hit, void* ctx);

// Rewrites one already-validated TSD or CPU read pair in writable memory.
static inline void mldr_thread_reg_patch_pair(uint32_t* pair, uint8_t kind, uint32_t reg,
	uintptr_t slot_offset, struct mldr_cpu_number_source cpu_source)
{
	if (kind == MLDR_THREAD_REG_TSD)
	{
		if (!mldr_tsd_slot_offset_valid(slot_offset))
			return;
		mldr_tsd_patch_pair(pair, reg, slot_offset);
	}
	else if (kind == MLDR_THREAD_REG_CPU)
	{
		pair[1] = mldr_cpu_number_load(cpu_source, pair[0] & 0x1F, reg);
	}
}

#endif // _MLDR_TSD_REWRITE_H_
