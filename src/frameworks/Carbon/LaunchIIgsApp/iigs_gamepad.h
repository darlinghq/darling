// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel
//
// The game controllers of the Mac, read through the HID Manager, for the joystick of the machine.
#ifndef IIGS_GAMEPAD_H
#define IIGS_GAMEPAD_H

#include "iigs_hardware.h"

/* Looks for controllers, takes the state of those that are there, and follows them as the main run loop runs. Without the HID Manager
 * there is no controller. */
void iigs_gamepad_open(struct iigs_hardware *hardware);
void iigs_gamepad_close(void);

#endif
