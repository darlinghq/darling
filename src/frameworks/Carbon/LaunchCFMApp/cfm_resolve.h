/* SPDX-License-Identifier: GPL-3.0-only */
/* Import resolution for LaunchCFMApp: the CFM library names a fragment imports from, mapped to the groups of
   Mach-O images that provide them (cfm_libmap.h), and the address each imported symbol gets (Mac OS Runtime
   Architectures, chapter 8, Table 8-3, and chapter 2, "Transition Vectors"). */
#ifndef CFM_RESOLVE_H
#define CFM_RESOLVE_H

#include "cfm_host.h"
#include "cfm_status.h"
#include "cfm_stdclib.h"

/* The state of one resolution. miss records the last failure that was not weak, for the message
   (pef_prepare returns a status only). */
struct cfm_resolve {
	const struct cfm_host *host;
	enum pef_arch arch;          /* fragment architecture; 0 falls back to host->runs_m68k */
	struct cfm_miss miss;
	struct cfm_stdclib stdclib;  /* installed by the first StdCLib import that needs it */
};

/* Fills out with the callbacks for pef_prepare, with r as their context. Both callbacks write to r->miss
   when a library or symbol that is not weak is missing, and not otherwise. find_library finds a library if every image
   of its group opens. find_symbol asks the images of the group in order and takes the first that has the name;
   the routines of cfm_bridge.h and the four names of cfm_stdclib.h come before any image. It stores, by class
   (GUESS L5, L8, L9): 0 the address of the symbol, 1 its address, 2 the address of a new 8-byte transition
   vector {symbol, 0}; other classes are a miss. The four names of cfm_stdclib.h, imported from StdCLib, are
   not looked up in libSystem: they get the code and data of cfm_stdclib.c, by the same rule.
   Two misses are recorded even for a weak symbol: CFM_MISS_MEMORY, when no vector or stub can be allocated, and
   CFM_MISS_RUNTIME, when cfm_stdclib_install fails.
   When resolving a CFM-68K fragment (arch == PEF_ARCH_M68K), StdCLib's PowerPC
   runtime is not used and code/tvector imports resolve through host->m68k_stub (recording CFM_MISS_MARSHAL if no
   marshaller exists, CFM_MISS_ENGINE if the engine serves native stubs through a hook, or CFM_MISS_CALLBACK if a parameter takes a procedure pointer or Mixed Mode routine descriptor).
   pef_prepare takes any 0 from a weak symbol as "unresolved" and goes on, so the caller must treat
   r->miss.reason == CFM_MISS_MEMORY or CFM_MISS_RUNTIME as fatal even when pef_prepare returns PEF_OK. */
void cfm_resolver(struct cfm_resolve *r, struct pef_resolver *out);

#endif
