/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#define _GNU_SOURCE
/* InterfaceLib package 3 (Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver) through the bridge table. */
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "cfm_host_posix.h"
#include "cfm_low_probe.h"
#include "cfm_pkg3.h"
#include "cfm_test.h"
#include "classic_toolbox.h"
#include "fake_video.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg3_rows.inc"
	{ NULL, NULL, NULL },
};

enum { GUEST_BASE = 0x20000000u, GUEST_SIZE = 512, WIN_HINT = 0x00100000u, GESTALT_CODE = 0x111, TICK_CODE = 0x222, PROC_CODE = 0x333 };
#define WIN_SIZE (16ULL * 1024 * 1024)

/* mapped at GUEST_BASE on Linux (host == guest), or inside a cfm_posix guest_base window on macOS arm64 */
static struct cfm_posix posix_state;
static struct cfm_host host;
static int windowed;
static uint32_t guest_base = GUEST_BASE;
static uint8_t *memory;
static unsigned completions;

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < guest_base || length > GUEST_SIZE || address - guest_base > GUEST_SIZE - length)
		return NULL;
	return cfm_posix_guest_to_host(&posix_state, address);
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
	return guest_base + 0x180;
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

#define AT(offset) (guest_base + (offset))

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

/* A unit that a screen's driver has (fake_video.h). The driver needs the parameter block up to csParam's first four bytes, 32 in all; a
   block that ends the guest's memory before that never reaches it. */
static void screen_driver(void)
{
	enum { PB_NEEDED = 32, WHOLE = GUEST_SIZE - PB_NEEDED, SHORT = GUEST_SIZE - PB_NEEDED + 4 };

	fake_video_count = 0;
	memset(memory, 0, GUEST_SIZE);
	classic_put32(memory, 0x12345678u);
	CHECK("Status of a screen's driver: it gets csCode and csParam", as_short(call("Status", (uint32_t)FAKE_VIDEO_REF, 8, AT(0))) == 0
		&& fake_video_count == 1 && fake_video_took(0, 1, 8, 0x12345678u));
	memset(memory, 0, GUEST_SIZE);
	classic_put16(memory + WHOLE + 24, (uint16_t)FAKE_VIDEO_REF);
	classic_put32(memory + WHOLE + 28, 0x9ABCDEF0u);
	CHECK("PBControlSync with a block at the end of guest memory reaches the driver", as_short(call("PBControlSync", AT(WHOLE), 0, 0))
		== FAKE_VIDEO_CONTROL_ERR && fake_video_count == 2 && fake_video_took(1, 0, 0, 0x9ABCDEF0u) && classic_get16(memory + WHOLE + 16) == 0xFFEF);
	memset(memory, 0, GUEST_SIZE);
	classic_put16(memory + SHORT + 24, (uint16_t)FAKE_VIDEO_REF);
	CHECK("one that has no room for csParam does not", as_short(call("PBControlSync", AT(SHORT), 0, 0)) == -22 && fake_video_count == 2);
}

static void devices(void)
{
	/* refNum -1 is unit 0, whose entry is empty, as PBStatusSync answers */
	CHECK("Status: empty unit", as_short(call("Status", (uint32_t)-1, 1, AT(0))) == -22);
	screen_driver();
	CHECK("DriverRemove", as_short(call("DriverRemove", (uint32_t)-5, 0, 0)) == -22);
	CHECK("DriverInstall", as_short(call("DriverInstall", 0, (uint32_t)-5, 0)) == -29);
	call("SetTimeout", 20, 0, 0);
	call("GetTimeout", AT(0), 0, 0);
	CHECK("GetTimeout gives SetTimeout's value", memory[0] == 0 && memory[1] == 20);
	CHECK("SoundDone", call("SoundDone", 0, 0, 0) == 1);
}

static void test_window_mode(void)
{
	uint32_t roundtrip = 0;

	CHECK("windowed guest_base is WIN_HINT", guest_base == WIN_HINT);
	CHECK("windowed guest translates to mapped memory",
		cfm_posix_guest_to_host(&posix_state, guest_base) == memory);
	CHECK("windowed host_to_guest round-trips base",
		cfm_posix_host_to_guest(&posix_state, memory, &roundtrip) && roundtrip == guest_base);
	CHECK("windowed host_to_guest round-trips end of GUEST_SIZE",
		cfm_posix_host_to_guest(&posix_state, memory + GUEST_SIZE - 1, &roundtrip)
		&& roundtrip == guest_base + GUEST_SIZE - 1);
	CHECK("windowed guest_to_host rejects end of window",
		cfm_posix_guest_to_host(&posix_state, (uint32_t)WIN_SIZE) == NULL);
	CHECK("windowed host_to_guest rejects pointer past window",
		!cfm_posix_host_to_guest(&posix_state, (uint8_t *)posix_state.guest_base + WIN_SIZE, &roundtrip));
	CHECK("guest() rejects below base, past GUEST_SIZE, and wraparound",
		guest(NULL, guest_base - 1, 1) == NULL
		&& guest(NULL, guest_base + GUEST_SIZE - 1, 2) == NULL
		&& guest(NULL, 0xFFFFFFFFu, 4) == NULL);
	CHECK("guest() accepts last valid byte",
		guest(NULL, guest_base + GUEST_SIZE - 1, 1) == memory + GUEST_SIZE - 1);
#ifdef __APPLE__
	{
		char perms[8];

		CHECK("mapped guest page has rw-p permissions via vm_region_64",
			strcmp(cfm_test_region_perms((uintptr_t)memory, perms), "rw-p") == 0);
		CHECK("unmapped window tail is PROT_NONE via vm_region_64",
			cfm_test_region_prot_none((uintptr_t)memory + 2 * (size_t)sysconf(_SC_PAGESIZE)));
	}
#endif
}

int main(void)
{
	unsigned i;

	if (cfm_test_probe_low_space(GUEST_BASE)) {
		cfm_posix_init(&posix_state, GUEST_BASE, NULL, &host);
		if (!host.map(host.ctx, CFM_PAGE_SIZE, &memory, &guest_base)
			|| guest_base != GUEST_BASE || memory != (uint8_t *)(uintptr_t)GUEST_BASE) {
			perror("mmap");
			return 1;
		}
	} else {
		windowed = 1;
		if (!cfm_posix_init_window(&posix_state, WIN_SIZE, WIN_HINT, NULL, &host)) {
			CHECK("windowed host init succeeds", 0);
			printf("FAIL: %d checks, %d failures\n", checks, failures);
			return 1;
		}
		CHECK("windowed host init succeeds", 1);
		if (!host.map(host.ctx, CFM_PAGE_SIZE, &memory, &guest_base)) {
			CHECK("windowed guest page map succeeds", 0);
			cfm_posix_destroy_window(&posix_state);
			printf("FAIL: %d checks, %d failures\n", checks, failures);
			return 1;
		}
		CHECK("windowed guest page map succeeds", 1);
		test_window_mode();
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
	if (windowed) {
		cfm_posix_destroy_window(&posix_state);
		CHECK("windowed destroy clears window_size and guest_base",
			posix_state.window_size == 0 && posix_state.guest_base == 0);
	}
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
