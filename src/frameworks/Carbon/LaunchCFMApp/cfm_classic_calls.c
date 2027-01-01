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
#include "cfm_records.h"
#include "cfm_toolbox.h"
#include "cfm_upp.h"
#include "classic_be.h"
#include "classic_stdfile.h"
#include "classic_toolbox.h"
#include "classic_video.h"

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

/* ---- the File Manager's C interface (Universal Interfaces, Files.h: "create", "fsopen" and the rest, declared CALL_NOT_IN_CARBON) ----
   The same calls as the Pascal ones, with each file name a C string. A Pascal copy of the name is made in the scratch of the Toolbox
   calls behind the FSSpec that the call makes there. */

enum { C_NAME_AT = 70 /* sizeof(FSSpec) */, C_NAME_SIZE = 256, C_SCRATCH_SIZE = C_NAME_AT + 2 * C_NAME_SIZE, C_BAD_NAME = -37 /* bdNamErr */ };

/* The guest address of a Pascal copy, in slot 0 or 1 of the scratch at at, of the C string at address. *err is paramErr for no string and bdNamErr for one
   that is longer than a Pascal string. */
static uint32_t pascal_name(const struct cfm_bridge_env *env, uint32_t at, uint32_t address, unsigned slot, int32_t *err)
{
	uint32_t length;
	uint8_t *copy = at == 0 ? NULL : tbe_guest((void *)env, at + C_NAME_AT + slot * C_NAME_SIZE, C_NAME_SIZE);

	*err = CLASSIC_TB_PARAMERR;
	if (copy == NULL || address == 0)
		return 0;
	for (length = 0; length < C_NAME_SIZE; length++) {
		const uint8_t *c = tbe_guest((void *)env, address + length, 1);

		if (c == NULL)
			return 0;
		if (*c == 0) {
			copy[0] = (uint8_t)length;
			*err = CLASSIC_TB_NOERR;
			return at + C_NAME_AT + slot * C_NAME_SIZE;
		}
		if (length + 1 < C_NAME_SIZE)
			copy[length + 1] = *c;
	}
	*err = C_BAD_NAME;
	return 0;
}

/* routine with the C strings among its parameters (the first, and for a rename the third) replaced by Pascal copies */
static const char *c_string_call(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, cfm_bridge_fn routine,
	int names)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	uint32_t at = tbe_scratch((void *)env, C_SCRATCH_SIZE);
	int32_t err = 0;

	memcpy(a, args, sizeof a);
	a[0] = pascal_name(env, at, args[0], 0, &err);
	if (err == CLASSIC_TB_NOERR && names == 2)
		a[2] = pascal_name(env, at, args[2], 1, &err);
	if (err != CLASSIC_TB_NOERR) {
		os_err(result, err);
		return NULL;
	}
	return routine(env, a, result);
}

/* ---- the C forms of the Window Manager's and Resource Manager's calls (Universal Interfaces, MacWindows.h: "setwtitle", "getwtitle",
   "newwindow", "newcwindow"; Resources.h: "getnamedresource"), declared CALL_NOT_IN_CARBON. A Mac OS Pascal string holds 255 bytes:
   a longer C string is cut. */

/* The guest address of a Pascal copy of the C string at address, cut at 255 bytes; 0 for no string */
static uint32_t pascal_text(const struct cfm_bridge_env *env, uint32_t address)
{
	uint32_t at = tbe_scratch((void *)env, C_SCRATCH_SIZE), length;
	uint8_t *copy = at == 0 ? NULL : tbe_guest((void *)env, at, C_NAME_SIZE);

	if (copy == NULL || address == 0)
		return 0;
	for (length = 0; length < C_NAME_SIZE - 1; length++) {
		const uint8_t *c = tbe_guest((void *)env, address + length, 1);

		if (c == NULL || *c == 0)
			break;
		copy[length + 1] = *c;
	}
	copy[0] = (uint8_t)length;
	return at;
}

/* The code of Darling's routine `name` for a PowerPC program's own thread of control, reached as its import of the name would be: through the
   window translation where the program has windows in storage of its own. 0 when Darling has no such routine. */
static uint32_t host_routine(const struct cfm_bridge_env *env, const char *name)
{
	static struct { const char *name; uint32_t code; } known[8];
	static unsigned count;
	uint32_t code, wrapped;
	unsigned i;
	void *fn;

	for (i = 0; i < count; i++)
		if (strcmp(known[i].name, name) == 0)
			return known[i].code;
	fn = env->host != NULL && env->host->find_routine != NULL ? (void *)env->host->find_routine(env->host->ctx, name) : NULL;
	if (fn == NULL)
		return 0;
	code = (uint32_t)(uintptr_t)fn;
	if (cfm_records_wrap(env->host, "InterfaceLib", name, code, &wrapped))
		code = wrapped;
	if (count < sizeof known / sizeof known[0]) {
		known[count].name = name;  /* a string literal of the caller */
		known[count++].code = code;
	}
	return code;
}

/* Darling's Carbon routine name with the C string in parameter index replaced by a Pascal one */
static const char *c_form(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *name, unsigned index)
{
	uint32_t a[CFM_BRIDGE_ARGS], r3 = args[0];

	memcpy(a, args, sizeof a);
	a[index] = pascal_text(env, args[index]);
	if (args[index] != 0 && a[index] == 0)
		return refusal(name, "no guest memory for the string");
	/* the routine that keeps a window's record in the program's storage (cfm_records.h) */
	if (env->call != NULL && cfm_records_routine(name) != NULL)
		r3 = env->call(env->ctx, (uint32_t)(uintptr_t)cfm_records_routine(name), a);
	else if (!tbe_carbon((void *)env, name, a, &r3)) {
		uint32_t code = env->call != NULL ? host_routine(env, name) : 0;

		if (code == 0)
			return refusal(name, "the Carbon routine cannot be found");
		r3 = env->call(env->ctx, code, a);
	}
	*result = r3;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_wtitle) { return c_form(env, args, result, "SetWTitle", 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_new_window) { return c_form(env, args, result, "NewWindow", 2); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_new_c_window) { return c_form(env, args, result, "NewCWindow", 2); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_named_resource) { return c_form(env, args, result, "GetNamedResource", 1); }

CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_wtitle)
{
	uint32_t at = tbe_scratch((void *)env, C_SCRATCH_SIZE), a[CFM_BRIDGE_ARGS];
	uint8_t *title = at == 0 ? NULL : tbe_guest((void *)env, at, C_NAME_SIZE), *out;
	const char *message;

	if (title == NULL)
		return refusal("getwtitle", "no guest memory for the string");
	title[0] = 0;
	memcpy(a, args, sizeof a);
	a[1] = at;
	message = cfm_tb_get_wtitle(env, a, result);
	if (message != NULL)
		return message;
	out = tbe_guest((void *)env, args[1], (uint32_t)title[0] + 1);
	if (out != NULL) {
		memcpy(out, title + 1, title[0]);
		out[title[0]] = 0;
	}
	*result = args[0];
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_c_create) { return c_string_call(env, args, result, cfm_tb_create, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_open) { return c_string_call(env, args, result, cfm_tb_fs_open, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_delete) { return c_string_call(env, args, result, cfm_tb_fs_delete, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_fs_rename) { return c_string_call(env, args, result, cfm_tb_rename, 2); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_get_finfo) { return c_string_call(env, args, result, cfm_tb_get_finfo, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_finfo) { return c_string_call(env, args, result, cfm_tb_set_finfo, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_set_flock) { return c_string_call(env, args, result, cfm_tb_set_flock, 1); }
CFM_TOOLBOX_ROUTINE(cfm_tb_c_rst_flock) { return c_string_call(env, args, result, cfm_tb_rst_flock, 1); }

/* ---- the Printing Manager of the classic Mac OS, which Carbon does not have (Inside Macintosh volume II, "The Printing Manager") ----
   A PowerPC program gets the Printing Manager of a Mac on which no printer is chosen: PrOpen fails with resNotFound, the dialogs
   are cancelled and no printing port is made. PrError answers the last error until PrSetError changes it. */

enum { PR_NO_DRIVER = -192 };

static int16_t pr_error;

CFM_TOOLBOX_ROUTINE(cfm_tb_pr_open) { (void)env; (void)args; (void)result; pr_error = PR_NO_DRIVER; return NULL; }
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_nothing) { (void)env; (void)args; (void)result; return NULL; }
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_error) { (void)env; (void)args; os_err(result, pr_error); return NULL; }
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_set_error) { (void)env; (void)result; pr_error = (int16_t)low16(args[0]); return NULL; }
/* FALSE, or NIL */
CFM_TOOLBOX_ROUTINE(cfm_tb_pr_none)
{
	(void)env; (void)args;
	pr_error = PR_NO_DRIVER;
	*result = 0;
	return NULL;
}

/* ---- Memory Manager ---- */

/* The application partition of a classic program: the preferred size of its 'SIZE' resource, which the Process Manager gives it
   (Inside Macintosh: Processes, "The Size Resource"). The free memory of its heap is that partition less what has been allocated
   since launch; a partition below the figure of Carbon's Memory Manager counts as that figure. Without a 'SIZE' resource
   Carbon's figures stay as they are. */
static uint32_t partition;
static long (*bytes_in_use)(void);
static long launch_bytes;

void cfm_tb_set_partition(uint32_t bytes, long (*in_use)(void))
{
	partition = bytes;
	bytes_in_use = in_use;
	launch_bytes = in_use != NULL ? in_use() : 0;
}

static int program_quit;

void cfm_tb_program_quits(void)
{
	program_quit = 1;
}

int cfm_tb_program_has_quit(void)
{
	return program_quit;
}

/* ExitToShell() (Inside Macintosh: Processes): Darling's, which ends the process, after the quit is recorded */
CFM_TOOLBOX_ROUTINE(cfm_tb_exit_to_shell)
{
	void (*leave)(void) = env->host->find_routine != NULL ? (void (*)(void))env->host->find_routine(env->host->ctx, "ExitToShell") : NULL;

	(void)args;
	(void)result;
	if (leave == NULL)
		return "ExitToShell: Darling has no ExitToShell";
	cfm_tb_program_quits();
	leave();
	return NULL;
}

/* The free memory to report where Carbon's Memory Manager reports 'figure' */
static uint32_t free_memory(uint32_t figure)
{
	uint32_t whole = partition > figure ? partition : figure;
	long used;

	if (partition == 0)
		return figure;
	used = bytes_in_use != NULL ? bytes_in_use() - launch_bytes : 0;
	if (used <= 0)
		return whole;
	return (unsigned long)used < whole ? whole - (uint32_t)used : 0;
}

/* Carbon's routine for the MemError and the NIL arguments; the figure is then the partition's */
static const char *heap_report(const struct cfm_bridge_env *env, const uint32_t *args, uint32_t *result, const char *name)
{
	if (!tbe_carbon((void *)env, name, args, result))
		return refusal(name, "Darling's Carbon has no such routine here");
	return NULL;
}

static void report_free(const struct cfm_bridge_env *env, uint32_t address)
{
	uint8_t *size = address == 0 ? NULL : tbe_guest((void *)env, address, 4);

	if (size != NULL)
		classic_put32(size, free_memory(classic_get32(size)));
}

CFM_TOOLBOX_ROUTINE(cfm_tb_free_mem)
{
	const char *m = heap_report(env, args, result, "FreeMem");

	if (m == NULL)
		*result = free_memory(*result);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_max_block)
{
	const char *m = heap_report(env, args, result, "MaxBlock");

	if (m == NULL)
		*result = free_memory(*result);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_max_mem)
{
	const char *m = heap_report(env, args, result, "MaxMem");

	if (m == NULL)
		*result = free_memory(*result);
	return m;
}

/* PurgeSpace(VAR total, VAR contig) */
CFM_TOOLBOX_ROUTINE(cfm_tb_purge_space)
{
	const char *m = heap_report(env, args, result, "PurgeSpace");

	if (m == NULL) {
		report_free(env, args[0]);
		report_free(env, args[1]);
	}
	return m;
}

/* CompactMem(cbNeeded): the largest free block, of which no more than the size asked for matters. Carbon answers with that size
   up to its own figure, so the figure is asked for with FreeMem. */
CFM_TOOLBOX_ROUTINE(cfm_tb_compact_mem)
{
	uint32_t figure, could;
	const char *m = heap_report(env, args, result, "CompactMem");

	if (m != NULL || partition == 0 || !tbe_carbon((void *)env, "FreeMem", args, &figure))
		return m;
	could = free_memory(figure);
	*result = args[0] < could ? args[0] : could;
	return m;
}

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
const char *cfm_tb_upp_to_thunk(const struct cfm_bridge_env *env, const char *routine, uint32_t *proc)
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
	if ((m = cfm_tb_upp_to_thunk(env, "DeviceLoop", &a[1])) != NULL)
		return m;
	if (tbe_carbon((void *)(uintptr_t)env, "DeviceLoop", a, result))
		return NULL;
	return refusal("DeviceLoop", "Carbon has no such routine");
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
	m = classic_tb_window_list(tb, &ce, result);
	if (m == NULL) {
		*result = cfm_records_guest(*result);  /* the global too names a window by the program's storage */
		classic_tb_note_window_list(tb, *result);
	}
	return m;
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

/* LMGetKeyThresh and LMGetKeyRepThresh: the low-memory globals KeyThresh and KeyRepThresh, the keyboard repeat delay and the repeat interval in
   ticks. Darling has no key repeat setting of this form, so they are the values Mac OS X 10.14.4 (i386) answers on a default account: 30 and 5
   (observed by calling the Carbon accessors; the user's key repeat settings change them on a Mac). */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_key_thresh)
{
	(void)env; (void)args;
	*result = 30;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_lm_get_key_rep_thresh)
{
	(void)env; (void)args;
	*result = 5;
	return NULL;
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

/* LMSetMBarHeight(height): the low-memory global MBarHeight, which GetMBarHeight reads, is how a classic program hides the menu bar (0) and
   shows it again (the bar's height; Inside Macintosh: Macintosh Toolbox Essentials, Menu Manager). The height of the menu bar itself is the
   system's: the global's value only decides whether the bar is shown, as HideMenuBar and ShowMenuBar do, which GetMBarHeight answers (0 while
   it is hidden). */
CFM_TOOLBOX_ROUTINE(cfm_tb_lm_set_mbar_height)
{
	uint32_t ignored;

	if (!tbe_carbon((void *)(uintptr_t)env, (int16_t)args[0] == 0 ? "HideMenuBar" : "ShowMenuBar", args, &ignored))
		return refusal("LMSetMBarHeight", "Carbon has no such routine");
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

/* GetOSEvent(mask, event) and OSEventAvail(mask, event): the events that the operating system's event queue holds (Inside Macintosh:
   Toolbox Essentials, "Event Manager"): the null, mouse, key and disk events, not the update, activate or high-level ones. The
   queue is the application's, whichever thread asks (a Time Manager task polls it from a thread of its own), which is what HIToolbox's
   _HIClassicOSEvent does; GetNextEvent and EventAvail would look at the calling thread's own queue. */
enum { OS_EVENT_MASK = 0x70BF };  /* with app1Evt to app3Evt */

static const char *os_event(const struct cfm_bridge_env *env, const uint32_t args[CFM_BRIDGE_ARGS], uint32_t *result, const char *routine, uint32_t remove)
{
	uint32_t a[CFM_BRIDGE_ARGS];
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		a[i] = args[i];
	a[0] = args[0] & OS_EVENT_MASK;
	a[2] = remove;
	if (tbe_carbon((void *)(uintptr_t)env, "_HIClassicOSEvent", a, result))
		return NULL;
	return refusal(routine, "Carbon has no such routine");
}

CFM_TOOLBOX_ROUTINE(cfm_tb_get_os_event)
{
	return os_event(env, args, result, "GetOSEvent", 1);
}

CFM_TOOLBOX_ROUTINE(cfm_tb_os_event_avail)
{
	return os_event(env, args, result, "OSEventAvail", 0);
}

/* GetAuxWin(theWindow, VAR awHndl): Boolean. A Boolean is the low byte of r3 (Color Window Manager; the answer is the classic layer's) */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_aux_win)
{
	uint32_t answer = 0;
	NEED_CLASSIC("GetAuxWin");

	m = classic_tb_get_aux_win(tb, &ce, args[0], args[1], &answer);
	*result = answer & 0xFFu;
	return m;
}

/* HandleZone(h): the zone of a handle; the process has the one zone of the classic layer */
CFM_TOOLBOX_ROUTINE(cfm_tb_handle_zone)
{
	NEED_CLASSIC("HandleZone");

	(void)args;
	*result = classic_tb_get_zone(tb);
	return NULL;
}

/* PtrZone(p): the zone of a pointer; the process has the one zone of the classic layer, as for HandleZone */
CFM_TOOLBOX_ROUTINE(cfm_tb_ptr_zone)
{
	NEED_CLASSIC("PtrZone");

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

/* The Device Manager's control and status calls: the driver of a screen device answers the video driver calls (classic_video.h; the
   parameter block is in the program's memory, read through env->guest), any other unit has no driver (classic_tb_pb_control). Says whether
   a screen's driver took the call, with its result in ioResult and *err. Only the parameter block is translated here: the driver
   translates the record that csParam names, and what the record names, once classic_video_bind has given it the program's memory. */
static int video_driver_pb(const struct cfm_bridge_env *env, uint32_t pb, int is_status, int32_t *err)
{
	uint8_t *p = tbe_guest((void *)(uintptr_t)env, pb, 28 + 4);  /* up to the address of the call's record in csParam */
	int16_t e;

	if (p == NULL || !classic_video_driver_call(is_status, (int16_t)classic_get16(p + 24), (int16_t)classic_get16(p + 26), p + 28, &e))
		return 0;
	classic_put16(p + 16, (uint16_t)e);
	*err = e;
	return 1;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_pb_control)
{
	NEED_CLASSIC("PBControlSync");

	m = NULL;
	if (!video_driver_pb(env, args[0], 0, &err))
		m = classic_tb_pb_control(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

/* PBControlAsync(paramBlock): no driver queues a call, so it is done at once and the completion routine (ioCompletion, offset 12 of the
   parameter block) runs before the call returns, with the block as its parameter (Inside Macintosh: Devices, "Completion Routines") */
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_control_async)
{
	uint8_t *p;
	uint32_t proc, a[CFM_INVOKE_ARGS] = { 0 };
	const char *why;
	NEED_CLASSIC("PBControlAsync");

	m = NULL;
	if (!video_driver_pb(env, args[0], 0, &err))
		m = classic_tb_pb_control(tb, &ce, args[0], &err);
	os_err(result, err);
	if (m != NULL || args[0] == 0 || env->guest == NULL || (p = env->guest(env->ctx, args[0], 16)) == NULL
		|| (proc = classic_get32(p + 12)) == 0)
		return m;
	if ((why = cfm_tb_upp_to_thunk(env, "PBControlAsync", &proc)) != NULL)
		return why;
	a[0] = args[0];
	env->call(env->ctx, proc, a);
	return NULL;
}

/* PBOpenSync(paramBlock): a name that starts with a period is a driver's, and there is no driver to open (classic_tb_open_driver, Inside
   Macintosh: Devices); any other name is a file, opened as PBHOpenSync opens it with directory 0, which is what the old-style call does
   (Inside Macintosh: Files); a working
   directory reference number in ioVRefNum stands for its volume and directory. The parameter block is the shorter old one, so PBHOpenSync gets a copy with its fields up to ioMisc. */
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_open)
{
	enum { PB_RESULT = 16, PB_NAMEPTR = 18, PB_VREFNUM = 22, PB_REFNUM = 24, PB_COPIED = 32, PB_DIRID = 48, HPB_SIZE = 122 };
	int16_t vref, vol;
	int32_t dir, proc;
	uint8_t *p, *n, *h;
	uint32_t name, copy, r3 = 0, a[8] = { 0 };
	NEED_CLASSIC("PBOpenSync");

	if (args[0] == 0 || env->guest == NULL || (p = env->guest(env->ctx, args[0], PB_COPIED)) == NULL) {
		os_err(result, CLASSIC_TB_PARAMERR);
		return NULL;
	}
	name = classic_get32(p + PB_NAMEPTR);
	if (name != 0 && (n = env->guest(env->ctx, name, 2)) != NULL && n[0] != 0 && n[1] == '.') {
		m = classic_tb_open_driver(tb, &ce, name, args[0] + PB_REFNUM, &err);
		classic_put16(p + PB_RESULT, (uint16_t)err);
		os_err(result, err);
		return m;
	}
	copy = ce.scratch(ce.ctx, HPB_SIZE);
	if (copy == 0 || (h = env->guest(env->ctx, copy, HPB_SIZE)) == NULL)
		return refusal("PBOpenSync", "there is no guest memory for the parameter block of PBHOpenSync");
	memset(h, 0, HPB_SIZE);
	memcpy(h, p, PB_COPIED);
	vref = (int16_t)classic_get16(h + PB_VREFNUM);
	if (classic_tb_is_wd_ref(vref)) {
		if (!classic_tb_wd_lookup(tb, vref, &vol, &dir, &proc)) {
			classic_put16(p + PB_RESULT, (uint16_t)CLASSIC_TB_NSVERR);
			os_err(result, CLASSIC_TB_NSVERR);
			return NULL;
		}
		classic_put16(h + PB_VREFNUM, (uint16_t)vol);
		classic_put32(h + PB_DIRID, (uint32_t)dir);
	}
	a[0] = copy;
	if (!ce.carbon(ce.ctx, "PBHOpenSync", a, &r3))
		return refusal("PBOpenSync", "Darling's Carbon has no PBHOpenSync");
	memcpy(p + PB_RESULT, h + PB_RESULT, 2);
	memcpy(p + PB_REFNUM, h + PB_REFNUM, 2);
	os_err(result, (int16_t)r3);
	return NULL;
}

/* PBStatusSync(paramBlock): the Device Manager's Status call (the same units as PBControlSync) */
CFM_TOOLBOX_ROUTINE(cfm_tb_pb_status)
{
	NEED_CLASSIC("PBStatusSync");

	m = NULL;
	if (!video_driver_pb(env, args[0], 1, &err))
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
CFM_TOOLBOX_ROUTINE(cfm_tb_rename) { return file_call(env, args, result, "Rename", CLASSIC_TB_RENAME); }
CFM_TOOLBOX_ROUTINE(cfm_tb_set_flock) { return file_call(env, args, result, "SetFLock", CLASSIC_TB_SETFLOCK); }
CFM_TOOLBOX_ROUTINE(cfm_tb_rst_flock) { return file_call(env, args, result, "RstFLock", CLASSIC_TB_RSTFLOCK); }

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

/* CustomGetFile(fileFilter, numTypes, typeList, *reply, dlgID, where, dlgHook, filterProc, activeList, activateProc, yourDataPtr) and
   CustomPutFile(prompt, defaultName, *reply, dlgID, where, dlgHook, filterProc, activeList, activateProc, yourDataPtr): the parameters past the
   eighth are on the stack (cfm_bridge_stack_args); a caller that has none to give (a host without the gate) is refused by name. yourDataPtr is a
   value for the program's own procedures and goes through as it is. */
CFM_TOOLBOX_ROUTINE(cfm_tb_custom_get_file)
{
	void *types, *reply, *filter, *hook, *modal, *active, *activate;
	const uint32_t *stack = cfm_bridge_stack_args(args);
	const char *m;

	(void)result;
	if (stack == NULL)
		return refusal("CustomGetFile", "the parameters on the stack are not available to this caller");
	if ((m = sf_pointer(env, "CustomGetFile", args[2], 16, 1, &types)) != NULL
		|| (m = sf_pointer(env, "CustomGetFile", args[3], 74, 0, &reply)) != NULL
		|| (m = sf_proc(env, "CustomGetFile", args[0], &filter)) != NULL || (m = sf_proc(env, "CustomGetFile", args[6], &hook)) != NULL
		|| (m = sf_proc(env, "CustomGetFile", args[7], &modal)) != NULL || (m = sf_pointer(env, "CustomGetFile", stack[0], 2, 1, &active)) != NULL
		|| (m = sf_proc(env, "CustomGetFile", stack[1], &activate)) != NULL)
		return m;
	classic_sf_CustomGetFile(filter, (int16_t)low16(args[1]), types, reply, (int16_t)low16(args[4]), args[5], hook, modal, active, activate,
		(void *)(uintptr_t)stack[2]);
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_custom_put_file)
{
	void *prompt, *name, *reply, *hook, *modal, *active, *activate;
	const uint32_t *stack = cfm_bridge_stack_args(args);
	const char *m;

	(void)result;
	if (stack == NULL)
		return refusal("CustomPutFile", "the parameters on the stack are not available to this caller");
	if ((m = sf_pointer(env, "CustomPutFile", args[0], 1, 1, &prompt)) != NULL || (m = sf_pointer(env, "CustomPutFile", args[1], 1, 1, &name)) != NULL
		|| (m = sf_pointer(env, "CustomPutFile", args[2], 74, 0, &reply)) != NULL || (m = sf_proc(env, "CustomPutFile", args[5], &hook)) != NULL
		|| (m = sf_proc(env, "CustomPutFile", args[6], &modal)) != NULL || (m = sf_pointer(env, "CustomPutFile", args[7], 2, 1, &active)) != NULL
		|| (m = sf_proc(env, "CustomPutFile", stack[0], &activate)) != NULL)
		return m;
	classic_sf_CustomPutFile(prompt, name, reply, (int16_t)low16(args[3]), args[4], hook, modal, active, activate, (void *)(uintptr_t)stack[1]);
	return NULL;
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

/* GetVBLQHdr (Inside Macintosh: Processes, Vertical Retrace Manager): the header of the queue that VInstall and VRemove work on. Its links are
   guest addresses already (the tasks are the program's own), so the header is all that has to be in guest memory: if it is not, it moves into a
   record of the host's (cfm_tb_record), with what it holds, and stays there. Without a record that is in guest memory the call is refused. */
CFM_TOOLBOX_ROUTINE(cfm_tb_get_vbl_q_hdr)
{
	uint8_t *header, *record = NULL;
	uint32_t at, record_at = 0;
	int records;

	NEED_CLASSIC("GetVBLQHdr");

	(void)args;
	header = classic_tb_vbl_queue_header(tb);
	records = env->tb != NULL && env->tb->records != NULL;
	if (env->guest_address == NULL && !records) {
		/* the header is in the launcher's own memory, which the program addresses as it is */
		*result = (uint32_t)(uintptr_t)header;
		return NULL;
	}
	if (records && cfm_tb_record(env, "GetVBLQHdr", CFM_TB_VBL_QUEUE, &record, &record_at) == NULL && header == record)
		at = record_at;  /* moved by an earlier call */
	else if (env->guest_address != NULL && cfm_tb_guest_address(env, header, &at))
		;  /* in guest memory as it is */
	else {
		if ((m = cfm_tb_record(env, "GetVBLQHdr", CFM_TB_VBL_QUEUE, &record, &record_at)) != NULL)
			return m;
		classic_tb_move_vbl_header(tb, record);
		at = record_at;
	}
	*result = at;
	return NULL;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_vremove)
{
	NEED_CLASSIC("VRemove");

	m = classic_tb_vremove(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_slot_vinstall)
{
	NEED_CLASSIC("SlotVInstall");

	/* the slot VBL queue is the system VBL queue, whatever the slot (GUESS C108, as for 68K code) */
	m = classic_tb_vinstall(tb, &ce, args[0], &err);
	os_err(result, err);
	return m;
}

CFM_TOOLBOX_ROUTINE(cfm_tb_slot_vremove)
{
	NEED_CLASSIC("SlotVRemove");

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
