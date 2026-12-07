// Copyright (C) 2026 Darling contributors
//
// Host-side test of the 68k engine (libdarling-m68k.so, emu/m68k/emu_m68k.h): hand-encoded 68k code runs in a guest
// memory at fixed low addresses, and ends at ILLEGAL words of the stub page, which come back as events; the registers
// are a big-endian block in guest memory; the addresses below 0x10000 are the block of low-memory globals, never the
// host's page 0; the engine's memory is above 4 GiB.
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>
#include "emu_m68k.h"

// The guest memory is 2 MiB below 16 MiB, so that the 68000's 24-bit addresses reach all of it. Where exactly is the first
// of these that the process has free.
#define GUEST_SIZE 0x200000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS_A (base + 0x10000u)
#define REGS_B (base + 0x10100u)
#define STUBS (base + 0x11000u)
#define NSTUBS 16u
#define CODE (base + 0x20000u)
#define CODE_B (base + 0x21000u)
#define HANDLER (base + 0x22000u)
#define VBR_TABLE (base + 0x23000u)
#define DATA (base + 0x40000u)
#define STACK_A (base + 0x80000u)
#define STACK_B (base + 0x70000u)
// another stub page, with nothing mapped after it
#define STUBS_END (base + 0x100000u)
#define STUB(n) (STUBS + 2 * (n))

static int failures;
static uint32_t page;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, (void*) (uintptr_t) a, 2); return __builtin_bswap16(v); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, (void*) (uintptr_t) a, 4); return __builtin_bswap32(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy((void*) (uintptr_t) a, &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy((void*) (uintptr_t) a, &v, 4); }

static void put(uint32_t at, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(at + 2 * (uint32_t) i, words[i]);
}
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(at, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))

#define ILLEGAL 0x4AFC
#define NOP 0x4E71
#define RTS 0x4E75
// JMP (abs).L and JSR (abs).L
#define JMPL 0x4EF9
#define JSRL 0x4EB9

// the registers of a block, by name
static uint32_t d(uint32_t regs, int n) { return rd32(regs + 4 * n); }
static uint32_t a(uint32_t regs, int n) { return rd32(regs + 32 + 4 * n); }
static uint32_t pc(uint32_t regs) { return rd32(regs + 64); }
static uint16_t sr(uint32_t regs) { return rd16(regs + 68); }
static uint32_t usp(uint32_t regs) { return rd32(regs + 72); }
static uint32_t ssp(uint32_t regs) { return rd32(regs + 76); }
static uint32_t vbr(uint32_t regs) { return rd32(regs + 80); }

// A fresh block: supervisor mode, running from `at` with the stack `sp`, whose top is a return address to stub 0
// (the end of a nested run) unless `ret` is 0.
static void regs_init(uint32_t regs, uint32_t at, uint32_t sp, int ret)
{
	memset((void*) (uintptr_t) regs, 0, sizeof(struct m68k_regs));
	if (ret)
	{
		sp -= 4;
		wr32(sp, STUB(0));
	}
	wr32(regs + 32 + 4 * 7, sp);
	wr32(regs + 64, at);
	wr16(regs + 68, 0x2000);
	wr32(regs + 76, sp);
}

static void* map(uint32_t at, size_t size)
{
	return mmap((void*) (uintptr_t) at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
		-1, 0);
}

static void stubs_init(void)
{
	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUB(i), ILLEGAL);
}

static m68k_ctx* create(uint32_t model)
{
	m68k_ctx* ctx = m68k_create(model, LOWMEM, STUBS, NSTUBS);
	check(ctx != NULL, "m68k_create");
	return ctx;
}

// ILLEGAL outside the stubs takes the guest's vector 4 (at 0x10, with VBR 0) to a handler that sets D5 and ends the run
static void test_vector_4(uint32_t model, uint32_t frame)
{
	m68k_ctx* ctx = create(model);
	if (!ctx)
		return;
	wr32(LOWMEM + 0x10, HANDLER);
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #-1,D5; JMP stub 0
	PUT(CODE, ILLEGAL);
	regs_init(REGS_A, CODE, STACK_A, 0);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "ILLEGAL outside the stubs: the guest's handler ran and ended the run");
	check(d(REGS_A, 5) == 0xFFFFFFFFu, "ILLEGAL outside the stubs: D5 set by the handler");
	check(a(REGS_A, 7) == STACK_A - frame, "the exception frame has the size of the model");
	check(rd16(STACK_A - frame) == 0x2000 && rd32(STACK_A - frame + 2) == CODE,
		"the frame holds SR and the address of the ILLEGAL instruction");
	m68k_destroy(ctx);
}

int main(void)
{
	page = (uint32_t) sysconf(_SC_PAGESIZE);
	// Something else holds the first 4 MiB the engine would use above 4 GiB, after the guard page: its blocks go elsewhere
	// above the guard page. This has to be first, before the engine allocates anything.
	const uint64_t taken = (1ull << 32) + 65536;
	int skipped = 0;
	if (mmap((void*) taken, 4 << 20, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*) taken)
	{
		printf("SKIP: cannot map the range above 4 GiB where the engine's blocks go\n");
		skipped = 1;
	}
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && !base; i++)
		if (map(bases[i], GUEST_SIZE) == (void*) (uintptr_t) bases[i])
			base = bases[i];
	check(base != 0, "mapping the guest memory");
	if (failures)
		return 1;
	stubs_init();

	// the engine's own memory is above 4 GiB, Moira's tables included
	m68k_ctx* ctx = create(M68K_MODEL_68030);
	if (!ctx)
		return 1;
	check((uintptr_t) ctx >= (1ull << 32), "the context is above 4 GiB");
	check(m68k_alloc_count() >= 2, "Moira allocated through the engine's operator new");
	check(skipped || m68k_alloc_lowest() >= taken + (4 << 20), "no block of the engine is in the range that something else holds");
	check(m68k_alloc_lowest() >= (1ull << 32) + 65536, "every allocation of the engine is above 4 GiB, and the first 64 KiB there are left alone");

	// unknown models and bad addresses fail
	check(m68k_create(6, LOWMEM, STUBS, NSTUBS) == NULL, "an unknown model fails");
	check(m68k_create(0xFFFFFFFFu, LOWMEM, STUBS, NSTUBS) == NULL, "another unknown model fails");
	check(m68k_create(M68K_MODEL_68030, 0x1000, STUBS, NSTUBS) == NULL, "low memory below 0x10000 fails");
	check(m68k_create(M68K_MODEL_68030, LOWMEM + 2, STUBS, NSTUBS) == NULL, "unaligned low memory fails");
	check(m68k_create(M68K_MODEL_68030, LOWMEM, STUBS + 1, NSTUBS) == NULL, "an odd stub page fails");
	check(m68k_create(M68K_MODEL_68030, LOWMEM, STUBS, 0) == NULL, "an empty stub page fails");
	check(m68k_create(M68K_MODEL_68030, LOWMEM, 0xFFFFFFFEu, 2) == NULL, "a stub page past 4 GiB fails");
	check(m68k_create(M68K_MODEL_68030, 0xFFFF8000u, STUBS, NSTUBS) == NULL, "low memory that ends past 4 GiB fails");
	check(m68k_create(M68K_MODEL_68000, LOWMEM, 0x01000000u, NSTUBS) == NULL, "a stub page above 16 MiB fails on a 68000");
	check(m68k_create(M68K_MODEL_68010, LOWMEM, 0x00FFFFFEu, 2) == NULL, "a stub page across 16 MiB fails on a 68010");

	// the reset sequence does not read the guest's vector 1 (here a pc that is not mapped)
	wr32(LOWMEM + 4, 0x50000000u);
	m68k_ctx* reset_ctx = create(M68K_MODEL_68030);
	m68k_destroy(reset_ctx);
	wr32(LOWMEM + 4, 0);

	uint64_t allocs = m68k_alloc_count();

	// MOVEQ, ADD, BSR, RTS; the final RTS pops the address of stub 0
	PUT(CODE, 0x7005, 0x7207, 0x6104, RTS, NOP, 0xD081, RTS);   // MOVEQ #5,D0; MOVEQ #7,D1; BSR.S +4; RTS; NOP; ADD.L D1,D0; RTS
	regs_init(REGS_A, CODE, STACK_A, 1);
	uint32_t ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "RTS to stub 0 is RETURN");
	check(d(REGS_A, 0) == 12 && d(REGS_A, 1) == 7, "MOVEQ, BSR, ADD, RTS");
	check(a(REGS_A, 7) == STACK_A && pc(REGS_A) == STUB(0) + 2, "the stack is popped; pc is after the stub");
	check(sr(REGS_A) == 0x2000, "the CPU ran in supervisor mode");
	check(m68k_alloc_count() == allocs, "a run allocates nothing");

	// an ILLEGAL of stub 5 is NATIVE(5), at its own pc; the caller serves it and resumes
	PUT(CODE, 0x7001, JSRL, HI(STUB(5)), LO(STUB(5)), 0x5280, RTS);   // MOVEQ #1,D0; JSR stub 5; ADDQ.L #1,D0; RTS
	regs_init(REGS_A, CODE, STACK_A, 1);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_NATIVE, 5), "ILLEGAL of stub 5 is NATIVE(5)");
	check(pc(REGS_A) == STUB(5) + 2 && d(REGS_A, 0) == 1, "NATIVE: pc after the stub, registers as they were");
	check(rd32(a(REGS_A, 7)) == CODE + 8, "NATIVE: the return address is on the stack");

	// a nested run with another block, while the first one waits: it must neither disturb nor depend on the first
	uint8_t before[sizeof(struct m68k_regs)];
	memcpy(before, (void*) (uintptr_t) REGS_A, sizeof(before));
	PUT(CODE_B, 0x7009, RTS);   // MOVEQ #9,D0; RTS
	regs_init(REGS_B, CODE_B, STACK_B, 1);
	ev = m68k_run(ctx, REGS_B, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_B, 0) == 9, "the second block ran to its RETURN");
	check(memcmp(before, (void*) (uintptr_t) REGS_A, sizeof(before)) == 0, "the second run left the first block intact");
	wr32(REGS_A + 64, rd32(a(REGS_A, 7)));   // the caller returns from its native routine
	wr32(REGS_A + 32 + 4 * 7, a(REGS_A, 7) + 4);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 2, "the first block resumed after the second one");
	check(a(REGS_A, 7) == STACK_A, "the resumed run popped its stack");

	// the stub page is exactly nstubs words: the last stub is native, the word after it is a plain ILLEGAL
	PUT(CODE, JMPL, HI(STUB(NSTUBS - 1)), LO(STUB(NSTUBS - 1)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, NSTUBS - 1), "the last stub is native");
	wr32(LOWMEM + 0x10, HANDLER);
	PUT(HANDLER, 0x7AFF, JMPL, HI(STUB(0)), LO(STUB(0)));
	wr16(STUB(NSTUBS), ILLEGAL);
	PUT(CODE, JMPL, HI(STUB(NSTUBS)), LO(STUB(NSTUBS)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu,
		"an ILLEGAL after the stub page takes vector 4");
	wr16(STUB(NSTUBS), 0);

	// the last stub of a page that has nothing mapped after it. Fetching the instruction reads the word after it, which
	// is the last word of the page here; nothing is fetched beyond it, as the engine sends the CPU on at address 0.
	const uint32_t end_stubs = page / 2 - 1;
	m68k_ctx* end_ctx = m68k_create(M68K_MODEL_68030, LOWMEM, STUBS_END, end_stubs);
	check(end_ctx != NULL, "a stub page that ends one word before the end of the host page");
	if (end_ctx)
	{
		for (uint32_t i = 0; i < page / 2; i++)
			wr16(STUBS_END + 2 * i, ILLEGAL);
		check(mprotect((void*) (uintptr_t) (STUBS_END + page), page, PROT_NONE) == 0, "unmapping the page after the stubs");
		PUT(CODE, JMPL, HI(STUBS_END + 2 * (end_stubs - 1)), LO(STUBS_END + 2 * (end_stubs - 1)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		check(m68k_run(end_ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, end_stubs - 1), "the last stub of the page is native");
		check(pc(REGS_A) == STUBS_END + 2 * end_stubs, "its pc is the word after it");
		m68k_destroy(end_ctx);
		mprotect((void*) (uintptr_t) (STUBS_END + page), page, PROT_READ | PROT_WRITE);
	}

	// the low-memory block: a write to 0x16A lands in it, byte for byte big-endian, and page 0 of the host stays unmapped
	unsigned char vec;
	errno = 0;
	check(mincore((void*) 0, 4096, &vec) == -1 && errno == ENOMEM, "host page 0 is unmapped");
	memset((void*) (uintptr_t) LOWMEM, 0, M68K_LOWMEM_SIZE);
	PUT(CODE, 0x21FC, 0x1234, 0x5678, 0x016A,    // MOVE.L #$12345678,($016A).W
		0x2438, 0x016A,                          // MOVE.L ($016A).W,D2
		0x11FC, 0x00AB, 0x0173,                  // MOVE.B #$AB,($0173).W
		JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	const uint8_t* low = (const uint8_t*) (uintptr_t) LOWMEM;
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "the low-memory program ended");
	check(low[0x16A] == 0x12 && low[0x16B] == 0x34 && low[0x16C] == 0x56 && low[0x16D] == 0x78,
		"a write to 0x16A lands in the block, big-endian");
	check(low[0x173] == 0xAB, "a byte write lands in the block");
	check(d(REGS_A, 2) == 0x12345678, "a read from 0x16A comes back from the block");
	errno = 0;
	check(mincore((void*) 0, 4096, &vec) == -1 && errno == ENOMEM, "host page 0 is still unmapped");

	// reads: 0x1000 of the block, address 0 and the guest's memory above, all big-endian
	memcpy((void*) (uintptr_t) (LOWMEM + 0x1000), "\xDE\xAD\xBE\xEF", 4);
	memcpy((void*) (uintptr_t) LOWMEM, "\xA0\xB0\xC0\xD0", 4);
	memcpy((void*) (uintptr_t) DATA, "\x01\x02\x03\x04", 4);
	PUT(CODE, 0x2038, 0x1000,                                 // MOVE.L ($1000).W,D0
		0x2239, 0x0000, 0x0000,                               // MOVE.L ($00000000).L,D1
		0x2439, HI(DATA), LO(DATA),                           // MOVE.L (DATA).L,D2
		0x23FC, 0x0A0B, 0x0C0D, HI(DATA + 8), LO(DATA + 8),   // MOVE.L #$0A0B0C0D,(DATA+8).L
		JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	m68k_run(ctx, REGS_A, 0);
	check(d(REGS_A, 0) == 0xDEADBEEFu, "0x1000 reads back big-endian");
	check(d(REGS_A, 1) == 0xA0B0C0D0u, "address 0 is the first word of the block");
	check(d(REGS_A, 2) == 0x01020304u, "the guest's memory reads big-endian");
	check(memcmp((void*) (uintptr_t) (DATA + 8), "\x0A\x0B\x0C\x0D", 4) == 0, "the guest's memory writes big-endian");

	// the 68030 and its 68882: FADD.X on registers the block loaded, and an FMOVE.L of an immediate. A 68882 sets FPIAR
	// only when an exception is enabled in FPCR, so the second run, with FPCR 0, leaves what the block loaded.
	static const uint8_t three[12] = { 0x40, 0x00, 0, 0, 0xC0, 0, 0, 0, 0, 0, 0, 0 };   // 3.0
	static const uint8_t four[12] = { 0x40, 0x01, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0 };    // 4.0
	static const uint8_t seven[12] = { 0x40, 0x01, 0, 0, 0xE0, 0, 0, 0, 0, 0, 0, 0 };
	static const uint8_t one[12] = { 0x3F, 0xFF, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0 };
	for (int with_exceptions = 1; with_exceptions >= 0; with_exceptions--)
	{
		PUT(CODE, 0xF23C, 0x4100, 0x0000, 0x0001,            // FMOVE.L #1,FP2
			0xF200, 0x0422,                                  // FADD.X FP1,FP0
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		memcpy((void*) (uintptr_t) (REGS_A + 84), three, 12);
		memcpy((void*) (uintptr_t) (REGS_A + 96), four, 12);
		// fpcr: INEX2 enabled, or not; double precision, round to zero. fpsr: two accrued exception bits
		wr32(REGS_A + 180, with_exceptions ? 0x290 : 0x90);
		wr32(REGS_A + 184, 0x48);
		wr32(REGS_A + 188, 0xDEAD0000u);
		m68k_run(ctx, REGS_A, 0);
		check(memcmp((void*) (uintptr_t) (REGS_A + 84), seven, 12) == 0, "FADD.X FP1,FP0: 3.0 + 4.0 is 7.0 in the block");
		check(memcmp((void*) (uintptr_t) (REGS_A + 96), four, 12) == 0, "FP1 comes back unchanged");
		check(memcmp((void*) (uintptr_t) (REGS_A + 108), one, 12) == 0, "FMOVE.L #1,FP2: 1.0 in the block");
		check(rd32(REGS_A + 180) == (with_exceptions ? 0x290u : 0x90u), "FPCR goes through the block");
		check(rd32(REGS_A + 184) == 0x48, "FPSR goes through the block");
		check(rd32(REGS_A + 188) == (with_exceptions ? CODE + 8 : 0xDEAD0000u),
			"FPIAR is the address of the last FPU instruction with an exception enabled, else what was loaded");
	}

	// supervisor mode: MOVE to SR, and MOVEC to VBR which moves the vector table
	wr32(VBR_TABLE + 0x10, HANDLER);
	PUT(CODE, 0x46FC, 0x2700,                                // MOVE #$2700,SR
		0x203C, HI(VBR_TABLE), LO(VBR_TABLE),                // MOVE.L #VBR_TABLE,D0
		0x4E7B, 0x0801,                                      // MOVEC D0,VBR
		ILLEGAL);
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu, "ILLEGAL took the vector of the new VBR");
	check(vbr(REGS_A) == VBR_TABLE, "VBR comes back in the block");
	check((sr(REGS_A) & 0xFF00) == 0x2700, "MOVE to SR in supervisor mode: the mask is 7");

	// the stack pointers: a7 is the one in use, the other comes from usp or ssp
	PUT(CODE, JMPL, HI(STUB(0)), LO(STUB(0)));
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr32(REGS_A + 72, 0x00C60000u);   // usp
	wr32(REGS_A + 76, 0x00C61000u);   // ssp, overridden by a7 in supervisor mode
	m68k_run(ctx, REGS_A, 0);
	check(a(REGS_A, 7) == STACK_A && ssp(REGS_A) == STACK_A && usp(REGS_A) == 0x00C60000u,
		"supervisor mode: a7 is ssp, usp as loaded");
	regs_init(REGS_A, CODE, STACK_A, 0);
	wr16(REGS_A + 68, 0x0000);
	wr32(REGS_A + 72, 0x00C60000u);
	wr32(REGS_A + 76, 0x00C61000u);
	PUT(CODE, 0x4E72, 0x2000);   // STOP #$2000: this is a user-mode program, so it faults first
	wr32(LOWMEM + 0x20, HANDLER);   // vector 8, the privilege violation
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 5) == 0xFFFFFFFFu, "STOP in user mode is the guest's privilege violation");
	check(ssp(REGS_A) == 0x00C61000u - 8 && usp(REGS_A) == STACK_A, "user mode: a7 was usp; the exception used ssp");

	// a budget ends the run with POLL after that many instructions; STOP is a HALT event
	PUT(CODE, NOP, NOP, NOP, NOP, NOP, NOP, NOP, NOP, 0x4E72, 0x2000);   // NOP x8; STOP #$2000
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 3);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && pc(REGS_A) == CODE + 6, "a budget of 3: POLL after 3 instructions");
	ev = m68k_run(ctx, REGS_A, 5);
	check(ev == M68K_EVENT(M68K_EVENT_POLL, 0) && pc(REGS_A) == CODE + 16, "the next 5 instructions");
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_HALT, 1) && pc(REGS_A) == CODE + 20, "STOP is HALT(1)");
	PUT(CODE_B, 0x7009, JMPL, HI(STUB(0)), LO(STUB(0)));
	wr32(REGS_A + 64, CODE_B);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 9, "new registers end a STOP");

	// wrap around 4 GiB: the access at 0xFFFFFFFF goes on at 0, in the low-memory block, and never to the host's 4 GiB
	if (map(-page, page) == (void*) (uintptr_t) -page)
	{
		memset((void*) (uintptr_t) LOWMEM, 0, 4);
		PUT(CODE, 0x33FC, 0xABCD, 0xFFFF, 0xFFFF,            // MOVE.W #$ABCD,($FFFFFFFF).L
			0x3639, 0xFFFF, 0xFFFF,                          // MOVE.W ($FFFFFFFF).L,D3
			0x23FC, 0x1122, 0x3344, 0xFFFF, 0xFFFE,          // MOVE.L #$11223344,($FFFFFFFE).L
			0x2839, 0xFFFF, 0xFFFE,                          // MOVE.L ($FFFFFFFE).L,D4
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		ev = m68k_run(ctx, REGS_A, 0);
		check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0), "the program at the top of memory ended");
		check(((uint8_t*) 0xFFFFFFFEu)[0] == 0x11 && ((uint8_t*) 0xFFFFFFFEu)[1] == 0x22, "the bytes before the wrap are the guest's");
		check(low[0] == 0x33 && low[1] == 0x44, "the bytes after the wrap are the first of the block");
		check((d(REGS_A, 3) & 0xFFFF) == 0xABCD, "a word read at 0xFFFFFFFF: its high byte from the top, its low byte from 0");
		check(d(REGS_A, 4) == 0x11223344u, "a long word read at 0xFFFFFFFE");
		munmap((void*) (uintptr_t) -page, page);
	}
	else
	{
		printf("SKIP: cannot map the top page of the address space\n");
		skipped = 1;
	}

	// an access across the end of the block: the bytes below 0x10000 are the block's, the others the guest memory's
	if (map(0x10000, page) == (void*) 0x10000)
	{
		memcpy((void*) (uintptr_t) (LOWMEM + 0xFFFE), "\x11\x22", 2);
		memcpy((void*) 0x10000, "\x33\x44", 2);
		PUT(CODE, 0x2039, 0x0000, 0xFFFE,                    // MOVE.L ($0000FFFE).L,D0
			0x23FC, 0xAABB, 0xCCDD, 0x0000, 0xFFFE,          // MOVE.L #$AABBCCDD,($0000FFFE).L
			0x3239, 0x0000, 0xFFFF,                          // MOVE.W ($0000FFFF).L,D1
			0x7400, 0x343C, 0x5566,                          // MOVEQ #0,D2; MOVE.W #$5566,D2
			0x33C2, 0x0000, 0xFFFF,                          // MOVE.W D2,($0000FFFF).L
			JMPL, HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		m68k_run(ctx, REGS_A, 0);
		check(d(REGS_A, 0) == 0x11223344u, "a long word read across 0x10000");
		check(d(REGS_A, 1) == 0xBBCC, "an odd word read across 0x10000");
		check(low[0xFFFE] == 0xAA && low[0xFFFF] == 0x55 && ((uint8_t*) 0x10000)[0] == 0x66 && ((uint8_t*) 0x10000)[1] == 0xDD,
			"long word and odd word writes across 0x10000");
		munmap((void*) 0x10000, page);
	}
	else
	{
		printf("SKIP: cannot map 0x10000 (vm.mmap_min_addr)\n");
		skipped = 1;
	}

	// a trace exception that is pending when a run ends at a stub belongs to that run: the next block does not take it
	wr32(LOWMEM + 0x24, HANDLER);   // vector 9, to the handler that sets D5
	regs_init(REGS_A, STUB(3), STACK_A, 0);
	wr16(REGS_A + 68, 0xA000);      // supervisor, T1
	check(m68k_run(ctx, REGS_A, 0) == M68K_EVENT(M68K_EVENT_NATIVE, 3), "a traced run ends at a stub");
	PUT(CODE, 0x7001, JMPL, HI(STUB(0)), LO(STUB(0)));   // MOVEQ #1,D0; JMP stub 0
	regs_init(REGS_A, CODE, STACK_A, 0);
	ev = m68k_run(ctx, REGS_A, 0);
	check(ev == M68K_EVENT(M68K_EVENT_RETURN, 0) && d(REGS_A, 0) == 1 && d(REGS_A, 5) == 0,
		"the next block does not take the pending trace exception");

	m68k_destroy(ctx);

	// a 68000 reaches its stubs through 24-bit addresses: the high byte of a dirty address is ignored
	m68k_ctx* m000 = create(M68K_MODEL_68000);
	if (m000)
	{
		PUT(CODE, JMPL, 0x8000 | HI(STUB(0)), LO(STUB(0)));
		regs_init(REGS_A, CODE, STACK_A, 0);
		check(m68k_run(m000, REGS_A, 0) == M68K_EVENT(M68K_EVENT_RETURN, 0), "a 68000 jump to a dirty stub address is RETURN");
		m68k_destroy(m000);
	}

	// the exception frame of each model, and the same program on all of them
	test_vector_4(M68K_MODEL_68000, 6);
	test_vector_4(M68K_MODEL_68010, 8);
	test_vector_4(M68K_MODEL_68020, 8);
	test_vector_4(M68K_MODEL_68030, 8);
	test_vector_4(M68K_MODEL_68LC040, 8);
	test_vector_4(M68K_MODEL_68040, 8);

	if (failures)
		printf("%d checks failed\n", failures);
	return failures ? 1 : skipped ? 77 : 0;
}
