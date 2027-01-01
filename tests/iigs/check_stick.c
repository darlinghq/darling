// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The keys that are a joystick, from the key map of the window system to the registers that a program reads.
#include "iigs_stick.h"
#include "iigs_test.h"

#include <stdio.h>
#include <string.h>

enum { SHIFT = 0x38, COMMAND = 0x37, OPTION = 0x3a, SPACE = 0x31, LEFT = 0x7b, RIGHT = 0x7c, DOWN = 0x7d, UP = 0x7e, A = 0 };

static struct iigs_memory memory;
static struct iigs_cpu cpu;
static struct iigs_hardware hardware;

static uint8_t load(unsigned number)
{
	return memory.io_read(memory.context, 0xe0c000u | number);
}

static void press(const int *codes, uint8_t modifiers, bool front)
{
	uint8_t keys[16] = {0};
	for (; *codes >= 0; ++codes)
		keys[*codes / 8] |= (uint8_t)(1u << (*codes % 8));
	iigs_stick_keys(&hardware, keys, modifiers, front);
}
#define PRESS(modifiers, front, ...) press((const int[]){__VA_ARGS__ __VA_OPT__(,) -1}, modifiers, front)

/* The timer of a paddle in microseconds; the time of the processor is moved by hand. */
static unsigned paddle(unsigned number)
{
	cpu.cycles += IIGS_CYCLES_FAST;
	load(0x70);
	uint64_t start = cpu.cycles;
	while (load(0x64 + number) & 0x80 && cpu.cycles - start < IIGS_CYCLES_FAST / 10)
		++cpu.cycles;
	return (unsigned)((cpu.cycles - start) * 1000000 / IIGS_CYCLES_FAST);
}

static bool at(int x, int y)
{
	static const unsigned times[] = {0, 128 * 11, 255 * 11};
	return paddle(0) / 2 == times[x + 1] / 2 && paddle(1) / 2 == times[y + 1] / 2;
}

int main(void)
{
	if (!iigs_memory_init(&memory))
		return 1;
	cpu.memory = &memory;
	iigs_hardware_install(&hardware, &memory, &cpu);
	CHECK(at(0, 0));
	for (int x = -1; x <= 1; ++x)
		for (int y = -1; y <= 1; ++y) {
			PRESS(0, true, x < 0 ? LEFT : x ? RIGHT : A, y < 0 ? UP : y ? DOWN : A);
			CHECK(at(x, y));
		}
	PRESS(0, true, LEFT, RIGHT, UP);
	CHECK(at(0, -1));
	PRESS(0, true, LEFT, UP, DOWN);
	CHECK(at(-1, 0));

	/* Released when another program comes to the front with the keys still down, and pressed again when it goes. */
	PRESS(IIGS_KEY_OPTION | IIGS_KEY_COMMAND, true, RIGHT, DOWN, SPACE, OPTION, COMMAND);
	CHECK(at(1, 1) && load(0x61) == 0x80 && load(0x62) == 0x80 && load(0x25) == 0xc0 && load(0x10) & 0x80);
	PRESS(IIGS_KEY_OPTION | IIGS_KEY_COMMAND, false, RIGHT, DOWN, SPACE, OPTION, COMMAND);
	CHECK(at(0, 0) && load(0x61) == 0 && load(0x62) == 0 && load(0x25) == 0 && !(load(0x10) & 0x80));
	PRESS(0, true, RIGHT, SPACE);
	CHECK(at(1, 0) && load(0x61) == 0x80 && load(0x62) == 0);

	/* A second after the last look at the paddles the space bar is a key only. */
	cpu.cycles += IIGS_CYCLES_FAST;
	CHECK(load(0x61) == 0);
	PRESS(IIGS_KEY_COMMAND, true, COMMAND);
	CHECK(load(0x61) == 0x80 && !(load(0x10) & 0x80));
	PRESS(IIGS_KEY_SHIFT, true, SHIFT);
	CHECK(load(0x61) == 0 && load(0x25) == IIGS_KEY_SHIFT && !(load(0x10) & 0x80));

	/* The registers of the keyboard are the same with and without a joystick, for each of its keys. */
	static const struct { int code; uint8_t character; } keys[] = {
		{LEFT, 0x08}, {RIGHT, 0x15}, {DOWN, 0x0a}, {UP, 0x0b}, {SPACE, ' '}, {A, 'a'},
	};
	for (unsigned round = 0; round < 2; ++round) {
		iigs_hardware_install(&hardware, &memory, &cpu);
		for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
			if (round)
				load(0x70);
			PRESS(0, true, keys[i].code);
			iigs_hardware_key(&hardware, keys[i].character);
			CHECK(load(0x00) == (keys[i].character | 0x80) && load(0x25) == 0 && load(0x62) == 0);
			CHECK(round || load(0x61) == 0);
			CHECK(load(0x10) == (keys[i].character | 0x80) && load(0x00) == keys[i].character);
			PRESS(0, true);
			CHECK(load(0x10) == keys[i].character);
		}
	}
	iigs_memory_free(&memory);
	return 0;
}
