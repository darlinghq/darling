/* SPDX-License-Identifier: GPL-3.0-only */
/* Reverse thunks: a Mach-O caller can call a PEF procedure only through code, and a PEF procedure pointer is
   the address of a transition vector {code, TOC base} (Mac OS Runtime Architectures, chapter 2). A thunk is
   six instructions that load the vector and jump, so a Mach-O caller jumps to the thunk and the PEF routine
   returns straight to it. Mach-O treats r2 as volatile (Mac OS X ABI Function Call Guide, 32-bit PowerPC), so
   the thunk needs no frame and does not save or restore it. */
#ifndef CFM_UPP_H
#define CFM_UPP_H

#include <pthread.h>
#include <stddef.h>

#include "cfm_host.h"

enum { CFM_THUNK_WORDS = 6, CFM_THUNK_SIZE = 4 * CFM_THUNK_WORDS };

/* The thunk of a transition vector at tvect: lis r12,hi16(tvect); ori r12,r12,lo16(tvect); lwz r0,0(r12);
   lwz r2,4(r12); mtctr r0; bctr. It reads the vector when it runs, so a vector patched later is seen. */
void cfm_thunk_words(uint32_t tvect, uint32_t words[CFM_THUNK_WORDS]);

struct cfm_upp {
	const struct cfm_host *host;
	pthread_mutex_t lock;  /* guards everything below */
	uint8_t *pool;         /* the page the next thunk goes into; NULL before the first */
	uint32_t pool_address, pool_used;
	struct cfm_upp_entry { uint32_t tvect, thunk; } *entries;
	size_t count, capacity;
};

/* Nonzero on success; 0 if host->flush is not set (code is written at run time, so it is required) or the lock cannot be
   made. */
int cfm_upp_init(struct cfm_upp *u, const struct cfm_host *host);
void cfm_upp_destroy(struct cfm_upp *u);

/* Stores in *thunk the guest address of the thunk for the vector at tvect, made and flushed on the first
   request and the same afterwards, from any thread. A NULL tvect gives a NULL thunk (a caller clearing a
   callback). Nonzero on success; 0 if the host cannot give memory, with nothing changed. */
int cfm_upp_thunk(struct cfm_upp *u, uint32_t tvect, uint32_t *thunk);

/* Whether address is a thunk this u made (a descriptor, to CallUniversalProc); NULL is not. */
int cfm_upp_is_thunk(struct cfm_upp *u, uint32_t address);

#endif
