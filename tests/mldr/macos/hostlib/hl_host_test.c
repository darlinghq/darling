/* SPDX-License-Identifier: GPL-3.0-only */
/* Unit test of hl_host.{h,c}: the shared-buffer unit, the window, and the engine registry.
 * Build: cc -arch A -O2 -Wall -Wextra -Werror -DHL_TEST -o D/t hl_host_test.c $SRC/hl_host.c   (host_legs.sh does, per host arch) */
#include "../../../../src/startup/mldr/macos/hostlib/hl_host.h"
#include "../../../../src/startup/mldr/macos/host/ha_cpu.h"
#include <stdio.h>
#include <string.h>

static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static int r32(const void *f, unsigned i, uint32_t *o) { (void)f; *o = i; return 0; }
static int rp(const void *f, unsigned i, uint64_t *o) { (void)f; *o = i; return 0; }
static void sr(void *f, int32_t r) { (void)f; (void)r; }
static const struct hl_engine_ops good = { r32, rp, sr };

int main(void)
{
	/* the provider protocol's unit is 16 KiB on every host; a larger host page widens it, a smaller one never narrows it */
	CHECK(HL_SHARED_UNIT >= 4096UL * 4UL);
	CHECK(HL_SHARED_UNIT % HA_PAGE_SIZE == 0 && HL_SHARED_UNIT % (4096UL * 4UL) == 0);
	CHECK(HL_SHARED_UNIT == 4096UL * 4UL); /* both hosts: 16 KiB, so an Intel host must not fall back to its 4 KiB page */

	static uint8_t mem[0x10000];
	CHECK(!hl_win_set(&(struct hl_win){ mem, sizeof mem, 0 }));
	/* a second window is refused and changes nothing */
	static uint8_t mem2[16];
	CHECK(hl_win_set(&(struct hl_win){ mem2, sizeof mem2, 0 }) == -1);
	/* fail closed: until the seal the window is empty, whatever was set */
	CHECK(!hl_win_base() && !hl_win_size() && !hl_g2h(0x10, 1, HL_ACC_R));
	hl_host_seal();
	CHECK(hl_win_base() == mem && hl_win_size() == sizeof mem);
	CHECK(hl_g2h(0x10, 16, HL_ACC_R) == mem + 0x10 && hl_g2h(sizeof mem - 1, 1, HL_ACC_W) == mem + sizeof mem - 1);
	CHECK(!hl_g2h(sizeof mem, 1, HL_ACC_R) && !hl_g2h(~0ull, 2, HL_ACC_R));

	hl_engines_reset();
	CHECK(!hl_engine(EMU_HL_ABI_PPC32));
	CHECK(!hl_register_engine(EMU_HL_ABI_PPC32, &good) && hl_engine(EMU_HL_ABI_PPC32) == &good);
	/* a second claim on the same guest arch is refused, and does not replace the first */
	static const struct hl_engine_ops other = { r32, rp, sr };
	CHECK(hl_register_engine(EMU_HL_ABI_PPC32, &other) == -1 && hl_engine(EMU_HL_ABI_PPC32) == &good);
	CHECK(!hl_register_engine(EMU_HL_ABI_I386, &other) && hl_engine(EMU_HL_ABI_I386) == &other);
	/* nothing incomplete or out of range gets in */
	CHECK(hl_register_engine(EMU_HL_ABI_X86_64, NULL) == -1);
	struct hl_engine_ops inc = good;
	inc.set_result = NULL;
	CHECK(hl_register_engine(EMU_HL_ABI_X86_64, &inc) == -1 && !hl_engine(EMU_HL_ABI_X86_64));
	CHECK(hl_register_engine(-1, &good) == -1 && hl_register_engine(EMU_HL_ABI_COUNT, &good) == -1);
	CHECK(!hl_engine(-1) && !hl_engine(EMU_HL_ABI_COUNT));
	/* sealed: neither the window nor an engine can change, and what was there stays */
	hl_host_seal();
	CHECK(hl_win_set(&(struct hl_win){ mem2, sizeof mem2, 0 }) == -1 && hl_win_base() == mem);
	CHECK(hl_register_engine(EMU_HL_ABI_X86_64, &good) == -1);
	CHECK(hl_engine(EMU_HL_ABI_I386) == &other);
	/* the test-only resets forget the seal, and a window can be set again */
	hl_win_reset();
	CHECK(!hl_win_set(&(struct hl_win){ mem2, sizeof mem2, 0 }));
	hl_host_seal();
	CHECK(hl_win_base() == mem2);
	hl_engines_reset();
	CHECK(!hl_engine(EMU_HL_ABI_I386) && !hl_register_engine(EMU_HL_ABI_I386, &good));
	/* sealed before any window was set: the first set is refused too */
	hl_win_reset();
	hl_host_seal();
	CHECK(hl_win_set(&(struct hl_win){ mem, sizeof mem, 0 }) == -1 && !hl_win_base());
	printf("hl_host_test %s: %d checks, %d failed\n", HA_CPU_NAME, checks, bad);
	return bad != 0;
}
