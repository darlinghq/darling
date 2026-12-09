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

#endif
