/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */

/* The interrupt level of the classic Mac OS, for routines of an application that Darling calls on threads of its own.
   Inside Macintosh: Sound says that the callback and double-back routines of a sound channel run at interrupt time: on
   the one processor of such a Mac no two of them ran at once, and they rely on it (two channels' routines share the
   application's globals). Whoever calls such a routine holds the level around the call; one thread of the process holds
   it at a time, waiting threads get it in the order in which they asked, and the holder may enter again.

   It does not stop the application's other threads. Do not wait for the level while holding a lock that the routine
   being called may take, and, while holding it, do not wait for a thread that may want it. */
#ifndef _CARBONCORE_INTERRUPTLEVEL_H_
#define _CARBONCORE_INTERRUPTLEVEL_H_

#ifdef __cplusplus
extern "C" {
#endif

void _CarbonInterruptLevelEnter(void);
void _CarbonInterruptLevelLeave(void);
/* 1 when the calling thread holds the level */
int _CarbonInterruptLevelHeld(void);

#ifdef __cplusplus
}
#endif

#endif
