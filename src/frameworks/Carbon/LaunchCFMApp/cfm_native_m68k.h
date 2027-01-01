/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68k engine of the PowerPC process: gives the bridge environment of cfm_native.h the 68K side of Mixed Mode (cfm_mm68k.h). The
   engine is created when 68K code first runs, not here. Kept apart from cfm_native.c, so that the host tests of the core, which have no
   engine, do not link it. */
#ifndef CFM_NATIVE_M68K_H
#define CFM_NATIVE_M68K_H

#include "cfm_native.h"

/* The CPU model the process presents (DARLING_M68K_MODEL: 68020, 68030 or 68040; the default 68030). CFM-68K and the 68K routines that PowerPC applications
   carry need a 68020 or later, so 68000 and 68010 are refused with a message in the return value, which is NULL otherwise. Call after
   cfm_native_init, before the first routine descriptor is made. The state it makes lives as long as the process. */
const char *cfm_native_attach_m68k(struct cfm_native *n);

/* Routes the 68K side of the bridge's Mixed Mode (cfm_bridge_env.m68k) of the environment cfm_native_attach_m68k was given to ops, or, for NULL,
   back to the table that call made (none when it attached no engine). For cfm_host.route_mixed_mode_68k. */
void cfm_native_route_m68k(const struct cfm_mm68k_ops *ops);

#endif
