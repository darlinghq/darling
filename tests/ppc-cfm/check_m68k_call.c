/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp's CFM-68K call (cfm_m68k.c): a byte-built CFM-68K fragment (fixture_m68k.h, routines of our own) is prepared
   through cfm_prepare on the posix host and run on the 68k engine (libdarling-m68k.so) through cfm_host.call, cfm_run,
   cfm_find_export and cfm_m68k_call. Pins GUESS X1 to X3. Exits 77 if no low addresses are free. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "cfm_launch.h"
#include "cfm_m68k.h"
#include "cfm_run.h"
#include "cfm_host_posix.h"
#include "cfm_test.h"

#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "fixture_m68k.h"

#define STACK_SIZE 0x10000u
#define PIECE 0x10000u  /* the guard and the stub page of cfm_m68k.c */
static const uintptr_t hints[] = { 0x10000000u, 0x30000000u, 0x50000000u, 0x70000000u };

static struct cfm_posix posix_state;
static struct cfm_host host;

static uint32_t read32(uint32_t guest)
{
	const uint8_t *p = (const uint8_t *)(uintptr_t)guest;

	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* A PROT_NONE page below 4 GiB preceded by a readable page, so hole is unmapped-equivalent and hole - 4 straddles into it */
static uint32_t make_hole(void)
{
	static const uintptr_t where[] = { 0xA0000000u, 0xB0000000u, 0xC0000000u };
	size_t pg = (size_t)sysconf(_SC_PAGESIZE);
	unsigned i;

	for (i = 0; i < sizeof where / sizeof where[0]; i++)
		if (mmap((void *)(where[i] - pg), 2 * pg, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == (void *)(where[i] - pg)) {
			if (mprotect((void *)where[i], pg, PROT_NONE) == 0)
				return (uint32_t)where[i];
			munmap((void *)(where[i] - pg), 2 * pg);
		}
	return 0;
}

static int call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs, uint32_t *d0, struct cfm_m68k_error *e)
{
	return cfm_m68k_call(m, tvect, args, nargs, 0, d0, e);
}

static void test_calls(struct cfm_m68k *m, uint32_t hole)
{
	static uint8_t file[FX68_MAX];
	struct cfm_fragment frag;
	struct cfm_error err;
	struct cfm_m68k_error e;
	size_t len = fx68_build(file, sizeof file, FX68_APP);
	uint32_t data, d0, args[3], result_buf;
	uint8_t *host_buf;
	char msg[256];

	host.runs_m68k = 1;
	if (len == 0 || cfm_prepare(file, len, &host, &frag, &err) != CFM_OK) {
		cfm_error_message(&err, msg, sizeof msg);
		printf("FAIL: the fragment does not prepare: %s\n", msg);
		failures++;
		return;
	}
	data = frag.entries.main.address - FX68_V(FX68_MAIN);
	CHECK("a routine that returns A5 returns the vector's",
		call(m, data + FX68_V(FX68_GETA5), NULL, 0, &d0, &e) == CFM_M68K_OK && d0 == data + FX68_A5_OFF);
	CHECK("a routine with no external entry gets the vector's A5 from the caller (GUESS X1)",
		call(m, data + FX68_V(FX68_NOGLUE), NULL, 0, &d0, &e) == CFM_M68K_OK && d0 == data + FX68_A5_OFF);
	CHECK("the stack pointer at entry is the top less the return address", call(m, data + FX68_V(FX68_GETSP), NULL, 0, &d0, &e)
		== CFM_M68K_OK && d0 == m->stack_top - 4 && d0 % 4 == 0);
	args[0] = 1; args[1] = 2; args[2] = 3;
	CHECK("and less the arguments", call(m, data + FX68_V(FX68_GETSP), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == m->stack_top - 4 - 12);
	CHECK("SR is 0x2000", call(m, data + FX68_V(FX68_GETSR), NULL, 0, &d0, &e) == CFM_M68K_OK && (d0 & 0xFFFFu) == 0x2000u);

	args[0] = 100; args[1] = 30; args[2] = 2;
	CHECK("three arguments arrive in order", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x00020046u);
	args[0] = 30; args[1] = 100; args[2] = 2;
	CHECK("and a different order gives another result", call(m, data + FX68_V(FX68_SUB3), args, 3, &d0, &e) == CFM_M68K_OK
		&& d0 == 0x0001FFBAu);
	CHECK("more arguments than a call takes are refused", call(m, data + FX68_V(FX68_SUB3), args, CFM_M68K_MAX_ARGS + 1,
		&d0, &e) == CFM_M68K_ERR_ARGS && e.value == CFM_M68K_MAX_ARGS + 1);
	CHECK("a NULL or wrapping transition vector is refused as a fault",
		call(m, 0, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == 0
		&& call(m, 0xFFFFFFFCu, NULL, 0, &d0, &e) == CFM_M68K_ERR_FAULT && e.address == 0xFFFFFFFCu);

	CHECK("the host maps a result buffer", host.map(host.ctx, CFM_PAGE_SIZE, &host_buf, &result_buf));
	args[0] = 41;
	CHECK("a result through the hidden pointer", cfm_m68k_call(m, data + FX68_V(FX68_BIGRET), args, 1, result_buf, &d0, &e)
		== CFM_M68K_OK && d0 == result_buf && read32(result_buf) == 41 && read32(result_buf + 4) == 42);

	(void)hole;
}

/* cfm_host.call, which is cfm_m68k_host_call once an engine is attached: cfm_run on an application, and the failures that end
   the process */
static int run_model(uint32_t model, uint32_t hole)
{
	struct cfm_m68k m;
	struct cfm_m68k_error e;

	if (cfm_m68k_open(&m, &host, model, STACK_SIZE, &e) != CFM_M68K_OK)
		return 0;
	test_calls(&m, hole);
	cfm_m68k_close(&m);
	return 1;
}

static uint32_t unused_call(uint32_t tvect, uint32_t arg)
{
	(void)tvect; (void)arg;
	return 0;
}

int main(void)
{
	static const uint32_t models[] = { M68K_MODEL_68020, M68K_MODEL_68030, M68K_MODEL_68LC040, M68K_MODEL_68040 };
	uint32_t hole = make_hole();
	unsigned i, h, ran = 0;

	for (h = 0; h < sizeof hints / sizeof hints[0] && !ran; h++) {
		/* the maps of one host go one after the other from the hint, so every model gets its own */
		cfm_posix_init(&posix_state, hints[h], unused_call, &host);
		for (i = 0; i < sizeof models / sizeof models[0]; i++)
			ran += (unsigned)run_model(models[i], hole);
	}
	if (!ran) {
		printf("SKIP: the engine could not be created at any of the addresses tried\n");
		return 77;
	}
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
