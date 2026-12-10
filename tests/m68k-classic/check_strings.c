/* SPDX-License-Identifier: GPL-3.0-only */
/* _CmpString, _RelString and _UprString on the registers of a trap, without the engine: the registers, the ,MARKS and ,CASE modifiers
   of the trap word, the results, texts longer than a Pascal string, pointers with flag bits (24-bit addressing), and the trap words
   that are not these three. The Darling functions behind them are replaced by simple ones that record how they were called. */
#include <ctype.h>

#include "classic_strings.h"
#include "classic_test.h"

static unsigned calls;
static int last_case, last_diac;

static int fold(int c, int case_sens) { return case_sens ? c : toupper(c); }

static int mock_equal(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens)
{
	unsigned i;

	calls++;
	last_case = case_sens;
	last_diac = diac_sens;
	if (a[0] != b[0])
		return 0;
	for (i = 1; i <= a[0]; i++)
		if (fold(a[i], case_sens) != fold(b[i], case_sens))
			return 0;
	return 1;
}

static int mock_rel(const uint8_t *a, const uint8_t *b, int case_sens, int diac_sens)
{
	unsigned i, n = a[0] < b[0] ? a[0] : b[0];

	calls++;
	last_case = case_sens;
	last_diac = diac_sens;
	for (i = 1; i <= n; i++)
		if (fold(a[i], case_sens) != fold(b[i], case_sens))
			return fold(a[i], case_sens) < fold(b[i], case_sens) ? -1 : 1;
	return a[0] == b[0] ? 0 : a[0] < b[0] ? -1 : 1;
}

static void mock_upper(uint8_t *s, int diac_sens)
{
	unsigned i;

	calls++;
	last_diac = diac_sens;
	for (i = 1; i <= s[0]; i++)
		s[i] = (uint8_t)toupper(s[i]);
}

static const struct classic_strings_ops ops = { mock_equal, mock_rel, mock_upper };

#define A_ADDR 0x11000u
#define B_ADDR 0x13000u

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

/* Runs the trap word on the strings a and b (lengths la and lb); returns D0, or 0x12345678 if the word is not served */
static uint32_t run(const struct classic_glue_env *e, uint16_t word, const char *a, uint32_t la, const char *b, uint32_t lb, uint32_t flags)
{
	struct classic_regs regs;

	memset(&regs, 0, sizeof regs);
	cg_set_d(&regs, 0, la << 16 | lb);
	cg_set_d(&regs, 1, 0xABCD0000u | word);
	cg_set_a(&regs, 0, A_ADDR | flags);
	cg_set_a(&regs, 1, B_ADDR | flags);
	memcpy(mem + A_ADDR, a, la);
	memcpy(mem + B_ADDR, b, lb);
	calls = 0;
	if (!classic_strings(e, &regs, word, &ops))
		return 0x12345678u;
	return cg_d(&regs, 0);
}

int main(void)
{
	struct classic_glue_env e = env(0), e24 = env(0x00FFFFFFu);
	char big_a[700], big_b[700];
	struct classic_regs regs;
	unsigned i;

	/* _CmpString: 0 for equal and 1 for different; ,MARKS is diacSens and ,CASE is caseSens */
	CHECK("equal strings give 0", run(&e, 0xA03C, "abc", 3, "abc", 3, 0) == 0);
	CHECK("different strings give 1", run(&e, 0xA03C, "abc", 3, "abd", 3, 0) == 1);
	CHECK("different lengths give 1 without a comparison", run(&e, 0xA03C, "abc", 3, "ab", 2, 0) == 1 && calls == 0);
	CHECK("empty strings are equal", run(&e, 0xA03C, "", 0, "", 0, 0) == 0);
	CHECK("no modifier: neither case nor marks count", run(&e, 0xA03C, "abc", 3, "ABC", 3, 0) == 0 && last_case == 0 && last_diac == 0);
	CHECK(",MARKS: marks count", run(&e, 0xA23C, "abc", 3, "abc", 3, 0) == 0 && last_case == 0 && last_diac == 1);
	CHECK(",CASE: case counts", run(&e, 0xA43C, "abc", 3, "ABC", 3, 0) == 1 && last_case == 1 && last_diac == 0);
	CHECK(",MARKS,CASE: both count", run(&e, 0xA63C, "abc", 3, "abc", 3, 0) == 0 && last_case == 1 && last_diac == 1);

	/* _RelString: -1, 0 or 1 as a long */
	CHECK("less", run(&e, 0xA050, "abc", 3, "abd", 3, 0) == 0xFFFFFFFFu);
	CHECK("equal", run(&e, 0xA050, "abc", 3, "abc", 3, 0) == 0);
	CHECK("greater", run(&e, 0xA050, "abd", 3, "abc", 3, 0) == 1);
	CHECK("a prefix is less", run(&e, 0xA050, "ab", 2, "abc", 3, 0) == 0xFFFFFFFFu && run(&e, 0xA050, "abc", 3, "ab", 2, 0) == 1);
	CHECK("RelString: modifiers", run(&e, 0xA650, "abc", 3, "abc", 3, 0) == 0 && last_case == 1 && last_diac == 1
		&& run(&e, 0xA250, "a", 1, "a", 1, 0) == 0 && last_case == 0 && last_diac == 1
		&& run(&e, 0xA450, "a", 1, "a", 1, 0) == 0 && last_case == 1 && last_diac == 0);
	CHECK("the lengths are in the high and low words of D0", run(&e, 0xA050, "abcdef", 3, "abcxyz", 3, 0) == 0);

	/* long texts go through in pieces of 255 bytes */
	memset(big_a, 'k', sizeof big_a);
	memset(big_b, 'k', sizeof big_b);
	CHECK("700 equal bytes: equal, in 3 pieces", run(&e, 0xA03C, big_a, 700, big_b, 700, 0) == 0 && calls == 3);
	big_b[600] = 'z';
	CHECK("a difference in the third piece", run(&e, 0xA03C, big_a, 700, big_b, 700, 0) == 1);
	CHECK("RelString orders by the first difference, whatever the piece", run(&e, 0xA050, big_a, 700, big_b, 700, 0) == 0xFFFFFFFFu
		&& run(&e, 0xA050, big_b, 700, big_a, 700, 0) == 1);
	CHECK("a long text that starts the other is less", run(&e, 0xA050, big_a, 300, big_a, 700, 0) == 0xFFFFFFFFu);

	/* _UprString: A0 the text, D0 the length; the marks are removed with ,MARKS only */
	for (i = 0; i < 700; i++)
		big_a[i] = (char)('a' + i % 26);
	memcpy(mem + A_ADDR, big_a, 700);
	memset(&regs, 0, sizeof regs);
	cg_set_d(&regs, 0, 0x5A5A0000u | 700u);
	cg_set_a(&regs, 0, A_ADDR);
	calls = 0;
	CHECK("UprString converts 700 bytes in place, in 3 pieces", classic_strings(&e, &regs, 0xA054, &ops) == 1 && calls == 3
		&& mem[A_ADDR] == 'A' && mem[A_ADDR + 699] == (uint8_t)('A' + 699 % 26) && cg_a(&regs, 0) == A_ADDR);
	CHECK("UprString without a modifier: diacSens TRUE", last_diac == 1);
	cg_set_d(&regs, 0, 3u);
	CHECK("UprString ,MARKS: diacSens FALSE", classic_strings(&e, &regs, 0xA254, &ops) == 1 && last_diac == 0);
	cg_set_d(&regs, 0, 0u);
	mem[A_ADDR] = 'q';
	CHECK("UprString of no bytes changes nothing", classic_strings(&e, &regs, 0xA054, &ops) == 1 && mem[A_ADDR] == 'q');

	/* 24-bit addressing: the flag bits of the pointers' high bytes are not part of the address */
	CHECK("flagged pointers (24-bit)", run(&e24, 0xA03C, "abc", 3, "ABC", 3, 0x80000000u) == 0 && run(&e24, 0xA050, "b", 1, "a", 1, 0x40000000u) == 1);

	/* any other trap word is not served and changes nothing */
	{
		static const uint16_t other[] = { 0xA03D, 0xA03B, 0xA051, 0xA055, 0xA9F0, 0xA146, 0x703C, 0x0000 };

		for (i = 0; i < sizeof other / sizeof other[0]; i++) {
			memset(&regs, 0, sizeof regs);
			cg_set_d(&regs, 0, 0x00030003u);
			cg_set_a(&regs, 0, A_ADDR);
			cg_set_a(&regs, 1, B_ADDR);
			calls = 0;
			CHECK("another trap word is refused", classic_strings(&e, &regs, other[i], &ops) == 0 && cg_d(&regs, 0) == 0x00030003u && calls == 0);
		}
	}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	else
		printf("PASS: %d checks\n", checks);
	return failures != 0;
}
