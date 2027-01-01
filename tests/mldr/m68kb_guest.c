// Copyright (C) 2026 Darling contributors
//
// The guest side of the 68k engine on the macOS host-library bridge (LaunchCFMApp/cfm_m68k_stub.c), over the provider shim
// (emu/m68k/macos/m68k_bridge.h) in one process, with no guest: the functions cfm_m68k.c calls (m68k_create, m68k_run and the
// rest, here as stub_m68k_*) must give what the shim's own calls give. A run in slices (DARLING_M68K_SLICE) ends as one run
// does, with the same event, registers and memory; a budget N ends with POLL after exactly N instructions and is never
// swallowed; a budget of 0 runs to an event that is not POLL and is never passed on to the shim; a refusal is a FAULT of size 0;
// and the time zone comes from the guest once a minute.
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include "cfm_m68k_stub.h"
#include "m68kb_test.h"

static int64_t test_time = 1000;
static uint32_t test_zone = 3600;
static unsigned zone_asked;
int64_t stub_test_time(void) { return test_time; }
uint32_t stub_test_zone(void) { zone_asked++; return test_zone; }
const uint8_t* stub_test_guest(uint32_t address) { return G(address); }

// 200 times D0 += 1 (ADDQ, DBRA), then RETURN: some 400 instructions
static void put_loop(void) { PUT(CODE, 0x7000, 0x323C, 199, 0x5280, 0x51C9, 0xFFFC, JMP_STUB(0)); }
// 60 times ADDQ.L #1,D0, then BRA.W back to the start: D0 counts the instructions run, 61 to the round
static void put_count(void)
{
	for (unsigned i = 0; i < 60; i++)
		wr16(CODE + 2 * i, 0x5280);
	PUT(CODE + 120, 0x6000, 0xFF86);
}
// n ADDQ.L #1,D0 (n < 60), then RETURN
static void put_short(unsigned n)
{
	for (unsigned i = 0; i < n; i++)
		wr16(CODE + 2 * i, 0x5280);
	PUT(CODE + 2 * n, JMP_STUB(0));
}

// the shim's own run: one call of `budget` instructions when single, else calls of that size until an event that is not POLL
static uint32_t direct_run(uint32_t regs, uint32_t budget, unsigned* calls, int single)
{
	uint32_t h = create(M68K_MODEL_68030), event;
	event = single ? run(h, regs, budget) : run_sliced(h, regs, budget, calls);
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
	const uint32_t ev_one = direct_run(REGS_A, 1000000u, &calls_direct, 0);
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

// budget N: exactly N instructions (D0 counts them, so a last slice that is too long or a count that was not reduced shows in D0
// and pc), then POLL; the same as one shim run of N, and in calls of the slice size
static void budget_n(unsigned slice, uint32_t n)
{
	char what[140];
	put_count();
	regs_init(REGS_A, CODE, STACK, 0x2700);
	const uint32_t ev_one = direct_run(REGS_A, n, NULL, 1);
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
	snprintf(what, sizeof what, "budget %u in slices of %u: the registers are those of one run of %u", n, slice, n);
	check(memcmp(one, G(REGS_A), sizeof one) == 0, what);
	const uint32_t want_d0 = n - n / 61;
	snprintf(what, sizeof what, "budget %u in slices of %u: D0 is %u (exactly %u instructions), not %u", n, slice, want_d0, n, reg_d(REGS_A, 0));
	check(reg_d(REGS_A, 0) == want_d0, what);
	snprintf(what, sizeof what, "budget %u in slices of %u: %d host calls, %u wanted", n, slice, calls, (n + slice - 1) / slice);
	check(calls == (int) ((n + slice - 1) / slice), what);
	stub_m68k_destroy(ctx);
}

// a program that ends before the budget: the event comes back at once and the rest of the budget is dropped
static void budget_n_ends_early(void)
{
	put_short(19);
	regs_init(REGS_A, CODE, STACK, 0x2700);
	setenv("DARLING_M68K_SLICE", "7", 1);
	m68k_ctx* ctx = stub_create();
	const int before = atomic_load(&pin_calls);
	const uint32_t ev = stub_m68k_run(ctx, REGS_A, 50);
	check(M68K_EVENT_KIND(ev) == M68K_EVENT_RETURN, "budget 50 over a program that returns at instruction 20: RETURN");
	check(reg_d(REGS_A, 0) == 19, "and it ran that program only");
	check(atomic_load(&pin_calls) - before == 3, "in the 3 calls that reach it, not the 8 of the budget");
	stub_m68k_destroy(ctx);
}

// a CPU that is halted (the bit in the block): every run ends at once with POLL and the bit. That POLL is the run's end, not a slice's:
// with no budget the wrapper must return it, not call again for ever, and with a budget it must not count it away
static void halted_cpu(void)
{
	setenv("DARLING_M68K_SLICE", "5", 1);
	put_count();
	m68k_ctx* ctx = stub_create();
	for (uint32_t budget = 0; budget <= 100; budget += 100)
	{
		regs_init(REGS_A, CODE, STACK, 0x2700);
		wr16(REGS_A + offsetof(struct m68k_regs, pending), M68K_PENDING_HALTED);
		const int before = atomic_load(&pin_calls), refusals = atomic_load(&pin_refusals);
		atomic_store(&pin_fail_at, before + 3); // the cap: a wrapper that does not end gets its third host call refused, and ends with a FAULT
		const uint32_t ev = stub_m68k_run(ctx, REGS_A, budget);
		atomic_store(&pin_fail_at, 0);
		check(atomic_load(&pin_refusals) == refusals, budget ? "halted, budget 100: the run ended by itself, before the cap of 3 host calls" : "halted, no budget: the run ended by itself, before the cap of 3 host calls");
		check(M68K_EVENT_KIND(ev) == M68K_EVENT_POLL, budget ? "halted, budget 100: POLL" : "halted, no budget: POLL (the direct engine's)");
		check(rd16(REGS_A + offsetof(struct m68k_regs, pending)) & M68K_PENDING_HALTED, "with the halted bit still in the block");
		check(atomic_load(&pin_calls) - before == 1, "after one host call, not one for every slice of the budget");
	}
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

// a fault some slices into a run with no budget: its address survives the POLLs before it
static void fault_after_polls(void)
{
	setenv("DARLING_M68K_SLICE", "3", 1);
	for (unsigned i = 0; i < 20; i++)
		wr16(CODE + 2 * i, 0x5280);
	PUT(CODE + 40, 0x2239, HI(0x00F00000u), LO(0x00F00000u));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	m68k_ctx* ctx = stub_create();
	const uint32_t ev = stub_m68k_run(ctx, REGS_A, 0);
	check(M68K_EVENT_KIND(ev) == M68K_EVENT_FAULT && M68K_EVENT_ARG(ev) == 4, "a fault in the 8th slice is a FAULT of size 4");
	check(stub_m68k_fault_address(ctx) == 0x00F00000u, "with its address");
	check(reg_d(REGS_A, 0) == 20, "after all 20 instructions before it");
	stub_m68k_destroy(ctx);
}

// a stale handle and NULL: refused, and touching no live context of the same index; the refusals are not printed without end
static void stale_handles(void)
{
	char line[256];
	unsigned lines = 0;
	setenv("DARLING_M68K_SLICE", "50", 1);
	PUT(CODE, 0x7001, 0x2039, HI(0x00F00000u), LO(0x00F00000u), JMP_STUB(0));
	m68k_ctx* a = stub_create();
	stub_m68k_destroy(a);
	m68k_ctx* b = stub_create();
	check(a != b && ((uintptr_t) a & 15) == ((uintptr_t) b & 15), "the next context has the index of the destroyed one, and another handle");
	regs_init(REGS_A, CODE, STACK, 0x2700);
	const uint32_t ev_b = stub_m68k_run(b, REGS_A, 0);
	check(M68K_EVENT_KIND(ev_b) == M68K_EVENT_FAULT && M68K_EVENT_ARG(ev_b) == 4, "the live context faults");
	fflush(stderr);
	const int saved = dup(2);
	FILE* log = tmpfile();
	dup2(fileno(log), 2);
	stub_m68k_destroy(NULL); // nothing to destroy, and nothing said (first, while the few refusals of strays are not used up)
	fflush(stderr);
	check(lseek(fileno(log), 0, SEEK_CUR) == 0, "destroy of NULL says nothing");
	for (unsigned i = 0; i < 6; i++)
	{
		const uint32_t ev = stub_m68k_run(a, REGS_A, 0);
		check(M68K_EVENT_KIND(ev) == M68K_EVENT_FAULT && M68K_EVENT_ARG(ev) == 0, "a run on a stale handle is refused (size 0)");
		stub_m68k_destroy(a);
		check(stub_m68k_run(NULL, REGS_A, 0) == M68K_EVENT(M68K_EVENT_FAULT, 0), "and on NULL");
	}
	// a refusal of the live context after them is its own: it is said (the stale calls did not use its turn)
	const off_t before_live = lseek(fileno(log), 0, SEEK_CUR);
	check(M68K_EVENT_ARG(stub_m68k_run(b, 2, 0)) == 0, "a register block below the low memory is refused (size 0)");
	fflush(stderr);
	check(lseek(fileno(log), 0, SEEK_CUR) > before_live, "and said, though stale handles of its index were refused before");
	// a failed create is said too, though the strays' lines are used up
	const off_t before_create = lseek(fileno(log), 0, SEEK_CUR);
	check(stub_m68k_create(99, LOWMEM, STUBS, NSTUBS) == NULL, "a create that the shim refuses is NULL");
	fflush(stderr);
	check(lseek(fileno(log), 0, SEEK_CUR) > before_create, "and said, after the strays' lines are used up");
	dup2(saved, 2);
	close(saved);
	rewind(log);
	while (fgets(line, sizeof line, log))
		lines++;
	fclose(log);
	check(lines >= 1 && lines <= 5, "the refusals are printed a few times, not once for every call");
	check(stub_m68k_fault_address(b) == 0x00F00000u, "the live context's fault address is not touched by the stale calls");
	check(stub_m68k_set_address_bits(b, 24) == 1, "and it still works");
	stub_m68k_destroy(b);
}

// two threads, each with its own context, code, stack and register block: the shim's contract, and the wrapper's slots
struct thread_job { uint32_t code, regs, stack; unsigned done; };
static void* worker(void* arg)
{
	struct thread_job* j = arg;
	m68k_ctx* ctx = stub_create();
	for (unsigned i = 0; ctx && i < 200; i++)
	{
		regs_init(j->regs, j->code, j->stack, 0x2700);
		const uint32_t ev = stub_m68k_run(ctx, j->regs, 0);
		if (M68K_EVENT_KIND(ev) != M68K_EVENT_RETURN || reg_d(j->regs, 0) != 200)
			break;
		j->done++;
	}
	stub_m68k_destroy(ctx);
	return NULL;
}
static void two_threads(void)
{
	setenv("DARLING_M68K_SLICE", "13", 1);
	PUT(CODE, 0x7000, 0x323C, 199, 0x5280, 0x51C9, 0xFFFC, JMP_STUB(0));
	PUT(CODE_B, 0x7000, 0x323C, 199, 0x5280, 0x51C9, 0xFFFC, JMP_STUB(0));
	struct thread_job jobs[2] = { { CODE, REGS_A, STACK, 0 }, { CODE_B, REGS_B, STACK + 0x8000, 0 } };
	pthread_t t[2];
	for (int i = 0; i < 2; i++)
		pthread_create(&t[i], NULL, worker, &jobs[i]);
	for (int i = 0; i < 2; i++)
		pthread_join(t[i], NULL);
	check(jobs[0].done == 200 && jobs[1].done == 200, "two threads with a context each run 200 times each, with the right result");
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
	budget_n(7, 50);
	budget_n(20, 130);
	budget_n(1, 61);
	budget_n_ends_early();
	halted_cpu();
	budget_zero_never_reaches_the_shim();
	fault_and_refusal();
	fault_after_polls();
	stale_handles();
	two_threads();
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
