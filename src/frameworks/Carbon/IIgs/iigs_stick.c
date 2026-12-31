// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel

#include "iigs_stick.h"

#include <string.h>

enum { KEY_SPACE = 0x31, KEY_LEFT = 0x7b, KEY_RIGHT = 0x7c, KEY_DOWN = 0x7d, KEY_UP = 0x7e };

static int down(const uint8_t *keys, unsigned code)
{
	return keys[code / 8] >> (code % 8) & 1;
}

void iigs_stick_keys(struct iigs_hardware *hardware, const uint8_t keys[16], uint8_t modifiers, bool front)
{
	static const uint8_t none[16];
	if (!front)
		keys = none;
	/* The codes of the modifier keys, 0x37 to 0x3e, are not keys in the sense of $C010. */
	uint8_t others[16];
	memcpy(others, keys, sizeof(others));
	others[0x37 / 8] &= 0x7f;
	others[0x38 / 8] &= 0x80;
	hardware->key_down = memcmp(others, none, sizeof(none)) != 0;
	hardware->modifiers = front ? modifiers : 0;
	/* Two keys that oppose each other leave the stick in the middle. */
	iigs_hardware_stick(hardware, down(keys, KEY_RIGHT) - down(keys, KEY_LEFT), down(keys, KEY_DOWN) - down(keys, KEY_UP),
		down(keys, KEY_SPACE));
}
