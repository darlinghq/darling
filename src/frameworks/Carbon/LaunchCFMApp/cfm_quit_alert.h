/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The alert of a program that LaunchServices started (the Finder, open) and that ended with a fault. The launcher runs itself
   again to show it, so that nothing is left of the program's state. A program started from a shell has its message on stderr
   only: no alert there, nor without a window system. */
#ifndef CFM_QUIT_ALERT_H
#define CFM_QUIT_ALERT_H

/* Decides from the process's surroundings whether a fatal end of the program at path is to be shown, and then takes the
   signals of a fault. */
void cfm_quit_alert_arm(const char *program_path);

/* The launcher could not run the program or had to stop it: shows the alert, if armed, and does not return then. */
void cfm_quit_alert(int status);

/* The launcher's second run: nonzero when argv asks for it, and then *status is what the process ends with. */
int cfm_quit_alert_run(int argc, char **argv, int *status);

#endif
