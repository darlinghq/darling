/* SPDX-License-Identifier: GPL-3.0-only */
/* The preparing half of a CFM-68K application's launch: libpef's container preparation (cfm_launch.h) run over a classic image.
   This file is the host adapter that lets cfm_prepare map, protect and flush through the classic image's host seam. */
#ifndef CLASSIC_CFM68K_LOAD_H
#define CLASSIC_CFM68K_LOAD_H

#include "cfm_host.h"
#include "cfm_launch.h"
#include "classic_image.h"

/* The cfm_host a CFM-68K application is prepared with. host.ctx points at the adapter itself, so the adapter must not move
   while host is in use; img and ch must outlive it. */
struct classic_cfm68k_adapter {
	struct cfm_host host;
	const struct classic_image *img;
	const struct classic_host *ch;
	struct classic_error map_err;  /* why the last map failed: classic_map's message, which cfm_error quotes */
	uint8_t *tvect_host;           /* the page the imports' transition vectors are carved from, and what is left of it */
	uint32_t tvect_address, tvect_left;
	uint32_t (*call)(void *ctx, uint32_t tvect, uint32_t arg);  /* what host.call runs: the init and term routines of a fragment the program loads */
	void *call_ctx;
};

/* Fills a: runs_m68k set; map is classic_map (page aligned, at or above the low-memory block, ending below img->address_limit,
   so a 24-bit image gets regions below 16 MiB); protect succeeds and does nothing (guest memory is not host-protected under
   the 68k engine, GUESS C73); flush does nothing (the engine decodes every instruction as it runs); alloc_tvect carves the transition
   vectors of imports out of a page it maps; open_library succeeds, has_library has the libraries the import table (classic_mm.h)
   has a name of and no other (a weak import of another is absent, a strong one is refused), and lookup finds the names of that table
   and nothing else; m68k_stub answers the
   imports of that table (NewRoutineDescriptor, DisposeRoutineDescriptor, CallUniversalProc and NewGestalt, from InterfaceLib) with the image's
   import stubs and m68k_mixedmode is set, so any other import is still refused by name (CFM_MISS_MARSHAL); everything else NULL.
   The regions it maps are not tracked by classic_image_free: they live until the process exits, as the launcher runs one
   application per process. */
void classic_cfm68k_host_init(struct classic_cfm68k_adapter *a, const struct classic_image *img, const struct classic_host *ch);

/* Makes host.call run call(call_ctx, tvect, arg): the engine's way into a loaded fragment's init (arg is the init block) and term (arg 0) routine.
   Without it host.call is NULL, which is right for an application, whose own routines the engine runs. */
void classic_cfm68k_adapter_set_call(struct classic_cfm68k_adapter *a, uint32_t (*call)(void *ctx, uint32_t tvect, uint32_t arg), void *call_ctx);

/* Whether address is in a section of f other than the one at data_at (the data section): what the code address of a transition vector must be */
int classic_cfm68k_in_other_section(const struct cfm_fragment *f, uint32_t data_at, uint32_t address);

/* A CFM-68K application prepared on a classic image. */
struct classic_cfm68k_app {
	struct cfm_fragment fragment;  /* main, init and term vectors (fragment.entries) and the sections; the caller frees it with
	                                  classic_cfm68k_free, and C5 reads term from it at exit */
	uint16_t last_code;            /* rseg 0's last valid CODE resource ID */
	uint32_t world_start;          /* the data section's address, as registered with Mixed Mode; 0 when nothing is registered */
};

/* Prepares the application of res on img: finds its rseg descriptor and PEF container (classic_cfm68k_find), prepares the container
   through host (a classic_cfm68k_adapter's host, or one that adds import stubs) with its data section, the A5 world, placed at
   A5 minus the descriptor's below-A5 size inside img's world (so the jump table CODE 0 copied there is overwritten by the
   section's own, RT Figures 9-2 and 9-4; the two are not compared), and checks what the world and the container must
   agree on: the main vector (and the init vector, if there is one) name a code address inside a section other than the data section and hold img->a5 as
   their A5 (CFM68K.md CG9). Every failure is CLASSIC_ERR_RESOURCE naming what is wrong, and leaves *app zeroed, so classic_cfm68k_free(app) is safe after
   any outcome. Nothing runs the application. Imports
   are the host's to resolve; the production adapter refuses a container that has them (C5). */
enum classic_status classic_cfm68k_load(const struct classic_image *img, const struct classic_res *res, const struct cfm_host *host,
	struct classic_cfm68k_app *app, struct classic_error *err);

/* Closes a prepared application: unregisters its data section from Mixed Mode and frees the fragment, then zeroes *app. Safe on a zeroed
   app (a failed or never-run load). The one place an app's fragment is freed, so a second load at the same address is not refused as an overlap. */
void classic_cfm68k_free(struct classic_cfm68k_app *app);

#endif
