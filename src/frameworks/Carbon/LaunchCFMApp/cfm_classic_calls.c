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
#include "cfm_upp.h"
#include "classic_stdfile.h"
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

/* A procedure pointer of a PowerPC program that Carbon will call as a Mach-O function: the program may give it as a routine descriptor made at
   run time (NewRoutineDescriptor: already a thunk), as one it built as static data, or as the transition vector of the routine; Carbon gets
   the thunk. Returns a refusal message, or NULL with the pointer replaced. */
static const char *upp_to_thunk(const struct cfm_bridge_env *env, const char *routine, uint32_t *proc)
{
	uint32_t thunk = *proc, inner;
	const uint8_t *descriptor;

	if (env->upp == NULL || env->guest == NULL)
		return refusal(routine, "this environment has no thunk pool");
	if (thunk == 0 || cfm_upp_is_thunk(env->upp, thunk))
		return NULL;
	if ((descriptor = env->guest(env->ctx, thunk, 24)) != NULL && (inner = cfm_upp_static_descriptor_vector(descriptor)) != 0)
		thunk = inner;
	if (env->guest(env->ctx, thunk, 8) == NULL || !cfm_upp_thunk(env->upp, thunk, proc))
		return refusal(routine, "the procedure is not a procedure pointer in guest memory");
	return NULL;
}

/* DeviceLoop(drawingRgn, drawingProc, userData, flags): the drawing procedure is a UPP */
CFM_TOOLBOX_ROUTINE(cfm_tb_device_loop)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	const char *m;
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	if ((m = upp_to_thunk(env, "DeviceLoop", &a[1])) != NULL)
		return m;
	if (tbe_carbon((void *)(uintptr_t)env, "DeviceLoop", a, result))
		return NULL;
	return refusal("DeviceLoop", "Carbon has no such routine");
}

/* SetDialogItem(theDialog, itemNo, itemType, item, box): the item of a user item (type 0, with or without the disabled bit) is the drawing
   procedure, which the dialog calls when it draws: a UPP, so Carbon gets the thunk (Inside Macintosh: Toolbox Essentials, "Dialog Manager") */
CFM_TOOLBOX_ROUTINE(cfm_tb_set_dialog_item)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	const char *m;
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	if ((args[2] & 0x7Fu) == 0 && (m = upp_to_thunk(env, "SetDialogItem", &a[3])) != NULL)
		return m;
	if (tbe_carbon((void *)(uintptr_t)env, "SetDialogItem", a, result))
		return NULL;
	return refusal("SetDialogItem", "Carbon has no such routine");
}

/* InsTime(tmTaskPtr) and InsXTime(tmTaskPtr): the task's routine, tmAddr at offset 6 of the TMTask (a UPP), is what Carbon's Time Manager
   calls when the task fires, as a Mach-O function; the program's TMTask holds the transition vector or static descriptor of its routine,
   so the field gets the thunk before Carbon is called (Inside Macintosh: Processes, "Time Manager") */
enum { TM_TASK_BYTES = 16, TM_TASK_ADDR = 6 };

static const char *tm_install(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, const char *routine)
{
	uint8_t *task = env->guest != NULL ? env->guest(env->ctx, args[0], TM_TASK_BYTES) : NULL;
	uint32_t routine_at, a[CFM_BRIDGE_ARGS];
	const char *m;
	unsigned i;

	if (task == NULL)
		return refusal(routine, "the task is not in guest memory");
	routine_at = (uint32_t) task[TM_TASK_ADDR] << 24 | (uint32_t) task[TM_TASK_ADDR + 1] << 16 | (uint32_t) task[TM_TASK_ADDR + 2] << 8 | task[TM_TASK_ADDR + 3];
	if ((m = upp_to_thunk(env, routine, &routine_at)) != NULL)
		return m;
	task[TM_TASK_ADDR] = (uint8_t) (routine_at >> 24);
	task[TM_TASK_ADDR + 1] = (uint8_t) (routine_at >> 16);
	task[TM_TASK_ADDR + 2] = (uint8_t) (routine_at >> 8);
	task[TM_TASK_ADDR + 3] = (uint8_t) routine_at;
	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	if (tbe_carbon((void *)(uintptr_t) env, routine, a, result))
		return NULL;
	return refusal(routine, "Carbon has no such routine");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_ins_time)
{
	return tm_install(env, args, result, "InsTime");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_ins_xtime)
{
	return tm_install(env, args, result, "InsXTime");
}

/* SndNewChannel(chan, synth, init, userRoutine): the callback is a UPP that Carbon's Sound Manager calls from its own thread, as a function
   (Inside Macintosh: Sound, "Sound Manager"): it gets the thunk of the program's procedure pointer */
CFM_TOOLBOX_ROUTINE(cfm_tb_snd_new_channel)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	const char *m;
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	if ((m = upp_to_thunk(env, "SndNewChannel", &a[3])) != NULL)
		return m;
	if (tbe_carbon((void *)(uintptr_t)env, "SndNewChannel", a, result))
		return NULL;
	return refusal("SndNewChannel", "Carbon has no such routine");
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

/* LMGetTicks, LMGetMBarHeight and LMGetMainDevice: the low-memory globals Ticks, MBarHeight and MainDevice as Carbon's functions of the same
   values (TickCount, GetMBarHeight, GetMainDevice). A PowerPC program has no low-memory block to read, so the accessor is the way it asks. */
static const char *lm_from_carbon(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, const char *routine, const char *carbon)
{
	if (tbe_carbon((void *)(uintptr_t)env, carbon, args, result))
		return NULL;
	return refusal(routine, "Carbon has no such routine");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_ticks)
{
	return lm_from_carbon(env, args, result, "LMGetTicks", "TickCount");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_mbar_height)
{
	return lm_from_carbon(env, args, result, "LMGetMBarHeight", "GetMBarHeight");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_main_device)
{
	return lm_from_carbon(env, args, result, "LMGetMainDevice", "GetMainDevice");
}

/* SetCurrentA5 and SetA5: a PowerPC program has no A5 world (Mac OS Runtime Architectures: the data of a fragment is reached through the TOC), so
   there is no A5 to set and the previous value is 0 */
CFM_TOOLBOX_ROUTINE(cfm_tb_return_zero)
{
	(void)env; (void)args;
	*result = 0;
	return NULL;
}

/* LMSetMBarHeight(height): the height of the menu bar is what the system's menu bar is; it is not set */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_mbar_height)
{
	(void)env;
	*result = args[0];
	return NULL;
}

/* SysEvtMask, the mask SetEventMask sets (Inside Macintosh: Toolbox Essentials, Event Manager): every event but key-up is in it at the start. The
   mask is kept and given back; Darling filters no event by it (GUESS: the mask only matters to the programs that read it). */
static uint16_t g_sys_evt_mask = 0xFFEF;

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_sys_evt_mask)
{
	(void)env; (void)args;
	*result = (uint32_t)(int32_t)(int16_t)g_sys_evt_mask;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_sys_evt_mask)
{
	(void)env;
	g_sys_evt_mask = (uint16_t)args[0];
	*result = args[0];
	return NULL;
}

/* GetOSEvent(mask, event) and OSEventAvail(mask, event): GetNextEvent and EventAvail for the events that the operating system's event queue holds
   (Inside Macintosh: Toolbox Essentials, "Event Manager"): the null, mouse, key and disk events, not the update, activate or high-level ones. */
enum { OS_EVENT_MASK = 0x00BF };

static const char *os_event(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, const char *routine, const char *carbon)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	a[0] = args[0] & OS_EVENT_MASK;
	if (tbe_carbon((void *)(uintptr_t)env, carbon, a, result))
		return NULL;
	return refusal(routine, "Carbon has no such routine");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_event)
{
	return os_event(env, args, result, "GetOSEvent", "GetNextEvent");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_os_event_avail)
{
	return os_event(env, args, result, "OSEventAvail", "EventAvail");
}

/* HandleZone(h): the zone of a handle; the process has the one zone of the classic layer */
CFM_TOOLBOX_ROUTINE(cfm_tb_handle_zone)
{
	NEED_CLASSIC("HandleZone");

	(void)args;
	*result = classic_tb_get_zone(tb);
	return NULL;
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

/* PBStatusSync(paramBlock): the Device Manager's Status call, which has no driver to ask either (the same answer as PBControlSync) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_status)
{
	NEED_CLASSIC("PBStatusSync");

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

CFM_TOOLBOX_ROUTINE(cfm_tb_create)
{
	NEED_CLASSIC("Create");

	m = classic_tb_create(tb, &ce, args[0], (int16_t)low16(args[1]), args[2], args[3], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_fs_open) { return file_call(env, args, result, "FSOpen", CLASSIC_TB_FSOPEN); }
CFM_TOOLBOX_ROUTINE(cfm_tb_fs_delete) { return file_call(env, args, result, "FSDelete", CLASSIC_TB_FSDELETE); }
CFM_TOOLBOX_ROUTINE(cfm_tb_get_finfo) { return file_call(env, args, result, "GetFInfo", CLASSIC_TB_GETFINFO); }
CFM_TOOLBOX_ROUTINE(cfm_tb_set_finfo) { return file_call(env, args, result, "SetFInfo", CLASSIC_TB_SETFINFO); }

/* ---- Standard File Package (Classic/classic_stdfile.h) ----
   The records and strings are in guest memory, which is host memory in a PowerPC process (the routines that call a procedure pointer need
   that); a procedure pointer is the UPP of NewRoutineDescriptor (a reverse thunk already) or the transition vector of PEF code, which gets one.
   The calls with more than eight register arguments are not here: SFPGetFile's modal filter and CustomGetFile and CustomPutFile (GUESS T6). */

/* The host address of the record or string at a guest address, which may be NIL when optional (a prompt, a type list the call ignores) */
static const char *sf_pointer(const struct cfm_bridge_env *env, const char *routine, uint32_t address, uint32_t length, int optional, void **out)
{
	*out = NULL;
	if (address == 0 && optional)
		return NULL;
	if (env->guest == NULL || (*out = env->guest(env->ctx, address, length)) == NULL)
		return refusal(routine, optional ? "a string or list is not in guest memory" : "the reply record is not in guest memory");
	return NULL;
}

/* The native function a procedure pointer argument stands for; NULL where the host cannot call guest code as a native function (a test
   host, whose guest memory is not the process's): the package then runs without the file filter or hook */
static const char *sf_proc(const struct cfm_bridge_env *env, const char *routine, uint32_t value, void **out)
{
	uint32_t thunk = value;

	*out = NULL;
	if (value == 0 || env->upp == NULL || env->guest == NULL)
		return NULL;
	if (!cfm_upp_is_thunk(env->upp, value)) {
		if (env->guest(env->ctx, value, 8) == NULL)
			return refusal(routine, "a procedure pointer is not a transition vector in guest memory");
		if (!cfm_upp_thunk(env->upp, value, &thunk))
			return refusal(routine, "no memory for the thunk of a procedure pointer");
	}
	if (env->guest(env->ctx, thunk, 1) == (uint8_t *)(uintptr_t)thunk)
		*out = (void *)(uintptr_t)thunk;
	return NULL;
}

/* SFGetFile(where, prompt, fileFilter, numTypes, typeList, dlgHook, reply) and SFPGetFile, which has the dialog ID and the modal filter after
   the reply. The bridge hands over the eight register arguments only: the ninth, SFPGetFile's modal filter procedure, is on the stack and
   is not passed (GUESS SF2) */
static const char *sf_get(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine, int extended)
{
	void *prompt, *types, *reply, *filter, *hook, *modal = NULL;
	const char *m;

	if ((m = sf_pointer(env, routine, args[1], 1, 1, &prompt)) != NULL || (m = sf_pointer(env, routine, args[4], 16, 1, &types)) != NULL
		|| (m = sf_pointer(env, routine, args[6], 74, 0, &reply)) != NULL || (m = sf_proc(env, routine, args[2], &filter)) != NULL
		|| (m = sf_proc(env, routine, args[5], &hook)) != NULL)
		return m;
	if (extended)
		classic_sf_SFPGetFile(args[0], prompt, filter, (int16_t)low16(args[3]), types, hook, reply, (int16_t)low16(args[7]), modal);
	else
		classic_sf_SFGetFile(args[0], prompt, filter, (int16_t)low16(args[3]), types, hook, reply);
	return NULL;
}

/* SFPutFile(where, prompt, origName, dlgHook, reply) and SFPPutFile, which has the dialog ID and the modal filter after the reply */
static const char *sf_put(const struct cfm_bridge_env *env, const uint32_t *args, const char *routine, int extended)
{
	void *prompt, *name, *reply, *hook, *modal = NULL;
	const char *m;

	if ((m = sf_pointer(env, routine, args[1], 1, 1, &prompt)) != NULL || (m = sf_pointer(env, routine, args[2], 1, 1, &name)) != NULL
		|| (m = sf_pointer(env, routine, args[4], 74, 0, &reply)) != NULL || (m = sf_proc(env, routine, args[3], &hook)) != NULL
		|| (extended && (m = sf_proc(env, routine, args[6], &modal)) != NULL))
		return m;
	if (extended)
		classic_sf_SFPPutFile(args[0], prompt, name, hook, reply, (int16_t)low16(args[5]), modal);
	else
		classic_sf_SFPutFile(args[0], prompt, name, hook, reply);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_sf_get_file)
{
	(void)result;
	return sf_get(env, args, "SFGetFile", 0);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_sf_put_file)
{
	(void)result;
	return sf_put(env, args, "SFPutFile", 0);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_sfp_get_file)
{
	(void)result;
	return sf_get(env, args, "SFPGetFile", 1);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_sfp_put_file)
{
	(void)result;
	return sf_put(env, args, "SFPPutFile", 1);
}

/* StandardGetFile(fileFilter, numTypes, typeList, *reply) */
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_get_file)
{
	void *types, *reply, *filter;
	const char *m;

	(void)result;
	if ((m = sf_pointer(env, "StandardGetFile", args[2], 16, 1, &types)) != NULL
		|| (m = sf_pointer(env, "StandardGetFile", args[3], 88, 0, &reply)) != NULL
		|| (m = sf_proc(env, "StandardGetFile", args[0], &filter)) != NULL)
		return m;
	classic_sf_StandardGetFile(filter, (int16_t)low16(args[1]), types, reply);
	return NULL;
}

/* StandardPutFile(prompt, defaultName, *reply) */
CFM_TOOLBOX_ROUTINE(cfm_tb_standard_put_file)
{
	void *prompt, *name, *reply;
	const char *m;

	(void)result;
	if ((m = sf_pointer(env, "StandardPutFile", args[0], 1, 1, &prompt)) != NULL
		|| (m = sf_pointer(env, "StandardPutFile", args[1], 1, 1, &name)) != NULL
		|| (m = sf_pointer(env, "StandardPutFile", args[2], 88, 0, &reply)) != NULL)
		return m;
	classic_sf_StandardPutFile(prompt, name, reply);
	return NULL;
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
