/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Disk Initialization Package of a 68k application (_Pack2, 0xA9E9; the selector is the word on top of the stack): Inside Macintosh:
   Files, chapter 5 "Disk Initialization Manager" (DILoad, DIUnload, DIBadMount, DIFormat, DIVerify, DIZero); Multiversal DiskInit.yaml
   (MIT) for the selectors and signatures.

   The package exists to let the user initialize a disk the File Manager could not mount, and to format, verify and initialize the disks of
   a drive. Darling has no drive with a disk that can be initialized: its volumes are the host's folders and mounted images, which are
   always readable. So the package is there and never has anything to do (GUESS DI1): DILoad and DIUnload, which only keep the package's
   code in memory or let it go, do nothing; DIBadMount puts up no dialog and reports noErr; DIFormat, DIVerify and DIZero find no such
   drive and report nsDrvErr (-56), as the PowerPC bridge does for the same calls of InterfaceLib (cfm_classic_absent.c). */
#ifndef CLASSIC_DISKINIT_H
#define CLASSIC_DISKINIT_H

#include <stdint.h>

void classic_DILoad(void);
void classic_DIUnload(void);
/* DIBadMount(where, evtMessage): where is the Point as the long with its memory image; evtMessage is the disk-inserted event's message,
   the drive number in the low word and the mount result in the high word */
int16_t classic_DIBadMount(uint32_t where, int32_t message);
/* DIFormat(drvNum), DIVerify(drvNum) and DIZero(drvNum, volName) */
int16_t classic_DIFormat(int16_t drive);
int16_t classic_DIVerify(int16_t drive);
int16_t classic_DIZero(int16_t drive, void *name);

#endif
