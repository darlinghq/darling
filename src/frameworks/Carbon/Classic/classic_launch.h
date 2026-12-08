/* SPDX-License-Identifier: GPL-3.0-only */
/* The classic 68k back end of the launcher (plan task L5): what LaunchCFMApp hands a regular file to when its data fork is
   not a PEF container. */
#ifndef CLASSIC_LAUNCH_H
#define CLASSIC_LAUNCH_H

#include <stdio.h>

#include "../LaunchCFMApp/cfm_file.h"
#include "../LaunchCFMApp/cfm_host.h"

/* classic_launch's results besides an exit status of the application. */
#define CLASSIC_LAUNCH_NOT_CLASSIC (-1)  /* not a classic CODE application: nothing was printed or changed, the caller goes on as it did */
#define CLASSIC_EXIT_FAILURE 1           /* a classic application that could not be prepared: the message is on err */
#define CLASSIC_EXIT_RUN_LOOP_PENDING 69 /* prepared, and stopped because the run loop is not built (task L5b); EX_UNAVAILABLE of sysexits.h (GUESS C50) */

int classic_launch(const char *path, const struct cfm_file *file, const struct cfm_host *host, FILE *err);

#endif
