/* SPDX-License-Identifier: GPL-3.0-only */
/* End-to-end SANE Pack4 (_FP68K, 0xA9EB) through the Classic 68k trap dispatcher (classic_dispatch.s). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "classic_engine_test.h"
#include "classic_internal.h"

#define FP68K 0xA9EB
#define ELEMS68K 0xA9EC
#define DECSTR68K 0xA9EE
#define APP(e) (REGS(e) + 0x1000u)
#define PATCH(e) (REGS(e) + 0x1200u)
#define DATA_A(e) (REGS(e) + 0x2000u)

static uint32_t find_stub(const struct classic_image *img, uint32_t trap)
{
	const uint32_t addr = classic_get32(classic_image_at(img, CLASSIC_TOOLBOX_TABLE + 4u * (trap & 0x3FFu), 4));
	return (addr - img->native_base) / 2u;
}

static void put_x80(struct eng *e, uint32_t addr, uint16_t se, uint64_t man)
{
	wr16(e, addr, se);
	wr32(e, addr + 2u, (uint32_t)(man >> 32));
	wr32(e, addr + 6u, (uint32_t)man);
}

static void check_x80(struct eng *e, uint32_t addr, uint16_t se, uint64_t man, const char *what)
{
	CHECK(what, rd16(e, addr) == se && rd32(e, addr + 2u) == (uint32_t)(man >> 32)
		&& rd32(e, addr + 6u) == (uint32_t)man);
}

static int setup_model(struct eng *e, enum classic_model model, uint32_t *stub_out)
{
	static struct fx x;
	struct classic_host h = { &e->host, real_map, real_warn };
	struct classic_error err;

	memset(e, 0, sizeof *e);
	e->host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &e->img, &err) != CLASSIC_OK) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	if (!eng_create(e, model))
		return 0;
	*stub_out = find_stub(&e->img, FP68K);
	CHECK("Pack4 stub bound in engine", m68k_set_stub(e->ctx, *stub_out, M68K_STUB_PACK4) == 1);
	CHECK("Pack5 stub bound in engine", m68k_set_stub(e->ctx, find_stub(&e->img, ELEMS68K), M68K_STUB_PACK5) == 1);
	CHECK("Pack7 stub bound in engine", m68k_set_stub(e->ctx, find_stub(&e->img, DECSTR68K), M68K_STUB_PACK7) == 1);
	/* the stub that a halt handler returns to: exception vector 0's (stub 1), which nothing takes */
	CHECK("halt-return stub bound in engine", m68k_set_stub(e->ctx, 1u, M68K_STUB_SANE_HALT) == 1);
	return 1;
}

static void test_model(enum classic_model model)
{
	struct eng e;
	uint32_t pack4_stub = 0;

	if (!setup_model(&e, model, &pack4_stub)) {
		eng_release(&e);
		return;
	}

	const uint32_t a = DATA_A(&e);       // 2.0 -> becomes 2 + 3 = 5, then 5 rem 3 = -1
	const uint32_t b = DATA_A(&e) + 16u; // 3.0
	const uint32_t qnan = DATA_A(&e) + 32u;
	put_x80(&e, a, 0x4000u, 0x8000000000000000ULL);
	put_x80(&e, b, 0x4000u, 0xC000000000000000ULL);
	put_x80(&e, qnan, 0x7FFFu, 0x4001000000000000ULL);

	// Single m68k_run: FADD (a += b -> 5), FCMP (a > b -> BGT sets D2=1),
	// FREM (a rem b -> -1, D0.W=2 -> MOVE.W D0,D3), FCMP (a vs qnan -> BVS sets D4=1), RTS.
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e),
		0x4879, HI(b), LO(b), 0x4879, HI(a), LO(a), 0x3F3C, 0x0000u, FP68K, // FADDX b, a
		0x4879, HI(b), LO(b), 0x4879, HI(a), LO(a), 0x3F3C, 0x0008u, FP68K, // FCMPX b, a (5 > 3)
		0x6E04, 0x7400, 0x6002, 0x7401,                                      // BGT.S +4; MOVEQ #0,D2; BRA.S +2; MOVEQ #1,D2
		0x4879, HI(b), LO(b), 0x4879, HI(a), LO(a), 0x3F3C, 0x000Cu, FP68K, // FREMX b, a
		0x3600,                                                              // MOVE.W D0, D3
		0x4879, HI(qnan), LO(qnan), 0x4879, HI(a), LO(a), 0x3F3C, 0x0008u, FP68K, // FCMPX qnan, a
		0x6904, 0x7800, 0x6002, 0x7801,                                      // BVS.S +4; MOVEQ #0,D4; BRA.S +2; MOVEQ #1,D4
		0x4E75);                                                             // RTS
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("68k program with _FP68K runs to RETURN without leaving engine", returned(&e));
	check_x80(&e, a, 0xBFFFu, 0x8000000000000000ULL, "_FP68K FADD + FREM result == -1");
	CHECK("_FP68K FCMP sets BGT and BVS properly", reg32(&e, R_D(2)) == 1u && reg32(&e, R_D(4)) == 1u);
	CHECK("_FP68K FREM sets D0.W == 2", (reg32(&e, R_D(3)) & 0xFFFFu) == 2u);
	CHECK("_FP68K leaves stack balanced", reg32(&e, R_A(7)) == e.img.a7);

	// Head patch on 0xA9EB increments CELL(0) and chains to original Pack4 stub
	const uint32_t tb_slot = CLASSIC_TOOLBOX_TABLE + 4u * (FP68K & 0x3FFu);
	const uint32_t orig = rd32(&e, tb_slot);
	wr32(&e, tb_slot, PATCH(&e));
	PUT(&e, PATCH(&e), 0x52B9, HI(CELL(&e, 0)), LO(CELL(&e, 0)), 0x4EF9, HI(orig), LO(orig)); // ADDQ.L #1,CELL(0); JMP orig
	put_x80(&e, a, 0x4001u, 0x8000000000000000ULL); // 4.0
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(a), LO(a), 0x3F3C, 0x0012u, FP68K, 0x4E75); // FSQRTX a; RTS
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("head patch chains to engine-native Pack4 FSQRT", returned(&e) && rd32(&e, CELL(&e, 0)) == 1u);
	check_x80(&e, a, 0x4000u, 0x8000000000000000ULL, "sqrt(4.0) == 2.0");
	wr32(&e, tb_slot, orig);

	// Fault on bad src pointer through classic_dispatch.s rolls back SP/PC and leaves dst/env untouched
	// the 68000 and 68010 have a 24-bit address bus, so the engine drops the top byte of a guest address for them: a pointer that
	// is unmapped there has to lie within 24 bits
	const uint32_t bad = model == CLASSIC_MODEL_68000 || model == CLASSIC_MODEL_68010 ? 0x00F00000u : 0x50000000u;
	put_x80(&e, a, 0x3FFFu, 0x8000000000000000ULL); // 1.0
	wr16(&e, 0x0A4Au, 0x2000u);
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(bad), LO(bad), 0x4879, HI(a), LO(a), 0x3F3C, 0x0000u, FP68K, 0x4E75);
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("fault inside _FP68K rolls back PC/SP and keeps dst/env",
		e.event == M68K_EVENT(M68K_EVENT_FAULT, 2) && m68k_fault_address(e.ctx) == bad
		&& reg32(&e, R_PC) == e.img.native_base + 2u * pack4_stub
		&& reg32(&e, R_A(7)) == e.init_a[7] - 14u && rd16(&e, 0x0A4Au) == 0x2000u);
	check_x80(&e, a, 0x3FFFu, 0x8000000000000000ULL, "_FP68K fault leaves dst unchanged");

	// An unassigned selector (0x001D) falls through to M68K_EVENT_NATIVE(pack4_stub)
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(a), LO(a), 0x3F3C, 0x001Du, FP68K, 0x4E75);
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("an unassigned Pack4 opword stops with M68K_EVENT_NATIVE(pack4_stub)",
		e.event == M68K_EVENT(M68K_EVENT_NATIVE, pack4_stub)
		&& !strcmp(e.img.stubs[pack4_stub].name, "Pack4"));

	// Elems68K (_Pack5) and DecStr68K (_Pack7) through the same dispatcher: FEXP2X 3 == 8, then FDEC2X and FDEC2STR on a decimal record
	const uint32_t dec = DATA_A(&e) + 64u;
	const uint32_t form = DATA_A(&e) + 96u;
	const uint32_t str = DATA_A(&e) + 128u;
	put_x80(&e, a, 0x4000u, 0xC000000000000000ULL);
	wr16(&e, 0x0A4Au, 0);
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(a), LO(a), 0x3F3C, 0x000Au, ELEMS68K, 0x4E75);
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("68k program with _Pack5 runs to RETURN", returned(&e) && reg32(&e, R_A(7)) == e.img.a7);
	check_x80(&e, a, 0x4002u, 0x8000000000000000ULL, "_Pack5 FEXP2X: 2^3 == 8");

	// the decimal record 314e-2 (sgn, exp, length 3, "314") formatted with a floating decform of 5 digits
	wr32(&e, dec, 0x00000000u);
	wr16(&e, dec + 2u, (uint16_t)-2);
	wr32(&e, dec + 4u, 0x03333134u); /* length 3, '3', '1', '4' */
	wr32(&e, form, 0x00000005u);     /* style 0 (floating) in the high byte of its word, 5 digits */
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(form), LO(form), 0x4879, HI(dec), LO(dec), 0x4879, HI(str), LO(str), 0x3F3C, 0x0003u, DECSTR68K, 0x4E75);
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("68k program with _Pack7 runs to RETURN", returned(&e) && reg32(&e, R_A(7)) == e.img.a7);
	CHECK("_Pack7 FDEC2STR: 314e-2 in floating style, 5 digits == \" 3.1400e+0\"", eng_rd16(&e, str) == 0x0A20u && eng_rd16(&e, str + 2u) == 0x332Eu
		&& eng_rd16(&e, str + 4u) == 0x3134u && eng_rd16(&e, str + 6u) == 0x3030u && eng_rd16(&e, str + 8u) == 0x652Bu && (eng_rd16(&e, str + 10u) >> 8) == 0x30u);

	// A halt through a handler in the application: FDIV 1 / 0 with the divide-by-zero halt enabled and a halt vector. The result of the
	// operation is delivered, the handler runs once, and the call returns to the instruction after the trap
	const uint32_t zero = DATA_A(&e) + 160u;
	const uint32_t hv = 0x0A4Cu;
	const uint32_t handler = PATCH(&e) + 0x100u;
	put_x80(&e, a, 0x3FFFu, 0x8000000000000000ULL);
	put_x80(&e, zero, 0x0000u, 0);
	wr32(&e, CELL(&e, 1), 0);
	/* ADDQ.L #1,CELL(1); MOVE.L (SP)+,A0; ADDA.W #18,SP; JMP (A0) */
	PUT(&e, handler, 0x52B9, HI(CELL(&e, 1)), LO(CELL(&e, 1)), 0x205F, 0xDEFC, 0x0012, 0x4ED0);
	wr32(&e, hv, handler);
	wr16(&e, 0x0A4Au, 0x0008u);
	eng_start(&e, APP(&e), 0);
	PUT(&e, APP(&e), 0x4879, HI(zero), LO(zero), 0x4879, HI(a), LO(a), 0x3F3C, 0x0006u, FP68K, 0x4E75); // FDIVX zero, a
	e.event = m68k_run(e.ctx, REGS(&e), 100000);
	CHECK("a halt handler runs once and the call returns", returned(&e) && rd32(&e, CELL(&e, 1)) == 1u && reg32(&e, R_A(7)) == e.img.a7);
	check_x80(&e, a, 0x7FFFu, 0x0000000000000000ULL, "the result of a halted FDIV is delivered: +Inf");
	CHECK("the divide-by-zero flag is set with its halt", eng_rd16(&e, 0x0A4Au) == 0x0808u);
	wr32(&e, hv, 0);
	wr16(&e, 0x0A4Au, 0);

	eng_release(&e);
}

int main(void)
{
	test_model(CLASSIC_MODEL_68000);
	test_model(CLASSIC_MODEL_68030);
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
