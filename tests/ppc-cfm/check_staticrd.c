/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* CallUniversalProc of a static RoutineDescriptor (cfm_bridge.c): a descriptor that is data in a code resource and not one that
   NewRoutineDescriptor made. "Inside Macintosh: PowerPC System Software" (Mixed Mode Manager, "Routine Descriptors" and "Routine
   Flags") says the PowerPC record names the routine, the procDescriptor is an offset from the descriptor when kProcDescriptorIsRelative is
   set, and with kFragmentNeedsPreparing it is a PEF container that has to be prepared before its main symbol is called. The container is
   the lifecycle fixture of the other fragment tests, which a descriptor of a fat code resource holds after the descriptor's records. Plain
   C11 on the host, against a fake of the host seam and of the guest memory. */
#define _POSIX_C_SOURCE 200809L
#include "cfm_bridge.h"
#include "cfm_fragments.h"
#include "cfm_mixedmode.h"
#include "cfm_test.h"

#include <stdlib.h>

#include "fixture.h"

#define GUEST_AT 0x40000000u
#define GUEST_LEN 0x4000u
#define REGION_AT 0x10000000u
#define TVECT_AT 0x30000000u
#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#define FAKE_MAPS 32

static uint8_t guest[GUEST_LEN];
static uint8_t *maps[FAKE_MAPS];
static uint32_t map_at[FAKE_MAPS], next_at = REGION_AT;
static unsigned map_calls, tvect_calls, init_calls;
static uint8_t tvect[FAKE_MAPS][8];

static int fake_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (map_calls == FAKE_MAPS)
		return 0;
	*host = maps[map_calls] = calloc(length, 1);
	map_at[map_calls++] = *address = next_at;
	next_at += length + CFM_PAGE_SIZE;
	return *host != NULL;
}

static int fake_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	(void)ctx; (void)host; (void)length; (void)prot;
	return 1;
}

static int fake_open(void *ctx, const char *path)
{
	(void)ctx;
	return strcmp(path, LIBSYSTEM) == 0;
}

static int fake_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	(void)ctx; (void)path;
	if (strcmp(name, "write") != 0)
		return 0;
	*address = 0x5000;
	return 1;
}

static int fake_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (tvect_calls == FAKE_MAPS)
		return 0;
	*host = tvect[tvect_calls];
	*address = TVECT_AT + 8 * tvect_calls++;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx; (void)address; (void)length;
}

/* the fragment's initialization routine (the call with a nonzero argument) and termination */
static uint32_t fake_call(void *ctx, uint32_t tv, uint32_t arg)
{
	(void)ctx; (void)tv;
	if (arg != 0)
		init_calls++;
	return 0;
}

static uint8_t *fake_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_AT || (uint64_t)address + length > (uint64_t)GUEST_AT + GUEST_LEN)
		return NULL;
	return guest + (address - GUEST_AT);
}

static struct { unsigned calls; uint32_t code, args[CFM_INVOKE_ARGS]; } invoked;

static uint32_t fake_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	invoked.calls++;
	invoked.code = code;
	memcpy(invoked.args, args, sizeof invoked.args);
	return 4242;
}

static int guest_read(void *ctx, uint32_t address, unsigned size, uint32_t *value)
{
	const uint8_t *p = fake_guest(ctx, address, size);
	uint32_t v = 0;
	unsigned i;

	if (p == NULL)
		return 0;
	for (i = 0; i < size; i++)
		v = v << 8 | p[i];
	*value = v;
	return 1;
}

static void gput16(uint32_t at, uint16_t v)
{
	guest[at - GUEST_AT] = (uint8_t)(v >> 8); guest[at - GUEST_AT + 1] = (uint8_t)v;
}

static void gput32(uint32_t at, uint32_t v)
{
	gput16(at, (uint16_t)(v >> 16)); gput16(at + 2, (uint16_t)v);
}

enum { C_STACK = 1, RESULT_4 = 3u << 4 };
#define PARAM(n, code) ((uint32_t)(code) << (6 + 2 * ((n) - 1)))
static const uint32_t INFO = C_STACK | RESULT_4 | PARAM(1, 3) | PARAM(2, 3);

/* A RoutineDescriptor at at with the 12-byte header and one record of 20 bytes per entry: isa, flags, procDescriptor */
static void make_rd(uint32_t at, unsigned n, const uint8_t isa[], const uint16_t flags[], const uint32_t proc[])
{
	unsigned i;

	memset(guest + (at - GUEST_AT), 0, 12 + 20 * n);
	gput16(at, 0xAAFE);
	gput16(at + 10, (uint16_t)(n - 1));
	for (i = 0; i < n; i++) {
		uint32_t rec = at + 12 + 20 * i;

		gput32(rec, INFO);
		guest[rec + 5 - GUEST_AT] = isa[i];
		gput16(rec + 6, flags[i]);
		gput32(rec + 8, proc[i]);
	}
}

/* the transition vector a thunk of the pool jumps through: lis r12,hi16 and ori r12,r12,lo16, the second and third words */
static uint32_t thunk_vector(uint32_t thunk)
{
	unsigned i;

	for (i = 0; i < map_calls; i++)
		if (thunk >= map_at[i] && thunk < map_at[i] + CFM_PAGE_SIZE) {
			const uint8_t *w = maps[i] + (thunk - map_at[i]);

			return (uint32_t)(w[6] << 24 | w[7] << 16 | w[10] << 8 | w[11]);
		}
	return 0;
}

static void test_static_descriptors(void)
{
	struct cfm_host h;
	struct cfm_upp upp;
	struct cfm_fragments fr;
	struct cfm_bridge_env env;
	const struct cfm_bridge_routine *cup = cfm_bridge_find("InterfaceLib", "CallUniversalProc");
	uint8_t container[FX_MAX];
	size_t len = fixture_build("lifecycle", container, sizeof container);
	const uint32_t rd = GUEST_AT, pef = rd + 0x100;
	uint32_t args[CFM_BRIDGE_ARGS], r = 0, first_thunk;
	const char *msg;

	memset(&h, 0, sizeof h);
	h.map = fake_map; h.protect = fake_protect; h.open_library = fake_open; h.lookup = fake_lookup; h.alloc_tvect = fake_tvect;
	h.flush = fake_flush; h.call = fake_call;
	CHECK("CallUniversalProc is InterfaceLib's", cup != NULL);
	if (cup == NULL)
		return;
	CHECK("the pool and the table start", cfm_upp_init(&upp, &h) && cfm_fragments_init(&fr, &h));
	memset(&env, 0, sizeof env);
	env.guest = fake_guest; env.upp = &upp; env.call = fake_invoke; env.fragments = &fr;
	memcpy(guest + (pef - GUEST_AT), container, len);
	args[0] = rd; args[1] = INFO; args[2] = 30; args[3] = 12; args[4] = args[5] = args[6] = args[7] = 0;

	CHECK("the length of the container is the end of its last section", cfm_pef_container_length(guest_read, &env, pef) == len
		&& cfm_pef_container_length(guest_read, &env, rd) == 0);

	/* one PowerPC record, relative procDescriptor, the fragment needs preparing, the native ISA: the shape of a fat code resource */
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x07 };
		const uint32_t proc[] = { pef - rd };

		make_rd(rd, 1, isa, flags, proc);
	}
	memset(&invoked, 0, sizeof invoked);
	msg = cup->fn(&env, args, &r);
	CHECK("a static descriptor whose fragment needs preparing is called", msg == NULL && invoked.calls == 1 && r == 4242);
	CHECK("with the parameters of r5 on", invoked.args[0] == 30 && invoked.args[1] == 12);
	CHECK("the container was prepared once, with its initialization routine", fr.count == 1 && init_calls == 1);
	first_thunk = invoked.code;
	CHECK("what ran is a routine of the pool whose vector is the fragment's main", cfm_upp_is_thunk(&upp, first_thunk)
		&& thunk_vector(first_thunk) >= REGION_AT && thunk_vector(first_thunk) < next_at);
	CHECK("a second call prepares nothing again and runs the same routine", cup->fn(&env, args, &r) == NULL && invoked.calls == 2
		&& invoked.code == first_thunk && fr.count == 1 && init_calls == 1);

	/* the same container at another place is another fragment */
	memcpy(guest + (pef + 0x1000 - GUEST_AT), container, len);
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x07 };
		const uint32_t proc[] = { pef + 0x1000 - rd };

		make_rd(rd, 1, isa, flags, proc);
	}
	CHECK("a container at another place is prepared by itself", cup->fn(&env, args, &r) == NULL && fr.count == 2 && init_calls == 2
		&& invoked.code != first_thunk);

	/* a 68K record in front of the PowerPC one: the PowerPC record is chosen */
	{
		const uint8_t isa[] = { CFM_ISA_M68K, CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x05, 0x07 };
		const uint32_t proc[] = { 0x1234, pef - rd };

		make_rd(rd, 2, isa, flags, proc);
	}
	CHECK("a fat descriptor runs its PowerPC record", cup->fn(&env, args, &r) == NULL && fr.count == 2 && invoked.code == first_thunk);

	/* an absolute procDescriptor of a prepared fragment is the transition vector itself */
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x04 };
		const uint32_t proc[] = { 0x30001230u };

		make_rd(rd, 1, isa, flags, proc);
	}
	CHECK("a prepared fragment's descriptor names the vector", cup->fn(&env, args, &r) == NULL && thunk_vector(invoked.code) == 0x30001230u);
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x05 };
		const uint32_t proc[] = { 0x200 };

		make_rd(rd, 1, isa, flags, proc);
		gput32(rd + 0x200, 0);
	}
	CHECK("a relative offset is taken from the descriptor", cup->fn(&env, args, &r) == NULL && thunk_vector(invoked.code) == rd + 0x200);

	/* refusals */
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x07 };
		const uint32_t proc[] = { 0x300 };

		make_rd(rd, 1, isa, flags, proc);
	}
	msg = cup->fn(&env, args, &r);
	CHECK("a procDescriptor that is no PEF container is refused by name", msg != NULL && strstr(msg, "CallUniversalProc") && strstr(msg, "PEF"));
	{
		const uint8_t isa[] = { CFM_ISA_POWERPC };
		const uint16_t flags[] = { 0x07 };
		const uint32_t proc[] = { pef - rd + 0x2000 };

		make_rd(rd, 1, isa, flags, proc);
		memcpy(guest + (pef + 0x2000 - GUEST_AT), container, len);
	}
	env.fragments = NULL;
	msg = cup->fn(&env, args, &r);
	CHECK("an environment without a fragment table refuses by name", msg != NULL && strstr(msg, "fragment table"));
	env.fragments = &fr;
	{
		const uint8_t isa[] = { CFM_ISA_M68K };
		const uint16_t flags[] = { 0x01 };
		const uint32_t proc[] = { 0x40 };

		make_rd(rd, 1, isa, flags, proc);
	}
	msg = cup->fn(&env, args, &r);
	CHECK("a descriptor of a 68K routine only needs the 68K engine", msg != NULL && strstr(msg, "68K"));
	args[0] = GUEST_AT + 0x3000;
	msg = cup->fn(&env, args, &r);
	CHECK("a pointer that is no descriptor is still refused", msg != NULL && strstr(msg, "not a routine descriptor"));
	cfm_fragments_destroy(&fr);
	cfm_upp_destroy(&upp);
}

int main(void)
{
	test_static_descriptors();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
