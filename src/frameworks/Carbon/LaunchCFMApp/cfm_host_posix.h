/* SPDX-License-Identifier: GPL-3.0-only */
/* The cfm_host of the launcher: guest memory from mmap, libraries from dlopen and dlsym, transition vectors from a page of
   its own, termination routines from atexit. It is portable C. In the 32-bit PowerPC guest every address the system gives is
   below 4 GiB, so a host address is a guest address; on a 64-bit machine (the host tests) a hint puts the maps low, and an
   address that does not fit 32 bits is refused, not truncated. The call itself is the PowerPC thunk (cfm_call.s), which the
   launcher passes in. */
#ifndef CFM_HOST_POSIX_H
#define CFM_HOST_POSIX_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

#include "cfm_gate.h"
#include "cfm_host.h"

struct cfm_posix_term;

struct cfm_posix {
	/* Where the next map is tried: 0 lets the system choose (the guest), else the maps go at hint and then one after the
	   other. A map that does not land there is undone and fails. */
	uintptr_t next;
	uint32_t (*call)(uint32_t tvect, uint32_t arg);  /* cfm_call.s: calls the vector with r3 = arg and returns r3 */
	uint8_t *tvect_page;  /* the page the transition vectors are cut from */
	uint32_t tvect_address, tvect_used;
	/* guards next and the tvect fields: callers under different locks allocate from any thread */
	pthread_mutex_t lock;
	struct cfm_posix_term *terms;  /* termination routines still to run, the last registered first */
	const struct cfm_host *host;   /* the host that cfm_posix_init made: the gate's code goes through it */
	struct cfm_gate gate;          /* the bridge routines, once cfm_posix_set_bridge has run */
	char library_error[512];       /* dlerror's text for the last image that open_library could not load, or "" */
};

/* Sets up p and out, the host over it: p->next is hint, p->call is call. p and out must outlive the process: the atexit
   handler keeps a pointer to p, and the gate and the descriptor pool a pointer to out. One p per process. The host has no
   bridge routines until cfm_posix_set_bridge. */
void cfm_posix_init(struct cfm_posix *p, uintptr_t hint, uint32_t (*call)(uint32_t tvect, uint32_t arg), struct cfm_host *out);

/* Gives p's host the bridge routines of cfm_bridge.h through the gate of cfm_gate.h: env is where they run, and dispatch the
   guest address of cfm_gate_dispatch, which the entry of every routine calls. In the PowerPC process that is the address of
   the function itself (cfm_posix_guest_address). env must outlive the process. */
void cfm_posix_set_bridge(struct cfm_posix *p, const struct cfm_bridge_env *env, uint32_t dispatch);

/* Stores the guest address of host address p in *address. 0 if it does not fit 32 bits. */
int cfm_posix_guest_address(const void *p, uint32_t *address);

/* What atexit runs for each at_exit: pops the termination routine registered last and calls it with no argument (with
   m68k_call0, if it came from at_exit_m68k). Does nothing if there is none left. Public so a test can run it without exiting. */
void cfm_posix_run_term(void);

#endif
