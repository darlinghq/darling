/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Toolbox calls of the classic system that Darling has no subsystem for, answered as a system without it answers, so that a PowerPC program that
   imports them starts and finds that the hardware or the service is not there: the AppleTalk Manager (no MPP driver, noMPPErr), the Device Manager's
   unit table (empty), the Disk Initialization Package and the Edition Manager (not present), the Color Window Manager's window color tables
   (windows have none), and a few utilities and low-memory accessors that need no subsystem (Inside Macintosh: Networking, Devices, Files,
   Operating System Utilities, Imaging With QuickDraw). The bridge routine's contract is cfm_bridge.h's; a short is the low half of a register. */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "classic_appfiles.h"
#include "cfm_bridge.h"
#include "cfm_host.h"
#include "cfm_native.h"
#include "cfm_toolbox.h"

/* The result codes, by their names and values in CarbonCore's MacErrors.h (not included: the host tests build this file without Darling's headers;
   check_classic_absent.c compares the results with that header) */
enum {
	noMPPErr = -3102,      /* the AppleTalk driver (MPP) is not installed (Inside Macintosh: Networking, "Result Codes") */
	unitTblFullErr = -29,  /* a driver cannot be installed: there is no unit table to put it in (Inside Macintosh: Devices) */
	editionMgrInitErr = -450,  /* the Edition Manager is not initialized (Inside Macintosh: Interapplication Communication, "Result Codes") */
	paramErr = -50,
	unimpErr = -4,         /* unimplemented core routine */
	hmHelpManagerNotInited = -855,  /* the Help menu is not set up (Inside Macintosh: More Macintosh Toolbox, "Help Manager") */
	smSlotOOBErr = -337,   /* the slot number is out of bounds (Inside Macintosh: Devices, "Slot Manager") */
	smNoMoresRsrcs = -344, /* a search has no further sResource, which ends a caller's loop (the same chapter) */
	qErr = -1,             /* the element is not in the queue (Inside Macintosh: Operating System Utilities) */
	openErr = -23,         /* the driver cannot be opened (Inside Macintosh: Devices) */
	nsDrvErr = -56,        /* no such drive (Inside Macintosh: Files) */
	ADB_FAILED = -1,       /* ADBOp's result when it cannot queue the command (Inside Macintosh: Devices, "ADB Manager") */
	nrNotFoundErr = -2539  /* the Name Registry has no such entry or property */
};

/* ---- AppleTalk Manager: there is no MPP driver, so every call that needs it fails with noMPPErr ---- */

/* PLookupName, PRegisterName, PConfirmName, PRemoveName and PWriteDDP(abRecord, async) */
CFM_TOOLBOX_ROUTINE(cfm_tb_appletalk_no_driver)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)noMPPErr;
	return NULL;
}

/* NBPSetEntity(buffer, nbpObject, nbpType, nbpZone): the three names (Pascal strings of at most 32 characters) are packed one after the other in the
   buffer, as an entity name goes into a name binding packet; no driver is needed */
CFM_TOOLBOX_ROUTINE(cfm_tb_nbp_set_entity)
{
	uint32_t out = args[0], i;
	uint8_t *dst;

	(void)result;
	if (out == 0 || env->guest == NULL)
		return NULL;
	for (i = 1; i <= 3; i++) {
		const uint8_t *name = args[i] != 0 ? env->guest(env->ctx, args[i], 1) : NULL;
		uint32_t length = name != NULL && name[0] <= 32 ? name[0] : 0;

		if (name != NULL && length > 0)
			name = env->guest(env->ctx, args[i], 1 + length);
		dst = env->guest(env->ctx, out, 1 + length);
		if (dst == NULL)
			return NULL;
		dst[0] = (uint8_t)length;
		if (length > 0 && name != NULL)
			memcpy(dst + 1, name + 1, length);
		out += 1 + length;
	}
	return NULL;
}

/* NBPExtract(theBuffer, numInBuf, whichOne, abEntity, address): the buffer of a lookup holds the entities that were found, and no lookup can be
   made, so there is none to extract: paramErr for a position beyond the (empty) buffer */
CFM_TOOLBOX_ROUTINE(cfm_tb_nbp_extract)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)paramErr;
	return NULL;
}

/* NBPSetNTE and BuildDDPwds only fill records that the driver would take; with no driver there is nothing that reads them */
CFM_TOOLBOX_ROUTINE(cfm_tb_nothing_to_fill)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* ---- Device Manager ---- */

/* GetDCtlEntry(refNum): the handle of a driver's device control entry; the unit table is empty, so there is none: NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_dctl_entry)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* DrvrInstall(drvrHandle, refNum): the unit table has no place for a driver */
CFM_TOOLBOX_ROUTINE(cfm_tb_drvr_install)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)unitTblFullErr;
	return NULL;
}

/* ---- Disk Initialization Package: no disk is ever unreadable or uninitialized here, so the package is never asked for ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_di_load)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* DIBadMount(where, evtMessage): the user is asked what to do with a disk that cannot be read; there is no such disk, so noErr */
CFM_TOOLBOX_ROUTINE(cfm_tb_di_bad_mount)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* ---- Edition Manager (Publish and Subscribe): not present ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_init_edition_pack_version)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)editionMgrInitErr;
	return NULL;
}

/* ---- Color Window Manager ---- */

/* SetWinColor(theWindow, newColorTable): the window color table of a window; the windows here keep none, and the Window Manager draws them in
   the standard colors, so the table is accepted and has no effect */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_win_color)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* ---- Utilities ---- */

/* AngleFromSlope(slope): the angle in degrees, clockwise from 12 o'clock, of a line whose slope is Dx/Dy (a Fixed), reduced modulo 180 (Inside
   Macintosh: Operating System Utilities, "Math Functions"); the book allows an error of one degree, this one is within a half */
CFM_TOOLBOX_ROUTINE(cfm_tb_angle_from_slope)
{
	double slope = (double)(int32_t)args[0] / 65536.0;
	double angle = atan(-slope) * 180.0 / 3.14159265358979323846;  /* a line that goes up to the right (Dy < 0, Dx > 0) has a negative slope and an angle below 90 */
	long degrees = lround(angle);

	(void)env;
	while (degrees < 0)
		degrees += 180;
	*result = (uint32_t)(degrees % 180);
	return NULL;
}

/* DeltaPoint(ptA, ptB): a long whose high word is the vertical and whose low word the horizontal difference ptA - ptB (a Point is a register, v in
   the high half); the book (Inside Macintosh: Imaging With QuickDraw, "Point") describes the point as a long of the two coordinates */
CFM_TOOLBOX_ROUTINE(cfm_tb_delta_point)
{
	int32_t v = (int32_t)(int16_t)(args[0] >> 16) - (int32_t)(int16_t)(args[1] >> 16);
	int32_t h = (int32_t)(int16_t)args[0] - (int32_t)(int16_t)args[1];

	(void)env;
	*result = (uint32_t)(uint16_t)v << 16 | (uint16_t)h;
	return NULL;
}

/* ---- Help Manager ---- */

/* HMGetHelpMenuHandle(mh): the handle of the application's Help menu. Darling's Menu Manager sets no Help menu up for a classic program, which
   is the case that Inside Macintosh: More Macintosh Toolbox, "Help Manager", gives hmHelpManagerNotInited (-855, "Help menu not set up") for;
   *mh is left NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_hm_get_help_menu_handle)
{
	uint8_t *out = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 4) : NULL;

	if (out != NULL)
		memset(out, 0, 4);
	*result = (uint32_t)(int32_t)hmHelpManagerNotInited;
	return NULL;
}

/* ---- Low-memory accessors for globals that the classic layer does not keep for a PowerPC program: each is kept here, where the setter and the
   getter agree (the Toolbox does not read these) ---- */

static uint32_t g_te_scrap_handle, g_te_scrap_length;
static uint8_t g_sevt_enb = 1;  /* the Desk Manager's SEvtEnb: system events are on at the start */

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_te_scrp_handle)
{
	(void)env; (void)args;
	*result = g_te_scrap_handle;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_te_scrp_handle)
{
	(void)env;
	g_te_scrap_handle = args[0];
	*result = args[0];
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_te_scrp_length)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)(int16_t)g_te_scrap_length;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_te_scrp_length)
{
	(void)env;
	g_te_scrap_length = args[0] & 0xFFFFu;
	*result = args[0];
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sevt_enb)
{
	(void)env; (void)args;
	*result = g_sevt_enb;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_sevt_enb)
{
	(void)env;
	g_sevt_enb = (uint8_t)args[0];
	*result = args[0];
	return NULL;
}

/* LMGetEventQueue: the queue header of the operating system's event queue (qFlags, qHead, qTail: 10 bytes); the program's events are Carbon's, so the
   queue a program sees is an empty one */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_event_queue)
{
	static uint8_t header[10] __attribute__((aligned(4)));

	(void)env; (void)args;
	memset(header, 0, sizeof header);
	*result = (uint32_t)(uintptr_t)header;
	return NULL;
}

/* The file control block table and the volume control block queue are the File Manager's (CarbonCore): the pointer to a table that is made from
   the open forks as PBGetFCBInfo reports them */
#ifdef __APPLE__
#define WEAK __attribute__((weak_import))
#else
#define WEAK __attribute__((weak))
#endif
/* (the launcher has it; a host test of the bridge does not, and then there are no tables) */
cfm_native_fn cfm_native_find_in_toolbox(void *ctx, const char *name) WEAK;

static uint32_t file_manager_table(const struct cfm_bridge_env *env, const char *name)
{
	void *(*get)(void);

	if (cfm_native_find_in_toolbox == NULL || env->host == NULL)
		return 0;
	get = (void *(*)(void))cfm_native_find_in_toolbox((void *)(uintptr_t)env->host, name);
	return get != NULL ? (uint32_t)(uintptr_t)get() : 0;
}

/* LMGetFCBSPtr: the file control block table, whose first word is its length and in which the block of an open fork is at its reference number
   (Inside Macintosh: Files, "File Control Blocks") */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_fcbs_ptr)
{
	(void)args;
	*result = file_manager_table(env, "_FSGetFCBTable");
	return NULL;
}

/* LMGetVCBQHdr and GetVCBQHdr: the header of the queue of volume control blocks (Inside Macintosh: Files, "Volume Control Blocks") */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vcb_q_hdr)
{
	(void)args;
	*result = file_manager_table(env, "_FSGetVCBQHdr");
	return NULL;
}

/* GetDrvQHdr: the header of the drive queue, which has an element for each volume (Inside Macintosh: Files, "The Drive Queue") */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_drv_q_hdr)
{
	(void)args;
	*result = file_manager_table(env, "_FSGetDrvQHdr");
	return NULL;
}

/* A PowerPC program has no A5 world (Mac OS Runtime Architectures): CurrentA5 is 0, as SetCurrentA5 reports */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_current_a5)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* ---- Services of the classic system that this one does not have (Comm Toolbox, NetSprocket, the Slot Manager,
   playing a file with the Sound Manager): the call says so with unimpErr, the result of an unimplemented core routine (Inside Macintosh:
   Operating System Utilities, "Result Codes"), or with the answer of a system that has none of what the call works on ---- */

/* An OSErr call of a service that is not there: unimpErr */
CFM_TOOLBOX_ROUTINE(cfm_tb_unimplemented)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)unimpErr;
	return NULL;
}

/* Slot Manager calls that name a slot: this system has no NuBus slots, so any slot is out of bounds (smSlotOOBErr) */
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_out_of_bounds)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)smSlotOOBErr;
	return NULL;
}

/* SGetSRsrc and SGetTypeSRsrc search for an sResource and there is none: smNoMoresRsrcs, the end of a search */
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_no_more_resources)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)smNoMoresRsrcs;
	return NULL;
}

/* ---- Communications Resource Manager, Disk Initialization, Start Manager, shutdown, ADB, disk drivers, Display Manager ---- */

/* The header of an OS queue with nothing in it (qFlags, qHead, qTail: 10 bytes), which a program may walk */
static uint32_t empty_queue(uint8_t header[10])
{
	memset(header, 0, 10);
	return (uint32_t)(uintptr_t)header;
}

/* CRMGetHeader: the queue of communications resources; no tool or port registers one here */
CFM_TOOLBOX_ROUTINE(cfm_tb_crm_get_header)
{
	static uint8_t header[10] __attribute__((aligned(4)));

	(void)env; (void)args;
	*result = empty_queue(header);
	return NULL;
}

/* CRMRemove(crmReqPtr): the record is not in the (empty) queue */
CFM_TOOLBOX_ROUTINE(cfm_tb_crm_remove)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)qErr;
	return NULL;
}

/* CMGetToolName(procID, name): there is no connection tool, so no number names one and the name is empty */
CFM_TOOLBOX_ROUTINE(cfm_tb_cm_get_tool_name)
{
	uint8_t *name = args[1] != 0 && env->guest != NULL ? env->guest(env->ctx, args[1], 1) : NULL;

	(void)result;
	if (name != NULL)
		name[0] = 0;
	return NULL;
}

/* DIFormat, DIVerify and DIZero(drvNum, ...): no drive here can be initialized; DiskEject and DriveStatus likewise name no drive */
CFM_TOOLBOX_ROUTINE(cfm_tb_no_such_drive)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)nsDrvErr;
	return NULL;
}

/* SetTagBuffer: there are no tagged disks, so there is nothing to do */
CFM_TOOLBOX_ROUTINE(cfm_tb_no_error)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* RAMSDOpen(whichPort): there is no serial port to open the RAM serial driver for */
CFM_TOOLBOX_ROUTINE(cfm_tb_ram_sd_open)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)openErr;
	return NULL;
}

/* ADBOp(data, compRout, buffer, commandNum): the command cannot be queued, so the completion routine is not awaited */
CFM_TOOLBOX_ROUTINE(cfm_tb_adb_op)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)ADB_FAILED;
	return NULL;
}

/* GetDefaultStartup(paramBlock): the default startup device record, 4 bytes; none has been chosen */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_default_startup)
{
	uint8_t *record = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 4) : NULL;

	(void)result;
	if (record != NULL)
		memset(record, 0, 4);
	return NULL;
}

/* GetOSDefault(paramBlock): a reserved byte and the operating system type, 1 for the Macintosh system (Inside Macintosh: Devices, "Start Manager") */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_default)
{
	uint8_t *record = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 2) : NULL;

	(void)result;
	if (record != NULL) {
		record[0] = 0;
		record[1] = 1;
	}
	return NULL;
}

/* ---- Segment Loader: the documents a PowerPC program that takes no high-level events was opened with ---- */

/* CountAppFiles(VAR message, VAR count) */
CFM_TOOLBOX_ROUTINE(cfm_tb_count_app_files)
{
	uint32_t length;
	const uint8_t *info = classic_appfiles(env->host, &length);
	unsigned i;

	(void)result;
	for (i = 0; i < 2; i++) {
		uint8_t *p = args[i] != 0 && env->guest != NULL ? env->guest(env->ctx, args[i], 2) : NULL;

		if (p != NULL)
			memcpy(p, info + 2 * i, 2);
	}
	return NULL;
}

/* The record of the file with the index, counted from 1, or NULL */
static uint8_t *app_file(const struct cfm_bridge_env *env, uint32_t index)
{
	uint32_t length, i;
	uint8_t *info = classic_appfiles(env->host, &length), *record = info + 4;

	index &= 0xFFFF;
	if (index == 0 || index > (uint32_t)((info[2] << 8) | info[3]))
		return NULL;
	for (i = 1; i < index; i++)
		record += 8 + ((record[8] + 2) & ~1u);
	return record;
}

/* GetAppFiles(index, VAR theFile: AppFile): vRefNum, fType, versNum, fName */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_app_files)
{
	const uint8_t *record = app_file(env, args[0]);
	uint8_t *p;

	(void)result;
	if (record != NULL && args[1] != 0 && env->guest != NULL && (p = env->guest(env->ctx, args[1], 9u + record[8])) != NULL)
		memcpy(p, record, 9u + record[8]);
	return NULL;
}

/* ClrAppFiles(index): the program is done with the file, whose type is set to 0 */
CFM_TOOLBOX_ROUTINE(cfm_tb_clr_app_files)
{
	uint8_t *record = app_file(env, args[0]);

	(void)result;
	if (record != NULL)
		memset(record + 2, 0, 4);
	return NULL;
}

/* ---- Operating System Utilities ---- */

/* MakeDataExecutable(baseAddress, length): the instruction cache is brought up to date with what was stored there */
CFM_TOOLBOX_ROUTINE(cfm_tb_make_data_executable)
{
	(void)result;
	if (env->host != NULL && env->host->flush != NULL && args[1] != 0)
		env->host->flush(env->host->ctx, args[0], args[1]);
	return NULL;
}

/* Environs(VAR rom, VAR machine): ROM version $75, that of the Macintosh Plus ROM, and machine 1, a Macintosh and not a Macintosh XL
   (Inside Macintosh volume II, "Operating System Utilities"; volume IV for the version) */
CFM_TOOLBOX_ROUTINE(cfm_tb_environs)
{
	static const uint16_t values[2] = { 0x75, 1 };
	unsigned i;

	(void)result;
	for (i = 0; i < 2; i++) {
		uint8_t *p = args[i] != 0 && env->guest != NULL ? env->guest(env->ctx, args[i], 2) : NULL;

		if (p != NULL) {
			p[0] = (uint8_t)(values[i] >> 8);
			p[1] = (uint8_t)values[i];
		}
	}
	return NULL;
}

/* GetMMUMode: true32b (1), the addresses are 32 bits wide */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_mmu_mode)
{
	(void)env; (void)args;
	*result = 1;
	return NULL;
}

/* GetFSQHdr: the file system queue; every file call completes before it returns, so it is empty */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_fs_q_hdr)
{
	static uint8_t header[10] __attribute__((aligned(4)));

	(void)env; (void)args;
	*result = empty_queue(header);
	return NULL;
}

/* ---- DriverServicesLib: what CarbonCore does not export (Designing PCI Cards and Drivers for Power Macintosh Computers) ---- */

/* DelayForHardware(duration) and DelayFor(duration): a positive Duration is in milliseconds, a negative one in microseconds */
CFM_TOOLBOX_ROUTINE(cfm_tb_delay_duration)
{
	int32_t duration = (int32_t)args[0];
	uint64_t ns = duration >= 0 ? (uint64_t)duration * 1000000u : (uint64_t)-(int64_t)duration * 1000u;
	struct timespec left = { (time_t)(ns / 1000000000u), (long)(ns % 1000000000u) };

	(void)env;
	while (nanosleep(&left, &left) != 0 && errno == EINTR)
		;
	*result = 0;
	return NULL;
}

/* SynchronizeIO: the stores made so far are complete before the ones that follow */
CFM_TOOLBOX_ROUTINE(cfm_tb_synchronize_io)
{
	(void)env; (void)args; (void)result;
	__sync_synchronize();
	return NULL;
}

/* BlockCopy(source, destination, byteCount): the ranges may overlap, as for BlockMoveData */
CFM_TOOLBOX_ROUTINE(cfm_tb_block_copy)
{
	uint8_t *from, *to;

	(void)result;
	if (args[2] == 0 || env->guest == NULL)
		return NULL;
	from = env->guest(env->ctx, args[0], args[2]);
	to = env->guest(env->ctx, args[1], args[2]);
	if (from == NULL || to == NULL)
		return "BlockCopy: a range is not guest memory";
	memmove(to, from, args[2]);
	return NULL;
}

/* GetLogicalPageSize: the 4096-byte page of a PowerPC */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_logical_page_size)
{
	(void)env; (void)args;
	*result = 4096;
	return NULL;
}

/* ---- NameRegistryLib: a registry with no entries (the machine has no expansion devices to describe). A RegistryEntryID is 16 bytes ---- */

enum { ENTRY_ID_SIZE = 16 };

static uint8_t *entry_id(const struct cfm_bridge_env *env, uint32_t address)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, ENTRY_ID_SIZE) : NULL;
}

/* RegistryEntryIDInit(id) and RegistryEntryIDDispose(id): the invalid ID, all zero */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_init)
{
	uint8_t *id = entry_id(env, args[0]);

	if (id != NULL)
		memset(id, 0, ENTRY_ID_SIZE);
	*result = 0;
	return NULL;
}

/* RegistryEntryIDCopy(source, destination) */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_copy)
{
	uint8_t *from = entry_id(env, args[0]), *to = entry_id(env, args[1]);

	if (from != NULL && to != NULL)
		memmove(to, from, ENTRY_ID_SIZE);
	*result = 0;
	return NULL;
}

/* RegistryEntryIDCompare(a, b): a Boolean; a NIL pointer stands for the invalid ID */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_entry_id_compare)
{
	static const uint8_t invalid[ENTRY_ID_SIZE];
	const uint8_t *a = entry_id(env, args[0]), *b = entry_id(env, args[1]);

	*result = memcmp(a != NULL ? a : invalid, b != NULL ? b : invalid, ENTRY_ID_SIZE) == 0;
	return NULL;
}

/* RegistryEntryIterateCreate(cookie): an iterator over no entries; RegistryEntryIterateDispose(cookie) has nothing to free */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_iterate_create)
{
	uint8_t *cookie = args[0] != 0 && env->guest != NULL ? env->guest(env->ctx, args[0], 4) : NULL;

	if (cookie != NULL)
		memset(cookie, 0, 4);
	*result = 0;
	return NULL;
}

/* RegistryEntryIterate(cookie, relationship, foundEntry, done) and RegistryEntrySearch(cookie, relationship, foundEntry, done, ...): done at once */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_iterate)
{
	uint8_t *done = args[3] != 0 && env->guest != NULL ? env->guest(env->ctx, args[3], 1) : NULL;

	if (done != NULL)
		*done = 1;
	*result = 0;
	return NULL;
}

/* RegistryCStrEntryLookup, RegistryPropertyGet and RegistryPropertyGetSize: there is no such entry or property */
CFM_TOOLBOX_ROUTINE(cfm_tb_registry_not_found)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)nrNotFoundErr;
	return NULL;
}

/* ---- PCILib: the Expansion Manager's configuration space calls with no PCI bus ---- */

/* A read of a device that is not there returns all ones (PCI Local Bus Specification, master abort), with unimpErr */
static const char *config_read(const struct cfm_bridge_env *env, uint32_t address, uint32_t size, uint32_t *result)
{
	uint8_t *value = address != 0 && env->guest != NULL ? env->guest(env->ctx, address, size) : NULL;

	if (value != NULL)
		memset(value, 0xFF, size);
	*result = (uint32_t)(int32_t)unimpErr;
	return NULL;
}

/* ExpMgrConfigReadByte, ...Word and ...Long(node, configAddr, valuePtr) */
CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_byte)
{
	return config_read(env, args[2], 1, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_word)
{
	return config_read(env, args[2], 2, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_config_read_long)
{
	return config_read(env, args[2], 4, result);
}
