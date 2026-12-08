/* SPDX-License-Identifier: GPL-3.0-only */
/* The Trap Manager's address calls on the trap tables of a built image, without the engine: every D0 value for each of the
   six trap words, what is not one of them, and bit 10 without bit 9. The engine runs them as 68k code in check_dispatch.c. */
#include "classic_be.h"
#include "classic_test.h"
#include "classic_trapaddr.h"

static uint32_t os_tag(uint32_t n) { return 0x10000000u | n; }
static uint32_t tb_tag(uint32_t n) { return 0x20000000u | n; }

static uint8_t *os_slot(struct classic_image *img, uint32_t n) { return classic_image_at(img, CLASSIC_OS_TABLE + 4 * n, 4); }
static uint8_t *tb_slot(struct classic_image *img, uint32_t n) { return classic_image_at(img, CLASSIC_TOOLBOX_TABLE + 4 * n, 4); }

static void tag(struct classic_image *img)
{
	uint32_t n;

	for (n = 0; n < CLASSIC_OS_SLOTS; n++)
		classic_put32(os_slot(img, n), os_tag(n));
	for (n = 0; n < CLASSIC_TOOLBOX_SLOTS; n++)
		classic_put32(tb_slot(img, n), tb_tag(n));
}

/* True when every entry of both tables still holds its tag. */
static int untouched(struct classic_image *img)
{
	uint32_t n;

	for (n = 0; n < CLASSIC_OS_SLOTS; n++)
		if (classic_get32(os_slot(img, n)) != os_tag(n))
			return 0;
	for (n = 0; n < CLASSIC_TOOLBOX_SLOTS; n++)
		if (classic_get32(tb_slot(img, n)) != tb_tag(n))
			return 0;
	return 1;
}

/* The entry a get of (word, d0) must return, by the rules of IM-TM p. 8-26 and 8-33. */
static uint32_t expected(uint16_t word, uint32_t d0)
{
	uint32_t n;

	if (word & 0x200 && word & 0x400)
		return tb_tag(d0 & 0x3FF);
	if (word & 0x200)
		return os_tag(d0 & 0xFF);
	n = d0 & 0x1FF;
	return n <= 0x4F || n == 0x54 || n == 0x57 ? os_tag(n) : tb_tag(n);
}

int main(void)
{
	static struct fx x;
	struct classic_image img, empty;
	struct classic_error err;
	static const uint16_t gets[] = { 0xA146, 0xA346, 0xA746 }, sets[] = { 0xA047, 0xA247, 0xA647 };
	static const uint16_t not_mine[] = { 0xA148, 0xA045, 0xA946, 0xA847, 0xAB46, 0x4146, 0xB047, 0xA122, 0x0000 };
	unsigned g, i, bad_get = 0, bad_set = 0, bad_regs = 0;
	uint32_t d0;

	fx_init(&x);
	CHECK("build", build(&x, &img, &err) == CLASSIC_OK);
	for (g = 0; g < 3; g++)
		for (d0 = 0; d0 < 0x10000; d0++) {
			/* D1's high word is garbage: only the low word is the trap word (IM-TM p. 8-12) */
			struct classic_trapaddr_regs r = { d0 | 0xABCD0000u, gets[g] | 0x5A5A0000u, 0xDEADBEEFu };
			uint8_t *entry;

			tag(&img);
			bad_get += classic_trapaddr(&img, &r) != CLASSIC_TRAPADDR_OK || r.a0 != expected(gets[g], d0) || r.d0 != 0 || r.d1 != (gets[g] | 0x5A5A0000u);
			r = (struct classic_trapaddr_regs){ d0 | 0xABCD0000u, sets[g] | 0xC3C30000u, 0x30000000u + d0 };
			bad_set += classic_trapaddr(&img, &r) != CLASSIC_TRAPADDR_OK || r.d0 != 0 || r.a0 != 0x30000000u + d0 || r.d1 != (sets[g] | 0xC3C30000u);
			/* the entry the get named holds the address now; for some D0, every other entry still holds its tag */
			entry = expected(gets[g], d0) >> 28 == 1 ? os_slot(&img, expected(gets[g], d0) & 0xFFFF) : tb_slot(&img, expected(gets[g], d0) & 0xFFFF);
			bad_set += classic_get32(entry) != 0x30000000u + d0;
			if (d0 % 251 == 0)
				for (i = 0; i < CLASSIC_OS_SLOTS + CLASSIC_TOOLBOX_SLOTS; i++) {
					uint8_t *p = i < CLASSIC_OS_SLOTS ? os_slot(&img, i) : tb_slot(&img, i - CLASSIC_OS_SLOTS);

					bad_set += p != entry && classic_get32(p) != (i < CLASSIC_OS_SLOTS ? os_tag(i) : tb_tag(i - CLASSIC_OS_SLOTS));
				}
		}
	CHECK("get: every D0, each of the three variants, returns the entry the rules name and clears D0", bad_get == 0);
	CHECK("set: every D0, each variant, writes that entry and no other entry, leaving A0 and D1", bad_set == 0);

	for (i = 0; i < sizeof not_mine / sizeof not_mine[0]; i++) {
		struct classic_trapaddr_regs r = { 0x21, not_mine[i] | (i & 1 ? 0xA146u << 16 : 0), 0x1234 };

		tag(&img);
		bad_regs += classic_trapaddr(&img, &r) != CLASSIC_TRAPADDR_NOT_MINE || r.d0 != 0x21 || r.a0 != 0x1234 || !untouched(&img);
	}
	CHECK("any other trap word is refused and changes nothing", bad_regs == 0);
	for (i = 0; i < 2; i++) {
		struct classic_trapaddr_regs r = { 0x21, i ? 0xA447 : 0xA546, 0x1234 };

		tag(&img);
		CHECK("bit 10 without bit 9 is refused and changes nothing", classic_trapaddr(&img, &r) == CLASSIC_TRAPADDR_BAD_VARIANT
			&& r.d0 == 0x21 && r.a0 == 0x1234 && untouched(&img));
	}
	memset(&empty, 0, sizeof empty);
	{
		struct classic_trapaddr_regs r = { 0x21, 0xA346, 0 };

		CHECK("an image with no low memory is reported", classic_trapaddr(&empty, &r) == CLASSIC_TRAPADDR_NO_TABLE);
	}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
