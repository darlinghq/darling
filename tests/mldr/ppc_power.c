// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the POWER instructions of the PowerPC 601 (emu/ppc/emu_ppc_power.c): a guest program in low memory, run by the
// backend (libdarling-ppc.so), uses MQ (mfspr and mtspr of SPR 0), mul, div, divs, doz, abs and nabs. A processor without them raises
// the illegal-instruction exception, and the system carries the instruction out for the program (a QUIRK, see emu_ppc_power.c); the results
// are those of the PowerPC 601 RISC Microprocessor User's Manual ("POWER instructions"). The forms that are not carried out (OE = 1,
// a divide by zero, other POWER instructions) stay illegal instructions.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "emu/ppc/emu_ppc.h"
#include "emu/ppc/emu_ppc_backend.h"

void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);

#define CODE 0x30000000u

static int failures;
static int program_exceptions;
static struct emu_ppc_cpu last;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
	{
		printf("  (illegal-instruction exceptions %d, pc 0x%x, r3-r7 0x%x 0x%x 0x%x 0x%x 0x%x)\n", program_exceptions, last.pc, last.gpr[3],
			last.gpr[4], last.gpr[5], last.gpr[6], last.gpr[7]);
		failures++;
	}
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len)
{
	const uintptr_t at = (uintptr_t) guest;

	if (at < CODE || at + len > CODE + 4096)
		return -1;
	memcpy(dst, guest, len);
	return 0;
}

int emu_copy_to_guest(void* guest, const void* src, size_t len)
{
	const uintptr_t at = (uintptr_t) guest;

	if (at < CODE || at + len > CODE + 4096)
		return -1;
	memcpy(guest, src, len);
	return 0;
}

#define X_FORM(xo, rt, ra, rb) ((31u << 26) | ((rt) << 21) | ((ra) << 16) | ((rb) << 11) | ((xo) << 1))
#define MTMQ(rs) X_FORM(467u, rs, 0u, 0u)
#define MFMQ(rd) X_FORM(339u, rd, 0u, 0u)
#define MUL(rd, ra, rb) X_FORM(107u, rd, ra, rb)
#define DIV(rd, ra, rb) X_FORM(331u, rd, ra, rb)
#define DIVS(rd, ra, rb) X_FORM(363u, rd, ra, rb)
#define DOZ(rd, ra, rb) X_FORM(264u, rd, ra, rb)
#define ABS(rd, ra) X_FORM(360u, rd, ra, 0u)
#define NABS(rd, ra) X_FORM(488u, rd, ra, 0u)
#define OE 0x400u
#define RC 1u
#define SC1 0x44000022u

static enum emu_ppc_next on_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	(void) cpu;
	(void) inst;
	return EMU_PPC_STOP;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause, uint32_t address)
{
	(void) address;
	if (kind != EMU_PPC_EXCEPTION_PROGRAM || !(cause & (EMU_PPC_CAUSE_ILLEGAL | EMU_PPC_CAUSE_PRIVILEGED)))
		return EMU_PPC_STOP;
	program_exceptions++;
	return emu_ppc_emulate_power(cpu) == EMU_PPC_POWER_DONE ? EMU_PPC_CONTINUE : EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0;
}

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base };

// Runs the instructions, followed by an sc that stops the program (with the pc after it, unless an instruction was refused)
static void run(const uint32_t* insns, size_t n, struct emu_ppc_cpu* cpu)
{
	uint32_t* code = (uint32_t*) (uintptr_t) CODE;

	for (size_t i = 0; i < n; i++)
		code[i] = __builtin_bswap32(insns[i]);
	code[n] = __builtin_bswap32(SC1);
	cpu->pc = CODE;
	program_exceptions = 0;
	darling_ppc_run(cpu, &ops);
	last = *cpu;
}

int main(void)
{
	void* page = mmap((void*) (uintptr_t) CODE, 4096, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	struct emu_ppc_cpu cpu;

	if (page != (void*) (uintptr_t) CODE)
	{
		printf("FAIL: cannot map the guest's memory at 0x%x\n", CODE);
		return 1;
	}

	// the sequence of a 64-bit multiply-divide helper: MQ = r5, rD = (r4 : MQ) / r3, then the remainder from MQ
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = 7;
	cpu.gpr[4] = 1;                    // 0x1_00000005 / 7
	cpu.gpr[5] = 5;
	const uint32_t divide[] = { MTMQ(5), DIV(5, 4, 3), MFMQ(4) };
	run(divide, 3, &cpu);
	check(program_exceptions == 3 && cpu.pc == CODE + 16, "mtspr MQ, div and mfspr MQ are carried out and the program goes on");
	check(cpu.gpr[5] == (uint32_t) (0x100000005ll / 7) && cpu.gpr[4] == (uint32_t) (0x100000005ll % 7), "div gives the quotient in rD and the remainder in MQ");

	// a negative dividend: the quotient is truncated towards zero and the remainder has the dividend's sign
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = 7;
	cpu.gpr[4] = 0xffffffffu;          // -1 in the high word, MQ = 0xfffffff0: -16
	cpu.gpr[5] = 0xfffffff0u;
	const uint32_t negative[] = { MTMQ(5), DIV(6, 4, 3), MFMQ(7) };
	run(negative, 3, &cpu);
	check((int32_t) cpu.gpr[6] == -2 && (int32_t) cpu.gpr[7] == -2, "div of a negative dividend: -16 / 7 is -2 remainder -2");

	// divs, with the remainder in MQ
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = (uint32_t) -5;
	cpu.gpr[4] = 100;
	const uint32_t divs[] = { DIVS(5, 4, 3), MFMQ(6) };
	run(divs, 2, &cpu);
	check((int32_t) cpu.gpr[5] == -20 && cpu.gpr[6] == 0, "divs: 100 / -5 is -20 remainder 0");

	// mul: the high word in rD, the low word in MQ
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = 0x10000;
	cpu.gpr[4] = (uint32_t) -0x30000;
	const uint32_t mul[] = { MUL(5, 3, 4), MFMQ(6) };
	run(mul, 2, &cpu);
	check(cpu.gpr[5] == (uint32_t) ((int64_t) 0x10000 * -0x30000 >> 32) && cpu.gpr[6] == (uint32_t) ((int64_t) 0x10000 * -0x30000), "mul: the product in rD and MQ");

	// doz, abs, nabs and the record form
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = 10;
	cpu.gpr[4] = 25;
	cpu.gpr[5] = (uint32_t) -9;
	const uint32_t misc[] = { DOZ(6, 3, 4), DOZ(7, 4, 3), ABS(8, 5), NABS(9, 4), ABS(10, 5) | RC };
	run(misc, 5, &cpu);
	check(cpu.gpr[6] == 15 && cpu.gpr[7] == 0, "doz: rB - rA, or 0 when rB is not greater");
	check(cpu.gpr[8] == 9 && (int32_t) cpu.gpr[9] == -25, "abs and nabs");
	check(cpu.gpr[10] == 9 && (cpu.cr >> 28) == 4, "abs. sets CR0 (greater than zero)");

	// a divide that has no result: rD is 0 and the overflow is reported by the OE form (OV and SO of XER); without OE nothing is said
	memset(&cpu, 0, sizeof(cpu));
	cpu.gpr[3] = 0;
	cpu.gpr[4] = 9;
	cpu.gpr[5] = 77;
	const uint32_t zero[] = { DIVS(5, 4, 3) };
	run(zero, 1, &cpu);
	check(program_exceptions == 1 && cpu.pc == CODE + 8 && cpu.gpr[5] == 0 && cpu.xer == 0, "a divide by zero has no result and no signal");
	const uint32_t oe[] = { DIVS(6, 4, 3) | OE };
	cpu.gpr[3] = 0;
	run(oe, 1, &cpu);
	check(program_exceptions == 1 && (cpu.xer & 0xc0000000u) == 0xc0000000u, "divs with OE sets OV and SO for a divide by zero");
	const uint32_t oe_ok[] = { DIVS(7, 4, 4) | OE };
	run(oe_ok, 1, &cpu);
	check(cpu.gpr[7] == 1 && (cpu.xer & 0xc0000000u) == 0x80000000u, "and the next one clears OV, while SO stays");
	cpu.xer = 0;
	cpu.gpr[3] = 0x80000000u;
	const uint32_t abso[] = { ABS(8, 3) | OE };
	run(abso, 1, &cpu);
	check(cpu.gpr[8] == 0x80000000u && (cpu.xer & 0xc0000000u) == 0xc0000000u, "abso of the most negative number overflows");
	// what is not carried out stays an illegal instruction
	const uint32_t clcs[] = { X_FORM(531u, 5, 4, 0u) };
	run(clcs, 1, &cpu);
	check(program_exceptions == 1 && cpu.pc == CODE, "clcs is not carried out");

	printf(failures ? "FAILED: %d\n" : "PASSED\n", failures);
	return failures != 0;
}
