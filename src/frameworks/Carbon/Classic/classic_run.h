/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The 68k run loop of the classic launch (plan task L5b): the engine (libdarling-m68k, emu_m68k.h) runs the application on the
   calling thread from the first jump-table entry, and every event that needs the host is served here.

   Native stubs are served in this order: the Segment Loader (LoadSeg, UnloadSeg, GetAppParms, ExitToShell), then the generated
   trap glue of the traps a Darling function serves, run between the low-memory mirror's before and after (classic_mirror.h).
   A trap that exists but has no glue, an exception nobody handles, a fault or a halt ends the run with a report on err.

   Sources: Inside Macintosh: Processes, Segment Manager (chapter 7: the application starts at the first jump-table entry, a
   return from it is an exit) and Operating System Utilities, Trap Manager (trap words, the D1 word of an OS trap). */
#ifndef CLASSIC_RUN_H
#define CLASSIC_RUN_H

#include <stdio.h>

#include "classic_launch.h"

/* Instructions between two polls of the host: the keyboard state is refreshed in low memory at each. */
#define CLASSIC_RUN_BUDGET 50000u

/* Runs the prepared application in l until it exits. 0 for ExitToShell (or a return from the entry point, which a program
   should not do and which is treated as an exit), CLASSIC_EXIT_FAILURE after a message on err for any other end. */
int classic_run(struct classic_launch *l, const struct classic_host *host, const char *path, FILE *err);

#endif
