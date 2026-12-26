// Copyright (C) 2026 Darling contributors
//
// Conformance of the 68k engine's 68000 to the instruction tests of SingleStepTests/m68000 (MIT, generated with MAME's
// microcoded 68000): each test gives the registers and the memory before and after one instruction. m68k_conform.sh fetches
// the files, which are not part of this repository.
//
// Usage: m68k_conform FILE.json.bin...
//
// Prints one line per file and a total. Not compared are the prefetch queue, the bus cycles and the time, which the engine
// does not have. Left out, and counted by reason:
// - address errors: the engine runs without them, as the 68020 and later models allow the odd accesses;
// - tests that touch the low-memory globals that the engine keeps itself (its clock and the private bytes).
// Memory that the test does not list must stay zero, which is checked after each file.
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

	const uint32_t ev = m68k_run(ctx, REGS, 1);
	const uint32_t kind = M68K_EVENT_KIND(ev);
	if (kind != M68K_EVENT_POLL && kind != M68K_EVENT_HALT)
		bad |= differs(t->name, "the event", ev, M68K_EVENT(M68K_EVENT_POLL, 0), print);
	for (int i = 0; i < 15; i++)
	{
		snprintf(what, sizeof(what), "%c%d", i < A0 ? 'D' : 'A', i & 7);
		bad |= differs(t->name, what, rd32(REGS + 4 * i), e->r[i], print);
	}
	bad |= differs(t->name, "USP", rd32(REGS + 72), e->r[USP], print);
	bad |= differs(t->name, "SSP", rd32(REGS + 76), e->r[SSP], print);
	bad |= differs(t->name, "SR", rd16(REGS + 68), e->r[SR], print);
	bad |= differs(t->name, "PC", rd32(REGS + 64), e->r[PC] - 4, print);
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
		fprintf(stderr, "usage: m68k_conform FILE.json.bin...\n");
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
