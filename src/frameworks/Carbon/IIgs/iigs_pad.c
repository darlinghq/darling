// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel

#include "iigs_pad.h"

#include <string.h>

uint8_t iigs_pad_position(long value, long min, long max)
{
	if (max <= min)
		return IIGS_PAD_MIDDLE;
	/* Twice the way from the middle, so that the middle of an even number of values needs no fraction. A tenth of the way to each end
	   counts as the middle: a stick that is let go does not come back to it exactly. */
	long long range = (long long)max - min, way = 2 * (long long)(value < min ? min : value > max ? max : value) - min - max;
	long long rest = range / 10, far = range - rest, past = (way < 0 ? -way : way) - rest;
	if (past <= 0)
		return IIGS_PAD_MIDDLE;
	return (uint8_t)(way < 0 ? IIGS_PAD_MIDDLE - (past * IIGS_PAD_MIDDLE + far / 2) / far :
		IIGS_PAD_MIDDLE + (past * (255 - IIGS_PAD_MIDDLE) + far / 2) / far);
}

void iigs_pad_hat(long value, long min, long max, int *x, int *y)
{
	static const int across[8] = {0, 1, 1, 1, 0, -1, -1, -1}, down[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
	long at = value - min;
	*x = *y = 0;
	if (value < min || value > max || (max - min != 3 && max - min != 7))
		return;
	if (max - min == 3)
		at *= 2;
	*x = across[at];
	*y = down[at];
}

void iigs_pad_rest(struct iigs_pad_input *input, bool second)
{
	memset(input, 0, sizeof(*input));
	memset(input->axis, IIGS_PAD_MIDDLE, sizeof(input->axis));
	input->second = second;
}

static bool at_rest(const struct iigs_pad_input *input)
{
	for (unsigned i = 0; i < 4; ++i)
		if (input->axis[i] != IIGS_PAD_MIDDLE)
			return false;
	return !input->hat_x && !input->hat_y && !input->buttons;
}

/* The first controller that is used stays the one until it is gone. Before that any of them serves, since they are all at rest. */
static void give(struct iigs_pads *pads, struct iigs_hardware *hardware)
{
	const struct iigs_pad_input *input = NULL;
	for (unsigned i = 0; i < IIGS_PADS; ++i) {
		if (!pads->list[i].device)
			continue;
		if (!pads->used && !at_rest(&pads->list[i].input))
			pads->used = pads->list[i].device;
		if (pads->list[i].device == pads->used || !input)
			input = &pads->list[i].input;
		if (pads->list[i].device == pads->used)
			break;
	}
	struct iigs_pad pad = {0};
	if (input) {
		pad.attached = true;
		pad.second = input->second;
		for (unsigned i = 0; i < 4; ++i)
			pad.paddle[i] = input->axis[i];
		if (input->hat_x)
			pad.paddle[0] = input->hat_x < 0 ? 0 : 255;
		if (input->hat_y)
			pad.paddle[1] = input->hat_y < 0 ? 0 : 255;
		pad.buttons = input->buttons;
	}
	iigs_hardware_pad(hardware, &pad);
}

void iigs_pads_set(struct iigs_pads *pads, const void *device, const struct iigs_pad_input *input, struct iigs_hardware *hardware)
{
	unsigned at = IIGS_PADS;
	for (unsigned i = 0; i < IIGS_PADS; ++i)
		if (pads->list[i].device == device) {
			at = i;
			break;
		} else if (!pads->list[i].device && at == IIGS_PADS) {
			at = i;
		}
	if (at == IIGS_PADS)
		return;
	pads->list[at].device = device;
	pads->list[at].input = *input;
	give(pads, hardware);
}

void iigs_pads_remove(struct iigs_pads *pads, const void *device, struct iigs_hardware *hardware)
{
	for (unsigned i = 0; i < IIGS_PADS; ++i)
		if (pads->list[i].device == device)
			pads->list[i].device = NULL;
	if (pads->used == device)
		pads->used = NULL;
	give(pads, hardware);
}
