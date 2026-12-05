// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the PowerPC backend's interface (libdarling-ppc.so,
// emu/ppc/emu_ppc_backend.h): a guest program in low memory runs until a
// callback stops it; system calls hand over the registers and take changes
// back; "sc 1" and a plain sc are told apart by the instruction; a trap and an
// illegal instruction come back as program exceptions with their cause; the
// time base is the host's.
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "emu/ppc/emu_ppc_backend.h"

uint32_t darling_ppc_abi_version(void);
void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);

#define CODE 0x30000000u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static void put(uint32_t* at, const uint32_t* insns, size_t n)
{
	for (size_t i = 0; i < n; i++)
		at[i] = __builtin_bswap32(insns[i]);
}

#define LI(rd, v) (0x38000000u | ((rd) << 21) | ((uint16_t) (v)))
#define SC1 0x44000022u
#define SC0 0x44000002u
#define TRAP 0x7fe00008u   // tw 31,0,0
#define MFTB(rd) (0x7c0c42e6u | ((rd) << 21))

static int calls;
static uint32_t seen_inst[8], seen_r0[8], seen_r3[8], seen_r8[8], seen_pc[8];
static enum emu_ppc_exception seen_kind;
static uint32_t seen_cause, seen_exc_pc;

static enum emu_ppc_next on_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	seen_inst[calls] = inst;
	seen_r0[calls] = cpu->gpr[0];
	seen_r3[calls] = cpu->gpr[3];
	seen_r8[calls] = cpu->gpr[8];
	seen_pc[calls] = cpu->pc;
	calls++;
	if (cpu->gpr[0] == 252)
		return EMU_PPC_STOP;
	cpu->gpr[3] = 0x1234;   // the result
	return EMU_PPC_CONTINUE;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	(void) address;
	seen_kind = kind;
	seen_cause = cause;
	seen_exc_pc = cpu->pc;
	return EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0x0000000500000007ull;
}

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base };

static void run(uint32_t* code, const uint32_t* insns, size_t n, struct emu_ppc_cpu* cpu)
{
	put(code, insns, n);
	memset(cpu, 0, sizeof(*cpu));
	cpu->pc = CODE;
	calls = 0;
	seen_kind = 0;
	darling_ppc_run(cpu, &ops);
}

int main(void)
{
	check(darling_ppc_abi_version() == EMU_PPC_BACKEND_ABI_VERSION, "the backend's ABI version");

	uint32_t* code = mmap((void*) (uintptr_t) CODE, 4096, PROT_READ | PROT_WRITE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (code != (void*) (uintptr_t) CODE)
	{
		printf("FAIL: cannot map the guest's code at 0x%x\n", CODE);
		return 1;
	}

	struct emu_ppc_cpu cpu;
	const uint32_t syscalls[] = {
		LI(0, 4), LI(3, 1), LI(8, 99), SC1,
		0x7c641b78u,  // mr r4, r3: the result
		LI(0, 252), SC1,
	};
	run(code, syscalls, sizeof(syscalls) / 4, &cpu);
	check(calls == 2, "two system calls, the second one stopping the thread");
	check(seen_inst[0] == SC1 && seen_r0[0] == 4 && seen_r3[0] == 1 && seen_r8[0] == 99,
		"the instruction and the registers of the first call");
	check(seen_pc[0] == CODE + 16, "the pc of a system call is the instruction after it");
	check(cpu.gpr[4] == 0x1234, "the result in r3 reached the guest");
	check(cpu.pc == CODE + 7 * 4, "the registers at the stop");

	const uint32_t plain_sc[] = { LI(0, 252), SC0 };
	run(code, plain_sc, 2, &cpu);
	check(calls == 1 && ((seen_inst[0] >> 5) & 0x7f) == 0, "a plain sc is handed over with LEV 0");
	seen_inst[0] = 0;

	const uint32_t trap[] = { LI(3, 1), TRAP };
	run(code, trap, 2, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_TRAP) && seen_exc_pc == CODE + 4,
		"tw 31 is a trap at its own pc");

	const uint32_t illegal[] = { 0x00000000u };
	run(code, illegal, 1, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_ILLEGAL) && seen_exc_pc == CODE,
		"an illegal instruction");

	const uint32_t privileged[] = { 0x7c6000a6u };  // mfmsr r3
	run(code, privileged, 1, &cpu);
	check(seen_kind == EMU_PPC_EXCEPTION_PROGRAM && (seen_cause & EMU_PPC_CAUSE_PRIVILEGED),
		"a privileged instruction");

	const uint32_t tb[] = { MFTB(3), 0x7c8d42e6u /* mftbu r4 */, LI(0, 252), SC1 };
	run(code, tb, 4, &cpu);
	check(cpu.gpr[3] == 7 && cpu.gpr[4] == 5, "mftb and mftbu read the host's time base");

	munmap(code, 4096);
	return failures ? 1 : 0;
}
