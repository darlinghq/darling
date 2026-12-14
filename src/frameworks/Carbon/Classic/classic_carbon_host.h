/* SPDX-License-Identifier: GPL-3.0-only */
/* The Carbon calls of the classic layer (struct classic_carbon, classic_carbon.h) and the application's resources, over the
   routines of the launcher's process: LaunchCFMApp does not link CarbonCore, it finds the routines by name through the host
   (cfm_host.h, find_routine), as cfm_resource.h does for the Resource Manager's open calls. Plain C: the tests give it routines of
   their own. */
#ifndef CLASSIC_CARBON_HOST_H
#define CLASSIC_CARBON_HOST_H

#include "../LaunchCFMApp/cfm_host.h"
#include "classic_carbon.h"
#include "classic_image.h"
#include "classic_reshandle.h"

#define CLASSIC_CARBON_ROUTINES 48

struct classic_carbon_host {
	struct classic_carbon carbon;  /* ctx is this struct; every member but res_load is set once bound */
	cfm_routine fn[CLASSIC_CARBON_ROUTINES];
	/* CarbonCore's Resource Manager on Carbon handles, for the resource handles of a 24-bit application (classic_reshandle.h); every
	   entry is NULL where CarbonCore lacks the routine */
	struct classic_res_ops res;
	/* Exclusive upper bound for pointers and handles handed to the 68k guest (4 GiB by default; narrowed to 16 MiB on 24-bit
	   68000 and 68010 models). Any block outside [CLASSIC_LOWMEM_SIZE, address_limit) is freed and refused with memFullErr. */
	uint64_t address_limit;
	/* the reference number of the application's own resource file (CurApRefNum), 0 until the launcher has opened it */
	int16_t app_ref;
	/* Set by the run loop for an application with 32-bit addressing: a CODE resource that the Resource Manager finds but has not read
	   (a look-up with ResLoad off gives an empty handle) is loaded through this routine, which gives it the check-load vector of the
	   application if it has patched one (classic_run.c) and loads it otherwise; nonzero if the handle holds the resource afterwards.
	   NULL: the resource is read by Get1Resource as it is. */
	int (*check_load)(void *ctx, void *handle);
	void *check_ctx;
};

/* Looks up every routine the seam needs. CLASSIC_ERR_HOST naming the routine that CarbonCore lacks, or if the host has no
   find_routine; LMGetResLoad is optional (res_load stays NULL, as classic_carbon.h allows). */
enum classic_status classic_carbon_host_bind(struct classic_carbon_host *c, const struct cfm_host *host, struct classic_error *err);

/* Closes a resource file opened by cfm_resfork_open when a launch aborts or finishes. */
void classic_carbon_host_close_res_file(struct classic_carbon_host *c, int16_t ref);

/* The resource of that type and ID in the current resource file (Get1Resource: the application's fork is the only file the
   launcher opens), as its bytes in guest byte order. The handle stays in the resource map, so the bytes stay valid. Nonzero if the
   resource exists and has data. */
int classic_carbon_host_get_resource(struct classic_carbon_host *c, uint32_t type, int16_t id, const uint8_t **data, uint32_t *length);

/* The same for the CODE resource of the application's own resource file, whichever file is current (the Segment Manager's file, CurApRefNum). */
int classic_carbon_host_get_code(struct classic_carbon_host *c, int16_t id, const uint8_t **data, uint32_t *length);

/* Loads and locks a non-empty CODE id in guest memory at or above 64 KiB and below limit, for classic_segio (classic_segload.h). */
int classic_carbon_host_load_code(struct classic_carbon_host *c, int16_t id, uint64_t limit, uint8_t **host, uint32_t *address,
	uint32_t *length);
void classic_carbon_host_release_code(struct classic_carbon_host *c, int16_t id);

#endif
