/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* _LongMul on the stack of a trap, without the engine (classic_toolutil.h): the product of two signed longs as a signed 64-bit number, high long
   first, for the edge values of 32-bit multiplication; the stack is popped by 12 bytes and the return address becomes the pc; a NIL result address
   stores nothing; the flag bits of a 24-bit pointer are ignored; any other trap word is not served. The expected products are computed by hand
   (Inside Macintosh: More Macintosh Toolbox, Toolbox Utilities, "LongMul"). */
#include <string.h>

#include "classic_toolutil.h"
#include "classic_test.h"

#define SP_ADDR 0x11000u
#define RESULT_ADDR 0x13000u
#define RET_ADDR 0x1234u

static uint8_t mem[0x20000];

static struct classic_glue_env env(uint32_t mask)
{
	struct classic_glue_env e;

	memset(&e, 0, sizeof e);
	e.base = mem;
	e.lowmem = 0x1000u;
	e.addr_mask = mask;
	return e;
}

/* Pushes the call, serves it and returns the 8 result bytes in out; returns the status of classic_toolutil */
static int run(const struct classic_glue_env *e, int32_t a, int32_t b, uint32_t result_ptr, uint8_t out[8], struct classic_regs *regs)
{
	int served;

	memset(regs, 0, sizeof *regs);
	memset(mem + RESULT_ADDR, 0xEE, 8);
	classic_put32(mem + SP_ADDR, RET_ADDR);
	classic_put32(mem + SP_ADDR + 4, result_ptr);
	classic_put32(mem + SP_ADDR + 8, (uint32_t)b);
	classic_put32(mem + SP_ADDR + 12, (uint32_t)a);
	cg_set_a(regs, 7, SP_ADDR);
	served = classic_toolutil(e, regs, 0xA867);
	memcpy(out, mem + RESULT_ADDR, 8);
	return served;
}

int main(void)
{
	struct classic_glue_env e = env(0), e24 = env(0x00FFFFFFu);
	struct classic_regs regs;
	uint8_t out[8];
	unsigned i;
	static const struct { int32_t a, b; uint32_t hi, lo; } cases[] = {
		{ 0, 0, 0, 0 }, { 1, 1, 0, 1 }, { 3, 7, 0, 21 }, { -1, 1, 0xFFFFFFFFu, 0xFFFFFFFFu }, { -1, -1, 0, 1 },
		{ 65536, 65536, 1, 0 }, { 0x7FFFFFFF, 0x7FFFFFFF, 0x3FFFFFFFu, 0x00000001u },
		{ INT32_MIN, INT32_MIN, 0x40000000u, 0 }, { INT32_MIN, 1, 0xFFFFFFFFu, 0x80000000u }, { INT32_MIN, -1, 0, 0x80000000u },
		{ INT32_MAX, INT32_MIN, 0xC0000000u, 0x80000000u }, { 100000, -100000, 0xFFFFFFFDu, 0xABF41C00u }, { 123456789, 987654321, 0x01B13114u, 0xFBFF5385u },
	};

	for (i = 0; i < sizeof cases / sizeof cases[0]; i++) {
		char name[64];

		snprintf(name, sizeof name, "LongMul(%d, %d)", (int)cases[i].a, (int)cases[i].b);
		CHECK(name, run(&e, cases[i].a, cases[i].b, RESULT_ADDR, out, &regs) == 1 && classic_get32(out) == cases[i].hi && classic_get32(out + 4) == cases[i].lo);
	}
	run(&e, 5, 6, RESULT_ADDR, out, &regs);
	CHECK("the trap returns to the caller and pops its 12 bytes", cg_a(&regs, 7) == SP_ADDR + 4 + 12 && classic_get32((uint8_t *)&regs.pc) == RET_ADDR);
	CHECK("a NIL result address stores nothing and still pops", run(&e, 5, 6, 0, out, &regs) == 1 && classic_get32(out) == 0xEEEEEEEEu
		&& cg_a(&regs, 7) == SP_ADDR + 16);
	CHECK("24-bit addressing: the flag byte of the result pointer is ignored", run(&e24, 1000, 1000, 0xA0000000u | RESULT_ADDR, out, &regs) == 1
		&& classic_get32(out) == 0 && classic_get32(out + 4) == 1000000);
	memset(&regs, 0, sizeof regs);
	cg_set_a(&regs, 7, SP_ADDR);
	CHECK("another trap word is not served and leaves the registers", classic_toolutil(&e, &regs, 0xA868) == 0 && cg_a(&regs, 7) == SP_ADDR);
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
