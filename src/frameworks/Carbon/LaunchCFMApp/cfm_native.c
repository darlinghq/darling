/* SPDX-License-Identifier: GPL-3.0-only */
#define _GNU_SOURCE  /* dladdr */
#include "cfm_native.h"

#include <dlfcn.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_gestalt.h"
#include "cfm_launch.h"
#include "cfm_libmap.h"
#include "cfm_toolbox.h"
#include "classic_toolbox.h"

static const char *const qd_names[CFM_NATIVE_COUNT] = {
	[CFM_NATIVE_GETPORT] = "GetPort",
	[CFM_NATIVE_WHITE] = "GetQDGlobalsWhite",
	[CFM_NATIVE_BLACK] = "GetQDGlobalsBlack",
	[CFM_NATIVE_GRAY] = "GetQDGlobalsGray",
	[CFM_NATIVE_LTGRAY] = "GetQDGlobalsLightGray",
	[CFM_NATIVE_DKGRAY] = "GetQDGlobalsDarkGray",
	[CFM_NATIVE_ARROW] = "GetQDGlobalsArrow",
	[CFM_NATIVE_SCREENBITS] = "GetQDGlobalsScreenBits",
	[CFM_NATIVE_INITCURSOR] = "InitCursor",
	[CFM_NATIVE_SETPORT] = "SetPort",
	[CFM_NATIVE_SETGWORLD] = "SetGWorld",
	[CFM_NATIVE_SETPORTWINDOWPORT] = "SetPortWindowPort",
	[CFM_NATIVE_SETPORTDIALOGPORT] = "SetPortDialogPort",
};

typedef void *(*fill_fn)(void *record);

/* The page of guest memory that struct cfm_toolbox_source needs from the host (GUESS N3) */
enum {
	BLOCK_ZONE = 0, ZONE_SIZE = 64,       /* the book's Zone record is 54 bytes, bkLim to heapData */
	BLOCK_NAME = ZONE_SIZE, NAME_SIZE = 32,  /* a Str31 */
	BLOCK_FINDER = BLOCK_NAME + NAME_SIZE, FINDER_SIZE = 16,  /* FinderName, a Str15 */
	BLOCK_SYSZONE = BLOCK_FINDER + FINDER_SIZE,  /* the system zone record, as long as the application's */
	BLOCK_SCRATCH = BLOCK_SYSZONE + ZONE_SIZE, SCRATCH_SIZE = CFM_PAGE_SIZE - BLOCK_SCRATCH,
};

static uint8_t *native_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	if (address < CFM_PAGE_SIZE || (uint64_t)address + length > (uint64_t)UINT32_MAX + 1)
		return NULL;
	return (uint8_t *)(uintptr_t)address;
}

static uint32_t native_the_port(void *ctx)
{
	struct cfm_native *n = ctx;
	uint32_t port = 0;  /* a GrafPtr is 4 bytes in the ppc process */

	((void (*)(uint32_t *))n->qd_fn[CFM_NATIVE_GETPORT])(&port);
	return port;
}

/* The records of QD.h are packed to 2 bytes, so their sizes are those of cfm_qd.h */
static void native_pattern(void *ctx, enum cfm_qd_pattern which, uint8_t out[CFM_QD_PATTERN_SIZE])
{
	static const enum cfm_native_qd fn[] = { [CFM_QD_WHITE] = CFM_NATIVE_WHITE, [CFM_QD_BLACK] = CFM_NATIVE_BLACK,
		[CFM_QD_GRAY] = CFM_NATIVE_GRAY, [CFM_QD_LTGRAY] = CFM_NATIVE_LTGRAY, [CFM_QD_DKGRAY] = CFM_NATIVE_DKGRAY };
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[fn[which]])(out);
}

static void native_arrow(void *ctx, uint8_t out[CFM_QD_CURSOR_SIZE])
{
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[CFM_NATIVE_ARROW])(out);
}

static void native_screen_bits(void *ctx, uint8_t out[CFM_QD_BITMAP_SIZE])
{
	struct cfm_native *n = ctx;

	((fill_fn)n->qd_fn[CFM_NATIVE_SCREENBITS])(out);
}

static void native_init_cursor(void *ctx)
{
	struct cfm_native *n = ctx;

	((void (*)(void))n->qd_fn[CFM_NATIVE_INITCURSOR])();
}

uint32_t cfm_native_call(uint32_t (*code)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t),
	const uint32_t args[CFM_INVOKE_ARGS])
{
	return code(args[0], args[1], args[2], args[3], args[4], args[5], args[6], args[7]);
}

/* The pointers of the arguments are guest addresses, which are pointers in this process */
static void native_change_port(void *ctx, enum cfm_port_change how, uint32_t a, uint32_t b)
{
	struct cfm_native *n = ctx;
	void *pa = (void *)(uintptr_t)a, *pb = (void *)(uintptr_t)b;

	switch (how) {
	case CFM_PORT_SET_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORT])(pa);
		break;
	case CFM_PORT_SET_GWORLD:
		((void (*)(void *, void *))n->qd_fn[CFM_NATIVE_SETGWORLD])(pa, pb);
		break;
	case CFM_PORT_SET_WINDOW_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORTWINDOWPORT])(pa);
		break;
	case CFM_PORT_SET_DIALOG_PORT:
		((void (*)(void *))n->qd_fn[CFM_NATIVE_SETPORTDIALOGPORT])(pa);
		break;
	}
}

/* A cfm_invoke: the guest address is a pointer, and the parameters are r3 to r10 of a Mach-O call */
static uint32_t native_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	return cfm_native_call((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
		uint32_t))(uintptr_t)code, args);
}

/* A function of an image that dyld loaded; the program's own code and the thunks are in memory that dyld does not know */
static int native_is_native(void *ctx, uint32_t address)
{
	Dl_info info;

	(void)ctx;
	return dladdr((const void *)(uintptr_t)address, &info) != 0;
}

static cfm_native_fn carbon_routine(const struct cfm_native *n, const char *name)
{
	unsigned i;

	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++)
		if (strcmp(name, cfm_toolbox_carbon_names[i]) == 0)
			return n->tb_fn[i];
	return NULL;
}

static int native_carbon(void *ctx, const char *name, uint32_t *address)
{
	cfm_native_fn fn = carbon_routine(ctx, name);

	if (fn == NULL)
		return 0;
	*address = (uint32_t)(uintptr_t)fn;
	return 1;
}

static uint32_t native_scratch(void *ctx, uint32_t length)
{
	const struct cfm_native *n = ctx;

	return length <= SCRATCH_SIZE ? n->block_at + BLOCK_SCRATCH : 0;
}

static uint32_t native_application_zone(void *ctx)
{
	return ((const struct cfm_native *)ctx)->block_at + BLOCK_ZONE;
}

static uint32_t native_system_zone(void *ctx)
{
	return ((const struct cfm_native *)ctx)->block_at + BLOCK_SYSZONE;
}

static uint32_t native_trap_area(void *ctx)
{
	return ((const struct cfm_native *)ctx)->trap_at;
}

/* ---- the 60 Hz timer of the vertical retrace tasks: an event loop timer of the main loop (Carbon's InstallEventLoopTimer), so the tasks
   run on the thread that runs the application's event loop, between its events ---- */

/* A task's procedure is a routine descriptor (the thunk NewRoutineDescriptor made, or one the program built as static data) or, in an
   application built for CarbonLib, the transition vector itself; the thunk of a vector is made here. The task is the one argument (A0 on
   the 68k). */
static int native_vbl_run(void *ctx, uint32_t task, uint32_t proc)
{
	struct cfm_native *n = ctx;
	uint32_t thunk = proc, args[CFM_INVOKE_ARGS] = { task };

	if (proc == 0)
		return 1;
	/* a task that 68K code installed has a 68K routine: it takes the task in A0 (uppVBLProcInfo: register-based, one long in A0) and runs on the
	   engine, in this process's main thread, between events as the tasks are */
	if (n->env.m68k != NULL && n->env.m68k->is_68k_task(n->env.m68k->ctx, task)) {
		static const uint32_t vbl_proc_info = 2u | (((3u | (4u << 2)) << 11));
		uint32_t result = 0;

		const char *why = n->env.m68k->call_code(n->env.m68k->ctx, proc, vbl_proc_info, args, &result);

		if (why != NULL)
			fprintf(stderr, "LaunchCFMApp: a vertical retrace task of 68K code stopped: %s\n", why);
		return why == NULL;
	}
	if (cfm_tb_upp_to_thunk(&n->env, "a vertical retrace task", &thunk) != NULL)
		return 0;
	native_invoke(n, thunk, args);
	return 1;
}

/* ---- the retrace tasks of a program that never leaves its own code ----
   The timer above is a timer of the event loop, which turns only when the program calls the Toolbox, so a program that waits for its
   task in a loop of its own code would wait for ever. On a Macintosh a task is an interrupt: it runs between two instructions of the
   program. mldr's PowerPC layer offers that (DARLING_EMU_PPC_TICK_SYSCALL, emu/ppc/emu_ppc_tick.c): a host thread counts the ticks in
   vbl_clock, and the program's thread calls native_vbl_hook at its next safe point, on the program's stack, as a Mixed Mode callback
   is called. The timer stays, for a program that is in a call that the loop serves. Both go through native_vbl_service, which runs
   the tasks once for the ticks that have passed since it last did, so that a tick is never served twice. */

static struct cfm_native *vbl_hook_owner;

/* One run of the tasks. With mldr's clock, for the ticks since the last: one run however many they were (a program that was away for
   longer has not had interrupts queue up, GUESS T28). The tasks are not run inside themselves. */
static void native_vbl_service(struct cfm_native *n)
{
	struct classic_tb_env ce;

	if (n->vbl_busy)
		return;
	if (n->vbl_hooked) {
		uint32_t clock = n->vbl_clock;

		if (clock == n->vbl_served)
			return;
		n->vbl_served = clock;
	}
	n->vbl_busy = 1;
	cfm_tb_classic_env(&n->env, &ce);
	classic_tb_vbl_tick(n->env.classic, &ce, native_vbl_run, n);
	n->vbl_busy = 0;
}

static void native_vbl_fire(void *timer, void *user)
{
	(void)timer;
	native_vbl_service(user);
}

/* Called by mldr at a safe point of the thread that started the clock, with the program counter of the code it interrupted. Only the
   program's own code is interrupted: inside the launcher, the Toolbox or the system's libraries a call may be half done, and the
   tasks (which run the same calls to find them) wait for the next safe point or the timer. A tick that waits stays in vbl_clock (GUESS T29). */
static void native_vbl_hook(uint32_t pc)
{
	if (vbl_hook_owner != NULL && cfm_launch_in_code(pc))
		native_vbl_service(vbl_hook_owner);
}

#if defined(__ppc__)  /* only mldr's PowerPC layer has the clock */
/* A Linux system call as libsystem_kernel makes them (sc with the level 1): the number in r0 (DARLING_EMU_PPC_TICK_SYSCALL of mldr's
   emulation layer), the function in r3, the counter's address in r4 and the period in r5; r3 is 0 on success. */
static int native_tick_syscall(uint32_t fn, uint32_t counter, uint32_t period_ns)
{
	register uint32_t r0 __asm__("r0") = 0x44430002u;
	register uint32_t r3 __asm__("r3") = fn;
	register uint32_t r4 __asm__("r4") = counter;
	register uint32_t r5 __asm__("r5") = period_ns;

	__asm__ volatile(".long 0x44000022" : "+r"(r3) : "r"(r0), "r"(r4), "r"(r5) : "memory", "cr0", "r6", "r7", "r8", "r9", "r10",
		"r11", "r12", "ctr", "lr");
	return r3 == 0;
}

static int native_thread_is_main(void)
{
	return pthread_main_np() != 0;
}
#else
static int native_tick_syscall(uint32_t fn, uint32_t counter, uint32_t period_ns)
{
	(void)fn; (void)counter; (void)period_ns;
	return 0;
}

static int native_thread_is_main(void)
{
	return 0;
}
#endif

/* The tasks run on the main thread, as the event loop's timer does: only the main thread's calls start the clock */
static void native_vbl_hook_start(struct cfm_native *n)
{
	enum { TICK_NS = 16625000 };  /* 60.15 Hz, as the 68K path's tick (classic_vbl.c) */

	if (n->vbl_hooked || !native_thread_is_main())
		return;
	n->vbl_served = n->vbl_clock;
	vbl_hook_owner = n;
	n->vbl_hooked = native_tick_syscall((uint32_t)(uintptr_t)native_vbl_hook, (uint32_t)(uintptr_t)&n->vbl_clock, TICK_NS);
	if (!n->vbl_hooked)
		vbl_hook_owner = NULL;
}

static void native_vbl_hook_stop(struct cfm_native *n)
{
	if (!n->vbl_hooked)
		return;
	native_tick_syscall(0, 0, 0);
	n->vbl_hooked = 0;
	vbl_hook_owner = NULL;
}

static int native_vbl_timer(void *ctx, int on)
{
	struct cfm_native *n = ctx;
	const double tick = 1.0 / 60.0;

	if (n->loop_fn[0] == NULL || n->loop_fn[1] == NULL || n->loop_fn[2] == NULL)
		return 0;
	if (on) {
		void *loop = ((void *(*)(void))n->loop_fn[0])();
		int ok = n->vbl_timer != NULL || (loop != NULL && ((int (*)(void *, double, double, void (*)(void *, void *), void *, void **))
			n->loop_fn[1])(loop, tick, tick, native_vbl_fire, n, &n->vbl_timer) == 0);

		if (ok)
			native_vbl_hook_start(n);
		return ok;
	}
	native_vbl_hook_stop(n);
	if (n->vbl_timer != NULL) {
		((int (*)(void *))n->loop_fn[2])(n->vbl_timer);
		n->vbl_timer = NULL;
	}
	return 1;
}

const char *cfm_native_set_default_directory(struct cfm_native *n, const char *app_path)
{
	/* Files.h: FSRef is 80 bytes, FSCatalogInfo 144, with the volume at offset 2 and the node ID at 8 (kFSCatInfoVolume, kFSCatInfoNodeID) */
	enum { FSREF_SIZE = 80, CATINFO_SIZE = 144, CATINFO_VOLUME = 0x4, CATINFO_NODE_ID = 0x10, VOLUME_AT = 2, NODE_ID_AT = 8 };
	char absolute[PATH_MAX], *slash;
	uint8_t ref[FSREF_SIZE], info[CATINFO_SIZE];
	cfm_native_fn make_ref = carbon_routine(n, "FSPathMakeRef"), catalog_info = carbon_routine(n, "FSGetCatalogInfo"),
		set_vol = carbon_routine(n, "HSetVol");
	int32_t directory;
	int16_t volume;

	if (app_path == NULL || (app_path[0] != '/' && realpath(app_path, absolute) == NULL))
		return "the application has no path to take its folder from";
	if (app_path[0] == '/' && strlen(app_path) >= sizeof absolute)
		return "the path of the application is too long";
	if (app_path[0] == '/')
		strcpy(absolute, app_path);
	slash = strrchr(absolute, '/');
	if (slash == NULL)
		return "the application has no folder";
	if (slash == absolute)
		slash[1] = '\0';  /* the root */
	else
		*slash = '\0';
	if (make_ref == NULL || catalog_info == NULL || set_vol == NULL)
		return "the Toolbox lacks a call that sets the default directory";
	if (((int32_t (*)(const char *, void *, void *))make_ref)(absolute, ref, NULL) != 0
		|| ((int16_t (*)(const void *, uint32_t, void *, void *, void *, void *))catalog_info)(ref, CATINFO_VOLUME | CATINFO_NODE_ID,
			info, NULL, NULL, NULL) != 0)
		return "the folder of the application cannot be found";
	memcpy(&volume, info + VOLUME_AT, sizeof volume);
	memcpy(&directory, info + NODE_ID_AT, sizeof directory);
	if (((int16_t (*)(const uint8_t *, int16_t, int32_t))set_vol)(NULL, volume, directory) != 0)
		return "the folder of the application cannot be made the default directory";
	classic_tb_set_launch_directory(volume, directory);
	return NULL;
}

static uint32_t native_finder_name(void *ctx)
{
	const struct cfm_native *n = ctx;

	if (n->get_finder_name != NULL)
		return (uint32_t)(uintptr_t)n->get_finder_name();
	return n->block_at + BLOCK_FINDER;
}

static uint32_t native_application_name(void *ctx)
{
	const struct cfm_native *n = ctx;

	if (n->get_cur_ap_name != NULL)
		return (uint32_t)(uintptr_t)n->get_cur_ap_name();
	return n->has_name ? n->block_at + BLOCK_NAME : 0;
}

/* The Pascal string of the base name of path at p, cut at the 31 bytes of a Str31 */
static void set_pascal_name(uint8_t *p, const char *path)
{
	const char *base = strrchr(path, '/');
	size_t length;

	base = base != NULL ? base + 1 : path;
	length = strlen(base);
	if (length > NAME_SIZE - 1)
		length = NAME_SIZE - 1;
	p[0] = (uint8_t)length;
	memcpy(p + 1, base, length);
}

const char *cfm_native_init(struct cfm_native *n, const struct cfm_host *host, cfm_native_find find, void *find_ctx,
	const char *app_path)
{
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (!host->open_library(host->ctx, group->images[i])) {
			const char *why = host->library_error != NULL ? host->library_error(host->ctx) : NULL;

			snprintf(n->message, sizeof n->message, "cannot load %s, an image of InterfaceLib's group%s%s", group->images[i],
				why != NULL ? ": " : "", why != NULL ? why : "");
			return n->message;
		}
	for (i = 0; i < CFM_NATIVE_COUNT; i++) {
		n->qd_fn[i] = find(find_ctx, qd_names[i]);
		if (n->qd_fn[i] == NULL) {
			snprintf(n->message, sizeof n->message, "%s is not in the images of InterfaceLib (the QD ppc slice)",
				qd_names[i]);
			return n->message;
		}
	}
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++) {
		n->tb_fn[i] = find(find_ctx, cfm_toolbox_carbon_names[i]);
		if (n->tb_fn[i] == NULL) {
			snprintf(n->message, sizeof n->message, "%s is not in the images of InterfaceLib (the Carbon routine of a classic Toolbox call)",
				cfm_toolbox_carbon_names[i]);
			return n->message;
		}
	}
	{
		cfm_gestalt_install_fn install = (cfm_gestalt_install_fn)(uintptr_t)find(find_ctx, "NewGestaltValue");

		if (install == NULL) {
			snprintf(n->message, sizeof n->message, "NewGestaltValue is not in the images of InterfaceLib (the Gestalt answers of a classic program)");
			return n->message;
		}
		if (cfm_gestalt_install(install) != 0) {
			snprintf(n->message, sizeof n->message, "NewGestaltValue refused a Gestalt answer of a classic program");
			return n->message;
		}
	}
	if (!cfm_vectors_init(&n->vectors)) {
		snprintf(n->message, sizeof n->message, "no lock for the transition vectors of Mach-O function pointers");
		return n->message;
	}
	if (!cfm_upp_init(&n->upp, host)) {
		snprintf(n->message, sizeof n->message, "no routine descriptor pool (the host has no flush, or the lock cannot be made)");
		return n->message;
	}
	/* the Toolbox calls the program's procedure pointers (a dialog's user items, a Time Manager task, a sound channel's callbacks) from its
	   own threads as functions: it asks this process for what it can call (CarbonCore's MixedModeCallable.h) */
	n->callable = (struct cfm_callable){ .upp = &n->upp, .guest = native_guest, .guest_ctx = n };
	n->callable_hook = (struct cfm_callable_hook){ .ctx = &n->callable, .callable = cfm_callable_proc };
	{
		void (*set_hook)(const struct cfm_callable_hook *) = (void (*)(const struct cfm_callable_hook *))(uintptr_t)find(find_ctx, "_MixedModeSetCallableHook");

		/* a CarbonCore without the hook calls the pointers as they are */
		if (set_hook != NULL)
			set_hook(&n->callable_hook);
	}
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &n->block, &n->block_at)) {
		cfm_upp_destroy(&n->upp);
		snprintf(n->message, sizeof n->message, "no guest memory for the zone, the application name and the scratch of the Toolbox calls");
		return n->message;
	}
	_Static_assert(CFM_NATIVE_TRAP_STUBS_AT + CLASSIC_TB_STUB_AREA_BYTES + 2 <= CFM_PAGE_SIZE, "the trap stub area fits a page, after the engine's exception stubs");
	if (!host->map(host->ctx, CFM_PAGE_SIZE, &n->trap_block, &n->trap_at)) {
		cfm_upp_destroy(&n->upp);
		snprintf(n->message, sizeof n->message, "no guest memory for the trap addresses");
		return n->message;
	}
	n->system_zone_at = n->block_at + BLOCK_SYSZONE;
	memcpy(n->block + BLOCK_FINDER, "\006Finder", 7);
	n->has_name = app_path != NULL;
	n->get_cur_ap_name = NULL;
	/* LMSetFinderName is a CarbonCore import, so LMGetFinderName of the bridge reads CarbonCore's string too */
	n->get_finder_name = (uint8_t *(*)(void))(uintptr_t)find(find_ctx, "LMGetFinderName");
	if (n->has_name)
	{
		void (*set_name)(const uint8_t *) = (void (*)(const uint8_t *))(uintptr_t)find(find_ctx, "LMSetCurApName");
		uint8_t *(*get_name)(void) = (uint8_t *(*)(void))(uintptr_t)find(find_ctx, "LMGetCurApName");

		set_pascal_name(n->block + BLOCK_NAME, app_path);
		/* CarbonLib and the classic bridge read the same Pascal string when CarbonCore owns it. */
		if (set_name != NULL && get_name != NULL) {
			set_name(n->block + BLOCK_NAME);
			n->get_cur_ap_name = get_name;
		}
	}
	n->qd = (struct cfm_qd_source){ .ctx = n, .the_port = native_the_port, .pattern = native_pattern,
		.arrow = native_arrow, .screen_bits = native_screen_bits };
	n->tb = (struct cfm_toolbox_source){ .ctx = n, .carbon = native_carbon, .scratch = native_scratch,
		.application_zone = native_application_zone, .application_name = native_application_name, .finder_name = native_finder_name,
		.system_zone = native_system_zone, .trap_area = native_trap_area, .vbl_timer = native_vbl_timer };
	n->env = (struct cfm_bridge_env){ .ctx = n, .guest = native_guest, .qd = &n->qd, .init_cursor = native_init_cursor,
		.upp = &n->upp, .vectors = &n->vectors, .call = native_invoke, .change_port = native_change_port, .the_port_at = &n->the_port_at,
		.tb = &n->tb, .host = host, .classic = classic_tb_process(), .is_native = native_is_native };
	n->the_port_at = 0;
	/* the event loop's functions are optional: without them the vertical retrace tasks are installed but never run */
	n->loop_fn[0] = find(find_ctx, "GetMainEventLoop");
	n->loop_fn[1] = find(find_ctx, "InstallEventLoopTimer");
	n->loop_fn[2] = find(find_ctx, "RemoveEventLoopTimer");
	classic_tb_set_zones(n->env.classic, n->block_at + BLOCK_ZONE, n->block_at + BLOCK_SYSZONE);
	{
		size_t count;
		const struct classic_tb_trap *list = classic_trap_list(&count);

		classic_tb_set_traps(n->env.classic, list, count, list != NULL ? n->trap_at + CFM_NATIVE_TRAP_STUBS_AT : 0);
	}
	return NULL;
}

cfm_native_fn cfm_native_find_in_toolbox(void *ctx, const char *name)
{
	const struct cfm_host *host = ctx;
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;
	uint32_t address;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (host->lookup(host->ctx, group->images[i], name, &address))
			return (cfm_native_fn)(uintptr_t)address;
	return NULL;
}

/* The Movie Toolbox calls, which the classic layer's QuickTime traps ask for */
cfm_native_fn cfm_native_find_in_quicktime(void *ctx, const char *name)
{
	const struct cfm_host *host = ctx;
	const struct cfm_library_group *group = cfm_library_group("QuickTimeLib");
	unsigned i;
	uint32_t address;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (host->lookup(host->ctx, group->images[i], name, &address))
			return (cfm_native_fn)(uintptr_t)address;
	return NULL;
}

/* The Carbon Printing Manager's calls (PrintCore and Print), which only the classic layer's Printing Manager asks for */
cfm_native_fn cfm_native_find_in_printing(void *ctx, const char *name)
{
	const struct cfm_host *host = ctx;
	const struct cfm_library_group *group = cfm_library_group("Darling;Printing");
	unsigned i;
	uint32_t address;

	for (i = 0; group != NULL && i < group->image_count; i++)
		if (host->lookup(host->ctx, group->images[i], name, &address))
			return (cfm_native_fn)(uintptr_t)address;
	return NULL;
}
