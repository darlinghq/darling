// Copyright (C) 2026 Darling contributors
//
// The guest side of the 68k engine on the macOS host-library bridge (LaunchCFMApp/cfm_m68k_stub.c), over the provider shim
// (emu/m68k/macos/m68k_bridge.h) in one process, with no guest: the functions cfm_m68k.c calls (m68k_create, m68k_run and the
// rest, here as stub_m68k_*) must give what the shim's own calls give. A run in slices (DARLING_M68K_SLICE) ends as one run
// does, with the same event, registers and memory; a budget N ends with POLL after exactly N instructions and is never
// swallowed; a budget of 0 runs to an event that is not POLL and is never passed on to the shim; a refusal is a FAULT of size 0;
// and the time zone comes from the guest once a minute.
#include <stdlib.h>
#include "cfm_m68k_stub.h"
#include "m68kb_test.h"

static int64_t test_time = 1000;
static uint32_t test_zone = 3600;
static unsigned zone_asked;
int64_t stub_test_time(void) { return test_time; }
uint32_t stub_test_zone(void) { zone_asked++; return test_zone; }

// 200 times D0 += 1 (ADDQ, DBRA), then RETURN: some 400 instructions
static void put_loop(void) { PUT(CODE, 0x7000, 0x323C, 199, 0x5280, 0x51C9, 0xFFFC, JMP_STUB(0)); }
// an endless loop: BRA to itself
static void put_spin(void) { PUT(CODE, 0x7001, 0x60FE); }

static uint32_t direct_run(uint32_t regs, uint32_t budget, unsigned* calls)
{
	uint32_t h = create(M68K_MODEL_68030), event;
	event = run_sliced(h, regs, budget, calls);
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy (direct)");
	return event;
}

static m68k_ctx* stub_create(void)
{
	m68k_ctx* ctx = stub_m68k_create(M68K_MODEL_68030, LOWMEM, STUBS, NSTUBS);
	check(ctx != NULL, "create gives a context");
	return ctx;
}

// the wrapper's run of a program in slices of `slice`, against one run of the shim: the same event and registers, and as many calls as the slices say
static void sliced_like_one_run(const char* name, void (*put)(void), unsigned slice, uint32_t want_kind)
{
	char what[120];
	uint8_t one[sizeof(struct m68k_regs)];
	put();
	regs_init(REGS_A, CODE, STACK, 0x2700);
	unsigned calls_direct = 0;
	const uint32_t ev_one = direct_run(REGS_A, 1000000u, &calls_direct);
	memcpy(one, G(REGS_A), sizeof one);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	snprintf(what, sizeof what, "%u", slice);
	setenv("DARLING_M68K_SLICE", what, 1);
	m68k_ctx* ctx = stub_create();
	const int before = atomic_load(&pin_calls);
	const uint32_t ev = stub_m68k_run(ctx, REGS_A, 0);
	const int calls = atomic_load(&pin_calls) - before;
	snprintf(what, sizeof what, "%s, slice %u: the event", name, slice);
	check(ev == ev_one && M68K_EVENT_KIND(ev) == want_kind, what);
	snprintf(what, sizeof what, "%s, slice %u: the register block", name, slice);
	check(memcmp(one, G(REGS_A), sizeof one) == 0, what);
	// D0 counts the loop, so the instructions are known: 2 + 2 * 200 + 1 to the JMP, the RETURN one more
	snprintf(what, sizeof what, "%s, slice %u: %d host calls, at least %u", name, slice, calls, 403u / slice);
	check(calls >= (int) (403u / slice) && (slice >= 1000 ? calls == 1 : 1), what);
	stub_m68k_destroy(ctx);
}

// budget N: exactly N instructions, then POLL; the same as one shim run of N
static void budget_n(unsigned slice, uint32_t n)
{
	char what[120];
	put_spin();
	regs_init(REGS_A, CODE, STACK, 0x2700);
	const uint32_t ev_one = direct_run(REGS_A, n, NULL);
	uint8_t one[sizeof(struct m68k_regs)];
	memcpy(one, G(REGS_A), sizeof one);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	snprintf(what, sizeof what, "%u", slice);
	setenv("DARLING_M68K_SLICE", what, 1);
	m68k_ctx* ctx = stub_create();
	const int before = atomic_load(&pin_calls), refusals = atomic_load(&pin_refusals), cap = (int) ((n + slice - 1) / slice) + 2;
	atomic_store(&pin_fail_at, before + cap); // a run that does not end on its own gets its cap-th host call refused, and ends with a FAULT
	const uint32_t ev = stub_m68k_run(ctx, REGS_A, n);
	atomic_store(&pin_fail_at, 0);
	const int calls = atomic_load(&pin_calls) - before;
	snprintf(what, sizeof what, "budget %u in slices of %u: the run ended by itself, before the cap of %d host calls", n, slice, cap);
	check(atomic_load(&pin_refusals) == refusals, what);
	snprintf(what, sizeof what, "budget %u in slices of %u: POLL, as one shim run gives", n, slice);
	check(ev == ev_one && M68K_EVENT_KIND(ev) == M68K_EVENT_POLL, what);
	snprintf(what, sizeof what, "budget %u in slices of %u: the registers are those of %u instructions", n, slice, n);
	check(memcmp(one, G(REGS_A), sizeof one) == 0, what);
	snprintf(what, sizeof what, "budget %u in slices of %u: %d host calls, %u wanted", n, slice, calls, (n + slice - 1) / slice);
	check(calls == (int) ((n + slice - 1) / slice), what);
	stub_m68k_destroy(ctx);
}

static void budget_zero_never_reaches_the_shim(void)
{
	// a program that does not stop: a budget of 0 in slices must not give POLL back, and no shim call has a budget of 0 (the shim
	// would refuse it and the run would end as a FAULT of size 0). A STOP ends it: HALT
	PUT(CODE, 0x7605, 0x4E72, 0x2700, 0x7801);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	setenv("DARLING_M68K_SLICE", "1", 1);
	m68k_ctx* ctx = stub_create();
	const uint32_t ev = stub_m68k_run(ctx, REGS_A, 0);
	check(M68K_EVENT_KIND(ev) == M68K_EVENT_HALT, "budget 0 runs on through POLL to the HALT of a STOP");
	check(reg_d(REGS_A, 3) == 5, "the registers of the STOP program");
	stub_m68k_destroy(ctx);
}

static void fault_and_refusal(void)
{
	setenv("DARLING_M68K_SLICE", "50", 1);
	PUT(CODE, 0x7001, 0x2039, HI(0x00F00000u), LO(0x00F00000u), JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	m68k_ctx* ctx = stub_create();
	uint32_t ev = stub_m68k_run(ctx, REGS_A, 0);
	check(M68K_EVENT_KIND(ev) == M68K_EVENT_FAULT && M68K_EVENT_ARG(ev) == 4, "a guest fault is a FAULT of size 4");
	check(stub_m68k_fault_address(ctx) == 0x00F00000u, "and its address is the guest's");
	stub_m68k_destroy(ctx);
	// a handle that is gone: the shim refuses, the run is a FAULT of size 0 at 0, and the fault address is 0
	ev = stub_m68k_run(ctx, REGS_A, 0);
	check(M68K_EVENT_KIND(ev) == M68K_EVENT_FAULT && M68K_EVENT_ARG(ev) == 0, "a refused run is a FAULT of size 0");
	check(stub_m68k_fault_address(ctx) == 0, "and has no fault address");
}

static void optional_calls_and_errors(void)
{
	m68k_ctx* ctx = stub_create();
	uint32_t h = (uint32_t) (uintptr_t) ctx, ok = 7;
	check(stub_m68k_set_address_bits(ctx, 24) == 1, "24 address bits");
	check(stub_m68k_set_address_bits(ctx, 16) == 0, "16 address bits are refused (0)");
	CHECK_CODE(m68kb_set_stub(h, 1, M68K_STUB_SANE_HALT, &ok), M68KB_OK, "the shim's set_stub");
	check(stub_m68k_set_stub(ctx, 1, M68K_STUB_SANE_HALT) == ok, "set_stub answers as the shim does");
	check(stub_m68k_set_stub(ctx, 99, M68K_STUB_SANE_HALT) == 0, "an impossible stub is 0");
	check(stub_m68k_trace_enabled(ctx) == 0, "no trace");
	stub_m68k_destroy(ctx);
	check(stub_m68k_set_address_bits(ctx, 24) == 0 && stub_m68k_trace_enabled(ctx) == 0, "a destroyed context answers 0");
	check(stub_m68k_create(99, LOWMEM, STUBS, NSTUBS) == NULL, "a CPU model that does not exist is NULL");
}

// the zone, seconds east of UTC as the guest's libc gives it: a value east (+5:30) and one west (-8:00) of UTC, neither this
// Mac's. The block of low memory has it after create and a run; a change comes with the next run; the guest's libc is asked
// once a minute at most, by the clock of the seam (no waiting).
static void run_once(m68k_ctx* ctx, uint32_t slice)
{
	char what[16];
	snprintf(what, sizeof what, "%u", slice);
	setenv("DARLING_M68K_SLICE", what, 1);
	put_loop();
	regs_init(REGS_A, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(stub_m68k_run(ctx, REGS_A, 0)) == M68K_EVENT_RETURN, "the loop returns");
}
static void zone_once_a_minute(void)
{
	static const int32_t east = 5 * 3600 + 1800, west = -8 * 3600;
	test_time = 5000;
	test_zone = (uint32_t) east;
	zone_asked = 0;
	m68k_ctx* ctx = stub_create();
	check(zone_asked == 1, "create asks the guest's libc once");
	run_once(ctx, 100000);
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) east, "east of UTC: the guest's zone is in the block after create");
	test_zone = (uint32_t) west;
	test_time += 59;
	run_once(ctx, 7); // a run of many calls within the minute
	check(zone_asked == 1, "no second question within the minute, however many calls a run makes");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) east, "a new zone is not taken before the minute");
	test_time += 1;
	run_once(ctx, 7);
	check(zone_asked == 2, "one question after the minute");
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) west, "west of UTC: the change arrives with the next run, with its sign");
	run_once(ctx, 7);
	check(zone_asked == 2, "and not again");
	test_zone = (uint32_t) east;
	test_time -= 1000; // the clock went back
	run_once(ctx, 100000);
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) east, "a clock that went back is a reason to ask again");
	stub_m68k_destroy(ctx);
	// a zone west of UTC at create: the sign gets through the first call too
	test_zone = (uint32_t) west;
	ctx = stub_create();
	run_once(ctx, 100000);
	check(rd32(LOWMEM + M68K_LM_TIME_ZONE) == (uint32_t) west, "west of UTC at create: the guest's zone, with its sign");
	stub_m68k_destroy(ctx);
}

// a handle is 32 bits wide: after thousands of creates its generation is in the high half, and it still finds its engine
static void handle_width(void)
{
	m68k_ctx* ctx = NULL;
	for (unsigned i = 0; i < 4200; i++)
	{
		ctx = stub_create();
		if (!ctx || i == 4199)
			break;
		stub_m68k_destroy(ctx);
	}
	check(ctx && (uintptr_t) ctx > 0xffffu, "the generation of a handle is in its upper bits");
	if (ctx)
	{
		run_once(ctx, 100000);
		check(reg_d(REGS_A, 0) == 200, "a run on a handle over 16 bits");
		stub_m68k_destroy(ctx);
	}
}

int main(void)
{
	watchdog(170);
	if (!map_window())
		return 1;
	open_shim();
	static const unsigned slices[] = { 1, 7, 100, 1000 };
	for (unsigned i = 0; i < sizeof(slices) / sizeof(slices[0]); i++)
		sliced_like_one_run("loop", put_loop, slices[i], M68K_EVENT_RETURN);
	for (unsigned i = 0; i < sizeof(slices) / sizeof(slices[0]); i++)
		budget_n(slices[i], 50);
	budget_n(7, 7);
	budget_n(1000, 50);
	budget_zero_never_reaches_the_shim();
	fault_and_refusal();
	optional_calls_and_errors();
	zone_once_a_minute();
	handle_width();
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_guest\n");
	return 0;
}
