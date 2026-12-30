/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The application heap of a PowerPC program of the classic Mac OS: one that imports InterfaceLib and not CarbonLib. Its blocks
   lie in one zone of the size that its 'SIZE' resource asks for (Inside Macintosh: Memory, "Introduction to Memory
   Management"), so that a program can rely on what one heap gave it: blocks next to each other, FreeMem and MaxBlock, and
   memFullErr when the partition is full. A CarbonLib program keeps the system's heap, as on Mac OS X.

   The zone is classic_zone.h's. Its handles do not move for another block's sake, since Darling's frameworks may hold a
   dereferenced pointer over an allocation; a block moves when the program changes its size. Temporary memory, the system
   zone's blocks and everything the frameworks make for themselves are outside the zone. Behind the partition lie
   CFM_APPHEAP_HEADROOM bytes that SetApplLimit can take; they are readable and zero, so a read past a block at the end of the
   partition is harmless.

   The size can be changed by the user, as with the Finder's Get Info:
     defaults write org.darlinghq.classic ClassicPartition -dict-add "<bundle identifier or path>" -int <kilobytes>
   0 turns the zone off for that program (the system's heap, without a partition). */
#ifndef CFM_APPHEAP_H
#define CFM_APPHEAP_H

#include <stdint.h>

struct cfm_host;

#define CFM_APPHEAP_HEADROOM (16u << 20)
#define CFM_APPHEAP_DEFAULT (32u << 20)  /* of a program without a 'SIZE' resource */

/* Makes the zone of the program at path, whose 'SIZE' resource asks for size bytes (0: it has none). 0 when the program keeps
   the system's heap; a warning on stderr then says why, if it was not the user's choice. */
int cfm_appheap_init(const struct cfm_host *host, const char *path, uint32_t size);
/* The function that serves the InterfaceLib routine called name from the zone, with the routine's C prototype, or NULL: there
   is no zone, or the zone has nothing to do with it */
void *cfm_appheap_routine(const char *name);
/* Disposes of p when it is a nonrelocatable block of the zone, and does nothing for any other address */
void cfm_appheap_release(void *p);

#endif
