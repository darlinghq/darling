/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* Toolbox calls of the classic system that Darling has no subsystem for, answered as a system without it answers, so that a PowerPC program that
   imports them starts and finds that the hardware or the service is not there: the AppleTalk Manager (no MPP driver, noMPPErr), the Device Manager's
   unit table (empty), the Disk Initialization Package and the Edition Manager (not present), the Color Window Manager's window color tables
   (windows have none), and a few utilities and low-memory accessors that need no subsystem (Inside Macintosh: Networking, Devices, Files,
   Operating System Utilities, Imaging With QuickDraw). The bridge routine's contract is cfm_bridge.h's; a short is the low half of a register. */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_native.h"
#include "cfm_toolbox.h"

enum {
	NO_MPP_ERR = -94,      /* the AppleTalk driver (MPP) is not installed (Inside Macintosh: Networking, "Result Codes") */
	UNIT_TBL_FULL_ERR = -29,  /* a driver cannot be installed: there is no unit table to put it in (Inside Macintosh: Devices) */
	EDITION_MGR_INIT_ERR = -450,  /* the Edition Manager is not initialized (Inside Macintosh: Interapplication Communication, "Result Codes") */
	PARAM_ERR = -50,
	UNIMP_ERR = -4,         /* unimpErr: unimplemented core routine */
	HM_HELP_MANAGER_NOT_INITED = -855,  /* the Help menu is not set up (Inside Macintosh: More Macintosh Toolbox, "Help Manager") */
	SLOT_OOB_ERR = -300     /* smSlotOOBErr: the slot number is out of bounds (Inside Macintosh: Devices, "Slot Manager") */
};

/* ---- AppleTalk Manager: there is no MPP driver, so every call that needs it fails with noMPPErr ---- */

/* PLookupName, PRegisterName, PConfirmName, PRemoveName and PWriteDDP(abRecord, async) */
CFM_TOOLBOX_ROUTINE(cfm_tb_appletalk_no_driver)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)NO_MPP_ERR;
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
	*result = (uint32_t)(int32_t)PARAM_ERR;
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
	*result = (uint32_t)(int32_t)UNIT_TBL_FULL_ERR;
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
	*result = (uint32_t)(int32_t)EDITION_MGR_INIT_ERR;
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
	*result = (uint32_t)(int32_t)HM_HELP_MANAGER_NOT_INITED;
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
	*result = (uint32_t)(int32_t)UNIMP_ERR;
	return NULL;
}

/* Slot Manager calls: this system has no NuBus slots, so any slot is out of bounds (smSlotOOBErr) */
CFM_TOOLBOX_ROUTINE(cfm_tb_slot_out_of_bounds)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)SLOT_OOB_ERR;
	return NULL;
}
