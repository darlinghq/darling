// Copyright (C) 2026 Darling contributors
//
// Test of the engine's fault handlers (emu_m68k.h: SIGSEGV and SIGBUS) beside the handlers of others, through the provider shim
// (emu/m68k/macos/m68k_bridge.h), on macOS. A handler A is installed before the first context is made, and records the faults it
// gets and repairs them (the page is made accessible); a handler B goes on top of the engine's and passes what is not its own
// down. The cases, each in a child process with its own handlers:
//   1. a fault outside the window reaches A; a guest fault ends the run with FAULT and A does not see it
//   2. a fault in the window but outside a run (no guard) reaches A
//   3. a signal handler of the running thread that faults in the page below the window, the first 64 KiB of the window, the guard
//      after it and a page outside: all four reach A, the run goes on to RETURN
//   4. B installed after: B sees every fault, passes the outside ones down to the engine and A, and the guest's own ends the run;
//      destroy leaves B on top, and B's chain still reaches A
//   5. nothing on top: destroy gives A back, as it was
//   6. two contexts: destroying one keeps the engine's handlers, destroying the last gives A back
//   7. B installed while a run is on another thread: the guest fault that follows ends the run through B
//   8. without A (the default action): a fault outside the window kills the process as it would without the engine
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include "m68kb_test.h"

// guest code that counts in memory at (A0) until the byte at FLAG is not 0: ADDQ.L #1,D0; MOVE.L D0,(A0); TST.B FLAG; BEQ start. A thread
// that waits for the counter to change knows that a run is on. A run is at most M68KB_BUDGET_MAX instructions, so the runs go one after
// the other until the guest's own event; a signal or a handler change lands inside one of them unless it falls in the gap between two.
#define WAIT_FLAG 0x5280, 0x2080, 0x4A39, HI(FLAG), LO(FLAG), 0x67F4

#define UNMAPPED 0x00F00000u
#define WINDOW_HOLE 0x00300000u
static size_t page_size;

static atomic_int a_count, b_count, a_last_sig;
static _Atomic uintptr_t a_last_addr, b_last_addr;
static struct sigaction b_old[32];

static void repair(void* address)
{
	uintptr_t p = (uintptr_t) address & ~((uintptr_t) page_size - 1);
	if (mprotect((void*) p, page_size, PROT_READ | PROT_WRITE) != 0)
		_exit(97);
}
static void handler_a(int sig, siginfo_t* info, void* context)
{
	(void) context;
	atomic_fetch_add(&a_count, 1);
	atomic_store(&a_last_sig, sig);
	atomic_store(&a_last_addr, (uintptr_t) info->si_addr);
	repair(info->si_addr);
}
static void handler_b(int sig, siginfo_t* info, void* context)
{
	atomic_fetch_add(&b_count, 1);
	atomic_store(&b_last_addr, (uintptr_t) info->si_addr);
	b_old[sig].sa_sigaction(sig, info, context); // not B's own: down the chain
}
static void install(void (*handler)(int, siginfo_t*, void*), struct sigaction* previous_segv, struct sigaction* previous_bus)
{
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_sigaction = handler;
	sa.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGSEGV, &sa, previous_segv);
	sigaction(SIGBUS, &sa, previous_bus);
}
static void install_a(void) { install(handler_a, NULL, NULL); }
static void install_b(void) { install(handler_b, &b_old[SIGSEGV], &b_old[SIGBUS]); }
static int handler_is(int sig, void (*handler)(int, siginfo_t*, void*))
{
	struct sigaction cur;
	sigaction(sig, NULL, &cur);
	return (cur.sa_flags & SA_SIGINFO) && cur.sa_sigaction == handler;
}
static int handlers_are(void (*handler)(int, siginfo_t*, void*)) { return handler_is(SIGSEGV, handler) && handler_is(SIGBUS, handler); }

static void* outside_page(void)
{
	void* p = mmap(NULL, page_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	check(p != MAP_FAILED, "a page outside");
	return p;
}
static void touch(void* p) { (void) *(volatile uint8_t*) p; }
static uint32_t guest_fault_run(uint32_t h)
{
	PUT(CODE, 0x2039, HI(UNMAPPED), LO(UNMAPPED));
	regs_init(REGS_A, CODE, STACK, 0x2700);
	return run(h, REGS_A, 100);
}

static void case_outside_and_guest(void)
{
	install_a();
	const uint32_t h = create(M68K_MODEL_68020);
	void* p = outside_page();
	touch(p);
	check(atomic_load(&a_count) == 1 && atomic_load(&a_last_addr) == (uintptr_t) p, "a fault outside the window reaches A");
	check(M68K_EVENT_KIND(guest_fault_run(h)) == M68K_EVENT_FAULT, "a guest fault ends the run with FAULT");
	check(atomic_load(&a_count) == 1, "and A does not see it");
	m68kb_destroy(h);
}

static void case_window_outside_run(void)
{
	install_a();
	const uint32_t h = create(M68K_MODEL_68020);
	touch(G(WINDOW_HOLE));
	check(atomic_load(&a_count) == 1 && atomic_load(&a_last_addr) == (uintptr_t) G(WINDOW_HOLE), "a fault in the window outside a run reaches A");
	m68kb_destroy(h);
}

// a signal handler of the running thread that touches four addresses that are not the guest's
static void* strays[4];
static void on_alarm(int sig)
{
	(void) sig;
	for (int i = 0; i < 4; i++)
		touch(strays[i]);
	*(volatile uint8_t*) G(FLAG) = 1;
}
static void case_strays_in_run(void)
{
	install_a();
	const uint32_t h = create(M68K_MODEL_68020);
	strays[0] = (char*) G(0) - page_size;              // below the window
	strays[1] = G(0x8000);                              // the first 64 KiB of the window (the low memory block stands for them)
	strays[2] = (char*) G(0) + (1ull << 32);            // the guard after the window
	strays[3] = outside_page();
	PUT(CODE, WAIT_FLAG, JMP_STUB(0));
	*(volatile uint8_t*) G(FLAG) = 0;
	regs_init(REGS_A, CODE, STACK, 0x2700);
	wr32(REGS_A + offsetof(struct m68k_regs, a), COUNTER);
	struct sigaction sa = { .sa_handler = on_alarm }, old;
	sigaction(SIGALRM, &sa, &old);
	struct itimerval it = { { 0, 0 }, { 0, 100000 } };
	setitimer(ITIMER_REAL, &it, NULL);
	const uint32_t event = run_sliced(h, REGS_A, M68KB_BUDGET_MAX, NULL);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN, "the run goes on to RETURN: none of the four is a guest fault");
	check(atomic_load(&a_count) == 4, "all four reach A");
	m68kb_destroy(h);
}
static void case_b_on_top(void)
{
	install_a();
	const uint32_t h = create(M68K_MODEL_68020);
	install_b();
	touch(G(WINDOW_HOLE));
	check(atomic_load(&b_count) == 1 && atomic_load(&a_count) == 1, "a fault outside a run goes B, the engine, A");
	check(M68K_EVENT_KIND(guest_fault_run(h)) == M68K_EVENT_FAULT, "a guest fault with B on top ends the run (B passes it down)");
	check(atomic_load(&b_count) == 2 && atomic_load(&a_count) == 1, "B saw it, A did not");
	CHECK_CODE(m68kb_destroy(h), M68KB_OK, "destroy");
	check(handlers_are(handler_b), "B is left on top by the destroy");
	touch(outside_page());
	check(atomic_load(&b_count) == 3 && atomic_load(&a_count) == 2, "and B's chain still reaches A through the engine's handler");
}

static void case_destroy_gives_back(void)
{
	install_a();
	struct sigaction before_segv, before_bus;
	sigaction(SIGSEGV, NULL, &before_segv);
	sigaction(SIGBUS, NULL, &before_bus);
	const uint32_t h = create(M68K_MODEL_68020);
	check(!handlers_are(handler_a), "the engine's handlers are installed while it lives");
	m68kb_destroy(h);
	check(handlers_are(handler_a), "destroy gives A back");
	struct sigaction after_segv, after_bus;
	sigaction(SIGSEGV, NULL, &after_segv);
	sigaction(SIGBUS, NULL, &after_bus);
	check(!memcmp(&before_segv, &after_segv, sizeof(after_segv)) && !memcmp(&before_bus, &after_bus, sizeof(after_bus)),
		"the whole of A's sigaction, flags and mask, is as it was");
}

static void case_two_contexts(void)
{
	install_a();
	const uint32_t h1 = create(M68K_MODEL_68020), h2 = create(M68K_MODEL_68030);
	m68kb_destroy(h1);
	check(!handlers_are(handler_a), "the first destroy keeps the engine's handlers");
	check(M68K_EVENT_KIND(guest_fault_run(h2)) == M68K_EVENT_FAULT, "the other still takes a guest fault");
	m68kb_destroy(h2);
	check(handlers_are(handler_a), "the last destroy gives A back");
}

struct runner { uint32_t h; uint32_t event; atomic_int started; };
static void* runner_thread(void* arg)
{
	struct runner* r = arg;
	atomic_store(&r->started, 1);
	r->event = run_sliced(r->h, REGS_A, M68KB_BUDGET_MAX, NULL); // the budget is short: runs in a row, until the guest's own event
	return NULL;
}
static void case_b_during_run(void)
{
	install_a();
	const uint32_t h = create(M68K_MODEL_68020);
	// wait for FLAG, then read an address that is not mapped
	PUT(CODE, WAIT_FLAG, 0x2039, HI(UNMAPPED), LO(UNMAPPED), JMP_STUB(0));
	*(volatile uint8_t*) G(FLAG) = 0;
	regs_init(REGS_A, CODE, STACK, 0x2700);
	wr32(REGS_A + offsetof(struct m68k_regs, a), COUNTER);
	wr32(COUNTER, 0);
	struct runner r = { h, 0, 0 };
	pthread_t t;
	pthread_create(&t, NULL, runner_thread, &r);
	while (*(volatile uint32_t*) G(COUNTER) == 0) // the guest says that it runs
		;
	install_b();
	*(volatile uint8_t*) G(FLAG) = 1;
	pthread_join(t, NULL);
	check(M68K_EVENT_KIND(r.event) == M68K_EVENT_FAULT, "the guest fault that follows ends the run, through B");
	check(atomic_load(&b_count) >= 1 && atomic_load(&a_count) == 0, "B saw it, A did not");
	touch(G(WINDOW_HOLE));
	check(atomic_load(&a_count) == 1, "a fault outside the run goes through B and the engine to A");
	m68kb_destroy(h);
}

static void case_default_action(void)
{
	const uint32_t h = create(M68K_MODEL_68020);
	(void) h;
	touch(G(WINDOW_HOLE)); // no A: the default action, as without the engine
	printf("FAIL: the process lived through a fault that nobody handles\n");
	atomic_fetch_add(&failures, 1);
}

typedef void (*case_fn)(void);
static int run_case(const char* name, case_fn fn, int expect_signal)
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
	if (expect_signal)
	{
		if (WIFSIGNALED(status) && (WTERMSIG(status) == SIGBUS || WTERMSIG(status) == SIGSEGV))
			return 0;
		printf("FAIL: %s: wanted a death by SIGBUS or SIGSEGV, status 0x%x\n", name, status);
		return 1;
	}
	if (WIFSIGNALED(status))
	{
		printf("FAIL: %s: killed by signal %d\n", name, WTERMSIG(status));
		return 1;
	}
	if (WEXITSTATUS(status))
	{
		printf("FAIL: %s (status %d)\n", name, WEXITSTATUS(status));
		return 1;
	}
	return 0;
}

int main(void)
{
	page_size = (size_t) sysconf(_SC_PAGESIZE);
	if (!map_window())
		return 1;
	open_shim();
	int bad = 0;
	bad += run_case("outside the window, and a guest fault", case_outside_and_guest, 0);
	bad += run_case("in the window outside a run", case_window_outside_run, 0);
	bad += run_case("strays inside a run", case_strays_in_run, 0);
	bad += run_case("B on top", case_b_on_top, 0);
	bad += run_case("destroy gives back", case_destroy_gives_back, 0);
	bad += run_case("two contexts", case_two_contexts, 0);
	bad += run_case("B during a run", case_b_during_run, 0);
	bad += run_case("default action", case_default_action, 1);
	printf(bad ? "%d case(s) failed\n" : "PASS m68kb_signals\n", bad);
	return bad ? 1 : 0;
}
