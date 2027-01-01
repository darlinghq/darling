/* SPDX-License-Identifier: GPL-3.0-only */
/* The sizes of the PowerPC harness (pefrun.c): the arena that the guest's file, sections and stack share, and the tables
   of bridge entries, vectors and recorded bridge calls. A real application (230 to 750 KB, about 30 bridge routines, many
   imports) did not fit the first sizes, 1 MB and 16 entries. Usage: test_pef_arena default | small | env | badenv | tiny | window
   default  the default arena maps 2 MB three times, hands out PEFRUN_MAX_BRIDGES bridge entries and not one more, 300
            vectors, and records more bridge calls than the 16 it first held
   small    an arena of 1 MB (pefrun_init_size) refuses a map of 2 MB, maps 512 KB, and the guest still has its stack
   env      PEFRUN_ARENA_BYTES=1048576 does the same as small through pefrun_init
   badenv   a PEFRUN_ARENA_BYTES that is not a number makes pefrun_init fail
   tiny     an arena below PEFRUN_MIN_ARENA is refused
   window   PEFRUN_WINDOW=1 puts the guest where its addresses are not the host's, and any value but 0 and 1 is refused */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pefrun.h"

static int checks, failures;

#define CHECK(name, cond) do { \
	checks++; \
	if (cond) printf("PASS: arena: %s\n", name); \
	else { printf("FAIL: arena: %s\n", name); failures++; } \
} while (0)

/* a routine of the bridge table that needs nothing of its environment: it leaves r3 alone */
static const struct cfm_bridge_routine *routine(void)
{
	return cfm_bridge_find("InterfaceLib", "InitFonts");
}

/* A guest routine that calls the entry at addrs[k] with r3 = k, for each k of n, and returns: a frame, then per call
   li r3,k; lis r12,hi; ori r12,r12,lo; mtctr r12; bctrl. Returns its length in bytes. */
static size_t build_caller(uint8_t *p, const uint32_t *addrs, unsigned n)
{
	static const uint32_t prologue[] = { 0x7C0802A6, 0x90010008, 0x9421FFC0 };  /* mflr r0; stw r0,8(r1); stwu r1,-64(r1) */
	static const uint32_t epilogue[] = { 0x38210040, 0x80010008, 0x7C0803A6, 0x4E800020 };  /* addi r1,r1,64; lwz r0,8(r1); mtlr r0; blr */
	size_t at = 0;
	unsigned i, k;

	for (i = 0; i < 3; i++, at += 4)
		pefrun_put32(p + at, prologue[i]);
	for (k = 0; k < n; k++) {
		pefrun_put32(p + at, 0x38600000u | k); at += 4;
		pefrun_put32(p + at, 0x3D800000u | (addrs[k] >> 16)); at += 4;
		pefrun_put32(p + at, 0x618C0000u | (addrs[k] & 0xFFFF)); at += 4;
		pefrun_put32(p + at, 0x7D8903A6u); at += 4;
		pefrun_put32(p + at, 0x4E800421u); at += 4;
	}
	for (i = 0; i < 4; i++, at += 4)
		pefrun_put32(p + at, epilogue[i]);
	return at;
}

static void scenario_default(void)
{
	enum { REPEATS = 300 };
	const struct cfm_host *h = pefrun_cfm_host();
	struct cfm_bridge_env env;
	uint8_t *host;
	uint32_t address, stub[PEFRUN_MAX_BRIDGES + 1], calls[PEFRUN_MAX_BRIDGES + REPEATS], tv;
	unsigned i, made = 0;

	memset(&env, 0, sizeof env);
	pefrun_set_bridge_env(&env);
	CHECK("InitFonts is a routine of the bridge table", routine() != NULL);
	CHECK("a map of 2 MB, three times", h->map(h->ctx, 0x200000, &host, &address) && h->map(h->ctx, 0x200000, &host, &address)
		&& h->map(h->ctx, 0x200000, &host, &address));
	host[0x1FFFFF] = 1;
	CHECK("and the last byte of the last is the guest's", pefrun_host(address)[0x1FFFFF] == 1);
	for (i = 0; i < PEFRUN_MAX_BRIDGES && h->bridge(h->ctx, routine(), &stub[i]); i++)
		made++;
	CHECK("the host hands out at least 40 bridge entries (a real application imports 29 routines)", made >= 40);
	CHECK("and PEFRUN_MAX_BRIDGES, not more", made == PEFRUN_MAX_BRIDGES && !h->bridge(h->ctx, routine(), &stub[PEFRUN_MAX_BRIDGES]));
	for (i = 0; i < made; i++)
		calls[i] = stub[i];
	for (i = 0; i < REPEATS; i++)
		calls[made + i] = stub[0];
	build_caller(host, calls, made + REPEATS);
	pefrun_call_macho(address, 0);
	CHECK("the guest came back from calling every entry and the first 300 times more", pefrun.call_count == 1 && pefrun.calls[0].returned);
	CHECK("on a stack at the top of the arena", pefrun.calls[0].r1_in % 16 == 0 && pefrun.calls[0].r1_in > 0x30000000u + PEFRUN_DEFAULT_ARENA - 0x1000
		&& pefrun.calls[0].r1_in <= 0x30000000u + PEFRUN_DEFAULT_ARENA);
	CHECK("each call is recorded, with its routine and its r3, though there are more than the 16 first held",
		pefrun.bridge_call_count == made + REPEATS);
	for (i = 0; i < pefrun.bridge_call_count && i < PEFRUN_MAX_BRIDGE_CALLS; i++)
		if (pefrun.bridge_calls[i] != routine() || pefrun.bridge_args[i] != i)
			break;
	CHECK("in order", i == pefrun.bridge_call_count);
	pefrun_reset();
	for (i = 0; i < 300; i++)
		if (!h->alloc_tvect(h->ctx, &host, &tv))
			break;
	CHECK("300 vectors, where the first layout held 256", i == 300);
}

static void scenario_small(void)
{
	const struct cfm_host *h = pefrun_cfm_host();
	struct cfm_bridge_env env;
	uint8_t *host;
	uint32_t address, stub;

	memset(&env, 0, sizeof env);
	pefrun_set_bridge_env(&env);
	CHECK("an arena of 1 MB refuses a map of 2 MB", !h->map(h->ctx, 0x200000, &host, &address));
	CHECK("and maps 512 KB", h->map(h->ctx, 0x80000, &host, &address));
	CHECK("the guest runs on the stack at the top of the smaller arena", h->bridge(h->ctx, routine(), &stub)
		&& pefrun_call_macho(stub, 9) == 9 && pefrun.calls[0].r1_in % 16 == 0 && pefrun.calls[0].r1_in > 0x30000000u + 0xC0000
		&& pefrun.calls[0].r1_in <= 0x30000000u + 0x100000);
}

int main(int argc, char **argv)
{
	const char *which = argc == 2 ? argv[1] : "";

	setvbuf(stdout, NULL, _IOLBF, 0);
	unsetenv("PEFRUN_ARENA_BYTES");
	unsetenv("PEFRUN_WINDOW");
	if (strcmp(which, "default") == 0) {
		if (!pefrun_init()) {
			fprintf(stderr, "test_pef_arena: cannot map guest memory or the backend's ABI version differs\n");
			return 2;
		}
		alarm(20);
		scenario_default();
	} else if (strcmp(which, "small") == 0) {
		CHECK("an arena of 1 MB is made", pefrun_init_size(0x100000));
		alarm(20);
		scenario_small();
	} else if (strcmp(which, "env") == 0) {
		setenv("PEFRUN_ARENA_BYTES", "1048576", 1);
		CHECK("an arena from the environment is made", pefrun_init());
		alarm(20);
		scenario_small();
	} else if (strcmp(which, "badenv") == 0) {
		setenv("PEFRUN_ARENA_BYTES", "1048576x", 1);
		CHECK("a size with a tail is refused", !pefrun_init());
		setenv("PEFRUN_ARENA_BYTES", "twelve", 1);
		CHECK("a size that is not a number is refused", !pefrun_init());
		setenv("PEFRUN_ARENA_BYTES", "4294967296", 1);
		CHECK("a size past 32 bits is refused", !pefrun_init());
		setenv("PEFRUN_ARENA_BYTES", "1048577", 1);
		CHECK("a size that is not whole pages is refused", !pefrun_init());
	} else if (strcmp(which, "tiny") == 0) {
		CHECK("an arena of 16 KB (whole pages on any host) is refused as too small", !pefrun_init_size(0x4000));
		CHECK("one that is not whole pages is refused", !pefrun_init_size(PEFRUN_MIN_ARENA + 1));
		CHECK("one of 2 GiB (whole pages on any host) is refused as too large", !pefrun_init_size(0x80000000u));
		CHECK("one of PEFRUN_MIN_ARENA is made", pefrun_init_size(PEFRUN_MIN_ARENA));
	} else if (strcmp(which, "window") == 0) {
		setenv("PEFRUN_WINDOW", "yes", 1);
		CHECK("a PEFRUN_WINDOW that is not 0 or 1 is refused", !pefrun_init());
		setenv("PEFRUN_WINDOW", "1", 1);
		CHECK("an arena of 1 MB in a window is made", pefrun_init_size(0x100000));
		CHECK("where a guest address is not the host's", pefrun_host(0x30000000u) != (uint8_t *)(uintptr_t)0x30000000u);
		alarm(20);
		scenario_small();
	} else {
		fprintf(stderr, "usage: test_pef_arena default|small|env|badenv|tiny|window\n");
		return 2;
	}
	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
