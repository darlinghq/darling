// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2027 Lubos Dolezel
//
// Game controllers as the joystick of the machine, with states that the test makes up: the positions and buttons that a program reads.
#include "iigs_pad.h"
#include "iigs_test.h"

#include <stdio.h>
#include <string.h>

static struct iigs_memory memory;
static struct iigs_cpu cpu;
static struct iigs_hardware hardware;
static struct iigs_pads pads;
static const char one, two;  /* two controllers, by their addresses */

static uint8_t load(unsigned number)
{
	return memory.io_read(memory.context, 0xe0c000u | number);
}

/* The timer of a paddle in microseconds, 100000 when it does not end; the time of the processor is moved by hand. */
static unsigned paddle(unsigned number)
{
	uint64_t speed = iigs_hardware_speed(&hardware);
	cpu.cycles += speed;
	load(0x70);
	uint64_t start = cpu.cycles;
	while (load(0x64 + number) & 0x80 && cpu.cycles - start < speed / 10)
		++cpu.cycles;
	return (unsigned)((cpu.cycles - start) * 1000000 / speed);
}

static bool at(unsigned number, unsigned position)
{
	unsigned time = paddle(number);
	return time >= position * 11 && time < position * 11 + 2;
}

static struct iigs_pad_input input(uint8_t x, uint8_t y, uint8_t buttons)
{
	struct iigs_pad_input state;
	iigs_pad_rest(&state, false);
	state.axis[0] = x;
	state.axis[1] = y;
	state.buttons = buttons;
	return state;
}

static void set(const void *device, struct iigs_pad_input state)
{
	iigs_pads_set(&pads, device, &state, &hardware);
}

static void positions(void)
{
	/* The ends, the middle and the dead zone, for a range around zero, one from zero and one of an odd size */
	CHECK(iigs_pad_position(-32768, -32768, 32767) == 0 && iigs_pad_position(32767, -32768, 32767) == 255);
	CHECK(iigs_pad_position(0, -32768, 32767) == 128 && iigs_pad_position(3000, -32768, 32767) == 128 &&
		iigs_pad_position(-3000, -32768, 32767) == 128);
	CHECK(iigs_pad_position(4000, -32768, 32767) > 128 && iigs_pad_position(-4000, -32768, 32767) < 128);
	CHECK(iigs_pad_position(0, 0, 255) == 0 && iigs_pad_position(255, 0, 255) == 255 && iigs_pad_position(127, 0, 255) == 128 &&
		iigs_pad_position(128, 0, 255) == 128);
	CHECK(iigs_pad_position(-1, -1, 1) == 0 && iigs_pad_position(0, -1, 1) == 128 && iigs_pad_position(1, -1, 1) == 255);
	CHECK(iigs_pad_position(70000, 0, 65535) == 255 && iigs_pad_position(-9, 0, 65535) == 0 && iigs_pad_position(5, 5, 5) == 128);
	int x, y;
	iigs_pad_hat(1, 1, 8, &x, &y);
	CHECK(x == 0 && y == -1);
	iigs_pad_hat(4, 1, 8, &x, &y);
	CHECK(x == 1 && y == 1);
	iigs_pad_hat(0, 1, 8, &x, &y);
	CHECK(x == 0 && y == 0);
	iigs_pad_hat(3, 0, 3, &x, &y);
	CHECK(x == -1 && y == 0);
	iigs_pad_hat(8, 0, 7, &x, &y);
	CHECK(x == 0 && y == 0);
}

static void reading(void)
{
	for (unsigned fast = 0; fast < 2; ++fast) {
		hardware.speed = fast ? 0x80 : 0;
		/* Without a controller: the middle, and nothing on the other two paddles. */
		CHECK(at(0, 128) && at(1, 128) && paddle(2) >= 100000 && paddle(3) >= 100000);
		set(&one, input(0, 255, 0));
		CHECK(at(0, 0) && at(1, 255) && paddle(2) >= 100000);
		set(&one, input(255, 0, 0));
		CHECK(at(0, 255) && at(1, 0));
		set(&one, input(40, 128, 0));
		CHECK(at(0, 40) && at(1, 128));
		struct iigs_pad_input state = input(128, 128, 0);
		state.hat_x = -1;
		state.hat_y = 1;
		set(&one, state);
		CHECK(at(0, 0) && at(1, 255));
		/* Taken away while it is held to one side */
		iigs_pads_remove(&pads, &one, &hardware);
		CHECK(at(0, 128) && at(1, 128) && load(0x61) == 0);
	}
}

static void buttons(void)
{
	set(&one, input(128, 128, 1));
	CHECK(load(0x61) == 0x80 && load(0x62) == 0 && load(0x63) == 0);
	/* A button of a controller is a switch at any time, unlike the key that stands for one. */
	cpu.cycles += 5 * (uint64_t)IIGS_CYCLES_FAST;
	CHECK(load(0x61) == 0x80);
	set(&one, input(128, 128, 6));
	CHECK(load(0x61) == 0 && load(0x62) == 0x80 && load(0x63) == 0);
	iigs_pads_remove(&pads, &one, &hardware);
	CHECK(load(0x62) == 0);
}

static void second_stick(void)
{
	struct iigs_pad_input state;
	iigs_pad_rest(&state, true);
	set(&one, state);
	CHECK(at(2, 128) && at(3, 128) && load(0x63) == 0 && load(0x60) == 0);
	state.axis[2] = 0;
	state.axis[3] = 255;
	state.buttons = 4;
	set(&one, state);
	CHECK(at(0, 128) && at(2, 0) && at(3, 255) && load(0x63) == 0x80);
	iigs_pads_remove(&pads, &one, &hardware);
	CHECK(paddle(2) >= 100000 && load(0x63) == 0);
}

static void with_keys(void)
{
	iigs_hardware_stick(&hardware, -1, 1, false);
	CHECK(at(0, 0) && at(1, 255));
	/* A controller at rest leaves the keys alone; one that is held to a side wins, both directions of its stick. */
	set(&one, input(128, 128, 0));
	CHECK(at(0, 0) && at(1, 255));
	set(&one, input(200, 128, 0));
	CHECK(at(0, 200) && at(1, 128));
	set(&one, input(128, 128, 0));
	CHECK(at(0, 0));
	hardware.modifiers = IIGS_KEY_OPTION;
	set(&one, input(128, 128, 1));
	CHECK(load(0x61) == 0x80 && load(0x62) == 0x80);
	hardware.modifiers = 0;
	iigs_hardware_stick(&hardware, 0, 0, false);
	iigs_pads_remove(&pads, &one, &hardware);
}

static void several(void)
{
	/* The first one that is used stays, whichever was there first. */
	set(&one, input(128, 128, 0));
	set(&two, input(128, 128, 0));
	set(&two, input(0, 128, 0));
	CHECK(at(0, 0));
	set(&one, input(255, 128, 1));
	CHECK(at(0, 0) && load(0x61) == 0);
	set(&two, input(128, 128, 0));
	CHECK(at(0, 128) && load(0x61) == 0);
	iigs_pads_remove(&pads, &two, &hardware);
	CHECK(at(0, 255) && load(0x61) == 0x80);
	iigs_pads_remove(&pads, &one, &hardware);
	CHECK(at(0, 128) && load(0x61) == 0);
}

int main(void)
{
	if (!iigs_memory_init(&memory))
		return 1;
	cpu.memory = &memory;
	iigs_hardware_install(&hardware, &memory, &cpu);
	positions();
	reading();
	buttons();
	second_stick();
	with_keys();
	several();
	iigs_memory_free(&memory);
	return 0;
}
