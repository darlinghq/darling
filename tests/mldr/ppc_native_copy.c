// Copyright (C) 2026 Lubos Dolezel
//
// Host-side test of the native copy and compare calls of the PowerPC backend (EMU_PPC_NATIVE_COPY_LEV and
// _COMPARE_LEV in emu/ppc/emu_ppc_backend.h) and of the guest code that uses them (BlockMove's move, CarbonCore's
// LeafMove.h; HIToolbox's screen comparison, LeafCompare.h). The guest code
// is ppc_native_copy_guest.c, compiled for ppc32: argv[1] is its object. Every move runs twice, with the commpage
// word that turns the call on and with 0, where the guest copies everything itself, and both must leave the same
// memory and take the same faults. The core is the one DARLING_PPC_CORE names. "--bench" also prints timings.
#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "emu/ppc/emu_ppc_backend.h"

void darling_ppc_run(struct emu_ppc_cpu* cpu, const struct emu_ppc_host_ops* ops);
void darling_ppc_invalidate(uint64_t start, uint64_t length);
void darling_ppc_protect(uint64_t start, uint64_t length, int prot);
void darling_ppc_interrupt_thread(uint64_t id);
uint64_t darling_ppc_thread_id(void);

#define COMMPAGE 0xffff8000u
// the commpage word, big-endian as mldr writes it
static void set_native_min(uint32_t min) { *(volatile uint32_t*)(uintptr_t)(COMMPAGE + 0x30) = __builtin_bswap32(min); }
#define CODE 0x30000000u
#define STUB 0x30100000u
#define STACK 0x30200000u
#define PATCHED 0x30300000u
#define ARENA 0x31000000u
#define ARENA_SIZE (4u << 20)
#define BIG 0x32000000u
#define BIG_SIZE (64u << 20)
#define LARGE_SIZE (8u << 20)
#define THRESHOLD EMU_PPC_NATIVE_COPY_MIN_DEFAULT
#define SC_NATIVE 0x44000082u
#define SC_COMPARE 0x440000a2u
#define NONE EMU_PPC_NATIVE_COMPARE_NONE
#define PIECE EMU_PPC_NATIVE_COPY_PIECE
#define TRAP 0x7fe00008u

static int failures;
static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static uint8_t* map_at(uint32_t address, size_t length, int prot)
{
	void* p = mmap((void*)(uintptr_t)address, length, prot, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (p != (void*)(uintptr_t)address) {
		perror("mmap");
		exit(1);
	}
	return p;
}

// --- the guest object ---

static uint32_t fn_move, fn_native, fn_repeat, fn_native_repeat;
static uint32_t fn_compare_call, fn_prefix, fn_next_row, fn_different_rows, fn_screen_block;

static uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t be16(const uint8_t* p) { return p[0] << 8 | p[1]; }

// copies .text of the big-endian ELF32 object to CODE and finds the functions in it
static void load_guest(const char* path)
{
	static uint8_t elf[1 << 16];
	FILE* f = fopen(path, "rb");
	const size_t size = f != NULL ? fread(elf, 1, sizeof(elf), f) : 0;
	if (size < 52 || memcmp(elf, "\177ELF\1\2", 6) != 0) {
		fprintf(stderr, "%s is not a big-endian ELF32 object\n", path);
		exit(1);
	}
	fclose(f);
	const uint8_t* sections = elf + be32(elf + 32);
	const uint32_t entsize = be16(elf + 46), count = be16(elf + 48);
	const uint8_t* names = elf + be32(sections + be16(elf + 50) * entsize + 16);
	uint32_t text = 0;
	for (uint32_t i = 0; i < count; i++) {
		const uint8_t* s = sections + i * entsize;
		if (strcmp((const char*)names + be32(s), ".text") == 0) {
			text = i;
			memcpy((void*)(uintptr_t)CODE, elf + be32(s + 16), be32(s + 20));
		}
		if (strcmp((const char*)names + be32(s), ".rela.text") == 0 && be32(s + 20) != 0) {
			fprintf(stderr, "the guest code needs relocations\n");
			exit(1);
		}
	}
	for (uint32_t i = 0; i < count; i++) {
		const uint8_t* s = sections + i * entsize;
		if (be32(s + 4) != 2) // SHT_SYMTAB
			continue;
		const uint8_t* strings = elf + be32(sections + be32(s + 24) * entsize + 16);
		for (uint32_t at = 0; at < be32(s + 20); at += 16) {
			const uint8_t* sym = elf + be32(s + 16) + at;
			const char* name = (const char*)strings + be32(sym);
			const uint32_t value = CODE + be32(sym + 4);
			if (be16(sym + 14) != text)
				continue;
			if (strcmp(name, "guest_move") == 0) fn_move = value;
			if (strcmp(name, "guest_native") == 0) fn_native = value;
			if (strcmp(name, "guest_repeat") == 0) fn_repeat = value;
			if (strcmp(name, "guest_native_repeat") == 0) fn_native_repeat = value;
			if (strcmp(name, "guest_compare_call") == 0) fn_compare_call = value;
			if (strcmp(name, "guest_prefix") == 0) fn_prefix = value;
			if (strcmp(name, "guest_next_row") == 0) fn_next_row = value;
			if (strcmp(name, "guest_different_rows") == 0) fn_different_rows = value;
			if (strcmp(name, "guest_screen_block") == 0) fn_screen_block = value;
		}
	}
	if (!fn_move || !fn_native || !fn_repeat || !fn_native_repeat || !fn_compare_call || !fn_prefix || !fn_next_row
		|| !fn_different_rows || !fn_screen_block) {
		fprintf(stderr, "the guest object lacks a function\n");
		exit(1);
	}
}

// --- running guest code ---

struct fault {
	bool seen;
	uint32_t pc, address, cause;
	// mldr gives every data fault the DSISR 0, so there is none to compare
	enum emu_ppc_exception kind;
};
static __thread struct fault t_fault;
static __thread bool t_retry_faults;
static unsigned long other_calls;
static volatile unsigned long retried;
static uint32_t interrupted_left;
// the page that another thread takes away, and the faults that are not the guest code's own on that page
static uint32_t toggled_page;
static unsigned long stray;

static enum emu_ppc_next on_sc(struct emu_ppc_cpu* cpu, uint32_t inst)
{
	// the return stub's "sc 1"; the native copy call never reaches here
	if (inst != 0x44000022u)
		other_calls++;
	(void)cpu;
	return EMU_PPC_STOP;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu* cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	if (t_retry_faults) {
		// the other thread gives the page back
		retried++;
		stray += address - toggled_page >= 16384 || cpu->pc - CODE >= 1u << 16;
		return EMU_PPC_CONTINUE;
	}
	t_fault = (struct fault){ true, cpu->pc, address, cause, kind };
	return EMU_PPC_STOP;
}

static enum emu_ppc_next on_interrupt(struct emu_ppc_cpu* cpu)
{
	// r5 is what guest_move has left to copy when the call returns
	if (cpu->gpr[5] > (4u << 20) && cpu->gpr[5] < BIG_SIZE / 2)
		interrupted_left++;
	return EMU_PPC_CONTINUE;
}

static uint64_t time_base(void) { return 0; }

static const struct emu_ppc_host_ops ops = { on_sc, on_exception, time_base, on_interrupt };

static void start(struct emu_ppc_cpu* cpu, uint32_t pc)
{
	memset(cpu, 0, sizeof(*cpu));
	cpu->pc = pc;
	cpu->lr = STUB;
	cpu->gpr[1] = STACK + 0x8000;
	t_fault.seen = false;
}

static uint32_t call(uint32_t fn, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	struct emu_ppc_cpu cpu;
	start(&cpu, fn);
	cpu.gpr[3] = a;
	cpu.gpr[4] = b;
	cpu.gpr[5] = c;
	cpu.gpr[6] = d;
	darling_ppc_run(&cpu, &ops);
	return cpu.gpr[3];
}

// r0 of the call, which guest_native returns
static uint32_t native(uint32_t dst, uint32_t src, uint32_t length) { return call(fn_native, dst, src, length, 0); }

static void move(uint32_t src, uint32_t dst, uint32_t count, bool on)
{
	set_native_min(on ? THRESHOLD : 0);
	call(fn_move, src, dst, count, 0);
}

static void fill(uint8_t* p, size_t n, uint32_t seed)
{
	for (size_t i = 0; i < n; i++)
		p[i] = (uint8_t)((i + seed) * 2654435761u >> 24);
}

// --- the tests ---

static uint32_t below(uint32_t n) { return (uint32_t)random() % n; }

static void test_random(void)
{
	uint8_t* arena = (uint8_t*)(uintptr_t)ARENA;
	uint8_t* expected = malloc(LARGE_SIZE);
	int bad_off = 0, bad_on = 0;
	srandom(1);
	for (int i = 0; i < 1500; i++) {
		// copies longer than a piece run in the larger block, at distances of 1 to 3 MiB in both directions
		const bool large = i % 50 == 0;
		uint8_t* const block = large ? (uint8_t*)(uintptr_t)BIG : arena;
		const uint32_t base = large ? BIG : ARENA, size = large ? LARGE_SIZE : ARENA_SIZE;
		uint32_t count = i % 3 == 0 ? below(70000) : below(600);
		if (i % 7 == 1)
			count = THRESHOLD - 1 + i / 7 % 3; // just below the shortest native copy, it, and just above
		uint32_t src = 8192 + below(size - count - 16384);
		// overlapping at every distance, or anywhere
		uint32_t dst = 8192 + below(size - count - 16384);
		if (i % 2 == 0)
			dst = src + (i % 4 == 0 ? below(8192) : below(600)) - (i % 8 < 4 ? below(2) * 8192 : 0);
		if (dst < 64 || dst > size - count)
			dst = src;
		if (large) {
			// the first two are 4 MiB moved by 2.5 MiB, one in each direction
			count = i < 100 ? 4u << 20 : (1u << 20) + below(2u << 20);
			const uint32_t shift = i < 100 ? 5u << 19 : (1u << 20) + below(2u << 20);
			const uint32_t low = 8192 + below(size - count - shift - 16384);
			src = i % 100 == 0 ? low : low + shift;
			dst = i % 100 == 0 ? low + shift : low;
		}
		for (int on = 0; on < 2; on++) {
			fill(block, size, i);
			if (on == 0) {
				memcpy(expected, block, size);
				memmove(expected + dst, expected + src, count);
			}
			move(base + src, base + dst, count, on);
			if (memcmp(block, expected, size) != 0 || t_fault.seen) {
				if (on)
					bad_on++;
				else
					bad_off++;
			}
		}
	}
	free(expected);
	check(bad_off == 0, "the guest's own loops move as memmove does");
	check(bad_on == 0, "with the native copy call the moves are those of memmove");
}

static void test_contract(void)
{
	uint8_t* arena = (uint8_t*)(uintptr_t)ARENA;
	fill(arena, ARENA_SIZE, 7);
	check(native(ARENA + (2u << 20), ARENA, 4096) == 4096 && memcmp(arena + (2u << 20), arena, 4096) == 0,
		"a copy is done natively");
	check(native(ARENA + (2u << 20), ARENA, (2u << 20)) == EMU_PPC_NATIVE_COPY_PIECE, "one call copies one piece at most");
	check(native(ARENA + 4096, ARENA, 65536) == 4096, "a piece of an overlapping copy is at most the distance");
	check(native(ARENA + 100, ARENA, 4096) == 0 && native(ARENA, ARENA + 255, 4096) == 0,
		"blocks closer than the least distance are left to the guest");
	check(native(0xfffff000u, ARENA, 8192) == 0 && native(ARENA, 0xfffff000u, 8192) == 0,
		"a block past the guest's 4 GiB is left to the guest");
	// the backward piece is the last one
	fill(arena, ARENA_SIZE, 9);
	uint8_t untouched = arena[4096 + 300], last = arena[65535];
	check(native(ARENA + 4096, ARENA, 65536) == 4096 && arena[4096 + 65535] == last && arena[4096 + 300] == untouched,
		"a destination inside the source gets the last piece first");
	check(other_calls == 0, "the backend answers the call itself");
}

// Source or destination that runs into, or past, an inaccessible or read-only page: the same fault, and the same bytes
// written, none of them past the fault
static void test_faults(void)
{
	uint8_t* pages = map_at(0x38000000u, 4 * 16384, PROT_READ | PROT_WRITE);
	const uint32_t bad = 0x38000000u + 2 * 16384;
	uint8_t* copy = malloc(3 * 16384);
	int differ = 0, cases = 0, faults = 0;
	// source gone, destination gone, destination read-only, destination gone with an overlapping source
	for (int where = 0; where < 4; where++) {
		for (uint32_t over = 0; over < 24576; over += over < 64 || (over > 16320 && over < 16448) ? 1 : 257) {
			const uint32_t count = 3000 + over;
			const uint32_t end = bad - 3000;
			const uint32_t src = where == 0 ? end : where == 3 ? end - 4096 : ARENA;
			const uint32_t dst = where == 0 ? ARENA : end;
			const uint8_t* const written = (const uint8_t*)(uintptr_t)(where == 0 ? ARENA : bad - 16384);
			struct fault got[2];
			int bytes = 0;
			for (int on = 0; on < 2; on++) {
				mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
				fill(pages, 4 * 16384, over);
				fill((uint8_t*)(uintptr_t)ARENA, 3 * 16384, over + 1);
				mprotect((void*)(uintptr_t)bad, 16384, where == 2 ? PROT_READ : PROT_NONE);
				move(src, dst, count, on);
				got[on] = t_fault;
				mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
				if (on == 0)
					memcpy(copy, written, 3 * 16384);
				else
					bytes = memcmp(copy, written, 3 * 16384);
			}
			cases++;
			faults += got[0].seen;
			if (got[0].seen != got[1].seen || (got[0].seen && (got[0].pc != got[1].pc || got[0].address != got[1].address
				|| got[0].kind != got[1].kind || got[0].cause != got[1].cause))
				|| bytes != 0)
				differ++;
		}
	}
	// the call itself, with the fault far into a long block: nothing is written
	mprotect((void*)(uintptr_t)bad, 16384, PROT_READ);
	fill(pages, 2 * 16384, 5);
	memcpy(copy, pages, 2 * 16384);
	check(native(bad - 16384, ARENA, 3 * 16384) == 0 && memcmp(copy, pages, 2 * 16384) == 0,
		"a call that would fault writes nothing");
	mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
	printf("  %d cases, %d of them fault\n", cases, faults);
	check(differ == 0 && faults > cases / 2, "a fault of the source or destination is the guest loop's own, with the same bytes written");
	free(copy);
}

static volatile bool stop_toggling;
static unsigned away_us = 20;
static volatile unsigned long times_away;

static void* toggle(void* prot)
{
	while (!stop_toggling) {
		mprotect((void*)(uintptr_t)toggled_page, 16384, (int)(intptr_t)prot);
		const unsigned long seen = retried;
		times_away++;
		// 0: until the guest has faulted on it
		if (away_us != 0)
			usleep(away_us);
		while (away_us == 0 && retried == seen && !stop_toggling)
			;
		mprotect((void*)(uintptr_t)toggled_page, 16384, PROT_READ | PROT_WRITE);
		usleep(200);
	}
	return NULL;
}

// Another thread takes a page away while the move runs: the host survives, and the move still ends as memmove
static void test_concurrent(void)
{
	uint8_t* arena = (uint8_t*)(uintptr_t)ARENA;
	uint8_t* expected = malloc(ARENA_SIZE);
	int bad = 0;
	retried = 0;
	static const struct { uint32_t src, dst, count; int prot; bool source; } moves[] = {
		{ 0, 2u << 20, 1u << 20, PROT_NONE },
		{ 0, 2u << 20, 1u << 20, PROT_READ },
		{ 4096, 0, 1u << 20, PROT_READ },           // overlapping, forward
		{ 0, 4096, 1u << 20, PROT_READ },           // overlapping, backward
		{ 0, 65536 + 4, 1u << 20, PROT_NONE },
		// the page of the source taken away
		{ 0, 2u << 20, 1u << 20, PROT_NONE, true },
		{ 1u << 20, 0, 2u << 20, PROT_NONE, true }, // overlapping, forward
		{ 0, 1u << 20, 2u << 20, PROT_NONE, true }, // overlapping, backward
	};
	for (unsigned m = 0; m < sizeof(moves) / sizeof(moves[0]); m++) {
		pthread_t thread;
		toggled_page = ARENA + (moves[m].source ? moves[m].src : moves[m].dst) + (512u << 10);
		t_retry_faults = true;
		for (int i = 0; i < 400; i++) {
			// filled and compared while no thread takes the page away: the host must not fault
			fill(arena, 4u << 20, i + m);
			memcpy(expected, arena, 4u << 20);
			memmove(expected + moves[m].dst, expected + moves[m].src, moves[m].count);
			stop_toggling = false;
			pthread_create(&thread, NULL, toggle, (void*)(intptr_t)moves[m].prot);
			move(ARENA + moves[m].src, ARENA + moves[m].dst, moves[m].count, true);
			stop_toggling = true;
			pthread_join(thread, NULL);
			bad += memcmp(arena, expected, 4u << 20) != 0;
		}
		t_retry_faults = false;
	}
	printf("  %lu guest faults while the page was away\n", retried);
	check(bad == 0 && retried > 0, "a page that another thread takes away during the move does not change its result");
	free(expected);
}

static void put(uint32_t address, const uint32_t* insns, size_t n)
{
	for (size_t i = 0; i < n; i++)
		((uint32_t*)(uintptr_t)address)[i] = __builtin_bswap32(insns[i]);
}

// the move goes to the call from the commpage word on: a move that the call finishes returns with its length in r0
static void test_threshold(void)
{
	const uint32_t trap = TRAP;
	put(PATCHED + 128, &trap, 1);
	darling_ppc_invalidate(PATCHED + 128, 4);
	static const struct { uint32_t min, count; bool called; } cases[] = {
		{ THRESHOLD, THRESHOLD - 1, false }, { THRESHOLD, THRESHOLD, true }, { THRESHOLD, THRESHOLD + 1, true },
		{ THRESHOLD, 100000, true },
		{ 0, 100000, false },
	};
	int bad = 0;
	for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
		struct emu_ppc_cpu cpu;
		start(&cpu, fn_move);
		cpu.lr = PATCHED + 128;
		cpu.gpr[0] = 0xdeadbeefu;
		cpu.gpr[3] = ARENA;
		cpu.gpr[4] = ARENA + (2u << 20);
		cpu.gpr[5] = cases[i].count;
		set_native_min(cases[i].min);
		darling_ppc_run(&cpu, &ops);
		bad += (cpu.gpr[0] == cases[i].count) != cases[i].called;
	}
	check(bad == 0, "the move uses the call from the commpage's length on, and not without one");
}

// the call ends a reservation, as every sc does: a stwcx. after it stores nothing
static void test_reservation(void)
{
	// lwarx r6,0,r7; sc 4; stwcx. r8,0,r7
	const uint32_t program[] = { 0x7cc03828u, SC_NATIVE, 0x7d00392du, TRAP };
	put(PATCHED + 192, program, 4);
	darling_ppc_invalidate(PATCHED + 192, 16);
	*(uint32_t*)(uintptr_t)ARENA = 0;
	struct emu_ppc_cpu cpu;
	start(&cpu, PATCHED + 192);
	cpu.gpr[7] = ARENA;
	cpu.gpr[8] = 0x11111111u;
	darling_ppc_run(&cpu, &ops);
	check((cpu.cr & 0x20000000u) == 0 && *(const uint32_t*)(uintptr_t)ARENA == 0, "the call ends the reservation");
}

// The sc changes r0 and nothing else
static void test_registers(void)
{
	const uint32_t program[] = { SC_NATIVE, TRAP };
	put(PATCHED, program, 2);
	darling_ppc_invalidate(PATCHED, 8);
	for (uint32_t length = 0; length <= 4096; length += 4096) {
		struct emu_ppc_cpu cpu, before;
		start(&cpu, PATCHED);
		for (int i = 0; i < 32; i++) {
			cpu.gpr[i] = 0x01010101u * (i + 1);
			cpu.fpr[i] = 0x4000000000000000ull + i;
		}
		cpu.gpr[3] = ARENA + 8192;
		cpu.gpr[4] = ARENA;
		cpu.gpr[5] = length;
		cpu.cr = 0x8c2a1357u;
		cpu.xer = 0xa0000005u;
		cpu.ctr = 0x1234;
		before = cpu;
		darling_ppc_run(&cpu, &ops);
		const uint32_t r0 = cpu.gpr[0];
		cpu.gpr[0] = before.gpr[0];
		check(r0 == length && memcmp(cpu.gpr, before.gpr, sizeof(cpu.gpr)) == 0 && memcmp(cpu.fpr, before.fpr, sizeof(cpu.fpr)) == 0
			&& cpu.cr == before.cr && cpu.xer == before.xer && cpu.lr == before.lr && cpu.ctr == before.ctr,
			length == 0 ? "a call that copies nothing changes r0 only" : "a call that copies changes r0 only");
	}
	// the move as BlockMove inlines it: the caller's linkage area and the non-volatile registers
	struct emu_ppc_cpu cpu;
	start(&cpu, fn_move);
	for (int i = 14; i < 32; i++)
		cpu.gpr[i] = i;
	cpu.gpr[3] = ARENA;
	cpu.gpr[4] = ARENA + 65536;
	cpu.gpr[5] = 4096;
	uint8_t linkage[64];
	fill((uint8_t*)(uintptr_t)cpu.gpr[1], sizeof(linkage), 3);
	memcpy(linkage, (void*)(uintptr_t)cpu.gpr[1], sizeof(linkage));
	set_native_min(THRESHOLD);
	darling_ppc_run(&cpu, &ops);
	int kept = cpu.gpr[1] == STACK + 0x8000 && memcmp(linkage, (void*)(uintptr_t)(STACK + 0x8000), sizeof(linkage)) == 0;
	for (int i = 14; i < 32; i++)
		kept = kept && cpu.gpr[i] == (uint32_t)i;
	check(kept, "the move leaves the caller's linkage area and its registers");
}

// Code that ran, is overwritten by a copy and runs again, as after the guest's own stores: with and without the
// instructions a program issues for code it wrote
static void test_code_pages(void)
{
	const uint32_t one[] = { 0x38600001u, 0x4e800020u }, two[] = { 0x38600002u, 0x4e800020u }; // li r3,N; blr
	// dcbst 0,r3; sync; icbi 0,r3; sync; isync; blr
	const uint32_t flush[] = { 0x7c00186cu, 0x7c0004acu, 0x7c001facu, 0x7c0004acu, 0x4c00012cu, 0x4e800020u };
	map_at(0x39000000u, 16384, PROT_READ | PROT_WRITE | PROT_EXEC);
	const uint32_t code = 0x39000000u, source = ARENA, flusher = PATCHED + 64;
	put(flusher, flush, 6);
	darling_ppc_invalidate(flusher, 24);
	for (int flushed = 1; flushed >= 0; flushed--) {
		uint32_t result[2];
		for (int on = 0; on < 2; on++) {
			put(code, one, 2);
			darling_ppc_invalidate(code, 4096);
			for (int i = 0; i < 100; i++)
				call(code, 0, 0, 0, 0);
			put(source, two, 2);
			// 512 bytes, over the threshold
			move(source, code, 512, on);
			if (flushed)
				call(flusher, code, 0, 0, 0);
			result[on] = call(code, 0, 0, 0, 0);
		}
		printf("  %s icbi: after the guest's stores %u, after the native copy %u\n", flushed ? "with" : "without",
			result[0], result[1]);
		check(result[0] == result[1] && (!flushed || result[1] == 2),
			flushed ? "code overwritten by the copy runs anew after icbi" : "without icbi the copy is as the guest's stores");
	}
	munmap((void*)(uintptr_t)code, 16384);
}

static void* interrupt_often(void* id)
{
	while (!stop_toggling) {
		darling_ppc_interrupt_thread(*(uint64_t*)id);
		usleep(100);
	}
	return NULL;
}

// A long move goes piece by piece, and the guest is at a safe point between them
static void test_interrupt(void)
{
	static uint64_t id;
	id = darling_ppc_thread_id();
	pthread_t thread;
	stop_toggling = false;
	interrupted_left = 0;
	pthread_create(&thread, NULL, interrupt_often, &id);
	for (int i = 0; i < 20 && interrupted_left == 0; i++)
		move(BIG, BIG + BIG_SIZE / 2, BIG_SIZE / 2, true);
	stop_toggling = true;
	pthread_join(thread, NULL);
	check(interrupted_left > 0, "an interrupt arrives between the pieces of a long move");
}

// --- the compare call ---

static void set_compare_min(uint32_t min) { *(volatile uint32_t*)(uintptr_t)(COMMPAGE + 0x34) = __builtin_bswap32(min); }

static uint32_t compare_call(uint32_t a, uint32_t b, uint32_t length) { return call(fn_compare_call, a, b, length, 0); }

static uint32_t prefix(uint32_t a, uint32_t b, uint32_t length, uint32_t min)
{
	set_compare_min(min);
	return call(fn_prefix, a, b, length, 0);
}

static uint32_t next_row(uint32_t a, uint32_t b, uint32_t rowBytes, uint32_t height, bool on)
{
	set_compare_min(on ? THRESHOLD : 0);
	return call(fn_next_row, a, b, rowBytes, height);
}

// the first difference at every offset around the word, chunk, page and piece borders, with blocks of any alignment
static void test_compare_contract(void)
{
	uint8_t* const big = (uint8_t*)(uintptr_t)BIG;
	const uint32_t half = BIG_SIZE / 2, length = 3 * PIECE + 100;
	fill(big, length + 64, 11);
	static const uint32_t around[] = { 0, 16, 256, 4096, 16384, 65536, PIECE, 2 * PIECE, 3 * PIECE, 3 * PIECE + 100 };
	int bad = 0, bad_prefix = 0, cases = 0;
	for (uint32_t shift = 0; shift < 4; shift++) {
		const uint32_t a = BIG + shift, b = BIG + half + (shift * 3) % 4;
		memcpy((void*)(uintptr_t)b, (void*)(uintptr_t)a, length);
		for (unsigned i = 0; i < sizeof(around) / sizeof(around[0]); i++) {
			for (int d = -3; d <= 3; d++) {
				const int64_t at = (int64_t)around[i] + d;
				if (at < 0 || at > length)
					continue;
				uint8_t* const byte = (uint8_t*)(uintptr_t)b + at;
				*byte ^= 0x80;
				const uint32_t same = at < length ? (uint32_t)at : length;
				bad += compare_call(a, b, length) != (same < PIECE ? same : PIECE);
				bad_prefix += prefix(a, b, length, THRESHOLD) != same;
				cases++;
				*byte ^= 0x80;
			}
		}
	}
	printf("  %d places of the first difference\n", cases);
	check(bad == 0, "the call gives the equal bytes from the start, of one piece at most");
	check(bad_prefix == 0, "the guest's helper goes on piece by piece to the first difference");
	check(compare_call(BIG, BIG + half + 1, 0) == 0, "a comparison of nothing");
	check(compare_call(0xfffff000u, BIG, 8192) == NONE && compare_call(BIG, 0xfffff000u, 8192) == NONE,
		"a block past the guest's 4 GiB is left to the guest");
	check(compare_call(0xffffc000u, 0xffffc000u, 16384) == 16384 && compare_call(0xffffc000u, BIG, 32768) == NONE
		&& compare_call(BIG, 0xffffc000u, 32768) == NONE && compare_call(0xffffc000u, 0xffffc000u, 32768) == NONE,
		"a comparison up to the 4 GiB is done, one past them is not");
	memcpy(big + half, big, 4096);
	check(prefix(BIG, BIG + half, THRESHOLD - 1, THRESHOLD) == 0 && prefix(BIG, BIG + half, THRESHOLD, THRESHOLD) == THRESHOLD
		&& prefix(BIG, BIG + half, 4096, 0) == 0, "the helper uses the call from the commpage's length on, and not without one");

	// the sc changes r0 and nothing else
	const uint32_t program[] = { SC_COMPARE, TRAP };
	put(PATCHED + 256, program, 2);
	darling_ppc_invalidate(PATCHED + 256, 8);
	struct emu_ppc_cpu cpu, before;
	start(&cpu, PATCHED + 256);
	for (int i = 0; i < 32; i++) {
		cpu.gpr[i] = 0x01010101u * (i + 1);
		cpu.fpr[i] = 0x4000000000000000ull + i;
	}
	cpu.gpr[3] = BIG;
	cpu.gpr[4] = BIG + half;
	cpu.gpr[5] = 4096;
	cpu.cr = 0x8c2a1357u;
	cpu.xer = 0xa0000005u;
	cpu.ctr = 0x1234;
	before = cpu;
	darling_ppc_run(&cpu, &ops);
	const uint32_t r0 = cpu.gpr[0];
	cpu.gpr[0] = before.gpr[0];
	check(r0 == 4096 && memcmp(cpu.gpr, before.gpr, sizeof(cpu.gpr)) == 0 && memcmp(cpu.fpr, before.fpr, sizeof(cpu.fpr)) == 0
		&& cpu.cr == before.cr && cpu.xer == before.xer && cpu.lr == before.lr && cpu.ctr == before.ctr,
		"a comparison changes r0 only");
	check(other_calls == 0, "the backend answers the compare call itself");
}

// A screen that runs into an inaccessible page: with the difference before it the loop ends there, else it takes the
// same fault with and without the call
static void test_compare_faults(void)
{
	uint8_t* const pages = map_at(0x3a000000u, 4 * 16384, PROT_READ | PROT_WRITE);
	uint8_t* const arena = (uint8_t*)(uintptr_t)ARENA;
	const uint32_t bad = 0x3a000000u + 2 * 16384, rowBytes = 340, height = 10, length = rowBytes * height;
	// the bytes before the missing page: it starts in the first or second row, which the word loop reads, or in a row
	// that the block call reads
	static const int clear[] = { 200, 500, 3000 };
	int differ = 0, faults = 0, cases = 0, bad_call = 0, wrong_place = 0;
	for (int where = 0; where < 2; where++) {
		for (int k = 0; k < 3; k++) {
			const uint32_t start_at = bad - clear[k], other = ARENA + 4;
			const uint32_t a = where == 0 ? start_at : other, b = where == 0 ? other : start_at;
			for (int d = -1; d < (int)length; d += d < 40 || (d > clear[k] - 60 && d < clear[k] + 40) ? 1 : 97) {
				mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
				fill(pages, 4 * 16384, 13);
				memcpy(arena + 4, (void*)(uintptr_t)start_at, length);
				if (d >= 0)
					arena[4 + d] ^= 1;
				mprotect((void*)(uintptr_t)bad, 16384, PROT_NONE);
				struct fault got[2];
				uint32_t result[2];
				for (int on = 0; on < 2; on++) {
					result[on] = next_row(a, b, rowBytes, height, on);
					got[on] = t_fault;
				}
				cases++;
				faults += got[0].seen;
				differ += got[0].seen != got[1].seen || (got[0].seen ? got[0].pc != got[1].pc
					|| got[0].address != got[1].address || got[0].kind != got[1].kind || got[0].cause != got[1].cause
					: result[0] != result[1] || result[0] != (d < 0 ? height : d / rowBytes));
				wrong_place += got[1].seen && (got[1].address != bad || got[1].pc - CODE >= 1u << 16);
				t_fault.seen = false;
				const uint32_t found = compare_call(a, b, length);
				// the 256 bytes compared at once that reach into the missing page give nothing
				const bool before = d >= 0 && d < clear[k];
				bad_call += t_fault.seen
					|| (found != (before ? (uint32_t)d : NONE) && !(before && d >= (clear[k] & ~255) && found == NONE));
			}
		}
	}
	const uint32_t start_at = bad - 3000;
	mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
	printf("  %d cases, %d of them fault\n", cases, faults);
	check(bad_call == 0, "the call never faults the guest: it gives the difference before the missing page, or nothing");
	check(differ == 0 && wrong_place == 0 && faults > 0, "a fault of either block is the guest loop's own, at the missing page");
	check(prefix(start_at, start_at, 3400, THRESHOLD) == 3400, "the block is there again");
	// a difference in the last bytes compared at once before the missing page: the loop must not read on from there
	memcpy(arena + 4, (void*)(uintptr_t)(bad - 3072), 3072);
	arena[4 + 3060] ^= 1;
	mprotect((void*)(uintptr_t)bad, 16384, PROT_NONE);
	const bool read_on = compare_call(bad - 3072, ARENA + 4, 3400) != 3060
		|| next_row(bad - 3072, ARENA + 4, 384, 9, true) != 7 || t_fault.seen;
	check(!read_on, "the loop after the call reads no further than it does without the call");
	mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
	mprotect((void*)(uintptr_t)bad, 16384, PROT_NONE);
	check(prefix(start_at, start_at, 3400, THRESHOLD) == 0 && !t_fault.seen, "the helper takes no result for no bytes");
	mprotect((void*)(uintptr_t)bad, 16384, PROT_READ | PROT_WRITE);
}

// The rows syncDirect takes from screens of each depth, against the host's own row by row comparison
static void test_different_rows(void)
{
	static const struct { uint32_t width, depth, pad; } screens[] = {
		{ 640, 1, 0 }, { 640, 8, 0 }, { 640, 16, 0 }, { 640, 32, 0 }, { 513, 1, 0 }, { 637, 8, 0 }, { 637, 16, 2 },
		{ 101, 32, 12 },
	};
	uint8_t* const now = (uint8_t*)(uintptr_t)BIG;
	uint8_t* const then = now + BIG_SIZE / 2;
	uint32_t* const rows = (uint32_t*)(uintptr_t)ARENA;
	int bad = 0, total = 0;
	srandom(2);
	for (unsigned s = 0; s < sizeof(screens) / sizeof(screens[0]); s++) {
		const uint32_t rowBytes = (screens[s].width * screens[s].depth + 7) / 8 + screens[s].pad, height = 480;
		const uint32_t size = rowBytes * height;
		for (int i = 0; i < 24; i++) {
			fill(now, size, i + s);
			memcpy(then, now, size);
			// none, a few bytes, the borders of the screen, every row
			const uint32_t changes = i % 4 == 0 ? 0 : i % 4 == 1 ? 1 + below(4) : i % 4 == 2 ? below(200) : 4000;
			for (uint32_t c = 0; c < changes; c++)
				then[below(size)] ^= 1;
			if (i % 8 == 5) {
				then[0] ^= 2;
				then[size - 1] ^= 2;
			}
			for (int on = 0; on < 2; on++) {
				set_compare_min(on ? THRESHOLD : 0);
				struct emu_ppc_cpu cpu;
				start(&cpu, fn_different_rows);
				cpu.gpr[3] = BIG;
				cpu.gpr[4] = BIG + BIG_SIZE / 2;
				cpu.gpr[5] = rowBytes;
				cpu.gpr[6] = height;
				cpu.gpr[7] = ARENA;
				darling_ppc_run(&cpu, &ops);
				uint32_t found = 0;
				for (uint32_t y = 0; y < height; y++) {
					if (memcmp(now + y * rowBytes, then + y * rowBytes, rowBytes) == 0)
						continue;
					bad += found >= cpu.gpr[3] || __builtin_bswap32(rows[found]) != y;
					found++;
				}
				bad += found != cpu.gpr[3] || t_fault.seen;
				total += found;
			}
		}
	}
	printf("  %d differing rows\n", total);
	check(bad == 0, "the rows that differ are the same with the call, without it, and row by row");
}

// Another thread takes a page of either block away while it is compared
static void test_compare_concurrent(void)
{
	uint8_t* const arena = (uint8_t*)(uintptr_t)ARENA;
	const uint32_t rowBytes = 2560, height = 409, length = rowBytes * height, a = ARENA, b = ARENA + (2u << 20);
	int bad = 0, unhit = 0;
	retried = 0;
	stray = 0;
	// the call is over in no time: the page stays away until the guest's loop has run into it
	away_us = 0;
	// the page of either block: the first rows, which the word loop reads, or rows 6 to 12, which the block call reads first
	for (int where = 0; where < 4; where++) {
		pthread_t thread;
		const unsigned long before = retried;
		toggled_page = (where & 1 ? b : a) + (where & 2 ? 16384 : 0);
		t_retry_faults = true;
		for (int i = 0; i < 200; i++) {
			fill(arena, length, i);
			memcpy(arena + (2u << 20), arena, length);
			const bool equal = i % 2 == 0;
			if (!equal)
				arena[(2u << 20) + length - 100] ^= 1;
			stop_toggling = false;
			times_away = 0;
			pthread_create(&thread, NULL, toggle, (void*)(intptr_t)PROT_NONE);
			// the word loop is at the first rows before a new thread gets going
			while (times_away == 0)
				;
			bad += next_row(a, b, rowBytes, height, true) != (equal ? height : height - 1);
			stop_toggling = true;
			pthread_join(thread, NULL);
		}
		t_retry_faults = false;
		unhit += retried == before;
	}
	away_us = 20;
	printf("  %lu guest faults while the page was away\n", retried);
	check(bad == 0 && unhit == 0 && stray == 0,
		"a page that another thread takes away does not change the comparison's result");
}

// --- the benchmark ---

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1e9 + t.tv_nsec;
}

// ns per move, the best of 5 runs of at least 20 ms
static double bench(uint32_t fn, uint32_t a, uint32_t b, uint32_t count, uint32_t on)
{
	set_native_min(on);
	unsigned long times = 100;
	double best = 1e30;
	for (int run = 0; run < 5;) {
		const double t0 = now();
		call(fn, a, b, count, times);
		const double t = now() - t0;
		if (t < 20e6) {
			times *= 4;
			continue;
		}
		best = t / times < best ? t / times : best;
		run++;
	}
	return best;
}

static void benchmark(void)
{
	static const uint32_t sizes[] = { 0, 8, 16, 32, 64, 128, 256, 512, 1024, 4096, 65536 };
	const uint32_t s = ARENA, d = ARENA + (2u << 20);
	printf("core %s; ns per move\n", getenv("DARLING_PPC_CORE") ? getenv("DARLING_PPC_CORE") : "default");
	printf("call alone (0 bytes, with the loop around it): %.1f\n", bench(fn_native_repeat, d, s, 0, 0));
	printf("%8s %10s %10s %10s %10s\n", "bytes", "ppc", "native", "ppc unal", "native unal");
	for (unsigned i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
		const uint32_t n = sizes[i];
		printf("%8u %10.1f %10.1f %10.1f %10.1f\n", n, bench(fn_repeat, s, d, n, 0), bench(fn_repeat, s, d, n, 1),
			bench(fn_repeat, s + 1, d + 2, n, 0), bench(fn_repeat, s + 1, d + 2, n, 1));
	}
}

// equal blocks, as an unchanged screen is
static void benchmark_compare(void)
{
	const uint32_t s = BIG, d = BIG + BIG_SIZE / 2;
	memcpy((void*)(uintptr_t)d, (void*)(uintptr_t)s, 2560 * 480);
	for (uint32_t rowBytes = 640; rowBytes <= 2560; rowBytes *= 4) {
		set_compare_min(0);
		const double own = bench(fn_screen_block, s, d, rowBytes, 0);
		set_compare_min(EMU_PPC_NATIVE_COMPARE_MIN_DEFAULT);
		printf("640x480 at %u bits, ns: own loop %.0f, a call per block %.0f\n", rowBytes / 80, own,
			bench(fn_screen_block, s, d, rowBytes, 0));
	}
}

// Whether the JIT runs: only it reserves a guard page after the guest's 4 GiB, and it falls back to the cached core
static bool guard_page_reserved(void)
{
	FILE* maps = fopen("/proc/self/maps", "r");
	char line[512], perms[5];
	unsigned long start = 0;
	bool reserved = false;
	while (maps != NULL && fgets(line, sizeof(line), maps) != NULL)
		reserved = reserved || (sscanf(line, "%lx-%*x %4s", &start, perms) == 2 && start == 1ul << 32
			&& strcmp(perms, "---p") == 0);
	if (maps != NULL)
		fclose(maps);
	return reserved;
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		fprintf(stderr, "usage: %s guest-object [--bench]\n", argv[0]);
		return 2;
	}
	setvbuf(stdout, NULL, _IOLBF, 0);
	map_at(COMMPAGE, 4096, PROT_READ | PROT_WRITE);
	map_at(CODE, 1 << 16, PROT_READ | PROT_WRITE | PROT_EXEC);
	map_at(STUB, 16384, PROT_READ | PROT_WRITE);
	map_at(STACK, 1 << 16, PROT_READ | PROT_WRITE);
	map_at(PATCHED, 16384, PROT_READ | PROT_WRITE | PROT_EXEC);
	map_at(ARENA, ARENA_SIZE, PROT_READ | PROT_WRITE);
	fill(map_at(BIG, BIG_SIZE, PROT_READ | PROT_WRITE), BIG_SIZE, 0);
	const uint32_t stub[] = { 0x38000000u | 252, 0x44000022u }; // li r0,252; sc 1
	put(STUB, stub, 2);
	// memory on both sides of the 4 GiB, so that only the call's check of the range stops there; the JIT needs what is
	// past them for its guard page
	const char* core = getenv("DARLING_PPC_CORE");
	const bool jit = core == NULL || strcmp(core, "jit") == 0;
	map_at(0xffffc000u, jit ? 16384 : 32768, PROT_READ | PROT_WRITE);
	load_guest(argv[1]);
	darling_ppc_invalidate(CODE, 1 << 16);
	// as mldr reports a library's text: blocks of read-only pages run without a check that their code changed
	mprotect((void*)(uintptr_t)CODE, 1 << 16, PROT_READ | PROT_EXEC);
	darling_ppc_protect(CODE, 1 << 16, PROT_READ | PROT_EXEC);
	call(STUB, 0, 0, 0, 0);
	check(guard_page_reserved() == jit, "the core that runs is the one asked for");
	if (failures != 0)
		return 1;

	if (argc > 2) {
		benchmark();
		benchmark_compare();
		return 0;
	}
	test_contract();
	test_registers();
	test_reservation();
	test_threshold();
	test_random();
	test_faults();
	test_code_pages();
	test_interrupt();
	test_concurrent();
	test_compare_contract();
	test_compare_faults();
	test_different_rows();
	test_compare_concurrent();
	return failures != 0;
}
