/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 5 (Memory Manager, virtual memory and caches, OS and Toolbox utilities, traps, Gestalt, Mixed Mode, Segment Loader, Code Fragment Manager) through the bridge table. */
#include "cfm_pkg5.h"
#include "cfm_test.h"
#include "cfm_upp.h"
#include "classic_toolbox.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg5_rows.inc"
	{ NULL, NULL, NULL },
};

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 0x400, ZONE = GUEST_BASE + 0x100, BLOCK = GUEST_BASE + 0x200, THUNKS_AT = 0x40000u };

/* the Carbon routines the fake has, at the address the index gives */
static const char *const carbon_names[] = { "LMSetMemErr", "NewPtrClear", "NewGestalt", "ReplaceGestalt" };
enum { CARBON_BASE = 0x1000u };

static uint8_t memory[GUEST_SIZE], thunk_memory[0x10000];
static uint32_t called_code, called_args[CFM_BRIDGE_ARGS], flushed_at, flushed_length;
static unsigned calls, allocations;

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

static uint32_t fake_call(void *ctx, uint32_t code, const uint32_t *args)
{
	(void)ctx;
	calls++;
	called_code = code;
	memcpy(called_args, args, sizeof called_args);
	if (code == CARBON_BASE + 1) {
		allocations++;
		return BLOCK;
	}
	return code >= CARBON_BASE + 2 && code < CARBON_BASE + 4 ? (uint32_t)-5551 : 0;
}

static int fake_carbon(void *ctx, const char *name, uint32_t *address)
{
	unsigned i;

	(void)ctx;
	for (i = 0; i < sizeof carbon_names / sizeof carbon_names[0]; i++)
		if (strcmp(carbon_names[i], name) == 0) {
			*address = CARBON_BASE + i;
			return 1;
		}
	return 0;
}

static uint32_t fake_zone(void *ctx)
{
	(void)ctx;
	return ZONE;
}

static int fake_map(void *ctx, uint32_t length, uint8_t **bytes, uint32_t *address)
{
	static uint32_t used;

	(void)ctx;
	if (length > sizeof thunk_memory - used)
		return 0;
	*bytes = thunk_memory + used;
	*address = THUNKS_AT + used;
	used += length;
	return 1;
}

static void fake_flush(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	flushed_at = address;
	flushed_length = length;
}

static int fake_protect(void *ctx, uint8_t *bytes, uint32_t length, unsigned protection)
{
	(void)ctx; (void)bytes; (void)length; (void)protection;
	return 1;
}

static const struct cfm_host host = { .map = fake_map, .protect = fake_protect, .flush = fake_flush };
static const struct cfm_toolbox_source tb = { .carbon = fake_carbon, .application_zone = fake_zone };
static struct cfm_upp upp;
static struct classic_tb classic;

static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	struct cfm_bridge_env env = { .guest = guest, .call = fake_call, .host = &host, .upp = &upp, .tb = &tb, .classic = &classic };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2 }, result = a0;
	const char *m = NULL;

	if (r == NULL || r->fn == NULL || (m = cfm_bridge_call(&env, r, args, &result)) != NULL) {
		printf("no result from %s: %s\n", name, m != NULL ? m : "no routine");
		failures++;
		return 0xDEADBEEFu;
	}
	return result;
}

static int16_t err_of(uint32_t r)
{
	return (int16_t)r;
}

static uint32_t get32(uint32_t at)
{
	const uint8_t *p = memory + (at - GUEST_BASE);

	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void memory_manager(void)
{
	CHECK("InitApplZone clears MemError", call("InitApplZone", 0, 0, 0) != 0xDEADBEEFu && called_code == CARBON_BASE && called_args[0] == 0);
	call("SetApplBase", ZONE, 0, 0);
	CHECK("SetApplBase at the zone: noErr", called_code == CARBON_BASE && called_args[0] == 0);
	call("SetApplBase", ZONE + 4, 0, 0);
	CHECK("SetApplBase elsewhere: memFullErr", called_args[0] == (uint32_t)-108);
	CHECK("GetApplLimit is LMGetApplLimit", call("GetApplLimit", 1, 0, 0) == 0);
	CHECK("StripAddress is the identity", call("StripAddress", 0xFF123456u, 0, 0) == 0xFF123456u);
	CHECK("Translate24To32 is the identity", call("Translate24To32", 0x00123456u, 0, 0) == 0x00123456u);
	CHECK("SwapMMUMode: true32b comes back", call("SwapMMUMode", GUEST_BASE, 0, 0) != 0xDEADBEEFu && memory[0] == 1);
	CHECK("FlushCodeCacheRange: noErr", call("FlushCodeCacheRange", BLOCK, 16, 0) == 0 && flushed_at == BLOCK && flushed_length == 16);
	CHECK("SwapDataCache: it was on", call("SwapDataCache", 0, 0, 0) == 1);
	memset(memory, 0xEE, 16);
	CHECK("GetPhysical: notLockedErr, no entries", err_of(call("GetPhysical", GUEST_BASE, GUEST_BASE + 8, 0)) == -623
		&& get32(GUEST_BASE + 8) == 0);
	CHECK("LockMemoryContiguous: cannotMakeContiguousErr", err_of(call("LockMemoryContiguous", BLOCK, 4096, 0)) == -622);
	CHECK("PageFaultFatal: FALSE", call("PageFaultFatal", 1, 0, 0) == 0);
	CHECK("DebuggerGetMax: 0", call("DebuggerGetMax", 1, 0, 0) == 0);
	CHECK("DeferUserFn of NIL: paramErr", err_of(call("DeferUserFn", 0, 5, 0)) == -50);
	put32(memory + 0x300, 0x11111111u);
	calls = 0;
	CHECK("DeferUserFn runs the function with its argument", call("DeferUserFn", GUEST_BASE + 0x300, 77, 0) == 0 && calls == 1
		&& cfm_upp_is_thunk(&upp, called_code) && called_args[0] == 77);
}

static void os_utilities(void)
{
	uint32_t p;

	CHECK("InitUtil: noErr", call("InitUtil", 5, 0, 0) == 0);
	CHECK("SetDateTime: noErr", call("SetDateTime", 5, 0, 0) == 0);
	CHECK("WriteParam: noErr", call("WriteParam", 5, 0, 0) == 0);
	memset(memory + 0x200, 0, 20);
	allocations = 0;
	p = call("GetSysPPtr", 0, 0, 0);
	CHECK("GetSysPPtr: a valid parameter RAM record", p == BLOCK && memory[0x200] == 0xA8 && memory[0x201] == 0);
	CHECK("GetSysPPtr: the same block afterwards", call("GetSysPPtr", 0, 0, 0) == p && allocations == 1);
	call("LongMul", 0x7FFFFFFFu, 4, GUEST_BASE);
	CHECK("LongMul: high long first", get32(GUEST_BASE) == 1 && get32(GUEST_BASE + 4) == 0xFFFFFFFCu);
	call("LongMul", (uint32_t)-3, 7, GUEST_BASE);
	CHECK("LongMul of a negative number", get32(GUEST_BASE) == 0xFFFFFFFFu && get32(GUEST_BASE + 4) == (uint32_t)-21);
	CHECK("LaunchDeskAccessory: resNotFound", err_of(call("LaunchDeskAccessory", 0, 0, 0)) == -192);
	CHECK("GetPortNameFromProcessSerialNumber: noPortErr", err_of(call("GetPortNameFromProcessSerialNumber", 0, 0, 0)) == -903);
	CHECK("GetProcessSerialNumberFromPortName: noPortErr", err_of(call("GetProcessSerialNumberFromPortName", 0, 0, 0)) == -903);
	CHECK("AttachVBL: noErr", call("AttachVBL", 9, 0, 0) == 0);
	CHECK("DoVBLTask: noErr", call("DoVBLTask", 9, 0, 0) == 0);
	CHECK("GetCurrentISA: PowerPC", call("GetCurrentISA", 0, 0, 0) == 1);
	CHECK("SaveMixedModeState: noErr", call("SaveMixedModeState", GUEST_BASE, 1, 0) == 0);
}

static void trap_manager(void)
{
	classic_tb_init(&classic);
	classic_tb_set_traps(&classic, NULL, 0, 0x30000u);
	/* trap 0x30 is an Operating System trap, 0x1F4 a Toolbox trap (IM: Operating System Utilities, p. 8-33) */
	call("SetTrapAddress", 0x1111, 0x30, 0);
	CHECK("an old-style OS number reaches the OS table", call("GetOSTrapAddress", 0x30, 0, 0) == 0x1111
		&& call("GetTrapAddress", 0x30, 0, 0) == 0x1111 && call("GetToolTrapAddress", 0x30, 0, 0) != 0x1111);
	call("SetToolboxTrapAddress", 0x2222, 0x1F4, 0);
	CHECK("SetToolboxTrapAddress and GetTrapAddress of a Toolbox number", call("GetTrapAddress", 0x9F4, 0, 0) == 0x2222);
}

static void gestalt(void)
{
	calls = 0;
	put32(memory + 0x300, 0x11111111u);
	CHECK("NewGestalt gives Carbon a thunk of the function", err_of(call("NewGestalt", 0x74657374u, GUEST_BASE + 0x300, 0)) == -5551
		&& called_code == CARBON_BASE + 2 && called_args[0] == 0x74657374u && cfm_upp_is_thunk(&upp, called_args[1]));
	CHECK("ReplaceGestalt passes the place for the old function on", call("ReplaceGestalt", 0x74657374u, GUEST_BASE + 0x300,
		GUEST_BASE) != 0xDEADBEEFu && called_code == CARBON_BASE + 3 && called_args[2] == GUEST_BASE);
}

int main(void)
{
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	CHECK("the fake host makes thunks", cfm_upp_init(&upp, &host));
	memory_manager();
	os_utilities();
	trap_manager();
	gestalt();
	cfm_upp_destroy(&upp);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
