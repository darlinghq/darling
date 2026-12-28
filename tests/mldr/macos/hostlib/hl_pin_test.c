/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of hl_pin.h against a fake gmem: ranges raised in order and lowered in reverse, a raise that fails half way,
 * what gmem refuses (window end, wrap, a hole in the middle), and more pins than the record holds.
 * Built by host_legs.sh. */
#include "../../../../src/startup/mldr/macos/hostlib/hl_host.h"
#include "../../../../src/startup/mldr/macos/hostlib/hl_pin.h"
#include <stdio.h>

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* A fake gmem: [LO, HI) is mapped except the hole, and the raises are logged. */
#define LO 0x100000ull
#define HI 0x110000ull
#define HOLE_A 0x104000ull
#define HOLE_B 0x105000ull
#define RO_A (LO + 0x8000) /* a read-only page */
#define RO_B (LO + 0x9000)
static int fail_at, nlog;
static struct { uint64_t a, l; int up; } lg[256];

long gmem_check(uint64_t a, uint64_t len, unsigned acc)
{
	if ((acc & GMEM_PROT_WRITE) && len && a < RO_B && a + len > RO_A) return GMEM_EACCES;
	if (a + len < a || a < LO || a + len > HI) return GMEM_EFAULT;
	return len && a < HOLE_B && a + len > HOLE_A ? GMEM_EFAULT : 0;
}

long gmem_host_sync(uint64_t a, uint64_t len, int up)
{
	lg[nlog].a = a; lg[nlog].l = len; lg[nlog++].up = up;
	return up && fail_at && nlog == fail_at ? GMEM_EINVAL : 0;
}

#define P(x) ((void *)(uintptr_t)(x))

static void pins(void)
{
	struct hl_pin p = { .n = 0 };
	nlog = 0; fail_at = 0;
	CHECK(hl_pin_check(&p, P(LO + 0x100), 0x20, HL_ACC_R) && hl_pin_check(&p, P(LO + 0x2000), 8, HL_ACC_W));
	CHECK(nlog == 2 && lg[0].a == LO + 0x100 && lg[0].up && lg[1].a == LO + 0x2000 && lg[1].up && p.n == 2);
	hl_pin_release(&p);
	CHECK(nlog == 4 && lg[2].a == LO + 0x2000 && !lg[2].up && lg[3].a == LO + 0x100 && !lg[3].up && p.n == 0);
	hl_pin_release(&p);
	CHECK(nlog == 4); /* releasing twice lowers nothing more */

	/* a raise that fails half way: lowered at once, refused, not recorded */
	nlog = 0; fail_at = 2;
	CHECK(hl_pin_check(&p, P(LO), 8, HL_ACC_R) && !hl_pin_check(&p, P(LO + 0x200), 16, HL_ACC_R));
	CHECK(nlog == 3 && lg[1].up && lg[2].a == LO + 0x200 && lg[2].l == 16 && !lg[2].up && p.n == 1);
	hl_pin_release(&p);
	CHECK(nlog == 4 && lg[3].a == LO && !lg[3].up); /* only the recorded one */

	/* what gmem refuses never reaches the raise: past the window end, a wrap, a hole in the middle; length 0 */
	nlog = 0; fail_at = 0;
	CHECK(hl_pin_check(&p, P(HI - 8), 8, HL_ACC_R) && !hl_pin_check(&p, P(HI - 8), 9, HL_ACC_R));
	CHECK(!hl_pin_check(&p, P(~0ull - 8), 32, HL_ACC_R) && !hl_pin_check(&p, P(LO + 0x3ff0), 0x20, HL_ACC_R));
	CHECK(hl_pin_check(&p, P(LO + 0x100), 0, HL_ACC_R) && nlog == 1 && p.n == 1);
	hl_pin_release(&p);

	/* the access matters: a read-only page can be pinned for reading, not for writing */
	nlog = 0;
	CHECK(hl_pin_check(&p, P(RO_A), 8, HL_ACC_R) && !hl_pin_check(&p, P(RO_A), 8, HL_ACC_W));
	CHECK(nlog == 1 && p.n == 1);
	hl_pin_release(&p);

	/* more pins than the record holds: the 33rd fails and the 32 recorded are all lowered */
	nlog = 0;
	for (int i = 0; i < HL_PIN_MAX; i++) CHECK(hl_pin_check(&p, P(LO + 16 * (uint64_t)i), 8, HL_ACC_R));
	CHECK(!hl_pin_check(&p, P(LO + 0x1000), 8, HL_ACC_R) && nlog == HL_PIN_MAX && p.n == HL_PIN_MAX);
	hl_pin_release(&p);
	CHECK(nlog == 2 * HL_PIN_MAX && p.n == 0);
}

int main(void)
{
	pins();
	printf("hl_pin_test: %d checks, %d failed\n", checks, bad);
	return bad != 0;
}
