/* SPDX-License-Identifier: GPL-3.0-only */
/* The Delay trap (see classic_time.h). */
#include "classic_events.h"
#include "classic_time.h"

#ifdef CLASSIC_LATE_BIND
/* LaunchCFMApp links no framework: Darling's functions are found by name when first called (classic_late.h). */
#include "classic_late.h"

CLASSIC_LATE_VOID(Delay, (unsigned long numTicks, unsigned long *finalTicks), (numTicks, finalTicks))
CLASSIC_LATE_VOID(_HIClassicShowDrawing, (void), ())
#else
/* Darling's, declared here as the generated glue declares what it calls (the host's unsigned long is 64 bits). */
extern void Delay(unsigned long numTicks, unsigned long *finalTicks);
extern void _HIClassicShowDrawing(void);
#endif

void ClassicDelay(int32_t numTicks, uint32_t *finalTicks)
{
	unsigned long final = 0;

	/* a program that draws, waits and draws again (a blinking cell) has each state seen */
	_HIClassicShowDrawing();
	Delay((uint32_t)numTicks, &final);
	*finalTicks = (uint32_t)(final + classic_events_ticks_offset());
}
