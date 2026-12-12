/* SPDX-License-Identifier: GPL-3.0-only */
/* The transition vectors that stand for pointers to Mach-O functions that a bridge routine gives to PEF code. A Mach-O
   function pointer is the address of the code, and PEF code calls through the address of a transition vector (cfm_adapt.h), so
   it would run the first two instructions of the function as the vector's words. The vector {code, 0} is what the
   resolver makes for the import of a Mach-O function (cfm_resolve.c): the Mach-O ABI lets the function leave r2 as it found it.
   The vectors come from the host (alloc_tvect), as the resolver's do; a code address that has one is given the same again, up to
   CFM_VECTOR_KNOWN addresses (beyond them every call makes a vector). A pointer looked up by name is the function itself, with no
   adapter (cfm_adapt.h) and none of the bridge routines (cfm_bridge.c): a callback that PEF code gives it is not made safe. */
#ifndef CFM_VECTORS_H
#define CFM_VECTORS_H

#include <pthread.h>

#include "cfm_host.h"

enum { CFM_VECTOR_KNOWN = 1024 };

struct cfm_vectors {
	pthread_mutex_t lock;  /* guards everything below: guest threads call the routine */
	unsigned used;
	uint32_t code[CFM_VECTOR_KNOWN], vector[CFM_VECTOR_KNOWN];
};

/* Before the first use; once per process. Nonzero on success, 0 if the lock cannot be made. */
int cfm_vectors_init(struct cfm_vectors *v);

/* Stores in *vector the guest address of the vector of code, made now if there is none. Nonzero on success; 0 if the host has no
   alloc_tvect or no memory for one. */
int cfm_vector_of(struct cfm_vectors *v, const struct cfm_host *host, uint32_t code, uint32_t *vector);

#endif
