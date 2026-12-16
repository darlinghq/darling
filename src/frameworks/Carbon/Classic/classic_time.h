/* SPDX-License-Identifier: GPL-3.0-only */
/* The Delay trap of a 68k application (plan task T5c), over Darling's Delay (CarbonCore OSUtils.cpp). The generated glue calls
   the function below (trap-status.tsv, `fn=`), so its type is the glue's.

   Sources: Multiversal OSUtil.yaml (Delay: the tick count in A0, the final count out in D0, trap 0xA03B); Inside Macintosh:
   Processes, Time Manager (P-62) prints the call only. The choices are GUESS.tsv C123. */
#ifndef CLASSIC_TIME_H
#define CLASSIC_TIME_H

#include <stdint.h>

/* Delay(numTicks, &finalTicks): waits numTicks ticks (1/60 s); *finalTicks is the tick count when it ends, the engine's Ticks
   offset included so that it agrees with TickCount. Aborts before classic_events_init (the offset lives in its low memory). */
void ClassicDelay(int32_t numTicks, uint32_t *finalTicks);

#endif
