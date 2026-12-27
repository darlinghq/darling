// Copyright (C) 2026 Darling contributors
//
// Conformance of the 68k engine's 68000 to the instruction tests of SingleStepTests/m68000 (MIT, generated with MAME's
// microcoded 68000): each test gives the registers and the memory before and after one instruction. m68k_conform.sh fetches
// the files, which are not part of this repository.
//
// Usage: m68k_conform FILE.json.bin...
//        m68k_conform --self-check    what the runner expects of the PC, on instructions of its own (also done before any file)
//
// Prints one line per file and a total. Not compared are the prefetch queue, the bus cycles and the time, which the engine
// does not have. Left out, and counted by reason:
// - address errors: the engine runs without them, as the 68020 and later models allow the odd accesses;
// - tests that touch the memory that the engine keeps itself (the clock and the private bytes in low memory, the stub word).
// After each file, the rest of the 16 MiB must be zero. That finds a stray write unless a later test of the file lists the
// same address; writes to the engine's own memory or above 16 MiB are not looked for.
//
// Env: M68K_CONFORM_SHOW  how many differing tests to print in full per file (default 3)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emu_m68k.h"
#include "m68k_test_window.h"

#ifndef M68K_TEST_WINDOW
#error "this test needs all of the 68000's 16 MiB, so it always runs in a window"
#endif

#define MEMORY 0x01000000u              // the 68000's address space
#define LOWMEM MEMORY                   // the block that stands for the guest's first 64 KiB
#define REGS (MEMORY + 0x20000u)
#define STUBS 0x00FFF000u               // below 16 MiB, as the engine wants it for a 68000
#define NSTUBS 1u

enum { D0 = 0, A0 = 8, USP = 15, SSP = 16, SR = 17, PC = 18, NREGS = 19, MAX_RAM = 128 };
struct state { uint32_t r[NREGS], prefetch[2], nram; struct { uint32_t at; uint16_t v; } ram[MAX_RAM]; };
struct test { char name[128]; struct state before, after; int address_error; };

static const uint8_t *in, *end;
static const char* file;

static void malformed(const char* what)
{
	printf("FAIL: %s: malformed file: %s\n", file, what);
	exit(2);
}

static uint32_t take(int bytes)
{
	uint32_t v = 0;
	if (end - in < bytes)
		malformed("it ends early");
	memcpy(&v, in, bytes);   // the files are little-endian, as the hosts are
	in += bytes;
	return v;
}

static void magic(uint32_t want)
{
	take(4);   // the length of the block
	if (take(4) != want)
		malformed("a block has another magic number");
}

static void take_state(struct state* s)
{
	magic(0x01234567u);
	for (int i = 0; i < NREGS; i++)
		s->r[i] = take(4);
	s->prefetch[0] = take(4);
	s->prefetch[1] = take(4);
	s->nram = take(4);
	if (s->nram > MAX_RAM)
		malformed("too many memory words");
	for (uint32_t i = 0; i < s->nram; i++)
	{
		s->ram[i].at = take(4);
		s->ram[i].v = (uint16_t) take(2);
		if (s->ram[i].at >= MEMORY || (s->ram[i].at & 1))
			malformed("a memory word is at a bad address");
	}
}

static void take_test(struct test* t)
{
	magic(0xABC12367u);
	magic(0x89ABCDEFu);
	const uint32_t n = take(4);
	if ((uint32_t) (end - in) < n)
		malformed("a name ends early");
	snprintf(t->name, sizeof(t->name), "%.*s", (int) n, (const char*) in);
	in += n;
	take_state(&t->before);
	take_state(&t->after);
	magic(0x456789ABu);
	take(4);
	t->address_error = 0;
	for (uint32_t i = take(4); i > 0; i--)
	{
		const uint32_t kind = take(1);
		take(4);
		if (kind > 5)
			malformed("an unknown bus cycle");
		if (kind != 0)
			for (int k = 0; k < 5; k++)
				take(4);
		t->address_error |= kind == 4 || kind == 5;
	}
}

// The guest's first 64 KiB are the block of low-memory globals
static void* at(uint32_t a) { return G(a < M68K_LOWMEM_SIZE ? LOWMEM + a : a); }
static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, at(a), 2); return __builtin_bswap16(v); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, at(a), 4); return __builtin_bswap32(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(at(a), &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(at(a), &v, 4); }

static int in_range(uint32_t a, uint32_t from, uint32_t size) { return a + 2 > from && a < from + size; }

// Whether a word at a is one that the engine keeps itself
static int engines_own(uint32_t a)
{
	return in_range(a, M68K_LM_TICKS, 4) || in_range(a, M68K_LM_TIME, 4) || in_range(a, M68K_LM_PRIVATE, 0x100)
		|| in_range(a, STUBS, 2 * NSTUBS);
}

static int touches_engines_own(const struct test* t)
{
	for (int i = 0; i < 2; i++)
		if (engines_own((t->before.r[PC] - 4 + 2 * i) & (MEMORY - 1)))
			return 1;
	for (uint32_t i = 0; i < t->before.nram; i++)
		if (engines_own(t->before.ram[i].at))
			return 1;
	for (uint32_t i = 0; i < t->after.nram; i++)
		if (engines_own(t->after.ram[i].at))
			return 1;
	return 0;
}

static void clear(const struct state* s)
{
	for (uint32_t i = 0; i < s->nram; i++)
		wr16(s->ram[i].at, 0);
	wr16((s->r[PC] - 4) & (MEMORY - 1), 0);
	wr16((s->r[PC] - 2) & (MEMORY - 1), 0);
}

static int differs(const char* name, const char* what, uint32_t got, uint32_t want, int print)
{
	if (got == want)
		return 0;
	if (print)
		printf("  %s: %s is %08x, not %08x\n", name, what, got, want);
	return 1;
}

// Whether the test's instruction stops the CPU: STOP in supervisor mode. In user mode it takes the privilege exception instead.
// This is read from the test, not from the engine, whose result must not choose what is expected of it.
static int stops(const struct test* t)
{
	return t->before.prefetch[0] == 0x4E72 && (t->before.r[SR] & 0x2000);
}

// The address of the next instruction after a test. The PC of the files is the address of the next prefetch, 4 further on.
// Only a stopped CPU has not filled its prefetch queue again, and its PC is the next instruction already: so it is in each of
// the 1230 tests that stop, which have no bus cycle and leave the queue as it was.
static uint32_t next_instruction(const struct test* t)
{
	return stops(t) ? t->after.r[PC] : t->after.r[PC] - 4;
}

// Runs one test; returns whether anything came out different
static int run_test(m68k_ctx* ctx, const struct test* t, int print)
{
	const struct state *b = &t->before, *e = &t->after;
	int bad = 0;
	char what[24];

	// pc is the address of the next prefetch, 4 after the instruction, whose first two words are the prefetch queue
	wr16((b->r[PC] - 4) & (MEMORY - 1), (uint16_t) b->prefetch[0]);
	wr16((b->r[PC] - 2) & (MEMORY - 1), (uint16_t) b->prefetch[1]);
	for (uint32_t i = 0; i < b->nram; i++)
		wr16(b->ram[i].at, b->ram[i].v);
	memset(G(REGS), 0, sizeof(struct m68k_regs));
	for (int i = 0; i < 15; i++)
		wr32(REGS + 4 * i, b->r[i]);
	wr32(REGS + 60, b->r[b->r[SR] & 0x2000 ? SSP : USP]);
	wr32(REGS + 64, b->r[PC] - 4);
	wr16(REGS + 68, (uint16_t) b->r[SR]);
	wr32(REGS + 72, b->r[USP]);
	wr32(REGS + 76, b->r[SSP]);

	// The engine reports a stopped CPU when it is about to run the next instruction. If T was set before the STOP, a trace
	// exception is due there, which the files do not show, so nothing is asked about that.
	const int halts = stops(t) && !(b->r[SR] & 0x8000);
	const uint32_t ev = m68k_run(ctx, REGS, halts ? 2 : 1);
	bad |= differs(t->name, "the event", ev, halts ? M68K_EVENT(M68K_EVENT_HALT, 1) : M68K_EVENT(M68K_EVENT_POLL, 0), print);
	for (int i = 0; i < 15; i++)
	{
		snprintf(what, sizeof(what), "%c%d", i < A0 ? 'D' : 'A', i & 7);
		bad |= differs(t->name, what, rd32(REGS + 4 * i), e->r[i], print);
	}
	bad |= differs(t->name, "A7", rd32(REGS + 60), e->r[e->r[SR] & 0x2000 ? SSP : USP], print);
	bad |= differs(t->name, "USP", rd32(REGS + 72), e->r[USP], print);
	bad |= differs(t->name, "SSP", rd32(REGS + 76), e->r[SSP], print);
	bad |= differs(t->name, "SR", rd16(REGS + 68), e->r[SR], print);
	bad |= differs(t->name, "PC", rd32(REGS + 64), next_instruction(t), print);
	for (uint32_t i = 0; i < e->nram; i++)
	{
		snprintf(what, sizeof(what), "(%06x)", e->ram[i].at);
		bad |= differs(t->name, what, rd16(e->ram[i].at), e->ram[i].v, print);
	}
	clear(b);
	clear(e);
	return bad;
}

// Everything the tests of a file did not list must still be zero. Returns the number of words that are not, and clears them.
static unsigned stray(void)
{
	unsigned n = 0;
	for (uint32_t a = 0; a < MEMORY; a += 2)
	{
		if (a >= M68K_LOWMEM_SIZE && (a & 7) == 0 && *(const uint64_t*) G(a) == 0)
		{
			a += 6;
			continue;
		}
		if (engines_own(a) || rd16(a) == 0)
			continue;
		if (n++ == 0)
			printf("  (%06x) is %04x, which no test of the file lists\n", a, rd16(a));
		wr16(a, 0);
	}
	return n;
}

// The PC is taken as it is for a CPU that ends stopped and for nothing else: each instruction passes with the PC that the files
// would have for it, and fails with the PC of the other rule, which is 4 off. Returns the number of failures.
static int self_check(m68k_ctx* ctx)
{
	enum { AT = 0x20000, HANDLER = 0x24000, USER = 0x28000, SUPER = 0x30000 };
	static const struct { const char* name; uint16_t op, operand, sr, sr_after; uint32_t pc; int other, traps; } cases[] = {
		{ "STOP in supervisor mode", 0x4E72, 0x2700, 0x2000, 0x2700, AT + 4, 4, 0 },
		{ "STOP that leaves supervisor mode", 0x4E72, 0x0000, 0x2000, 0x0000, AT + 4, 4, 0 },
		{ "STOP with T set before", 0x4E72, 0x2700, 0xA000, 0x2700, AT + 4, 4, 0 },
		{ "STOP that sets T", 0x4E72, 0xA700, 0x2000, 0xA700, AT + 4, 4, 0 },
		{ "STOP in user mode", 0x4E72, 0x2700, 0x0000, 0x2000, HANDLER + 4, -4, 1 },
		{ "NOP in supervisor mode", 0x4E71, 0x4E71, 0x2000, 0x2000, AT + 2 + 4, -4, 0 },
		{ "NOP before a STOP", 0x4E71, 0x4E72, 0x2000, 0x2000, AT + 2 + 4, -4, 0 },
		{ "MOVE to SR", 0x46FC, 0x2700, 0x2000, 0x2700, AT + 4 + 4, -4, 0 },
	};
	int bad = 0;

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		struct test t = { .before = { .prefetch = { cases[i].op, cases[i].operand } } };
		struct state *b = &t.before, *e = &t.after;
		snprintf(t.name, sizeof(t.name), "%s", cases[i].name);
		b->r[USP] = USER;
		b->r[SSP] = SUPER;
		b->r[SR] = cases[i].sr;
		b->r[PC] = AT + 4;
		if (cases[i].traps)   // the vector of the privilege exception, and its frame
		{
			b->nram = 2;
			b->ram[0].at = 0x20; b->ram[0].v = HANDLER >> 16;
			b->ram[1].at = 0x22; b->ram[1].v = HANDLER & 0xFFFF;
		}
		*e = *b;
		e->r[SR] = cases[i].sr_after;
		e->r[PC] = cases[i].pc;
		if (cases[i].traps)
		{
			e->r[SSP] = SUPER - 6;
			e->nram = 5;
			e->ram[2].at = SUPER - 6; e->ram[2].v = cases[i].sr;
			e->ram[3].at = SUPER - 4; e->ram[3].v = AT >> 16;
			e->ram[4].at = SUPER - 2; e->ram[4].v = AT & 0xFFFF;
		}
		if (run_test(ctx, &t, 1))
		{
			printf("FAIL: self-check: %s\n", cases[i].name);
			bad++;
		}
		e->r[PC] += (uint32_t) cases[i].other;
		if (!run_test(ctx, &t, 0))
		{
			printf("FAIL: self-check: %s passes with a PC that is %d off\n", cases[i].name, cases[i].other);
			bad++;
		}
	}
	return bad;
}

static uint8_t* load(const char* path, size_t* size)
{
	FILE* f = fopen(path, "rb");
	uint8_t* bytes = NULL;
	long n = -1;
	if (f && fseek(f, 0, SEEK_END) == 0 && (n = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0)
		bytes = malloc((size_t) n);
	if (!bytes || fread(bytes, 1, (size_t) n, f) != (size_t) n)
	{
		printf("FAIL: cannot read %s\n", path);
		exit(2);
	}
	fclose(f);
	*size = (size_t) n;
	return bytes;
}

int main(int argc, char** argv)
{
	static const uint32_t bases[] = { M68K_LOWMEM_SIZE };
	static struct test t;
	unsigned long ran = 0, failed = 0, odd = 0, own = 0;
	const unsigned long show = getenv("M68K_CONFORM_SHOW") ? strtoul(getenv("M68K_CONFORM_SHOW"), NULL, 10) : 3;

	if (argc < 2)
	{
		fprintf(stderr, "usage: m68k_conform FILE.json.bin... | --self-check\n");
		return 2;
	}
	if (!map_guest(bases, 1, REGS + 0x10000u - M68K_LOWMEM_SIZE))
		return 2;
	wr16(STUBS, 0x4AFC);
	m68k_ctx* ctx = CREATE(M68K_MODEL_68000, LOWMEM, STUBS, NSTUBS);
	if (!ctx)
	{
		printf("FAIL: m68k_create\n");
		return 2;
	}
	if (self_check(ctx))
		return 1;
	if (strcmp(argv[1], "--self-check") == 0)
	{
		m68k_destroy(ctx);
		printf("PASS: self-check\n");
		return 0;
	}
	for (int i = 1; i < argc; i++)
	{
		size_t size;
		uint8_t* const bytes = load(argv[i], &size);
		const char* slash = strrchr(argv[i], '/');
		unsigned long f_ran = 0, f_failed = 0, f_odd = 0, f_own = 0;

		file = slash ? slash + 1 : argv[i];
		in = bytes;
		end = bytes + size;
		if (take(4) != 0x1A3F5D71u)
			malformed("it is no test file");
		for (uint32_t n = take(4); n > 0; n--)
		{
			take_test(&t);
			if (t.address_error)
				f_odd++;
			else if (touches_engines_own(&t))
				f_own++;
			else
			{
				f_ran++;
				f_failed += (unsigned long) run_test(ctx, &t, f_failed < show);
			}
		}
		if (in != end)
			malformed("bytes after the last test");
		if (f_ran + f_odd + f_own == 0)
			malformed("it has no tests");
		const unsigned words = stray();
		printf("%s %.*s: %lu ran, %lu differ, %lu address errors and %lu of the engine's own memory left out%s\n",
			f_failed || words ? "FAIL" : "ok", (int) (strstr(file, ".json") ? strstr(file, ".json") - file : (long) strlen(file)),
			file, f_ran, f_failed, f_odd, f_own, words ? ", stray writes" : "");
		ran += f_ran;
		failed += f_failed + (words != 0);
		odd += f_odd;
		own += f_own;
		free(bytes);
	}
	m68k_destroy(ctx);
	printf("%s: %d files, %lu tests ran, %lu differ, %lu address errors and %lu of the engine's own memory left out\n",
		failed || !ran ? "FAIL" : "PASS", argc - 1, ran, failed, odd, own);
	return failed || !ran;
}
