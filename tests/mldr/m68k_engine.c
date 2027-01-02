// Copyright (C) 2026 Darling contributors
//
// Host-side test of the 68k engine (libdarling-m68k.so, emu/m68k/emu_m68k.h): hand-encoded 68k code runs in a guest
// memory at fixed low addresses, and ends at ILLEGAL words of the stub page, which come back as events; the registers
// are a big-endian block in guest memory; the addresses below 0x10000 are the block of low-memory globals, never the
// host's page 0; the engine's memory is above 4 GiB.
//
// With M68K_TEST_WINDOW the guest memory is in a window at another host address (m68k_test_window.h); engine_run.sh builds it
// so for macOS.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
#include <unistd.h>
#include "emu_m68k.h"
#include "emu_m68k_test.h"
#include "m68k_test_window.h"

// The guest memory is 2 MiB below 16 MiB, so that the 68000's 24-bit addresses reach all of it. Where exactly is the first
// of these that the process has free.
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS_A (base + 0x10000u)
#define REGS_B (base + 0x10100u)
#define STUBS (base + 0x11000u)
#define NSTUBS 16u
#define CODE (base + 0x20000u)
#define CODE_B (base + 0x21000u)
#define HANDLER (base + 0x22000u)
#define VBR_TABLE (base + 0x23000u)
#define DATA (base + 0x40000u)
#define STACK_A (base + 0x80000u)
#define STACK_B (base + 0x70000u)
// another stub page, with nothing mapped after it
#define STUBS_END (base + 0x100000u)
#define STUB(n) (STUBS + 2 * (n))

static int failures;
static uint32_t page;
// a check that this platform cannot make, said in the output; it is no failure and no plain SKIP (which ends the run with 77)
__attribute__((unused)) static void named_skip(const char* what)
{
	printf("SKIP(named): %s\n", what);
}
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, G(a), 2); return __builtin_bswap16(v); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, G(a), 4); return __builtin_bswap32(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(G(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(G(a), &v, 4); }

static void put(uint32_t at, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(at + 2 * (uint32_t) i, words[i]);
}
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(at, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))

#define ILLEGAL 0x4AFC
#define NOP 0x4E71
#define RTS 0x4E75
// JMP (abs).L and JSR (abs).L
#define JMPL 0x4EF9
#define JSRL 0x4EB9

// the registers of a block, by name
static uint32_t d(uint32_t regs, int n) { return rd32(regs + 4 * n); }
static uint32_t a(uint32_t regs, int n) { return rd32(regs + 32 + 4 * n); }
static uint32_t pc(uint32_t regs) { return rd32(regs + 64); }
static uint16_t sr(uint32_t regs) { return rd16(regs + 68); }
static uint32_t usp(uint32_t regs) { return rd32(regs + 72); }
static uint32_t ssp(uint32_t regs) { return rd32(regs + 76); }
static uint32_t vbr(uint32_t regs) { return rd32(regs + 80); }

// A fresh block: supervisor mode, running from `at` with the stack `sp`, whose top is a return address to stub 0
// (the end of a nested run) unless `ret` is 0.
static void regs_init(uint32_t regs, uint32_t at, uint32_t sp, int ret)
{
	memset(G(regs), 0, sizeof(struct m68k_regs));
	if (ret)
	{
		sp -= 4;
		wr32(sp, STUB(0));
	}
	wr32(regs + 32 + 4 * 7, sp);
	wr32(regs + 64, at);
	wr16(regs + 68, 0x2000);
	wr32(regs + 76, sp);
}

// Takes the pages away: in the window they become PROT_NONE again, as a window has no holes
static int unmap(uint32_t at, size_t size)
{
#ifdef M68K_TEST_WINDOW
	return mmap(G(at), size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == G(at) ? 0 : -1;
#else
	return munmap(G(at), size);
#endif
}

static void stubs_init(void)
{
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUB(i), ILLEGAL);
}

static m68k_ctx* create(uint32_t model)
{
	m68k_ctx* ctx = CREATE(model, LOWMEM, STUBS, NSTUBS);
	check(ctx != NULL, "m68k_create");
	return ctx;
}

// The host's page 0 is not mapped by the engine. Darwin maps it itself (the executable's __PAGEZERO), so there is nothing to
// tell there.
static void check_host_page_0(const char* what)
{
#ifdef __APPLE__
	(void) what;
	named_skip("host page 0 is unmapped (Darwin reserves it for every executable)");
#else
	unsigned char vec;
	errno = 0;
	check(mincore((void*) 0, 4096, (void*) &vec) == -1 && errno == ENOMEM, what);
#endif
}

// ILLEGAL outside the stubs takes the guest's vector 4 (at 0x10, with VBR 0) to a handler that sets D5 and ends the run
static void test_vector_4(uint32_t model, uint32_t frame)
{
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	wr32(LOWMEM + 0x10, HANDLER);
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #-1,D5; JMP stub 0
	PUT(CODE, ILLEGAL);
	regs_init(REGS_A, CODE, STACK_A, 0);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "ILLEGAL outside the stubs: the guest's handler ran and ended the run");
	check(d(REGS_A, 5) == 0xFFFFFFFFu, "ILLEGAL outside the stubs: D5 set by the handler");
	check(a(REGS_A, 7) == STACK_A - frame, "the exception frame has the size of the model");
	check(rd16(STACK_A - frame) == 0x2000 && rd32(STACK_A - frame + 2) == CODE,
		"the frame holds SR and the address of the ILLEGAL instruction");
	m68k_destroy(ctx);
}


// A handler that was there before the engine: it takes the faults of the page `watched`, which it makes accessible, and
// counts the signals that are not faults (the engine must pass them on)
static volatile sig_atomic_t prev_faults, prev_others;
static volatile uintptr_t watched, prev_fault_address;
// set while a signal that is not a fault is sent to the thread that runs: Darwin gives such a SIGSEGV si_code 2 and a stale
// si_addr, so the siginfo alone cannot tell it from a fault
static volatile sig_atomic_t expect_foreign;
// what a check runs that a wrong engine could end with a fault outside its guard, for the message of that fault
static const char* volatile running;
static void previous_handler(int sig, siginfo_t* info, void* context)
{
	(void) sig;
	(void) context;
	if (expect_foreign)
	{
		prev_others++;
		return;
	}
	if (info->si_code <= 0)
	{
		prev_others++;
		return;
	}
	if ((uintptr_t) info->si_addr / page * page != watched)
	{
		// only write is safe here
		const char* const parts[] = { "FAIL: an unexpected host fault, in: ", running ? running : "(a check that has not said)", "\n" };
		for (size_t i = 0; i < sizeof(parts) / sizeof(parts[0]); i++)
			if (write(STDOUT_FILENO, parts[i], strlen(parts[i])) < 0)
				break;
		_exit(99);
	}
	prev_faults++;
	prev_fault_address = (uintptr_t) info->si_addr;
	mprotect((void*) watched, page, PROT_READ | PROT_WRITE);
}

static double host_now(clockid_t clock)
{
	struct timespec ts;
	clock_gettime(clock, &ts);
	return (double) ts.tv_sec + ts.tv_nsec / 1e9;
}

static void sleep_ms(long ms)
{
	struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
	nanosleep(&ts, NULL);
}

// Runs the code at CODE, which ends at stub 0
static uint32_t run_code(m68k_ctx* ctx, uint32_t budget)
{
	regs_init(REGS_A, CODE, STACK_A, 0);
	return m68k_run(ctx, REGS_A, budget);
}

#define END JMPL, HI(STUB(0)), LO(STUB(0))

static void test_instructions(m68k_ctx* ctx)
{
	uint32_t before = m68k_instructions(ctx);

	PUT(CODE, 0x4E71, 0x4E71, 0x4E71, END);   // NOP, NOP, NOP, then the jump and the stub's ILLEGAL
	check(run_code(ctx, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0) && m68k_instructions(ctx) - before == 5,
		"a run counts its instructions");
	PUT(CODE, 0x60FE);   // BRA to itself
	before = m68k_instructions(ctx);
	check(run_code(ctx, 1000) == M68K_EVENT(M68K_EVENT_POLL, 0) && m68k_instructions(ctx) - before == 1000,
		"a run that used its budget counted the budget");
	check(run_code(ctx, 500) == M68K_EVENT(M68K_EVENT_POLL, 0) && m68k_instructions(ctx) - before == 1500,
		"the counts of several runs add up");
}

static void* guard_page(uint32_t at);
static void unguard_page(uint32_t at);

#if defined(M68K_TEST_WINDOW) && defined(M68K_JIT)
// Compiled code reads and writes guest memory at the bare guest address, which is the host's only at base 0: a context with a
// window has no JIT object, and neither DARLING_M68K_JIT=1 nor eager gets it one. No object means no translated block (the
// loop of test_instructions_jit is hot enough to be compiled at base 0, where it is, on Linux). This runs first and ends the
// test at the first JIT that a window has, for it would run at the bare addresses and crash, and what fails must be this.
static void test_window_has_no_jit(void)
{
	const char* env = getenv("DARLING_M68K_JIT");
	char* was = env ? strdup(env) : NULL;
	const char* modes[] = { "0", NULL, "1", "eager" };
	// what the engine says on stderr meanwhile: a JIT that asks for executable memory says so where it gets none (arm64 macOS), so
	// a window that never asks is also seen there, where the host would refuse the JIT it was wrongly given
	fflush(stderr);
	const int saved_stderr = dup(2);
	FILE* said = tmpfile();
	check(saved_stderr >= 0 && said && dup2(fileno(said), 2) >= 0, "capturing what the engine says on stderr");
	for (int i = 0; i < 4; i++)
	{
		if (modes[i])
			setenv("DARLING_M68K_JIT", modes[i], 1);
		else
			unsetenv("DARLING_M68K_JIT");
		m68k_ctx* ctx = create(M68K_MODEL_68030);
		if (!ctx)
			continue;
		uint64_t blocks = 1, compiled = 1;
		const int has_jit = (int) m68k_jit_stats(ctx, &blocks, &compiled);
		char what[160];
		snprintf(what, sizeof(what), "a context with a window has no JIT and no translated block with DARLING_M68K_JIT=%s",
			modes[i] ? modes[i] : "(unset)");
		check(!has_jit && blocks == 1 && compiled == 1, what);
		if (has_jit)
		{
			dup2(saved_stderr, 2);
			printf("FAIL: the JIT of a window has compiled %llu blocks so far\n", (unsigned long long) blocks);
			fflush(stdout);
			_exit(1);
		}
		m68k_destroy(ctx);
	}
	fflush(stderr);
	dup2(saved_stderr, 2);
	close(saved_stderr);
	char text[4096] = "";
	if (said)
	{
		rewind(said);
		text[fread(text, 1, sizeof(text) - 1, said)] = 0;
		fclose(said);
	}
	check(!strstr(text, "no executable memory"), "a context with a window never asks for executable memory");
	if (was)
		setenv("DARLING_M68K_JIT", was, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	free(was);
}
#endif

// compiled code counts like the interpreter, also up to a fault inside it
static void test_instructions_jit(void)
{
	const char* env = getenv("DARLING_M68K_JIT");
	char* was = env ? strdup(env) : NULL;
	const char* modes[] = { "0", NULL, "1", "eager" };
	const uint32_t bad = CODE + 0x4000;
	guard_page(bad);
	for (int i = 0; i < 4; i++)
	{
		if (modes[i])
			setenv("DARLING_M68K_JIT", modes[i], 1);
		else
			unsetenv("DARLING_M68K_JIT");
		m68k_ctx* ctx = create(M68K_MODEL_68030);
		if (!ctx)
			continue;
		// MOVE.L #1000,D0; then SUBQ.L #1,D0; BEQ.W to the inaccessible page; BRA back. Compiled code reads the target of a
		// taken branch, so the fault of the last round is raised inside it
		PUT(CODE, 0x203C, 0, 1000, 0x5380, 0x6700, (uint16_t) (bad - (CODE + 10)), 0x60F8);
		check(M68K_EVENT_KIND(run_code(ctx, 0)) == M68K_EVENT_FAULT && m68k_instructions(ctx) == 2999,
			"interpreted and compiled code count alike, up to a fault");
#if defined(M68K_JIT) && !defined(M68K_TEST_WINDOW)
		uint64_t blocks = 0, compiled = 0;
		if (i)
			check(m68k_jit_stats(ctx, &blocks, &compiled) && compiled > 2000, "the loop ran in compiled code");
		else
			check(!m68k_jit_stats(ctx, &blocks, &compiled), "the interpreter alone ran the loop");
#endif
		m68k_destroy(ctx);
	}
	unguard_page(bad);
	if (was)
		setenv("DARLING_M68K_JIT", was, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	free(was);
}

static uint32_t guest_read32(m68k_ctx* ctx, uint32_t at)
{
	PUT(CODE, 0x2039, HI(at), LO(at), END);   // MOVE.L (at).L,D0
	check(run_code(ctx, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a guest read of a long word ended");
	return d(REGS_A, 0);
}

static void guest_write32(m68k_ctx* ctx, uint32_t at, uint32_t v)
{
	PUT(CODE, 0x23FC, HI(v), LO(v), HI(at), LO(at), END);   // MOVE.L #v,(at).L
	check(run_code(ctx, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a guest write of a long word ended");
}

// the ticks that elapsed between two reads of the guest, each of which happened between two host times
static int ticks_fit(uint32_t v1, uint32_t v2, double after1, double before2, double before1, double after2, const char* what)
{
	const int64_t diff = (int32_t) (v2 - v1);
	const int64_t lo = (int64_t) (60 * (before2 - after1)) - 1;
	const int64_t hi = (int64_t) (60 * (after2 - before1)) + 2;
	if (diff >= lo && diff <= hi)
		return 1;
	printf("FAIL: %s: %lld ticks, expected %lld to %lld\n", what, (long long) diff, (long long) lo, (long long) hi);
	failures++;
	return 0;
}

// Ticks and Time, from one time base that the 68k code reads and writes, and the PowerPC side reads by address
// the zone the test runs in, TZ=XXX-5: five hours east of UTC, as tm_gmtoff has it
#define TEST_ZONE 18000

// the formula of TickCount, over the host's CLOCK_MONOTONIC (on Darwin CLOCK_UPTIME_RAW, the clock of mach_absolute_time,
// which TickCount counts through Microseconds: CarbonCore/OSUtils.cpp:64-71, Timer.cpp:36-47). It does not count sleep, so
// the two clocks differ by the machine's time asleep, and the engine's clock shows in every Ticks check there.
#ifdef __APPLE__
#define TICKS_CLOCK CLOCK_UPTIME_RAW
#else
#define TICKS_CLOCK CLOCK_MONOTONIC
#endif
static uint32_t host_ticks(void)
{
	struct timespec ts;
	clock_gettime(TICKS_CLOCK, &ts);
	const uint64_t ns = (uint64_t) ts.tv_sec * 1000000000ull + (uint64_t) ts.tv_nsec;
	return (uint32_t) (ns / 1000 * 60 / 1000000);
}

static void test_clock(m68k_ctx* ctx)
{
	// the block was cleared above: the offsets are 0, and Ticks is TickCount, which the host formula gives
	m68k_clock_sync(ctx);
	check((int32_t) rd32(LOWMEM + M68K_LM_TIME_ZONE) == TEST_ZONE, "m68k_clock_sync reads the time zone");
	const uint32_t h0 = host_ticks();
	const uint32_t tick = guest_read32(ctx, M68K_LM_TICKS);
	const uint32_t h1 = host_ticks();
	check(tick >= h0 && tick <= h1, "with no offset Ticks is the host's tick count, the one of TickCount");

	// the PowerPC side sets the clock by writing the offsets
	wr32(LOWMEM + M68K_LM_TICKS_OFFSET, 1000 - host_ticks());
	uint32_t v = guest_read32(ctx, M68K_LM_TICKS);
	check(v >= 1000 && v <= 1002, "Ticks set through its offset");
	struct timespec rt;
	clock_gettime(CLOCK_REALTIME, &rt);
	wr32(LOWMEM + M68K_LM_TIME_OFFSET, 5000u - ((uint32_t) rt.tv_sec + M68K_TIME_EPOCH_DELTA + TEST_ZONE));
	v = guest_read32(ctx, M68K_LM_TIME);
	check(v >= 5000 && v <= 5002, "Time set through its offset");
	wr32(LOWMEM + M68K_LM_TICKS_OFFSET, 0);
	wr32(LOWMEM + M68K_LM_TIME_OFFSET, 0);

	// the zone is cached: a change of TZ shows once the cache is old (a daylight saving time change is one)
	setenv("TZ", "XXX-7", 1);
	tzset();
	const uint32_t east5 = guest_read32(ctx, M68K_LM_TIME);
	// not 0, which is not old on a host that started less than a minute ago
	wr32(LOWMEM + M68K_LM_TIME_ZONE_STAMP, rd32(LOWMEM + M68K_LM_TIME_ZONE_STAMP) - M68K_TIME_ZONE_MAX_AGE);
	const uint32_t east7 = guest_read32(ctx, M68K_LM_TIME);
	check(east7 - east5 >= 7200 - 1 && east7 - east5 <= 7200 + 1, "a Time read refreshes an old time zone, and only an old one");
	check((int32_t) rd32(LOWMEM + M68K_LM_TIME_ZONE) == 25200, "the new zone is in the block");
	setenv("TZ", "XXX-5", 1);
	tzset();
	m68k_clock_sync(ctx);

	const int delays[] = { 50, 500 };
	for (int i = 0; i < 2; i++)
	{
		const double t0 = host_now(CLOCK_MONOTONIC);
		const uint32_t v1 = guest_read32(ctx, M68K_LM_TICKS);
		const double t1 = host_now(CLOCK_MONOTONIC);
		sleep_ms(delays[i]);
		const double t2 = host_now(CLOCK_MONOTONIC);
		const uint32_t v2 = guest_read32(ctx, M68K_LM_TICKS);
		const double t3 = host_now(CLOCK_MONOTONIC);
		ticks_fit(v1, v2, t1, t2, t0, t3, "Ticks reads track the host clock at 60 Hz");
	}

	// Ticks := 0 restarts the count; the engine's read, a byte read and the block after m68k_clock_sync agree
	const double w0 = host_now(CLOCK_MONOTONIC);
	guest_write32(ctx, M68K_LM_TICKS, 0);
	const double w1 = host_now(CLOCK_MONOTONIC);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check(v <= 1 + (uint32_t) (60 * (host_now(CLOCK_MONOTONIC) - w0)), "Ticks restarts at 0 after a write of 0");
	sleep_ms(200);
	const double r0 = host_now(CLOCK_MONOTONIC);
	m68k_clock_sync(ctx);
	const double r1 = host_now(CLOCK_MONOTONIC);
	v = rd32(LOWMEM + M68K_LM_TICKS);
	ticks_fit(0, v, w1, r0, w0, r1, "after a write of 0 the synced block holds the elapsed ticks");
	check(v >= 10 && v <= 20, "200 ms after Ticks := 0 the count is about 12");

	// Ticks := 0x12340000, then a byte of it: only that byte changes, and the count goes on from the result
	guest_write32(ctx, M68K_LM_TICKS, 0x12340000u);
	PUT(CODE, 0x13FC, 0x0056, 0x0000, 0x016B, END);   // MOVE.B #$56,($0000016B).L
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check((v >> 16) == 0x1256 && (v & 0xFFFF) < 60, "a byte write replaces one byte of Ticks");
	// the bytes that a write leaves alone are the current ones, not those of the last write: half a second on
	guest_write32(ctx, M68K_LM_TICKS, 0);
	sleep_ms(500);
	PUT(CODE, 0x13FC, 0x007F, 0x0000, 0x016A, END);   // MOVE.B #$7F,($0000016A).L
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check((v >> 24) == 0x7F && (v & 0xFFFFFF) >= 28 && (v & 0xFFFFFF) <= 40, "the bytes a write leaves alone are current");
	// a word at the odd address 0x169 covers the first byte of Ticks and one global below it
	guest_write32(ctx, M68K_LM_TICKS, 0);
	PUT(CODE, 0x33FC, 0x55AA, 0x0000, 0x0169, END);   // MOVE.W #$55AA,($00000169).L
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check((v >> 24) == 0xAA && (v & 0xFFFFFF) < 60 && ((const uint8_t*) G(LOWMEM))[0x169] == 0x55,
		"a word write that overlaps the first byte of Ticks sets it, and the byte below is plain memory");
	// a word at 0x16D covers the last byte of Ticks and one global above it
	PUT(CODE, 0x33FC, 0x7777, 0x0000, 0x016D, END);   // MOVE.W #$7777,($0000016D).L
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check(((v - 0x77) & 0xFF) < 60 && ((const uint8_t*) G(LOWMEM))[0x16E] == 0x77,
		"a word write that overlaps the last byte of Ticks sets it, and the byte above is plain memory");
	// a word write that stops at 0x169 and one that starts at 0x16E leave the count alone
	guest_write32(ctx, M68K_LM_TICKS, 0x40000000u);
	PUT(CODE, 0x33FC, 0x1111, 0x0000, 0x0168, 0x33FC, 0x2222, 0x0000, 0x016E, END);
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TICKS);
	check((v >> 8) == 0x400000 && (v & 0xFF) < 60, "writes next to Ticks leave it alone");
	// a byte read of Ticks is as current as a long read
	guest_write32(ctx, M68K_LM_TICKS, 0x01020304u);
	sleep_ms(100);
	PUT(CODE, 0x7000, 0x1039, 0x0000, 0x016D, END);   // MOVEQ #0,D0; MOVE.B ($0000016D).L,D0
	run_code(ctx, 0);
	check(((d(REGS_A, 0) - 4) & 0xFF) >= 4 && ((d(REGS_A, 0) - 4) & 0xFF) <= 12, "a byte read of the last byte of Ticks is current");

	// Time: host time since 1904, in the local zone
	const double s0 = host_now(CLOCK_REALTIME);
	v = guest_read32(ctx, M68K_LM_TIME);
	const double s1 = host_now(CLOCK_REALTIME);
	const double local_delta = (double) M68K_TIME_EPOCH_DELTA + TEST_ZONE;
	check(v + 1.0 >= (uint32_t) s0 + local_delta && v <= (uint32_t) s1 + local_delta + 1.0,
		"Time is the host's local time in seconds since 1 January 1904, within a second");
	guest_write32(ctx, M68K_LM_TIME, 1000000000u);
	sleep_ms(1100);
	v = guest_read32(ctx, M68K_LM_TIME);
	check(v == 1000000001u || v == 1000000002u, "Time set by the program goes on from there");
	PUT(CODE, 0x13FC, 0x0011, 0x0000, 0x020C, END);   // MOVE.B #$11,($0000020C).L
	run_code(ctx, 0);
	v = guest_read32(ctx, M68K_LM_TIME) - 0x119ACA00u;
	check(v == 1 || v == 2, "a byte write replaces one byte of Time and keeps the others current");
	// Ticks was not disturbed by the writes to Time
	v = guest_read32(ctx, M68K_LM_TICKS);
	check(v >= 0x01020304u && v < 0x01020304u + 120, "Ticks goes on after Time was written");
	// the offsets are in the private tail, above every global
	check(M68K_LM_PRIVATE >= 0x2000 && M68K_LM_TICKS_OFFSET + 4 <= M68K_LM_TIME_OFFSET && M68K_LM_TIME_OFFSET + 4 <= M68K_LM_TIME_ZONE
		&& M68K_LM_TIME_ZONE + 4 <= M68K_LOWMEM_SIZE,
		"the clock's offsets are in the private tail");
}

#ifdef __linux__
static pid_t sender_target;
static uint32_t sender_address;
static void* send_segv(void* arg)
{
	(void) arg;
	sleep_ms(2);
	siginfo_t info;
	memset(&info, 0, sizeof(info));
	info.si_signo = SIGSEGV;
	info.si_code = SI_QUEUE;
	info.si_addr = G(sender_address);
	syscall(SYS_rt_tgsigqueueinfo, getpid(), sender_target, SIGSEGV, &info);
	return NULL;
}
#endif

#ifndef __linux__
static pthread_t foreign_thread;
static void send_foreign_segv(int sig)
{
	(void) sig;
	pthread_kill(foreign_thread, SIGSEGV);
}
#endif

#ifdef M68K_TEST_WINDOW
// A timer signal's handler that touches a page of the host: a fault while the 68k code runs, that is not the guest's
static volatile uintptr_t touch_address;
static void touch_handler(int sig)
{
	(void) sig;
	*(volatile uint8_t*) touch_address = 1;
}

#endif

// An address that is mapped, not readable
static void* guard_page(uint32_t at)
{
	check(mprotect(G(at), page, PROT_NONE) == 0, "making a page inaccessible");
	return G(at);
}

static void unguard_page(uint32_t at)
{
	mprotect(G(at), page, PROT_READ | PROT_WRITE);
}

// A host fault in a memory access ends the run with FAULT, at the instruction, with the registers as before it
static void test_faults(m68k_ctx* ctx)
{
	const uint32_t bad = DATA + 0x10000;
	guard_page(bad);
	// MOVEQ #5,D0; MOVE.L #$AAAAAAAA,D1; MOVEA.L #bad+8,A0; MOVE.L (A0)+,D1; MOVEQ #7,D2; end
	PUT(CODE, 0x7005, 0x223C, 0xAAAA, 0xAAAA, 0x207C, HI(bad + 8), LO(bad + 8), 0x2218, 0x7407, END);
	regs_init(REGS_A, CODE, STACK_A, 0);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4), "a long read of an inaccessible page is FAULT, size 4");
	check(m68k_fault_address(ctx) == bad + 8, "the fault address is the address of the access");
	check(pc(REGS_A) == CODE + 14, "the fault's pc is the faulting instruction");
	check(d(REGS_A, 0) == 5 && d(REGS_A, 1) == 0xAAAAAAAAu && d(REGS_A, 2) == 0, "D registers are as before the instruction");
	check(a(REGS_A, 0) == bad + 8, "the post-increment is rolled back");
	check(a(REGS_A, 7) == STACK_A && (sr(REGS_A) & 0xFF00) == 0x2000, "A7 and the mode of SR are as before");
	// the cause repaired, the same block runs on from the instruction
	unguard_page(bad);
	memcpy(G(bad + 8), "\x01\x02\x03\x04", 4);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 1) == 0x01020304u && a(REGS_A, 0) == bad + 12 && d(REGS_A, 2) == 7,
		"after the repair the run goes on from the faulting instruction");

	// a write, a byte read, a word read
	static const struct { uint16_t op; uint32_t size; const char* what; } kinds[] = {
		{ 0x3080, 2 | M68K_FAULT_WRITE, "MOVE.W D0,(A0)" },
		{ 0x1010, 1, "MOVE.B (A0),D0" },
		{ 0x3010, 2, "MOVE.W (A0),D0" },
		{ 0x2080, 4 | M68K_FAULT_WRITE, "MOVE.L D0,(A0)" },
	};
	for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		guard_page(bad);
		PUT(CODE, 0x207C, HI(bad + 0x20), LO(bad + 0x20), kinds[i].op, END);
		regs_init(REGS_A, CODE, STACK_A, 0);
		ev = m68k_run(ctx, REGS_A, 0);
		char what[80];
		snprintf(what, sizeof(what), "%s on an inaccessible page: FAULT with its size and direction", kinds[i].what);
		check(ev == M68K_EVENT(M68K_EVENT_FAULT, kinds[i].size) && pc(REGS_A) == CODE + 6 && m68k_fault_address(ctx) == bad + 0x20, what);
		unguard_page(bad);
	}

	// a register block that cannot be read is a FAULT of size 4 at its address
	guard_page(bad);
	ev = m68k_run(ctx, bad, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4) && m68k_fault_address(ctx) == bad, "an unreadable register block is a FAULT of a long word");
	unguard_page(bad);

	// an address that is not mapped at all
	const uint32_t gone = DATA + 0x20000;
	check(unmap(gone, page) == 0, "unmapping a page");
	PUT(CODE, 0x2039, HI(gone + 4), LO(gone + 4), END);
	ev = run_code(ctx, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4) && m68k_fault_address(ctx) == gone + 4 && pc(REGS_A) == CODE, "an unmapped address is a FAULT too");
	// the code itself: a run that starts at an unmapped pc leaves the block as it is, a jump there is the jump's fault
	regs_init(REGS_B, gone, STACK_B, 0);
	uint8_t block[sizeof(struct m68k_regs)];
	memcpy(block, G(REGS_B), sizeof(block));
	ev = m68k_run(ctx, REGS_B, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(ctx) == gone, "a run that starts at an unmapped pc is a FAULT");
	check(memcmp(block, G(REGS_B), sizeof(block)) == 0, "and leaves the registers as the caller had them");
	PUT(CODE, 0x7003, JMPL, HI(gone), LO(gone));
	ev = run_code(ctx, 0);
	check(ev == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(ctx) / 4 * 4 == gone && pc(REGS_A) == CODE + 2 && d(REGS_A, 0) == 3,
		"a jump to an unmapped pc is a FAULT at the jump");
	check(map(gone, page) == G(gone), "mapping the page again");

	// SIGBUS: a file mapping that the file no longer covers
#ifdef __APPLE__
	// no memfd_create here: a file that is gone from the directory as soon as it is open
	char bus_path[512];
	const char* tmpdir = getenv("TMPDIR");
	snprintf(bus_path, sizeof(bus_path), "%s/m68k_engine_bus_%ld", tmpdir && tmpdir[0] ? tmpdir : ".", (long) getpid());
	const int fd = open(bus_path, O_RDWR | O_CREAT | O_EXCL, 0600);
	if (fd >= 0)
		unlink(bus_path);
#else
	const int fd = memfd_create("m68k-engine-test", 0);
#endif
	const uint32_t bus = DATA + 0x30000;
	if (fd >= 0 && ftruncate(fd, page) == 0
		&& mmap(G(bus), page, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0) == G(bus)
		&& ftruncate(fd, 0) == 0)
	{
		PUT(CODE, 0x2039, HI(bus), LO(bus), END);
		ev = run_code(ctx, 0);
#ifdef __APPLE__
		// Darwin gives SIGBUS for any inaccessible page, so the engine never marks one (emu_m68k.h, M68K_FAULT_BUS)
		check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4) && m68k_fault_address(ctx) == bus, "a SIGBUS is a FAULT at its address, unmarked");
		named_skip("a SIGBUS is marked M68K_FAULT_BUS (Darwin raises SIGBUS for PROT_NONE and read-only pages too)");
#else
		check(ev == M68K_EVENT(M68K_EVENT_FAULT, 4 | M68K_FAULT_BUS) && m68k_fault_address(ctx) == bus, "a SIGBUS is a FAULT, marked as one");
#endif
		map(bus, page);
	}
	else
	{
		printf("SKIP: cannot set up a SIGBUS\n");
	}
	if (fd >= 0)
		close(fd);

	// consecutive runs after faults, and a block that runs while another one waits at a NATIVE event
	guard_page(bad);
	PUT(CODE, 0x7001, JSRL, HI(STUB(5)), LO(STUB(5)), 0x5280, END);   // MOVEQ #1,D0; JSR stub 5; ADDQ.L #1,D0; end
	regs_init(REGS_A, CODE, STACK_A, 0);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, 5), "the first block waits at a NATIVE event");
	PUT(CODE_B, 0x2039, HI(bad), LO(bad), END);
	regs_init(REGS_B, CODE_B, STACK_B, 0);
	check(m68k_run(ctx, REGS_B, 0) == M68K_EVENT(M68K_EVENT_FAULT, 4), "the second block faults");
	check(m68k_run(ctx, REGS_B, 0) == M68K_EVENT(M68K_EVENT_FAULT, 4), "and faults again from the same registers");
	wr32(REGS_A + 64, rd32(a(REGS_A, 7)));
	wr32(REGS_A + 32 + 4 * 7, a(REGS_A, 7) + 4);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 2, "the first block goes on after the faults");
	unguard_page(bad);
	m68k_ctx* other = create(M68K_MODEL_68000);
	if (other)
	{
		guard_page(bad);
		PUT(CODE, 0x2039, HI(bad), LO(bad), END);
		// a 68000 has a 16-bit bus: its long word is two accesses of a word
		check(run_code(other, 0) == M68K_EVENT(M68K_EVENT_FAULT, 2), "another engine faults too, by the word");
		unguard_page(bad);
		m68k_destroy(other);
	}

	// outside a run the guard is off: a fault of the host reaches the handler that was there before the engine, even right
	// after a run, whose guard must be gone by then
	watched = (uintptr_t) G(bad);
	guard_page(bad);
	PUT(CODE, END);
	run_code(ctx, 0);
	*(volatile uint8_t*) G(bad) = 1;
	check(prev_faults == 1 && prev_fault_address == (uintptr_t) G(bad), "a host fault outside a run goes to the previous handler");

	// inside a run, a signal that is not a fault goes to the previous handler too, and the run goes on
#ifdef __linux__
	// one that another thread queues, with the address of a fault in its siginfo, which one that the kernel raised could not have
	sender_target = (pid_t) syscall(SYS_gettid);
	sender_address = bad + 0x100;
	pthread_t sender;
	check(pthread_create(&sender, NULL, send_segv, NULL) == 0, "starting a thread");
	PUT(CODE, 0x60FE);   // BRA.S *
	ev = run_code(ctx, 4000000);
	pthread_join(sender, NULL);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0), "a SIGSEGV that no fault caused does not end the run");
	check(prev_others == 1, "the previous handler saw it");
#else
	// Darwin has no queued signals with an address. A SIGSEGV that a thread sends to itself with pthread_kill, here right after
	// a hard fault, arrives with si_code 2 and si_addr 0, so this covers the range check for an address of 0 and the run going
	// on. A stale address, the case that the SIGBUS-only rule is for, is m68k_engine_signals.c's.
	prev_others = 0;
	prev_faults = 0;
	watched = (uintptr_t) G(bad);
	guard_page(bad);
	PUT(CODE, 0x60FE);   // BRA.S *
	regs_init(REGS_A, CODE, STACK_A, 0);
	foreign_thread = pthread_self();
	signal(SIGALRM, send_foreign_segv);
	*(volatile uint8_t*) G(bad) = 1;
	expect_foreign = 1;
	// the timer starts after the fault and runs out while the code spins, whatever the speed of the host
	struct itimerval foreign_timer = { { 0, 0 }, { 0, 20000 } };
	setitimer(ITIMER_REAL, &foreign_timer, NULL);
	ev = m68k_run(ctx, REGS_A, 40000000);
	expect_foreign = 0;
	signal(SIGALRM, SIG_DFL);
	check(prev_faults == 1, "the host fault right before the run went to the previous handler");
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0), "a SIGSEGV that no fault caused does not end the run");
	check(prev_others == 1, "the previous handler saw it");
#endif

#ifdef M68K_TEST_WINDOW
	// inside a run, a fault of the host that is outside the range of the guest's addresses is not the engine's: the page below
	// the window, one of the block below 0x10000 (not mapped, it stands in for the low memory) and the page after the 4 GiB.
	// A timer's handler touches it while the 68k code spins, so that the thread has a guard.
	const uintptr_t outside[] = { (uintptr_t) G(0) - page, (uintptr_t) G(0x100) / page * page, (uintptr_t) G(0xFFFFFFFFu) / page * page + page };
	for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++)
	{
		const uintptr_t at = outside[i];
		char what[100];
		snprintf(what, sizeof(what), "a host fault at window %+lld during a run is not the engine's, and the run goes on",
			(long long) ((intptr_t) at - (intptr_t) G(0)));
		watched = at;
		prev_faults = 0;
		touch_address = at;
		signal(SIGALRM, touch_handler);
		struct itimerval timer = { { 0, 0 }, { 0, 2000 } };
		setitimer(ITIMER_REAL, &timer, NULL);
		PUT(CODE, 0x60FE);   // BRA.S *
		ev = run_code(ctx, 4000000);
		check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && prev_faults == 1, what);
		mprotect((void*) at, page, PROT_NONE);
	}
	signal(SIGALRM, SIG_DFL);
#endif
}

// A STOP that begins with T1 set is followed by a trace exception, which ends the stopped state (M68000 Family Programmer's
// Reference Manual, STOP, whose text swaps the names: by its figure 1-8, T1 = 1 and T0 = 0 is what traces every
// instruction). The exception stacks the SR that the STOP loaded and the address after it. T1 in the operand
// alone traces nothing: the CPU stays stopped. The frame has 6 bytes on a 68000, 8 on a 68010 (format 0), and 12 on the later
// models (format 2), with the address of the STOP.
static void test_stop_trace(uint32_t model, uint32_t frame)
{
	static const struct { const char* name; uint16_t before, operand; int traced; } cases[] = {
		{ "T1 before, not after", 0xA000, 0x2300, 1 },
		{ "T1 before and after", 0xA000, 0xA300, 1 },
		{ "T1 before, and the operand leaves supervisor mode", 0xA000, 0x0000, 1 },
		{ "T1 only in the operand", 0x2000, 0xA300, 0 },
		{ "no T1", 0x2000, 0x2300, 0 },
	};
	m68k_ctx* ctx = create(model);
	char what[160];
	if (!ctx)
		return;
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #-1,D5; JMP stub 0
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		wr32(LOWMEM + 0x24, HANDLER);   // vector 9, trace
		PUT(CODE, 0x4E72, cases[i].operand, 0x7C01, JMPL, HI(STUB(0)), LO(STUB(0)));   // STOP; MOVEQ #1,D6; JMP stub 0
		memset(G(STACK_A - 16), 0xEE, 16);
		regs_init(REGS_A, CODE, STACK_A, 0);
		wr16(REGS_A + 68, cases[i].before);
		wr32(REGS_A + 72, STACK_B);   // usp
		const uint32_t ev = m68k_run(ctx, REGS_A, 100);   // a CPU that neither stops nor goes on ends too
		int ok = d(REGS_A, 6) == 0;   // the instruction after the STOP never runs
		if (cases[i].traced)
			ok = ok && ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu && ssp(REGS_A) == STACK_A - frame
				&& rd16(STACK_A - frame) == cases[i].operand && rd32(STACK_A - frame + 2) == CODE + 4
				&& (frame < 8 || rd16(STACK_A - frame + 6) == (frame == 12 ? 0x2024 : 0x0024))
				&& (frame < 12 || rd32(STACK_A - frame + 8) == CODE)
				&& rd16(REGS_A + 68) == ((cases[i].operand & 0x0700) | 0x2008);   // T1 off, supervisor; N is the handler's MOVEQ
		else
			ok = ok && ev == M68K_EVENT(M68K_EVENT_HALT, 1) && d(REGS_A, 5) == 0 && pc(REGS_A) == CODE + 4
				&& ssp(REGS_A) == STACK_A && rd16(REGS_A + 68) == cases[i].operand;
		snprintf(what, sizeof(what), "model %u, STOP and trace: %s", model, cases[i].name);
		check(ok, what);
		if (!cases[i].traced || !(cases[i].operand & 0x2000))
			continue;
		wr32(LOWMEM + 0x24, HANDLER + 0x100);
		PUT(HANDLER + 0x100, 0x5287, 0x4E73);   // ADDQ.L #1,D7; RTE
		regs_init(REGS_A, CODE, STACK_A, 0);
		wr16(REGS_A + 68, cases[i].before);
		// the handler returns to the instruction after the STOP; with T1 in the operand that one and the JMP are traced too
		snprintf(what, sizeof(what), "model %u, STOP and trace: %s, and the handler returns", model, cases[i].name);
		check(m68k_run(ctx, REGS_A, 100) == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 6) == 1
			&& d(REGS_A, 7) == (cases[i].operand & 0x8000 ? 3 : 1) && ssp(REGS_A) == STACK_A
			&& rd16(REGS_A + 68) == cases[i].operand, what);
	}
	m68k_destroy(ctx);
}

// The budget ends right after an instruction that leaves something to the CPU's next step: STOP, or an instruction that is
// traced. The next run of the block takes it up (struct m68k_regs, pending), whatever other blocks ran on the context between
// them, and every other event leaves nothing behind. Every run has a budget, so that an engine that goes wrong ends.
#define PENDING(regs) rd16((regs) + (uint32_t) offsetof(struct m68k_regs, pending))
#define SET_PENDING(regs, v) wr16((regs) + (uint32_t) offsetof(struct m68k_regs, pending), (v))
#define TRACE_ADDRESS(regs) rd32((regs) + (uint32_t) offsetof(struct m68k_regs, trace_address))
#define RUNS 100u
#define POLL M68K_EVENT(M68K_EVENT_POLL, 0)
#define HALT M68K_EVENT(M68K_EVENT_HALT, 1)
#define RETURN M68K_EVENT(M68K_EVENT_RETURN, 0)

// a block that starts at `at` with SR `status`, and no address of a traced instruction that a run could have left
static void pending_init(uint32_t regs, uint32_t at, uint32_t sp, uint16_t status)
{
	regs_init(regs, at, sp, 0);
	wr16(regs + 68, status);
	wr32(regs + (uint32_t) offsetof(struct m68k_regs, trace_address), 0xEEEEEEEEu);
	memset(G(sp - 16), 0xEE, 16);
}

// whether the trace exception of the instruction at `traced` was taken: SR and pc in its frame are `status` and `next`
static int trace_frame(uint32_t sp, uint32_t frame, uint16_t status, uint32_t next, uint32_t traced)
{
	return rd16(sp - frame) == status && rd32(sp - frame + 2) == next
		&& (frame < 8 || rd16(sp - frame + 6) == (frame == 12 ? 0x2024 : 0x0024)) && (frame < 12 || rd32(sp - frame + 8) == traced);
}

static void pending_check(int ok, uint32_t model, const char* what)
{
	char text[200];
	snprintf(text, sizeof(text), "model %u, end of a budget: %s", model, what);
	check(ok, text);
}

static void test_budget_pending(uint32_t model, uint32_t frame)
{
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	const int later = model >= M68K_MODEL_68020;
	wr32(LOWMEM + 0x24, HANDLER);   // vector 9, trace
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #-1,D5; JMP stub 0

	// STOP is the last instruction of the budget: POLL now, HALT next, and only then the instruction after it
	PUT(CODE, 0x4E72, 0x2300, 0x7C01, JMPL, HI(STUB(0)), LO(STUB(0)));   // STOP #$2300; MOVEQ #1,D6; JMP stub 0
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	pending_check(m68k_run(ctx, REGS_A, 1) == POLL && pc(REGS_A) == CODE + 4 && PENDING(REGS_A) == M68K_PENDING_STOP
		&& TRACE_ADDRESS(REGS_A) == 0xEEEEEEEEu, model, "STOP is POLL, with the STOP pending and no trace address");
	pending_check(m68k_run(ctx, REGS_A, 1) == HALT && pc(REGS_A) == CODE + 4 && d(REGS_A, 6) == 0 && sr(REGS_A) == 0x2300
		&& PENDING(REGS_A) == 0, model, "the next run is HALT, after the STOP, and leaves nothing pending");
	pending_check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 6) == 1, model, "a run after the HALT goes on");
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	m68k_run(ctx, REGS_A, 1);
	SET_PENDING(REGS_A, 0);
	pending_check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 6) == 1, model, "a caller that clears `pending` ends the STOP");

	// the traced instruction is a branch, so that its address does not follow from pc; T1 and T0 are what they were at its start
	static const struct { const char* name; uint16_t before, after; uint16_t code[4]; uint32_t next; int t0; } traced[] = {
		{ "a traced BRA", 0xA000, 0xA000, { 0x6000, 0x001E, NOP, NOP }, 0x20, 0 },
		{ "a traced BRA with T0", 0x6000, 0x6000, { 0x6000, 0x001E, NOP, NOP }, 0x20, 1 },
		{ "a traced MOVE to SR that clears T1", 0xA000, 0x2000, { 0x46FC, 0x2000, NOP, NOP }, 4, 0 },
		{ "a traced STOP", 0xA000, 0x2300, { 0x4E72, 0x2300, NOP, NOP }, 4, 0 },
	};
	for (size_t i = 0; i < sizeof(traced) / sizeof(traced[0]); i++)
	{
		const int stop = traced[i].code[0] == 0x4E72;
		char what[160];
		if (traced[i].t0 && !later)
			continue;
		put(CODE, traced[i].code, 4);
		PUT(CODE + traced[i].next, 0x7C01, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #1,D6; JMP stub 0
		// a second block that is traced too, somewhere else, and one that stops: whose turn comes between the two runs
		PUT(CODE_B, 0x6000, 0x003E);   // BRA CODE_B + $40
		PUT(CODE_B + 0x40, 0x7E01, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #1,D7; JMP stub 0
		pending_init(REGS_A, CODE, STACK_A, traced[i].before);
		pending_init(REGS_B, CODE_B, STACK_B, 0xA000);
		snprintf(what, sizeof(what), "%s is POLL before its trace exception, which is pending", traced[i].name);
		pending_check(m68k_run(ctx, REGS_A, 1) == POLL && pc(REGS_A) == CODE + traced[i].next && a(REGS_A, 7) == STACK_A
			&& sr(REGS_A) == traced[i].after && TRACE_ADDRESS(REGS_A) == CODE
			&& PENDING(REGS_A) == (M68K_PENDING_TRACE | (stop ? M68K_PENDING_STOP : 0)), model, what);
		snprintf(what, sizeof(what), "%s, then another block, which does not take its trace exception but has its own", traced[i].name);
		pending_check(m68k_run(ctx, REGS_B, 1) == POLL && PENDING(REGS_B) == M68K_PENDING_TRACE && TRACE_ADDRESS(REGS_B) == CODE_B
			&& pc(REGS_B) == CODE_B + 0x40 && d(REGS_B, 5) == 0, model, what);
		snprintf(what, sizeof(what), "%s, then the exception comes first in the next run, with its frame", traced[i].name);
		pending_check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 5) == 0xFFFFFFFFu && d(REGS_A, 6) == 0
			&& ssp(REGS_A) == STACK_A - frame && trace_frame(STACK_A, frame, traced[i].after, CODE + traced[i].next, CODE)
			&& PENDING(REGS_A) == 0, model, what);
		snprintf(what, sizeof(what), "%s, and the other block's exception is still its own", traced[i].name);
		pending_check(m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 5) == 0xFFFFFFFFu && d(REGS_B, 7) == 0
			&& trace_frame(STACK_B, frame, 0xA000, CODE_B + 0x40, CODE_B), model, what);
	}

	// one block stopped, the other one not: the STOP is the block's, not the context's
	PUT(CODE, 0x4E72, 0x2000, 0x7C01, JMPL, HI(STUB(0)), LO(STUB(0)));
	PUT(CODE_B, NOP, 0x7E01, JMPL, HI(STUB(0)), LO(STUB(0)));
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
	int ok = m68k_run(ctx, REGS_A, 1) == POLL && m68k_run(ctx, REGS_B, 1) == POLL && PENDING(REGS_B) == 0
		&& m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 7) == 1 && m68k_run(ctx, REGS_A, RUNS) == HALT && d(REGS_A, 6) == 0;
	pending_check(ok, model, "a block that is stopped does not stop another one, and stays stopped");

	// what is not a M68K_PENDING_* bit means nothing
	const uint16_t unknown = (uint16_t) ~(M68K_PENDING_STOP | M68K_PENDING_TRACE | M68K_PENDING_HALTED | M68K_PENDING_FPU);
	pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
	SET_PENDING(REGS_B, unknown);
	pending_check(m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 7) == 1 && PENDING(REGS_B) == 0, model, "unknown bits are ignored");
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	m68k_run(ctx, REGS_A, 1);
	SET_PENDING(REGS_A, unknown | PENDING(REGS_A));
	pending_check(m68k_run(ctx, REGS_A, RUNS) == HALT && PENDING(REGS_A) == 0, model, "unknown bits next to a pending STOP are ignored");

	// Every end of a run but a POLL leaves nothing, also after a traced instruction, and no run but one that ends with a trace
	// exception pending touches what is after the first 192 bytes: here a page that is not accessible
	const uint32_t bad = DATA + 0x10000, small = bad - (uint32_t) offsetof(struct m68k_regs, trace_address);
	const struct { const char* name; uint16_t status, code[3]; uint32_t at, budget, event; uint16_t pending; } ends[] = {
		{ "HALT", 0x2000, { 0x4E72, 0xA000, NOP }, CODE, RUNS, HALT, 0 },
		{ "RETURN with T1 set", 0xA000, { NOP, NOP, NOP }, STUB(0), RUNS, RETURN, 0 },
		{ "NATIVE with T1 set", 0xA000, { NOP, NOP, NOP }, STUB(3), RUNS, M68K_EVENT(M68K_EVENT_NATIVE, 3), 0 },
		{ "FAULT with T1 set", 0xA000, { 0x3010, NOP, NOP }, CODE, RUNS, M68K_EVENT(M68K_EVENT_FAULT, 2), 0 },   // MOVE.W (A0),D0
		{ "POLL with nothing pending", 0x2000, { NOP, NOP, NOP }, CODE, 1, POLL, 0 },
		{ "POLL with a STOP pending", 0x2000, { 0x4E72, 0xA000, NOP }, CODE, 1, POLL, M68K_PENDING_STOP },
	};
	guard_page(bad);
	for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++)
	{
		char what[160];
		memset(G(small), 0, bad - small);
		put(CODE, ends[i].code, 3);
		wr32(small + 32, bad + 64);   // a0
		wr32(small + 32 + 4 * 7, STACK_A);
		wr32(small + 64, ends[i].at);
		wr16(small + 68, ends[i].status);
		wr32(small + 76, STACK_A);
		snprintf(what, sizeof(what), "%s stores what is pending and nothing after the first 192 bytes", ends[i].name);
		running = what;
		const uint32_t ev = m68k_run(ctx, small, ends[i].budget);
		running = NULL;
		pending_check(ev == ends[i].event && PENDING(small) == ends[i].pending, model, what);
	}
	pending_check(m68k_run(ctx, small, RUNS) == HALT, model, "a pending STOP is read without what is after the first 192 bytes");
	unguard_page(bad);

	// a pending trace exception whose frame cannot be written is a FAULT, and gone: a run after the repair goes on at pc
	for (int stop = 0; stop < 2; stop++)
	{
		PUT(CODE, stop ? 0x4E72 : 0x46FC, 0x2000, 0x7C01, JMPL, HI(STUB(0)), LO(STUB(0)));   // STOP or MOVE to SR, #$2000; MOVEQ #1,D6; JMP stub 0
		pending_init(REGS_A, CODE, bad + 64, 0xA000);
		ok = m68k_run(ctx, REGS_A, 1) == POLL && (PENDING(REGS_A) & M68K_PENDING_TRACE);
		guard_page(bad);
		ok = ok && M68K_EVENT_KIND(m68k_run(ctx, REGS_A, RUNS)) == M68K_EVENT_FAULT && PENDING(REGS_A) == 0 && pc(REGS_A) == CODE + 4
			&& a(REGS_A, 7) == bad + 64;
		unguard_page(bad);
		ok = ok && m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 6) == 1 && d(REGS_A, 5) == 0;
		pending_check(ok, model, stop ? "a traced STOP whose frame faults is a FAULT, then goes on" : "a trace exception whose frame faults is a FAULT, then goes on");
	}

	// the instruction after the STOP need not be mapped: a 68000 has not fetched it when it stops, and it never runs
	if (model == M68K_MODEL_68000)
	{
		PUT(bad - 4, 0x4E72, 0x2000);
		guard_page(bad);
		pending_init(REGS_A, bad - 4, STACK_A, 0x2000);
		pending_check(m68k_run(ctx, REGS_A, 1) == POLL && m68k_run(ctx, REGS_A, RUNS) == HALT && pc(REGS_A) == bad, model,
			"a STOP before a page that is not accessible");
		unguard_page(bad);
	}
	m68k_destroy(ctx);
}

#if defined(M68K_JIT) && !defined(M68K_TEST_WINDOW)
// whether this run must have compiled code for `model`: a JIT with the switch not 0, and a model that gets one
static int jit_expected(uint32_t model)
{
	const char* env = getenv("DARLING_M68K_JIT");
	return (!env || strcmp(env, "0") != 0) && model >= M68K_MODEL_68020;
}
#else
static int jit_expected(uint32_t model)
{
	(void) model;
	return 0;
}
#endif

// A program with traced instructions of several kinds does the same in one run and in slices of any budget, with a traced
// block of its own between the slices. The trace handler writes each frame to memory.
// With `hot` the program starts with a loop of 400 rounds (800 instructions), then MOVE USP, which is never compiled and so ends the
// block. With the JIT on (base 0 only: a window has none) the loop is compiled, in blocks that the budget decides: a slice starts
// wherever the last one ended, so a budget of 1 can run a block of one instruction (the DBRA), and one of 2 or more runs the ADDQ and
// the DBRA together. The STOP and the trace exceptions that follow must come out the same as after the interpreter alone, whatever the
// slices. Every slice runs at most its budget of instructions, and all slices together run as many as the one run does: a compiled block
// that is entered with fewer instructions left than it has would run past the budget and be seen there. A 68020 or later gets a JIT
// (m68k_create_window makes none for the two older models)
static void test_budget_slices(uint32_t model, int hot)
{
	enum { LOG = 512, SLICES = 5000 };
	static uint8_t log_one[LOG], block_one[sizeof(struct m68k_regs)];
	uint64_t total_one = 0;
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	wr32(LOWMEM + 0x24, HANDLER);           // vector 9, trace
	wr32(LOWMEM + 0x80, HANDLER + 0x100);   // TRAP #0
	// ADDQ.L #1,D7; MOVE.W (SP),(A1)+; MOVE.L 2(SP),(A1)+; MOVE.L 8(SP),(A1)+; RTE. (a short frame has nothing at 8, but the
	// stack is the same in all runs)
	PUT(HANDLER, 0x5287, 0x32D7, 0x22EF, 0x0002, 0x22EF, 0x0008, 0x4E73);
	PUT(HANDLER + 0x100, 0x4E73);   // RTE
	const uint32_t at = hot ? CODE + 12 : CODE;
	if (hot)
		PUT(CODE, 0x383C, 0x018F, 0x5285, 0x51CC, 0xFFFC, 0x4E68);   // MOVE.W #399,D4; ADDQ.L #1,D5; DBRA D4,*-2; MOVE USP,A0
	PUT(at, 0x46FC, 0xA000,         // MOVE #$A000,SR
		0x7202,                     // MOVEQ #2,D1
		0x51C9, 0xFFFE,             // DBRA D1,*
		0x6002, ILLEGAL,            // BRA.S over the ILLEGAL
		0x4E40,                     // TRAP #0
		0x4E72, 0xA300,             // STOP #$A300, traced
		0x46FC, 0x6000,             // MOVE #$6000,SR, traced; T0 from here on (a 68000 and a 68010 do not have it)
		0x7C01, 0x6002, ILLEGAL,    // MOVEQ #1,D6; BRA.S over the ILLEGAL
		0x4E72, 0x2000);            // STOP #$2000, not traced
	PUT(CODE_B, 0x60FE);            // BRA *
	static const uint32_t budgets[] = { 0, 1, 2, 3, 4, 5, 7, 64 };
	for (size_t bi = 0; bi < sizeof(budgets) / sizeof(budgets[0]); bi++)
	{
		const uint32_t budget = budgets[bi];
		if (!hot && budget > 7)   // the short program is shorter than a slice of 64
			continue;
		uint32_t ev = POLL, slices = 0, wrong = 0;
		uint64_t total = 0;
		uint64_t blocks = 0, compiled = 0, compiled_before = 0;
		char what[160];
		const int jit_wanted = hot && jit_expected(model);
		if (jit_wanted)
			m68k_jit_stats(ctx, &blocks, &compiled_before);
		memset(G(DATA), 0, 2 * LOG);
		pending_init(REGS_A, hot ? CODE : at, STACK_A, 0x2000);
		wr32(REGS_A + 32 + 4, DATA);         // a1
		pending_init(REGS_B, CODE_B, STACK_B, 0xA000);
		wr32(REGS_B + 32 + 4, DATA + LOG);   // its log goes to the end of the page and further, away from the other
		for (; ev == POLL && slices < SLICES; slices++)
		{
			const uint64_t before = m68k_instructions(ctx);
			ev = m68k_run(ctx, REGS_A, budget ? budget : SLICES);
			const uint64_t ran = m68k_instructions(ctx) - before;
			total += ran;
			wrong += budget && ran > budget;
			if (budget)
				m68k_run(ctx, REGS_B, 1);
		}
		wr32(REGS_A + (uint32_t) offsetof(struct m68k_regs, trace_address), 0);
		if (budget == 0)
		{
			// one frame each for MOVEQ, the 3 rounds of DBRA, BRA, TRAP (after its handler has returned on some models, before it on
			// others) or nothing for it, STOP and MOVE, and with T0 for the second BRA
			memcpy(log_one, G(DATA), LOG);
			memcpy(block_one, G(REGS_A), sizeof(block_one));
			total_one = total;
			snprintf(what, sizeof(what), "the %sprogram in one run ends at its STOP, with %u trace exceptions", hot ? "hot " : "", d(REGS_A, 7));
			pending_check(ev == HALT && d(REGS_A, 6) == 1 && d(REGS_A, 7) == (model >= M68K_MODEL_68020 ? 9u : 8u) && (!hot || d(REGS_A, 5) == 400), model, what);
			if (jit_wanted)
				check(m68k_jit_stats(ctx, &blocks, &compiled) && compiled > compiled_before + 300, "the hot loop before the STOP ran in compiled code");
#if defined(M68K_JIT) && !defined(M68K_TEST_WINDOW)
			else if (hot && model < M68K_MODEL_68020)
				check(!m68k_jit_stats(ctx, &blocks, &compiled), "a 68000 or 68010 has no JIT");
#endif
			continue;
		}
		snprintf(what, sizeof(what), "a %sprogram in slices of %u with another block between them does what it does in one run", hot ? "hot " : "", budget);
		pending_check(ev == HALT && slices > 1 && wrong == 0 && total == total_one && memcmp(log_one, G(DATA), LOG) == 0
			&& memcmp(block_one, G(REGS_A), sizeof(block_one)) == 0, model, what);
		if (jit_wanted && budget >= 2)
			check(m68k_jit_stats(ctx, &blocks, &compiled) && compiled > compiled_before + 300, "and the slices of 2 or more ran the loop in compiled code");
	}
	m68k_destroy(ctx);
}

// An FPU exception that an instruction raises waits for the next FPU instruction. It is the block's that raised it, through
// every event and whatever other blocks do on the context (struct m68k_regs, M68K_PENDING_FPU).
#define FPU_VECTOR(regs) ((PENDING(regs) & M68K_PENDING_FPU) >> 8)
#define DZ 50u
#define OPERR 52u
#define OVFL 53u
#define FNOP 0xF280, 0x0000
#define FMOVE_FPCR(v) 0xF23C, 0x9000, 0x0000, (v)   // FMOVE.L #v,FPCR
#define FMOVE_FP0(v) 0xF23C, 0x4000, (uint16_t) ((v) < 0 ? 0xFFFF : 0), (uint16_t) (v)   // FMOVE.L #v,FP0
#define FDIV_0 0xF23C, 0x4020, 0x0000, 0x0000       // FDIV.L #0,FP0
#define FSQRT_FP0 0xF200, 0x0004                    // FSQRT.X FP0
#define TO_STUB(n) JMPL, HI(STUB(n)), LO(STUB(n))
// the code at CODE raises DZ with its third instruction, and goes on at RAISED
#define RAISE_DZ FMOVE_FPCR(0x0400), FMOVE_FP0(1), FDIV_0
#define RAISED (CODE + 24)

// whether the FPU exception `vector` was taken by the instruction at `at`: a frame of format 0
static int fpu_frame(uint32_t sp, uint32_t vector, uint32_t at)
{
	return rd16(sp - 8) == 0x2000 && rd32(sp - 6) == at && rd16(sp - 2) == 4 * vector;
}

static void fpu_vectors(void)
{
	for (uint32_t v = 48; v < 55; v++)
		wr32(LOWMEM + 4 * v, HANDLER);
	PUT(HANDLER, 0x3A2F, 0x0006, TO_STUB(0));   // MOVE.W 6(SP),D5; JMP stub 0
}

static void fpu_check(int ok, uint32_t model, const char* what)
{
	char text[200];
	snprintf(text, sizeof(text), "model %u, FPU exception: %s", model, what);
	check(ok, text);
}

static void test_fpu_pending(uint32_t model)
{
	m68k_ctx* ctx = create(model);
	const uint32_t bad = DATA + 0x10000;
	int ok;
	if (!ctx)
		return;
	fpu_vectors();

	// what every kind of event leaves, with another block that raises its own exception between the two runs
	static const struct { const char* name; uint16_t code[3]; uint32_t budget, event; } ends[] = {
		{ "POLL", { NOP, NOP, NOP }, 3, M68K_EVENT(M68K_EVENT_POLL, 0) },
		{ "NATIVE", { JMPL, 0, 3 }, RUNS, M68K_EVENT(M68K_EVENT_NATIVE, 3) },
		{ "RETURN", { JMPL, 0, 0 }, RUNS, M68K_EVENT(M68K_EVENT_RETURN, 0) },
		{ "HALT", { 0x4E72, 0x2000, NOP }, RUNS, M68K_EVENT(M68K_EVENT_HALT, 1) },
		{ "FAULT", { 0x3010, NOP, NOP }, RUNS, M68K_EVENT(M68K_EVENT_FAULT, 2) },   // MOVE.W (A0),D0
	};
	for (size_t i = 0; i < sizeof(ends) / sizeof(ends[0]); i++)
	{
		char what[160];
		PUT(CODE, RAISE_DZ);
		put(RAISED, ends[i].code, 3);
		if (ends[i].code[0] == JMPL)
			wr32(RAISED + 2, STUB(ends[i].code[2]));
		PUT(RAISED + 6, FNOP, 0x7C01, TO_STUB(0));   // FNOP; MOVEQ #1,D6; JMP stub 0
		PUT(CODE_B, FMOVE_FPCR(0x2000), FMOVE_FP0(-1), FSQRT_FP0, FNOP, 0x7E01, TO_STUB(0));   // and MOVEQ #1,D7
		pending_init(REGS_A, CODE, STACK_A, 0x2000);
		pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
		wr32(REGS_A + 32, bad);
		guard_page(bad);
		const uint32_t ev = m68k_run(ctx, REGS_A, ends[i].budget);
		unguard_page(bad);
		snprintf(what, sizeof(what), "%s leaves it pending in the block", ends[i].name);
		fpu_check(ev == ends[i].event && PENDING(REGS_A) == DZ << 8 && d(REGS_A, 5) == 0, model, what);
		snprintf(what, sizeof(what), "%s, then another block, which has its own only", ends[i].name);
		fpu_check(m68k_run(ctx, REGS_B, 2) == POLL && PENDING(REGS_B) == 0 && m68k_run(ctx, REGS_B, 1) == POLL
			&& PENDING(REGS_B) == OPERR << 8 && d(REGS_B, 5) == 0, model, what);
		wr32(REGS_A + 64, RAISED + 6);
		snprintf(what, sizeof(what), "%s, and the next FPU instruction of the block takes it, once", ends[i].name);
		fpu_check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 5) == 4 * DZ && d(REGS_A, 6) == 0
			&& fpu_frame(STACK_A, DZ, RAISED + 6) && PENDING(REGS_A) == 0, model, what);
		snprintf(what, sizeof(what), "%s, and the other block takes its own", ends[i].name);
		fpu_check(m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 5) == 4 * OPERR && d(REGS_B, 7) == 0
			&& fpu_frame(STACK_B, OPERR, CODE_B + 20) && PENDING(REGS_B) == 0, model, what);
	}

	// a block with 0 there does not get what the run before left
	PUT(CODE_B, FNOP, FMOVE_FP0(1), 0x7E01, TO_STUB(0));
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
	ok = m68k_run(ctx, REGS_A, 3) == POLL && FPU_VECTOR(REGS_A) == DZ;
	fpu_check(ok && m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 7) == 1 && d(REGS_B, 5) == 0, model, "a block without one does not take the last block's");
	SET_PENDING(REGS_A, 0);
	wr32(REGS_A + 64, CODE_B);
	fpu_check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 7) == 1 && d(REGS_A, 5) == 0, model, "a caller that clears `pending` ends it");

	// any value there: the vectors that can be pending are taken, the others are none
	ok = 1;
	for (uint32_t v = 0; v < 256; v++)
	{
		const int real = v >= 49 && v <= 54;
		pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
		SET_PENDING(REGS_B, (uint16_t) (v << 8));
		ok = ok && m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 7) == !real && d(REGS_B, 5) == (real ? 4 * v : 0) && PENDING(REGS_B) == 0;
	}
	fpu_check(ok, model, "vectors 49 to 54 are taken, every other value is ignored");

	// an instruction that faults is run again, with what was pending before it: one whose exception frame cannot be written,
	// FSAVE, which discards the exception before it writes, and one that raises an exception and then fetches
	PUT(CODE_B, FNOP, 0x7E01, TO_STUB(0));
	pending_init(REGS_B, CODE_B, bad + 64, 0x2000);
	SET_PENDING(REGS_B, DZ << 8);
	guard_page(bad);
	ok = M68K_EVENT_KIND(m68k_run(ctx, REGS_B, RUNS)) == M68K_EVENT_FAULT && PENDING(REGS_B) == DZ << 8 && pc(REGS_B) == CODE_B
		&& a(REGS_B, 7) == bad + 64;
	unguard_page(bad);
	fpu_check(ok && m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 5) == 4 * DZ && fpu_frame(bad + 64, DZ, CODE_B), model,
		"its frame faults, and after the repair it is taken");
	PUT(CODE_B, 0xF310, FNOP, 0x7E01, TO_STUB(0));   // FSAVE (A0)
	pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
	wr32(REGS_B + 32, bad);
	SET_PENDING(REGS_B, DZ << 8);
	guard_page(bad);
	ok = M68K_EVENT_KIND(m68k_run(ctx, REGS_B, RUNS)) == M68K_EVENT_FAULT && PENDING(REGS_B) == DZ << 8 && pc(REGS_B) == CODE_B;
	unguard_page(bad);
	fpu_check(ok && m68k_run(ctx, REGS_B, 1) == POLL && PENDING(REGS_B) == 0 && m68k_run(ctx, REGS_B, RUNS) == RETURN
		&& d(REGS_B, 7) == 1 && d(REGS_B, 5) == 0, model, "FSAVE discards it, but not when it faults");
	PUT(bad - 6, 0xF200, 0x0420, NOP);   // FDIV.X FP1,FP0; NOP
	pending_init(REGS_B, bad - 6, STACK_B, 0x2000);
	wr32(REGS_B + (uint32_t) offsetof(struct m68k_regs, fpcr), 0x0400);
	memcpy(G(REGS_B + 84), "\x3F\xFF\0\0\x80", 5);   // fp0 is 1, fp1 is 0
	guard_page(bad);
	ok = M68K_EVENT_KIND(m68k_run(ctx, REGS_B, RUNS)) == M68K_EVENT_FAULT && PENDING(REGS_B) == 0 && pc(REGS_B) == bad - 6;
	unguard_page(bad);
	fpu_check(ok && m68k_run(ctx, REGS_B, 1) == POLL && PENDING(REGS_B) == DZ << 8, model, "an instruction that faults has not raised it yet");
	// its registers are those from before too: FMUL.X FP0,FP0 stores the infinity that it overflows to, and the square of that
	// raises nothing
	PUT(bad - 6, 0xF200, 0x0023, NOP);
	pending_init(REGS_B, bad - 6, STACK_B, 0x2000);
	wr32(REGS_B + (uint32_t) offsetof(struct m68k_regs, fpcr), 0x1000);   // OVFL
	wr32(REGS_B + (uint32_t) offsetof(struct m68k_regs, fpsr), 0x08000008u);
	wr32(REGS_B + (uint32_t) offsetof(struct m68k_regs, fpiar), 0xDEAD0000u);
	memcpy(G(REGS_B + 84), "\x7F\xFE\0\0\x80", 5);   // fp0 is 2^16383
	uint8_t fpu_before[108];
	memcpy(fpu_before, G(REGS_B + 84), sizeof(fpu_before));
	guard_page(bad);
	ok = M68K_EVENT_KIND(m68k_run(ctx, REGS_B, RUNS)) == M68K_EVENT_FAULT && PENDING(REGS_B) == 0 && pc(REGS_B) == bad - 6
		&& memcmp(fpu_before, G(REGS_B + 84), sizeof(fpu_before)) == 0;
	unguard_page(bad);
	fpu_check(ok, model, "an instruction that faults leaves the FPU's registers as they were");
	fpu_check(m68k_run(ctx, REGS_B, 1) == POLL && PENDING(REGS_B) == OVFL << 8 && rd16(REGS_B + 84) == 0x7FFF, model,
		"an overflow is raised by the run after the repair");

	// alone it does not keep the run from fetching at pc first
	pending_init(REGS_B, bad, STACK_B, 0x2000);
	SET_PENDING(REGS_B, DZ << 8);
	guard_page(bad);
	ok = M68K_EVENT_KIND(m68k_run(ctx, REGS_B, RUNS)) == M68K_EVENT_FAULT && pc(REGS_B) == bad && PENDING(REGS_B) == DZ << 8;
	unguard_page(bad);
	fpu_check(ok, model, "a pc that is not accessible is a fault that leaves the block as it was");
	m68k_destroy(ctx);
}

// A program that raises FPU exceptions, some while it is traced and one before a trap that is served, does the same in one
// run and in slices of any budget, with another block that raises its own between the slices. The handlers log their frames.
static void test_fpu_slices(uint32_t model)
{
	enum { LOG = 512, SLICES = 5000 };
	static uint8_t log_one[LOG], block_one[sizeof(struct m68k_regs)];
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	fpu_vectors();
	wr32(LOWMEM + 0x24, HANDLER + 0x100);   // vector 9, trace
	for (uint32_t v = 48; v < 55; v++)
		wr32(LOWMEM + 4 * v, HANDLER + 0x100);
	PUT(HANDLER + 0x100, 0x5287, 0x22D7, 0x22EF, 0x0004, 0x4E73);   // ADDQ.L #1,D7; MOVE.L (SP),(A1)+; MOVE.L 4(SP),(A1)+; RTE
	PUT(CODE, RAISE_DZ, NOP, FNOP,                  // taken by FNOP
		FMOVE_FPCR(0x2400), FMOVE_FP0(-1), FSQRT_FP0,   // OPERR
		0x4EB9, HI(STUB(3)), LO(STUB(3)),           // JSR stub 3
		FMOVE_FP0(1),                               // taken here
		0x46FC, 0xA000, FDIV_0, NOP,                // MOVE #$A000,SR: traced from here on
		0x46FC, 0x2000, FNOP,                       // the last traced one; taken by FNOP
		0x7C01, 0x4E72, 0x2000);                    // MOVEQ #1,D6; STOP
	PUT(CODE_B, FMOVE_FPCR(0x2000), FMOVE_FP0(-1), FSQRT_FP0, NOP, 0x60F0);   // BRA to the FMOVE to FP0
	for (uint32_t budget = 0; budget < 6; budget++)
	{
		uint32_t ev = POLL, slices = 0, served = 0;
		char what[160];
		memset(G(DATA), 0, 2 * LOG);
		pending_init(REGS_A, CODE, STACK_A, 0x2000);
		wr32(REGS_A + 32 + 4, DATA);            // a1
		pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
		for (; (ev == POLL || ev == M68K_EVENT(M68K_EVENT_NATIVE, 3)) && slices < SLICES; slices++)
		{
			ev = m68k_run(ctx, REGS_A, budget ? budget : SLICES);
			if (ev == M68K_EVENT(M68K_EVENT_NATIVE, 3))
			{
				served++;
				wr32(REGS_A + 64, rd32(a(REGS_A, 7)));   // RTS
				wr32(REGS_A + 32 + 4 * 7, a(REGS_A, 7) + 4);
			}
			if (budget)
			{
				wr32(REGS_B + 32 + 4, DATA + LOG);   // its log is one frame, away from the other
				m68k_run(ctx, REGS_B, 1);
			}
		}
		wr32(REGS_A + (uint32_t) offsetof(struct m68k_regs, trace_address), 0);
		if (budget == 0)
		{
			memcpy(log_one, G(DATA), LOG);
			memcpy(block_one, G(REGS_A), sizeof(block_one));
			// three FPU exceptions, and the traces of FDIV, NOP and MOVE
			fpu_check(ev == HALT && served == 1 && d(REGS_A, 6) == 1 && d(REGS_A, 7) == 6, model, "the program in one run ends at its STOP, with 6 exceptions");
			continue;
		}
		snprintf(what, sizeof(what), "a program in slices of %u with another block between them does what it does in one run", budget);
		fpu_check(ev == HALT && served == 1 && slices > 2 && memcmp(log_one, G(DATA), LOG) == 0
			&& memcmp(block_one, G(REGS_A), sizeof(block_one)) == 0, model, what);
	}
	m68k_destroy(ctx);
}

// The JIT (base 0 only: a window has none) compiled something in `ctx`: it is what makes the two tests below worth their name. With
// DARLING_M68K_JIT=0 there is none and nothing is asked
static void check_compiled(m68k_ctx* ctx, const char* what)
{
#if defined(M68K_JIT) && !defined(M68K_TEST_WINDOW)
	uint64_t blocks = 0, compiled = 0;
	const char* env = getenv("DARLING_M68K_JIT");
	if (!env || strcmp(env, "0") != 0)
		check(m68k_jit_stats(ctx, &blocks, &compiled) && compiled > 400, what);
#else
	(void) ctx;
	(void) what;
#endif
}

// A hot loop of 400 rounds (800 instructions; compiled where the JIT is on) between the two ends of an exception that waits. D4 counts,
// D3 is the result
#define HOT_LOOP 0x383C, 0x018F, 0x5283, 0x51CC, 0xFFFC   // MOVE.W #399,D4; ADDQ.L #1,D3; DBRA D4,*-2

// An FPU exception that is pending waits for the next FPU instruction of the block, whatever integer code runs before it: here a
// compiled loop, in one run and in slices with another block between them
static void test_jit_fpu_pending(uint32_t model)
{
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	fpu_vectors();
	PUT(CODE, RAISE_DZ);
	PUT(RAISED, HOT_LOOP, FNOP, 0x7C01, TO_STUB(0));   // the loop, FNOP takes the exception; MOVEQ #1,D6; JMP stub 0
	const uint32_t fnop = RAISED + 10;
	PUT(CODE_B, FNOP, 0x60FE);                         // FNOP; BRA *: an engine that keeps the exception in the wrong place gives it to this block
	for (uint32_t budget = 0; budget < 3; budget++)
	{
		char what[160];
		uint32_t ev = POLL, slices = 0;
		pending_init(REGS_A, CODE, STACK_A, 0x2000);
		pending_init(REGS_B, CODE_B, STACK_B, 0x2000);
		for (; ev == POLL && slices < 5000; slices++)
		{
			ev = m68k_run(ctx, REGS_A, budget ? 19 * budget : 5000);
			if (budget)
				m68k_run(ctx, REGS_B, 1);
		}
		snprintf(what, sizeof(what), "%s: the exception that waits is taken by the FNOP after a loop of 800 instructions, once",
			budget ? "in slices" : "in one run");
		fpu_check(ev == RETURN && d(REGS_A, 3) == 400 && d(REGS_A, 5) == 4 * DZ && d(REGS_A, 6) == 0 && fpu_frame(STACK_A, DZ, fnop)
			&& PENDING(REGS_A) == 0 && (!budget || slices > 1), model, what);
		if (budget == 0)
			check_compiled(ctx, "the loop before the FNOP ran in compiled code");
	}
	m68k_destroy(ctx);
}

// A halted CPU ends a run that has no budget at once, also when a compiled loop came before the fault that halted it
static void test_jit_halted(void)
{
	m68k_ctx* ctx = create(M68K_MODEL_68030);
	if (!ctx)
		return;
	wr32(DATA, 0x00FF8160);       // TT0: function code 6, the supervisor's program, at 0 to 16 MiB
	wr32(DATA + 4, 0x80C0AA00);   // TC: on, pages of 4 KiB
	PUT(CODE, HOT_LOOP, 0xF010, 0x0800, 0xF011, 0x4000, 0x2010, 0x7C01, TO_STUB(0));   // the loop; as in test_halted
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr32(REGS_A + 32, DATA);
	wr32(REGS_A + 36, DATA + 4);
	uint8_t halted[sizeof(struct m68k_regs)];
	check(m68k_run(ctx, REGS_A, 5000) == POLL && d(REGS_A, 3) == 400 && d(REGS_A, 6) == 0 && PENDING(REGS_A) == M68K_PENDING_HALTED
		&& pc(REGS_A) == CODE + 10 + 8, "a double bus fault after a loop of 800 instructions halts the CPU, at the instruction");
	check_compiled(ctx, "the loop before the fault ran in compiled code");
	memcpy(halted, G(REGS_A), sizeof(halted));
	pid_t pid;
	int status = 0;
	fflush(stdout);
	pid = fork();
	if (pid == 0)
	{
		alarm(5);
		_exit(m68k_run(ctx, REGS_A, 0) == POLL && memcmp(halted, G(REGS_A), sizeof(halted)) == 0 ? 0 : 1);
	}
	const int waited = pid > 0 && waitpid(pid, &status, 0) == pid;
	check(waited && WIFEXITED(status) && WEXITSTATUS(status) == 0, "a halted CPU ends a run without a budget after a compiled loop, with POLL and the same registers");
	if (waited && !(WIFEXITED(status) && WEXITSTATUS(status) == 0))
		printf("  the child %s %d\n", WIFSIGNALED(status) ? "was killed by signal" : "exited with status", WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
	check(m68k_run(ctx, REGS_A, 1) == POLL && memcmp(halted, G(REGS_A), sizeof(halted)) == 0, "and with a budget of 1");
	m68k_destroy(ctx);
}


// A model without an FPU has no use for the vector
static void test_no_fpu_pending(uint32_t model)
{
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	PUT(CODE, 0x7C01, TO_STUB(0));
	pending_init(REGS_A, CODE, STACK_A, 0x2000);
	SET_PENDING(REGS_A, DZ << 8);
	fpu_check(m68k_run(ctx, REGS_A, 1) == POLL && PENDING(REGS_A) == 0 && m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 6) == 1,
		model, "ignored without an FPU");
	m68k_destroy(ctx);
}

// A 68030 that maps instructions only (TT0) and has no table for the rest cannot stack the bus error of a data access: a
// double bus fault, which halts it. The block stays halted; the next one of the context runs still.
static void test_halted(void)
{
	m68k_ctx* ctx = create(M68K_MODEL_68030);
	if (!ctx)
		return;
	wr32(DATA, 0x00FF8160);       // TT0: function code 6, the supervisor's program, at 0 to 16 MiB
	wr32(DATA + 4, 0x80C0AA00);   // TC: on, pages of 4 KiB
	PUT(CODE, 0xF010, 0x0800, 0xF011, 0x4000, 0x2010, 0x7C01, TO_STUB(0));   // PMOVE (A0),TT0; PMOVE (A1),TC; MOVE.L (A0),D0; MOVEQ #1,D6
	PUT(CODE_B, 0x7E01, TO_STUB(0));
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr32(REGS_A + 32, DATA);
	wr32(REGS_A + 36, DATA + 4);
	regs_init(REGS_B, CODE_B, STACK_B, 0);
	uint8_t halted[sizeof(struct m68k_regs)];
	check(m68k_run(ctx, REGS_A, RUNS) == POLL && d(REGS_A, 6) == 0 && PENDING(REGS_A) == M68K_PENDING_HALTED && pc(REGS_A) == CODE + 8,
		"a double bus fault halts the CPU, at the instruction");
	memcpy(halted, G(REGS_A), sizeof(halted));
	check(m68k_run(ctx, REGS_B, RUNS) == RETURN && d(REGS_B, 7) == 1 && PENDING(REGS_B) == 0, "a double bus fault does not halt the next block");
	check(m68k_run(ctx, REGS_A, RUNS) == POLL && m68k_run(ctx, REGS_A, 1) == POLL && memcmp(halted, G(REGS_A), sizeof(halted)) == 0,
		"the block that is halted stays so, with the registers it had");
	// a run with no budget ends too, with the same registers and the same bit: the halted CPU runs nothing, so nothing else could end it. A child
	// process with an alarm runs it, so that a run that does not end cannot hang the suite: the alarm kills the child (signal 14); where the
	// answer is wrong it exits 1. The two are told apart in the output
	{
		pid_t pid;
		int status = 0;

		fflush(stdout);
		pid = fork();
		if (pid == 0)
		{
			alarm(5);
			_exit(m68k_run(ctx, REGS_A, 0) == POLL && memcmp(halted, G(REGS_A), sizeof(halted)) == 0 ? 0 : 1);
		}
		const int waited = pid > 0 && waitpid(pid, &status, 0) == pid;
		check(waited && WIFEXITED(status) && WEXITSTATUS(status) == 0, "a halted CPU ends a run without a budget, with POLL and the same registers");
		if (waited && !(WIFEXITED(status) && WEXITSTATUS(status) == 0))
			printf("  the child %s %d\n", WIFSIGNALED(status) ? "was killed by signal" : "exited with status",
				WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status));
	}
	SET_PENDING(REGS_A, 0);
	wr32(REGS_A + 64, CODE_B);
	check(m68k_run(ctx, REGS_A, RUNS) == RETURN && d(REGS_A, 7) == 1, "a caller that clears `pending` ends the halted state");
	m68k_destroy(ctx);
}
#undef POLL
#undef HALT
#undef RETURN

// 24-bit addressing on a 68030 (m68k_set_address_bits): the high byte of an address is ignored by loads, stores and
// instruction fetches, as on a 68000. Without it the same store goes to the address as it is.
static void test_address_bits(void)
{
	m68k_ctx* ctx = create(M68K_MODEL_68030);
	// MOVEA.L #0x80000000+DATA,A0; MOVE.L #0x12345678,(A0); MOVE.L (A0),D0; MOVEQ #0,D1; RTS
	const uint32_t tagged = 0x80000000u | DATA;
	check(ctx != NULL, "creating a 68030 for the address bits test");
	if (!ctx)
		return;
	check(m68k_set_address_bits(ctx, 16) == 0 && m68k_set_address_bits(NULL, 24) == 0, "address bits other than 24 and 32 fail");
	check(m68k_set_address_bits(ctx, 24) == 1, "a 68030 runs with 24-bit addressing");
	wr32(DATA, 0);
	PUT(CODE, 0x207C, HI(tagged), LO(tagged), 0x20BC, 0x1234, 0x5678, 0x2010, 0x7200, RTS);
	regs_init(REGS_A, CODE, STACK_A, 1);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "the 24-bit program ran to its RETURN");
	check(rd32(DATA) == 0x12345678 && d(REGS_A, 0) == 0x12345678, "a store and a load through an address with a high byte reach the 24-bit address");
	check(a(REGS_A, 0) == tagged, "the address register keeps the high byte");
	// the program counter is masked too: a jump to an address with a high byte runs the code at the low address
	PUT(CODE_B, 0x7009, RTS);
	const uint32_t jump = 0x40000000u | CODE_B;
	PUT(CODE, JMPL, HI(jump), LO(jump));
	regs_init(REGS_A, CODE, STACK_A, 1);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 9, "a jump to an address with a high byte runs the code below 16 MiB");
	check(m68k_set_address_bits(ctx, 32) == 1, "a 68030 can go back to 32-bit addressing");
	m68k_destroy(ctx);

	ctx = create(M68K_MODEL_68000);
	check(ctx && m68k_set_address_bits(ctx, 24) == 1, "a 68000 runs with 24-bit addressing");
	check(ctx && m68k_set_address_bits(ctx, 32) == 0, "a 68000 cannot have 32 address bits");
	m68k_destroy(ctx);
	ctx = create(M68K_MODEL_68010);
	check(ctx && m68k_set_address_bits(ctx, 32) == 0, "a 68010 cannot have 32 address bits");
	m68k_destroy(ctx);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);   // the failures before an unexpected fault are seen
	page = (uint32_t) sysconf(_SC_PAGESIZE);
	setenv("TZ", "XXX-5", 1);
	tzset();
	// Something else holds the first 4 MiB the engine would use above 4 GiB, after the guard page: its blocks go elsewhere
	// above the guard page. This has to be first, before the engine allocates anything.
	const uint64_t taken = (1ull << 32) + 65536;
	int skipped = 0;
#ifdef MAP_FIXED_NOREPLACE
	const int taken_flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE;
#else
	const int taken_flags = MAP_PRIVATE | MAP_ANONYMOUS;   // the address is only a hint here
#endif
	int held = 1;
	void* held_at = mmap((void*) taken, 4 << 20, PROT_NONE, taken_flags, -1, 0);
	if (held_at != (void*) taken)
	{
#ifdef __APPLE__
		// the hint was not taken: the executable's own image is at 4 GiB, and the kernel put this somewhere else
		if (held_at != MAP_FAILED)
			munmap(held_at, 4 << 20);
		named_skip("no block of the engine is in a range that something else holds (that range is the executable's on Darwin)");
#else
		printf("SKIP: cannot map the range above 4 GiB where the engine's blocks go\n");
		skipped = 1;
#endif
		held = 0;
	}
	base = map_guest(bases, sizeof(bases) / sizeof(bases[0]), GUEST_SIZE);
	if (!base || failures)
		return 1;
	stubs_init();

	// the handlers that were there before the engine: its fault guard goes in front of them and, when it is the last
	// engine that goes, gives them back
	struct sigaction prev_action;
	memset(&prev_action, 0, sizeof(prev_action));
	prev_action.sa_sigaction = previous_handler;
	prev_action.sa_flags = SA_SIGINFO;
	check(sigaction(SIGSEGV, &prev_action, NULL) == 0 && sigaction(SIGBUS, &prev_action, NULL) == 0, "installing the previous handlers");

#if defined(M68K_TEST_WINDOW) && defined(M68K_JIT)
	test_window_has_no_jit();
#endif
	// the engine's own memory is above 4 GiB, Moira's tables included
	m68k_ctx* ctx = create(M68K_MODEL_68030);
	if (!ctx)
		return 1;
	check((uintptr_t) ctx >= (1ull << 32), "the context is above 4 GiB");
	check(m68k_alloc_count() >= 2, "Moira allocated through the engine's operator new");
	check(rd32(LOWMEM + M68K_LM_TICKS_OFFSET) == 0 && rd32(LOWMEM + M68K_LM_TIME_OFFSET) == 0
		&& (int32_t) rd32(LOWMEM + M68K_LM_TIME_ZONE) == TEST_ZONE, "a new engine leaves the offsets alone, so Ticks is TickCount, and reads the zone");
	check(!held || m68k_alloc_lowest() >= taken + (4 << 20), "no block of the engine is in the range that something else holds");
	check(m68k_alloc_lowest() >= (1ull << 32) + 65536, "every allocation of the engine is above 4 GiB, and the first 64 KiB there are left alone");

	// unknown models and bad addresses fail
	check(CREATE(6, LOWMEM, STUBS, NSTUBS) == NULL, "an unknown model fails");
	check(CREATE(0xFFFFFFFFu, LOWMEM, STUBS, NSTUBS) == NULL, "another unknown model fails");
	check(CREATE(M68K_MODEL_68030, 0x1000, STUBS, NSTUBS) == NULL, "low memory below 0x10000 fails");
	check(CREATE(M68K_MODEL_68030, LOWMEM + 2, STUBS, NSTUBS) == NULL, "unaligned low memory fails");
	check(CREATE(M68K_MODEL_68030, LOWMEM, STUBS + 1, NSTUBS) == NULL, "an odd stub page fails");
	check(CREATE(M68K_MODEL_68030, LOWMEM, STUBS, 0) == NULL, "an empty stub page fails");
	check(CREATE(M68K_MODEL_68030, LOWMEM, 0xFFFFFFFEu, 2) == NULL, "a stub page past 4 GiB fails");
	check(CREATE(M68K_MODEL_68030, 0xFFFF8000u, STUBS, NSTUBS) == NULL, "low memory that ends past 4 GiB fails");
	check(CREATE(M68K_MODEL_68000, LOWMEM, 0x01000000u, NSTUBS) == NULL, "a stub page above 16 MiB fails on a 68000");
	check(CREATE(M68K_MODEL_68010, LOWMEM, 0x00FFFFFEu, 2) == NULL, "a stub page across 16 MiB fails on a 68010");
#ifdef M68K_TEST_WINDOW
	// the window's own rules: page-aligned base, no wrap-around, the 4 GiB and a page for every model
	for (uint32_t model = M68K_MODEL_68000; model <= M68K_MODEL_68040; model++)
	{
		check(m68k_create_window(model, window + 1, window_size, LOWMEM, STUBS, NSTUBS) == NULL, "a window at an unaligned base fails");
		check(m68k_create_window(model, window, window_size - page, LOWMEM, STUBS, NSTUBS) == NULL,
			"a window without the guard page fails, whatever the model");
		check(m68k_create_window(model, window, 1ull << 24, LOWMEM, STUBS, NSTUBS) == NULL, "a window of 16 MiB fails, even on a 68000");
		check(m68k_create_window(model, 0 - (uint64_t) page, window_size, LOWMEM, STUBS, NSTUBS) == NULL, "a window that wraps around fails");
	}
#endif
	// a register block that ends past 4 GiB is not run, and nothing is read: its last long word would be past the top of the
	// guest's addresses, where no fault is the engine's
	{
		m68k_ctx* edge = create(M68K_MODEL_68030);
		// the last block that fits ends at 0xFFFFFFFF, and one 4 bytes on does not
		const uint32_t last = 0xFFFFFFFFu - (uint32_t) sizeof(struct m68k_regs) + 1;
		const uint32_t top = last + 4;
		if (edge && map(-page, page) == G(-page))
		{
			PUT(CODE, JMPL, HI(STUB(0)), LO(STUB(0)));
			regs_init(last, CODE, STACK_A, 0);
			check(m68k_run(edge, last, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a register block that ends at 4 GiB is run");
			check(m68k_run(edge, top, 0) == M68K_EVENT(M68K_EVENT_FAULT, 4) && m68k_fault_address(edge) == top,
				"a register block that ends past 4 GiB is a FAULT of a long word at its address");
			unmap(-page, page);
		}
		m68k_destroy(edge);
	}

	// the reset sequence does not read the guest's vector 1 (here a pc that is not mapped)
	wr32(LOWMEM + 4, 0x50000000u);
	m68k_ctx* reset_ctx = create(M68K_MODEL_68030);
	m68k_destroy(reset_ctx);
	wr32(LOWMEM + 4, 0);

	test_address_bits();

	uint64_t allocs = m68k_alloc_count();

	// MOVEQ, ADD, BSR, RTS; the final RTS pops the address of stub 0
	PUT(CODE, 0x7005, 0x7207, 0x6104, RTS, NOP, 0xD081, RTS);   // MOVEQ #5,D0; MOVEQ #7,D1; BSR.S +4; RTS; NOP; ADD.L D1,D0; RTS
	regs_init(REGS_A, CODE, STACK_A, 1);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "RTS to stub 0 is RETURN");
	check(d(REGS_A, 0) == 12 && d(REGS_A, 1) == 7, "MOVEQ, BSR, ADD, RTS");
	check(a(REGS_A, 7) == STACK_A && pc(REGS_A) == STUB(0) + 2, "the stack is popped; pc is after the stub");
	check(sr(REGS_A) == 0x2000, "the CPU ran in supervisor mode");
	check(m68k_alloc_count() == allocs, "a run allocates nothing");

	// an ILLEGAL of stub 5 is NATIVE(5), at its own pc; the caller serves it and resumes
	PUT(CODE, 0x7001, JSRL, HI(STUB(5)), LO(STUB(5)), 0x5280, RTS);   // MOVEQ #1,D0; JSR stub 5; ADDQ.L #1,D0; RTS
	regs_init(REGS_A, CODE, STACK_A, 1);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_NATIVE, 5), "ILLEGAL of stub 5 is NATIVE(5)");
	check(pc(REGS_A) == STUB(5) + 2 && d(REGS_A, 0) == 1, "NATIVE: pc after the stub, registers as they were");
	check(rd32(a(REGS_A, 7)) == CODE + 8, "NATIVE: the return address is on the stack");

	// a nested run with another block, while the first one waits: it must neither disturb nor depend on the first
	uint8_t before[sizeof(struct m68k_regs)];
	memcpy(before, G(REGS_A), sizeof(before));
	PUT(CODE_B, 0x7009, RTS);   // MOVEQ #9,D0; RTS
	regs_init(REGS_B, CODE_B, STACK_B, 1);
	ev = m68k_run(ctx, REGS_B, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_B, 0) == 9, "the second block ran to its RETURN");
	check(memcmp(before, G(REGS_A), sizeof(before)) == 0, "the second run left the first block intact");
	wr32(REGS_A + 64, rd32(a(REGS_A, 7)));   // the caller returns from its native routine
	wr32(REGS_A + 32 + 4 * 7, a(REGS_A, 7) + 4);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 2, "the first block resumed after the second one");
	check(a(REGS_A, 7) == STACK_A, "the resumed run popped its stack");

	// the stub page is exactly nstubs words: the last stub is native, the word after it is a plain ILLEGAL
	PUT(CODE, JMPL, HI(STUB(NSTUBS - 1)), LO(STUB(NSTUBS - 1)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, NSTUBS - 1), "the last stub is native");
	wr32(LOWMEM + 0x10, HANDLER);
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));
	wr16(STUB(NSTUBS), ILLEGAL);
	PUT(CODE, JMPL, HI(STUB(NSTUBS)), LO(STUB(NSTUBS)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu,
		"an ILLEGAL after the stub page takes vector 4");
	wr16(STUB(NSTUBS), 0);

	// the last stub of a page that has nothing mapped after it. Fetching the instruction reads the word after it, which
	// is the last word of the page here; nothing is fetched beyond it, as the engine sends the CPU on at address 0.
	const uint32_t end_stubs = page / 2 - 1;
	m68k_ctx* end_ctx = CREATE(M68K_MODEL_68030, LOWMEM, STUBS_END, end_stubs);
	check(end_ctx != NULL, "a stub page that ends one word before the end of the host page");
	if (end_ctx)
	{
		for (uint32_t i = 0; i < page / 2; i++)
			wr16(STUBS_END + 2 * i, ILLEGAL);
		check(mprotect(G(STUBS_END + page), page, PROT_NONE) == 0, "unmapping the page after the stubs");
		PUT(CODE, JMPL, HI(STUBS_END + 2 * (end_stubs - 1)), LO(STUBS_END + 2 * (end_stubs - 1)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		check(m68k_run(end_ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, end_stubs - 1), "the last stub of the page is native");
		check(pc(REGS_A) == STUBS_END + 2 * end_stubs, "its pc is the word after it");
		m68k_destroy(end_ctx);
		mprotect(G(STUBS_END + page), page, PROT_READ | PROT_WRITE);
	}

	// the low-memory block: a write to 0x180 lands in it, byte for byte big-endian, and page 0 of the host stays unmapped
	check_host_page_0("host page 0 is unmapped");
	memset(G(LOWMEM), 0, M68K_LOWMEM_SIZE);
	PUT(CODE, 0x21FC, 0x1234, 0x5678, 0x0180,    // MOVE.L #$12345678,($0180).W
		0x2438, 0x0180,                          // MOVE.L ($0180).W,D2
		0x11FC, 0x00AB, 0x0173,                  // MOVE.B #$AB,($0173).W
		JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	const uint8_t* low = (const uint8_t*) G(LOWMEM);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "the low-memory program ended");
	check(low[0x180] == 0x12 && low[0x181] == 0x34 && low[0x182] == 0x56 && low[0x183] == 0x78,
		"a write to 0x180 lands in the block, big-endian");
	check(low[0x173] == 0xAB, "a byte write lands in the block");
	check(d(REGS_A, 2) == 0x12345678, "a read from 0x180 comes back from the block");
	check_host_page_0("host page 0 is still unmapped");

	// reads: 0x1000 of the block, address 0 and the guest's memory above, all big-endian
	memcpy(G(LOWMEM + 0x1000), "\xDE\xAD\xBE\xEF", 4);
	memcpy(G(LOWMEM), "\xA0\xB0\xC0\xD0", 4);
	memcpy(G(DATA), "\x01\x02\x03\x04", 4);
	PUT(CODE, 0x2038, 0x1000,                                 // MOVE.L ($1000).W,D0
		0x2239, 0x0000, 0x0000,                               // MOVE.L ($00000000).L,D1
		0x2439, HI(DATA), LO(DATA),                           // MOVE.L (DATA).L,D2
		0x23FC, 0x0A0B, 0x0C0D, HI(DATA + 8), LO(DATA + 8),   // MOVE.L #$0A0B0C0D,(DATA+8).L
		JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	m68k_run(ctx, REGS_A, 0);
	check(d(REGS_A, 0) == 0xDEADBEEFu, "0x1000 reads back big-endian");
	check(d(REGS_A, 1) == 0xA0B0C0D0u, "address 0 is the first word of the block");
	check(d(REGS_A, 2) == 0x01020304u, "the guest's memory reads big-endian");
	check(memcmp(G(DATA + 8), "\x0A\x0B\x0C\x0D", 4) == 0, "the guest's memory writes big-endian");

	// the 68030 and its 68882: FADD.X on registers the block loaded, and an FMOVE.L of an immediate. A 68882 sets FPIAR
	// only when an exception is enabled in FPCR, so the second run, with FPCR 0, leaves what the block loaded.
	static const uint8_t three[12] = { 0x40, 0x00, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0 };   // 3.0
	static const uint8_t four[12] = { 0x40, 0x01, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0 };    // 4.0
	static const uint8_t seven[12] = { 0x40, 0x01, 0, 0, 0xE0, 0, 0, 0, 0, 0, 0, 0 };
	static const uint8_t one[12] = { 0x3F, 0xFF, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0 };
	for (int with_exceptions = 1; with_exceptions >= 0; with_exceptions--)
	{
		PUT(CODE, 0xF23C, 0x4100, 0x0000, 0x0001,            // FMOVE.L #1,FP2
			0xF200, 0x0422,                                  // FADD.X FP1,FP0
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		memcpy(G(REGS_A + 84), three, 12);
		memcpy(G(REGS_A + 96), four, 12);
		// fpcr: INEX2 enabled, or not; double precision, round to zero. fpsr: two accrued exception bits
		wr32(REGS_A + 180, with_exceptions ? 0x290 : 0x90);
		wr32(REGS_A + 184, 0x48);
		wr32(REGS_A + 188, 0xDEAD0000u);
		m68k_run(ctx, REGS_A, 0);
		check(memcmp(G(REGS_A + 84), seven, 12) == 0, "FADD.X FP1,FP0: 3.0 + 4.0 is 7.0 in the block");
		check(memcmp(G(REGS_A + 96), four, 12) == 0, "FP1 comes back unchanged");
		check(memcmp(G(REGS_A + 108), one, 12) == 0, "FMOVE.L #1,FP2: 1.0 in the block");
		check(rd32(REGS_A + 180) == (with_exceptions ? 0x290u : 0x90u), "FPCR goes through the block");
		check(rd32(REGS_A + 184) == 0x48, "FPSR goes through the block");
		check(rd32(REGS_A + 188) == (with_exceptions ? CODE + 8 : 0xDEAD0000u),
			"FPIAR is the address of the last FPU instruction with an exception enabled, else what was loaded");
	}

	// supervisor mode: MOVE to SR, and MOVEC to VBR which moves the vector table
	wr32(VBR_TABLE + 0x10, HANDLER);
	PUT(CODE, 0x46FC, 0x2700,                                // MOVE #$2700,SR
		0x203C, HI(VBR_TABLE), LO(VBR_TABLE),                // MOVE.L #VBR_TABLE,D0
		0x4E7B, 0x0801,                                      // MOVEC D0,VBR
		ILLEGAL);
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu, "ILLEGAL took the vector of the new VBR");
	check(vbr(REGS_A) == VBR_TABLE, "VBR comes back in the block");
	check((sr(REGS_A) & 0xFF00) == 0x2700, "MOVE to SR in supervisor mode: the mask is 7");

	// the stack pointers: a7 is the one in use, the other comes from usp or ssp
	PUT(CODE, JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr32(REGS_A + 72, 0x00C60000u);   // usp
	wr32(REGS_A + 76, 0x00C61000u);   // ssp, overridden by a7 in supervisor mode
	m68k_run(ctx, REGS_A, 0);
	check(a(REGS_A, 7) == STACK_A && ssp(REGS_A) == STACK_A && usp(REGS_A) == 0x00C60000u,
		"supervisor mode: a7 is ssp, usp as loaded");
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr16(REGS_A + 68, 0x0000);
	wr32(REGS_A + 72, 0x00C60000u);
	wr32(REGS_A + 76, 0x00C61000u);
	PUT(CODE, 0x4E72, 0x2000);   // STOP #$2000: this is a user-mode program, so it faults first
	wr32(LOWMEM + 0x20, HANDLER);   // vector 8, the privilege violation
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu, "STOP in user mode is the guest's privilege violation");
	check(ssp(REGS_A) == 0x00C61000u - 8 && usp(REGS_A) == STACK_A, "user mode: a7 was usp; the exception used ssp");

	// a budget ends the run with POLL after that many instructions; STOP is a HALT event
	PUT(CODE, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, 0x4E72, 0x2000);   // NOP x8; STOP #$2000
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 3);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && pc(REGS_A) == CODE + 6, "a budget of 3: POLL after 3 instructions");
	ev = m68k_run(ctx, REGS_A, 5);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && pc(REGS_A) == CODE + 16, "the next 5 instructions");
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_HALT, 1) && pc(REGS_A) == CODE + 20, "STOP is HALT(1)");
	PUT(CODE_B, 0x7009, JMPL, HI(STUB(0)), LO(STUB(0)));
	wr32(REGS_A + 64, CODE_B);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 9, "new registers end a STOP");

	// wrap around 4 GiB: the access at 0xFFFFFFFF goes on at 0, in the low-memory block, and never to the host's 4 GiB
	if (map(-page, page) == G(-page))
	{
		memset(G(LOWMEM), 0, 4);
		PUT(CODE, 0x33FC, 0xABCD, 0xFFFF, 0xFFFF,            // MOVE.W #$ABCD,($FFFFFFFF).L
			0x3639, 0xFFFF, 0xFFFF,                          // MOVE.W ($FFFFFFFF).L,D3
			0x23FC, 0x1122, 0x3344, 0xFFFF, 0xFFFE,          // MOVE.L #$11223344,($FFFFFFFE).L
			0x2839, 0xFFFF, 0xFFFE,                          // MOVE.L ($FFFFFFFE).L,D4
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		ev = m68k_run(ctx, REGS_A, 0);
		check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "the program at the top of memory ended");
		check(((uint8_t*) G(0xFFFFFFFEu))[0] == 0x11 && ((uint8_t*) G(0xFFFFFFFEu))[1] == 0x22, "the bytes before the wrap are the guest's");
		check(low[0] == 0x33 && low[1] == 0x44, "the bytes after the wrap are the first of the block");
		check((d(REGS_A, 3) & 0xFFFF) == 0xABCD, "a word read at 0xFFFFFFFF: its high byte from the top, its low byte from 0");
		check(d(REGS_A, 4) == 0x11223344u, "a long word read at 0xFFFFFFFE");
		unmap(-page, page);
	}
	else
	{
		printf("SKIP: cannot map the top page of the address space\n");
		skipped = 1;
	}

	// an access across the end of the block: the bytes below 0x10000 are the block's, the others the guest memory's
	if (map(0x10000, page) == G(0x10000))
	{
		memcpy(G(LOWMEM + 0xFFFE), "\x11\x22", 2);
		memcpy(G(0x10000), "\x33\x44", 2);
		PUT(CODE, 0x2039, 0x0000, 0xFFFE,                    // MOVE.L ($0000FFFE).L,D0
			0x23FC, 0xAABB, 0xCCDD, 0x0000, 0xFFFE,          // MOVE.L #$AABBCCDD,($0000FFFE).L
			0x3239, 0x0000, 0xFFFF,                          // MOVE.W ($0000FFFF).L,D1
			0x7400, 0x343C, 0x5566,                          // MOVEQ #0,D2; MOVE.W #$5566,D2
			0x33C2, 0x0000, 0xFFFF,                          // MOVE.W D2,($0000FFFF).L
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		m68k_run(ctx, REGS_A, 0);
		check(d(REGS_A, 0) == 0x11223344u, "a long word read across 0x10000");
		check(d(REGS_A, 1) == 0xBBCC, "an odd word read across 0x10000");
		check(low[0xFFFE] == 0xAA && low[0xFFFF] == 0x55 && ((uint8_t*) G(0x10000))[0] == 0x66 && ((uint8_t*) G(0x10000))[1] == 0xDD,
			"long word and odd word writes across 0x10000");
		unmap(0x10000, page);
	}
	else
	{
		printf("SKIP: cannot map 0x10000 (vm.mmap_min_addr)\n");
		skipped = 1;
	}

	// a trace exception that is pending when a run ends at a stub belongs to that run: the next block does not take it
	wr32(LOWMEM + 0x24, HANDLER);   // vector 9, to the handler that sets D5
	regs_init(REGS_A, STUB(3), STACK_A, 0);
	wr16(REGS_A + 68, 0xA000);      // supervisor, T1
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, 3), "a traced run ends at a stub");
	PUT(CODE, 0x7001, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #1,D0; JMP stub 0
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 1 && d(REGS_A, 5) == 0,
		"the next block does not take the pending trace exception");

	test_clock(ctx);
	test_faults(ctx);
	test_instructions(ctx);
	test_instructions_jit();

	m68k_destroy(ctx);

	// a 68000 reaches its stubs through 24-bit addresses: the high byte of a dirty address is ignored
	m68k_ctx* m000 = create(M68K_MODEL_68000);
	if (m000)
	{
		PUT(CODE, JMPL, 0x8000 | HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		check(m68k_run(m000, REGS_A, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a 68000 jump to a dirty stub address is RETURN");
		m68k_destroy(m000);
	}

	// the exception frame of each model, and the same program on all of them
	test_vector_4(M68K_MODEL_68000, 6);
	test_vector_4(M68K_MODEL_68010, 8);
	test_vector_4(M68K_MODEL_68020, 8);
	test_vector_4(M68K_MODEL_68030, 8);
	test_vector_4(M68K_MODEL_68LC040, 8);
	test_vector_4(M68K_MODEL_68040, 8);

	test_stop_trace(M68K_MODEL_68000, 6);
	test_stop_trace(M68K_MODEL_68010, 8);
	for (uint32_t model = M68K_MODEL_68020; model <= M68K_MODEL_68040; model++)
		test_stop_trace(model, 12);

	for (uint32_t model = M68K_MODEL_68000; model <= M68K_MODEL_68040; model++)
	{
		test_budget_pending(model, model == M68K_MODEL_68000 ? 6 : model == M68K_MODEL_68010 ? 8 : 12);
		test_budget_slices(model, 0);
		test_budget_slices(model, 1);
		if (model == M68K_MODEL_68020 || model == M68K_MODEL_68030 || model == M68K_MODEL_68040)
		{
			test_fpu_pending(model);
			test_fpu_slices(model);
			test_jit_fpu_pending(model);
		}
		else
			test_no_fpu_pending(model);
	}
	test_halted();
	test_jit_halted();

	// the last engine is gone: the handlers are the ones from before
	struct sigaction now;
	check(sigaction(SIGSEGV, NULL, &now) == 0 && now.sa_sigaction == previous_handler, "the last engine gives back the SIGSEGV handler");
	check(sigaction(SIGBUS, NULL, &now) == 0 && now.sa_sigaction == previous_handler, "and the SIGBUS handler");

	// R1 standalone runtime tracing: gated on DARLING_M68K_TRACE=traps, zero output when unset
	// (the runs have a budget: an engine that went wrong above may have written over the code they use)
	{
		const char* tmpdir = getenv("TMPDIR");
		char out_path[512];
		snprintf(out_path, sizeof(out_path), "%s/m68k_engine_trace_%ld.log", tmpdir && tmpdir[0] ? tmpdir : ".", (long) getpid());
		unlink(out_path);

		unsetenv("DARLING_M68K_TRACE");
		setenv("DARLING_M68K_TRACE_OUT", out_path, 1);
		check(m68k_trace_enabled(NULL) == 0, "trace disabled when DARLING_M68K_TRACE is unset");
		m68k_ctx* t_off = create(M68K_MODEL_68030);
		if (t_off)
		{
			check(m68k_trace_enabled(t_off) == 0, "trace disabled on ctx when env unset");
			wr32(LOWMEM + 0x28, HANDLER);
			PUT(HANDLER, 0x54AF, 0x0002, 0x4E73);   // ADDQ.L #2,2(SP); RTE (skip A-line word)
			PUT(CODE, 0xA913, 0x3038, 0x1234, JMPL, HI(STUB(0)), LO(STUB(0)));
			regs_init(REGS_A, CODE, STACK_A, 0);
			check(m68k_run(t_off, REGS_A, RUNS) == M68K_EVENT(M68K_EVENT_RETURN, 0), "untraced A-line + lowmem read run");
			m68k_trace_dump(t_off);
			m68k_destroy(t_off);
			check(access(out_path, F_OK) != 0, "no trace file written when DARLING_M68K_TRACE is unset");
		}

		setenv("DARLING_M68K_TRACE", "other", 1);
		check(m68k_trace_enabled(NULL) == 0, "non-traps DARLING_M68K_TRACE does not enable traps");

		setenv("DARLING_M68K_TRACE", "traps", 1);
		check(m68k_trace_enabled(NULL) == M68K_TRACE_TRAPS, "DARLING_M68K_TRACE=traps enables M68K_TRACE_TRAPS");
		m68k_ctx* t_on = create(M68K_MODEL_68030);
		if (t_on)
		{
			check(m68k_trace_enabled(t_on) == M68K_TRACE_TRAPS, "trace enabled on ctx");
			// Register one known trap (0xA122 NewHandle darling) and leave 0xA913 unknown
			wr32(DATA, 0x4E657748u);   // "NewH"
			wr32(DATA + 4, 0x616E646Cu);   // "andl"
			wr16(DATA + 8, 0x6500);       // "e\0"
			const uint32_t tbl = DATA + 16;
			wr16(tbl + 0, 0xA122);
			*(uint8_t*) G(tbl + 2) = M68K_TRACE_STATUS_DARLING;
			*(uint8_t*) G(tbl + 3) = M68K_TRACE_TRAP_EXACT;
			wr32(tbl + 4, DATA);
			// Entry with unknown flags (> M68K_TRACE_TRAP_EXACT) must be skipped
			wr16(tbl + 8, 0xA913);
			*(uint8_t*) G(tbl + 10) = M68K_TRACE_STATUS_DARLING;
			*(uint8_t*) G(tbl + 11) = 2;
			wr32(tbl + 12, DATA);
			m68k_trace_set_traps(t_on, tbl, 2);
			// Exceeding kMaxTraps (16384) must be rejected without clobbering prior registered traps
			m68k_trace_set_traps(t_on, tbl, 16385);
			// A lowmem map from guest memory replaces the default one: here Ticks and the word at 0x1500 are known
			const uint32_t bitmap = DATA + 0x1000;
			memset(G(bitmap), 0, M68K_LOWMEM_SIZE / 8);
			for (uint32_t b = M68K_LM_TICKS; b < M68K_LM_TICKS + 4; b++)
				((uint8_t*) G(bitmap))[b >> 3] |= (uint8_t) (1u << (b & 7));
			for (uint32_t b = 0x1500; b < 0x1502; b++)
				((uint8_t*) G(bitmap))[b >> 3] |= (uint8_t) (1u << (b & 7));
			m68k_trace_set_lowmem_map(t_on, bitmap, M68K_LOWMEM_SIZE / 8);

			wr32(LOWMEM + 0x28, HANDLER);
			PUT(HANDLER, 0x54AF, 0x0002, 0x4E73);   // ADDQ.L #2,2(SP); RTE
			PUT(CODE,
				0xA122,                             // NewHandle (darling) x2
				0xA122,
				0xA913,                             // unknown A-line x1
				0x3038, 0x1234,                     // MOVE.W ($1234).W,D0 (CODE + 6)
				0x3038, 0x1234,                     // MOVE.W ($1234).W,D0 (CODE + 10)
				0x2238, 0x016A,                     // MOVE.L ($016A).W,D1 (Ticks: known by engine)
				0x2439, 0x0000, 0x0000,             // MOVE.L (0).L,D2 (CODE + 18)
				0x3038, 0x1500,                     // MOVE.W ($1500).W,D0 (known by the map)
				JMPL, HI(STUB(0)), LO(STUB(0)));
			regs_init(REGS_A, CODE, STACK_A, 0);
			check(m68k_run(t_on, REGS_A, RUNS) == M68K_EVENT(M68K_EVENT_RETURN, 0), "traced standalone run");
			m68k_trace_dump(t_on);
			// Clearing registered traps (count=0) must remove NewHandle classification
			m68k_trace_set_traps(t_on, 0, 0);
			m68k_trace_dump(t_on);
			m68k_destroy(t_on);   // must not duplicate the dump after m68k_trace_dump

			FILE* f = fopen(out_path, "r");
			check(f != NULL, "trace output file written");
			if (f)
			{
				char buf[4096];
				size_t n = fread(buf, 1, sizeof(buf) - 1, f);
				buf[n] = '\0';
				fclose(f);
				const char* p_traps = strstr(buf, "m68k-trace: traps (total=3, unique=2)");
				const char* p_second = p_traps ? strstr(p_traps + 1, "m68k-trace: traps") : NULL;
				const char* p_third = p_second ? strstr(p_second + 1, "m68k-trace: traps") : NULL;
				const char* p_unimpl = strstr(buf, "0xA913  unknown");
				const char* p_impl = strstr(buf, "0xA122  darling");
				char expect_pc[64];
				snprintf(expect_pc, sizeof(expect_pc), "0x1234  size=2  count=2  first_pc=0x%08X", CODE + 6);
				check(p_traps != NULL && p_second != NULL && p_third == NULL, "exact dump count (2 explicit, 0 extra on destroy)");
				check(p_unimpl != NULL && p_impl != NULL && p_unimpl < p_impl, "unimplemented trap sorts before implemented");
				check(strstr(buf, "NewHandle") != NULL, "known trap name printed");
				check(p_second && strstr(p_second, "0xA122  unknown") != NULL, "count=0 clears prior registered traps");
				check(strstr(buf, expect_pc) != NULL, "unlisted lowmem read deduplicated with first PC");
				check(strstr(buf, "0x0000  size=4  count=1") != NULL, "NULL read logged as unlisted");
				check(strstr(buf, "0x016A") == NULL && strstr(buf, "0x0028") == NULL, "Ticks and vector fetch not logged as unlisted");
				check(strstr(buf, "0x1500") == NULL, "a read of a global that the lowmem map lists is not logged as unlisted");
			}
		}
		unlink(out_path);

		// a program that never quits: a run a few seconds after the start writes a snapshot by itself
		m68k_ctx* t_long = create(M68K_MODEL_68030);
		if (t_long)
		{
			wr32(LOWMEM + 0x28, HANDLER);
			PUT(HANDLER, 0x54AF, 0x0002, 0x4E73);   // ADDQ.L #2,2(SP); RTE
			PUT(CODE, 0xA122, JMPL, HI(STUB(0)), LO(STUB(0)));
			regs_init(REGS_A, CODE, STACK_A, 0);
			m68k_run(t_long, REGS_A, RUNS);
			check(access(out_path, F_OK) != 0, "no snapshot right after the start");
			usleep(3100000);
			regs_init(REGS_A, CODE, STACK_A, 0);
			m68k_run(t_long, REGS_A, RUNS);
			check(access(out_path, F_OK) == 0, "a later run writes a snapshot without a dump call or destroy");
			FILE* f = fopen(out_path, "r");
			char buf[1024] = "";
			if (f)
			{
				buf[fread(buf, 1, sizeof(buf) - 1, f)] = '\0';
				fclose(f);
			}
			check(strstr(buf, "m68k-trace: traps (total=2, unique=1)") != NULL, "the snapshot is cumulative");
			m68k_destroy(t_long);
		}
		unlink(out_path);
		unsetenv("DARLING_M68K_TRACE");
		unsetenv("DARLING_M68K_TRACE_OUT");
	}

	if (failures)
		printf("%d checks failed\n", failures);
	return failures ? 1 : skipped ? 77 : 0;
}
