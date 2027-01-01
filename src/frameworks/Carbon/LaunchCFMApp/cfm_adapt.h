/* SPDX-License-Identifier: GPL-3.0-only */
/* Adapters for the procedure pointers that PEF code passes to Mach-O functions. A PEF procedure pointer is the address
   of a transition vector, and a Mach-O function jumps to the pointer itself (cfm_upp.h, Mac OS Runtime Architectures
   chapter 2), so qsort, atexit and the like would run the vector's two words as code. An adapter is a bridge routine
   (cfm_bridge.h) that stands in for such a function: it replaces the vector in one parameter with its reverse thunk and calls
   the Mach-O function, which it finds through the host (cfm_host.h) in the images of the CFM library, with the other
   parameters as they came. The rows are in cfm_adapters.inc.

   Which parameters take a procedure pointer is cfm_callbacks.inc, which tests/ppc-cfm/coverage/coverage.py writes from the
   headers: every parameter that is a function pointer, written out or through a typedef, except those whose typedef name
   ends in UPP (a UPP is made by New<X>UPP, which already returns a thunk). A parameter in that table with no adapter makes the
   import fail when it is resolved (cfm_resolve.h), so that PEF code never jumps into data. */
#ifndef CFM_ADAPT_H
#define CFM_ADAPT_H

#include "cfm_bridge.h"

enum cfm_adapt_flags {
	CFM_ADAPT_PLAIN = 0,
	/* signal: 0 (SIG_DFL), 1 (SIG_IGN) and -1 (SIG_ERR) are not procedure pointers and go through as they are */
	CFM_ADAPT_SIGNAL_VALUES = 1,
	/* A low-memory accessor stores the routine address for its matching getter. */
	CFM_ADAPT_STORE_ADDRESS = 2,
};

struct cfm_adapter {
	struct cfm_bridge_routine routine;  /* the CFM library and the function's name, and the routine the host places */
	unsigned param;                     /* the parameter that holds the procedure pointer, from 0 */
	enum cfm_adapt_flags flags;
};

/* The adapters in table order: a host that runs bridge routines by number (cfm_gate.h) numbers them after those of
   cfm_bridge.c. cfm_adapter_index gives the number of a routine of an adapter, or cfm_adapter_count() if it is not one. */
unsigned cfm_adapter_count(void);
const struct cfm_adapter *cfm_adapter_at(unsigned index);
unsigned cfm_adapter_index(const struct cfm_bridge_routine *routine);

/* The adapter for the import called name from library, or NULL if there is none */
const struct cfm_adapter *cfm_adapter_find(const char *library, const char *name);

/* Whether a parameter of the function name takes a procedure pointer that library's import of it does not have an
   adapter for: stores the lowest such index in *param and returns 1. A name that is not in cfm_callbacks.inc, or whose
   parameters all have an adapter, returns 0. */
int cfm_unadapted_callback(const char *library, const char *name, unsigned *param);

/* Whether cfm_callbacks.inc is strictly sorted by name, which the search of cfm_unadapted_callback needs; the ctest that
   regenerates the file needs submodules, so check_adapt.c asks this too */
int cfm_callbacks_in_order(void);

#endif
