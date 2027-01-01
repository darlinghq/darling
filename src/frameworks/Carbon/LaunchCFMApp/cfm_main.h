/* SPDX-License-Identifier: GPL-3.0-only */
/* What LaunchCFMApp does with its arguments, on any cfm_host: the launcher's main passes the POSIX host, a test a fake. */
#ifndef CFM_MAIN_H
#define CFM_MAIN_H

#include <stdio.h>

#include "cfm_host.h"

/* LaunchCFMApp <file>: loads the PEF file (cfm_file.h), prepares it (cfm_prepare), makes the file's resource fork the current
   resource file (cfm_resfork.h), makes the fragment initialization block (cfm_initblock.h) and runs init, term and main
   (cfm_run). Returns the exit status: main's return value (GUESS L3), 2 for a wrong command line, 1 for any failure, which is
   described on err as "LaunchCFMApp: <file>: <what>". The caller returns or exits with it, which runs the term routine.
   A file whose data fork is not a PEF container goes to classic_launch (classic_launch.h) first: if that says it is a classic CODE
   application, its status is the result. A PowerPC application in the data fork can instead identify its PEF with cfrg 0. */
int cfm_main(int argc, char **argv, const struct cfm_host *host, FILE *err);

/* The table of code fragment connections that cfm_main puts the program into, before it runs it */
struct cfm_fragments;
void cfm_main_set_fragments(struct cfm_fragments *fragments);

/* Nonzero when the status cfm_main returned is the launcher's for a program it could not run or had to stop, not the program's own */
int cfm_main_failed(void);

#endif
