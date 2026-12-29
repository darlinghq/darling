/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Vertical Retrace Manager for a 68k application (Inside Macintosh: Processes, "Vertical Retrace Manager"): VInstall puts a task in the
   VBL queue, VRemove takes it out. The queue and the tasks' counts are the classic Toolbox state's (classic_toolbox.h, shared with the
   PowerPC path); this file gives them the tick: a thread of its own that, 60 times a second (the Macintosh's 60.15 Hz), counts down the
   tasks' vblCount and calls the 68k routine of each task whose count reached zero, with A0 = the task, as the book says. The thread
   runs while there is a task and stops with the last one. */
#ifndef CLASSIC_VBL_H
#define CLASSIC_VBL_H

#include <stdint.h>

struct classic_glue_env;
struct classic_regs;

/* The environment that reaches guest memory and calls 68k routines (the launcher's, as for the other callbacks) */
void classic_vbl_bind(const struct classic_glue_env *env);
/* VInstall(vblTaskPtr) and VRemove(vblTaskPtr): the task is the address as the 68k gave it; the result is the OSErr */
int16_t classic_VInstall(uint32_t task);
int16_t classic_VRemove(uint32_t task);
/* The traps VInstall and SlotVInstall, and VRemove and SlotVRemove (Inside Macintosh: Processes, "Vertical Retrace Manager", and Devices, "Slot
   Vertical Retrace Manager"): A0 = the task, D0 = the OSErr. All four work on the one queue, whatever the slot. */
void classic_VInstallTrap(const struct classic_glue_env *env, struct classic_regs *r);
void classic_VRemoveTrap(const struct classic_glue_env *env, struct classic_regs *r);
/* SIntInstall(sIntQElemPtr, theSlot) and SIntRemove(sIntQElemPtr, theSlot) (Inside Macintosh: Devices, "Slot Manager"): the slot interrupt queue. A
   video card interrupts at every vertical retrace, and Darling's one display is no slot of its own, so the routines of the elements of every slot run
   at the tick of the VBL tasks (GUESS C108), with A1 = sqParm, highest sqPrio first; their D0 result (whether they serviced the interrupt) is not
   needed. The element is the address as the 68k gave it; the result is the OSErr. */
int16_t classic_SIntInstall(void *element, int16_t slot);
int16_t classic_SIntRemove(void *element, int16_t slot);

/* When the tick after the one of time due comes, at time now (both in ns). The ticks keep to the schedule of the display's vertical retrace,
   which comes about 60 times a second (Inside Macintosh: Processes, "Vertical Retrace Manager"), whatever time the tasks took or waited for.
   A tick whose time has passed while the tasks of the one before ran is not made up for: an interrupt is pending once. */
int64_t classic_vbl_next(int64_t due, int64_t now);

/* What else the retrace drives: the sound hardware (classic_sounddrv.h). on(1) when the tick thread starts and on(0) when it stops, and
   tick() after the tasks of each tick have run. Set before any task is installed. */
void classic_vbl_set_retrace(void (*on)(int), void (*tick)(void));

#endif
