/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#ifndef CLASSIC_MOUSE_H
#define CLASSIC_MOUSE_H

#include "classic_image.h"

/* The low-memory globals of the mouse, which programs of both instruction sets read and write without a call:
   - MTemp (0x828), RawMouse (0x82C) and Mouse (0x830) hold the position of the mouse in global coordinates, a Point each. On a Mac the mouse and
     the cursor's vertical retrace task keep them at interrupt level; here they are brought up to date each time the program asks the Event Manager
     for events, the mouse, the button or the keys.
   - A program moves the cursor by storing a point in MTemp and RawMouse and copying CrsrCouple (0x8CF, nonzero while the cursor follows the mouse) to
     CrsrNew (0x8CE, nonzero when the cursor has to be redrawn). Games put the cursor back to one place in each frame that way and take the distance to it
     as the movement. The cursor goes there at the next of those calls, and what the mouse moved since the globals were last written is kept (GUESS
     LM1). CrsrCouple stays as the program left it: clearing it does not stop the cursor. */
#define CLASSIC_LM_CRSRNEW 0x8CEu
#define CLASSIC_LM_CRSRCOUPLE 0x8CFu

/* The low-memory block (at host address lowmem) whose globals follow the mouse from now on */
enum classic_status classic_mouse_bind(uint8_t *lowmem, struct classic_error *err);

/* The Event Manager's observer of the mouse (cfm_host.h, observe_mouse). mouse is the position, vertical and horizontal: the globals get it when the
   mouse has moved. Nonzero when the program wants the cursor somewhere else: mouse is then that place, where the caller has to move the
   cursor. With mouse NULL it only says whether the program has asked for a place, which may be the one the cursor is at. */
int classic_mouse_observe(int16_t mouse[2]);

#endif
