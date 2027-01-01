// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel
//
// The game controllers of the host, as the joystick of the machine. This part knows nothing of how they are read.
#ifndef IIGS_PAD_H
#define IIGS_PAD_H

#include "iigs_hardware.h"

enum { IIGS_PADS = 8, IIGS_PAD_MIDDLE = 128 };

/* One controller, or none: the sticks at rest are at IIGS_PAD_MIDDLE, the hat at 0. Left and up are less. */
struct iigs_pad_input {
	uint8_t axis[4];      /* the first stick across and down, then the second */
	int hat_x, hat_y;     /* -1, 0 or 1 */
	uint8_t buttons;      /* bit 0 for the first button */
	bool second;          /* there is a second stick */
};

struct iigs_pads {
	struct { const void *device; struct iigs_pad_input input; } list[IIGS_PADS];
	const void *used;     /* the controller that the program gets */
};

/* The place of a stick from 0 to 255 for a value between min and max, IIGS_PAD_MIDDLE near the middle of the range. */
uint8_t iigs_pad_position(long value, long min, long max);
/* The direction of a hat switch: value counts clockwise from min, which is up, in 4 or 8 steps; any other value is rest. */
void iigs_pad_hat(long value, long min, long max, int *x, int *y);
void iigs_pad_rest(struct iigs_pad_input *input, bool second);
/* A controller has come, or has a new state, or has gone. Then hardware gets what the program is to see. */
void iigs_pads_set(struct iigs_pads *pads, const void *device, const struct iigs_pad_input *input, struct iigs_hardware *hardware);
void iigs_pads_remove(struct iigs_pads *pads, const void *device, struct iigs_hardware *hardware);

#endif
