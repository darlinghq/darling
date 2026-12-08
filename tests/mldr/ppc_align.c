// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of misaligned accesses of PowerPC programs (emu/ppc/emu_ppc_align.c): a guest program in low memory,
// run by the backend (libdarling-ppc.so), loads and stores floating-point registers and multiple words at addresses
// that are not word-aligned. The backend raises the alignment exception, and the access completes as on Mac OS X,
// where the kernel carried such accesses out for the program. lwarx at a misaligned address stays an alignment fault,
// and a misaligned access of memory that is not there is an invalid access. The single-precision conversions are
// checked against the host's, and the denormal and NaN cases against the PowerPC architecture (Book I, the
// floating-point load and store instructions).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "emu/ppc/emu_ppc.h"
#include "emu/ppc/emu_ppc_backend.h"

void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);

#define CODE 0x30000000u
#define DATA 0x30001000u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// mldr's guest memory access (emu_bridge.c), for the guest page of this test
static int in_guest(const void* guest, size_t len)
{
	const uintptr_t at = (uintptr_t) guest;
	return at >= CODE && at + len <= DATA + 4096;
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len)
{
	if (!in_guest(guest, len))
		return -1;
	memcpy(dst, guest, len);
	return 0;
}

int emu_copy_to_guest(void* guest, const void* src, size_t len)
{
	if (!in_guest(guest, len))
		return -1;
	memcpy(guest, src, len);
	return 0;
}

#define D_FORM(op, rt, ra, d) (((op) << 26) | ((rt) << 21) | ((ra) << 16) | ((uint16_t) (d)))
#define X_FORM(xo, rt, ra, rb) ((31u << 26) | ((rt) << 21) | ((ra) << 16) | ((rb) << 11) | ((xo) << 1))
#define LFS(frt, d, ra) D_FORM(48u, frt, ra, d)
#define LFSU(frt, d, ra) D_FORM(49u, frt, ra, d)
#define LFD(frt, d, ra) D_FORM(50u, frt, ra, d)
#define STFS(frs, d, ra) D_FORM(52u, frs, ra, d)
#define STFD(frs, d, ra) D_FORM(54u, frs, ra, d)
#define STFDU(frs, d, ra) D_FORM(55u, frs, ra, d)
#define LMW(rt, d, ra) D_FORM(46u, rt, ra, d)
#define STMW(rs, d, ra) D_FORM(47u, rs, ra, d)
#define LFSUX(frt, ra, rb) X_FORM(567u, frt, ra, rb)
#define LFDX(frt, ra, rb) X_FORM(599u, frt, ra, rb)
#define STFSX(frs, ra, rb) X_FORM(663u, frs, ra, rb)
#define STFIWX(frs, ra, rb) X_FORM(983u, frs, ra, rb)
#define LWARX(rt, ra, rb) X_FORM(20u, rt, ra, rb)
#define SC1 0x44000022u

static uint8_t* data;
static enum emu_ppc_align_result last_result;
static int alignment_exceptions;
static uint32_t fault_address;

static enum emu_ppc_next on_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	(void) cpu;
	(void) inst;
	return EMU_PPC_STOP;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	(void) cause;
	(void) address;
	if (kind != EMU_PPC_EXCEPTION_ALIGNMENT)
	{
		last_result = -1;
		return EMU_PPC_STOP;
	}
	alignment_exceptions++;
	last_result = emu_ppc_emulate_misaligned(cpu, &fault_address);
	return last_result == EMU_PPC_ALIGN_DONE ? EMU_PPC_CONTINUE : EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0;
}

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base };

// Runs the instructions with r3 = DATA, followed by an sc that stops the program (with the pc after it)
static void run(const uint32_t* insns, size_t n, struct emu_ppc_cpu* cpu)
{
	uint32_t* code = (uint32_t*) (uintptr_t) CODE;
	for (size_t i = 0; i < n; i++)
		code[i] = __builtin_bswap32(insns[i]);
	code[n] = __builtin_bswap32(SC1);
	cpu->pc = CODE;
	cpu->gpr[3] = DATA;
	alignment_exceptions = 0;
	last_result = EMU_PPC_ALIGN_DONE;
	darling_ppc_run(cpu, &ops);
}

static void put_be32(uint32_t offset, uint32_t v)
{
	data[offset] = v >> 24;
	data[offset + 1] = v >> 16;
	data[offset + 2] = v >> 8;
	data[offset + 3] = v;
}

static uint32_t get_be32(uint32_t offset)
{
	return ((uint32_t) data[offset] << 24) | ((uint32_t) data[offset + 1] << 16) | ((uint32_t) data[offset + 2] << 8)
		| data[offset + 3];
}

static uint64_t double_bits(double d)
{
	uint64_t bits;
	memcpy(&bits, &d, sizeof(bits));
	return bits;
}

static void conversions(void)
{
	int same = 1;
	// every 4099th word, then the host's conversion of the non-NaN ones (a signalling NaN would be made quiet by it)
	for (uint64_t w = 0; w <= 0xffffffffu; w += 4099)
	{
		float f;
		uint32_t word = (uint32_t) w;
		memcpy(&f, &word, sizeof(f));
		if (isnan(f))
			continue;
		const uint64_t bits = emu_ppc_single_to_double(word);
		if (bits != double_bits((double) f) || emu_ppc_double_to_single(bits) != word)
		{
			printf("  word 0x%08x: 0x%016llx, back 0x%08x\n", word, (unsigned long long) bits,
				emu_ppc_double_to_single(bits));
			same = 0;
			break;
		}
	}
	check(same, "load single and store single agree with the host's conversions, denormals and zeros included");
	check(emu_ppc_single_to_double(0x00000001u) == 0x36a0000000000000ull,
		"the smallest single denormal loads as 2^-149");
	check(emu_ppc_double_to_single(0x36a0000000000000ull) == 0x00000001u, "and stores as the smallest denormal");
	check(emu_ppc_single_to_double(0x7f800001u) == 0x7ff0000020000000ull
		&& emu_ppc_double_to_single(0x7ff0000020000000ull) == 0x7f800001u,
		"a signalling NaN is loaded and stored as it is");
	check(emu_ppc_double_to_single(double_bits(1.0 + 0x1p-30)) == 0x3f800000u,
		"store single does not round: the bits below the single fraction go");
}

int main(void)
{
	uint8_t* page = mmap((void*) (uintptr_t) CODE, 8192, PROT_READ | PROT_WRITE | PROT_EXEC,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (page != (void*) (uintptr_t) CODE)
	{
		printf("FAIL: cannot map the guest's memory at 0x%x\n", CODE);
		return 1;
	}
	data = page + (DATA - CODE);
	struct emu_ppc_cpu cpu;

	conversions();

	// floating-point loads at 2-byte-aligned addresses
	memset(&cpu, 0, sizeof(cpu));
	put_be32(2, 0x3fc00000u);         // 1.5f
	put_be32(6, 0x400921fbu);         // pi
	put_be32(10, 0x54442d18u);
	const uint32_t loads[] = { LFS(1, 2, 3), LFD(2, 6, 3) };
	run(loads, 2, &cpu);
	check(alignment_exceptions == 2 && last_result == EMU_PPC_ALIGN_DONE && cpu.pc == CODE + 12,
		"lfs and lfd at misaligned addresses complete, and the program goes on");
	check(cpu.fpr[1] == double_bits(1.5) && cpu.fpr[2] == double_bits(3.141592653589793),
		"lfs and lfd load the values");

	// stores, with an update form and the X forms
	cpu.gpr[4] = DATA + 0x80;
	cpu.gpr[5] = 0x26;
	cpu.gpr[6] = 0x31;
	const uint32_t stores[] = { STFS(1, 0x22, 3), STFDU(2, 0x2a, 4), STFSX(2, 3, 5), STFIWX(2, 3, 6) };
	run(stores, 4, &cpu);
	check(alignment_exceptions == 4 && cpu.pc == CODE + 20, "stfs, stfdu, stfsx and stfiwx complete");
	check(get_be32(0x22) == 0x3fc00000u, "stfs stores the single");
	check(get_be32(0xaa) == 0x400921fbu && get_be32(0xae) == 0x54442d18u && cpu.gpr[4] == DATA + 0xaa,
		"stfdu stores the double and updates its base register");
	check(get_be32(0x26) == 0x40490fdau, "stfsx stores the double register as a single");
	check(get_be32(0x31) == 0x54442d18u, "stfiwx stores the low word of the register");

	// the indexed loads, one of them with update
	cpu.gpr[4] = DATA;
	cpu.gpr[5] = 0x22;
	const uint32_t xloads[] = { LFSUX(3, 4, 5), LFDX(4, 3, 6) };
	put_be32(0x31, 0x3ff00000u);
	put_be32(0x35, 0x00000000u);
	run(xloads, 2, &cpu);
	check(cpu.fpr[3] == double_bits(1.5) && cpu.gpr[4] == DATA + 0x22 && cpu.fpr[4] == double_bits(1.0),
		"lfsux and lfdx load, lfsux updates its base register");

	// lmw and stmw
	for (uint32_t i = 0; i < 5; i++)
		put_be32(0x41 + 4 * i, 0x11111111u * (i + 1));
	const uint32_t multiple[] = { LMW(27, 0x41, 3), STMW(27, 0x63, 3) };
	run(multiple, 2, &cpu);
	check(cpu.gpr[27] == 0x11111111u && cpu.gpr[31] == 0x55555555u, "lmw loads the registers up to r31");
	check(get_be32(0x63) == 0x11111111u && get_be32(0x73) == 0x55555555u, "stmw stores them");

	// what is not done for the program
	cpu.gpr[7] = DATA + 2;
	const uint32_t reserve[] = { LWARX(9, 0, 7) };
	run(reserve, 1, &cpu);
	check(last_result == EMU_PPC_ALIGN_NOT_EMULATED && cpu.pc == CODE, "a misaligned lwarx stays an alignment fault");

	cpu.gpr[8] = 0x40000002u;
	const uint32_t outside[] = { LFS(5, 0, 8) };
	const uint64_t before = cpu.fpr[5];
	run(outside, 1, &cpu);
	check(last_result == EMU_PPC_ALIGN_FAULT && fault_address == 0x40000002u && cpu.fpr[5] == before && cpu.pc == CODE,
		"a misaligned load of memory that is not there is an invalid access at its address, with no change");

	munmap(page, 8192);
	return failures ? 1 : 0;
}
