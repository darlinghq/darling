/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#define _GNU_SOURCE
/* InterfaceLib package 3 (Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver) through the bridge table. */
#include <string.h>
#include <sys/mman.h>

#include "cfm_pkg3.h"
#include "cfm_test.h"
#include "classic_toolbox.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg3_rows.inc"
	{ NULL, NULL, NULL },
};

enum { GUEST_BASE = 0x20000000u, GUEST_SIZE = 512, SCRATCH = GUEST_BASE + 0x180, GESTALT_CODE = 0x111, TICK_CODE = 0x222, PROC_CODE = 0x333 };

/* mapped at GUEST_BASE, so that a guest address is the host's too, as in the launcher */
static uint8_t *memory;
static unsigned completions;

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

/* a fake Carbon: Gestalt answers 'pclk' with 400 MHz, TickCount with 1234 */
static int carbon(void *ctx, const char *name, uint32_t *address)
{
	(void)ctx;
	*address = strcmp(name, "Gestalt") == 0 ? GESTALT_CODE : strcmp(name, "TickCount") == 0 ? TICK_CODE : 0;
	return *address != 0;
}

static uint32_t scratch(void *ctx, uint32_t length)
{
	(void)ctx; (void)length;
	return SCRATCH;
}

static uint32_t invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	if (code == GESTALT_CODE) {
		uint8_t *p = guest(NULL, args[1], 4);

		p[0] = 0x17; p[1] = 0xD7; p[2] = 0x84; p[3] = 0x00;  /* 400000000 */
		return 0;
	}
	if (code == TICK_CODE)
		return 1234;
	completions++;
	return 0;
}

static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2)
{
	static const struct cfm_toolbox_source tb = { .carbon = carbon, .scratch = scratch };
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	struct cfm_bridge_env env = { .guest = guest, .call = invoke, .tb = &tb, .classic = classic_tb_process() };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2 }, result = a0;
	const char *why;

	if (r == NULL || r->fn == NULL || (why = r->fn(&env, args, &result)) != NULL) {
		printf("no result from %s\n", name);
		failures++;
		return 0xDEADBEEFu;
	}
	return result;
}

static int as_short(uint32_t r)
{
	return (int16_t)r;
}

#define AT(offset) (GUEST_BASE + (offset))

static void fill(void)
{
	memset(memory, 0xEE, GUEST_SIZE);
}

static void power_manager(void)
{
	CHECK("no battery", call("BatteryCount", 0, 0, 0) == 0);
	fill();
	call("GetScaledBatteryInfo", 0, AT(0), 0);
	CHECK("GetScaledBatteryInfo: zeros", memory[0] == 0 && memory[3] == 0 && memory[4] == 0xEE);
	fill();
	call("GetBatteryTimes", 0, AT(0), 0);
	CHECK("GetBatteryTimes: zeros", memory[0] == 0 && memory[15] == 0 && memory[16] == 0xEE);
	CHECK("BatteryStatus", as_short(call("BatteryStatus", AT(0), AT(1), 0)) == 0 && memory[0] == 0x01 && memory[1] == 255);
	CHECK("ModemStatus: not installed", as_short(call("ModemStatus", AT(0), 0, 0)) == 0 && memory[0] == 0x02);
	fill();
	CHECK("GetWUTime: no timer", as_short(call("GetWUTime", AT(0), AT(4), 0)) == -13000 && memory[3] == 0 && memory[4] == 0);
	CHECK("SetWUTime: no timer", as_short(call("SetWUTime", 1, 0, 0)) == -13000);
	CHECK("GetCPUSpeed is MHz", call("GetCPUSpeed", 0, 0, 0) == 400 && call("MaximumProcessorSpeed", 0, 0, 0) == 400);
	CHECK("IdleUpdate is Ticks", call("IdleUpdate", 0, 0, 0) == 1234);
	CHECK("spindown disabled, disk powered", call("IsSpindownDisabled", 0, 0, 0) == 1 && call("HardDiskPowered", 0, 0, 0) == 1);
}

static void scsi_manager(void)
{
	CHECK("SCSIGet", as_short(call("SCSIGet", 0, 0, 0)) == 0);
	CHECK("SCSISelect: no target", as_short(call("SCSISelect", 3, 0, 0)) == 2);
	fill();
	CHECK("SCSIComplete", as_short(call("SCSIComplete", AT(0), AT(2), 60)) == 2 && memory[1] == 0 && memory[3] == 0);
	memset(memory, 0, GUEST_SIZE);
	memory[8] = 3;
	memory[13] = 0xFF;
	CHECK("XPT bus inquiry", as_short(call("SCSIAction", AT(0), 0, 0)) == 0 && memory[68] == 0xFF);
	memory[8] = 1;
	memory[13] = 0;
	CHECK("SCSIExecIO: scsiBusInvalid", as_short(call("SCSIAction", AT(0), 0, 0)) == -7869 && memory[10] == 0xE1 && memory[11] == 0x43);
	CHECK("SCSIRegisterBus", as_short(call("SCSIRegisterBus", AT(0), 0, 0)) == -7888);
}

static void services(void)
{
	CHECK("InitDBPack", as_short(call("InitDBPack", 0, 0, 0)) == -813 && as_short(call("DBInit", 0, 0, 0)) == -813);
	CHECK("PPCInit", as_short(call("PPCInit", 0, 0, 0)) == -904);
	CHECK("PPCBrowser", as_short(call("PPCBrowser", 0, 0, 0)) == -128);
	memset(memory, 0, GUEST_SIZE);
	completions = 0;
	memset(memory, 0, 32);
	CHECK("IPCListPortsSync", as_short(call("IPCListPortsSync", AT(0), 1, 0)) == -900 && memory[16] == 0xFC && completions == 0);
	CHECK("PPCReadAsync", as_short(call("PPCReadAsync", AT(0), 0, 0)) == -900 && completions == 0);
	memset(memory, 0, 32);
	CHECK("PPCOpen sync", as_short(call("PPCOpen", AT(0), 0, 0)) == -900 && memory[16] == 0xFC && memory[17] == 0x7C && completions == 0);
}

static void devices(void)
{
	/* refNum -1 is unit 0, whose entry is empty, as PBStatusSync answers */
	CHECK("Status: empty unit", as_short(call("Status", (uint32_t)-1, 1, AT(0))) == -22);
	CHECK("DriverRemove", as_short(call("DriverRemove", (uint32_t)-5, 0, 0)) == -22);
	CHECK("DriverInstall", as_short(call("DriverInstall", 0, (uint32_t)-5, 0)) == -29);
	call("SetTimeout", 20, 0, 0);
	call("GetTimeout", AT(0), 0, 0);
	CHECK("GetTimeout gives SetTimeout's value", memory[0] == 0 && memory[1] == 20);
	CHECK("SoundDone", call("SoundDone", 0, 0, 0) == 1);
}

int main(void)
{
	unsigned i;

	memory = mmap((void *)(uintptr_t)GUEST_BASE, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	if (memory != (void *)(uintptr_t)GUEST_BASE) {
		perror("mmap");
		return 1;
	}

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}
	power_manager();
	scsi_manager();
	services();
	devices();
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
