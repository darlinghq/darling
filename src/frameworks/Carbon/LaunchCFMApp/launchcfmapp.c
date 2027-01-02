/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp, the helper that runs a PEF application: a PowerPC Mach-O program, built only for the ppc slice
   (cmake/darling_ppc.cmake). It is the POSIX host of cfm_host_posix.h with the call thunk of cfm_call.s, and the bridge
   routines of cfm_bridge.h served by the gate of cfm_gate.h over the native environment of cfm_native.h. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfm_applibs.h"
#include "cfm_appheap.h"
#include "cfm_quit_alert.h"
#include "cfm_gate.h"
#include "cfm_fragments_carbon.h"
#include "cfm_host_posix.h"
#include "cfm_main.h"
#include "cfm_native.h"
#include "cfm_native_m68k.h"
#include "cfm_records.h"
#include "classic_menus.h"
#include "classic_ppcmem.h"
#include "classic_windows.h"

#define CARBONSOUND_IMAGE "/System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/CarbonSound.framework/Versions/A/CarbonSound"
#define HISERVICES_IMAGE "/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices"
#define CARBONCORE "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"

extern uint32_t cfm_call(const uint32_t *tvect, uint32_t arg);

static uint32_t call(uint32_t tvect, uint32_t arg)
{
	return cfm_call((const uint32_t *)(uintptr_t)tvect, arg);
}

/* A 68000 or 68010 reaches 24 address bits (Inside Macintosh: Memory, "The 24-bit memory model"): everything of a classic application
   must lie in the first 16 MiB, so for those two models the maps are placed from 4 MiB up, inside the low memory that
   cfm_posix_reserve_low holds (GUESS L8: what lies below 4 MiB is left to the program's stray accesses). Any other model, and every PowerPC
   program, maps where the system chooses. */
static uintptr_t map_hint(void)
{
	const char *model = getenv("DARLING_M68K_MODEL");

	return model != NULL && (strcmp(model, "68000") == 0 || strcmp(model, "68010") == 0) ? 0x00400000u : 0;
}

/* Core Foundation takes the process path, and with it the main bundle, from the environment variable CFProcessPath when it is set, else
   from the executable, which is this launcher. exec of a classic application sets it to the application's path when that path is
   absolute (libsystem_kernel, execve.c); a relative one ("./Application") or a direct run of the launcher leaves it unset, and the main
   bundle was the launcher's folder. The application's absolute path takes its place then, before the toolbox, and with it Core
   Foundation, is loaded. A value already there is kept. */
static void set_process_path(const char *app)
{
	char full[PATH_MAX];

	if (getenv("CFProcessPath") == NULL && realpath(app, full) != NULL)
		setenv("CFProcessPath", full, 1);
}

static int program_routine(void *ctx, const char *name, uint32_t *address)
{
	/* the heap of a 68k program, else that of a classic PowerPC program */
	classic_ppcmem_fn fn = classic_ppcmem_routine(name);

	(void)ctx;
	if (fn == NULL)
		fn = (classic_ppcmem_fn)cfm_appheap_routine(name);
	/* a MenuHandle is a MenuInfo record for a program of InterfaceLib */
	{
		classic_ppcmem_fn menu = classic_menu_cfm_routine(name, fn);

		if (menu != NULL)
			fn = menu;
	}
	/* a window or dialog that the program gives storage for has its record there */
	if (cfm_records_routine(name) != NULL)
		fn = (classic_ppcmem_fn)cfm_records_routine(name);
	return fn != NULL && cfm_posix_guest_address((const void *)(uintptr_t)fn, address);
}

static struct cfm_native native;
static int (*observe_with_host)(void *ctx, void (*observer)(uint32_t front));

/* The classic layer names a window that the program has in its own storage by that storage (classic_windows.c), where it has the window list */
static int observe_windows(void *ctx, void (*observer)(uint32_t front))
{
	if (classic_windows_env() == NULL)
		return observe_with_host(ctx, observer);
	classic_windows_observe_front(observer);
	return 1;
}

/* A Carbon program's window references are Darling's, and so are its callbacks' */
static void set_classic_program(void *ctx, int classic)
{
	cfm_records_set_classic(ctx, classic);
	native.upp.entry = classic ? cfm_records_callback_entry(native.env.host) : 0;
}

static int record_wrap(void *ctx, const char *library, const char *name, uint32_t address, uint32_t *wrapped)
{
	(void)ctx;
	return cfm_records_wrap(native.env.host, library, name, address, wrapped);
}

int main(int argc, char **argv)
{
	/* static: a termination routine runs after main returns, and may call a bridge routine or GetSharedLibrary,
	   which reach all of these */
	static struct cfm_posix posix_state;
	static struct cfm_host host;
	static struct cfm_fragments fragments;
	const char *why;
	uint32_t dispatch, hook, set_app, null_output;
	int status;

	if (cfm_quit_alert_run(argc, argv, &status))
		return status;
	if (argc > 1) {
		set_process_path(argv[1]);
		cfm_quit_alert_arm(argv[1]);
	}
	cfm_posix_init(&posix_state, map_hint(), call, &host);
	cfm_posix_reserve_low(&posix_state);
	why = cfm_native_init(&native, &host, cfm_native_find_in_toolbox, &host, argc > 1 ? argv[1] : NULL);
	if (why != NULL) {
		fprintf(stderr, "LaunchCFMApp: %s\n", why);
		return 1;
	}
	host.set_gestalt = native.set_gestalt;
	/* 68K routines of the application (Mixed Mode) and the engine that runs them; the engine itself is made at the first one */
	why = cfm_native_attach_m68k(&native);
	if (why != NULL) {
		fprintf(stderr, "LaunchCFMApp: %s\n", why);
		return 1;
	}
	/* a classic 68k program that loads PowerPC code gives that code's 68K side to its own engine (Classic/classic_run.c) */
	host.route_mixed_mode_68k = cfm_native_route_m68k;
	/* and that code's Memory Manager is the one of the program's heap */
	host.program_routine = program_routine;
	host.set_classic_program = set_classic_program;
	host.record_wrap = record_wrap;
	observe_with_host = host.observe_windows;
	host.observe_windows = observe_windows;
	/* the folder of the application is the default directory, as when the system launches an application; a launch goes on without it */
	if (argc > 1)
		(void)cfm_native_set_default_directory(&native, argv[1]);
	if (!cfm_posix_guest_address((const void *)(uintptr_t)cfm_gate_dispatch, &dispatch)) {
		fprintf(stderr, "LaunchCFMApp: the gate is not in 32-bit address space\n");
		return 1;
	}
	cfm_posix_set_bridge(&posix_state, &native.env, dispatch);

	if (!cfm_fragments_init(&fragments, &host)) {
		fprintf(stderr, "LaunchCFMApp: cannot make the table of code fragment connections\n");
		return 1;
	}
	native.env.fragments = &fragments;
	/* import libraries of the program's own files */
	if (argc > 1)
		cfm_applibs_init(&host, &fragments, argv[1]);
	cfm_main_set_fragments(&fragments);
	/* CarbonCore is found at its install path, so that LaunchCFMApp does not link it; a program without it can still run */
	if (host.open_library(host.ctx, CARBONCORE) && host.lookup(host.ctx, CARBONCORE, "__cfm_register_fragment_loader", &hook))
		cfm_fragments_register_with_carbon(&fragments, (cfm_register_loader_fn)(uintptr_t)hook);
	else
		fprintf(stderr, "LaunchCFMApp: CarbonCore has no loader hook: GetSharedLibrary and FindSymbol will fail\n");
	/* the Process Manager reports the program as the application file of this process (HIServices finds it at its install path as well) */
	if (argc > 1 && host.open_library(host.ctx, HISERVICES_IMAGE) && host.lookup(host.ctx, HISERVICES_IMAGE, "_HIProcessSetApplicationFile", &set_app))
		((void (*)(const char *))(uintptr_t)set_app)(argv[1]);
	/* the Sound Manager of the classic system always had sound output: without a sound device a channel still runs, silently and in real
	   time (CarbonSound, _SndSetNullOutputWhenUnavailable) */
	if (host.open_library(host.ctx, CARBONSOUND_IMAGE) && host.lookup(host.ctx, CARBONSOUND_IMAGE, "_SndSetNullOutputWhenUnavailable", &null_output))
		((void (*)(int))(uintptr_t)null_output)(1);
	status = cfm_main(argc, argv, &host, stderr);
	if (cfm_main_failed())
		cfm_quit_alert(status);
	return status;
}
