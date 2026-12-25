// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the low-memory window of a classic process (emu/ppc/emu_ppc_lowmem.c): a guest program in memory,
// run by the backend (libdarling-ppc.so, the core that DARLING_PPC_CORE names), loads and stores at addresses below
// the first page, where a Linux process cannot map memory. The backend reports each access as an invalid data access,
// and the access completes against the backing store the process registered, as a classic program's access of the
// system's global variables does. Without a window (or outside it) the access stays an invalid access.
//
// The addresses used are the documented ones of Inside Macintosh: Memory (ApplLimit 0x130, ApplZone 0x2AA), Ticks
// 0x16A and Time 0x20C (Inside Macintosh: Operating System Utilities) and CurApName 0x910 (Inside Macintosh: Files).
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <time.h>
#include "emu/ppc/emu_ppc.h"
#include "emu/ppc/emu_ppc_backend.h"

void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);

#define CODE 0x30000000u
#define BACKING 0x30002000u
#define WINDOW 0x10000u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// mldr's guest memory access (emu_bridge.c), for the guest pages of this test
static int in_guest(const void* guest, size_t len)
{
	const uintptr_t at = (uintptr_t) guest;
	return at >= CODE && at + len <= BACKING + WINDOW;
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
#define LWZ(rt, d, ra) D_FORM(32u, rt, ra, d)
#define LBZ(rt, d, ra) D_FORM(34u, rt, ra, d)
#define STW(rs, d, ra) D_FORM(36u, rs, ra, d)
#define STB(rs, d, ra) D_FORM(38u, rs, ra, d)
#define LHZ(rt, d, ra) D_FORM(40u, rt, ra, d)
#define LHA(rt, d, ra) D_FORM(42u, rt, ra, d)
#define STH(rs, d, ra) D_FORM(44u, rs, ra, d)
#define LMW(rt, d, ra) D_FORM(46u, rt, ra, d)
#define STMW(rs, d, ra) D_FORM(47u, rs, ra, d)
#define LWZX(rt, ra, rb) X_FORM(23u, rt, ra, rb)
#define LBZUX(rt, ra, rb) X_FORM(119u, rt, ra, rb)
#define LWBRX(rt, ra, rb) X_FORM(534u, rt, ra, rb)
#define SC1 0x44000022u

static uint8_t* backing;
static int data_exceptions;
static int refused;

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
	if (kind == EMU_PPC_EXCEPTION_DATA)
	{
		data_exceptions++;
		if (emu_ppc_lowmem_access(cpu) == EMU_PPC_LOWMEM_DONE)
			return EMU_PPC_CONTINUE;
	}
	refused++;
	return EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0;
}

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base };

// Runs the instructions, followed by an sc that stops the program (with the pc after it)
static void run(const uint32_t* insns, size_t n, struct emu_ppc_cpu* cpu)
{
	uint32_t* code = (uint32_t*) (uintptr_t) CODE;
	for (size_t i = 0; i < n; i++)
		code[i] = __builtin_bswap32(insns[i]);
	code[n] = __builtin_bswap32(SC1);
	cpu->pc = CODE;
	data_exceptions = 0;
	refused = 0;
	darling_ppc_run(cpu, &ops);
}

static void put_be32(uint32_t offset, uint32_t v)
{
	backing[offset] = v >> 24;
	backing[offset + 1] = v >> 16;
	backing[offset + 2] = v >> 8;
	backing[offset + 3] = v;
}

static uint32_t get_be32(uint32_t offset)
{
	return ((uint32_t) backing[offset] << 24) | ((uint32_t) backing[offset + 1] << 16)
		| ((uint32_t) backing[offset + 2] << 8) | backing[offset + 3];
}

int main(void)
{
	uint8_t* page = mmap((void*) (uintptr_t) CODE, 0x2000 + WINDOW, PROT_READ | PROT_WRITE | PROT_EXEC,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (page != (void*) (uintptr_t) CODE)
	{
		printf("FAIL: cannot map the guest's memory at 0x%x\n", CODE);
		return 1;
	}
	backing = page + (BACKING - CODE);
	struct emu_ppc_cpu cpu;
	memset(&cpu, 0, sizeof(cpu));

	// no window: an access below the first page is an invalid access
	const uint32_t plain[] = { LWZ(4, 0x130, 0) };
	run(plain, 1, &cpu);
	check(data_exceptions == 1 && refused == 1 && cpu.pc == CODE,
		"without a window, a load at 0x130 stays an invalid access, and nothing in the registers changes");

	emu_ppc_lowmem_register(BACKING, WINDOW);

	// loads of every size, with a sign-extending one and a byte-reversed one
	put_be32(0x130, 0x00A00000u);
	put_be32(0x2AA, 0x00123456u);
	put_be32(0x910, 0x05544d33u);  // a Pascal string: 5, then "TM3.."
	backing[0x914] = '.';
	backing[0x915] = '.';
	put_be32(0x940, 0xfffe8001u);
	const uint32_t loads[] = { LWZ(4, 0x130, 0), LWZ(5, 0x2AA, 0), LBZ(6, 0x910, 0), LHZ(7, 0x942, 0), LHA(8, 0x942, 0),
		LWZ(9, 0x940, 0) };
	run(loads, 6, &cpu);
	check(refused == 0 && data_exceptions == 6 && cpu.pc == CODE + 28, "six loads below the first page complete");
	check(cpu.gpr[4] == 0x00A00000u && cpu.gpr[5] == 0x00123456u, "lwz reads ApplLimit and ApplZone as stored");
	check(cpu.gpr[6] == 5, "lbz reads the length byte of CurApName");
	check(cpu.gpr[7] == 0x8001u && cpu.gpr[8] == 0xffff8001u, "lhz zero-extends and lha sign-extends");
	check(cpu.gpr[9] == 0xfffe8001u, "a word read is not truncated");

	// indexed forms: a base register with the address in an index register, update and byte-reverse
	cpu.gpr[10] = 0x130;
	cpu.gpr[11] = 0x911;
	cpu.gpr[12] = 0x2AA;
	const uint32_t indexed[] = { LWZX(4, 0, 10), LBZUX(5, 11, 0), LWBRX(6, 0, 12) };
	cpu.gpr[4] = cpu.gpr[5] = cpu.gpr[6] = 0;
	run(indexed, 3, &cpu);
	check(refused == 0 && cpu.gpr[4] == 0x00A00000u, "lwzx reads through an index register");
	check(cpu.gpr[5] == 'T' && cpu.gpr[11] == 0x911u + 0, "lbzux reads the byte and updates its base register");
	check(cpu.gpr[6] == 0x56341200u, "lwbrx reads the word byte-reversed");

	// stores reach the backing store, as the guest wrote them
	cpu.gpr[4] = 0xdeadbeefu;
	cpu.gpr[5] = 0x12345678u;
	const uint32_t stores[] = { STW(4, 0x130, 0), STH(5, 0x2AC, 0), STB(5, 0x912, 0) };
	run(stores, 3, &cpu);
	check(refused == 0 && get_be32(0x130) == 0xdeadbeefu, "stw writes the word");
	check(backing[0x2AC] == 0x56 && backing[0x2AD] == 0x78, "sth writes the low halfword");
	check(backing[0x912] == 0x78, "stb writes the low byte");

	// lmw and stmw move whole register ranges
	put_be32(0x400, 0x11111111u);
	put_be32(0x404, 0x22222222u);
	put_be32(0x408, 0x33333333u);
	cpu.gpr[29] = 0xa;
	cpu.gpr[30] = 0xb;
	cpu.gpr[31] = 0xc;
	const uint32_t multiple[] = { STMW(29, 0x500, 0), LMW(29, 0x400, 0) };
	run(multiple, 2, &cpu);
	check(refused == 0 && get_be32(0x500) == 0xa && get_be32(0x508) == 0xc, "stmw stores r29 to r31");
	check(cpu.gpr[29] == 0x11111111u && cpu.gpr[30] == 0x22222222u && cpu.gpr[31] == 0x33333333u,
		"lmw loads r29 to r31");

	// Ticks and Time are computed when read
	const uint32_t clocks[] = { LWZ(4, 0x16A, 0), LWZ(5, 0x20C, 0) };
	run(clocks, 2, &cpu);
	const uint32_t first_ticks = cpu.gpr[4];
	struct timespec pause = { 0, 120 * 1000 * 1000 };
	nanosleep(&pause, NULL);
	run(clocks, 2, &cpu);
	const uint32_t later_ticks = cpu.gpr[4];
	check(later_ticks - first_ticks >= 5 && later_ticks - first_ticks <= 12,
		"Ticks counts sixtieths of a second between two reads");
	// 2024-01-01 is 3786825600 seconds after 1904-01-01, and 2100-01-01 is 6311520000 (wrapped to 32 bits: 2016552704)
	const uint32_t first_time = cpu.gpr[5];
	check(cpu.gpr[5] > 3786825600u && cpu.gpr[5] < 4294967295u, "Time is seconds since 1904 (after 2024)");

	// a program that sets Ticks moves it, and the offset is where the 68k engine keeps its own
	cpu.gpr[6] = 1000;
	const uint32_t set_ticks[] = { STW(6, 0x16A, 0), LWZ(4, 0x16A, 0) };
	run(set_ticks, 2, &cpu);
	check(cpu.gpr[4] - 1000u <= 2, "Ticks reads back what the program set");
	const uint32_t offset = get_be32(0xFF04);
	put_be32(0xFF04, offset + 500);
	const uint32_t read_ticks[] = { LWZ(4, 0x16A, 0) };
	run(read_ticks, 1, &cpu);
	check(cpu.gpr[4] - 1500u <= 4, "Ticks follows the offset at 0xFF04");
	const uint32_t before_time = first_time;
	put_be32(0xFF08, 3600);
	const uint32_t read_time[] = { LWZ(4, 0x20C, 0) };
	run(read_time, 1, &cpu);
	check(cpu.gpr[4] - before_time - 3600u <= 5, "Time follows the offset at 0xFF08");

	// outside the window, and across its end, the access is an invalid access
	cpu.gpr[10] = WINDOW;
	const uint32_t outside[] = { LWZ(4, 0, 10) };
	run(outside, 1, &cpu);
	check(refused == 1 && cpu.pc == CODE, "an access past the end of the window is an invalid access");
	cpu.gpr[10] = WINDOW - 2;
	const uint32_t across[] = { LWZ(4, 0, 10) };
	run(across, 1, &cpu);
	check(refused == 1, "an access that starts in the window and ends outside it is an invalid access");

	emu_ppc_lowmem_register(0, 0);
	run(plain, 1, &cpu);
	check(refused == 1, "after the window is removed an access is an invalid access again");

	printf("%s\n", failures ? "FAILED" : "PASS");
	return failures ? 1 : 0;
}
