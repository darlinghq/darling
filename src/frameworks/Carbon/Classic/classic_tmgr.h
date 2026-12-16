/* SPDX-License-Identifier: GPL-3.0-only */
/* The Time Manager of a 68k application (plan task T3): wrappers over Darling's (Timer.cpp) on the application's own TMTask. They register
   tmAddr with classic_callable; tm_fire runs the routine on the engine at interrupt level with A1 = the task. Sources: Inside Macintosh:
   Processes 54-69, 72; GUESS.tsv C116, C117, C120. */
#ifndef CLASSIC_TMGR_H
#define CLASSIC_TMGR_H

#include <stdint.h>

/* What Timer's service thread calls for a registered task routine, with the task (an unprepared run, an ended engine: nothing) */
void classic_tm_fire(void *task);

/* Register the routine of the record (tmAddr, when it is not NIL) and call Darling's. A routine that cannot be registered ends the run
   with a message on stderr. */
void classic_InsTime(void *task);
void classic_InsXTime(void *task);
void classic_PrimeTime(void *task, int32_t count);
/* Darling's, then tmCount = 0 for a task that was not active (it had fired, or was never primed: P-69), and a fire that waits for interrupts
   to be unmasked is cancelled */
void classic_RmvTime(void *task);

#endif
