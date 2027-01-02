// Copyright (C) 2026 Darling contributors
//
// The 68k engine's JIT against its interpreter (libdarling-m68k.so, emu/m68k/emu_m68k_jit.h): two contexts over the same
// guest memory, one with DARLING_M68K_JIT=eager and one with 0. A case runs on one, the memory is put back, it runs on
// the other, and registers, memory, event, fault address and, through the budgets, the instruction count must agree.
//
//   m68k_jit_diff [-n COUNT] [-f NAME] sweep|blocks|directed|chain [SEED [CASE]]
//
// sweep: every opcode, COUNT passes. blocks: COUNT random programs; CASE replays one of them. directed: fixed cases.
// chain: COUNT programs of several blocks that go to each other and store into each other (m68k_jit_diff_chain.c).
// -f, with blocks only: programs of the family NAME mixed with moves and branches.
//
// An instruction family is one file, m68k_jit_diff_<family>.c, with one line in FAMILIES below and in CMakeLists.txt.
#include "m68k_jit_diff.h"
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
uint32_t base;

// one line for each family
#define FAMILIES(F) \
	F(arith) \
	F(bitfield) \
	F(bits) \
	F(branch) \
	F(extended) \
	F(flow) \
	F(logic) \
	F(move) \
	F(muldiv) \
	F(multi) \
	F(shift) \
	F(sr)

#define DECLARE(name) extern const struct family name##_family;
FAMILIES(DECLARE)
static const struct family* const families[] = {
#define ENTRY(name) &name##_family,
	FAMILIES(ENTRY)
};
#define NFAMILIES (sizeof(families) / sizeof(families[0]))

static int failures;
uint32_t page;
static uint64_t seed = 1;
static long current_case;
m68k_ctx* interp;
m68k_ctx* jit;
uint8_t pristine[GUEST_SIZE];
static uint8_t before[GUEST_SIZE], expected[GUEST_SIZE];
// a page of data outside the window that a case uses, at most 64 KiB, and what it held
uint32_t extra;
static uint8_t extra_before[0x10000], extra_expected[0x10000];
// the code's page while it is write-protected, so that no store of a random program changes it; 0 when none is
static uint32_t locked;

void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL (seed %llu case %ld): %s\n", (unsigned long long) seed, current_case, what);
		if (++failures >= 10)
			exit(1);
	}
}

static uint64_t rng_state;
uint32_t rnd(void)
{
	uint64_t z = (rng_state += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return (uint32_t) (z ^ (z >> 31));
}
void reseed(long c) { current_case = c; rng_state = (seed << 32) ^ (uint64_t) c; }

// The engine's clock. A program reaches Ticks and Time in low memory now and then, mostly through an address that it stored
// into its own code, and the two runs of a case, or two runs of this test, would not read the same time there. These
// definitions come before the C library's for the engine too; the time changes only where a case sets it.
#define CLOCK_SECONDS 1800000000u
static time_t clock_now = CLOCK_SECONDS;
int clock_gettime(clockid_t id, struct timespec* ts)
{
	(void) id;
	ts->tv_sec = clock_now;
	ts->tv_nsec = 0;
	return 0;
}
time_t time(time_t* t)
{
	if (t)
		*t = clock_now;
	return clock_now;
}

long real_seconds(void)
{
	struct timespec ts;
	if (syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts))
		exit(1);
	return ts.tv_sec;
}

uint8_t* at(uint32_t a) { return (uint8_t*) (uintptr_t) a; }
void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy(at(a), &v, 2); }
void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(at(a), &v, 4); }
uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, at(a), 4); return __builtin_bswap32(v); }
void put(uint32_t a, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(a + 2 * (uint32_t) i, words[i]);
}
static m68k_ctx* create(const char* mode, uint32_t model)
{
	if (mode)
		setenv("DARLING_M68K_JIT", mode, 1);
	else
		unsetenv("DARLING_M68K_JIT");
	m68k_ctx* ctx = m68k_create(model, LOWMEM, STUBS, NSTUBS);
	if (!ctx)
		exit(1);
	uint64_t blocks, instructions;
	if (mode && !strcmp(mode, "0"))
		check(!m68k_jit_stats(ctx, &blocks, &instructions), "with 0 there is no JIT, so nothing is compiled");
	return ctx;
}

// the blocks that the contexts of the JIT's side compiled before this one
static uint64_t blocks_before;

static uint64_t compiled_blocks(void)
{
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	return blocks;
}

void fresh(const char* mode, uint32_t bits)
{
	blocks_before += compiled_blocks();
	m68k_destroy(interp);
	m68k_destroy(jit);
	interp = create("0", M68K_MODEL_68030);
	jit = create(mode, M68K_MODEL_68030);
	m68k_set_address_bits(interp, bits);
	m68k_set_address_bits(jit, bits);
}

uint64_t compiled_instructions(void)
{
	uint64_t blocks = 0, instructions = 0;
	m68k_jit_stats(jit, &blocks, &instructions);
	return instructions;
}

uint32_t event;

static void restore(const uint8_t* mem)
{
	const uint32_t skip = locked ? locked - base : GUEST_SIZE;
	memcpy(at(base), mem, skip);
	if (locked)
		memcpy(at(locked + page), mem + skip + page, GUEST_SIZE - skip - page);
}

static void lock_code(uint32_t a)
{
	if (locked && mprotect(at(locked), page, PROT_READ | PROT_WRITE))
		exit(1);
	locked = a;
	if (a && mprotect(at(a), page, PROT_READ))
		exit(1);
}

// The master stack pointer is not in the register block: each context gets the same one before a run
static void settle(m68k_ctx* ctx)
{
	struct m68k_regs regs;
	memcpy(&regs, at(REGS), sizeof(regs));
	wr32(R_PC, STUBS + 2);
	wr16(R_SR, 0x3000);
	wr32(R_A(7), STACK - 0x800);
	// loading the registers is enough; the case may have changed the stubs
	m68k_run(ctx, REGS, 1);
	memcpy(at(REGS), &regs, sizeof(regs));
}

// The master stack pointer of ctx, read by MOVEC MSP,D0 in a spare place behind the stubs
static uint32_t master_sp(m68k_ctx* ctx)
{
	const uint32_t code = STUBS + 0x80;
	struct m68k_regs regs;
	uint8_t old[4];
	memcpy(&regs, at(REGS), sizeof(regs));
	memcpy(old, at(code), sizeof(old));
	PUT(code, 0x4E7A, 0x0803);
	wr32(R_PC, code);
	wr16(R_SR, 0x2000);
	// only the MOVEC: the case may have changed what runs after it
	m68k_run(ctx, REGS, 1);
	const uint32_t value = rd32(R_D(0));
	memcpy(at(code), old, sizeof(old));
	memcpy(at(REGS), &regs, sizeof(regs));
	return value;
}

void compare(uint32_t budget)
{
	settle(interp);
	settle(jit);
	memcpy(before, at(base), GUEST_SIZE);
	if (extra)
		memcpy(extra_before, at(extra), page);
	const uint32_t want = m68k_run(interp, REGS, budget);
	const uint32_t want_fault = M68K_EVENT_KIND(want) == M68K_EVENT_FAULT ? m68k_fault_address(interp) : 0;
	const uint32_t want_msp = master_sp(interp);
	memcpy(expected, at(base), GUEST_SIZE);
	restore(before);
	if (extra)
	{
		memcpy(extra_expected, at(extra), page);
		memcpy(at(extra), extra_before, page);
	}
	event = m68k_run(jit, REGS, budget);
	const uint32_t fault = M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? m68k_fault_address(jit) : 0;
	const uint32_t msp = master_sp(jit);
	static uint8_t got[GUEST_SIZE];
	memcpy(got, at(base), GUEST_SIZE);
	const int extra_differs = extra && memcmp(at(extra), extra_expected, page);
	if (event == want && fault == want_fault && msp == want_msp && !memcmp(got, expected, GUEST_SIZE) && !extra_differs)
		return;
	if (extra_differs)
		printf("  the page at 0x%08x differs\n", extra);
	if (msp != want_msp)
		printf("  MSP %08x/%08x\n", want_msp, msp);
	printf("budget %u: event %08x/%08x fault %08x/%08x (interpreter/JIT)\n", budget, want, event, want_fault, fault);
	int shown = 0;
	for (uint32_t i = 0; i < GUEST_SIZE && shown < 12; i += 2)
		if (memcmp(got + i, expected + i, 2))
		{
			printf("  at base+0x%05x: %02x%02x/%02x%02x\n", i, expected[i], expected[i + 1], got[i], got[i + 1]);
			shown++;
		}
	printf("  code:");
	for (uint32_t i = 0; i < 24; i += 2)
		printf(" %02x%02x", before[CODE - base + i], before[CODE - base + i + 1]);
	printf("\n");
	check(0, "the JIT and the interpreter differ");
}

static uint32_t value(void)
{
	static const uint32_t edges[] = { 0, 1, 2, 3, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x80000001u, 0xFFFF, 0x10000,
		0x10001 };
	const uint32_t r = rnd();
	return r & 1 ? edges[(r >> 1) % (sizeof(edges) / sizeof(edges[0]))] : rnd();
}

// Random registers: the address registers and the stacks point into the window. `trace` allows the T bits of SR.
void random_regs(uint32_t pc, int trace)
{
	memset(at(REGS), 0, sizeof(struct m68k_regs));
	for (int i = 0; i < 8; i++)
	{
		wr32(R_D(i), value());
		wr32(R_A(i), i < 7 ? DATA + (rnd() & 0x3FFF) : STACK - (rnd() & 0x1FE));
	}
	wr32(REGS + 72, STACK - 0x400);
	wr32(REGS + 76, rd32(R_A(7)));
	const uint32_t r = rnd();
	uint16_t sr = 0x2000 | (r & 0x071F);
	if (!(r >> 16 & 15))
		sr = r & (trace ? 0xE71F : 0x271F);
	wr16(R_SR, sr);
	wr32(R_PC, pc);
}

uint16_t word(void)
{
	const uint16_t w = (uint16_t) rnd();
	return (uint16_t) (w - 0x160) < 0xC0 || w >= 0xFF00 ? 0x1000 : w;
}

int ea_bytes(struct operand o, int size)
{
	if (o.mode < 5)
		return 0;
	if (o.mode < 7)
		return 2;
	static const int sizes[] = { 2, 4, 2, 2 };
	return o.reg < 4 ? sizes[o.reg] : o.reg == 4 ? (size == 4 ? 4 : 2) : -1;
}

int ea_words(struct operand o, int size, int index_a, uint16_t* out)
{
	const uint32_t r = rnd();
	const uint16_t small = (uint16_t) ((int) (r % 0x200) - 0x100);
	const int m = o.mode < 7 ? o.mode : 7 + o.reg;
	switch (m)
	{
		case 5: case 9: out[0] = small; return 1;
		case 6: case 10:
			if (index_a && !(r >> 16 & 7))
				out[0] = (uint16_t) (0x8000 | (r >> 9 & 7) << 12 | (small & 0xFF));
			else
				out[0] = (uint16_t) ((r >> 9 & 7) << 12 | (r >> 12 & 1) << 11 | (r >> 13 & 3) << 9 | (small & 0xFF));
			return 1;
		case 7: out[0] = (uint16_t) (0x1000 + (r & 0x3FFF)); return 1;
		case 8: out[0] = HI(DATA); out[1] = (uint16_t) (LO(DATA) + (r & 0x1FFF)); return 2;
		case 11:
			out[0] = word();
			out[1] = word();
			return size == 4 ? 2 : 1;
		default: return 0;
	}
}

int sweep_operands(const struct operand* o, int count, int size)
{
	int compiled = 1;
	uint32_t end = CODE + 2;
	for (int k = 0; k < count; k++)
	{
		uint16_t ext[2];
		const int n = ea_words(o[k], size, 1, ext);
		if (o[k].mode == 6 || (o[k].mode == 7 && o[k].reg == 3))
		{
			for (int i = 0; i < 8; i++)
				wr32(R_D(i), rnd() % 64);
			// now and then the full format, which is left to the interpreter
			if (!(rnd() % 8))
			{
				ext[0] |= 0x100;
				compiled = 0;
			}
		}
		put(end, ext, n);
		end += 2 * n;
	}
	for (uint32_t i = 0; i < 12; i += 2)
		wr16(end + i, i ? word() : ILLEGAL);
	return compiled;
}

int pointer_register(void)
{
	const uint32_t r = rnd();
	return r & 3 ? (int) (r >> 2) % 3 : (int) (r >> 2 & 7);
}

struct operand random_operand(unsigned modes)
{
	int m;
	do
		m = rnd() % 12;
	while (!(modes >> m & 1));
	struct operand o = { m < 7 ? m : 7, m < 7 ? 0 : m - 7 };
	if (m == 0 || m == 1)
		o.reg = rnd() & 7;
	else if (m < 7)
		o.reg = pointer_register();
	return o;
}

static void sweep(long passes)
{
	long ran = 0;
	for (long pass = 0; pass < passes; pass++)
		for (uint32_t op = 0; op < 0x10000; op++)
		{
			reseed(pass * 0x10000 + op);
			memcpy(at(base), pristine, GUEST_SIZE);
			random_regs(CODE, 0);
			wr16(CODE, (uint16_t) op);
			int compiled = -1;
			for (size_t f = 0; f < NFAMILIES && compiled < 0; f++)
				compiled = families[f]->sweep((uint16_t) op);
			if (compiled < 0)
				for (uint32_t i = 2; i < 24; i += 2)
					wr16(CODE + i, word());
			const uint64_t count = compiled_instructions();
			compare(1);
			if (compiled > 0)
			{
				check(compiled_instructions() == count + 1, "an opcode of the compiled set did not run in compiled code");
				ran++;
			}
			// an F-line instruction may leave the MMU on, which no load of the registers ends
			if (op >> 12 == 0xF)
				fresh("eager", 32);
		}
	printf("sweep: %ld passes, %ld cases ran compiled\n", passes, ran);
}

// the family that -f names, or NULL for all
static const char* only;

static int mixed(const struct family* f)
{
	return !only || !strcmp(f->name, only) || !strcmp(f->name, "move") || !strcmp(f->name, "branch");
}

// A family by its weight, or NULL, weight 1, for an instruction that is not compiled
static const struct family* random_family(void)
{
	unsigned total = 1;
	for (size_t f = 0; f < NFAMILIES; f++)
		if (mixed(families[f]))
			total += families[f]->weight;
	unsigned r = rnd() % total;
	for (size_t f = 0; f < NFAMILIES; f++)
		if (mixed(families[f]))
		{
			if (r < families[f]->weight)
				return families[f];
			r -= families[f]->weight;
		}
	return NULL;
}

// TRAPF without an operand word, a no-operation that stays with the interpreter: random programs enter and leave
// compiled code around it
#define FILLER 0x51FC

// A program of 1 to 32 instructions, most of them compiled ones, with branches between them and an end at stub 0
static void program(uint32_t pc)
{
	const int n = 1 + rnd() % 32;
	const struct family* of[32];
	static uint16_t words[32][8];
	uint32_t off[33];
	off[0] = 0;
	for (int i = 0; i < n; i++)
	{
		of[i] = random_family();
		int length = 1;
		if (of[i])
			length = of[i]->random(words[i]);
		else
			words[i][0] = FILLER;
		off[i + 1] = off[i] + 2 * length;
	}
	for (int i = 0; i < n; i++)
	{
		if (of[i] && of[i]->place)
			of[i]->place(words[i], i, n, off);
		put(pc + off[i], words[i], (off[i + 1] - off[i]) / 2);
	}
	END(pc + off[n]);
}

void run_all(uint32_t budget)
{
	for (int runs = 0; runs < 5000; runs++)
	{
		compare(budget);
		if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
			return;
	}
}

void start(uint32_t pc)
{
	reseed(current_case + 1);
	random_regs(pc, 0);
	wr16(R_SR, 0x2000);
}

// ADDQ.L #1,D1; BEQ.B out; ADDQ.L #2,D2; DBF D0,back; out: end
void loop_at(uint32_t pc)
{
	PUT(pc, 0x5281, 0x6706, 0x5482, 0x51C8, 0xFFF8);
	END(pc + 10);
}

// The host's address of the 16 bytes of guest code at pc, or NULL when they are not the case's memory
static const uint8_t* code_at(uint32_t pc)
{
	if (pc < M68K_LOWMEM_SIZE - 16)
		return at(LOWMEM + pc);
	if (pc - base <= GUEST_SIZE - 16 || (extra && pc - extra <= page - 16))
		return at(pc);
	return NULL;
}

// where the scout of runs_stale keeps its registers, mapped for its run only
#define SCOUT_REGS 0x00300000u

// The interpreter runs the words that it has fetched already, so a run that stores into the two words after an
// instruction says nothing about the JIT: whether this one does, one instruction at a time. All is put back. The steps
// keep their registers in a block of their own: a program may read the case's block, which a run of one instruction
// would otherwise change under it.
int runs_stale(m68k_ctx* scout, uint32_t budget)
{
	static uint8_t window[GUEST_SIZE];
	memcpy(window, at(base), GUEST_SIZE);
	if (extra)
		memcpy(extra_before, at(extra), page);
	int stale = 0;
	settle(scout);
	if (!map_at(SCOUT_REGS, page))
		exit(1);
	memcpy(at(SCOUT_REGS), at(REGS), sizeof(struct m68k_regs));
	for (uint32_t k = 0; k < budget && !stale; k++)
	{
		const uint32_t pc = rd32(SCOUT_REGS + 64);
		const uint8_t* const code = code_at(pc);
		uint8_t old[16];
		if (code)
			memcpy(old, code, sizeof(old));
		const uint32_t e = m68k_run(scout, SCOUT_REGS, 1);
		const uint32_t length = rd32(SCOUT_REGS + 64) - pc;
		stale = code && length <= 12 && memcmp(code + length, old + length, 4);
		if (M68K_EVENT_KIND(e) != M68K_EVENT_POLL)
			break;
	}
	munmap(at(SCOUT_REGS), page);
	memcpy(at(base), window, GUEST_SIZE);
	if (extra)
		memcpy(at(extra), extra_before, page);
	return stale;
}

// A random program that stores into its own code, in the window, in low memory or at 0x10000; returns the runs compared
static long self_modifying_case(void)
{
	const uint32_t places[] = { CODE, LOWMEM + 0x3000, 0x10000 };
	const int place = rnd() % 3;
	const uint32_t pc = places[place];
	long ran = 0;
	// Contexts of its own: what the register block does not carry, such as the master stack pointer and the MMU, stays
	// the same in the two that are compared, and a case replays alone. The scout's runs are no one else's.
	m68k_ctx* const others[] = { interp, jit };
	interp = create("0", M68K_MODEL_68030);
	jit = create("eager", M68K_MODEL_68030);
	m68k_ctx* const scout = create("0", M68K_MODEL_68030);
	memcpy(at(base), pristine, GUEST_SIZE);
	// mapped for this case only: the others expect a fault there
	if (!map_at(0x10000, page))
		return 0;
	for (uint32_t i = 0; i < page; i += 2)
		wr16(0x10000 + i, NOP);
	extra = 0x10000;
	program(pc);
	for (int state = 0; state < 3; state++)
	{
		random_regs(pc, 0);
		for (int i = 0; i < 8; i++)
			if (rnd() & 1)
				wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
		for (int i = 4; i < 8; i++)
			if (rnd() % 4)
				wr32(R_D(i), rnd() % 64);
		// pointers into the program: low memory's through its own addresses, and 0x10000's also from below it
		const uint32_t target = place == 1 ? 0x3000 : place == 2 && rnd() & 1 ? 0xFFF8 : pc;
		for (int i = 0; i < 3; i++)
			if (rnd() % 3)
				wr32(R_A(i), target + rnd() % (target == 0xFFF8 ? 16 : 200));
		for (int step = 0; step < 3; step++)
		{
			const uint32_t budget = rnd() & 1 ? 1 + rnd() % 8 : 1 + rnd() % 300;
			if (runs_stale(scout, budget))
				break;
			compare(budget);
			ran++;
			if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
				break;
		}
	}
	extra = 0;
	munmap(at(0x10000), page);
	m68k_destroy(scout);
	m68k_destroy(interp);
	m68k_destroy(jit);
	interp = others[0];
	jit = others[1];
	return ran;
}

static void blocks(long first, long count)
{
	long modifying = 0;
	for (long c = first; c < first + count; c++)
	{
		reseed(c);
		lock_code(0);
		// every fourth program stores into its own code; the others cannot, so that each of their runs is compared
		if (c % 4 == 3)
		{
			modifying += self_modifying_case();
			continue;
		}
		memcpy(at(base), pristine, GUEST_SIZE);
		program(CODE);
		lock_code(CODE);
		for (int state = 0; state < 3; state++)
		{
			random_regs(CODE, !(rnd() % 8));
			for (int i = 0; i < 8; i++)
				if (rnd() & 1)
					wr32(R_D(i), (rnd() & 0xFFFF0000u) | rnd() % 6);
			// the upper data registers are mostly small, to index with
			for (int i = 4; i < 8; i++)
				if (rnd() % 4)
					wr32(R_D(i), rnd() % 64);
			// now and then a pointer into low memory or at its end
			if (!(rnd() % 4))
				wr32(R_A(rnd() % 3), rnd() & 1 ? 0x1000 + (rnd() & 0x3FFF) : 0x10000 - rnd() % 8);
			// the run goes on where the budget ended it, which enters blocks in their middle
			for (int step = 0; step < 4; step++)
			{
				compare(rnd() & 1 ? 1 + rnd() % 8 : 1 + rnd() % 300);
				if (M68K_EVENT_KIND(event) != M68K_EVENT_POLL)
					break;
			}
		}
	}
	lock_code(0);
	printf("blocks: %ld runs of programs that may store into their own code\n", modifying);
	// after all these blocks, the JIT's memory has been used up many times over and still takes new ones
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(CODE);
	start(CODE);
	wr32(R_D(0), 3);
	const uint64_t count_before = compiled_instructions();
	compare(0);
	check(compiled_instructions() > count_before, "new blocks are still compiled");
	uint64_t compiled = 0, instructions = 0;
	m68k_jit_stats(jit, &compiled, &instructions);
	printf("blocks: cases %ld to %ld, %llu blocks, %llu instructions compiled\n", first, first + count - 1,
		(unsigned long long) compiled, (unsigned long long) instructions);
}

// The program or the host changes code that was compiled
static void directed_changed_code(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	// MOVEQ #1,D2; BRA.W; (skipped) ILLEGAL; MOVEQ #3,D3
	PUT(CODE, 0x7401, 0x6000, 0x0004, ILLEGAL, 0x7603);
	END(CODE + 10);
	static const struct { uint32_t off; uint16_t word; } changes[] = {
		{ 0, 0x7402 }, { 8, 0x7604 }, { 4, 0x0006 }, { 0, NOP }, { 0, 0x7405 },
	};
	for (size_t i = 0; i <= sizeof(changes) / sizeof(changes[0]); i++)
	{
		start(CODE);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() > count, "changed code is compiled again");
		if (i < sizeof(changes) / sizeof(changes[0]))
			wr16(CODE + changes[i].off, changes[i].word);
	}
}

// Fetch faults: jumps into and code up to the edge of an unmapped page
static void directed_edges(void)
{
	const uint32_t end = EDGE + page;
	const uint32_t code = end - 0x80;
	static const int32_t targets[] = { 0, 0x40, -2 };
	static const uint16_t jumps[] = { 0x6000 /* BRA.W */, 0x6600 /* BNE.W */, 0x51C8 /* DBF D0 */ };
	for (size_t j = 0; j < 3; j++)
		for (size_t t = 0; t < 3; t++)
			for (uint32_t budget = 0; budget < 4; budget++)
				for (uint32_t counter = 0; counter < 2; counter++)
				{
					memcpy(at(base), pristine, GUEST_SIZE);
					// MOVEQ #1,D1; jump; MOVEQ #2,D2
					PUT(code, 0x7201, jumps[j], (uint16_t) (end + targets[t] - (code + 4)), 0x7402);
					END(code + 8);
					wr16(end - 2, NOP);
					start(code);
					wr32(R_D(0), 0x12340000 | counter);
					const uint64_t count = compiled_instructions();
					compare(budget);
					if (!budget)
						check(compiled_instructions() == count + (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : 3),
							"the instructions before the faulting jump");
					if (budget != 1)
						check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT || (j == 2 && !counter), "the jump faulted");
				}
	// code that runs into the unmapped page, from every distance
	for (uint32_t back = 2; back <= 16; back += 2)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 16; i >= 2; i -= 2)
			wr16(end - i, 0x5281);   // ADDQ.L #1,D1
		start(end - back);
		compare(0);
		check(M68K_EVENT_KIND(event) == M68K_EVENT_FAULT, "the code ran into the unmapped page");
	}
	// a block whose page goes away after it was compiled, in a context that knows nothing of these addresses
	fresh("eager", 32);
	uint8_t* const second = at(end);
	// compiled, then gone, with a budget that the run keeps to across the dropped block
	for (int round = 0; round < 12; round++)
	{
		const int mapped = !(round & 1);
		// a new context, so that the block is compiled up to its end again and not as the fault left it
		if (mapped)
			fresh("eager", 32);
		if (mapped && mmap(second, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			!= second)
		{
			check(0, "cannot map the page after the edge");
			return;
		}
		if (!mapped)
			munmap(second, page);
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 8; i >= 2; i -= 2)
			wr16(end - i, 0x5281);
		if (mapped)
			END(end);
		start(end - 8);
		const uint32_t budget = mapped ? 0 : (uint32_t) round / 2;
		const uint64_t count = compiled_instructions();
		compare(budget);
		// compiled again as far as it can be read now, two instructions; a smaller budget leaves them
		if (!mapped)
			check(compiled_instructions() - count == (budget == 1 ? 0u : 2u), "the dropped block compiled again");
		check(M68K_EVENT_KIND(event) == (mapped ? M68K_EVENT_RETURN : budget && budget <= 2 ? M68K_EVENT_POLL
			: M68K_EVENT_FAULT), "the block's page");
	}
	// a block of which only the last word of its source lies on the page, which then goes
	fresh("eager", 32);
	for (int mapped = 1; mapped >= 0; mapped--)
	{
		if (mapped && mmap(second, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			!= second)
		{
			check(0, "cannot map the page after the edge");
			return;
		}
		if (!mapped)
			munmap(second, page);
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 10; i >= 4; i -= 2)
			wr16(end - i, 0x5281);
		// the first word of the jump out, which is not compiled, is before the page's end
		if (mapped)
			END(end - 2);
		else
			wr16(end - 2, 0x4EF0);
		start(end - 10);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() - count == (mapped ? 4u : 3u), "the last word of the source is compared");
		check(M68K_EVENT_KIND(event) == (mapped ? M68K_EVENT_RETURN : M68K_EVENT_FAULT), "the source's last page");
	}
}

// A block that a fault of its compare drops counts its visits from zero again
static void directed_dropped(void)
{
	const uint32_t end = EDGE + page;
	fresh("1", 32);
	if (!map_at(end, page))
		return;
	// The block is compiled at its sixteenth visit, and the page goes before the last run. That run compiles only the
	// instruction behind the block's first, which has had its visits by then.
	for (int run = 0; run < 17; run++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		for (uint32_t i = 8; i >= 2; i -= 2)
			wr16(end - i, 0x5281);
		if (run < 16)
			END(end);
		else
			munmap(at(end), page);
		start(end - 8);
		const uint64_t count = compiled_instructions();
		compare(0);
		if (run >= 15)
			check(compiled_instructions() - count == (run == 15 ? 4u : 1u), "a dropped block is not compiled at once");
	}
	fresh("eager", 32);
}

// Code in the block of low memory is never compiled, and a branch may go there
static void directed_lowmem(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	loop_at(LOWMEM + 0x2000);
	start(0x2000);
	wr32(R_D(0), 20);
	const uint64_t count = compiled_instructions();
	run_all(0);
	check(compiled_instructions() == count, "code in low memory is not compiled");

	uint8_t* const first = at(0x10000);
	if (mmap(first, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != first)
	{
		check(0, "cannot map the page at 0x10000");
		return;
	}
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(0x10000, 0x7201, 0x6000, 0xEFFC);   // MOVEQ #1,D1; BRA.W 0xF000
	END(LOWMEM + 0xF000);
	start(0x10000);
	compare(0);
	check(M68K_EVENT_KIND(event) == M68K_EVENT_RETURN && compiled_instructions() == count + 2,
		"a compiled branch into low memory");
	munmap(first, page);
}

static void directed_trace(void)
{
	for (int bit = 14; bit <= 15; bit++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		loop_at(CODE);
		start(CODE);
		wr16(R_SR, 0x2000 | 1u << bit);
		wr32(R_D(0), 3);
		const uint64_t count = compiled_instructions();
		compare(20);
		check(compiled_instructions() == count, "nothing is compiled while tracing");
	}
}

int map_at(uint32_t a, size_t n)
{
	const int ok = mmap(at(a), n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == at(a);
	if (!ok)
		check(0, "cannot map a page for a directed case");
	return ok;
}

uint64_t run_access(const uint16_t* words, size_t n, uint32_t a0, uint32_t a1)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	if (extra)
		memset(at(extra), 0x5A, page);
	PUT(CODE, 0x5282);                 // ADDQ.L #1,D2
	put(CODE + 2, words, n);
	PUT(CODE + 2 + 2 * (uint32_t) n, 0x5283);   // ADDQ.L #1,D3
	END(CODE + 4 + 2 * (uint32_t) n);
	start(CODE);
	wr16(R_SR, 0x2000 | (rnd() & 0x1F));
	wr32(R_A(0), a0);
	wr32(R_A(1), a1);
	const uint64_t count = compiled_instructions();
	compare(0);
	return compiled_instructions() - count;
}

void one_access(const uint16_t* words, size_t n, uint32_t a0, uint32_t a1)
{
	const uint64_t compiled = run_access(words, n, a0, a1);
	check(compiled == (M68K_EVENT_KIND(event) == M68K_EVENT_FAULT ? 1 : 3), "an access ran in compiled code");
}

// create() with what it writes to stderr in `said`
static m68k_ctx* create_reporting(const char* mode, char* said, size_t size)
{
	FILE* out = tmpfile();
	const int err = dup(2);
	if (!out || err < 0 || dup2(fileno(out), 2) < 0)
		exit(1);
	m68k_ctx* ctx = create(mode, M68K_MODEL_68030);
	fflush(stderr);
	dup2(err, 2);
	close(err);
	rewind(out);
	said[fread(said, 1, size - 1, out)] = 0;
	fclose(out);
	return ctx;
}

static void directed_switch(void)
{
	uint64_t b, i;
	m68k_ctx* off = create("0", M68K_MODEL_68030);
	check(!m68k_jit_stats(off, &b, &i), "the JIT is off with 0");
	m68k_destroy(off);
	for (uint32_t model = M68K_MODEL_68000; model <= M68K_MODEL_68040; model++)
	{
		m68k_ctx* ctx = create("eager", model);
		check(m68k_jit_stats(ctx, &b, &i) == (model >= M68K_MODEL_68020), "the models with a JIT");
		m68k_destroy(ctx);
	}
	setenv("DARLING_M68K_TRACE", "traps", 1);
	m68k_ctx* traced = create("eager", M68K_MODEL_68030);
	check(!m68k_jit_stats(traced, &b, &i), "no JIT for a traced program");
	m68k_destroy(traced);
	unsetenv("DARLING_M68K_TRACE");
	// 1, unset, empty and a wrong value: a block is compiled once it has been reached often enough; only the wrong one
	// is reported
	static const char* const on[] = { "1", NULL, "", "2" };
	for (size_t m = 0; m < 4; m++)
	{
		char said[200];
		m68k_destroy(create_reporting(on[m], said, sizeof(said)));
		check(m == 3 ? strstr(said, "DARLING_M68K_JIT=2 is not 0, 1 or eager: the default, 1, is used") != NULL : !said[0],
			"a wrong value, and only it, is reported");
		fresh(on[m], 32);
		memcpy(at(base), pristine, GUEST_SIZE);
		PUT(CODE, 0x7401);   // MOVEQ #1,D2
		END(CODE + 2);
		for (int run = 0; run < 20; run++)
		{
			start(CODE);
			compare(0);
			check((compiled_instructions() != 0) == (run >= 15), "compiled at the sixteenth visit");
		}
		fresh("eager", 32);
	}
}

// The arena starts over, and the blocks whose code it held go with it
static void directed_restart(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	// not DATA+0x100, which shares its place in the table with stub 0
	loop_at(DATA + 0x300);
	for (uint32_t i = 0; i < 3000; i++)
	{
		if (!(i % 10))
		{
			start(DATA + 0x300);
			wr32(R_D(0), 5);
			compare(0);
		}
		// a new block of 64 ADDQ.L each time
		for (uint32_t k = 0; k < 64; k++)
			wr16(CODE + 2 * k, (uint16_t) (0x5280 | (k & 7) << 9 | (i >> (k % 8) & 7)));
		END(CODE + 128);
		start(CODE);
		compare(0);
	}
}

void large_blocks(const uint16_t* words, size_t n, uint16_t vary)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	for (uint32_t i = 0; i < 1000; i++)
	{
		const uint32_t length = 64 - i % 16;
		for (uint32_t k = 0; k < length; k++)
		{
			const uint32_t pc = CODE + 2 * n * k;
			put(pc, words, n);
			wr16(pc, (uint16_t) (words[0] | ((i >> (k % 8) & 7) * (vary & -vary) & vary)));
		}
		END(CODE + 2 * n * length);
		start(CODE);
		for (int r = 0; r < 8; r++)
			wr32(R_A(r), DATA + 0x900);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(compiled_instructions() == count + length, "a large block is compiled");
	}
}

void store_into_code(uint32_t pc, const uint16_t* words, size_t n, uint32_t a0, uint32_t d0)
{
	for (uint32_t budget = 0; budget < 7; budget++)
	{
		memcpy(at(base), pristine, GUEST_SIZE);
		put(pc, words, n);
		END(pc + 2 * (uint32_t) n);
		start(pc);
		wr16(R_SR, 0x201F);
		wr32(R_D(0), d0);
		wr32(R_D(1), 0);
		wr32(R_A(0), a0);
		wr32(R_A(1), 0x4E714E71u);        // what PEA (A1) pushes: two NOPs
		wr32(R_A(7), pc + 12);
		wr32(REGS + 76, pc + 12);
		const uint64_t count = compiled_instructions();
		run_all(budget);
		// a smaller budget than the block's length leaves it to the interpreter
		check(budget || compiled_instructions() > count, "the storing block ran compiled");
	}
}

static void directed_filler(void)
{
	memcpy(at(base), pristine, GUEST_SIZE);
	PUT(CODE, FILLER);
	END(CODE + 2);
	start(CODE);
	const uint64_t count = compiled_instructions();
	compare(0);
	check(compiled_instructions() == count, "the random programs' filler is not compiled");
}

// Ticks and Time are made from the clock at each read, by the interpreter and by compiled code, and not taken from the bytes
// that an earlier read left; a write of either moves it. compare() holds the clock's state in low memory to be the same too.
static void directed_clock(void)
{
	uint32_t time_before = 0;
	for (uint32_t passed = 0; passed < 3; passed++)
	{
		clock_now = CLOCK_SECONDS + passed;
		memcpy(at(base), pristine, GUEST_SIZE);
		memset(at(LOWMEM + M68K_LM_PRIVATE), 0, M68K_LOWMEM_SIZE - M68K_LM_PRIVATE);
		// MOVE.L (Ticks).W,D1; MOVE.L (Time).W,D2; MOVE.L D3,(Ticks).W; MOVE.L D4,(Time).W; MOVE.L (Ticks).W,D5; MOVE.L (Time).W,D6
		PUT(CODE, 0x2238, M68K_LM_TICKS, 0x2438, M68K_LM_TIME, 0x21C3, M68K_LM_TICKS, 0x21C4, M68K_LM_TIME,
			0x2A38, M68K_LM_TICKS, 0x2C38, M68K_LM_TIME);
		END(CODE + 24);
		start(CODE);
		wr32(R_D(3), 0x01020304);
		wr32(R_D(4), 0x05060708);
		const uint64_t count = compiled_instructions();
		compare(0);
		check(passed || compiled_instructions() == count + 6, "the clock is read and written in compiled code");
		check(rd32(R_D(1)) == (uint32_t) ((CLOCK_SECONDS + passed) * 60ull), "Ticks follow the clock");
		check(!passed || rd32(R_D(2)) == time_before + 1, "Time follows the clock");
		time_before = rd32(R_D(2));
		check(rd32(R_D(5)) == 0x01020304 && rd32(R_D(6)) == 0x05060708, "what is written is read back");
	}
	clock_now = CLOCK_SECONDS;
}

static void directed(void)
{
	if (mmap(at(EDGE), page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != at(EDGE))
	{
		check(0, "cannot map the edge page");
		return;
	}
	current_case = 0;
	// the cases of the engine, then those of each family
	directed_changed_code();
	directed_edges();
	directed_dropped();
	directed_lowmem();
	directed_trace();
	directed_switch();
	directed_restart();
	directed_filler();
	directed_clock();
	chain_directed();
	for (size_t f = 0; f < NFAMILIES; f++)
		if (families[f]->directed)
			families[f]->directed();
}

int main(int argc, char** argv)
{
	long count = 0;
	if (argc > 2 && !strcmp(argv[1], "-n"))
	{
		count = atol(argv[2]);
		argc -= 2;
		argv += 2;
	}
	if (argc > 2 && !strcmp(argv[1], "-f"))
	{
		for (size_t f = 0; f < NFAMILIES; f++)
			if (!strcmp(argv[2], families[f]->name))
				only = families[f]->name;
		if (!only)
		{
			fprintf(stderr, "no family %s\n", argv[2]);
			return 2;
		}
		argc -= 2;
		argv += 2;
	}
	const char* mode = argc > 1 ? argv[1] : "";
	if ((strcmp(mode, "chain") && strcmp(mode, "sweep") && strcmp(mode, "blocks") && strcmp(mode, "directed"))
		|| (only && strcmp(mode, "blocks")))
	{
		fprintf(stderr, "usage: m68k_jit_diff [-n COUNT] [-f NAME] sweep|blocks|directed|chain [SEED [CASE]], -f with blocks\n");
		return 2;
	}
	if (argc > 2)
		seed = strtoull(argv[2], NULL, 0);
	setvbuf(stdout, NULL, _IOLBF, 0);
	printf("%s, seed %llu\n", mode, (unsigned long long) seed);
	page = (uint32_t) sysconf(_SC_PAGESIZE);
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && !base; i++)
		if (mmap(at(bases[i]), GUEST_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0)
			== at(bases[i]))
			base = bases[i];
	if (!base)
	{
		perror("mmap");
		return 1;
	}

	// random memory, every vector to stub 0, and the stubs
	reseed(-1);
	for (uint32_t i = 0; i < GUEST_SIZE; i += 4)
		wr32(base + i, rnd());
	for (uint32_t i = 0; i < 0x400; i += 4)
		wr32(LOWMEM + i, STUBS);
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUBS + 2 * i, ILLEGAL);

	interp = create("0", M68K_MODEL_68030);
	jit = create("eager", M68K_MODEL_68030);
	uint64_t b, i;
	if (!m68k_jit_stats(jit, &b, &i))
	{
#ifdef M68K_JIT
		printf("FAIL: the engine is built with the JIT and made none\n");
		return 1;
#else
		printf("SKIP: the engine has no JIT\n");
		return 77;
#endif
	}
	memcpy(pristine, at(base), GUEST_SIZE);

	if (!strcmp(mode, "sweep"))
		sweep(count ? count : 3);
	else if (!strcmp(mode, "blocks"))
		blocks(argc > 3 ? atol(argv[3]) : 0, argc > 3 ? 1 : count ? count : 100000);
	else if (!strcmp(mode, "chain"))
		chain_blocks(count ? count : 20000);
	else
		directed();
	check(blocks_before + compiled_blocks() > 0, "the JIT's side compiled blocks");
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
