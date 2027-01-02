/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* InterfaceLib package 3: Power Manager, SCSI Manager, Data Access Manager, PPC Toolbox, Device Manager, Sound Driver.
   Bridge routines (CFM_TOOLBOX_ROUTINE, declared in cfm_pkg3.h, listed in cfm_pkg3_rows.inc). The machine is a desktop one with no
   Power Manager hardware, no SCSI bus, no database extension, no PPC Toolbox and no drivers, and every call answers as such a
   machine does. Sources: Inside Macintosh: Devices ("Power Manager", "SCSI Manager", "SCSI Manager 4.3", "Device Manager"),
   Inside Macintosh: Interapplication Communication ("Program-to-Program Communications Toolbox"), Inside Macintosh volume II
   ("The Sound Driver"), Inside Macintosh volume V ("The Start Manager", the startup timeout), and the result code values of
   CarbonCore's MacErrors.h. Choices the sources leave open are rows K3-* of cfm_pkg3_GUESS.tsv. A Boolean or byte result is
   the low byte of r3, a short its low half. */
#include <string.h>

#include "cfm_pkg3.h"

enum {
	SC_COMM_ERR = 2,                 /* scCommErr: no target answers */
	PM_BUSY_ERR = -13000,            /* pmBusyErr: the wakeup timer is not available (K3-5) */
	USER_CANCELED_ERR = -128,
	DB_PACK_NOT_INITED = -813,       /* rcDBPackNotInited */
	PPC_NOT_INIT_ERR = -900,         /* notInitErr */
	PPC_NO_GLOBALS_ERR = -904,       /* noGlobalsErr */
	PPC_NO_DEFAULT_USER_ERR = -922,  /* noDefaultUserErr */
	PPC_NO_USER_REC_ERR = -928,      /* noUserRecErr */
	SCSI_BUS_INVALID = -7869,        /* scsiBusInvalid */
	SCSI_TOO_MANY_BUSES = -7888      /* scsiTooManyBuses: the XPT registry has no room */
};

/* the length bytes of guest memory at address, or NULL (a NIL pointer, or no guest memory) */
static uint8_t *at(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	return address != 0 && env->guest != NULL ? env->guest(env->ctx, address, length) : NULL;
}

static void clear(const struct cfm_bridge_env *env, uint32_t address, uint32_t length)
{
	uint8_t *p = at(env, address, length);

	if (p != NULL)
		memset(p, 0, length);
}

static void be16(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

static const char *answer(uint32_t *result, int32_t value)
{
	*result = (uint32_t)value;
	return NULL;
}

/* Runs the procedure pointer that guest code gave with one parameter (NULL, or why it cannot be run) */
static const char *run_proc(const struct cfm_bridge_env *env, const char *routine, uint32_t proc, uint32_t parameter)
{
	uint32_t a[CFM_INVOKE_ARGS] = { parameter };
	const char *why;

	if ((why = cfm_tb_upp_to_thunk(env, routine, &proc)) != NULL)
		return why;
	if (env->call == NULL)
		return "this environment cannot run a completion routine";
	env->call(env->ctx, proc, a);
	return NULL;
}

/* ---- Power Manager ---- */

/* The procedures that switch hardware that is not there on or off, set timers that never run, or keep a queue that nothing walks */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_nothing)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* BatteryCount (no battery), GetBatteryVoltage (0.0 V, the book's answer for an absent battery), the timeouts (never, K3-3),
   GetIntModemInfo (no modem), GetSCSIDiskModeAddress (no SCSI disk mode), PMFeatures (none), PMSelectorCount (only selector 0, K3-4),
   IsProcessorCyclingEnabled, SetProcessorSpeed (false: the speed did not change) and HardDiskQInstall/Remove (noErr, K3-6) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_zero)
{
	(void)env; (void)args;
	return answer(result, 0);
}

/* HardDiskPowered (the disk spins), FullProcessorSpeed, IsAutoSlpControlDisabled, IsDimmingControlDisabled, IsSpindownDisabled: none of
   the power saving exists (K3-3) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_true)
{
	(void)env; (void)args;
	return answer(result, 1);
}

/* GetCPUSpeed, CurrentProcessorSpeed, MaximumProcessorSpeed: megahertz, from Gestalt's processor clock speed ('pclk', in hertz), so
   that both agree; 100 where Gestalt has no answer (K3-7) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_cpu_speed)
{
	uint32_t code, address, hertz = 0, a[CFM_INVOKE_ARGS] = { 0x70636C6Bu /* 'pclk' */ };
	uint8_t *p = NULL;

	(void)args;
	if (env->tb != NULL && env->tb->carbon != NULL && env->tb->scratch != NULL && env->call != NULL
		&& env->tb->carbon(env->tb->ctx, "Gestalt", &code) && (address = env->tb->scratch(env->tb->ctx, 4)) != 0
		&& (p = at(env, address, 4)) != NULL) {
		memset(p, 0, 4);
		a[1] = address;
		if ((int16_t)env->call(env->ctx, code, a) == 0)
			hertz = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
	}
	return answer(result, hertz >= 1000000u ? (int32_t)(hertz / 1000000u) : 100);
}

/* IdleUpdate: the value of Ticks at the time of the call */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_idle_update)
{
	uint32_t code, a[CFM_INVOKE_ARGS] = { 0 };

	(void)args;
	if (env->tb == NULL || env->tb->carbon == NULL || env->call == NULL || !env->tb->carbon(env->tb->ctx, "TickCount", &code))
		return "IdleUpdate: this environment cannot call Darling's TickCount";
	*result = env->call(env->ctx, code, a);
	return NULL;
}

/* BatteryStatus(VAR status, VAR power): on mains power (chargerConnBit only) and full (255), so that no low battery warning follows (K3-1) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_status)
{
	uint8_t *status = at(env, args[0], 1), *power = at(env, args[1], 1);

	if (status != NULL)
		*status = 0x01;
	if (power != NULL)
		*power = 255;
	return answer(result, 0);
}

/* ModemStatus(VAR status): no internal modem is installed; bit 1 is reserved and always set */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_modem_status)
{
	uint8_t *status = at(env, args[0], 1);

	if (status != NULL)
		*status = 0x02;
	return answer(result, 0);
}

/* GetScaledBatteryInfo(whichBattery, VAR info): a battery that is not installed has 0 in all 4 bytes */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_info)
{
	(void)result;
	clear(env, args[1], 4);
	return NULL;
}

/* GetBatteryTimes(whichBattery, VAR times): likewise, in all four longs */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_battery_times)
{
	(void)result;
	clear(env, args[1], 16);
	return NULL;
}

/* GetWakeupTimer(VAR time): no wakeup timer, so 0: wakeTime (4 bytes) and wakeEnabled (1) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_get_wakeup_timer)
{
	(void)result;
	clear(env, args[0], 5);
	return NULL;
}

/* GetWUTime(VAR time, VAR flag): an error on a machine without the wakeup timer, here with the timer off */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_get_wu_time)
{
	clear(env, args[0], 4);
	clear(env, args[1], 1);
	return answer(result, PM_BUSY_ERR);
}

/* SetWUTime, DisableWUTime */
CFM_TOOLBOX_ROUTINE(cfm_tb_pm_no_wakeup)
{
	(void)env; (void)args;
	return answer(result, PM_BUSY_ERR);
}

/* ---- SCSI Manager: a bus with nothing on it (K3-2) ---- */

/* SCSIReset and SCSIGet (arbitration on an idle bus), and SCSIKillXPT, which has nothing to free */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_ok)
{
	(void)env; (void)args;
	return answer(result, 0);
}

/* selection and every transfer: no target answers */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_comm_err)
{
	(void)env; (void)args;
	return answer(result, SC_COMM_ERR);
}

/* SCSIMsgIn(VAR message) */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_msg_in)
{
	clear(env, args[0], 2);
	return answer(result, SC_COMM_ERR);
}

/* SCSIComplete(VAR stat, VAR message, wait) */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_complete)
{
	clear(env, args[0], 2);
	clear(env, args[1], 2);
	return answer(result, SC_COMM_ERR);
}

/* SCSIStat: no bus signal and no controller status */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_stat)
{
	(void)env; (void)args;
	return answer(result, 0);
}

/* SCSIAction(SCSI_PB *): no bus is registered. A SCSIBusInquiry (3) of the XPT (bus 0xFF) gives scsiHiBusID (offset 68) 0xFF, which
   the book gives for no buses; SCSINop (0) is noErr; any other request names a bus that is not there, scsiBusInvalid. A request
   that returns an error is not queued and its completion routine is not called. The header is 36 bytes: scsiFunctionCode at 8,
   scsiResult at 10, the bus of scsiDevice at 13. */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_action)
{
	uint8_t *pb = at(env, args[0], 36), *inquiry;
	int32_t err = SCSI_BUS_INVALID;

	if (pb == NULL)
		return answer(result, -50);  /* paramErr */
	if (pb[8] == 0)
		err = 0;
	else if (pb[8] == 3 && pb[13] == 0xFF && (inquiry = at(env, args[0], 70)) != NULL) {
		memset(inquiry + 36, 0, 34);
		inquiry[68] = 0xFF;
		err = 0;
	}
	be16(pb + 10, (uint32_t)err);
	return answer(result, err);
}

/* SCSIRegisterBus, SCSIReregisterBus(SIMInitInfo *): no transport takes an interface module */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_register_bus)
{
	(void)env; (void)args;
	return answer(result, SCSI_TOO_MANY_BUSES);
}

/* SCSIDeregisterBus */
CFM_TOOLBOX_ROUTINE(cfm_tb_scsi_bus_invalid)
{
	(void)env; (void)args;
	return answer(result, SCSI_BUS_INVALID);
}

/* ---- Data Access Manager: not installed, InitDBPack included; no output is written (K3-8) ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_db_absent)
{
	(void)env; (void)args;
	return answer(result, DB_PACK_NOT_INITED);
}

/* ---- PPC Toolbox: it cannot be initialized (K3-9) ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_init)
{
	(void)env; (void)args;
	return answer(result, PPC_NO_GLOBALS_ERR);
}

/* PPCBrowser: the dialog is not shown, as if the user had cancelled it */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_browser)
{
	(void)env; (void)args;
	return answer(result, USER_CANCELED_ERR);
}

/* GetDefaultUser(VAR userRef, VAR userName) */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_default_user)
{
	(void)env; (void)args;
	return answer(result, PPC_NO_DEFAULT_USER_ERR);
}

/* DeleteUserIdentity(userRef) */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_delete_user)
{
	(void)env; (void)args;
	return answer(result, PPC_NO_USER_REC_ERR);
}

/* the parameter block calls (pb, async): notInitErr in ioResult (offset 16) and, for an asynchronous call with a completion routine
   (offset 12), the routine run before the call returns, as PBControlAsync does (K3-10) */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init)
{
	uint8_t *pb = at(env, args[0], 18);
	uint32_t proc;

	*result = (uint32_t)(int32_t)PPC_NOT_INIT_ERR;
	if (pb == NULL)
		return NULL;
	be16(pb + 16, (uint32_t)PPC_NOT_INIT_ERR);
	proc = (uint32_t)pb[12] << 24 | (uint32_t)pb[13] << 16 | (uint32_t)pb[14] << 8 | pb[15];
	if ((args[1] & 0xFF) == 0 || proc == 0)
		return NULL;
	return run_proc(env, "PPC Toolbox", proc, args[0]);
}

/* The exported forms of these calls, PPCOpenSync(pb) and PPCOpenAsync(pb): PPCOpen(pb, async) is the older interface */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init_sync)
{
	const uint32_t a[CFM_BRIDGE_ARGS] = { args[0], 0 };

	return cfm_tb_ppc_not_init(env, a, result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_not_init_async)
{
	const uint32_t a[CFM_BRIDGE_ARGS] = { args[0], 1 };

	return cfm_tb_ppc_not_init(env, a, result);
}

/* StartSecureSession(pb, VAR userName, ...): always synchronous */
CFM_TOOLBOX_ROUTINE(cfm_tb_ppc_secure_session)
{
	uint8_t *pb = at(env, args[0], 18);

	if (pb != NULL)
		be16(pb + 16, (uint32_t)PPC_NOT_INIT_ERR);
	return answer(result, PPC_NOT_INIT_ERR);
}

/* ---- Device Manager ---- */

/* OpenSlot(paramBlock, async): PBOpen for a slot driver. PBOpenSync's answer (dInstErr for a driver name), then the completion
   routine of an asynchronous call */
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_open_slot)
{
	uint8_t *pb;
	uint32_t proc;
	const char *why;

	if ((why = cfm_tb_pb_open(env, args, result)) != NULL || (args[1] & 0xFF) == 0 || (pb = at(env, args[0], 16)) == NULL)
		return why;
	proc = (uint32_t)pb[12] << 24 | (uint32_t)pb[13] << 16 | (uint32_t)pb[14] << 8 | pb[15];
	return proc != 0 ? run_proc(env, "OpenSlot", proc, args[0]) : NULL;
}

/* Status(refNum, csCode, csParamPtr): PBStatusSync on a parameter block of its own (ioRefNum at 24, csCode at 26, the 11 words of
   csParam at 28), so that the units PBStatusSync answers are the ones Status answers; csParam comes back when it succeeds */
CFM_TOOLBOX_ROUTINE(cfm_tb_driver_status)
{
	uint32_t block, a[CFM_BRIDGE_ARGS] = { 0 };
	uint8_t *pb, *cs = at(env, args[2], 22);
	const char *why;

	if (env->tb == NULL || env->tb->scratch == NULL || (block = env->tb->scratch(env->tb->ctx, 50)) == 0
		|| (pb = at(env, block, 50)) == NULL)
		return "Status: there is no guest memory for the parameter block of PBStatusSync";
	memset(pb, 0, 50);
	be16(pb + 24, args[0]);
	be16(pb + 26, args[1]);
	if (cs != NULL)
		memcpy(pb + 28, cs, 22);
	a[0] = block;
	if ((why = cfm_tb_pb_status(env, a, result)) == NULL && (int16_t)*result == 0 && cs != NULL)
		memcpy(cs, pb + 28, 22);
	return why;
}

/* ---- Start Manager: the seconds to wait for a startup disk; kept, and 0 until set (K3-11) ---- */

static uint16_t g_timeout;

CFM_TOOLBOX_ROUTINE(cfm_tb_get_timeout)
{
	uint8_t *count = at(env, args[0], 2);

	(void)result;
	if (count != NULL)
		be16(count, g_timeout);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_timeout)
{
	(void)env; (void)result;
	g_timeout = (uint16_t)args[0];
	return NULL;
}

/* ---- Sound Driver: a PowerPC program has no .Sound driver, so a sound is silent and over at once (K3-12) ---- */

/* StartSound(synthRec, numBytes, completionRtn): a completion routine of -1 asks for a synchronous call and NIL for none; any other
   is run now, when the (silent) sound has ended */
CFM_TOOLBOX_ROUTINE(cfm_tb_start_sound)
{
	(void)result;
	if (args[2] == 0 || args[2] == 0xFFFFFFFFu)
		return NULL;
	return run_proc(env, "StartSound", args[2], 0);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_stop_sound)
{
	(void)env; (void)args; (void)result;
	return NULL;
}

/* SoundDone: true */
CFM_TOOLBOX_ROUTINE(cfm_tb_sound_done)
{
	(void)env; (void)args;
	return answer(result, 1);
}
