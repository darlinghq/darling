/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_native.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_gestalt.h"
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

static int native_carbon(void *ctx, const char *name, uint32_t *address)
{
	const struct cfm_native *n = ctx;
	unsigned i;

	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++)
		if (strcmp(name, cfm_toolbox_carbon_names[i]) == 0) {
			*address = (uint32_t)(uintptr_t)n->tb_fn[i];
			return 1;
		}
	return 0;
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

/* A task's procedure is a routine descriptor (the thunk NewRoutineDescriptor made) or, in an application built for CarbonLib, the
   transition vector itself; the thunk of a vector is made here. The task is the one argument (A0 on the 68k). */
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
	if (!cfm_upp_is_thunk(&n->upp, proc) && !cfm_upp_thunk(&n->upp, proc, &thunk))
		return 0;
	native_invoke(n, thunk, args);
	return 1;
}

static void native_vbl_fire(void *timer, void *user)
{
	struct cfm_native *n = user;
	struct classic_tb_env ce;

	(void)timer;
	cfm_tb_classic_env(&n->env, &ce);
	classic_tb_vbl_tick(n->env.classic, &ce, native_vbl_run, n);
}

static int native_vbl_timer(void *ctx, int on)
{
	struct cfm_native *n = ctx;
	const double tick = 1.0 / 60.0;

	if (n->loop_fn[0] == NULL || n->loop_fn[1] == NULL || n->loop_fn[2] == NULL)
		return 0;
	if (on) {
		void *loop = ((void *(*)(void))n->loop_fn[0])();

		return n->vbl_timer != NULL || (loop != NULL && ((int (*)(void *, double, double, void (*)(void *, void *), void *, void **))
			n->loop_fn[1])(loop, tick, tick, native_vbl_fire, n, &n->vbl_timer) == 0);
	}
	if (n->vbl_timer != NULL) {
		((int (*)(void *))n->loop_fn[2])(n->vbl_timer);
		n->vbl_timer = NULL;
	}
	return 1;
}

const char *cfm_native_set_default_directory(struct cfm_native *n, const char *app_path)
{
	char absolute[PATH_MAX], *slash;
	size_t length, i;
	uint8_t *pascal = n->block + BLOCK_SCRATCH;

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
	length = strlen(absolute);
	if (length > 255)
		return "the folder of the application has a name of more than 255 bytes";
	pascal[0] = (uint8_t)length;
	for (i = 0; i < length; i++)
		pascal[1 + i] = (uint8_t)absolute[i];
	for (i = 0; i < CFM_TOOLBOX_CARBON_COUNT; i++)
		if (strcmp(cfm_toolbox_carbon_names[i], "HSetVol") == 0) {
			((int (*)(const uint8_t *, int, int))n->tb_fn[i])(pascal, 0, 0);
			return NULL;
		}
	return "the Toolbox has no HSetVol";
}

static uint32_t native_finder_name(void *ctx)
{
	return ((const struct cfm_native *)ctx)->block_at + BLOCK_FINDER;
}

static uint32_t native_application_name(void *ctx)
{
	const struct cfm_native *n = ctx;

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
	n->callable = (struct cfm_callable){ .upp = &n->upp };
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
	if (n->has_name)
		set_pascal_name(n->block + BLOCK_NAME, app_path);
	n->qd = (struct cfm_qd_source){ .ctx = n, .the_port = native_the_port, .pattern = native_pattern,
		.arrow = native_arrow, .screen_bits = native_screen_bits };
	n->tb = (struct cfm_toolbox_source){ .ctx = n, .carbon = native_carbon, .scratch = native_scratch,
		.application_zone = native_application_zone, .application_name = native_application_name, .finder_name = native_finder_name,
		.system_zone = native_system_zone, .trap_area = native_trap_area, .vbl_timer = native_vbl_timer };
	n->env = (struct cfm_bridge_env){ .ctx = n, .guest = native_guest, .qd = &n->qd, .init_cursor = native_init_cursor,
		.upp = &n->upp, .vectors = &n->vectors, .call = native_invoke, .change_port = native_change_port, .the_port_at = &n->the_port_at,
		.tb = &n->tb, .host = host, .classic = classic_tb_process() };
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
