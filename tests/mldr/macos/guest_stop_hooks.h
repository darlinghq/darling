/* SPDX-License-Identifier: GPL-3.0-only */
/* Compiled into guest_stop.c only with -DGUEST_STOP_TEST: the points at which guest_stop_unit.c forces an interleaving. */
#ifndef GUEST_STOP_HOOKS_H
#define GUEST_STOP_HOOKS_H

struct guest_thr;

enum gs_point {
	GS_HANDLER_TESTED,   /* the handler saw pending, has not cleared it */
	GS_HANDLER_CLEARED,  /* cleared, has not read the state */
	GS_PARKING,          /* state is PARK, about to wait */
	GS_HANDLER_WOKE,     /* the epoch moved, state still PARK */
	GS_HANDLER_UNPARKED, /* state is RUN again, epoch not yet reread */
	GS_HANDLER_DONE,     /* about to leave the handler */
	GS_FOREIGN,          /* a stop signal that is not ours */
	GS_LEAVE_RUN_SPIN,   /* leave_run waiting for the signal */
	GS_BACK_IN_RUN,      /* leave_host stored RUN, has not reached the gate */
	GS_GATE_WAIT,        /* at a gate, about to wait */
	GS_GATE_WOKE,        /* the epoch moved, state still GATE */
	GS_SAW_PENDING,      /* the stopper found a signal outstanding for a RUN thread */
	GS_BEFORE_KILL,      /* the stopper marked SIG, has not sent */
	GS_ROUND,            /* the stopper finished a pass over the table */
	GS_UNLOCKED,         /* end released the table lock, the stopper's state is not yet restored */
};

void gs_hook(enum gs_point p, struct guest_thr *t);
int gs_kill(struct guest_thr *t);

#define GS_HOOK(p, t) gs_hook(p, t)
#define GS_KILL(t) gs_kill(t)
#define GS_TIMEOUT_MS 2000 /* shorter than the product's, so that the rows that end in it stay quick */

#endif
