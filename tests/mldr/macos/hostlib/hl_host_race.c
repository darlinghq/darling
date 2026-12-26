/* SPDX-License-Identifier: GPL-3.0-only */
/* Threads against hl_host: (1) racing registrations of one arch: exactly one wins; (2) after the seal a guest thread
 * dispatches and translates while the main thread keeps trying to replace the window and the engine: every try is
 * refused, no dispatch faults, nothing tears. Clean under -fsanitize=thread (host_legs.sh TSAN=1, which also builds the library objects with TSan).
 * Build: cc -arch A -O1 -Wall -Wextra -Werror -DHL_TEST -o D/t hl_host_race.c $SRC/hl_flat.c $SRC/hl_abi.c $SRC/hl_host.c D/g.o */
#define HL_TEST 1
#include "../../../../src/startup/mldr/macos/hostlib/hl_flat.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

extern const struct emu_hl_library emu_hl_lib_trivial;
static int checks, bad;
#define CHECK(c) do { checks++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static int32_t th_add(int32_t a, int32_t b, int32_t *out) { *out = a + b; return 0; }
static uint8_t mem[0x10000], mem2[0x100];
static struct hl_bound bnd;
static atomic_int go = 1, wins, phase2;
static long refused_not;
static atomic_long faults, oks, tears;

static void *reg(void *x)
{
	if (!hl_register_engine(EMU_HL_ABI_X86_64, x)) wins++;
	return 0;
}

static void *disp(void *x)
{
	(void)x;
	while (go) {
		int sealed = phase2; /* read first: an iteration that starts after the seal must work */
		struct hl_x64_frame f = { 1, 2, 0x8000, 0, 0, 0, 0, 0, 0 };
		if (hl_dispatch(&bnd, (void *)th_add, &f) == 0 && *(int32_t *)(mem + 0x8000) == 3) {
			if (sealed) oks++;
		} else if (sealed)
			faults++;
		if (sealed && (hl_win_base() != mem || hl_win_size() != sizeof mem)) tears++;
	}
	return 0;
}

int main(void)
{
	char err[160];
	if (hl_bind(&emu_hl_lib_trivial, (size_t)hl_find(&emu_hl_lib_trivial, "th_add"), EMU_HL_ABI_X86_64, &bnd, err, sizeof err)) return 2;
	pthread_t t[8], d;
	CHECK(!hl_win_set(&(struct hl_win){ mem, sizeof mem, 0 }));
	/* phase 1: the dispatcher runs before the seal while 8 threads race one registration (it faults, closed) */
	pthread_create(&d, 0, disp, 0);
	for (int i = 0; i < 8; i++) pthread_create(&t[i], 0, reg, (void *)&hl_abi_x86_64);
	for (int i = 0; i < 8; i++) pthread_join(t[i], 0);
	CHECK(wins == 1 && hl_engine(EMU_HL_ABI_X86_64) == &hl_abi_x86_64);
	hl_host_seal();
	phase2 = 1;
	for (int i = 0; i < 200000 || oks < 1000; i++) { /* until the dispatcher has really overlapped */
		if (hl_win_set(&(struct hl_win){ (i & 1) ? mem2 : mem, (i & 1) ? sizeof mem2 : sizeof mem, 0 }) != -1) refused_not++;
		if (hl_register_engine(EMU_HL_ABI_PPC32, &hl_abi_ppc32) != -1) refused_not++;
		if (refused_not || i > 100000000) break;
	}
	go = 0;
	pthread_join(d, 0);
	if (!(faults == 0 && tears == 0 && oks > 0)) printf("faults=%ld tears=%ld oks=%ld\n", (long)faults, (long)tears, (long)oks);
	CHECK(refused_not == 0); /* every try after the seal was refused */
	CHECK(faults == 0 && tears == 0 && oks > 0);
	printf("hl_host_race: %d checks, %d failed\n", checks, bad);
	return bad != 0;
}
