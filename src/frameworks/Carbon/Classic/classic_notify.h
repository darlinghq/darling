/* SPDX-License-Identifier: GPL-3.0-only */
/* The Notification Manager of a 68k application (plan task T5): NMInstall and NMRemove over Darling's (HIToolbox NotificationManager.c) on the
   application's own NMRec. The wrapper registers nmResp with classic_callable; classic_nm_respond runs the response routine on the engine
   (Pascal convention, the record as the one parameter). Sources: Inside Macintosh: Processes 105-119; GUESS.tsv C118, C119, C120, C121. */
#ifndef CLASSIC_NOTIFY_H
#define CLASSIC_NOTIFY_H

#include <stdint.h>

/* What Darling's notice calls (through _MixedModeCallableProc) for a registered nmResp, with the request; nothing once the engine has ended */
void classic_nm_respond(void *request);

/* Register nmResp (not NIL, not -1) of a request that is of type 8, then Darling's. A routine that cannot be registered ends the run. */
int16_t classic_NMInstall(void *request);

#endif
