// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The keys that stand for a joystick. They are only looked at: every one of them arrives as a key as well.
#ifndef IIGS_STICK_H
#define IIGS_STICK_H

#include "iigs_hardware.h"

/* keys is the map of GetKeys, a bit for each virtual key code. modifiers has the bits of $C025. A program that is not in front has none of its
   keys down: the window system does not say when they go up. */
void iigs_stick_keys(struct iigs_hardware *hardware, const uint8_t keys[16], uint8_t modifiers, bool front);

#endif
