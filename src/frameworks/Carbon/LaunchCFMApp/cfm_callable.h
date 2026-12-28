/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The converter that Darling's frameworks ask for the procedure pointers of the program before they call them (CarbonCore's
   MixedModeCallable.h): the Toolbox calls a UPP from its own threads, as a function, and a PowerPC program's UPP is the transition vector of its
   routine, a pair of words in the data of a PEF fragment, or a routine descriptor that it built as static data (Inside Macintosh: PowerPC System
   Software, "Mixed Mode Manager"; Mac OS Runtime Architectures, chapter 2). The answer is the thunk of cfm_upp.h that enters the routine. */
#ifndef CFM_CALLABLE_H
#define CFM_CALLABLE_H

#include "cfm_upp.h"

struct cfm_callable {
	struct cfm_upp *upp;
	/* Whether the address is a function of a loaded Mach-O image, which can be called as it is; dladdr when NULL. A test says it for its fakes. */
	int (*is_native)(const void *address);
	/* The host's view of guest memory, as in struct cfm_bridge_env, and its ctx. Required: proc is a guest address, which is a pointer of
	   the host only where the two are the same. */
	uint8_t *(*guest)(void *ctx, uint32_t address, uint32_t length);
	void *guest_ctx;
};

/* The converter for cfm_callable (the callable function of CarbonCore's hook): NULL stays NULL, a function of a Mach-O image and a thunk this
   process made are returned as they are, a static routine descriptor gives the thunk of the vector in it, and any other pointer is taken for a
   transition vector and gives the thunk of it. The same pointer gives the same answer, from any thread. When no thunk can be made (no memory)
   the pointer is returned as it is. */
void *cfm_callable_proc(void *ctx, void *proc);

/* What CarbonCore's _MixedModeSetCallableHook takes (struct MixedModeCallableHook of CarbonCore/MixedModeCallable.h: the same layout; this
   launcher links no framework and includes none of their headers) */
struct cfm_callable_hook {
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};

#endif
