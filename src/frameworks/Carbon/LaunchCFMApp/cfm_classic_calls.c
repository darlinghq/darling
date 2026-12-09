/* SPDX-License-Identifier: GPL-3.0-only */
/* The bridge routines of the classic-only Toolbox calls, over the classic layer's state (Classic/classic_toolbox.h): the
   routines take the registers of a PowerPC call (r3 to r10) and hand the classic layer the values, the guest addresses of
   the records and an environment that reaches guest memory, Carbon, scratch space and the event loop's timer through the
   bridge environment. The Inside Macintosh contract of each call is in the classic layer; here is only the calling convention:
   a short is the low half of a register, an OSErr is the sign-extended short in r3, a Boolean the low byte. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>

#include "cfm_bridge.h"
#include "cfm_toolbox.h"
#include "classic_toolbox.h"

static const char *refusal(const char *routine, const char *what)
{
	static _Thread_local char message[200];

	snprintf(message, sizeof message, "%s: %s", routine, what);
	return message;
}

static uint8_t *tbe_guest(void *ctx, uint32_t address, uint32_t length)
{
	const struct cfm_bridge_env *e = ctx;

	return e->guest != NULL ? e->guest(e->ctx, address, length) : NULL;
}

/* Darling's Carbon routine: found by name through the environment's source, run with the environment's call */
static int tbe_carbon(void *ctx, const char *name, const uint32_t args[8], uint32_t *r3)
{
	const struct cfm_bridge_env *e = ctx;
	uint32_t code;

	if (e->tb == NULL || e->tb->carbon == NULL || e->call == NULL || !e->tb->carbon(e->tb->ctx, name, &code))
		return 0;
	*r3 = e->call(e->ctx, code, args);
	return 1;
}

static uint32_t tbe_scratch(void *ctx, uint32_t length)
{
	const struct cfm_bridge_env *e = ctx;

	return e->tb != NULL && e->tb->scratch != NULL ? e->tb->scratch(e->tb->ctx, length) : 0;
}

static int tbe_timer(void *ctx, int on)
{
	const struct cfm_bridge_env *e = ctx;

	return e->tb != NULL && e->tb->vbl_timer != NULL && e->tb->vbl_timer(e->tb->ctx, on);
}

/* The classic layer's environment for one call */
static struct classic_tb_env make_env(const struct cfm_bridge_env *env)
{
	return (struct classic_tb_env){ .ctx = (void *)(uintptr_t)env, .guest = tbe_guest, .carbon = tbe_carbon,
		.scratch = tbe_scratch, .timer = tbe_timer };
}

void cfm_tb_classic_env(const struct cfm_bridge_env *env, struct classic_tb_env *out)
{
	*out = make_env(env);
}

#define NEED_CLASSIC(routine) \
	struct classic_tb *tb = env->classic; \
	struct classic_tb_env ce = make_env(env); \
	const char *m; \
	int32_t err = 0; \
	if (tb == NULL) \
		return refusal(routine, "this environment has no classic Toolbox state"); \
	(void)ce; (void)m; (void)err

static uint32_t low16(uint32_t w)
{
	return w & 0xFFFFu;
}

static void os_err(uint32_t *result, int32_t err)
{
	*result = (uint32_t)err;
}

/* ---- Memory Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_new_ptr_sys_clear)
{
	NEED_CLASSIC("NewPtrSysClear");

	return classic_tb_new_ptr_sys_clear(tb, &ce, (int32_t)args[0], result);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lock_memory)
{
	NEED_CLASSIC("LockMemory");

	m = classic_tb_lock_memory(tb, args[0], args[1], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_unlock_memory)
{
	NEED_CLASSIC("UnlockMemory");

	m = classic_tb_unlock_memory(tb, args[0], args[1], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_zone)
{
	NEED_CLASSIC("GetZone");

	(void)args;
	*result = classic_tb_get_zone(tb);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_zone)
{
	NEED_CLASSIC("SetZone");

	(void)result;
	classic_tb_set_zone(tb, args[0]);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_system_zone)
{
	NEED_CLASSIC("SystemZone");

	(void)args;
	*result = classic_tb_system_zone(tb);
	return NULL;
}

/* ---- low-memory accessors ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_cur_dir_store)
{
	NEED_CLASSIC("LMGetCurDirStore");

	(void)args;
	if ((m = classic_tb_start_standard_file(tb, &ce)) != NULL)
		return m;
	*result = (uint32_t)classic_tb_cur_dir_store(tb);
	return NULL;
}

/* A short result is a short in the register: sign extended */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sf_save_disk)
{
	NEED_CLASSIC("LMGetSFSaveDisk");

	(void)args;
	if ((m = classic_tb_start_standard_file(tb, &ce)) != NULL)
		return m;
	*result = (uint32_t)(int32_t)classic_tb_sf_save_disk(tb);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_rom85)
{
	NEED_CLASSIC("LMGetROM85");

	(void)args;
	*result = (uint32_t)(int32_t)classic_tb_rom85(tb);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_window_list)
{
	NEED_CLASSIC("LMGetWindowList");

	(void)args;
	return classic_tb_window_list(tb, &ce, result);
}

/* ---- File Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_pb_delete)
{
	NEED_CLASSIC("PBDeleteSync");

	m = classic_tb_pb_delete(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pb_get_wd_info)
{
	NEED_CLASSIC("PBGetWDInfoSync");

	m = classic_tb_get_wd_info(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pb_control)
{
	NEED_CLASSIC("PBControlSync");

	m = classic_tb_pb_control(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_open_wd)
{
	NEED_CLASSIC("OpenWD");

	m = classic_tb_open_wd(tb, &ce, (int16_t)low16(args[0]), (int32_t)args[1], (int32_t)args[2], args[3], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_close_wd)
{
	NEED_CLASSIC("CloseWD");

	m = classic_tb_close_wd(tb, (int16_t)low16(args[0]), &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_vol)
{
	NEED_CLASSIC("GetVol");

	m = classic_tb_get_vol(tb, &ce, args[0], args[1], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_vol)
{
	NEED_CLASSIC("SetVol");

	m = classic_tb_set_vol(tb, &ce, args[0], (int16_t)low16(args[1]), &err);
	os_err(result, err);
	return m;
}

static const char *file_call(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *routine,
	enum classic_tb_file_call which)
{
	NEED_CLASSIC(routine);

	m = classic_tb_file_call(tb, &ce, which, args[0], (int16_t)low16(args[1]), args[2], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_fs_open) { return file_call(env, args, result, "FSOpen", CLASSIC_TB_FSOPEN); }
CFM_TOOLBOX_ROUTINE(cfm_tb_fs_delete) { return file_call(env, args, result, "FSDelete", CLASSIC_TB_FSDELETE); }
CFM_TOOLBOX_ROUTINE(cfm_tb_get_finfo) { return file_call(env, args, result, "GetFInfo", CLASSIC_TB_GETFINFO); }
CFM_TOOLBOX_ROUTINE(cfm_tb_set_finfo) { return file_call(env, args, result, "SetFInfo", CLASSIC_TB_SETFINFO); }

/* ---- Standard File Package: SFGetFile(where, prompt, fileFilter, numTypes, typeList, dlgHook, reply) and
   SFPutFile(where, prompt, origName, dlgHook, reply) ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_sf_get_file)
{
	struct classic_tb_env ce = make_env(env);

	(void)result;
	return classic_tb_sf_reply(&ce, args[6]);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_sf_put_file)
{
	struct classic_tb_env ce = make_env(env);

	(void)result;
	return classic_tb_sf_reply(&ce, args[4]);
}

/* ---- Device Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_open_driver)
{
	NEED_CLASSIC("OpenDriver");

	m = classic_tb_open_driver(tb, &ce, args[0], args[1], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_close_driver)
{
	NEED_CLASSIC("CloseDriver");

	os_err(result, classic_tb_close_driver(tb, (int16_t)low16(args[0])));
	return NULL;
}

/* ---- Vertical Retrace Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_vinstall)
{
	NEED_CLASSIC("VInstall");

	m = classic_tb_vinstall(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_vremove)
{
	NEED_CLASSIC("VRemove");

	m = classic_tb_vremove(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

/* ---- Operating System Utilities ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_sys_environs)
{
	struct classic_tb_env ce = make_env(env);
	int32_t err = 0;
	const char *m = classic_tb_sys_environs(&ce, (int16_t)low16(args[0]), args[1], &err);

	os_err(result, err);
	return m;
}

/* ---- Trap Manager ---- */

/* NGetTrapAddress(trapNum, tTyp): the type is a short, OSTrap 0 or ToolTrap 1; any other value is looked up as the Toolbox
   table when it is nonzero, as the glue does (Traps.h gives only the two) */
CFM_TOOLBOX_ROUTINE(cfm_tb_n_get_trap_address)
{
	NEED_CLASSIC("NGetTrapAddress");

	*result = classic_tb_get_trap_address(tb, (uint16_t)low16(args[0]), low16(args[1]) != 0);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_tool_trap_address)
{
	NEED_CLASSIC("GetToolTrapAddress");

	*result = classic_tb_get_trap_address(tb, (uint16_t)low16(args[0]), 1);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_trap_address)
{
	NEED_CLASSIC("GetOSTrapAddress");

	*result = classic_tb_get_trap_address(tb, (uint16_t)low16(args[0]), 0);
	return NULL;
}

/* SetToolTrapAddress(trapAddr, trapNum) and SetOSTrapAddress(trapAddr, trapNum); NSetTrapAddress(trapAddr, trapNum, tTyp) */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_tool_trap_address)
{
	NEED_CLASSIC("SetToolTrapAddress");

	(void)result;
	classic_tb_set_trap_address(tb, args[0], (uint16_t)low16(args[1]), 1);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_set_os_trap_address)
{
	NEED_CLASSIC("SetOSTrapAddress");

	(void)result;
	classic_tb_set_trap_address(tb, args[0], (uint16_t)low16(args[1]), 0);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_n_set_trap_address)
{
	NEED_CLASSIC("NSetTrapAddress");

	(void)result;
	classic_tb_set_trap_address(tb, args[0], (uint16_t)low16(args[1]), low16(args[2]) != 0);
	return NULL;
}

/* ---- Window Manager ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_calc_vis)
{
	NEED_CLASSIC("CalcVis");

	(void)result;
	return classic_tb_calc_vis(tb, &ce, args[0]);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_calc_vis_behind)
{
	NEED_CLASSIC("CalcVisBehind");

	(void)result;
	return classic_tb_calc_vis_behind(tb, &ce, args[0], args[1]);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_paint_one)
{
	NEED_CLASSIC("PaintOne");

	(void)result;
	return classic_tb_paint_one(tb, &ce, args[0], args[1]);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_paint_behind)
{
	NEED_CLASSIC("PaintBehind");

	(void)result;
	return classic_tb_paint_behind(tb, &ce, args[0], args[1]);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_wmgr_port)
{
	NEED_CLASSIC("GetWMgrPort");

	(void)result;
	return classic_tb_get_wmgr_port(tb, &ce, args[0]);
}

/* ---- MIDI Manager: MIDISignIn(clientID, refCon, icon, name) and MIDIAddPort(clientID, bufSize, refnum, init) are functions;
   MIDISignOut(clientID) and MIDIRemovePort(portID) return nothing ---- */

CFM_TOOLBOX_ROUTINE(cfm_tb_midi_sign_in)
{
	(void)env; (void)args;
	os_err(result, classic_tb_midi_sign_in());
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_midi_add_port)
{
	(void)env; (void)args;
	os_err(result, classic_tb_midi_add_port());
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_midi_nothing)
{
	(void)env; (void)args; (void)result;
	return NULL;
}
