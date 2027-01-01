/* SPDX-License-Identifier: GPL-3.0-only */
/* The guest thread table: a fixed array of slots, the lock that guards it, which slot the calling host thread is, and which
 * port names are guest threads'.
 * No engine types, so it builds without FEX. The table lock is also the lock a stop holds (guest_stop.h), so a thread with a
 * slot calls guest_thr_lock and guest_thr_exit only in state HOST or NEW: blocked on the lock in RUN it would be waited for
 * by the stopper that holds it. */
#ifndef MACMLDR_GUEST_THR_H
#define MACMLDR_GUEST_THR_H

#include <pthread.h>
#include <stdint.h>

#include "guest_stop.h"

#define GUEST_THR_MAX 64
/* room for the handed-out names of every live thread and of as many dead ones not yet swept */
#define GUEST_THR_PORTS (2 * GUEST_THR_MAX)

struct guest_thr {
	uint32_t id;      /* 1 is the first; never reused within a run */
	int used;         /* under the table lock */
	pthread_t pthread; /* stored by the thread itself before guest_stop_start */
	uint32_t port;     /* the host thread's port name, 0 until the thread stores it; under the table lock */
	/* FEX InternalThreadState or PPC context; NULL until it exists. The creator writes it, and release clears it, under
	 * the table lock; the stopper reads it under that lock. The thread reads its own without it (also in its handlers):
	 * it was written before the thread started. */
	void *engine;
	struct guest_stop_thread stop;
};

int guest_thr_init(void); /* 0, or an errno value */
void guest_thr_lock(void);
void guest_thr_unlock(void);
/* A slot in state NEW, or NULL when all are used. Table lock held. */
struct guest_thr *guest_thr_claim(void);
/* Gives the slot back. Table lock held. */
void guest_thr_release(struct guest_thr *t);
/* The exiting thread's own removal: takes the lock, so no stop can be using the slot or its engine. */
void guest_thr_exit(struct guest_thr *t);
/* Slot i < GUEST_THR_MAX, used or not. Table lock held. */
struct guest_thr *guest_thr_slot(unsigned i);
/* The used slot whose thread has this port name, or NULL (also for 0). Table lock held. */
struct guest_thr *guest_thr_by_port(uint32_t port);
/* Records a thread port name handed to the guest. 0, or ENOMEM when the set is full. Table lock held, as for the next three.
 * A handed-out name stays known after release: the host thread still runs then and its port still answers. The kernel reuses
 * the name of a dead port, so the host calls forget for every name it newly gives the guest (a port it allocates, a right in
 * a received message) and sweeps the rest. */
int guest_thr_port_add(uint32_t port);
/* Is this a guest thread's port: a used slot's, or one handed out? */
int guest_thr_is_port(uint32_t port);
void guest_thr_port_forget(uint32_t port);
/* Forgets the handed-out names for which live returns 0, such as those the guest holds no send right for any more. */
void guest_thr_port_sweep(int (*live)(uint32_t port));
void guest_thr_set_current(struct guest_thr *t);
struct guest_thr *guest_thr_current(void); /* NULL for a host thread with no slot; usable in a signal handler */

#endif
