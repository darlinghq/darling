// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_cpu_bus.h"
#include "iigs_cpu_yield.h"

#include <string.h>

// Keep opcode and addressing mode constants visible in optimized builds.
#ifdef __OPTIMIZE__
#define INLINE static inline __attribute__((always_inline))
#else
#define INLINE static inline
#endif
#define C IIGS_P_C
#define Z IIGS_P_Z
#define I IIGS_P_I
#define D IIGS_P_D
#define X IIGS_P_X
#define M IIGS_P_M
#define V IIGS_P_V
#define N IIGS_P_N

// The fault address is valid only on IIGS_STOP_FAULT and is at most 24 bits.
#define CPU_WAITING 0x1000000u
#define CPU_STOPPED 0x2000000u
#define CPU_RESET_FAULT 0x4000000u

enum mode {
	ACC, IMM, DP, DPX, DPY, DPI, DPIX, DPIY, DPL, DPLY, SR, SRIY,
	ABS, ABSX, ABSY, LONG, LONGX
};

enum operation {
	ORA, AND, EOR, ADC, SBC, CMP, CPX, CPY, BIT, TSB, TRB,
	LDA, LDX, LDY, STA, STX, STY, STZ,
	ASL, LSR, ROL, ROR, INC, DEC
};

INLINE uint32_t bank(uint8_t bank_number)
{
	return (uint32_t)bank_number << 16;
}

INLINE uint8_t fetch_byte(struct bus *bus, struct iigs_cpu *cpu)
{
	uint32_t address = bank(cpu->pbr) | cpu->pc;
	cpu->pc++;
	return read_byte(bus, address);
}

// W65C816S, Program Bank Register and Instruction Addressing Modes.
INLINE uint16_t fetch_word(struct bus *bus, struct iigs_cpu *cpu)
{
	uint32_t base = bank(cpu->pbr);
	uint16_t pc = cpu->pc;
	cpu->pc = (uint16_t)(pc + 2);
	return read_word(bus, base | pc, base | (uint16_t)(pc + 1));
}

INLINE uint32_t fetch_long(struct bus *bus, struct iigs_cpu *cpu)
{
	uint32_t low = fetch_word(bus, cpu);
	return low | bank(fetch_byte(bus, cpu));
}

INLINE uint16_t stack_page(uint16_t s)
{
	return 0x100u | (uint8_t)s;
}

INLINE void set_status(struct iigs_cpu *cpu, uint8_t p)
{
	cpu->p = cpu->e ? p | M | X : p;
	if (cpu->p & X) {
		cpu->x = (uint8_t)cpu->x;
		cpu->y = (uint8_t)cpu->y;
	}
}

INLINE void set_nz(struct iigs_cpu *cpu, unsigned value, unsigned sign)
{
	cpu->p = (uint8_t)((cpu->p & ~(N | Z)) | (value == 0 ? Z : 0) |
		(value & sign ? N : 0));
}

INLINE void set_carry(struct iigs_cpu *cpu, bool carry)
{
	cpu->p = (uint8_t)((cpu->p & ~C) | carry);
}

INLINE void store_a(struct iigs_cpu *cpu, unsigned value, unsigned mask)
{
	cpu->a = (uint16_t)((cpu->a & ~mask) | value);
}

// W65C816S, Direct Register and Instruction Addressing Modes.
INLINE uint16_t direct(struct iigs_cpu *cpu, unsigned offset, bool page_wrap)
{
	if (page_wrap && cpu->e && (uint8_t)cpu->d == 0)
		return cpu->d | (uint8_t)offset;
	return (uint16_t)(cpu->d + offset);
}

INLINE uint16_t direct_pointer(struct bus *bus, struct iigs_cpu *cpu, unsigned offset)
{
	return read_word(bus, direct(cpu, offset, true), direct(cpu, offset + 1, true));
}

INLINE uint32_t long_pointer(struct bus *bus, uint16_t address)
{
	uint32_t low = read_word(bus, address, (uint16_t)(address + 1));
	return low | bank(read_byte(bus, (uint16_t)(address + 2)));
}

INLINE uint32_t add_index(struct iigs_cpu *cpu, uint16_t address, unsigned index,
	unsigned *cycles, bool read_penalty)
{
	if (read_penalty)
		*cycles += !(cpu->p & X) || ((address & 0xffu) + index > 0xffu);
	return (bank(cpu->dbr) + address + index) & ADDRESS_MASK;
}

INLINE uint32_t effective_address(struct bus *bus, struct iigs_cpu *cpu, enum mode mode,
	unsigned *cycles, bool read_penalty)
{
	unsigned offset;
	uint16_t pointer;

	switch (mode) {
	case DP: case DPX: case DPY: case DPI: case DPIX: case DPIY: case DPL: case DPLY:
		*cycles += (uint8_t)cpu->d != 0;
		offset = fetch_byte(bus, cpu);
		switch (mode) {
		case DP: return direct(cpu, offset, false);
		case DPX: return direct(cpu, offset + cpu->x, true);
		case DPY: return direct(cpu, offset + cpu->y, true);
		case DPI: return bank(cpu->dbr) | direct_pointer(bus, cpu, offset);
		case DPIX: return bank(cpu->dbr) | direct_pointer(bus, cpu, offset + cpu->x);
		case DPIY:
			pointer = direct_pointer(bus, cpu, offset);
			return add_index(cpu, pointer, cpu->y, cycles, read_penalty);
		case DPL: return long_pointer(bus, direct(cpu, offset, false));
		case DPLY:
			return (long_pointer(bus, direct(cpu, offset, false)) + cpu->y) & ADDRESS_MASK;
		default: break;
		}
		break;
	case SR:
		return (uint16_t)(cpu->s + fetch_byte(bus, cpu));
	case SRIY:
		pointer = (uint16_t)(cpu->s + fetch_byte(bus, cpu));
		pointer = read_word(bus, pointer, (uint16_t)(pointer + 1));
		return add_index(cpu, pointer, cpu->y, cycles, false);
	case ABS:
		return bank(cpu->dbr) | fetch_word(bus, cpu);
	case ABSX: case ABSY:
		pointer = fetch_word(bus, cpu);
		return add_index(cpu, pointer, mode == ABSX ? cpu->x : cpu->y, cycles, read_penalty);
	case LONG:
		return fetch_long(bus, cpu);
	case LONGX:
		return (fetch_long(bus, cpu) + cpu->x) & ADDRESS_MASK;
	case ACC: case IMM:
		break;
	}
	__builtin_unreachable();
}

INLINE uint32_t next_data_byte(uint32_t address, enum mode mode)
{
	switch (mode) {
	case DP: case DPX: case DPY: case SR:
		return (uint16_t)(address + 1);
	default:
		return (address + 1) & ADDRESS_MASK;
	}
}

// W65C816S, ADC and SBC. A corrected lower digit feeds the next digit.
static unsigned decimal_alu(unsigned a, unsigned b, unsigned sign, bool carry, bool subtract,
	unsigned *flags)
{
	unsigned result = 0;
	unsigned digit_carry = carry;
	for (unsigned shift = 0; shift < (sign == 0x80u ? 8u : 16u); shift += 4) {
		int digit = (int)(((a >> shift) & 15u) + ((b >> shift) & 15u) + digit_carry);
		if ((sign >> shift) == 8u && (~(a ^ b) & (a ^ ((unsigned)digit << shift)) & sign))
			*flags |= V;
		if (subtract) {
			digit_carry = digit >= 16;
			if (!digit_carry)
				digit -= 6;
		} else {
			if (digit > 9)
				digit += 6;
			digit_carry = digit >= 16;
		}
		result |= ((unsigned)digit & 15u) << shift;
	}
	*flags |= digit_carry;
	return result;
}

INLINE unsigned add_subtract(struct iigs_cpu *cpu, unsigned a, unsigned b,
	unsigned mask, unsigned sign, bool subtract)
{
	if (subtract)
		b ^= mask;
	unsigned flags = 0;
	unsigned result;
	if (__builtin_expect(cpu->p & D, 0)) {
		result = decimal_alu(a, b, sign, cpu->p & C, subtract, &flags);
	} else {
		result = a + b + (cpu->p & C);
		flags = (result > mask ? C : 0) | (~(a ^ b) & (a ^ result) & sign ? V : 0);
		result &= mask;
	}
	cpu->p = (uint8_t)((cpu->p & ~(unsigned)(C | V)) | flags);
	return result;
}

INLINE unsigned data_instruction(struct bus *bus, struct iigs_cpu *cpu,
	enum operation operation, enum mode mode, unsigned cycles)
{
	const bool index_width = operation == LDX || operation == LDY || operation == STX ||
		operation == STY || operation == CPX || operation == CPY;
	const bool byte = (cpu->p & (index_width ? X : M)) != 0;
	const unsigned mask = byte ? 0xffu : 0xffffu;
	const unsigned sign = byte ? 0x80u : 0x8000u;
	const bool store = operation == STA || operation == STX || operation == STY ||
		operation == STZ;
	const bool modify = operation == ASL || operation == ROL || operation == LSR ||
		operation == ROR || operation == INC || operation == DEC ||
		operation == TSB || operation == TRB;
	uint32_t address = 0;
	unsigned operand = 0;
	unsigned result = 0;
	unsigned a = cpu->a & mask;

	if (mode == ACC) {
		operand = a;
	} else {
		cycles += byte ? 0u : (modify ? 2u : 1u);
		if (mode == IMM) {
			operand = byte ? fetch_byte(bus, cpu) : fetch_word(bus, cpu);
		} else {
			address = effective_address(bus, cpu, mode, &cycles, !store && !modify);
			if (!store)
				operand = byte ? read_byte(bus, address) :
					read_word(bus, address, next_data_byte(address, mode));
		}
	}

	switch (operation) {
	case ORA: result = a | operand; break;
	case AND: result = a & operand; break;
	case EOR: result = a ^ operand; break;
	case ADC: case SBC:
		result = add_subtract(cpu, a, operand, mask, sign, operation == SBC);
		break;
	case CMP: case CPX: case CPY: {
		unsigned reg = operation == CMP ? a : (operation == CPX ? cpu->x : cpu->y);
		reg &= mask;
		set_carry(cpu, reg >= operand);
		set_nz(cpu, (reg - operand) & mask, sign);
		return cycles;
	}
	case BIT: case TSB: case TRB:
		cpu->p = (uint8_t)((cpu->p & ~Z) | ((a & operand) == 0 ? Z : 0));
		if (operation == BIT) {
			if (mode != IMM)
				cpu->p = (uint8_t)((cpu->p & ~(unsigned)(N | V)) | ((operand >> (byte ? 0u : 8u)) & (N | V)));
			return cycles;
		}
		result = operation == TSB ? operand | a : operand & ~a;
		break;
	case LDA: case LDX: case LDY: result = operand; break;
	case STA: result = a; break;
	case STX: result = cpu->x & mask; break;
	case STY: result = cpu->y & mask; break;
	case STZ: result = 0; break;
	case ASL: case ROL:
		result = ((operand << 1) | (operation == ROL ? cpu->p & C : 0u)) & mask;
		set_carry(cpu, operand & sign);
		break;
	case LSR: case ROR:
		result = (operand >> 1) | ((operation == ROR && (cpu->p & C)) ? sign : 0u);
		set_carry(cpu, operand & 1);
		break;
	case INC: result = (operand + 1) & mask; break;
	case DEC: result = (operand - 1) & mask; break;
	}

	if (!store && operation != TSB && operation != TRB)
		set_nz(cpu, result, sign);
	if (mode == ACC || (!store && !modify && operation != LDX && operation != LDY))
		store_a(cpu, result, mask);
	else if (operation == LDX)
		cpu->x = (uint16_t)result;
	else if (operation == LDY)
		cpu->y = (uint16_t)result;
	else if (byte) {
		// W65C816S, Bus Timing. Emulation RMW writes the original byte first.
		if (modify && cpu->e)
			write_byte(bus, address, (uint8_t)operand);
		write_byte(bus, address, (uint8_t)result);
	} else {
		write_word(bus, address, next_data_byte(address, mode), (uint16_t)result, modify);
	}
	return cycles;
}

// W65C816S, Stack Pointer. Page 1 wrapping applies to legacy stack operations.
INLINE void push_byte(struct bus *bus, struct iigs_cpu *cpu, unsigned value, bool wrap)
{
	write_byte(bus, cpu->s, (uint8_t)value);
	cpu->s--;
	if (wrap && cpu->e)
		cpu->s = stack_page(cpu->s);
}

INLINE uint8_t pull_byte(struct bus *bus, struct iigs_cpu *cpu, bool wrap)
{
	cpu->s++;
	if (wrap && cpu->e)
		cpu->s = stack_page(cpu->s);
	return read_byte(bus, cpu->s);
}

INLINE void push_word(struct bus *bus, struct iigs_cpu *cpu, uint16_t value, bool wrap)
{
	push_byte(bus, cpu, value >> 8, wrap);
	push_byte(bus, cpu, value, wrap);
}

INLINE uint16_t pull_word(struct bus *bus, struct iigs_cpu *cpu, bool wrap)
{
	unsigned low = pull_byte(bus, cpu, wrap);
	return (uint16_t)(low | (unsigned)pull_byte(bus, cpu, wrap) << 8);
}

INLINE unsigned branch(struct bus *bus, struct iigs_cpu *cpu, bool take)
{
	int offset = (int8_t)fetch_byte(bus, cpu);
	if (!take)
		return 2;
	uint16_t old_pc = cpu->pc;
	cpu->pc = (uint16_t)(old_pc + offset);
	return cpu->e && ((old_pc ^ cpu->pc) & 0xff00) ? 4u : 3u;
}

enum interrupt { INT_BRK, INT_COP, INT_IRQ, INT_NMI };

// W65C816S, Hardware Vectoring and Interrupt Sequence.
// Apple IIgs Technical Note #1, Coping With /NMI, describes the emulation frame.
INLINE unsigned interrupt(struct bus *bus, struct iigs_cpu *cpu, enum interrupt kind)
{
	static const uint16_t vectors[2][4] = {
		{0xffe6, 0xffe4, 0xffee, 0xffea},
		{0xfffe, 0xfff4, 0xfffe, 0xfffa},
	};
	uint32_t vector = vectors[cpu->e][kind];
	uint8_t status = cpu->p;

	if (!cpu->e)
		push_byte(bus, cpu, cpu->pbr, true);
	else if (kind == INT_IRQ || kind == INT_NMI)
		status = (uint8_t)(status & ~X);
	push_word(bus, cpu, cpu->pc, true);
	push_byte(bus, cpu, status, true);
	cpu->p = (uint8_t)((cpu->p & ~D) | I);
	cpu->pbr = 0;
	cpu->pc = read_word(bus, vector, vector + 1);
	return cpu->e ? 7u : 8u;
}

INLINE unsigned block_move(struct bus *bus, struct iigs_cpu *cpu, bool backward)
{
	uint16_t banks = fetch_word(bus, cpu);
	uint8_t dst = (uint8_t)banks;
	uint32_t src = bank((uint8_t)(banks >> 8));
	write_byte(bus, bank(dst) | cpu->y, read_byte(bus, src | cpu->x));
	cpu->dbr = dst;

	int delta = backward ? -1 : 1;
	uint16_t mask = cpu->p & X ? 0xff : 0xffff;
	cpu->x = (uint16_t)((cpu->x + delta) & mask);
	cpu->y = (uint16_t)((cpu->y + delta) & mask);
	cpu->a--;
	// W65C816S, MVN and MVP. A pending byte restarts at the opcode after RTI.
	if (cpu->a != 0xffffu)
		cpu->pc = (uint16_t)(cpu->pc - 3);
	return 7;
}

INLINE void transfer_index(struct iigs_cpu *cpu, uint16_t *target, uint16_t value)
{
	bool byte = (cpu->p & X) != 0;
	*target = byte ? (uint8_t)value : value;
	set_nz(cpu, *target, byte ? 0x80u : 0x8000u);
}

INLINE void transfer_a(struct iigs_cpu *cpu, uint16_t value)
{
	bool byte = (cpu->p & M) != 0;
	unsigned mask = byte ? 0xffu : 0xffffu;
	store_a(cpu, value & mask, mask);
	set_nz(cpu, value & mask, byte ? 0x80u : 0x8000u);
}

INLINE unsigned push_register(struct bus *bus, struct iigs_cpu *cpu, uint16_t value,
	unsigned width_flag)
{
	if (cpu->p & width_flag) {
		push_byte(bus, cpu, value, true);
		return 3;
	}
	push_word(bus, cpu, value, true);
	return 4;
}

INLINE unsigned pull_register(struct bus *bus, struct iigs_cpu *cpu, uint16_t *reg,
	unsigned width_flag)
{
	if (cpu->p & width_flag) {
		unsigned value = pull_byte(bus, cpu, true);
		if (width_flag == M)
			store_a(cpu, value, 0xffu);
		else
			*reg = (uint16_t)value;
		set_nz(cpu, value, 0x80);
		return 4;
	}
	*reg = pull_word(bus, cpu, true);
	set_nz(cpu, *reg, 0x8000);
	return 5;
}

enum special {
	BRK, COP, PHP, PHD, TCS, JSR, JSL, PLP, PLD, TSC, RTI, WDM, MVP, PHA, PHK,
	JMP, MVN, PHY, TCD, JML, RTS, PER, PLA, RTL, JMP_IND, PLY, TDC, JMP_INDX,
	BRA, BRL, DEY, TXA, PHB, TYA, TXS, TXY, TAY, TAX, PLB, TSX, TYX, REP, INY,
	DEX, WAI, PEI, PHX, STP, JML_IND, SEP, INX, NOP, XBA, PEA, PLX, XCE, JSR_INDX
};

INLINE unsigned special_instruction(struct bus *bus, struct iigs_cpu *cpu, enum special op)
{
	uint16_t value;
	uint32_t address;
	uint32_t base;
	uint8_t byte;

	switch (op) {
	case BRK: case COP:
		(void)fetch_byte(bus, cpu);
		return interrupt(bus, cpu, op == BRK ? INT_BRK : INT_COP);
	case PHP:
		push_byte(bus, cpu, cpu->p, true);
		return 3;
	case PHD:
		push_word(bus, cpu, cpu->d, false);
		return 4;
	case TCS: cpu->s = cpu->a; return 2;
	case JSR:
		value = fetch_word(bus, cpu);
		push_word(bus, cpu, (uint16_t)(cpu->pc - 1), true);
		cpu->pc = value;
		return 6;
	case JSL:
		value = fetch_word(bus, cpu);
		push_byte(bus, cpu, cpu->pbr, false);
		address = cpu->pc;
		byte = fetch_byte(bus, cpu);
		push_word(bus, cpu, (uint16_t)address, false);
		cpu->pbr = byte;
		cpu->pc = value;
		return 8;
	case PLP:
		set_status(cpu, pull_byte(bus, cpu, true));
		return 4;
	case PLD:
		cpu->d = pull_word(bus, cpu, false);
		set_nz(cpu, cpu->d, 0x8000);
		return 5;
	case TSC:
		cpu->a = cpu->s;
		set_nz(cpu, cpu->a, 0x8000);
		return 2;
	case RTI:
		set_status(cpu, pull_byte(bus, cpu, true));
		cpu->pc = pull_word(bus, cpu, true);
		if (!cpu->e)
			cpu->pbr = pull_byte(bus, cpu, true);
		return cpu->e ? 6u : 7u;
	case WDM:
		(void)fetch_byte(bus, cpu);
		return 2;
	case MVP: case MVN:
		return block_move(bus, cpu, op == MVP);
	case PHA: return push_register(bus, cpu, cpu->a, M);
	case PHK:
		push_byte(bus, cpu, cpu->pbr, false);
		return 3;
	case JMP: cpu->pc = fetch_word(bus, cpu); return 3;
	case PHY: return push_register(bus, cpu, cpu->y, X);
	case TCD:
		cpu->d = cpu->a;
		set_nz(cpu, cpu->d, 0x8000);
		return 2;
	case JML: case JML_IND:
		address = op == JML ? fetch_long(bus, cpu) : long_pointer(bus, fetch_word(bus, cpu));
		cpu->pc = (uint16_t)address;
		cpu->pbr = (uint8_t)(address >> 16);
		return op == JML ? 4u : 6u;
	case RTS:
		cpu->pc = (uint16_t)(pull_word(bus, cpu, true) + 1);
		return 6;
	case PER: case BRL:
		value = fetch_word(bus, cpu);
		value = (uint16_t)(cpu->pc + value);
		if (op == BRL) {
			cpu->pc = value;
			return 4;
		}
		push_word(bus, cpu, value, false);
		return 6;
	case PLA: return pull_register(bus, cpu, &cpu->a, M);
	case RTL:
		cpu->pc = (uint16_t)(pull_word(bus, cpu, false) + 1);
		cpu->pbr = pull_byte(bus, cpu, false);
		return 6;
	case JMP_IND:
		value = fetch_word(bus, cpu);
		cpu->pc = read_word(bus, value, (uint16_t)(value + 1));
		return 5;
	case PLY: return pull_register(bus, cpu, &cpu->y, X);
	case TDC:
		cpu->a = cpu->d;
		set_nz(cpu, cpu->a, 0x8000);
		return 2;
	case JMP_INDX: case JSR_INDX:
		if (op == JSR_INDX) {
			value = fetch_byte(bus, cpu);
			push_word(bus, cpu, cpu->pc, false);
			value |= (uint16_t)((unsigned)fetch_byte(bus, cpu) << 8);
		} else {
			value = fetch_word(bus, cpu);
		}
		value = (uint16_t)(value + cpu->x);
		base = bank(cpu->pbr);
		cpu->pc = read_word(bus, base | value, base | (uint16_t)(value + 1));
		return op == JSR_INDX ? 8u : 6u;
	case BRA: return branch(bus, cpu, true);
	case DEY: transfer_index(cpu, &cpu->y, (uint16_t)(cpu->y - 1)); return 2;
	case TXA: transfer_a(cpu, cpu->x); return 2;
	case PHB:
		push_byte(bus, cpu, cpu->dbr, false);
		return 3;
	case TYA: transfer_a(cpu, cpu->y); return 2;
	case TXS: cpu->s = cpu->x; return 2;
	case TXY: transfer_index(cpu, &cpu->y, cpu->x); return 2;
	case TAY: transfer_index(cpu, &cpu->y, cpu->a); return 2;
	case TAX: transfer_index(cpu, &cpu->x, cpu->a); return 2;
	case PLB:
		cpu->dbr = pull_byte(bus, cpu, false);
		set_nz(cpu, cpu->dbr, 0x80);
		return 4;
	case TSX: transfer_index(cpu, &cpu->x, cpu->s); return 2;
	case TYX: transfer_index(cpu, &cpu->x, cpu->y); return 2;
	case REP: case SEP:
		byte = fetch_byte(bus, cpu);
		set_status(cpu, (uint8_t)(op == REP ? cpu->p & ~byte : cpu->p | byte));
		return 3;
	case INY: transfer_index(cpu, &cpu->y, (uint16_t)(cpu->y + 1)); return 2;
	case DEX: transfer_index(cpu, &cpu->x, (uint16_t)(cpu->x - 1)); return 2;
	// SingleStepTests CB and DB include the first idle cycle of WAI and STP.
	case WAI: return 4 | CPU_WAITING;
	case STP: return 4 | CPU_STOPPED;
	case PEI:
		byte = fetch_byte(bus, cpu);
		value = direct(cpu, byte, false);
		push_word(bus, cpu, read_word(bus, value, (uint16_t)(value + 1)), false);
		return (uint8_t)cpu->d ? 7u : 6u;
	case PHX: return push_register(bus, cpu, cpu->x, X);
	case INX: transfer_index(cpu, &cpu->x, (uint16_t)(cpu->x + 1)); return 2;
	case NOP: return 2;
	case XBA:
		cpu->a = (uint16_t)((cpu->a >> 8) | (cpu->a << 8));
		set_nz(cpu, (uint8_t)cpu->a, 0x80);
		return 3;
	case PEA:
		value = fetch_word(bus, cpu);
		push_word(bus, cpu, value, false);
		return 5;
	case PLX: return pull_register(bus, cpu, &cpu->x, X);
	case XCE: {
		// Apple IIgs Technical Note #90, Emulation Mode Has 65816 Features.
		// Emulation still supports program banks beyond bank zero.
		bool carry = (cpu->p & C) != 0;
		set_carry(cpu, cpu->e);
		cpu->e = carry;
		set_status(cpu, cpu->p);
		return 2;
	}
	}
	__builtin_unreachable();
}

INLINE unsigned execute(struct bus *bus, struct iigs_cpu *cpu, uint8_t opcode)
{
	switch (opcode) {
#define A(code, op, mode, cycles) case 0x##code: return data_instruction(bus, cpu, op, mode, cycles);
#define S(code, op) case 0x##code: return special_instruction(bus, cpu, op);
#define B(code, flag, set) case 0x##code: return branch(bus, cpu, ((cpu->p & flag) != 0) == set);
#define F(code, flag, set) case 0x##code: cpu->p = (uint8_t)(set ? cpu->p | flag : cpu->p & ~flag); return 2;
#include "iigs_cpu_opcodes.inc"
#undef F
#undef B
#undef S
#undef A
	}
	__builtin_unreachable();
}

static enum iigs_stop run(struct bus *bus, uint64_t remaining)
{
	struct iigs_cpu *cpu = bus->cpu;
	struct iigs_memory *memory = bus->memory;

	if (cpu->fault_address & CPU_STOPPED)
		return IIGS_STOP_STP;
	if (cpu->fault_address & CPU_RESET_FAULT) {
		cpu->fault_address &= ADDRESS_MASK;
		return IIGS_STOP_FAULT;
	}
	if ((cpu->fault_address & CPU_WAITING) && !cpu->irq && !cpu->nmi)
		return IIGS_STOP_WAI;

	while (remaining) {
		uint32_t address = bank(cpu->pbr) | cpu->pc;
		unsigned spent;
		memcpy(bus->registers, cpu, REGISTER_BYTES);
		if (__builtin_expect(cpu->nmi || (cpu->irq && !(cpu->p & I)), 0)) {
			bool nmi = cpu->nmi;
			if (cpu->e) {
				cpu->s = stack_page(cpu->s);
				set_status(cpu, cpu->p);
			}
			bus->taking_nmi = nmi;
			if (nmi)
				cpu->nmi = false;
			spent = interrupt(bus, cpu, nmi ? INT_NMI : INT_IRQ);
			bus->taking_nmi = false;
			cpu->fault_address = 0;
		} else {
			uint8_t page = memory->page[address >> 8];
			uint8_t opcode;
			if (__builtin_expect(page & (IIGS_PAGE_TRAP | IIGS_PAGE_UNMAPPED | IIGS_PAGE_IO), 0)) {
				if ((page & (IIGS_PAGE_TRAP | IIGS_PAGE_UNMAPPED)) == IIGS_PAGE_TRAP) {
					uint64_t before = cpu->cycles;
					if (!cpu->trap || !cpu->trap(cpu->context, cpu))
						return IIGS_STOP_TRAP;
					if (cpu->fault_address & IIGS_CPU_TRAP_YIELD) {
						cpu->fault_address &= ~IIGS_CPU_TRAP_YIELD;
						return IIGS_STOP_BUDGET;
					}
					// GUESS: Bound trap chains by budget without adding CPU cycles, but count those that the trap has added.
					uint64_t taken = cpu->cycles - before;
					if (remaining - 1 <= taken)
						return IIGS_STOP_BUDGET;
					remaining -= taken + 1;
					continue;
				}
				opcode = read_mapped(bus, address, page);
			} else {
				opcode = memory->ram[address];
			}
			cpu->pc++;
			if (cpu->e) {
				cpu->s = stack_page(cpu->s);
				set_status(cpu, cpu->p);
			}
			spent = execute(bus, cpu, opcode);
			if (cpu->e)
				cpu->s = stack_page(cpu->s);
		}

		cpu->cycles += spent & ADDRESS_MASK;
		if (__builtin_expect(spent & CPU_STOPPED, 0)) {
			cpu->fault_address = CPU_STOPPED;
			return IIGS_STOP_STP;
		}
		if (__builtin_expect(spent & CPU_WAITING, 0) && !cpu->irq && !cpu->nmi) {
			cpu->fault_address = CPU_WAITING;
			return IIGS_STOP_WAI;
		}
		// GUESS: Finish the instruction or block-move byte that has already started.
		if (remaining <= (spent & ADDRESS_MASK))
			break;
		remaining -= spent & ADDRESS_MASK;
	}
	return IIGS_STOP_BUDGET;
}

static enum iigs_stop run_guarded(struct bus *bus, uint64_t cycles)
{
	if (setjmp(bus->fault)) {
		memcpy(bus->cpu, bus->registers, REGISTER_BYTES);
		bus->cpu->nmi |= bus->taking_nmi;
		return IIGS_STOP_FAULT;
	}
	return run(bus, cycles);
}

enum iigs_stop iigs_cpu_run(struct iigs_cpu *cpu, uint64_t cycles)
{
	if (!cpu->memory || !cpu->memory->ram) {
		cpu->fault_address = cpu->fault_address & CPU_RESET_FAULT ?
			cpu->fault_address & ADDRESS_MASK : bank(cpu->pbr) | cpu->pc;
		return IIGS_STOP_FAULT;
	}
	if ((cpu->fault_address & CPU_WAITING) && (cpu->irq || cpu->nmi) && cycles)
		cpu->fault_address = 0;
	struct bus bus = {.cpu = cpu, .memory = cpu->memory};
	return run_guarded(&bus, cycles);
}

static void reset_vector(struct bus *bus)
{
	if (setjmp(bus->fault)) {
		// GUESS: Reset has no status return. Report a vector fault on the next run.
		bus->cpu->fault_address |= CPU_RESET_FAULT;
		return;
	}
	bus->cpu->pc = read_word(bus, 0xfffc, 0xfffd);
}

void iigs_cpu_reset(struct iigs_cpu *cpu, struct iigs_memory *memory)
{
	// W65C816S, Reset.
	// GUESS: Start CPU cycle accounting at the reset vector.
	*cpu = (struct iigs_cpu){.s = 0x1ff, .p = M | X | I, .e = true, .memory = memory};
	if (!memory || !memory->ram) {
		cpu->fault_address = CPU_RESET_FAULT | 0xfffcu;
		return;
	}
	struct bus bus = {.cpu = cpu, .memory = memory};
	reset_vector(&bus);
}
