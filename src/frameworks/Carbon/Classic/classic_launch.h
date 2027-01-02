/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic 68k back end of the launcher (plan task L5, first half): what LaunchCFMApp does with a classic CODE application or desk accessory,
   which it recognises as a regular file whose data fork is not a PEF container (plan 12, "launcher front end"). It opens the
   application's resource fork through cfm_resfork_open, runs the kind check, builds the classic image, and initialises the
   Gestalt answers, the Segment Loader, the Memory Manager and the low-memory mirror. The 68k run loop is the second half
   (task L5b, after the engine's hostlib): until it exists the launch ends, after printing what it prepared, with
   CLASSIC_EXIT_RUN_LOOP_PENDING.

   Sources: Inside Macintosh: Processes, Segment Manager (CODE 0) and Macintosh Toolbox Essentials, Event Manager (SIZE), through the image
   builder (classic_image.h); Mac OS Runtime Architectures, chapter 1 (cfrg), through classic_kind. */
#ifndef CLASSIC_LAUNCH_H
#define CLASSIC_LAUNCH_H

#include <stdio.h>

#include "../LaunchCFMApp/cfm_app_files.h"
#include "../LaunchCFMApp/cfm_file.h"
#include "../LaunchCFMApp/cfm_host.h"
#include "classic_carbon_host.h"
#include "classic_image.h"
#include "classic_lm.h"
#include "classic_mem.h"
#include "classic_mirror.h"
#include "classic_grafport.h"
#include "classic_segload.h"

/* The environment variable that picks the CPU model, as a number from enum classic_model ("68000" to "68040"); unset is the
   68030 (plan 3, Q3). Any other value, an empty one included, is refused. */
#define CLASSIC_MODEL_ENV "DARLING_M68K_MODEL"
#define CLASSIC_DEFAULT_MODEL CLASSIC_MODEL_68030
/* DARLING_M68K_UNSERVED=report makes a run list every trap that has no routine instead of stopping at the first: each such call returns
   the Operating System error unimpErr (-4) in D0 with no arguments removed from the stack, and the run goes on; when it ends, one line per
   trap names its trap word, its name, how many times it was called and where it was first called. Unset, the run stops at the first one
   (classic_run.c, "the untranslated-trap report"). Any other value is ignored. */
#define CLASSIC_UNSERVED_ENV "DARLING_M68K_UNSERVED"
/* DARLING_M68K_ADDRESSING picks the addressing mode, "24" or "32", over the rule of classic_addressing.h (which any other value, an
   empty one included, is refused) */
#include "classic_addressing.h"

/* classic_launch's results besides an exit status of the application. */
#define CLASSIC_LAUNCH_NOT_CLASSIC (-1)  /* not a classic CODE application or DRVR accessory: nothing was printed or changed */
#define CLASSIC_EXIT_FAILURE 1           /* a classic application that could not be prepared: the message is on err */
#define CLASSIC_EXIT_RUN_LOOP_PENDING 69 /* prepared, and stopped because the run loop is not built (task L5b); EX_UNAVAILABLE of sysexits.h (GUESS C50) */

/* Everything a launch prepares. The run loop (task L5b) takes it from classic_launch_prepare. It must stay where it is: the Memory
   Manager, the mirror and the low-memory accessors point into it. */
struct classic_cfm68k_app;

/* Offset and length in the data fork, after any MacBinary header. Length zero means through EOF. */
struct classic_ppc_range {
	int found;
	uint32_t offset, length;
};

struct classic_launch {
	struct classic_ppc_range ppc;
	enum classic_model model;
	int16_t opened_res_ref;
	const char *res_path;                   /* the application's path and file as classic_launch_prepare got them, which the caller keeps: where its resource fork is read from (cfm_resfork_read) */
	const struct cfm_file *res_file;
	/* Set by the run loop: the CODE resource that _LoadSeg gets comes through the routine in the Resource Manager's check-load vector, if the program has
	   patched one (classic_run.c, segment_code_hook): 1 with the bytes of the resource (valid until the next trap) and, in *handle, the guest address
	   of the locked handle in the zone that holds them, 0 to read it as usual. */
	int (*code_hook)(void *ctx, int16_t id, const uint8_t **data, uint32_t *size, uint32_t *handle);
	void *code_hook_ctx;
	struct classic_carbon_host carbon;
	struct classic_image img;
	struct classic_segloader seg;
	enum classic_kind kind;                 /* CODE, or CFM68K: prepared by classic_cfm68k_load into cfm68k */
	struct classic_cfm68k_app *cfm68k;      /* a CFM-68K application's prepared container (kind CFM68K only; allocated, freed by classic_launch_free) */
	struct classic_region init_block;       /* CFM68K: the fragment initialization block at its start (cfm_initblock.h), then a copy of the container it locates */
	struct classic_region file_names;       /* the names block of classic_files_bind, where guest memory has a base (env.base), else empty */
	uint32_t main_result;                   /* CFM68K: what the application's main returned (D0), once it has run */
	uint32_t app_term;                      /* CFM68K: the vector of the application's termination routine, once its init succeeded (0: none yet); task C5-4a runs it at quit */
	struct classic_lm lm;
	struct classic_glue_env env;
	struct classic_mem mem;
	struct classic_mirror mirror;
	struct classic_grafport qd;  /* the shadow ports of the application (a 68k launch only) */
	struct classic_carbon seam;  /* what the layers above the heap allocate through: classic_mem_seam (the zone's allocation for 24-bit addressing) */
	/* the CODE resources of the zone (24-bit addressing): the resource's handle of the zone (the segment runs from the handle's own block, locked
	   while it is loaded, as from a CODE handle of a Mac, and is not copied), or a copy in a nonrelocatable block at `at` for a resource that is not in the zone */
	struct classic_code_block { int16_t id; uint32_t at, handle; } *code;
	size_t ncode, capcode;
	int preloaded;  /* the resources of the application's file with the resPreload attribute are in the zone (classic_launch.c, preload_resources) */
	/* GetDiskFragment's file read (classic_fork_read, set by the run loop's launch; NULL where classic_files.c is not linked): classic_run.c hands it
	   to the CFM front end, whose selector 2 is not served without it */
	int16_t (*fork_read)(const void *spec, uint32_t offset, uint32_t length, uint8_t **buf, uint32_t *got);
	void (*set_record_heap)(const struct classic_record_heap *);  /* _MemorySetRecordHeap, once the zone's heap is installed (24-bit addressing) */
	const struct cfm_host *records_host;  /* what maps another region of the record heap (classic_mem_record_source) */
	uint64_t records_limit;  /* the regions of the record heap end below this address: what the program can address */
	/* The launcher's PowerPC host (cfm_host_posix.h), set by classic_launch: the fragments of PowerPC code a 68k program loads are prepared and
	   called through it (classic_cfm_set_powerpc, the Mixed Mode switch of classic_run.c). NULL where nothing can run PowerPC code (the host tests). */
	const struct cfm_host *ppc_host;
	/* Optional: makes the 68k engine for classic_run where a guest address is not a host address (env.base is not NULL): what m68k_create does,
	   over the guest memory at env.base. The arguments are m68k_create's. NULL where a guest address is a host address, as in LaunchCFMApp. */
	struct m68k_ctx *(*create_engine)(const struct classic_glue_env *env, uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs);
};

/* Prepares the program at path (file is cfm_file_load's unwrapped MacBinary record when loaded, else NULL): 0 if it is ready to
   run, CLASSIC_LAUNCH_NOT_CLASSIC, or CLASSIC_EXIT_FAILURE after a message on err ("LaunchCFMApp: <path>: <what>"). Warnings of the
   image builder (a SIZE without the 32-bit flag) go to err too. A classic application is a file with a resource fork that has CODE 0
   and either no cfrg 0 (kind CODE) or one whose fragments are all 68k (CFM-68K, kind CFM68K: its container is prepared here by
   classic_cfm68k_load, with its initialization block; classic_run starts it at its init and main vectors). A cfrg with a PowerPC fragment is the CFM path's; a file with no CODE 0
   is accepted when it contains DRVR resources and is run by the built-in desk host; otherwise it is not an application. */
int classic_launch_prepare(struct classic_launch *l, const char *path, const struct cfm_file *file, const struct cfm_host *host,
	FILE *err);
void classic_launch_free(struct classic_launch *l);

/* The hand-off of the launcher's front end (cfm_main): prepares the application and runs it to its end (classic_run.h) where the run
   loop is built in (LaunchCFMApp, CLASSIC_RUN_LOOP); the host tests, which do not link the engine, stop after the preparation with
   CLASSIC_EXIT_RUN_LOOP_PENDING. documents are the files the application is to open, as if they had been opened with it in the Finder (cfm_app_files.h,
   classic_segload_set_files); none is a count of 0. Returns CLASSIC_LAUNCH_NOT_CLASSIC or an exit status. The caller zeroes ppc. When declining a PowerPC
   application, return its data-fork range there if present. */
int classic_launch(const char *path, const struct cfm_file *file, const struct cfm_host *host, const struct cfm_app_files *documents,
	FILE *err, struct classic_ppc_range *ppc);

/* The same range for an application whose data fork starts with a PEF container: reads cfrg 0 of the current resource file, which the
   caller has made the application's. Returns 0, or an exit status after saying on err what is wrong with the resource. */
int classic_ppc_application(const char *path, const struct cfm_host *host, struct classic_ppc_range *ppc, FILE *err);

/* The low-memory window of a PowerPC (PEF) application of the classic Toolbox, which reads the system's global variables at their
   fixed addresses: maps a backing store of CLASSIC_LOWMEM_SIZE bytes through host, fills it (CurApName from the base name of path,
   CurApRefNum from app_refnum, and the other globals classic_lowmem_fill_process sets) and registers it with host->register_lowmem. 1 if the window is
   registered or the host cannot serve one; 0 after a message on err. */
int classic_process_lowmem(const char *path, const struct cfm_host *host, int16_t app_refnum, FILE *err);

/* For a PEF application: whether it gets the classic screen, and the screen if it does (classic_screen.h). Its resource file is the
   current one. Nonzero when the screen was started. */
int classic_process_screen(const char *path, const struct cfm_file *file, const struct cfm_host *host, int carbon);

#endif
