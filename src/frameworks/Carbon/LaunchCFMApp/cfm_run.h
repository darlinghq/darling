/* SPDX-License-Identifier: GPL-3.0-only */
/* Starting a prepared fragment: initialization, termination and main, in the order of Mac OS Runtime
   Architectures, chapter 1, "Preparing a Closure" (steps 5 and 6) and "Initialization and Termination
   Functions". The calls themselves go through the host. */
#ifndef CFM_RUN_H
#define CFM_RUN_H

#include "cfm_launch.h"

/* The error code of an initialization routine that returned r3 (GUESS L2): the routine returns an OSErr, so
   only the low 16 bits count, as a signed value, and the upper half of r3 is undefined. 0 is success;
   0x00010000 is therefore success and 0x0001FFFF is -1. */
int cfm_init_error(uint32_t r3);

/* Runs the fragment: its init routine with init_block (the guest address of the fragment initialization
   block) if it has one, then registers its term routine with the host (GUESS L4: it runs once at exit, it
   is never called here) and calls main with r3 = 0, or with no argument pushed if it is CFM-68K (GUESS L3). The main routine's result is stored in
   *main_result, and the caller turns it into an exit status. f is a fragment that cfm_prepare returned, so
   main is present. An init routine that fails stops the run with CFM_ERR_INIT: err->value is the error
   code, term was not registered and main was not called. */
enum cfm_status cfm_run(const struct cfm_fragment *f, const struct cfm_host *host, uint32_t init_block,
	uint32_t *main_result, struct cfm_error *err);

#endif
