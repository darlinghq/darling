/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp's CFM-68K call (cfm_m68k.c): a byte-built CFM-68K fragment (fixture_m68k.h, routines of our own) is prepared
   through cfm_prepare on the posix host and run on the 68k engine (libdarling-m68k.so) through cfm_host.call, cfm_run,
   cfm_find_export and cfm_m68k_call. Pins GUESS X1 to X3 and X5. The guest's memory is at its own addresses or, where the host has none
   of them to give (macOS) or with CLASSIC_TEST_WINDOW=1 in the environment, in a window of cfm_host_posix.h. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cfm_launch.h"
#include "cfm_low_probe.h"
#include "cfm_m68k.h"
#include "cfm_run.h"
#include "cfm_host_posix.h"
#include "cfm_test.h"

#include <stdlib.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include "fixture_m68k.h"

#define STACK_SIZE 0x10000u
#define PIECE 0x10000u  /* the guard and the stub page of cfm_m68k.c */
#define WIN_HINT 0x00100000u
static const uintptr_t hints[] = { 0x10000000u, 0x30000000u, 0x50000000u, 0x70000000u };

static struct cfm_posix posix_state;
static struct cfm_host host;
static int windowed;

static uint32_t read32(uint32_t guest)
{
	const uint8_t *p = cfm_posix_guest_to_host(&posix_state, guest);

	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint32_t read16(uint32_t guest)
{
	const uint8_t *p = cfm_posix_guest_to_host(&posix_state, guest);

	return (uint32_t)p[0] << 8 | p[1];
}

/* A PROT_NONE page preceded by a readable page, so hole is unmapped-equivalent and hole - 4 straddles into it */
static uint32_t make_hole(void)
{
	size_t pg = (size_t)sysconf(_SC_PAGESIZE);

	if (windowed) {
		uint8_t *base = NULL;
		uint32_t addr = 0;

		if (!host.map(host.ctx, (uint32_t)(2 * pg), &base, &addr))
			return 0;
		if (mprotect(base + pg, pg, PROT_NONE) == 0)
			return addr + (uint32_t)pg;
		host.unmap(host.ctx, base, (uint32_t)(2 * pg));
		return 0;
	}
#ifdef MAP_FIXED_NOREPLACE
	{
		static const uintptr_t where[] = { 0xA0000000u, 0xB0000000u, 0xC0000000u };
		unsigned i;

		for (i = 0; i < sizeof where / sizeof where[0]; i++)
			if (mmap((void *)(where[i] - pg), 2 * pg, PROT_READ | PROT_WRITE,
				MAP_PRIVATE | MAP_ANON | MAP_FIXED_NOREPLACE, -1, 0) == (void *)(where[i] - pg)) {
				if (mprotect((void *)where[i], pg, PROT_NONE) == 0)
					return (uint32_t)where[i];
				munmap((void *)(where[i] - pg), 2 * pg);
			}
	}
#endif
	return 0;
}

/* a host that counts what cfm_m68k.c asks of it and fails the protect call number fail_protect (1-based, 0 for none) */
struct wrap {
	const struct cfm_host *base;
	unsigned maps, protects, unmaps, fail_protect;
	uint8_t *mapped, *unmapped;
};

static int wrap_map(void *ctx, uint32_t length, uint8_t **h, uint32_t *address)
{
	struct wrap *w = ctx;

	w->maps++;
	if (!w->base->map(w->base->ctx, length, h, address))
		return 0;
	w->mapped = *h;
	return 1;
}

static int wrap_protect(void *ctx, uint8_t *h, uint32_t length, unsigned prot)
{
	struct wrap *w = ctx;

	return ++w->protects != w->fail_protect && w->base->protect(w->base->ctx, h, length, prot);
}

static void wrap_unmap(void *ctx, uint8_t *h, uint32_t length)
{
	struct wrap *w = ctx;

	w->unmaps++;
	w->unmapped = h;
	w->base->unmap(w->base->ctx, h, length);
}

static struct cfm_host wrapped(struct wrap *w, unsigned fail_protect)
{
	struct cfm_host h = host;

	*w = (struct wrap){ .base = &host, .fail_protect = fail_protect };
	h.ctx = w;
	h.map = wrap_map; h.protect = wrap_protect; h.unmap = wrap_unmap;
	return h;
}

static void test_open_refusals(void)
{
	struct cfm_m68k m;
	struct cfm_m68k_error e;
	char msg[256];
	uintptr_t before = posix_state.next;

	CHECK("a 68000 is refused", cfm_m68k_open(&m, &host, M68K_MODEL_68000, STACK_SIZE, &e) == CFM_M68K_ERR_MODEL
		&& e.status == CFM_M68K_ERR_MODEL && e.value == M68K_MODEL_68000);
	CHECK("a 68000 gets no engine and no memory", m.ctx == NULL && posix_state.next == before);
	cfm_m68k_error_message(&e, msg, sizeof msg);
	CHECK("the message says what is needed", strstr(msg, "68020 or later") != NULL && strstr(msg, "p. 3-10") != NULL);
	CHECK("a 68010 is refused", cfm_m68k_open(&m, &host, M68K_MODEL_68010, STACK_SIZE, &e) == CFM_M68K_ERR_MODEL
		&& m.ctx == NULL && posix_state.next == before);
	CHECK("a stack of no pages is refused", cfm_m68k_open(&m, &host, M68K_MODEL_68020, 0, &e) == CFM_M68K_ERR_MEMORY
		&& m.ctx == NULL && posix_state.next == before);
	CHECK("a stack of a page and a half is refused before anything is mapped",
		cfm_m68k_open(&m, &host, M68K_MODEL_68020, CFM_PAGE_SIZE + CFM_PAGE_SIZE / 2, &e) == CFM_M68K_ERR_MEMORY
		&& m.ctx == NULL && posix_state.next == before);
}

/* what the engine asks of its host, and gives back */
static void test_open_cleanup(void)
{
	struct cfm_m68k m;
	struct cfm_m68k_error e;
	char msg[256];
	struct wrap w;
	struct cfm_host h;

	/* a failure after the region is mapped gives the region back */
	h = wrapped(&w, 1);
	CHECK("a guard page that cannot be protected fails", cfm_m68k_open(&m, &h, M68K_MODEL_68020, STACK_SIZE, &e)
		== CFM_M68K_ERR_PROTECT && e.status == CFM_M68K_ERR_PROTECT);
	CHECK("and the region is unmapped", w.maps == 1 && w.unmaps == 1 && w.unmapped == w.mapped && m.ctx == NULL);
	cfm_m68k_error_message(&e, msg, sizeof msg);
	CHECK("with a message about the protection", strstr(msg, "cannot protect") != NULL);
	h = wrapped(&w, 2);
	CHECK("stubs that cannot be protected fail", cfm_m68k_open(&m, &h, M68K_MODEL_68020, STACK_SIZE, &e)
		== CFM_M68K_ERR_PROTECT && w.unmaps == 1 && w.unmapped == w.mapped);
	h = wrapped(&w, 0);
	CHECK("an engine that opens", cfm_m68k_open(&m, &h, M68K_MODEL_68020, STACK_SIZE, &e) == CFM_M68K_OK && w.unmaps == 0);
	cfm_m68k_close(&m);
	CHECK("close gives the region back once", w.unmaps == 1 && w.unmapped == w.mapped && m.ctx == NULL);
	cfm_m68k_close(&m);
	CHECK("a second close does nothing", w.unmaps == 1);
}

/* cfm_host.call ends the process on a failure: run it in a child and read what it printed */
static void host_call_in_child(const char *what, struct cfm_m68k *m, uint32_t vector, uint32_t arg, int close_first,
	const char *want)
{
	int fds[2], status = 0;
	char out[512] = "";
	pid_t pid;

	if (pipe(fds) != 0)
		return;
	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		close(fds[0]);
		dup2(fds[1], 2);
		cfm_m68k_attach(m, &host);
		if (close_first)
			cfm_m68k_close(m);
		host.m68k_call(host.m68k_ctx, vector, arg);
		_exit(99);  /* it came back */
	}
	close(fds[1]);
	if (read(fds[0], out, sizeof out - 1) < 0)
		out[0] = 0;
	close(fds[0]);
	waitpid(pid, &status, 0);
	CHECK(what, WIFEXITED(status) && WEXITSTATUS(status) == 1 && strstr(out, want) != NULL);
}

static int call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs, uint32_t *d0, struct cfm_m68k_error *e)
{
	return cfm_m68k_call(m, tvect, args, nargs, 0, d0, e);
}

/* exceptions, the guard page below the stack, read-only stubs and the read-only VBR table */
static void test_exceptions_and_guards(struct cfm_m68k *m, uint32_t data)
{
	struct cfm_m68k_error e;
	uint32_t d0, args[3], stub, v5;
	char msg[256];
	unsigned i;

	/* exceptions go to the stubs through VBR; the call ends, and the next one is as good as the first */
	CHECK("a divide by zero is exception 5", call(m, data + FX68_V(FX68_DIVZERO), NULL, 0, &d0, &e) == CFM_M68K_ERR_EXCEPTION
		&& e.value == 5 && e.pc >= read32(data + FX68_V(FX68_DIVZERO)) && e.pc < read32(data + FX68_V(FX68_DIVZERO)) + 10);
	cfm_m68k_error_message(&e, msg, sizeof msg);
	CHECK("the message names the vector", strstr(msg, "vector 5 (zero divide)") != NULL);
	args[0] = 100; args[1] = 30; args[2] = 2;
	CHECK("a call after the exception returns", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x00020046u);
	CHECK("an A-line trap is exception 10", call(m, data + FX68_V(FX68_ALINE), NULL, 0, &d0, &e) == CFM_M68K_ERR_EXCEPTION
		&& e.value == 10);
	CHECK("and the next call returns too", call(m, data + FX68_V(FX68_GETA5), NULL, 0, &d0, &e) == CFM_M68K_OK
		&& d0 == data + FX68_A5_OFF);

	/* exception_pc checks [sp, sp + 6) against the stack, not the guard page or low memory above stack_top */
	args[0] = m->region_address + 16u; args[1] = m->stubs + 2u * 5u;
	CHECK("an exception stub reached with A7 in the guard page reports pc 0 without crashing",
		call(m, data + FX68_V(FX68_JUMPSP), args, 2, &d0, &e) == CFM_M68K_ERR_EXCEPTION && e.value == 5 && e.pc == 0);
	args[0] = m->stack_top - 4u; args[1] = m->stubs + 2u * 5u;
	CHECK("an exception stub reached with fewer than 6 bytes on the stack reports pc 0",
		call(m, data + FX68_V(FX68_JUMPSP), args, 2, &d0, &e) == CFM_M68K_ERR_EXCEPTION && e.value == 5 && e.pc == 0);

	/* the stack ends at a guard page, and both the stubs and the VBR vector table are read-only */
	CHECK("a stack that runs out is a write fault in the guard page", call(m, data + FX68_V(FX68_SPIN), NULL, 0, &d0, &e)
		== CFM_M68K_ERR_FAULT && e.address >= m->region_address && e.address < m->region_address + PIECE
		&& e.value == (4u | M68K_FAULT_WRITE));
	stub = m->stubs + 2 * CFM_M68K_FIRST_NATIVE;
	args[0] = stub; args[1] = 0;
	CHECK("a store to a stub is a write fault", call(m, data + FX68_V(FX68_STORE), args, 2, &d0, &e) == CFM_M68K_ERR_FAULT
		&& e.address == stub && e.value == (4u | M68K_FAULT_WRITE));
	for (i = 0; i < PIECE / 2 && read16(m->stubs + 2 * i) == 0x4AFCu; i++)
		;
	CHECK("the stubs are all intact", i == PIECE / 2);
	v5 = m->vectors + 4u * 5u;
	args[0] = v5; args[1] = data;
	CHECK("a supervisor store to the VBR vector table is a write fault",
		call(m, data + FX68_V(FX68_STORE), args, 2, &d0, &e) == CFM_M68K_ERR_FAULT
		&& e.address == v5 && e.value == (4u | M68K_FAULT_WRITE) && read32(v5) == m->stubs + 2u * 5u);
	CHECK("vector 5 still catches divide by zero on the next call",
		call(m, data + FX68_V(FX68_DIVZERO), NULL, 0, &d0, &e) == CFM_M68K_ERR_EXCEPTION && e.value == 5);
	args[0] = 100; args[1] = 30; args[2] = 2;
	CHECK("a call after the faults returns", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x00020046u);
}

static void test_calls(struct cfm_m68k *m, uint32_t hole)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	struct cfm_m68k_error e;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	uint32_t data, d0, args[3], result_buf;
	uint8_t *host_buf;
	char msg[256];

	host.runs_m68k = 1;
	if (len == 0 || cfm_prepare(file, len, &host, &frag, &err) != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("FAIL: the fragment does not prepare: %s\n", msg);
		failures++;
		return;
	}
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	CHECK("a routine that returns A5 returns the vector's",
		call(m, data + FX68_V(FX68_GETA5), NULL, 0, &d0, &e) == CFM_M68K_OK && d0 == data + FX68_A5_OFF);
	CHECK("a routine with no external entry gets the vector's A5 from the caller (GUESS X1)",
		call(m, data + FX68_V(FX68_NOGLUE), NULL, 0, &d0, &e) == CFM_M68K_OK && d0 == data + FX68_A5_OFF);
	CHECK("the stack pointer at entry is the top less the return address", call(m, data + FX68_V(FX68_GETSP), NULL, 0, &d0, &e)
		== CFM_M68K_OK && d0 == m->stack_top - 4 && d0 % 4 == 0);
	args[0] = 1; args[1] = 2; args[2] = 3;
	CHECK("and less the arguments", call(m, data + FX68_V(FX68_GETSP), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == m->stack_top - 4 - 12);
	CHECK("SR is 0x2000", call(m, data + FX68_V(FX68_GETSR), NULL, 0, &d0, &e) == CFM_M68K_OK && (d0 & 0xFFFFu) == 0x2000u);

	args[0] = 100; args[1] = 30; args[2] = 2;
	CHECK("three arguments arrive in order", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x00020046u);
	args[0] = 30; args[1] = 100; args[2] = 2;
	CHECK("and a different order gives another result", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x0001FFBAu);
	CHECK("more arguments than a call takes are refused", call(m, data + FX68_V(FX68_SUB3), args, CFM_M68K_MAX_ARGS + 1,
		&d0, &e) == CFM_M68K_ERR_ARGS && e.value == CFM_M68K_MAX_ARGS + 1);
	CHECK("a NULL or wrapping transition vector is refused as a fault",
		call(m, 0, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == 0
		&& call(m, 0xFFFFFFFCu, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == 0xFFFFFFFCu);

	CHECK("the host maps a result buffer", host.map(host.ctx, CFM_PAGE_SIZE, &host_buf, &result_buf));
	args[0] = 41;
	CHECK("a result through the hidden pointer", cfm_m68k_call(m, data + FX68_V(FX68_BIGRET), args, 1, result_buf, &d0, &e)
		== CFM_M68K_OK && d0 == result_buf && read32(result_buf) == 41 && read32(result_buf + 4) == 42);

	test_exceptions_and_guards(m, data);
	if (hole == 0) {
		printf("SKIP: no unmapped page %s for the fault test\n", windowed ? "in guest window" : "below 4 GiB");
		cfm_fragment_free(&frag);
		return;
	}
	/* out-of-bounds transition vectors fault under m68k_run's guard instead of crashing the host */
	CHECK("a vector inside the engine's own region is refused",
		call(m, m->region_address, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == m->region_address);
	CHECK("an unmapped transition vector faults cleanly",
		call(m, hole, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == hole + 4u && e.pc == 0);
	CHECK("a transition vector whose second word crosses into an unmapped page faults cleanly",
		call(m, hole - 4u, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == hole && e.pc == 0);
	/* an engine fault inside the routine is reported, with where and what, and the engine goes on afterwards */
	args[0] = hole;
	CHECK("a fault in the routine is reported", call(m, data + FX68_V(FX68_LOAD), args, 1, &d0, &e)
		== CFM_M68K_ERR_FAULT && e.status == CFM_M68K_ERR_FAULT && e.address == hole && e.value == 4
		&& e.pc >= read32(data + FX68_V(FX68_LOAD)) && e.pc < read32(data + FX68_V(FX68_LOAD)) + 12);
	char want_addr[32];
	snprintf(want_addr, sizeof want_addr, "0x%08x", hole);
	cfm_m68k_error_message(&e, msg, sizeof msg);
	CHECK("the message names the address and the access", strstr(msg, "4-byte read") != NULL
		&& strstr(msg, want_addr) != NULL);
	args[0] = 100; args[1] = 30; args[2] = 2;
	CHECK("the engine runs after the fault", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x00020046u);
	cfm_fragment_free(&frag);
}

/* cfm_host.call, which is cfm_m68k_host_call once an engine is attached: cfm_run on an application, and the failures that end
   the process */
static void test_host_calls(struct cfm_m68k *m, uint32_t hole)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	struct cfm_m68k_error e;
	uint32_t data, main_result, sp = 0;

	host.runs_m68k = 1;
	cfm_m68k_attach(m, &host);
	if (len == 0 || cfm_prepare(file, len, &host, &frag, &err) != CFM_OK) {
		printf("FAIL: the fragment does not prepare\n");
		failures++;
		return;
	}
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	/* cfm_run: init(init_block) through cfm_host.m68k_call, then main() through cfm_host.m68k_call0 */
	CHECK("cfm_run runs init and main", cfm_run(&frag, &host, 0x12345678u, &main_result, &err) == CFM_OK);
	CHECK("main read the long at A5 + 4, so A5 was the vector's", main_result == FX68_MAGIC);
	CHECK("init got its one argument on the stack", read32(data + FX68_INIT_STORE_AT) == 0x12345678u);
	/* GUESS L3, no parameters: main's A7 at entry is that of a call with no argument, the top less the return address only */
	CHECK("main got no argument pushed", call(m, data + FX68_V(FX68_GETSP), NULL, 0, &sp, &e) == CFM_M68K_OK
		&& read32(data + FX68_SP_AT) == sp);
	/* cfm_host.call is the call of the host seam: one argument, D0 back */
	CHECK("cfm_host.m68k_call runs the routine", host.m68k_call(host.m68k_ctx, data + FX68_V(FX68_LOAD), data + FX68_MAGIC_AT) == FX68_MAGIC);
	if (hole == 0) {
		printf("SKIP: no unmapped page %s for the fault test\n", windowed ? "in guest window" : "below 4 GiB");
		cfm_fragment_free(&frag);
		return;
	}
	host_call_in_child("a fault in cfm_host.call ends the process with status 1 and the message", m,
		data + FX68_V(FX68_LOAD), hole, 0, "LaunchCFMApp: 68k code at 0x");
	host_call_in_child("a call after the engine is closed says there is none", m,
		data + FX68_V(FX68_LOAD), data + FX68_MAGIC_AT, 1, "no 68k engine attached");
	cfm_m68k_attach(m, &host);
	cfm_fragment_free(&frag);
}

/* A library with no main (its preparing is check_m68k_launch.c's): an exported routine found by name is called */
static void test_library(struct cfm_m68k *m)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	struct cfm_m68k_error e;
	size_t len = fx68_build(file, sizeof file, FX68_LIBRARY);
	uint32_t vec, d0, args[3] = { 100, 30, 2 };

	host.runs_m68k = 1;
	CHECK("a CFM-68K library prepares", len != 0 && cfm_prepare(file, len, &host, &frag, &err) == CFM_OK);
	CHECK("an exported routine, found by name, is called", cfm_find_export(&frag, "sub3", &vec)
		&& call(m, vec, args, 3, &d0, &e) == CFM_M68K_OK && d0 == 0x00020046u);
	CHECK("its A5 is the vector's", cfm_find_export(&frag, "geta5", &vec) && call(m, vec, NULL, 0, &d0, &e) == CFM_M68K_OK
		&& d0 == read32(vec + 4));
	cfm_fragment_free(&frag);
}

/* A CFM-68K term routine is registered by cfm_run through the host's at_exit and called by cfm_posix_run_term (what atexit runs): it
   has to go to the engine, not to the PowerPC call that a host with a 68k engine does not have */
static void test_term(struct cfm_m68k *m)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	size_t len = fx68_build(file, sizeof file, FX68_APP | FX68_TERM);
	struct cfm_m68k_error e;
	uint32_t data, main_result, sp = 0;

	host.runs_m68k = 1;
	cfm_m68k_attach(m, &host);
	if (len == 0 || cfm_prepare(file, len, &host, &frag, &err) != CFM_OK) {
		printf("FAIL: the fragment with a term routine does not prepare\n");
		failures++;
		return;
	}
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	CHECK("the application has a term routine", frag.entries.term.present && frag.entries.term.address == data + FX68_V(FX68_TERMINATE));
	CHECK("cfm_run runs it", cfm_run(&frag, &host, 0x12345678u, &main_result, &err) == CFM_OK
		&& read32(data + FX68_INIT_STORE_AT) == 0x12345678u);
	fx68_put32(cfm_posix_guest_to_host(&posix_state, data + FX68_SP_AT), 0);  /* main's A7 is there, and it is the same as the term's */
	cfm_posix_run_term();
	CHECK("the term routine ran on the engine", read32(data + FX68_INIT_STORE_AT) == FX68_TERM_MARK);
	/* IM PPCSoftware-63, void (void): its A7 at entry is that of a call with no argument, the top less the return address only */
	CHECK("with no argument pushed", call(m, data + FX68_V(FX68_GETSP), NULL, 0, &sp, &e) == CFM_M68K_OK
		&& read32(data + FX68_SP_AT) == sp);
	fx68_put32(cfm_posix_guest_to_host(&posix_state, data + FX68_INIT_STORE_AT), 0x12345678u);
	cfm_posix_run_term();
	CHECK("and only once", read32(data + FX68_INIT_STORE_AT) == 0x12345678u);
	cfm_fragment_free(&frag);
}

/* A routine that halts the CPU (a double bus fault with the MMU of a 68030 on) ends the call with a message, and the engine does not run it again:
   a run has no budget here, so a halted CPU that gave no event would never return (the alarm ends the test then). The MMU stays on in the engine
   after that, so this is the last case of a model. Only a 68030 is set up here: a 68020 has no PMOVE and a 68040 another MMU. The test runs like the others of this file:
   at base 0 on Linux, and in the 4 GiB window on macOS and in cfm_m68k_call_window. */
static void test_halt(struct cfm_m68k *m)
{
	uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	struct cfm_m68k_error e;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	uint32_t data, d0;
	enum cfm_m68k_status st;
	char msg[256];

	if (len == 0 || cfm_prepare(file, len, &host, &frag, &err) != CFM_OK) {
		printf("FAIL: the fragment of the halt case does not prepare\n");
		failures++;
		return;
	}
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	alarm(10);
	st = call(m, data + FX68_V(FX68_HALT), NULL, 0, &d0, &e);
	alarm(0);
	cfm_m68k_error_message(&e, msg, sizeof msg);
	CHECK("a halted CPU ends the call", st == CFM_M68K_ERR_CPU_HALTED);
	CHECK("the message says the CPU is halted by a double bus fault", strstr(msg, "halted its CPU with a double bus fault") != NULL);
	if (st != CFM_M68K_ERR_CPU_HALTED || strstr(msg, "halted its CPU with a double bus fault") == NULL)
		printf("  the call said: %s\n", msg);
	cfm_fragment_free(&frag);
}

/* A stub page of the caller's with no host address is where the host's guest memory has it, and nothing is written outside that */
static void test_window_stub_page(void)
{
	struct cfm_m68k_config c = { .model = M68K_MODEL_68020, .stack_size = STACK_SIZE, .nstubs = CFM_M68K_FIRST_NATIVE + 1 };
	struct cfm_m68k m;
	struct cfm_m68k_error e;
	struct wrap w;
	struct cfm_host h;
	uint8_t *page;

	CHECK("a stub page of the caller's", host.map(host.ctx, CFM_PAGE_SIZE, &page, &c.stubs));
	CHECK("an engine over it opens", cfm_m68k_open_config(&m, &host, &c, &e) == CFM_M68K_OK && m.stubs == c.stubs);
	CHECK("and it is filled with ILLEGAL", read16(c.stubs) == 0x4AFCu && read16(c.stubs + 2 * CFM_M68K_FIRST_NATIVE) == 0x4AFCu);
	cfm_m68k_close(&m);

	h = wrapped(&w, 0);
	c.stubs = 0xFFFFFFF0u;
	CHECK("a stub page that ends above 4 GiB is refused before anything is mapped or written",
		cfm_m68k_open_config(&m, &h, &c, &e) == CFM_M68K_ERR_CREATE && w.maps == 0 && m.ctx == NULL);

	cfm_posix_destroy_window(&posix_state);
	if (!cfm_posix_init_window(&posix_state, 64u << 20, WIN_HINT, NULL, &host)) {
		CHECK("a window of 64 MiB", 0);
		return;
	}
	h = wrapped(&w, 0);
	c.stubs = 0x10000000u;
	CHECK("and so is one outside a window that is too small for the engine",
		cfm_m68k_open_config(&m, &h, &c, &e) == CFM_M68K_ERR_CREATE && w.maps == 0 && m.ctx == NULL);
}

static int run_model(uint32_t model, uint32_t hole)
{
	struct cfm_m68k m;
	struct cfm_m68k_error e;

	if (cfm_m68k_open(&m, &host, model, STACK_SIZE, &e) != CFM_M68K_OK)
		return 0;
	test_library(&m);
	test_calls(&m, hole);
	test_host_calls(&m, hole);
	test_term(&m);
	if (model == M68K_MODEL_68030)
		test_halt(&m);
	cfm_m68k_close(&m);
	return 1;
}

int main(void)
{
	static const uint32_t models[] = { M68K_MODEL_68020, M68K_MODEL_68030, M68K_MODEL_68LC040, M68K_MODEL_68040 };
	const unsigned nmodels = sizeof models / sizeof models[0];
	uint32_t hole = 0;
	unsigned i, h, ran = 0;
	int low = 0;

	for (h = 0; h < sizeof hints / sizeof hints[0] && !ran && !cfm_test_window_asked(); h++) {
		if (!cfm_test_probe_low_space(hints[h]))
			continue;
		low = 1;
		if (hole == 0)
			hole = make_hole();
		/* the maps of one host go one after the other from the hint, so every model gets its own */
		cfm_posix_init(&posix_state, hints[h], NULL, &host);
		test_open_refusals();
		test_open_cleanup();
		for (i = 0; i < nmodels; i++)
			ran += (unsigned)run_model(models[i], hole);
	}
	if (!low) {
		if (!cfm_test_engine_window(&posix_state, WIN_HINT, &host))
			return cfm_test_window_refused();
		windowed = 1;
		hole = make_hole();
		test_open_refusals();
		test_open_cleanup();
		for (i = 0; i < nmodels; i++)
			ran += (unsigned)run_model(models[i], hole);
		test_window_stub_page();
	}
	cfm_posix_destroy_window(&posix_state);
	if (ran != nmodels) {
		printf("FAIL: an engine was created for %u of %u models\n", ran, nmodels);
		failures++;
	}
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
