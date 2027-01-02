// Copyright (C) 2026 Darling contributors
//
// Measures how many 68k instructions the engine runs in a millisecond through the provider shim (emu/m68k/macos/m68k_bridge.h), for
// a plain integer loop, a memory copy loop and an FPU loop (and a long-instruction loop of MOVEM and FDIV), and what one m68kb_run
// call costs by itself, to choose the default budget of about a millisecond. It prints, it does not judge: the numbers depend on the
// machine and on its load. Each figure is repeated REPEATS times and given as the median with the smallest and the largest.
#include <time.h>
#include "m68kb_test.h"

#define REPEATS 15
#define PER_RUN 400000u
#define CALLS 20000u

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec;
}
static int cmp(const void* a, const void* b) { return (*(const double*) a > *(const double*) b) - (*(const double*) a < *(const double*) b); }
static void summary(const char* what, const char* unit, double* v, int n)
{
	qsort(v, (size_t) n, sizeof(double), cmp);
	printf("%-34s median %10.1f  min %10.1f  max %10.1f  %s\n", what, v[n / 2], v[0], v[n - 1], unit);
}

// ADDQ.L #1,D0 ; BRA.S back
static void loop_int(void) { PUT(CODE, 0x5280, 0x60FC); }
// copy 1024 long words from DATA to DATA + 0x2000, again and again
static void loop_mem(void)
{
	PUT(CODE, 0x41F9, HI(DATA), LO(DATA), 0x43F9, HI(DATA + 0x2000), LO(DATA + 0x2000), 0x323C, 1023, 0x22D8, 0x51C9, 0xFFFC, 0x60E8);
}
// FADD.X FP1,FP0 ; FMUL.X FP1,FP0 ; BRA.S back
static void loop_fpu(void) { PUT(CODE, 0xF200, 0x0422, 0xF200, 0x0423, 0x60F6); }
// MOVEM.L D0-D7/A0-A6,-(A7) is not used: the stack would run away. MOVEM.L (A0),D0-D7 ; FDIV.X FP1,FP0 (1/1) ; BRA.S back
static void loop_long(void) { PUT(CODE, 0x4CD0, 0x00FF, 0xF200, 0x0420, 0x60F6); }

static void measure(const char* name, void (*put)(void), uint32_t a0, uint32_t fp_one)
{
	const uint32_t h = create(M68K_MODEL_68020);
	double per_ms[REPEATS];
	for (int i = 0; i < REPEATS; i++)
	{
		memset(G(DATA), 0x55, 0x4000);
		put();
		regs_init(REGS_A, CODE, STACK, 0x2700);
		wr32(REGS_A + offsetof(struct m68k_regs, a), a0);
		if (fp_one) // fp1 = 1.0: exponent 0x3FFF, mantissa 0x8000000000000000
		{
			wr16(REGS_A + offsetof(struct m68k_regs, fp) + 12, 0x3FFF);
			wr32(REGS_A + offsetof(struct m68k_regs, fp) + 16, 0x80000000u);
		}
		const double t0 = now();
		uint32_t total = 0;
		while (total < PER_RUN)
		{
			const uint32_t event = run(h, REGS_A, PER_RUN / 4);
			check(M68K_EVENT_KIND(event) == M68K_EVENT_POLL, "the loop runs on");
			total += PER_RUN / 4;
		}
		const double t = now() - t0;
		per_ms[i] = (double) total / (t * 1000.0);
	}
	summary(name, "instructions per ms", per_ms, REPEATS);
	m68kb_destroy(h);
}

static void call_cost(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	double us[REPEATS];
	for (int i = 0; i < REPEATS; i++)
	{
		loop_int();
		regs_init(REGS_A, CODE, STACK, 0x2700);
		const double t0 = now();
		for (uint32_t n = 0; n < CALLS; n++)
			run(h, REGS_A, 1);
		us[i] = (now() - t0) * 1e6 / CALLS;
	}
	summary("one m68kb_run of 1 instruction", "microseconds", us, REPEATS);
	// the shim alone: a call that is refused before the engine (budget 0) costs the handle check and the argument checks
	double ns[REPEATS];
	for (int i = 0; i < REPEATS; i++)
	{
		uint32_t event;
		const double t0 = now();
		for (uint32_t n = 0; n < CALLS * 10; n++)
			m68kb_run(h, REGS_A, M68KB_BUDGET_MAX, &event);
		ns[i] = (now() - t0) * 1e9 / (CALLS * 10);
	}
	summary("m68kb_run refused (budget 0)", "nanoseconds", ns, REPEATS);
	m68kb_destroy(h);
}

int main(void)
{
	if (!map_window())
		return 1;
	open_shim();
	printf("page size %ld, %s\n", sysconf(_SC_PAGESIZE),
#if defined(__arm64__)
		"arm64"
#else
		"x86_64"
#endif
	);
	measure("integer loop (ADDQ, BRA)", loop_int, 0, 0);
	measure("memory copy (MOVE.L (A0)+,(A1)+)", loop_mem, 0, 0);
	measure("FPU loop (FADD, FMUL, BRA)", loop_fpu, 0, 1);
	measure("long instructions (MOVEM, FDIV)", loop_long, DATA, 1);
	call_cost();
	return atomic_load(&failures) ? 1 : 0;
}
