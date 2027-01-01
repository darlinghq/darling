/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The calls of cfm_classic_absent.c through the bridge table (cfm_bridge_find), on a fake guest memory of 256 bytes at a fixed address: the
   AppleTalk calls fail with noMPPErr, NBPSetEntity packs the three names, AngleFromSlope and DeltaPoint give the book's values, the Device Manager has
   no entry, and a low-memory accessor gives back what its setter was given. */
#include <CarbonCore/MacErrors.h>

#include "cfm_bridge.h"
#include "cfm_test.h"
#include "classic_toolbox.h"

enum { GUEST_BASE = 0x20000u, GUEST_SIZE = 256 };

static uint8_t memory[GUEST_SIZE];

static uint8_t *guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < GUEST_BASE || length > GUEST_SIZE || address - GUEST_BASE > GUEST_SIZE - length)
		return NULL;
	return memory + (address - GUEST_BASE);
}

/* the result r3 of the routine called name with the arguments, or an invalid value if there is no such routine or it refuses */
static uint32_t call_in(const char *library, const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
	const struct cfm_bridge_routine *r = cfm_bridge_find(library, name);
	struct cfm_bridge_env env = { .guest = guest, .classic = classic_tb_process() };
	uint32_t args[CFM_BRIDGE_ARGS] = { a0, a1, a2, a3 }, result = a0;

	if (r == NULL || r->fn == NULL || r->fn(&env, args, &result) != NULL) {
		printf("no result from %s\n", name);
		failures++;
		return 0xDEADBEEFu;
	}
	return result;
}

static uint32_t call(const char *name, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
{
	return call_in("InterfaceLib", name, a0, a1, a2, a3);
}

static int16_t as_short(uint32_t r)
{
	return (int16_t)r;
}

int main(void)
{
	static const char *const appletalk[] = { "PLookupName", "PRegisterName", "PConfirmName", "PRemoveName", "PWriteDDP" };
	unsigned i;
	uint32_t point_a = (uint32_t)(10 & 0xFFFF) << 16 | (uint32_t)(3 & 0xFFFF), point_b = (uint32_t)(4 & 0xFFFF) << 16 | (uint32_t)(5 & 0xFFFF);

	for (i = 0; i < sizeof appletalk / sizeof appletalk[0]; i++)
		CHECK(appletalk[i], as_short(call(appletalk[i], 0, 0, 0, 0)) == noMPPErr);
	CHECK("NBPExtract beyond an empty buffer: paramErr", as_short(call("NBPExtract", 0, 0, 1, 0)) == paramErr);

	/* NBPSetEntity(buffer, object, type, zone): three Pascal strings, one after the other */
	memset(memory, 0xEE, sizeof memory);
	memory[0x40] = 3; memcpy(memory + 0x41, "Bob", 3);
	memory[0x50] = 2; memcpy(memory + 0x51, "Mc", 2);
	memory[0x60] = 1; memcpy(memory + 0x61, "*", 1);
	call("NBPSetEntity", GUEST_BASE, GUEST_BASE + 0x40, GUEST_BASE + 0x50, GUEST_BASE + 0x60);
	CHECK("NBPSetEntity packs the object", memory[0] == 3 && memcmp(memory + 1, "Bob", 3) == 0);
	CHECK("NBPSetEntity packs the type after it", memory[4] == 2 && memcmp(memory + 5, "Mc", 2) == 0);
	CHECK("NBPSetEntity packs the zone after that", memory[7] == 1 && memory[8] == '*');

	/* the debugger calls return at once (no debugger is installed): the routine exists and refuses nothing */
	CHECK("SysBreak", call("SysBreak", 0, 0, 0, 0) != 0xDEADBEEFu);
	CHECK("SysBreakStr", call("SysBreakStr", GUEST_BASE, 0, 0, 0) != 0xDEADBEEFu);
	CHECK("SysBreakFunc", call("SysBreakFunc", GUEST_BASE, 0, 0, 0) != 0xDEADBEEFu);
	/* HMGetHelpMenuHandle: no Help menu is set up (hmHelpManagerNotInited) and the menu handle is NIL */
	memset(memory, 0xEE, sizeof memory);
	CHECK("HMGetHelpMenuHandle: hmHelpManagerNotInited", as_short(call("HMGetHelpMenuHandle", GUEST_BASE, 0, 0, 0)) == hmHelpManagerNotInited);
	CHECK("HMGetHelpMenuHandle leaves the handle NIL", memory[0] == 0 && memory[1] == 0 && memory[2] == 0 && memory[3] == 0);
	CHECK("HMGetHelpMenuHandle with no place for the handle", as_short(call("HMGetHelpMenuHandle", 0, 0, 0, 0)) == hmHelpManagerNotInited);
	/* GetCWMgrPort is GetWMgrPort's routine: the Window Manager port is one CGrafPort */
	CHECK("GetCWMgrPort is served as GetWMgrPort is", cfm_bridge_find("InterfaceLib", "GetCWMgrPort") != NULL
		&& cfm_bridge_find("InterfaceLib", "GetCWMgrPort")->fn == cfm_bridge_find("InterfaceLib", "GetWMgrPort")->fn);

	/* AngleFromSlope: clockwise from 12 o'clock, modulo 180, slope = Dx/Dy (Inside Macintosh: Operating System Utilities) */
	CHECK("slope 0 is vertical: 0", call("AngleFromSlope", 0, 0, 0, 0) == 0);
	CHECK("slope -1 (up and to the right) is 45", call("AngleFromSlope", (uint32_t)-65536, 0, 0, 0) == 45);
	CHECK("slope 1 (down and to the right) is 135", call("AngleFromSlope", 65536, 0, 0, 0) == 135);
	CHECK("a very large slope is horizontal: 90", call("AngleFromSlope", 0x7FFFFFFFu, 0, 0, 0) == 90);

	/* DeltaPoint(a, b): vertical difference in the high word, horizontal in the low one */
	CHECK("DeltaPoint", call("DeltaPoint", point_a, point_b, 0, 0) == ((uint32_t)6 << 16 | (uint16_t)(-2)));

	CHECK("GetDCtlEntry gives NIL", call("GetDCtlEntry", (uint32_t)-5, 0, 0, 0) == 0);
	CHECK("DrvrInstall: unitTblFullErr", as_short(call("DrvrInstall", 0, (uint32_t)-5, 0, 0)) == unitTblFullErr);
	CHECK("InitEditionPackVersion: editionMgrInitErr", as_short(call("InitEditionPackVersion", 1, 0, 0, 0)) == editionMgrInitErr);

	CHECK("TEScrpLength is 0 at the start", call("LMGetTEScrpLength", 0, 0, 0, 0) == 0);
	call("LMSetTEScrpLength", 0x1234, 0, 0, 0);
	CHECK("TEScrpLength gives back what was set", call("LMGetTEScrpLength", 0, 0, 0, 0) == 0x1234);
	call("LMSetTEScrpHandle", 0x00ABCDE0, 0, 0, 0);
	CHECK("TEScrpHandle gives back what was set", call("LMGetTEScrpHandle", 0, 0, 0, 0) == 0x00ABCDE0);
	CHECK("SEvtEnb is on at the start", call("LMGetSEvtEnb", 0, 0, 0, 0) == 1);
	call("LMSetSEvtEnb", 0, 0, 0, 0);
	CHECK("SEvtEnb gives back what was set", call("LMGetSEvtEnb", 0, 0, 0, 0) == 0);
	CHECK("CurrentA5 is 0 for a PowerPC program", call("LMGetCurrentA5", 0, 0, 0, 0) == 0);

	/* the services that are not there */
	CHECK("InitCM: unimpErr", as_short(call("InitCM", 0, 0, 0, 0)) == unimpErr);
	CHECK("CMNew gives NIL", call("CMNew", 1, 2, 3, 4) == 0);
	CHECK("SGetSRsrc: smNoMoresRsrcs", as_short(call("SGetSRsrc", 0, 0, 0, 0)) == smNoMoresRsrcs);
	CHECK("SGetTypeSRsrc: smNoMoresRsrcs", as_short(call("SGetTypeSRsrc", 0, 0, 0, 0)) == smNoMoresRsrcs);
	CHECK("SVersion: smSlotOOBErr", as_short(call("SVersion", 0, 0, 0, 0)) == smSlotOOBErr);
	CHECK("SGetBlock: smSlotOOBErr", as_short(call("SGetBlock", 0, 0, 0, 0)) == smSlotOOBErr);
	CHECK("SFindStruct: smSlotOOBErr", as_short(call("SFindStruct", 0, 0, 0, 0)) == smSlotOOBErr);
	CHECK("POpenATPSkt: noMPPErr", as_short(call("POpenATPSkt", 0, 0, 0, 0)) == noMPPErr);
	/* the AppleTalk driver is not installed: the socket and zone calls say noMPPErr, and IsMPPOpen says false */
	CHECK("POpenSkt: noMPPErr", as_short(call("POpenSkt", 0, 0, 0, 0)) == noMPPErr);
	CHECK("GetZoneList: noMPPErr", as_short(call("GetZoneList", 0, 0, 0, 0)) == noMPPErr);
	CHECK("GetMyZone: noMPPErr", as_short(call("GetMyZone", 0, 0, 0, 0)) == noMPPErr);
	CHECK("IsMPPOpen: false", (call("IsMPPOpen", 0, 0, 0, 0) & 0xFFu) == 0);
	/* the Communications Toolbox is not there, so no connection exists to act on */
	CHECK("CMReset: unimpErr", as_short(call("CMReset", 0, 0, 0, 0)) == unimpErr);
	CHECK("CMIOKill: unimpErr", as_short(call("CMIOKill", 0, 0, 0, 0)) == unimpErr);
	CHECK("CMGetUserData gives 0", call("CMGetUserData", 0, 0, 0, 0) == 0);
	CHECK("CMSetUserData is served", call("CMSetUserData", 0, 5, 0, 0) != 0xDEADBEEFu);
	CHECK("CMActivate is served", call("CMActivate", 0, 1, 0, 0) != 0xDEADBEEFu);
	CHECK("CMResume is served", call("CMResume", 0, 1, 0, 0) != 0xDEADBEEFu);
	CHECK("CMEvent is served", call("CMEvent", 0, GUEST_BASE, 0, 0) != 0xDEADBEEFu);
	CHECK("CMAbort: unimpErr", as_short(call("CMAbort", 0, 0, 0, 0)) == unimpErr);
	CHECK("CMGetConnEnvirons: unimpErr", as_short(call("CMGetConnEnvirons", 0, 0, 0, 0)) == unimpErr);
	CHECK("CMSetConfig: an error", as_short(call("CMSetConfig", 0, GUEST_BASE, 0, 0)) < 0);
	CHECK("CMGetConfig gives NIL", call("CMGetConfig", 0, 0, 0, 0) == 0);
	CHECK("CMMenu: not a menu of a tool", (call("CMMenu", 0, 1, 1, 0) & 0xFFu) == 0);
	memory[0] = 0xEE;
	call("CMGetToolName", 1, GUEST_BASE, 0, 0);
	CHECK("CMGetToolName gives an empty name", memory[0] == 0);
	CHECK("CMIdle is served", call("CMIdle", 0, 0, 0, 0) != 0xDEADBEEFu);
	CHECK("SerStatus of a number that names no unit: badUnitErr", as_short(call("SerStatus", 5, 0, 0, 0)) == badUnitErr);
	CHECK("Control of a driver number in the unit table: unitEmptyErr", as_short(call("Control", (uint32_t)(int16_t)-6, 1, 0, 0)) == unitEmptyErr);
	CHECK("SerReset of a number that names no unit: badUnitErr", as_short(call("SerReset", 5, 0, 0, 0)) == badUnitErr);
	CHECK("NSpInitialize: unimpErr", as_short(call_in("NetSprocketLib", "NSpInitialize", 0, 0, 0, 0)) == unimpErr);
	CHECK("NSpDoModalJoinDialog: cancelled", call_in("NetSprocketLib", "NSpDoModalJoinDialog", 0, 0, 0, 0) == 0);
	CHECK("NewSection: editionMgrInitErr", as_short(call("NewSection", 0, 0, 0, 0)) == editionMgrInitErr);
	CHECK("SectionOptionsExpDialog: editionMgrInitErr", as_short(call("SectionOptionsExpDialog", 0, 0, 0, 0)) == editionMgrInitErr);
	CHECK("RAMSDOpen: openErr", as_short(call("RAMSDOpen", 0, 0, 0, 0)) == openErr);
	CHECK("SerSetBrk of a number that names no unit: badUnitErr", as_short(call("SerSetBrk", 5, 0, 0, 0)) == badUnitErr);
	CHECK("CRMRemove: qErr", as_short(call("CRMRemove", GUEST_BASE, 0, 0, 0)) == qErr);
	CHECK("DIFormat: nsDrvErr", as_short(call("DIFormat", 3, 0, 0, 0)) == nsDrvErr);
	CHECK("ADBOp: not queued", as_short(call("ADBOp", 0, 0, 0, 0)) == -1);
	memset(memory, 0xEE, sizeof memory);
	call("CountAppFiles", GUEST_BASE, GUEST_BASE + 2, 0, 0);
	CHECK("CountAppFiles: appOpen and no files", memory[0] == 0 && memory[1] == 0 && memory[2] == 0 && memory[3] == 0);
	call("GetOSDefault", GUEST_BASE, 0, 0, 0);
	CHECK("GetOSDefault: the Macintosh system", memory[0] == 0 && memory[1] == 1);
	call("Environs", GUEST_BASE, GUEST_BASE + 2, 0, 0);
	CHECK("Environs", memory[0] == 0 && memory[1] == 0x75 && memory[2] == 0 && memory[3] == 1);
	CHECK("GetMMUMode: true32b", call("GetMMUMode", 0, 0, 0, 0) == 1);
	memcpy(memory + 0x20, "abcd", 4);
	call_in("DriverServicesLib", "BlockCopy", GUEST_BASE + 0x20, GUEST_BASE + 0x22, 4, 0);
	CHECK("BlockCopy of overlapping ranges", memcmp(memory + 0x22, "abcd", 4) == 0);
	CHECK("DelayForHardware of microseconds", call_in("DriverServicesLib", "DelayForHardware", (uint32_t)-10, 0, 0, 0) == 0);
	memset(memory, 0xEE, sizeof memory);
	call_in("NameRegistryLib", "RegistryEntryIDInit", GUEST_BASE, 0, 0, 0);
	CHECK("RegistryEntryIDInit gives the invalid ID", memory[0] == 0 && memory[15] == 0 && memory[16] == 0xEE);
	CHECK("the invalid ID equals NIL", call_in("NameRegistryLib", "RegistryEntryIDCompare", GUEST_BASE, 0, 0, 0) == 1);
	call_in("NameRegistryLib", "RegistryEntryIterate", GUEST_BASE, 0, GUEST_BASE + 0x20, GUEST_BASE + 0x40);
	CHECK("RegistryEntryIterate is done at once", memory[0x40] == 1);
	CHECK("RegistryCStrEntryLookup: nrNotFoundErr", as_short(call_in("NameRegistryLib", "RegistryCStrEntryLookup", 0, 0, 0, 0)) == nrNotFoundErr);
	memset(memory, 0, sizeof memory);
	CHECK("ExpMgrConfigReadWord: unimpErr", as_short(call_in("PCILib", "ExpMgrConfigReadWord", 0, 0, GUEST_BASE, 0)) == unimpErr);
	CHECK("and reads all ones", memory[0] == 0xFF && memory[1] == 0xFF && memory[2] == 0);
	/* QuickTime is the framework's own: the bridge has no routine for its movie calls */
	CHECK("EnterMovies is not bridged", cfm_bridge_find("QuickTimeLib", "EnterMovies") == NULL);
	CHECK("IsMovieDone is not bridged", cfm_bridge_find("QuickTimeLib", "IsMovieDone") == NULL);

	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
