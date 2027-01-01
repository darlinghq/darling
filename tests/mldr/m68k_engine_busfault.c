// Copyright (C) 2026 Darling contributors
//
// Test that a bus error of the 68030's MMU cannot end the host process. Moira throws moira::BusError for a translation that
// fails; it catches it inside execute() except in two places, where it crosses m68k_run (an extern "C" function) and the process
// aborts: the trace exception (execException(TRACE) in Moira.cpp, outside every try block), and the jump to pc in Load, when a run
// starts. A guest can get there: it turns the MMU on with a transparent translation of the supervisor's instruction fetches only, so that
// every data access fails, and a program that then runs in user mode has no translation for its first fetch. Each case runs in a child process; a case that kills it is a FAIL
// with the signal. The run must end with POLL and the CPU must be reported halted (M68K_PENDING_HALTED). macOS only.
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_window.h"
#include "m68k_test_window.h"

#ifndef __APPLE__
int main(void)
{
	printf("SKIP: the window tests are macOS's\n");
	return 77;
}
#else
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u };
static uint32_t base;
#define STUBS (base + 0x11000u)
#define REGS (base + 0x12000u)
#define CODE (base + 0x20000u)
#define VBR_TABLE (base + 0x23000u)
#define HANDLER (base + 0x24000u)
#define TABLES (base + 0x40000u)
#define STACK (base + 0x80000u)
static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}
static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, G(a), 2); return __builtin_bswap16(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(G(a), &v, 2); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, G(a), 4); return __builtin_bswap32(v); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(G(a), &v, 4); }
static void put(uint32_t at, const uint16_t* w, size_t n) { for (size_t i = 0; i < n; i++) wr16(at + 2 * (uint32_t) i, w[i]); }
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(at, w_, sizeof(w_) / 2); } while (0)

// The words of test_halted in m68k_engine.c: PMOVE (A0),TT0 maps the supervisor's program (function code 6) at 0 to 16 MiB and
// nothing else, PMOVE (A1),TC turns the MMU on with 4 KiB pages. Then every data access, and any fetch above 16 MiB, fails with
// no table to walk.
#define TT0_VALUE 0x00FF8160u
#define TC_VALUE 0x80C0AA00u
static void setup(uint16_t sr, uint32_t vbr, uint32_t pc)
{
	PUT(CODE, 0xF010, 0x0800, 0xF011, 0x4000, 0x4EF9, (uint16_t) (STUBS >> 16), (uint16_t) STUBS); // PMOVE (A0),TT0; PMOVE (A1),TC; JMP stub 0
	wr32(TABLES, TT0_VALUE);
	wr32(TABLES + 4, TC_VALUE);
	PUT(HANDLER, 0x4E73);                                  // RTE: the trace handler
	wr32(VBR_TABLE + 9 * 4, HANDLER);
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), pc);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, STACK);
	wr32(REGS + offsetof(struct m68k_regs, a) + 0, TABLES);
	wr32(REGS + offsetof(struct m68k_regs, a) + 4, TABLES + 4);
	wr32(REGS + offsetof(struct m68k_regs, vbr), vbr);
	wr16(REGS + offsetof(struct m68k_regs, sr), sr);
}
static uint16_t pending(void) { return rd16(REGS + offsetof(struct m68k_regs, pending)); }

// the first run turns the MMU on and returns; the next starts with the jump to a pc that the MMU cannot translate
static void load_jump(void)
{
	m68k_ctx* ctx = m68k_create_window(M68K_MODEL_68030, window, window_size, base, STUBS, 16);
	setup(0x2700, 0, CODE);
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_RETURN, "the first run turns the MMU on and returns");
	// the program of the user is not transparent (TT0 is the supervisor's, function code 6), and there is no table to translate it
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x0000);
	const uint32_t target = rd32(REGS + offsetof(struct m68k_regs, pc));
	const uint32_t event = m68k_run(ctx, REGS, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "the run whose jump fails ends with POLL");
	check(pending() & M68K_PENDING_HALTED, "and the CPU is halted");
	check(rd32(REGS + offsetof(struct m68k_regs, pc)) == target, "and the pc is the one that was jumped to, not two bytes short");
	check(M68K_EVENT_KIND(m68k_run(ctx, REGS, 100)) == M68K_EVENT_POLL && (pending() & M68K_PENDING_HALTED), "and stays halted");
}

// T1 set: the trace exception after the instruction that turns the MMU on stacks a frame through it
static void trace_exception(void)
{
	m68k_ctx* ctx = m68k_create_window(M68K_MODEL_68030, window, window_size, base, STUBS, 16);
	setup(0xA700, VBR_TABLE, CODE);
	const uint32_t event = m68k_run(ctx, REGS, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "the run with T1 ends with POLL");
	check(pending() & M68K_PENDING_HALTED, "and the CPU is halted");
}

typedef void (*case_fn)(void);
static int run_case(const char* name, case_fn fn)
{
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		alarm(60);
		fn();
		fflush(stdout);
		_exit(failures ? 1 : 0);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	if (WIFSIGNALED(status))
	{
		printf("FAIL: %s: the process was killed by signal %d\n", name, WTERMSIG(status));
		return 1;
	}
	if (WEXITSTATUS(status))
	{
		printf("FAIL: %s\n", name);
		return 1;
	}
	return 0;
}

int main(void)
{
	if (!map_guest(bases, 1, GUEST_SIZE))
		return 1;
	base = bases[0];
	for (unsigned n = 0; n < 16; n++)
		wr16(STUBS + 2 * n, 0x4AFC);
	int bad = 0;
	bad += run_case("the jump to pc in Load after a double bus fault", load_jump);
	bad += run_case("the trace exception with the MMU failing", trace_exception);
	printf(bad ? "%d case(s) failed\n" : "PASS m68k_engine_busfault\n", bad);
	return bad ? 1 : 0;
}
#endif
