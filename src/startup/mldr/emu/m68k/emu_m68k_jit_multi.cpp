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

// MOVEM, MOVEP, LINK and UNLK

#include "emu_m68k_jit_emit.h"

namespace m68k_jit
{
namespace
{
constexpr sljit_sw Register(unsigned n) { return n < 8 ? D(n) : A(n - 8); }

// S2 becomes the host address of the `len` bytes of several accesses, or Interpret when not all are above low memory and
// below the top. Both ends are tried first, a store's with its own first and last byte, so that no later access faults.
void Span(Emitter& e, const Insn& i, uint32_t index, uint32_t len, bool store)
{
	if (e.mask != UINT32_MAX)
		sljit_emit_op2(e.c, SLJIT_AND32, SLJIT_S2, 0, SLJIT_S2, 0, SLJIT_IMM, static_cast<sljit_s32>(e.mask));
	e.Move(SLJIT_MOV_U32, SLJIT_S2, 0, SLJIT_S2, 0);
	sljit_emit_op2(e.c, SLJIT_SUB32, SLJIT_R0, 0, SLJIT_S2, 0, SLJIT_IMM, M68K_LOWMEM_SIZE);
	sljit_jump* const host = sljit_emit_cmp(e.c, SLJIT_LESS_EQUAL | SLJIT_32, SLJIT_R0, 0, SLJIT_IMM,
		static_cast<sljit_s32>(e.mask - (len - 1) - M68K_LOWMEM_SIZE));
	e.Interpret(i, index);
	sljit_set_label(host, sljit_emit_label(e.c));
	if (!store)
	{
		e.Move(SLJIT_MOV_U16, SLJIT_R0, 0, SLJIT_MEM1(SLJIT_S2), len - 2);
		return;
	}
	// -(An) stores its far end first: where that faults, it never stores the first byte
	if (i.to.mode != Mode::PreDec)
	{
		e.Move(SLJIT_MOV_U8, SLJIT_R0, 0, SLJIT_MEM1(SLJIT_S2), 0);
		e.Move(SLJIT_MOV_U8, SLJIT_MEM1(SLJIT_S2), 0, SLJIT_R0, 0);
	}
	e.Move(SLJIT_MOV_U8, SLJIT_R0, 0, SLJIT_MEM1(SLJIT_S2), len - 1);
	e.Move(SLJIT_MOV_U8, SLJIT_MEM1(SLJIT_S2), len - 1, SLJIT_R0, 0);
}

// `value` of the Insn is the register list, bit n for the n-th of D0 to A7
void EmitMovem(Emitter& e, const Insn& i, uint32_t index)
{
	const bool load = i.loads;
	const Ea& ea = load ? i.from : i.to;
	const uint32_t list = static_cast<uint32_t>(i.value);
	const uint32_t bytes = static_cast<uint32_t>(__builtin_popcount(list)) * i.size;
	// no access, and -(An) keeps its value
	if (!load && !list)
		return;
	// a word load reads one word more, and an empty list still reads one
	const uint32_t len = !load ? bytes : i.size == 2 ? bytes + 2 : bytes ? bytes : 2;
	e.Mark(i, index);
	// S4: the guest's address of the first byte
	if (ea.mode == Mode::PreDec)
	{
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, REG(A(ea.reg)));
		e.Add(SLJIT_S4, -static_cast<int32_t>(bytes));
		e.Move(SLJIT_MOV32, SLJIT_S2, 0, SLJIT_S4, 0);
	}
	else
	{
		e.Address(ea, i.size, { -1, 0 });
		e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S2, 0);
	}
	Span(e, i, index, len, !load);
	sljit_sw at = 0;
	for (unsigned n = 0; n < 16; n++)
	{
		if (!(list >> n & 1))
			continue;
		if (load)
		{
			// the address was taken before the first register changes
			e.Move(i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, SLJIT_R0, 0, SLJIT_MEM1(SLJIT_S2), at);
			e.Move(i.size == 2 ? SLJIT_REV_S16 : SLJIT_REV32, SLJIT_R0, 0, SLJIT_R0, 0);
			e.Move(SLJIT_MOV32, REG(Register(n)), SLJIT_R0, 0);
		}
		else
		{
			// the 68020 stores the base of -(An) less the operand's size
			if (ea.mode == Mode::PreDec && n == 8u + ea.reg)
				sljit_emit_op2(e.c, SLJIT_ADD32, SLJIT_R0, 0, SLJIT_S4, 0, SLJIT_IMM, bytes - i.size);
			else
				e.Move(i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, SLJIT_R0, 0, REG(Register(n)));
			e.Move(i.size == 2 ? SLJIT_REV_U16 : SLJIT_REV32, SLJIT_R0, 0, SLJIT_R0, 0);
			e.Move(i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, SLJIT_MEM1(SLJIT_S2), at, SLJIT_R0, 0);
		}
		at += i.size;
	}
	// the address wins over a value loaded into the base
	if (ea.mode == Mode::PostInc)
		sljit_emit_op2(e.c, SLJIT_ADD32, REG(A(ea.reg)), SLJIT_S4, 0, SLJIT_IMM, bytes);
	if (ea.mode == Mode::PreDec)
		e.Move(SLJIT_MOV32, REG(A(ea.reg)), SLJIT_S4, 0);
	if (!load)
		e.CheckStore(i, index, len);
}

// Dn is `op`, and the bytes are at every other address from the operand's
void EmitMovep(Emitter& e, const Insn& i, uint32_t index)
{
	const bool load = i.loads;
	const uint32_t len = 2u * i.size - 1;
	e.Mark(i, index);
	e.Address(load ? i.from : i.to, i.size, { -1, 0 });
	Span(e, i, index, len, !load);
	if (load)
		e.Constant(SLJIT_R0, 0);
	else
		e.Move(SLJIT_MOV32, SLJIT_R0, 0, REG(D(i.op)));
	for (unsigned k = 0; k < i.size; k++)
	{
		if (load)
		{
			e.Move(SLJIT_MOV_U8, SLJIT_R1, 0, SLJIT_MEM1(SLJIT_S2), 2 * k);
			sljit_emit_op2(e.c, SLJIT_SHL32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_IMM, 8);
			sljit_emit_op2(e.c, SLJIT_OR32, SLJIT_R0, 0, SLJIT_R0, 0, SLJIT_R1, 0);
		}
		else
		{
			sljit_emit_op2(e.c, SLJIT_LSHR32, SLJIT_R1, 0, SLJIT_R0, 0, SLJIT_IMM, 8 * (i.size - 1 - k));
			e.Move(SLJIT_MOV_U8, SLJIT_MEM1(SLJIT_S2), 2 * k, SLJIT_R1, 0);
		}
	}
	if (load)
		e.Move(i.size == 2 ? SLJIT_MOV_U16 : SLJIT_MOV32, REG(D(i.op)), SLJIT_R0, 0);
	else
		e.CheckStore(i, index, len);
}

// An is `op`, and the displacement `value`
void EmitLink(Emitter& e, const Insn& i, uint32_t index)
{
	e.Mark(i, index);
	e.Address(i.to, 4, { -1, 0 });
	e.Move(SLJIT_MOV32, SLJIT_S4, 0, SLJIT_S2, 0);
	e.Move(SLJIT_MOV32, SLJIT_S3, 0, REG(A(i.op)));
	e.Access(4, true);
	e.Move(SLJIT_MOV32, REG(A(i.op)), SLJIT_S4, 0);
	sljit_emit_op2(e.c, SLJIT_ADD32, REG(A(7)), SLJIT_S4, 0, SLJIT_IMM, i.value);
	e.CheckStore(i, index, 4);
}

void EmitUnlk(Emitter& e, const Insn& i, uint32_t index)
{
	e.Mark(i, index);
	e.Address(i.from, 4, { -1, 0 });
	e.Access(4, false);
	// for UNLK A7 the loaded value then replaces this
	sljit_emit_op2(e.c, SLJIT_ADD32, REG(A(7)), REG(A(i.op)), SLJIT_IMM, 4);
	e.Move(SLJIT_MOV32, REG(A(i.op)), SLJIT_S3, 0);
}
}

bool DecodeMulti(Source& s, uint32_t pc, uint32_t& off, uint16_t w, Insn& i)
{
	const unsigned mode = (w >> 3) & 7;
	const int8_t reg = w & 7;
	uint16_t ext = 0;
	if ((w & 0xFB80) == 0x4880)
	{
		const bool load = w & 0x0400;
		const unsigned allowed = load ? kControl | Bit(3, 0) : Bit(2, 0) | Bit(4, 0) | Bit(5, 0) | Bit(6, 0)
			| Bit(7, 0) | Bit(7, 1);
		i.size = w & 0x40 ? 4 : 2;
		// the list comes before the address's words
		Ea& ea = load ? i.from : i.to;
		if (!s.Next(off, ext) || !DecodeEa(s, pc, off, mode, reg, i.size, allowed, ea))
			return false;
		// -(An) lists the registers from A7 down to D0
		if (ea.mode == Mode::PreDec)
		{
			uint32_t list = 0;
			for (unsigned n = 0; n < 16; n++)
				list |= (ext >> n & 1u) << (15 - n);
			ext = static_cast<uint16_t>(list);
		}
		i.value = ext;
		i.emit = EmitMovem;
		// a store of all registers takes up to 460 bytes of host code
		i.weight = load ? 1 : 2;
		i.loads = load;
		i.stores = !load && ext;
		return true;
	}
	if ((w & 0xF138) == 0x0108)
	{
		if (!s.Next(off, ext))
			return false;
		const bool store = w & 0x80;
		i.size = w & 0x40 ? 4 : 2;
		i.op = (w >> 9) & 7;
		(store ? i.to : i.from) = { Mode::Mem, reg, -1, false, 0, static_cast<int16_t>(ext) };
		i.emit = EmitMovep;
		i.loads = !store;
		i.stores = store;
		return true;
	}
	i.op = reg;
	if ((w & 0xFFF8) == 0x4E58)
	{
		i.from = { Mode::Mem, reg, -1, false, 0, 0 };
		i.emit = EmitUnlk;
		i.loads = true;
		return true;
	}
	// LINK A7 stores A7 less 4 on the 68040 and A7 itself before it, and the translation does not know the model
	const bool wide = (w & 0xFFF8) == 0x4808;
	if ((!wide && (w & 0xFFF8) != 0x4E50) || reg == 7 || !s.Next(off, ext))
		return false;
	i.value = static_cast<int16_t>(ext);
	if (wide)
	{
		uint16_t low = 0;
		if (!s.Next(off, low))
			return false;
		i.value = static_cast<int32_t>(static_cast<uint32_t>(ext) << 16 | low);
	}
	i.to = { Mode::PreDec, 7, -1, false, 0, 0 };
	i.emit = EmitLink;
	i.stores = true;
	return true;
}
}
