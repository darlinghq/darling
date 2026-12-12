/* SPDX-License-Identifier: GPL-3.0-only */
/* The preparing half of a CFM-68K application's launch: libpef's container preparation (cfm_launch.h) run over a classic image.
   This file is the host adapter that lets cfm_prepare map, protect and flush through the classic image's host seam. */
#ifndef CLASSIC_CFM68K_LOAD_H
#define CLASSIC_CFM68K_LOAD_H

#include "cfm_host.h"
#include "classic_image.h"

/* The cfm_host a CFM-68K application is prepared with. host.ctx points at the adapter itself, so the adapter must not move
   while host is in use; img and ch must outlive it. */
struct classic_cfm68k_adapter {
	struct cfm_host host;
	const struct classic_image *img;
	const struct classic_host *ch;
	struct classic_error map_err;  /* why the last map failed: classic_map's message, which cfm_error quotes */
};

/* Fills a: runs_m68k set; map is classic_map (page aligned, at or above the low-memory block, ending below img->address_limit,
   so a 24-bit image gets regions below 16 MiB); protect succeeds and does nothing (guest memory is not host-protected under
   the 68k engine, GUESS C73); flush does nothing (the engine decodes every instruction as it runs); everything else NULL, in
   particular m68k_stub, so a container that imports is still refused (CFM_ERR_M68K_IMPORTS) until the 68k import stubs of C5.
   The regions it maps are not tracked by classic_image_free: they live until the process exits, as the launcher runs one
   application per process. */
void classic_cfm68k_host_init(struct classic_cfm68k_adapter *a, const struct classic_image *img, const struct classic_host *ch);

#endif
