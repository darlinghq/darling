// Copyright (C) 2026 Darling contributors
//
// Test of the flat functions of the 68k provider shim (emu/m68k/macos/m68k_bridge.h) on the real engine: every function and every
// error code, the checks of guest addresses at their edges, handles (stale, destroyed twice, foreign, reused slots, the table
// full), a handle used on two threads at once, and a handle used on another thread than the one that made it.
#include <pthread.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include "m68kb_test.h"

#define FOUR_GIB (1ull << 32)
#define UNMAPPED 0x00F00000u

static void test_before_open(void)
{
	uint32_t h = 0;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, 0x10000, 0x11000, 4, ZONE, &h), M68KB_E_WINDOW, "create before open");
	CHECK_CODE(m68kb_close(), M68KB_E_WINDOW, "close before open");
	all_functions(0x11, M68KB_E_WINDOW, "before open");
}

static void test_open(void)
{
	const uint64_t page = (uint64_t) sysconf(_SC_PAGESIZE);
	struct m68kb_host ok = *host_window();
	CHECK_CODE(m68kb_open(NULL), M68KB_E_INVAL, "open NULL");
	struct m68kb_host bad;
	bad = ok; bad.base = (char*) bad.base + 1; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: base not page aligned");
	bad = ok; bad.base = (char*) bad.base + page / 2; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: base half a page off");
	bad = ok; bad.base = NULL;
	{
		const int32_t r = m68kb_open(&bad);
		CHECK_CODE(r, M68KB_E_WINDOW, "open: base 0");
		if (r == M68KB_OK)
			m68kb_close(); // the defect is reported; the test goes on without a window of base 0, which would crash it
	}
	bad = ok; bad.guest_size = FOUR_GIB - page; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: under 4 GiB");
	bad = ok; bad.guest_size = FOUR_GIB + page; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: over 4 GiB (guest addresses are bounded by exactly 4 GiB)");
	bad = ok; bad.guest_size = FOUR_GIB + 1; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: size not whole pages");
	bad = ok; bad.pin = NULL; CHECK_CODE(m68kb_open(&bad), M68KB_E_INVAL, "open: no pin");
	bad = ok; bad.unpin = NULL; CHECK_CODE(m68kb_open(&bad), M68KB_E_INVAL, "open: no unpin");
	bad = ok; bad.guard_after = 0; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: no guard");
	bad = ok; bad.guard_after = page - 1; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: guard under a page");
	bad = ok; bad.guard_after = page / 2; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: guard of half a page (4 KiB on a 16 KiB host)");
	bad = ok; bad.guard_after = page + 1; CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: guard not whole pages");
	bad = ok; bad.base = (void*) (uintptr_t) (UINT64_MAX - FOUR_GIB + 1 - (UINT64_MAX - FOUR_GIB + 1) % page);
	CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: the window wraps around the address space");
	bad = ok; bad.guard_after = UINT64_MAX - (page - 1) + 1 - page; bad.base = (void*) (uintptr_t) (page * 2);
	CHECK_CODE(m68kb_open(&bad), M68KB_E_WINDOW, "open: guest size plus guard wraps");
	uint32_t h = 0;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_E_WINDOW, "still closed after the refused opens");
	CHECK_CODE(m68kb_open(&ok), M68KB_OK, "open");
	CHECK_CODE(m68kb_open(&ok), M68KB_E_WINDOW, "a second open");
	CHECK_CODE(m68kb_close(), M68KB_OK, "close");
	CHECK_CODE(m68kb_close(), M68KB_E_WINDOW, "a second close");
	CHECK_CODE(m68kb_open(&ok), M68KB_OK, "open again after close");
}

static void test_create(void)
{
	uint32_t h = 0;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, ZONE, NULL), M68KB_E_INVAL, "create: NULL handle");
	CHECK_CODE(m68kb_create(6, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: unknown model");
	CHECK_CODE(m68kb_create(0xffffffffu, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: model -1");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, 0xFFFC, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: lowmem under the block");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM + 2, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: lowmem not 4-aligned");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, 0xFFFF0004u, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: lowmem block past 4 GiB");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, TOP, STUBS, NSTUBS, ZONE, &h), M68KB_OK, "create: the lowmem block ends exactly at 4 GiB");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy the edge one");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, 0xFFFE, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: stubs under the block");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS + 1, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: stubs odd");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, 0, ZONE, &h), M68KB_E_INVAL, "create: no stubs");
	// the stubs are never pinned and the engine refuses them too, so the shim's own check shows only in that it refuses before it pins the block of
	// low memory for the engine's create
	{
		const int before = atomic_load(&pin_calls);
		CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, 0xFFFFFFFEu, 2, ZONE, &h), M68KB_E_INVAL, "create: stubs one past 4 GiB");
		CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, 0xFFFFFFFCu, 4, ZONE, &h), M68KB_E_INVAL, "create: stubs that end past 4 GiB");
		check(atomic_load(&pin_calls) == before, "create: stubs past 4 GiB are refused before anything is pinned");
	}
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, 0xFFFFFFFEu, 1, ZONE, &h), M68KB_OK, "create: the last stub is the last word");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy the edge one");
	h = 0;
	// 2 * nstubs does not fit 32 bits: computed in 32 bits it would wrap to a small number
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, 0x80000001u, ZONE, &h), M68KB_E_INVAL, "create: 2 * nstubs wraps 32 bits");
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, 0x80008800u, ZONE, &h), M68KB_E_INVAL, "create: stubs + 2 * nstubs wraps 32 bits");
	CHECK_CODE(m68kb_create(M68K_MODEL_68000, LOWMEM, 0x00FFFFFCu, 3, ZONE, &h), M68KB_E_INVAL, "create: a 68000's stubs past 16 MiB");
	CHECK_CODE(m68kb_create(M68K_MODEL_68010, LOWMEM, 0x01000000u, 1, ZONE, &h), M68KB_E_INVAL, "create: a 68010's stubs at 16 MiB");
	CHECK_CODE(m68kb_create(M68K_MODEL_68000, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_OK, "create: a 68000");
	check(h != 0, "68000 handle");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy the 68000");
	for (uint32_t model = M68K_MODEL_68000; model <= M68K_MODEL_68040; model++)
	{
		h = 0;
		CHECK_CODE(m68kb_create(model, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_OK, "create every model");
		CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy every model");
	}
}

static void test_run_events(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	uint32_t event;
	PUT(CODE, JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "RETURN at stub 0");
	PUT(CODE, JMP_STUB(3));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_NATIVE, "NATIVE at stub 3");
	check(M68K_EVENT_ARG(event) == 3, "NATIVE says which stub");
	PUT(CODE, 0x60FE);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(event == M68K_EVENT(M68K_EVENT_POLL, 0), "POLL after the budget, the word unchanged");
	PUT(CODE, 0x4E72, 0x2700);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_HALT && M68K_EVENT_ARG(event) == 1, "HALT at STOP");
	// a fault is OK with the FAULT event, and the address follows
	PUT(CODE, 0x2039, HI(UNMAPPED), LO(UNMAPPED));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "FAULT on an unmapped read");
	check((M68K_EVENT_ARG(event) & 0xff) == 4 && !(M68K_EVENT_ARG(event) & M68K_FAULT_WRITE), "FAULT: a 4-byte read");
	uint32_t address = 0;
	CHECK_CODE(m68kb_fault_address(h, &address), M68KB_OK, "fault_address");
	check(address == UNMAPPED, "fault_address is the guest address, not the host's");
	check(reg_pc(REGS_A) == CODE, "the registers are those from before the instruction");
	// a write fault
	PUT(CODE, 0x23C0, HI(UNMAPPED + 8), LO(UNMAPPED + 8));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = run(h, REGS_A, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE), "FAULT on a write");
	m68kb_fault_address(h, &address);
	check(address == UNMAPPED + 8, "fault_address of the write");
	// budget 0 is no limit to the engine, and a budget over the maximum is too long a host call: both refused before anything runs
	PUT(CODE, 0x5280, 0x5280, 0x5280, JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	event = 0xdeadbeef;
	CHECK_CODE(m68kb_run(h, REGS_A, 0, &event), M68KB_E_INVAL, "run: budget 0");
	check(event == 0, "a refused run zeroes *event");
	CHECK_CODE(m68kb_run(h, REGS_A, M68KB_BUDGET_MAX + 1, &event), M68KB_E_INVAL, "run: budget over the maximum");
	CHECK_CODE(m68kb_run(h, REGS_A, 0xffffffffu, &event), M68KB_E_INVAL, "run: budget -1");
	check(reg_d(REGS_A, 0) == 0, "a refused run ran nothing");
	event = run(h, REGS_A, M68KB_BUDGET_MAX);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && reg_d(REGS_A, 0) == 3, "the largest budget runs to the event");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
}

// regs: each address at its edge; the block inside 4 GiB or not
static void test_run_addresses(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	uint32_t event = 0xdeadbeef;
	const uint32_t size = M68KB_REGS_SIZE;
	CHECK_CODE(m68kb_run(h, REGS_A, 10, NULL), M68KB_E_INVAL, "run: NULL event");
	CHECK_CODE(m68kb_run(h, 0, 10, &event), M68KB_E_INVAL, "run: regs 0");
	CHECK_CODE(m68kb_run(h, M68K_LOWMEM_SIZE - 4, 10, &event), M68KB_E_INVAL, "run: regs in the low memory block");
	CHECK_CODE(m68kb_run(h, REGS_A + 2, 10, &event), M68KB_E_INVAL, "run: regs not 4-aligned");
	CHECK_CODE(m68kb_run(h, REGS_A + 1, 10, &event), M68KB_E_INVAL, "run: regs odd");
	check(event == 0, "a refused run zeroes *event");
	// the block ends at 4 GiB exactly: inside; one word more: outside
	const uint32_t last = (uint32_t) (FOUR_GIB - size);
	PUT(CODE, JMP_STUB(0));
	regs_init(last, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(run(h, last, 10)) == M68K_EVENT_RETURN, "run: the block ends at the last byte, and runs");
	// a block that is inside but not mapped is the guest's fault, and the address is the guest's
	uint32_t address = 0;
	// the host's pin refuses a block that is not mapped (the call is INVAL, and the run does not start); the engine's own fault guard is
	// what is tested here, for a page that the host let through (it changed after the pin), so the pin says yes
	atomic_store(&pin_bypass, 1);
	check(M68K_EVENT_KIND(run(h, UNMAPPED, 10)) == M68K_EVENT_FAULT, "an unmapped block that the pin let through is a FAULT event");
	atomic_store(&pin_bypass, 0);
	m68kb_fault_address(h, &address);
	check(address == UNMAPPED, "the fault is at regs");
	CHECK_CODE(m68kb_run(h, last + 4, 10, &event), M68KB_E_INVAL, "run: the block ends one word past 4 GiB");
	CHECK_CODE(m68kb_run(h, 0xFFFFFFFCu, 10, &event), M68KB_E_INVAL, "run: the block wraps around 32 bits");
	CHECK_CODE(m68kb_run(h, 0xFFFFFFFFu & ~3u, 10, &event), M68KB_E_INVAL, "run: the block starts in the last word");
	// the shim's own check of the range, not the host's pin: a pin that says yes to anything must not make a block past 4 GiB run
	{
		const int before = atomic_load(&pin_calls);
		atomic_store(&pin_bypass, 1);
		CHECK_CODE(m68kb_run(h, last + 4, 10, &event), M68KB_E_INVAL, "run: one word past 4 GiB, the pin says yes to anything");
		CHECK_CODE(m68kb_run(h, 0xFFFFFFFCu, 10, &event), M68KB_E_INVAL, "run: the block wraps, the pin says yes to anything");
		atomic_store(&pin_bypass, 0);
		check(atomic_load(&pin_calls) == before, "run: a block past 4 GiB is refused before the pin is asked");
	}
	// a block that is mapped, at the edge of the mapped memory: inside
	regs_init(base + GUEST_SIZE - size, CODE, STACK, 0x2700);
	PUT(CODE, JMP_STUB(0));
	check(M68K_EVENT_KIND(run(h, base + GUEST_SIZE - size, 10)) == M68K_EVENT_RETURN, "a block at the end of the mapped memory runs");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
}

static void test_settings(void)
{
	uint32_t h = create(M68K_MODEL_68020), ok = 77;
	CHECK_CODE(m68kb_set_address_bits(h, 24, &ok), M68KB_OK, "24 bits");
	check(ok == 1, "a 68020 takes 24 bits");
	CHECK_CODE(m68kb_set_address_bits(h, 32, &ok), M68KB_OK, "32 bits");
	check(ok == 1, "a 68020 takes 32 bits");
	CHECK_CODE(m68kb_set_address_bits(h, 16, &ok), M68KB_E_INVAL, "16 bits");
	CHECK_CODE(m68kb_set_address_bits(h, 0, &ok), M68KB_E_INVAL, "0 bits");
	CHECK_CODE(m68kb_set_address_bits(h, 24, NULL), M68KB_E_INVAL, "address bits: NULL ok");
	// 24-bit addresses: the high byte is ignored, so a read of 0x?? alias lands in the mapped data
	wr32(DATA, 0x11223344);
	PUT(CODE, 0x2039, HI(0xAA000000u | (DATA & 0xFFFFFF)), LO(0xAA000000u | (DATA & 0xFFFFFF)), JMP_STUB(0));
	m68kb_set_address_bits(h, 24, &ok);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	run(h, REGS_A, 100);
	check(reg_d(REGS_A, 0) == 0x11223344, "24 bits: the high byte of an address is ignored");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
	h = create(M68K_MODEL_68000);
	CHECK_CODE(m68kb_set_address_bits(h, 32, &ok), M68KB_OK, "a 68000 asked for 32 bits");
	check(ok == 0, "a 68000 does not take 32 bits (the engine's 0 comes through)");
	CHECK_CODE(m68kb_set_address_bits(h, 24, &ok), M68KB_OK, "a 68000 with 24 bits");
	check(ok == 1, "a 68000 takes 24");
	m68kb_destroy(h);

	h = create(M68K_MODEL_68020);
	CHECK_CODE(m68kb_set_stub(h, 0, M68K_STUB_PACK4, &ok), M68KB_E_INVAL, "stub 0");
	CHECK_CODE(m68kb_set_stub(h, NSTUBS, M68K_STUB_PACK4, &ok), M68KB_E_INVAL, "stub nstubs");
	CHECK_CODE(m68kb_set_stub(h, 0xffffffffu, M68K_STUB_PACK4, &ok), M68KB_E_INVAL, "stub -1");
	CHECK_CODE(m68kb_set_stub(h, 1, 3, &ok), M68KB_E_INVAL, "stub kind 3");
	CHECK_CODE(m68kb_set_stub(h, 1, 6, &ok), M68KB_E_INVAL, "stub kind 6");
	CHECK_CODE(m68kb_set_stub(h, 1, 9, &ok), M68KB_E_INVAL, "stub kind 9");
	CHECK_CODE(m68kb_set_stub(h, 1, M68K_STUB_PACK4, NULL), M68KB_E_INVAL, "stub: NULL ok");
	const uint32_t kinds[] = { M68K_STUB_PACK4, M68K_STUB_PACK5, M68K_STUB_PACK7, M68K_STUB_SANE_HALT, M68K_STUB_NONE };
	for (unsigned i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
	{
		ok = 77;
		CHECK_CODE(m68kb_set_stub(h, NSTUBS - 1, kinds[i], &ok), M68KB_OK, "every stub kind");
		check(ok == 1, "the engine's 1 for a stub kind");
	}
	CHECK_CODE(m68kb_set_stub(h, NSTUBS - 1, M68K_STUB_PACK4, &ok), M68KB_OK, "the last stub");
	m68kb_destroy(h);

	h = create(M68K_MODEL_68020);
	uint32_t on = 77;
	CHECK_CODE(m68kb_trace_enabled(h, &on), M68KB_OK, "trace_enabled");
	check(on == 0, "no tracing without DARLING_M68K_TRACE");
	CHECK_CODE(m68kb_trace_enabled(h, NULL), M68KB_E_INVAL, "trace_enabled: NULL");
	const uint32_t map = M68K_LOWMEM_SIZE / 8;
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, DATA, map), M68KB_OK, "lowmem map");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, DATA, map + 1), M68KB_E_INVAL, "lowmem map: wrong size");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, DATA, 0), M68KB_E_INVAL, "lowmem map: no bytes");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, M68K_LOWMEM_SIZE - 8, map), M68KB_E_INVAL, "lowmem map: in the low memory block");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, (uint32_t) (FOUR_GIB - map), map), M68KB_OK, "lowmem map: ends at 4 GiB");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, (uint32_t) (FOUR_GIB - map) + 4, map), M68KB_E_INVAL, "lowmem map: past 4 GiB");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, 0xFFFFFFF8u, map), M68KB_E_INVAL, "lowmem map: wraps");
	CHECK_CODE(m68kb_trace_set_traps(h, DATA, 2), M68KB_OK, "traps");
	CHECK_CODE(m68kb_trace_set_traps(h, 0, 0), M68KB_OK, "no traps at any address");
	CHECK_CODE(m68kb_trace_set_traps(h, M68K_LOWMEM_SIZE - 8, 1), M68KB_E_INVAL, "traps: in the low memory block");
	CHECK_CODE(m68kb_trace_set_traps(h, (uint32_t) (FOUR_GIB - 2 * M68K_TRACE_TRAP_SIZE), 2), M68KB_OK, "traps: end at 4 GiB");
	CHECK_CODE(m68kb_trace_set_traps(h, (uint32_t) (FOUR_GIB - 2 * M68K_TRACE_TRAP_SIZE) + 4, 2), M68KB_E_INVAL, "traps: past 4 GiB");
	CHECK_CODE(m68kb_trace_set_traps(h, 0xFFFFFFF8u, 0x20000000u), M68KB_E_INVAL, "traps: count * 8 wraps 32 bits");
	CHECK_CODE(m68kb_trace_set_traps(h, DATA, 0x20000000u), M68KB_E_INVAL, "traps: a table that does not fit");
	// the engine keeps at most M68K_TRACE_MAX_TRAPS entries and only prints a message for more, so the shim must refuse such a table, and
	// before it pins up to 4 GiB of the guest for nothing
	{
		const int before = atomic_load(&pin_calls);
		CHECK_CODE(m68kb_trace_set_traps(h, DATA, M68K_TRACE_MAX_TRAPS + 1), M68KB_E_INVAL, "traps: one more than the engine keeps");
		CHECK_CODE(m68kb_trace_set_traps(h, DATA, 16777216u), M68KB_E_INVAL, "traps: 16 million entries");
		check(atomic_load(&pin_calls) == before, "traps: a table that is too long pins nothing");
		CHECK_CODE(m68kb_trace_set_traps(h, DATA, M68K_TRACE_MAX_TRAPS), M68KB_OK, "traps: exactly the most the engine keeps");
	}
	// (with tracing off the engine does nothing with the tables; with it on, the valid calls above are the engine's)
	wr32(LOWMEM + M68K_LM_TICKS, 0);
	wr32(LOWMEM + M68K_LM_TIME, 0);
	CHECK_CODE(m68kb_clock_sync(h), M68KB_OK, "clock_sync");
	check(rd32(LOWMEM + M68K_LM_TIME) > 3000000000u, "clock_sync stores the time of day in the block of low memory");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == ZONE, "clock_sync stores the zone that create was given");
	// a zone change touches no guest memory: the block has the new zone after the next clock sync (or run), not before
	CHECK_CODE(m68kb_set_time_zone(h, 7200), M68KB_OK, "set_time_zone");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == ZONE, "set_time_zone stores nothing by itself");
	CHECK_CODE(m68kb_clock_sync(h), M68KB_OK, "clock_sync after a zone change");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == 7200, "the next clock sync stores the new zone");
	m68kb_destroy(h);
}

// The zone that create is given reaches the block of low memory, and the 68k code reads it there: a zone that is no zone of this Mac or
// of the C library, positive and negative, after create, after a change and a clock sync, and at the start of a run after a change
static uint32_t read_zone(uint32_t h)
{
	PUT(CODE, 0x2039, HI(M68K_LM_TIME_ZONE), LO(M68K_LM_TIME_ZONE), JMP_STUB(0)); // MOVE.L (M68K_LM_TIME_ZONE).L,D0
	regs_init(REGS_A, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(run(h, REGS_A, 100)) == M68K_EVENT_RETURN, "the zone reader returns");
	return reg_d(REGS_A, 0);
}
static void test_zone(void)
{
	static const int32_t zones[] = { 12345, -23456 };
	for (unsigned i = 0; i < 2; i++)
	{
		const int32_t z = zones[i];
		uint32_t h = 0;
		wr32(LOWMEM + M68K_LM_TIME_ZONE, 0);
		CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, (uint32_t) z, &h), M68KB_OK, "create with a zone");
		check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) z, "create stores the zone it was given in the block");
		check(read_zone(h) == (uint32_t) z, "the 68k code reads that zone after create");
		CHECK_CODE(m68kb_set_time_zone(h, (uint32_t) -z), M68KB_OK, "set_time_zone");
		CHECK_CODE(m68kb_clock_sync(h), M68KB_OK, "clock_sync");
		check(read_zone(h) == (uint32_t) -z, "the 68k code reads the changed zone after a clock sync");
		CHECK_CODE(m68kb_set_time_zone(h, (uint32_t) z), M68KB_OK, "set_time_zone back");
		check(read_zone(h) == (uint32_t) z, "and the start of the next run stores a change that no clock sync took");
		CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
	}
}

int main(void)
{
	watchdog(120);
	test_before_open();
	if (!map_window())
		return 1;
	test_open();
	test_create();
	test_run_events();
	test_run_addresses();
	test_settings();
	test_zone();
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_flat\n");
	return 0;
}
