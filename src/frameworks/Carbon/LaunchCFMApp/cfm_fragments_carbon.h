/* SPDX-License-Identifier: GPL-3.0-only */
/* Hands the connections of cfm_fragments.h to CarbonCore's PowerPC slice, which answers GetSharedLibrary and
   FindSymbol through the hook of CFMLoaderHook.h (src/frameworks/CoreServices/src/CarbonCore). Compile it with that
   directory on the include path. It does not link CarbonCore: the launcher finds the hook's address in the CarbonCore
   it loads (launchcfmapp.c), a test passes the hook it is linked with. Called once, at startup, before the program runs. */
#ifndef CFM_FRAGMENTS_CARBON_H
#define CFM_FRAGMENTS_CARBON_H

#include "CFMLoaderHook.h"
#include "cfm_fragments.h"

/* __cfm_register_fragment_loader of CFMLoaderHook.h */
typedef void (*cfm_register_loader_fn)(const struct cfm_fragment_loader *loader);

/* Registers f as the loader of the process through register_loader (there is one hook, so a second call replaces the
   first). f must stay valid until the process ends. A guest address is a host address in the PowerPC guest, which is
   where this runs. */
void cfm_fragments_register_with_carbon(struct cfm_fragments *f, cfm_register_loader_fn register_loader);

#endif
