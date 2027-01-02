// Copyright (C) 2026 Darling contributors
//
// Tests that a guest, or a host that got an address wrong, cannot end the host process through the 68k provider shim
// (emu/m68k/macos/m68k_bridge.h), and that the engine's calls leave the host thread's special reply port alone.
//
// 1. The engine's accesses outside its fault guard: the register block after a run (read-only, or unmapped by another thread
//    during the run), the block of low memory at create and in clock sync, and the trace tables. With the host's pin in place the
//    call says M68KB_E_INVAL and nothing runs; with a pin that accepts anything (pin_bypass) the engine's own guard must still
//    hold, where it has one (the registers, create, clock sync). Each case runs in a child process: a case that kills the host is
//    a FAIL with the signal, and the next one goes on.
// 2. The pin: refused at the nth call, every unpin the same range as its pin, also after a fault and on every error path.
// 3. Slot 8 of the thread-specific data (the special reply port that localtime_r binds, which the guest's next synchronous Mach
//    call then trips over) is 0 before and after every call, on the main thread and on a fresh thread, each in a fresh process.
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include "m68kb_test.h"

#define UNMAPPED 0x00F00000u
#define REGS_R (base + 0x60000u)
#define OLD_STAMP_ADDR (LOWMEM + M68K_LM_TIME_ZONE_STAMP)

static size_t page_size;

// ---- 1 and 2: cases in child processes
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
		_exit(atomic_load(&failures) ? 1 : 0);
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

static void prepare_regs(uint32_t at)
{
	PUT(CODE, JMP_STUB(0));
	regs_init(at, CODE, STACK, 0x2700);
}

// the register block is readable but not writable
static void regs_read_only(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	prepare_regs(REGS_R);
	mprotect(G(REGS_R), page_size, PROT_READ);
	uint32_t event = 0;
	CHECK_CODE(m68kb_run(h, REGS_R, 100, &event), M68KB_E_INVAL, "read-only registers: the pin refuses");
	check(event == 0, "nothing ran");
	atomic_store(&pin_bypass, 1);
	CHECK_CODE(m68kb_run(h, REGS_R, 100, &event), M68KB_OK, "read-only registers, no pin: the engine answers");
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT && (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE), "a FAULT event for a write");
	uint32_t address = 0;
	m68kb_fault_address(h, &address);
	check(address >= REGS_R && address < REGS_R + M68KB_REGS_SIZE, "the fault is in the register block");
	check(pins_balanced(), "pins balanced");
}

// the register block is taken away by another thread during the run. The guest program counts in its memory, and the thread waits
// for the counter to change before it acts, so the order is certain at any load. A run has a budget here, so it is repeated until
// the block is gone: the fault is then the store after a run, or the load of the next (the engine-level test has the store alone)
struct taker { uint32_t at; };
static void* take_away(void* arg)
{
	while (*(volatile uint32_t*) G(COUNTER) == 0)
		;
	mprotect(G(((struct taker*) arg)->at), page_size, PROT_NONE);
	*(volatile uint8_t*) G(FLAG) = 1;
	return NULL;
}
static void regs_taken_during_run(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	PUT(CODE, 0x5280, 0x2080, 0x4A39, HI(FLAG), LO(FLAG), 0x67F4, JMP_STUB(0));
	regs_init(REGS_R, CODE, STACK, 0x2700);
	wr32(REGS_R + offsetof(struct m68k_regs, a), COUNTER);
	wr32(COUNTER, 0);
	*(volatile uint8_t*) G(FLAG) = 0;
	atomic_store(&pin_bypass, 1); // nothing in a test holds a page: the real pin could not have, either
	struct taker t = { REGS_R };
	pthread_t thread;
	pthread_create(&thread, NULL, take_away, &t);
	uint32_t event = 0;
	unsigned runs = 0;
	do
	{
		CHECK_CODE(m68kb_run(h, REGS_R, 1000, &event), M68KB_OK, "run");
	} while (M68K_EVENT_KIND(event) == M68K_EVENT_POLL && ++runs < 1000000);
	pthread_join(thread, NULL);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "a FAULT event, and the process lives");
}

// the block of low memory is stored to at create, so it is pinned for writing: a block that is mapped but read-only is refused too (a pin of
// "read" only would let the engine's store fault)
static void create_lowmem_read_only(void)
{
	const uint32_t lowmem = base + 0x100000u;
	mprotect(G(lowmem), M68K_LOWMEM_SIZE, PROT_READ);
	uint32_t h = 77;
	const int refusals = atomic_load(&pin_refusals);
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, lowmem, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: the block of low memory is read-only");
	// the engine's own guard would refuse it as well (a NULL context), so what shows that the PIN was asked to write is its refusal
	check(atomic_load(&pin_refusals) == refusals + 1, "the pin refused it (the block is pinned for writing)");
	check(h == 0 && pins_balanced(), "no handle, and every pin undone");
	mprotect(G(lowmem), M68K_LOWMEM_SIZE, PROT_READ | PROT_WRITE);
	h = create(M68K_MODEL_68020); // the slot that the refused create took is free again
	check(h != 0, "a later create works");
}

static void create_lowmem_unmapped(void)
{
	uint32_t h = 77;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, UNMAPPED, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: the pin refuses");
	check(h == 0, "no handle");
	atomic_store(&pin_bypass, 1);
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, UNMAPPED, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create, no pin: the engine refuses");
	check(h == 0, "no handle either");
	h = create(M68K_MODEL_68020); // the slot that the refused creates took is free again
	check(h != 0 && pins_balanced(), "a later create works");
}

static void clock_calls_lowmem_taken(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	// the first page of the block on purpose: a clock sync stores Ticks (0x16A) and Time (0x20C) first, and both are on it (the time zone word, 0xFF0C, is on a later page
	// on 16 KiB pages, see tests/mldr/m68k_engine_zone.c)
	mprotect(G(LOWMEM), page_size, PROT_READ);
	CHECK_CODE(m68kb_clock_sync(h), M68KB_E_INVAL, "clock_sync: the pin refuses");
	CHECK_CODE(m68kb_set_time_zone(h, 7200), M68KB_OK, "set_time_zone touches no guest memory: nothing to pin, nothing to fault");
	atomic_store(&pin_bypass, 1);
	CHECK_CODE(m68kb_clock_sync(h), M68KB_E_INVAL, "clock_sync, no pin: the engine's guard holds and says so");
	CHECK_CODE(m68kb_set_time_zone(h, 7200), M68KB_OK, "set_time_zone with no pin: nothing is touched");
	mprotect(G(LOWMEM), page_size, PROT_NONE);
	CHECK_CODE(m68kb_clock_sync(h), M68KB_E_INVAL, "clock_sync on an unmapped block, no pin");
	check(pins_balanced(), "pins balanced");
}

static void trace_tables_unmapped(void)
{
	setenv("DARLING_M68K_TRACE", "traps", 1);
	const uint32_t h = create(M68K_MODEL_68020);
	uint32_t on = 0;
	m68kb_trace_enabled(h, &on);
	check(on != 0, "tracing is on");
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, UNMAPPED, M68K_LOWMEM_SIZE / 8), M68KB_E_INVAL, "the lowmem map: the pin refuses");
	CHECK_CODE(m68kb_trace_set_traps(h, UNMAPPED, 4), M68KB_E_INVAL, "the traps: the pin refuses");
	CHECK_CODE(m68kb_trace_set_traps(h, DATA, 4), M68KB_OK, "the traps, mapped");
	// a name that a descriptor points to is not pinned: the engine's guard says so
	wr16(DATA, 0xA000); // a trap word, so that the entry is read and its name looked up
	wr32(DATA + 4, UNMAPPED);
	CHECK_CODE(m68kb_trace_set_traps(h, DATA, 1), M68KB_E_INVAL, "a trap name that is not mapped");
	atomic_store(&pin_bypass, 1);
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, UNMAPPED, M68K_LOWMEM_SIZE / 8), M68KB_E_INVAL, "the lowmem map, no pin: the engine's guard");
	CHECK_CODE(m68kb_trace_set_traps(h, UNMAPPED, 4), M68KB_E_INVAL, "the traps, no pin: the engine's guard");
	check(pins_balanced(), "pins balanced");
}

// the pin fails at the nth call: an error, nothing runs, nothing stays pinned, the slot is free again
static void pin_fails(void)
{
	uint32_t h = 0, event = 0, v = 0;
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_E_INVAL, "create: the pin fails");
	check(h == 0 && pins_balanced(), "create: no handle, nothing pinned");
	h = create(M68K_MODEL_68020);
	prepare_regs(REGS_A);
	wr32(REGS_A + offsetof(struct m68k_regs, d), 0x1234);
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_run(h, REGS_A, 100, &event), M68KB_E_INVAL, "run: the pin fails");
	check(event == 0 && reg_pc(REGS_A) == CODE && pins_balanced(), "run: nothing ran, nothing pinned");
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_clock_sync(h), M68KB_E_INVAL, "clock_sync: the pin fails");
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_set_time_zone(h, 0), M68KB_OK, "set_time_zone pins nothing, so a failing pin does not matter");
	atomic_store(&pin_fail_at, 0);
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_trace_set_lowmem_map(h, DATA, M68K_LOWMEM_SIZE / 8), M68KB_E_INVAL, "lowmem map: the pin fails");
	atomic_store(&pin_fail_at, atomic_load(&pin_calls) + 1);
	CHECK_CODE(m68kb_trace_set_traps(h, DATA, 1), M68KB_E_INVAL, "traps: the pin fails");
	check(pins_balanced(), "nothing is left pinned");
	// the handle is idle again after each refusal, and a run after them works
	check(M68K_EVENT_KIND(run(h, REGS_A, 100)) == M68K_EVENT_RETURN, "the handle runs after the refusals");
	// a fault in a run: the event is OK, and the unpin is there
	PUT(CODE, 0x2039, HI(UNMAPPED), LO(UNMAPPED));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(run(h, REGS_A, 100)) == M68K_EVENT_FAULT, "a fault");
	check(pins_balanced(), "every unpin matches after a fault");
	check(m68kb_fault_address(h, &v) == M68KB_OK, "still a handle");
}

// ---- 3: slot 8 in a fresh process
// as ha_tsd_word in src/startup/mldr/macos/host/ha_tsd.h of pr/core-launcher-account (230b83d585), which replaces it after the base move
static void* tsd_slot(int n)
{
	unsigned long v;
#if defined(__aarch64__)
	__asm__ volatile("mrs %0, tpidrro_el0" : "=r"(v));
	return (void*) ((const unsigned long*) (v & ~7ul))[n];
#else
	__asm__ volatile("movq %%gs:(%1), %0" : "=r"(v) : "r"((unsigned long) n * 8));
	return (void*) v;
#endif
}
static void slot8(const char* what)
{
	if (tsd_slot(8) != NULL)
	{
		printf("FAIL: TSD slot 8 is %p after %s\n", tsd_slot(8), what);
		atomic_fetch_add(&failures, 1);
	}
}

// the calls of the guest's life with the engine, slot 8 checked after each
static void* slot8_life(void* arg)
{
	(void) arg;
	slot8("start");
	uint32_t h = 0;
	CHECK_CODE(m68kb_create(M68K_MODEL_68020, LOWMEM, STUBS, NSTUBS, ZONE, &h), M68KB_OK, "create");
	slot8("create");
	CHECK_CODE(m68kb_clock_sync(h), M68KB_OK, "clock_sync");
	slot8("clock_sync");
	CHECK_CODE(m68kb_set_time_zone(h, 7200), M68KB_OK, "set_time_zone");
	slot8("set_time_zone");
	// a read of Time (0x20C) with a stamp that is old: the engine looks at the zone again inside the run
	wr32(OLD_STAMP_ADDR, 0);
	PUT(CODE, 0x2038, 0x020C, JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	const uint32_t event = run(h, REGS_A, 100);
	slot8("a run that reads Time with an old stamp");
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the run ends at the stub");
	check(rd32(OLD_STAMP_ADDR) != 0, "the stamp was renewed (the zone was looked at again)");
	check(reg_d(REGS_A, 0) != 0, "the program read a time");
	// a fault (an address that is not mapped) and a trace exception (T1 set, a handler that returns) end or go through the engine's guard and
	// its exception paths: none asks the C library for anything
	PUT(CODE, 0x2039, HI(UNMAPPED), LO(UNMAPPED), JMP_STUB(0));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	check(M68K_EVENT_KIND(run(h, REGS_A, 100)) == M68K_EVENT_FAULT, "a fault ends the run");
	slot8("a fault");
	PUT(CODE, 0x7001, 0x4E71, JMP_STUB(0));
	PUT(VBR_TABLE + 9 * 4, HI(HANDLER), LO(HANDLER));
	PUT(HANDLER, 0x4E73); // RTE
	regs_init(REGS_A, CODE, STACK, 0xA700);
	wr32(REGS_A + offsetof(struct m68k_regs, vbr), VBR_TABLE);
	check(M68K_EVENT_KIND(run(h, REGS_A, 100)) == M68K_EVENT_RETURN, "a run with T1 set returns");
	slot8("a trace exception");
	// the time is the host's UTC plus the zone that was given, not the C library's
	const uint32_t zone = rd32(LOWMEM + M68K_LM_TIME_ZONE);
	check(zone == 7200, "the zone of the block is the one that was given");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
	slot8("destroy");
	return NULL;
}

static int slot8_main(int on_thread)
{
	if (!map_window())
		return 1;
	open_shim();
	if (on_thread)
	{
		pthread_t t;
		pthread_create(&t, NULL, slot8_life, NULL);
		pthread_join(t, NULL);
	}
	else
		slot8_life(NULL);
	return atomic_load(&failures) ? 1 : 0;
}

static int spawn_self(const char* self, const char* mode)
{
	fflush(stdout);
	const pid_t pid = fork();
	if (pid == 0)
	{
		alarm(60);
		execl(self, self, mode, (char*) NULL);
		_exit(127);
	}
	int status = 0;
	waitpid(pid, &status, 0);
	if (!WIFEXITED(status) || WEXITSTATUS(status))
	{
		printf("FAIL: %s: status 0x%x\n", mode, status);
		return 1;
	}
	return 0;
}

int main(int argc, char** argv)
{
	page_size = (size_t) sysconf(_SC_PAGESIZE);
	if (argc > 1 && !strcmp(argv[1], "slot8-control"))
	{
		// the positive control: localtime_r binds the slot, and the reader above sees it
		slot8("the start of the control");
		time_t now = time(NULL);
		struct tm local;
		localtime_r(&now, &local);
		return tsd_slot(8) != NULL ? (atomic_load(&failures) ? 1 : 0) : 3;
	}
	if (argc > 1 && !strcmp(argv[1], "slot8-main"))
		return slot8_main(0);
	if (argc > 1 && !strcmp(argv[1], "slot8-thread"))
		return slot8_main(1);
	int bad = 0;
	bad += spawn_self(argv[0], "slot8-control");
	bad += spawn_self(argv[0], "slot8-main");
	bad += spawn_self(argv[0], "slot8-thread");
	if (!map_window())
		return 1;
	open_shim();
	bad += run_case("registers read-only", regs_read_only);
	bad += run_case("registers taken away during the run", regs_taken_during_run);
	bad += run_case("create with low memory unmapped", create_lowmem_unmapped);
	bad += run_case("create with low memory read-only", create_lowmem_read_only);
	bad += run_case("clock calls with low memory taken", clock_calls_lowmem_taken);
	bad += run_case("trace tables unmapped", trace_tables_unmapped);
	bad += run_case("the pin fails at the nth call", pin_fails);
	if (bad)
	{
		printf("%d case(s) failed\n", bad);
		return 1;
	}
	printf("PASS m68kb_safety\n");
	return 0;
}
