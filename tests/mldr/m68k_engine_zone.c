// Copyright (C) 2026 Darling contributors
//
// Test that m68k_create_window_zone never asks the C library for the time zone. localtime_r binds the calling thread's special
// reply port (slot 8 of the thread-specific data on macOS), which the guest's next synchronous Mach call then trips over. Slot 8
// must be 0 before and after create, m68k_clock_sync, m68k_set_time_zone, a run that reads Time with an old stamp, and destroy,
// on the main thread and on a fresh thread, each in a fresh process (the first localtime_r of a process is what binds it, so
// one process can make the proof once). A positive control shows that the test sees a bound slot: in its own process,
// localtime_r moves it from 0.
// macOS only.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include "emu_m68k.h"
#include "emu_m68k_window.h"
#include "m68k_test_window.h"

#ifndef __APPLE__
int main(void)
{
	printf("SKIP: the special reply port is Darwin's\n");
	return 77;
}
#else
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u };
static uint32_t base;
#define LOWMEM base
#define REGS (base + 0x10000u)
#define STUBS (base + 0x11000u)
#define CODE (base + 0x20000u)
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
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, G(a), 4); return __builtin_bswap32(v); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(G(a), &v, 4); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(G(a), &v, 2); }

// slot 8 of the calling thread's TSD: tpidrro_el0 (its low 3 bits are the CPU number) on arm64, gs:0x40 on x86_64
static void* slot8(void)
{
#if defined(__arm64__)
	uintptr_t p;
	__asm__ volatile("mrs %0, TPIDRRO_EL0" : "=r"(p));
	return ((void**) (p & ~(uintptr_t) 7))[8];
#else
	void* v;
	__asm__ volatile("movq %%gs:0x40, %0" : "=r"(v));
	return v;
#endif
}
static void expect_slot8_zero(const char* after)
{
	if (slot8())
	{
		printf("FAIL: TSD slot 8 is %p after %s\n", slot8(), after);
		failures++;
	}
}

static void* life(void* arg)
{
	(void) arg;
	expect_slot8_zero("the start");
	m68k_ctx* ctx = m68k_create_window_zone(M68K_MODEL_68020, window, window_size, LOWMEM, STUBS, 16, 3600);
	check(ctx != NULL, "create");
	expect_slot8_zero("create");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == 3600, "the zone that was given is in the block");
	m68k_clock_sync(ctx);
	expect_slot8_zero("m68k_clock_sync");
	m68k_set_time_zone(ctx, -18000);
	expect_slot8_zero("m68k_set_time_zone");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) -18000, "the zone that was set is in the block");
	// a read of Time (0x20C) with a stamp that is old: the engine looks at the zone again inside the run
	wr32(LOWMEM + M68K_LM_TIME_ZONE_STAMP, 0);
	wr16(CODE, 0x2038); wr16(CODE + 2, 0x020C);  // MOVE.L $020C.W,D0
	wr16(CODE + 4, 0x4EF9); wr32(CODE + 6, STUBS); // JMP stub 0
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, pc), CODE);
	wr32(REGS + offsetof(struct m68k_regs, a) + 28, STACK);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2700);
	const uint32_t event = m68k_run(ctx, REGS, 100);
	expect_slot8_zero("a run that reads Time with an old stamp");
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the run ends at the stub");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE_STAMP) != 0, "the stamp was renewed (the zone was looked at again)");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) -18000, "the zone is still the one that was set");
	m68k_destroy(ctx);
	expect_slot8_zero("destroy");
	return NULL;
}

static int setup(void)
{
	if (!map_guest(bases, 1, GUEST_SIZE))
		return 0;
	base = bases[0];
	for (unsigned n = 0; n < 16; n++)
		wr16(STUBS + 2 * n, 0x4AFC);
	return 1;
}

static void* control_thread(void* arg)
{
	(void) arg;
	time_t now = time(NULL);
	struct tm local;
	localtime_r(&now, &local);
	return NULL;
}

int main(int argc, char** argv)
{
	alarm(60);
	const char* mode = argc > 1 ? argv[1] : "";
	if (!strcmp(mode, "control"))
	{
		// the positive control: localtime_r binds the slot, and this test reads it
		expect_slot8_zero("the start of the control");
		time_t now = time(NULL);
		struct tm local;
		localtime_r(&now, &local);
		const int bound = slot8() != NULL;
		pthread_t t;
		pthread_create(&t, NULL, control_thread, NULL);
		pthread_join(t, NULL);
		printf("control: localtime_r %s the slot of the main thread\n", bound ? "bound" : "did NOT bind");
		return bound ? 0 : 3;
	}
	if (!strcmp(mode, "main") || !strcmp(mode, "thread"))
	{
		if (!setup())
			return 1;
		if (!strcmp(mode, "thread"))
		{
			pthread_t t;
			pthread_create(&t, NULL, life, NULL);
			pthread_join(t, NULL);
		}
		else
			life(NULL);
		return failures ? 1 : 0;
	}
	int bad = 0;
	const char* modes[] = { "control", "main", "thread" };
	for (int i = 0; i < 3; i++)
	{
		const pid_t pid = fork();
		if (pid == 0)
		{
			execl(argv[0], argv[0], modes[i], (char*) NULL);
			_exit(127);
		}
		int status = 0;
		waitpid(pid, &status, 0);
		if (!WIFEXITED(status) || WEXITSTATUS(status))
		{
			printf("FAIL: %s: status 0x%x\n", modes[i], status);
			bad++;
		}
	}
	printf(bad ? "%d failed\n" : "PASS m68k_engine_zone\n", bad);
	return bad ? 1 : 0;
}
#endif
