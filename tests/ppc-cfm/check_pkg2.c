/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 2 (AppleTalk and Ethernet, Slot Manager) through the bridge table, on a fake guest memory of 256 bytes. The result
   codes are those of Inside Macintosh: Networking and the Slot Manager chapter of Inside Macintosh: Devices; GUESS ids are of
   cfm_pkg2_GUESS.tsv. */
#include "cfm_pkg2.h"
#include "cfm_test.h"

/* the package's rows, and an empty one that ends them */
static const struct cfm_bridge_routine rows[] = {
#include "cfm_pkg2_rows.inc"
	{ NULL, NULL, NULL },
};

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 256 };

static uint8_t memory[GUEST_SIZE];

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

/* the result of the routine called name, or an impossible value if there is no such routine or it refuses */
static int32_t call(const char *name, uint32_t a0, uint32_t a1)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find("InterfaceLib", name);
	struct cfm_bridge_env env = { .guest = guest };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1 }, result = a0;

	memset(memory, 0xEE, sizeof memory);
	if (r == NULL || r->fn == NULL || r->fn(&env, args, &result) != NULL) {
		printf("no result from %s\n", name);
		failures++;
		return 0x7FFFFFFF;
	}
	return (int32_t)result;
}

/* whether the length bytes at offset all are value */
static int filled(unsigned offset, unsigned length, uint8_t value)
{
	while (length-- > 0)
		if (memory[offset++] != value)
			return 0;
	return 1;
}

int main(void)
{
	/* a parameter block at GUEST_BASE: ioResult at 16 */
	static const char *const pb_at[] = { "PSendRequest", "PGetAppleTalkInfo", "ASPOpenSession", "AFPCommand", "AddNode", "GetLocalZones" };
	static const char *const pb_enet[] = { "EAttachPH", "EWrite", "ERead", "EGetInfo" };
	unsigned i;

	/* every row is what its import resolves to: no earlier row of the table has the same library and name */
	for (i = 0; rows[i].name != NULL; i++) {
		const struct cfm_bridge_routine *r = cfm_bridge_find(rows[i].library, rows[i].name);

		CHECK(rows[i].name, r != NULL && r->fn == rows[i].fn);
	}

	CHECK("GetNodeAddress: noMPPErr", call("GetNodeAddress", GUEST_BASE, GUEST_BASE + 4) == -3102);
	CHECK("GetNodeAddress: node and network are 0 (K2-1)", filled(0, 2, 0) && filled(4, 2, 0) && filled(2, 2, 0xEE) && filled(6, 2, 0xEE));
	CHECK("GetNodeAddress with NIL outputs", call("GetNodeAddress", 0, 0) == -3102 && filled(0, GUEST_SIZE, 0xEE));
	for (i = 0; i < sizeof pb_at / sizeof pb_at[0]; i++) {
		CHECK(pb_at[i], call(pb_at[i], GUEST_BASE, 1) == -3102);
		CHECK(pb_at[i], memory[16] == 0xF3 && memory[17] == 0xE2 && filled(0, 16, 0xEE) && filled(18, 8, 0xEE));
	}
	for (i = 0; i < sizeof pb_enet / sizeof pb_enet[0]; i++) {
		CHECK(pb_enet[i], call(pb_enet[i], GUEST_BASE, 0) == -28);
		CHECK(pb_enet[i], memory[16] == 0xFF && memory[17] == 0xE4);
	}
	CHECK("a NIL parameter block", call("PSendRequest", 0, 0) == -3102);
	CHECK("MPPOpen: portInUse (K2-4)", call("MPPOpen", 0, 0) == -97);
	CHECK("OpenXPP: portInUse", call("OpenXPP", GUEST_BASE, 0) == -97);
	CHECK("OpenXPP: no reference number", filled(0, 2, 0) && filled(2, 2, 0xEE));
	CHECK("IsATPOpen is false", call("IsATPOpen", 0, 0) == 0);
	CHECK("GetBridgeAddress: no router", call("GetBridgeAddress", 0, 0) == 0);
	CHECK("MPPClose", call("MPPClose", 0, 0) == 0);
	CHECK("LAPAddATQ (K2-5)", call("LAPAddATQ", GUEST_BASE, 0) == 0 && filled(0, GUEST_SIZE, 0xEE));

	CHECK("SReadByte: smNoMoresRsrcs", call("SReadByte", GUEST_BASE, 0) == -344);
	CHECK("SReadByte clears spResult only (K2-6)", filled(0, 4, 0) && filled(4, 52, 0xEE));
	CHECK("SGetCString: smNoMoresRsrcs, NIL string", call("SGetCString", GUEST_BASE, 0) == -344 && filled(0, 4, 0));
	CHECK("SNextSRsrc clears spsPointer", call("SNextSRsrc", GUEST_BASE, 0) == -344 && filled(0, 4, 0xEE) && filled(4, 4, 0) && filled(8, 48, 0xEE));
	CHECK("SReadPBSize clears spSize", call("SReadPBSize", GUEST_BASE, 0) == -344 && filled(8, 4, 0) && filled(0, 8, 0xEE));
	CHECK("SOffsetData clears spOffsetData", call("SOffsetData", GUEST_BASE, 0) == -344 && filled(12, 4, 0) && filled(0, 12, 0xEE));
	CHECK("SExec leaves the block", call("SExec", GUEST_BASE, 0) == -344 && filled(0, GUEST_SIZE, 0xEE));
	CHECK("SReadInfo: smEmptySlot", call("SReadInfo", GUEST_BASE, 0) == -300);
	CHECK("SFindDevBase: smEmptySlot, no base", call("SFindDevBase", GUEST_BASE, 0) == -300 && filled(0, 4, 0));
	CHECK("InsertSRTRec: smSlotOOBErr (K2-7)", call("InsertSRTRec", GUEST_BASE, 0) == -337);
	CHECK("SPtrToSlot: smBadsPtrErr", call("SPtrToSlot", GUEST_BASE, 0) == -346);
	CHECK("SIntInstall: noErr (K2-8)", call("SIntInstall", GUEST_BASE, 9) == 0);
	CHECK("InitSDeclMgr: noErr", call("InitSDeclMgr", GUEST_BASE, 0) == 0);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
