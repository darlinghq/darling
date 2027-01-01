// Copyright (C) 2026 Darling contributors
//
// Test of the handles of the 68k provider shim (emu/m68k/macos/m68k_bridge.h): stale, destroyed twice, foreign and reused
// handles, the table full, a handle used on two threads at once (BUSY, which never blocks), a call from a signal handler of the
// thread that is in a run, and a handle made, run and destroyed on three different threads.
#include <pthread.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include "m68kb_test.h"

#define FOUR_GIB (1ull << 32)
#define UNMAPPED 0x00F00000u

static void test_handles(void)
{
	uint32_t a = create(M68K_MODEL_68020);
	all_functions(0, M68KB_E_HANDLE, "handle 0");
	all_functions(a + (1u << M68KB_HANDLE_INDEX_BITS), M68KB_E_HANDLE, "wrong generation");
	all_functions(a ^ 1u, M68KB_E_HANDLE, "a free slot (same generation)");
	all_functions(a ^ (1u << 31), M68KB_E_HANDLE, "high generation bit flipped");
	all_functions(a ^ 0xF, M68KB_E_HANDLE, "another slot");
	all_functions(0xffffffffu, M68KB_E_HANDLE, "all ones");
	CHECK_CODE(m68kb_destroy(a), M68KB_OK, "destroy");
	all_functions(a, M68KB_E_HANDLE, "destroyed");
	// the slot is reused: the old handle is the same index with another generation, and must stay refused
	const uint32_t b = create(M68K_MODEL_68020);
	check((a & (M68KB_MAX_HANDLES - 1)) == (b & (M68KB_MAX_HANDLES - 1)), "the slot is reused");
	check(a != b, "a reused slot has another handle");
	all_functions(a, M68KB_E_HANDLE, "stale, the slot reused");
	uint32_t v;
	CHECK_CODE(m68kb_fault_address(b, &v), M68KB_OK, "the new handle works");
	CHECK_CODE(m68kb_destroy(b), M68KB_OK, "destroy b");
	CHECK_CODE(m68kb_destroy(b), M68KB_E_HANDLE, "destroyed twice");
	CHECK_CODE(m68kb_destroy(no_handle), M68KB_E_HANDLE, "destroy 0");
	// the generations of one slot are all different for many lives
	uint32_t seen[64];
	for (unsigned i = 0; i < 64; i++)
	{
		seen[i] = create(M68K_MODEL_68020);
		for (unsigned j = 0; j < i; j++)
			check(seen[i] != seen[j], "no handle repeats");
		m68kb_destroy(seen[i]);
	}
	// the table: 16 at once, the 17th is NOMEM, then a free slot again
	uint32_t hs[M68KB_MAX_HANDLES + 1];
	for (unsigned i = 0; i < M68KB_MAX_HANDLES; i++)
		hs[i] = create(M68K_MODEL_68020);
	uint32_t extra = 77;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, ZONE, &extra), M68KB_E_TABLE, "the 17th create");
	check(extra == 0, "a refused create zeroes *handle");
	CHECK_CODE(m68kb_close(), M68KB_E_BUSY, "close with live handles");
	CHECK_CODE(m68kb_destroy(hs[5]), M68KB_OK, "destroy one of 16");
	hs[16] = create(M68K_MODEL_68020);
	for (unsigned i = 0; i <= M68KB_MAX_HANDLES; i++)
		if (i != 5)
			CHECK_CODE(m68kb_destroy(hs[i]), M68KB_OK, "destroy all");
	CHECK_CODE(m68kb_close(), M68KB_OK, "close when none is live");
	CHECK_CODE(m68kb_open(host_window()), M68KB_OK, "reopen");
}

// ---- threads ----
struct spin { uint32_t h; uint32_t regs; uint32_t event; int32_t result; atomic_int started; };
static void* spin_thread(void* arg)
{
	struct spin* s = arg;
	atomic_store(&s->started, 1);
	s->result = m68kb_run(s->h, s->regs, 1000, &s->event);
	return NULL;
}
static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double) t.tv_sec + 1e-9 * (double) t.tv_nsec;
}

static void test_busy(void)
{
	const uint32_t a = create(M68K_MODEL_68020), b = create(M68K_MODEL_68020);
	// CODE: wait until the byte at FLAG is not 0, then RETURN
	PUT(CODE, JMP_STUB(0));
	PUT(CODE_B, JMP_STUB(0));
	*(volatile uint8_t*) G(FLAG) = 0;
	regs_init(REGS_A, CODE, STACK, 0x2700);
	regs_init(REGS_B, CODE_B, STACK - 0x1000, 0x2700);
	struct spin s = { a, REGS_A, 0, -99, 0 };
	pthread_t t;
	pin_gate_arm(); // the thread is held in the pin: the handle is taken, the engine has not run
	pthread_create(&t, NULL, spin_thread, &s);
	pin_gate_wait_entered();
	uint32_t v = 0, event = 0;
	const double t0 = now();
	CHECK_CODE(m68kb_run(a, REGS_B, 10, &event), M68KB_E_BUSY, "a second run on a running handle");
	CHECK_CODE(m68kb_destroy(a), M68KB_E_BUSY, "destroy of a running handle");
	CHECK_CODE(m68kb_fault_address(a, &v), M68KB_E_BUSY, "fault_address of a running handle");
	CHECK_CODE(m68kb_set_stub(a, 1, M68K_STUB_NONE, &v), M68KB_E_BUSY, "set_stub of a running handle");
	CHECK_CODE(m68kb_set_address_bits(a, 32, &v), M68KB_E_BUSY, "set_address_bits of a running handle");
	CHECK_CODE(m68kb_clock_sync(a), M68KB_E_BUSY, "clock_sync of a running handle");
	CHECK_CODE(m68kb_trace_enabled(a, &v), M68KB_E_BUSY, "trace_enabled of a running handle");
	check(now() - t0 < 0.05, "BUSY never blocks");
	// another handle runs in parallel
	event = run(b, REGS_B, 100);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "another handle runs while the first does");
	// a stale handle is refused as stale, not as busy
	CHECK_CODE(m68kb_run(a + (1u << M68KB_HANDLE_INDEX_BITS), REGS_B, 10, &event), M68KB_E_HANDLE, "stale is not busy");
	atomic_store(&pin_gate_release, 1);
	pthread_join(t, NULL);
	check(s.result == M68KB_OK && M68K_EVENT_KIND(s.event) == M68K_EVENT_RETURN, "the running handle ends with RETURN");
	CHECK_CODE(m68kb_fault_address(a, &v), M68KB_OK, "free again after the run");
	CHECK_CODE(m68kb_destroy(a), M68KB_OK, "destroy after the run");
	CHECK_CODE(m68kb_destroy(b), M68KB_OK, "destroy b");
}

// a signal handler of the running thread that calls on the same handle: the engine is not reentrant
static uint32_t sig_handle;
static atomic_int sig_result = 77;
static void on_alarm(int sig)
{
	(void) sig;
	uint32_t event;
	atomic_store(&sig_result, m68kb_run(sig_handle, REGS_B, 10, &event));
	uint32_t v;
	if (m68kb_destroy(sig_handle) != M68KB_E_BUSY || m68kb_fault_address(sig_handle, &v) != M68KB_E_BUSY)
		atomic_store(&sig_result, 1000);
	atomic_store(&pin_gate_release, 1);
}
static void test_reentry(void)
{
	sig_handle = create(M68K_MODEL_68020);
	PUT(CODE, JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	pin_gate_arm(); // the alarm comes while the run is held in the pin, so it is in the call for certain
	struct sigaction sa = { .sa_handler = on_alarm }, old;
	sigaction(SIGALRM, &sa, &old);
	atomic_store(&pin_gate_signal, SIGALRM);
	const uint32_t event = run(sig_handle, REGS_A, 1000);
	atomic_store(&pin_gate_signal, 0);
	sigaction(SIGALRM, &old, NULL);
	check(atomic_load(&sig_result) == M68KB_E_BUSY, "a run, destroy and fault_address from a signal handler inside the run are BUSY");
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the interrupted run goes on");
	CHECK_CODE(m68kb_destroy(sig_handle), M68KB_OK, "destroy after");
}

// a handle made on one thread, run on another, destroyed on a third
static void* make_thread(void* arg) { *(uint32_t*) arg = create(M68K_MODEL_68020); return NULL; }
static void* run_thread(void* arg)
{
	uint32_t* ev = arg;
	ev[1] = run(ev[0], REGS_A, 100);
	return NULL;
}
static void* kill_thread(void* arg) { CHECK_CODE(m68kb_destroy(*(uint32_t*) arg), M68KB_OK, "destroy on another thread"); return NULL; }
static void test_threads(void)
{
	pthread_t t;
	uint32_t ev[2] = { 0, 0 };
	pthread_create(&t, NULL, make_thread, &ev[0]);
	pthread_join(t, NULL);
	check(ev[0] != 0, "created on a thread");
	PUT(CODE, JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	pthread_create(&t, NULL, run_thread, ev);
	pthread_join(t, NULL);
	check(M68K_EVENT_KIND(ev[1]) == M68K_EVENT_RETURN, "run on another thread");
	regs_init(REGS_A, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(run(ev[0], REGS_A, 100)) == M68K_EVENT_RETURN, "and on the main thread");
	pthread_create(&t, NULL, kill_thread, &ev[0]);
	pthread_join(t, NULL);
	all_functions(ev[0], M68KB_E_HANDLE, "destroyed on another thread");
}

// A stale handle on one thread must not disturb correct calls of another on the live handle of the same slot (arch review M1): the stale
// calls may only get HANDLE, and the correct ones must always get OK. Three stale calls, each of a kind that used to write to the slot.
static atomic_int race_stop;
static uint32_t race_live, race_stale;
static void* stale_thread(void* arg)
{
	(void) arg;
	uint32_t v;
	while (!atomic_load(&race_stop))
	{
		int32_t r = m68kb_fault_address(race_stale, &v);
		if (r != M68KB_E_HANDLE) { printf("FAIL: a stale fault_address gave %d\n", r); atomic_fetch_add(&failures, 1); break; }
		r = m68kb_destroy(race_stale);
		if (r != M68KB_E_HANDLE) { printf("FAIL: a stale destroy gave %d\n", r); atomic_fetch_add(&failures, 1); break; }
	}
	return NULL;
}
// Two or more threads call on ONE live handle at the same time: at most one may be inside (its pin is taken with the slot BUSY and given
// back before the slot is IDLE again), so the pins of that handle never overlap: pins_in_max is 1. This is what turns red when the
// compare-exchange of a call becomes a plain load and a store (the test is a race: it is repeated in rounds, and a round with no call
// refused as BUSY would prove nothing, so that is a failure too).
static atomic_int tc_ok, tc_busy, tc_other;
static uint32_t tc_handle;
static void* twocall_thread(void* arg)
{
	(void) arg;
	for (int i = 0; i < 100000; i++)
	{
		int r = m68kb_clock_sync(tc_handle);
		atomic_fetch_add(r == M68KB_OK ? &tc_ok : r == M68KB_E_BUSY ? &tc_busy : &tc_other, 1);
	}
	return NULL;
}
// Limits: on a machine with one core the defect (two calls in one slot) would probably pass by luck, since a thread would have to be
// stopped between two instructions. At macOS's background priority the threads starve and the watchdog ends the test, so do not run
// it at that priority.
static void test_twocall(void)
{
	tc_handle = create(M68K_MODEL_68020);
	atomic_store(&pin_slow, 1);
	for (int round = 0; round < 5; round++)
	{
		atomic_store(&pins_in_max, 0);
		pthread_t t[3];
		for (int i = 0; i < 3; i++)
			pthread_create(&t[i], NULL, twocall_thread, NULL);
		for (int i = 0; i < 3; i++)
			pthread_join(t[i], NULL);
		check(atomic_load(&pins_in_max) == 1, "twocall: two calls on one handle were inside at once");
	}
	atomic_store(&pin_slow, 0);
	check(atomic_load(&tc_other) == 0, "twocall: every call gave OK or BUSY");
	check(atomic_load(&tc_busy) > 0 && atomic_load(&tc_ok) > 0, "twocall: the threads did meet (some calls BUSY, some OK)");
	CHECK_CODE(m68kb_destroy(tc_handle), M68KB_OK, "twocall: destroy");
}
// the generation never becomes 0 (a handle of generation 0 is no handle), also at the wrap, which takes 2^28 creates to reach
static void test_generations(void)
{
	const uint32_t max = UINT32_MAX >> M68KB_HANDLE_INDEX_BITS;
	check(m68kb_next_generation(0) == 1, "the generation after 0 is 1");
	check(m68kb_next_generation(1) == 2 && m68kb_next_generation(max - 1) == max, "the generation counts up");
	check(m68kb_next_generation(max) == 1, "the generation after the last one is 1, not 0");
}
static void test_stale_race(void)
{
	uint32_t old = create(M68K_MODEL_68020);
	CHECK_CODE(m68kb_destroy(old), M68KB_OK, "destroy the old one");
	race_live = create(M68K_MODEL_68020);
	race_stale = old;
	check((race_live & (M68KB_MAX_HANDLES - 1)) == (old & (M68KB_MAX_HANDLES - 1)), "the live handle is in the slot of the stale one");
	pthread_t t;
	atomic_store(&race_stop, 0);
	pthread_create(&t, NULL, stale_thread, NULL);
	unsigned bad_busy = 0, bad_handle = 0, bad_other = 0;
	for (unsigned i = 0; i < 300000; i++)
	{
		uint32_t v;
		const int32_t r = m68kb_fault_address(race_live, &v);
		if (r == M68KB_E_BUSY) bad_busy++;
		else if (r == M68KB_E_HANDLE) bad_handle++;
		else if (r != M68KB_OK) bad_other++;
	}
	atomic_store(&race_stop, 1);
	pthread_join(t, NULL);
	if (bad_busy || bad_handle || bad_other)
	{
		printf("FAIL: correct calls beside stale ones: %u BUSY, %u HANDLE, %u other out of 300000\n", bad_busy, bad_handle, bad_other);
		atomic_fetch_add(&failures, 1);
	}
	CHECK_CODE(m68kb_destroy(race_live), M68KB_OK, "destroy the live one, after the race");
}

int main(void)
{
	watchdog(120);
	if (!map_window())
		return 1;
	open_shim();
	test_handles();
	test_busy();
	test_reentry();
	test_threads();
	test_stale_race();
	test_generations();
	test_twocall();
	check(pins_balanced(), "every unpin matches a pin, and nothing is left pinned");
	if (atomic_load(&failures))
	{
		printf("%d check(s) failed\n", atomic_load(&failures));
		return 1;
	}
	printf("PASS m68kb_handles\n");
	return 0;
}
