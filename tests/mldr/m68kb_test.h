// Copyright (C) 2026 Darling contributors
//
// What the host-side tests of the 68k provider shim (macos/m68k_bridge.h) share: a 4 GiB window and guest memory in it (as
// m68k_test_window.h maps it), the shim opened on that window, hand-encoded 68k code, and small helpers so that a test says what
// it does, not how a call is spelled. macOS only: the shim is.
#ifndef M68KB_TEST_H
#define M68KB_TEST_H

#ifndef M68K_TEST_WINDOW
#define M68K_TEST_WINDOW
#endif
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdlib.h>
#include <string.h>
#include "m68k_bridge.h"
#include "m68k_test_window.h"

// The guest memory is 2 MiB below 16 MiB, so that a 68000's 24-bit addresses reach all of it.
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS_A (base + 0x10000u)
#define REGS_B (base + 0x10100u)
#define STUBS (base + 0x11000u)
#define NSTUBS 16u
#define CODE (base + 0x20000u)
#define CODE_B (base + 0x21000u)
#define VBR_TABLE (base + 0x23000u)
#define HANDLER (base + 0x24000u)
#define FLAG (base + 0x30000u)
#define COUNTER (base + 0x31000u)
#define DATA (base + 0x40000u)
#define STACK (base + 0x80000u)
#define STUB(n) (STUBS + 2 * (n))

static atomic_int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		atomic_fetch_add(&failures, 1);
	}
}
#define CHECK_CODE(call, want, what) do { int32_t got_ = (call); if (got_ != (want)) { printf("FAIL: %s: %d, wanted %d\n", what, got_, (int32_t) (want)); atomic_fetch_add(&failures, 1); } } while (0)

__attribute__((unused)) static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, G(a), 2); return __builtin_bswap16(v); }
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
#define JMP_STUB(n) 0x4EF9, HI(STUB(n)), LO(STUB(n))

// a register block at guest address `at`: all zero, then pc, a7 and sr
static void regs_init(uint32_t at, uint32_t pc, uint32_t sp, uint16_t sr)
{
	memset(G(at), 0, sizeof(struct m68k_regs));
	wr32(at + offsetof(struct m68k_regs, pc), pc);
	wr32(at + offsetof(struct m68k_regs, a) + 4 * 7, sp);
	wr16(at + offsetof(struct m68k_regs, sr), sr);
}
__attribute__((unused)) static uint32_t reg_d(uint32_t at, int n) { return rd32(at + offsetof(struct m68k_regs, d) + 4 * (uint32_t) n); }
__attribute__((unused)) static uint32_t reg_pc(uint32_t at) { return rd32(at + offsetof(struct m68k_regs, pc)); }

// The top of the guest's 4 GiB, mapped too, for the tests of addresses at the edge
#define TOP 0xFFFF0000u
// A window of 4 GiB and a guard page (PROT_NONE all of it), the guest memory in it, and the top 64 KiB; the stub page is all ILLEGAL.
static int map_window(void)
{
	if (!(base = map_guest(bases, sizeof(bases) / sizeof(bases[0]), GUEST_SIZE)))
		return 0;
	if (map(TOP, 0x10000) != G(TOP))
	{
		printf("FAIL: the top of the window\n");
		return 0;
	}
	for (uint32_t n = 0; n < NSTUBS; n++)
		wr16(STUB(n), 0x4AFC);
	return 1;
}
// The host's pin of the tests. It refuses a range that is not all mapped with the access, and the nth call when a test says so
// (pin_fail_at), and it keeps the list of what is pinned, so that a test sees every unpin match a pin (same range, once) and
// nothing left pinned. It cannot hold a page (nothing in a test process stops another thread from changing it), so it checks.
// pin_bypass: the pin accepts anything (a test of what the engine does when the pin did not protect it)
// A gate in the host's pin: a call that arms it is held inside m68kb_run, after the handle is taken and before the engine runs, until
// `pin_gate_release` is set. The handle is busy all that time, so that a test can call on it while it is, at any load, without guessing
// how long a run lasts. The budget is at most 1,000,000 instructions, a few 10 ms, so no guest program can hold a run open.
static atomic_int pin_gate, pin_gate_entered, pin_gate_release, pin_gate_signal; // a signal to raise in the gate, or 0
__attribute__((unused)) static void pin_gate_arm(void) { atomic_store(&pin_gate_entered, 0); atomic_store(&pin_gate_release, 0); atomic_store(&pin_gate, 1); }
__attribute__((unused)) static void pin_gate_wait_entered(void) { while (!atomic_load(&pin_gate_entered)) ; }
static atomic_int pin_calls, pin_fail_at, pin_refusals, unpin_mismatches, pin_bypass;
// pins_in: pins not yet unpinned (two calls on one handle at once show as 2); pin_slow: the pin lingers, so that a second caller can get in
static atomic_int pins_in, pins_in_max, pin_slow;
// pin_past_4gib: pins asked for a range that ends beyond 4 GiB (64-bit sum): the shim must refuse such a range itself and never ask the host
static atomic_int pin_past_4gib;
static pthread_mutex_t pin_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { uint64_t address, length; } pinned[64];
static unsigned npinned;
static int fake_pin(uint64_t address, uint64_t length, unsigned access)
{
	uint64_t a = (uint64_t) window + address;
	const uint64_t end = a + length;
	const int call = atomic_fetch_add(&pin_calls, 1) + 1;
	if (address > (1ull << 32) || length > (1ull << 32) - address)
		atomic_fetch_add(&pin_past_4gib, 1);
	if (atomic_exchange(&pin_gate, 0) == 1)
	{
		atomic_store(&pin_gate_entered, 1);
		if (atomic_load(&pin_gate_signal))
			raise(atomic_load(&pin_gate_signal)); // delivered at once, to this thread, inside the call
		while (!atomic_load(&pin_gate_release))
			;
	}
	int refuse = call == atomic_load(&pin_fail_at);
	while (!refuse && !atomic_load(&pin_bypass) && a < end)
	{
		mach_vm_address_t r = a;
		mach_vm_size_t size = 0;
		vm_region_basic_info_data_64_t info;
		mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
		mach_port_t object;
		refuse = mach_vm_region(mach_task_self(), &r, &size, VM_REGION_BASIC_INFO_64, (vm_region_info_t) &info, &count, &object)
				!= KERN_SUCCESS
			|| r > a || !(info.protection & VM_PROT_READ) || ((access & M68KB_W) && !(info.protection & VM_PROT_WRITE));
		a = r + size;
	}
	if (refuse)
	{
		atomic_fetch_add(&pin_refusals, 1);
		return -1;
	}
	{
		int in = atomic_fetch_add(&pins_in, 1) + 1, seen = atomic_load(&pins_in_max);
		while (in > seen && !atomic_compare_exchange_weak(&pins_in_max, &seen, in))
			;
		for (volatile int i = 0; atomic_load(&pin_slow) && i < 200; i++)
			;
	}
	pthread_mutex_lock(&pin_lock);
	if (npinned < 64)
	{
		pinned[npinned].address = address;
		pinned[npinned].length = length;
		npinned++;
	}
	pthread_mutex_unlock(&pin_lock);
	return 0;
}
static void fake_unpin(uint64_t address, uint64_t length)
{
	atomic_fetch_sub(&pins_in, 1);
	pthread_mutex_lock(&pin_lock);
	unsigned i = 0;
	while (i < npinned && !(pinned[i].address == address && pinned[i].length == length))
		i++;
	if (i == npinned)
		atomic_fetch_add(&unpin_mismatches, 1);
	else
		pinned[i] = pinned[--npinned];
	pthread_mutex_unlock(&pin_lock);
}
// nothing is pinned, and every unpin matched a pin
__attribute__((unused)) static int pins_balanced(void)
{
	pthread_mutex_lock(&pin_lock);
	const unsigned left = npinned;
	pthread_mutex_unlock(&pin_lock);
	return left == 0 && atomic_load(&unpin_mismatches) == 0 && atomic_load(&pin_past_4gib) == 0;   // and the shim never asked to pin past 4 GiB
}
static const struct m68kb_host* host_window(void)
{
	static struct m68kb_host host;
	host.base = (void*) window;
	host.guest_size = 1ull << 32;
	host.guard_after = (uint64_t) sysconf(_SC_PAGESIZE);
	host.pin = fake_pin;
	host.unpin = fake_unpin;
	return &host;
}
#define ZONE 3600u
__attribute__((unused)) static void open_shim(void) { CHECK_CODE(m68kb_open(host_window()), M68KB_OK, "open"); }

static uint32_t create(uint32_t model)
{
	uint32_t h = 0;
	CHECK_CODE(m68kb_create(model, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_OK, "create");
	check(h != 0, "a handle is never 0");
	return h;
}
// one m68kb_run, the result code checked, the event returned
static uint32_t run(uint32_t h, uint32_t regs, uint32_t budget)
{
	uint32_t event = 0xdeadbeef;
	CHECK_CODE(m68kb_run(h, regs, budget, &event), M68KB_OK, "run");
	return event;
}
// runs in slices of `slice` instructions until an event that is not POLL; a slice of 0 is one run without a budget
__attribute__((unused)) static uint32_t run_sliced(uint32_t h, uint32_t regs, uint32_t slice, unsigned* runs)
{
	uint32_t event;
	unsigned n = 0;
	do
	{
		event = run(h, regs, slice);
		n++;
	} while (M68K_EVENT_KIND(event) == M68K_EVENT_POLL && n < 100000);
	if (runs)
		*runs = n;
	return event;
}

// ends the process if a test hangs (a mutant does), after `seconds`
static void* watchdog_thread(void* arg)
{
	sleep((unsigned) (uintptr_t) arg);
	printf("FAIL: the test hangs\n");
	fflush(stdout);
	_exit(99);
}
__attribute__((unused)) static void watchdog(unsigned seconds)
{
	setvbuf(stdout, NULL, _IOLBF, 0); // a FAIL line is out before a crash that the same defect may cause
	pthread_t t;
	pthread_create(&t, NULL, watchdog_thread, (void*) (uintptr_t) seconds);
	pthread_detach(t);
}

static const uint32_t no_handle = 0;

// every function, with this handle and otherwise good arguments, must answer `want`
__attribute__((unused)) static void all_functions(uint32_t h, int32_t want, const char* when)
{
	char what[160];
	uint32_t v;
#define ALL(call, name) do { snprintf(what, sizeof(what), "%s: %s", when, name); CHECK_CODE(call, want, what); } while (0)
	ALL(m68kb_run(h, REGS_A, 10, &v), "run");
	ALL(m68kb_fault_address(h, &v), "fault_address");
	ALL(m68kb_set_address_bits(h, 24, &v), "set_address_bits");
	ALL(m68kb_set_stub(h, 1, M68K_STUB_NONE, &v), "set_stub");
	ALL(m68kb_trace_enabled(h, &v), "trace_enabled");
	ALL(m68kb_trace_set_lowmem_map(h, DATA, M68K_LOWMEM_SIZE / 8), "trace_set_lowmem_map");
	ALL(m68kb_trace_set_traps(h, DATA, 0), "trace_set_traps");
	ALL(m68kb_clock_sync(h), "clock_sync");
	ALL(m68kb_destroy(h), "destroy");
#undef ALL
}


#endif
