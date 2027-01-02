// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The entries of the firmware, each called by a guest program as the IIGS Firmware Reference says, with the screen in the memory of the
// machine and the keyboard in its registers. The expected values are the manual's.

#include "iigs_firmware.h"
#include "iigs_hardware.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

enum { CODE = 0x0800, HOOK = 0x0900 };

static struct iigs_memory memory;
static struct iigs_cpu cpu;
static struct iigs_hardware hardware;
static struct iigs_dispatch dispatch;
static bool covered[UINT16_MAX + 1u];
static unsigned bells;
static uint64_t ticks;

static void bell(void *context)
{
	(void)context;
	++bells;
}

static uint64_t clock_ticks(void *context)
{
	(void)context;
	return ticks;
}

static bool trap(void *context, struct iigs_cpu *state)
{
	if (!state->pbr)
		covered[state->pc] = true;
	return iigs_dispatch_trap(context, state);
}

static void start(bool emulation, uint16_t a, uint16_t x, uint16_t y)
{
	cpu = (struct iigs_cpu){
		.a = a, .x = x, .y = y, .s = 0x1ff, .pc = CODE, .e = emulation,
		.p = (uint8_t)(IIGS_P_C | (emulation ? IIGS_P_M | IIGS_P_X : 0)),
		.memory = &memory, .context = &dispatch, .trap = trap,
	};
}

static enum iigs_stop run(const uint8_t *bytes, size_t count)
{
	CHECK(iigs_guest_write(&memory, CODE, bytes, (uint32_t)count));
	return iigs_cpu_run(&cpu, 2000000);
}

static enum iigs_stop call(uint16_t target, uint16_t a, uint16_t x, uint16_t y)
{
	start(true, a, x, y);
	uint8_t code[] = {0x20, (uint8_t)target, (uint8_t)(target >> 8), 0xdb};
	return run(code, sizeof(code));
}

static void ok(uint16_t target, uint8_t a, uint8_t x, uint8_t y)
{
	enum iigs_stop stop = call(target, a, x, y);
	if (stop != IIGS_STOP_STP)
		fprintf(stderr, "entry %04X stopped with CPU state %d and dispatch state %d\n",
			target, stop, dispatch.result.stop);
	CHECK(stop == IIGS_STOP_STP);
	CHECK(cpu.s == 0x1ff && cpu.e && (cpu.p & 0x30) == 0x30);
	CHECK(cpu.d == 0 && cpu.dbr == 0);
}

static void window(unsigned left, unsigned width, unsigned top, unsigned bottom, unsigned x, unsigned y)
{
	uint8_t values[] = {(uint8_t)left, (uint8_t)width, (uint8_t)top, (uint8_t)bottom, (uint8_t)x, (uint8_t)y};
	memcpy(memory.ram + 0x20, values, sizeof(values));
	ok(0xfc22, 0, 0x19, 0x81);
	CHECK(cpu.x == 0x19 && cpu.y == 0x81 && cpu.p & IIGS_P_C);
}

static void screen(void)
{
	/* Firmware Reference, Appendix C, INIT through SETGR, and text window routines. */
	hardware.page2 = true;
	ok(0xfb2f, 0, 0, 0);
	CHECK(!hardware.page2 && hardware.text && memory.ram[0x21] == 40 && memory.ram[0x23] == 24);
	hardware.page2 = true;
	ok(0xfb39, 0, 0, 0);
	CHECK(hardware.text && hardware.page2);
	hardware.page2 = false;
	ok(0xfb40, 0, 0, 0);
	CHECK(!hardware.text && hardware.mixed && !hardware.hires && memory.ram[0x22] == 20);
	ok(0xfb39, 0, 0, 0);
	ok(0xfb4b, 3, 0x7d, 0x6a);
	CHECK(memory.ram[0x20] == 0 && memory.ram[0x22] == 3 && cpu.x == 0x7d);
	ok(0xfb51, 0xff, 0x76, 0);
	CHECK(memory.ram[0x22] == 3 && memory.ram[0x21] == 40 && cpu.x == 0x76);
	ok(0xfb5b, 9, 0x54, 0);
	CHECK(memory.ram[0x25] == 9 && iigs_read(memory.ram + 0x28, 2) == 0x4a8 && cpu.a == 0xa8);
	ok(0xfc24, 16, 0x21, 0x23);
	CHECK(memory.ram[0x25] == 9 && iigs_read(memory.ram + 0x28, 2) == 0x450);
	ok(0xfbc1, 23, 0x45, 0x62);
	CHECK(iigs_read(memory.ram + 0x28, 2) == 0x7d0 && cpu.a == 0xd0);
	window(3, 4, 7, 9, 2, 7);
	memset(memory.ram + 0x780, 0xa1, 9);
	memset(memory.ram + 0x428, 0xa2, 9);
	ok(0xfc9c, 0, 0x55, 0);
	CHECK(memory.ram[0x784] == 0xa1 && memory.ram[0x785] == 0xa0 && memory.ram[0x787] == 0xa1);
	ok(0xfc9e, 0, 0x55, 1);
	CHECK(memory.ram[0x783] == 0xa1 && memory.ram[0x784] == 0xa0);
	ok(0xfc42, 0, 0, 0);
	CHECK(memory.ram[0x42a] == 0xa2 && memory.ram[0x42b] == 0xa0 && memory.ram[0x42f] == 0xa2);
	ok(0xfc58, 0, 0, 0);
	CHECK(memory.ram[0x783] == 0xa0 && memory.ram[0x24] == 0 && memory.ram[0x25] == 7);
	memory.ram[0x42b] = 0xcb;
	ok(0xfc70, 0, 0, 0);
	CHECK(memory.ram[0x783] == 0xcb && memory.ram[0x42b] == 0xa0 && memory.ram[0x25] == 7);
	ok(0xfc66, 0, 0, 0);
	CHECK(memory.ram[0x25] == 8);
	memory.ram[0x42b] = 0xcc;
	ok(0xfc62, 0, 0, 0);
	CHECK(memory.ram[0x25] == 8 && memory.ram[0x783] == 0xcc && memory.ram[0x42b] == 0xa0);
	ok(0xfc10, 0, 0, 0);
	CHECK(memory.ram[0x24] == 3 && memory.ram[0x25] == 7);
	ok(0xfc1a, 0, 0, 0);
	CHECK(memory.ram[0x25] == 7);
	ok(0xfbf4, 0, 0, 0);
	CHECK(memory.ram[0x24] == 0 && memory.ram[0x25] == 8);
	ok(0xfbf0, 0xc3, 0x54, 0);
	CHECK(memory.ram[0x42b] == 0xc3 && memory.ram[0x24] == 1 && cpu.x == 0x54);

	window(0, 40, 0, 24, 39, 0);
	ok(0xfe80, 0x99, 0x87, 0);
	CHECK(cpu.a == 0x99 && cpu.x == 0x87 && cpu.y == 0x3f && memory.ram[0x32] == 0x3f);
	ok(0xfded, 0xc1, 9, 11);
	CHECK(memory.ram[0x427] == 1 && memory.ram[0xe00427] == 1 && memory.ram[0x24] == 0 && memory.ram[0x25] == 1);
	CHECK(cpu.a == 0xc1 && cpu.x == 9 && cpu.y == 11 && cpu.p & IIGS_P_C);
	ok(0xfdf6, 0xc2, 0, 0);
	CHECK(memory.ram[0x480] == 0xc2);
	ok(0xfe84, 0x99, 0, 0);
	CHECK(cpu.y == 0xff && memory.ram[0x32] == 0xff);
	ok(0xfbfd, 0xc3, 0, 0);
	CHECK(memory.ram[0x481] == 0xc3);
	ok(0xfdf0, 0xc4, 0, 0);
	CHECK(memory.ram[0x482] == 0xc4);
	ok(0xfb60, 0, 0, 0);
	CHECK(memory.ram[0x400] == 0xc1 && memory.ram[0x409] == 0xd3);
}

static void output(void)
{
	/* Firmware Reference, Appendix C, print helpers all go through CSW. */
	window(0, 40, 0, 24, 0, 0);
	ok(0xf940, 0, 0xaf, 0x1b);
	CHECK(!memcmp(memory.ram + 0x400, (uint8_t[]){0xb1, 0xc2, 0xc1, 0xc6}, 4));
	ok(0xf941, 0x2d, 0x30, 0);
	CHECK(!memcmp(memory.ram + 0x404, (uint8_t[]){0xb2, 0xc4, 0xb3, 0xb0}, 4));
	ok(0xf944, 0, 0x87, 0);
	ok(0xfdda, 0xca, 0, 0);
	ok(0xfde3, 0x0e, 0, 0);
	CHECK(!memcmp(memory.ram + 0x408, (uint8_t[]){0xb8, 0xb7, 0xc3, 0xc1, 0xc5}, 5));
	ok(0xf948, 0, 0, 0);
	CHECK(cpu.x == 0 && cpu.a == 0xa0 && memory.ram[0x24] == 16);
	ok(0xf94a, 0, 4, 0);
	CHECK(cpu.x == 0 && cpu.a == 0xa0 && memory.ram[0x24] == 20);
	ok(0xfd8b, 0, 0, 0);
	CHECK(cpu.a == 0x8d && memory.ram[0x414] == 0xa0 && memory.ram[0x25] == 1);
	ok(0xfd8e, 0, 0, 0);
	CHECK(cpu.a == 0x8d && memory.ram[0x25] == 2);
	iigs_write(memory.ram + 0x3c, 2, 0xab54);
	ok(0xfd92, 0, 0, 0);
	CHECK(cpu.a == 0xba && cpu.y == 0 &&
		!memcmp(memory.ram + 0x580, (uint8_t[]){0xc1, 0xc2, 0xb5, 0xb4, 0xba}, 5));
	ok(0xff2d, 0, 0, 0);
	CHECK(cpu.a == 0x87 && !memcmp(memory.ram + 0x585, (uint8_t[]){0xc5, 0xd2, 0xd2}, 3));
	ok(0xff3a, 0, 0, 0);
	CHECK(cpu.a == 0x87 && bells == 2);
	ok(0xfb78, 0xc1, 0, 0);
	CHECK(memory.ram[0x588] == 0xc1);
	iigs_hardware_key(&hardware, 'x');
	ok(0xfb88, 0xc2, 0, 0);
	CHECK(memory.ram[0x589] == 0xc2 && !(hardware.key & 0x80));
}

static void graphics(void)
{
	/* Firmware Reference, Appendix C, low-resolution color, pixels and lines. */
	ok(0xf864, 0xa9, 0x70, 0x62);
	CHECK(cpu.x == 0x70 && cpu.y == 0x62 && memory.ram[0x30] == 0x99);
	ok(0xf85f, 0, 0, 0);
	CHECK((cpu.a & 15) == 12 && memory.ram[0x30] == 0xcc);
	ok(0xf847, 47, 0x33, 0xef);
	CHECK(iigs_read(memory.ram + 0x26, 2) == 0x7d0 && cpu.x == 0x33 && cpu.y == 0xef);
	memory.ram[0x7f7] = 0x21;
	ok(0xf800, 47, 0x78, 39);
	CHECK(memory.ram[0x7f7] == 0xc1 && cpu.y == 39 && cpu.x == 0x78);
	memory.ram[0x2e] = 0x0f;
	ok(0xf80e, 0, 0, 39);
	CHECK(memory.ram[0x7f7] == 0xcc);
	ok(0xf871, 46, 0, 39);
	CHECK(cpu.a == 12 && cpu.y == 39);
	memory.ram[0x2c] = 7;
	ok(0xf819, 0, 0, 5);
	CHECK((memory.ram[0x405] & 15) == 12 && (memory.ram[0x407] & 15) == 12 &&
		(memory.ram[0x408] & 15) != 12);
	memory.ram[0x2d] = 2;
	ok(0xf828, 0, 0, 5);
	CHECK(memory.ram[0x405] == 0xcc && (memory.ram[0x485] & 15) == 12);
	ok(0xf836, 0, 0, 0);
	CHECK(memory.ram[0x405] == 0 && memory.ram[0x7f7] == 0xcc);
	ok(0xf832, 0, 0, 0);
	CHECK(memory.ram[0x7f7] == 0);
}

static void utility(void)
{
	unsigned before = bells;
	ok(0xf890, 0x22, 0, 0x7f);
	CHECK(memory.ram[0x2f] == 3 && cpu.y == 0);
	ok(0xf890, 0, 0, 0x7f);
	CHECK(memory.ram[0x2f] == 1 && cpu.y == 0);
	for (uint16_t entry = 0xfbdd; entry <= 0xfbe4; entry = (uint16_t)(entry + (entry == 0xfbdd ? 5 : 2))) {
		ok(entry, 0, 9, 7);
		CHECK(cpu.y == 0 && cpu.x == 9);
	}
	CHECK(bells == before + 3);
	ok(0xfb1e, 0, 2, 0);
	CHECK(cpu.y == 255 && cpu.x == 2);
	ok(0xfb21, 0, 3, 0);
	CHECK(cpu.y == 255 && cpu.x == 3);
	/* The positions of a joystick, at both speeds */
	for (unsigned speed = 0; speed < 2; ++speed) {
		hardware.speed = speed ? 0x80 : 0;
		for (int way = -1; way <= 1; ++way) {
			iigs_hardware_stick(&hardware, way, -way, false);
			ok(0xfb1e, 0, 0, 0);
			CHECK(cpu.y == (way < 0 ? 0 : way ? 255 : 128) && cpu.x == 0);
			ok(0xfb21, 0, 1, 0);
			CHECK(cpu.y == (way > 0 ? 0 : way ? 255 : 128) && cpu.x == 1);
			ok(0xfb1e, 0, 1, 0);
			CHECK(cpu.y == (way > 0 ? 0 : way ? 255 : 128));
		}
	}
	iigs_hardware_stick(&hardware, 0, 0, false);
	/* A game controller: each place of its sticks, with a second stick on the other two paddles */
	static const uint8_t places[4] = {3, 250, 77, 128};
	struct iigs_pad pad = {.attached = true, .second = true};
	memcpy(pad.paddle, places, sizeof(places));
	iigs_hardware_pad(&hardware, &pad);
	for (unsigned speed = 0; speed < 2; ++speed) {
		hardware.speed = speed ? 0x80 : 0;
		for (unsigned paddle = 0; paddle < 4; ++paddle) {
			ok(0xfb21, 0, (uint16_t)paddle, 0);
			CHECK(cpu.y == places[paddle] && cpu.x == paddle);
		}
	}
	iigs_hardware_pad(&hardware, &(struct iigs_pad){0});
	ok(0xfca8, 10, 2, 3);
	CHECK(cpu.a == 0 && cpu.x == 2 && cpu.y == 3 && cpu.cycles >= 1090);
	memory.ram[0x3f3] = 0x5a;
	ok(0xfb6f, 0, 2, 3);
	CHECK(cpu.a == 0xff && memory.ram[0x3f4] == 0xff);
	iigs_write(memory.ram + 0x3a, 2, 0x12ff);
	memory.ram[0x2f] = 2;
	ok(0xf953, 0, 0, 0);
	CHECK(cpu.a == 2 && cpu.y == 0x13 && iigs_read(memory.ram + 0x3a, 2) == 0x12ff);

	/* Firmware Reference, Appendix C, MOVE; Appendix D, AUXMOVE. */
	uint8_t *ram = memory.ram;
	iigs_write(ram + 0x3c, 2, 0x1200);
	iigs_write(ram + 0x3e, 2, 0x1202);
	iigs_write(ram + 0x42, 2, 0x1400);
	memcpy(ram + 0x1200, "abc", 3);
	ok(0xfe2c, 0, 0x7e, 0);
	CHECK(!memcmp(ram + 0x1400, "abc", 3));
	CHECK(iigs_read(ram + 0x3c, 2) == 0x1203 && iigs_read(ram + 0x42, 2) == 0x1403 && cpu.x == 0x7e);
	ok(0xfcb4, 0, 0, 0);
	CHECK(iigs_read(ram + 0x3c, 2) == 0x1204 && iigs_read(ram + 0x42, 2) == 0x1404);
	ok(0xfcba, 0, 0, 0);
	CHECK(iigs_read(ram + 0x3c, 2) == 0x1205 && iigs_read(ram + 0x42, 2) == 0x1404);
	iigs_write(ram + 0x3c, 2, 0x1200);
	ok(0xc311, 7, 2, 8);
	CHECK(!memcmp(ram + 0x11404, "abc", 3) && cpu.a == 7 && cpu.x == 2 && cpu.y == 8);

	ok(0xff4a, 0xe7, 0x56, 0x34);
	CHECK(!memcmp(ram + 0x45, (uint8_t[]){0xe7, 0x56, 0x34, 0x31, 0xfd}, 5));
	ram[0x48] = IIGS_P_Z;
	ok(0xff3f, 0, 0, 0);
	CHECK(cpu.a == 0xe7 && cpu.x == 0x56 && cpu.y == 0x34 && (cpu.p & 3) == IIGS_P_Z);
	ok(0xffc7, 0x76, 0x34, 0xff);
	CHECK(cpu.a == 0x76 && cpu.x == 0x34 && cpu.y == 0 && ram[0x31] == 0);
	ok(0xfe1f, 0, 0, 0);
	CHECK(cpu.a == 0x7f && cpu.y == 1 && !(cpu.p & IIGS_P_C));
	const uint8_t read_version[] = {0xad, 0xb3, 0xfb, 0x85, 0x73, 0xad, 0xbf, 0xfb, 0x85, 0x74,
		0xad, 0xc0, 0xfb, 0x85, 0x75, 0xdb};
	start(true, 0, 0, 0);
	CHECK(run(read_version, sizeof(read_version)) == IIGS_STOP_STP &&
		ram[0x73] == 6 && ram[0x74] == 0 && ram[0x75] == 0xe0);
	for (unsigned i = 0; i < 4; ++i) {
		static const uint16_t obsolete[] = {0xfcc9, 0xfecd, 0xfefd, 0xff58};
		ok(obsolete[i], 0x67, 0x43, 0x21);
		CHECK(cpu.a == 0x67 && cpu.x == 0x43 && cpu.y == 0x21 && cpu.p == 0x31);
	}
	ok(0xfe89, 0, 0, 0);
	ok(0xfe93, 0, 0, 0);
	CHECK(iigs_read(ram + 0x36, 2) == 0xfdf0 && iigs_read(ram + 0x38, 2) == 0xfd1b);
}

static void key(uint16_t address, uint8_t input, uint8_t original)
{
	iigs_hardware_key(&hardware, input);
	ok(address, original, 0x12, 0x34);
	CHECK(cpu.a == input && cpu.x == 0x12 && !(hardware.key & 0x80));
}

static void supply(uint8_t input, bool complete)
{
	iigs_hardware_key(&hardware, input);
	enum iigs_stop stop = iigs_dispatch_resume_text(&dispatch, &cpu) ? iigs_cpu_run(&cpu, 5000) : IIGS_STOP_TRAP;
	CHECK(stop == (complete ? IIGS_STOP_STP : IIGS_STOP_TRAP));
	CHECK(complete || dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
}

static void input(void)
{
	/* Firmware Reference, Chapter 4 and Appendix C, input and escapes. */
	window(0, 40, 0, 24, 0, 0);
	key(0xfd0c, 0xc1, 0xa0);
	key(0xfd10, 0xc2, 0xa0);
	key(0xfd18, 0xc3, 0xa0);
	key(0xfd1b, 0xc4, 0xa0);
	CHECK(call(0xfd35, 0, 0, 0) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
	supply(0x9b, false);
	supply(0xc1, false);
	CHECK(memory.ram[0x24] == 1);
	supply(0xc6, true);
	CHECK(cpu.a == 0xc6);
	static const uint16_t lines[] = {0xfd67, 0xfd6a, 0xfd6c, 0xfd6f};
	for (unsigned i = 0; i < sizeof(lines) / sizeof(*lines); ++i) {
		memory.ram[0x33] = 0xbe;
		CHECK(call(lines[i], 0xbf, 0, 0) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
		supply(0xc1, false);
		supply(0xc2, false);
		supply(0x88, false);
		supply(0xc3, false);
		supply(0x8d, true);
		CHECK(cpu.x == 2 && !memcmp(memory.ram + 0x200, (uint8_t[]){0xc1, 0xc3, 0x8d}, 3));
	}
}

static void wide_print(uint8_t byte)
{
	const uint8_t code[] = {0x20, 0x07, 0xc3, 0xdb};
	start(true, (uint16_t)(0x6a00u | byte), 0x45, 0x93);
	cpu.p = 0xf7;
	CHECK(run(code, sizeof(code)) == IIGS_STOP_STP);
	CHECK(cpu.a == (0x6a00u | byte) && cpu.x == 0x45 && cpu.y == 0x93 &&
		cpu.p == 0xf7 && cpu.e && cpu.s == 0x1ff && cpu.d == 0 && cpu.dbr == 0 && cpu.pbr == 0);
}

static void wide_links(void)
{
	CHECK(iigs_read(memory.ram + 0x36, 2) == 0xc307 && iigs_read(memory.ram + 0x38, 2) == 0xc305);
}

static void legacy_links(void)
{
	CHECK(iigs_read(memory.ram + 0x36, 2) == 0xfdf0 && iigs_read(memory.ram + 0x38, 2) == 0xfd1b);
}

static void position(uint8_t column, uint8_t row)
{
	CHECK(memory.ram[0x24] == column && memory.ram[0x25] == row);
}

static void waiting(uint16_t entry, uint16_t a)
{
	CHECK(call(entry, a, 0x12, 0x34) == IIGS_STOP_TRAP);
	CHECK(dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
}

static void wide_screen(void)
{
	/* Firmware Reference, Chapter 4, pp. 70-78 and 80, and Appendix E. */
	hardware.text = false;
	hardware.page2 = true;
	memory.ram[0x400] = 0xc8;
	memory.ram[0x10400] = 0xc9;
	CHECK(call(0xc300, 0xb94f, 0x12, 0x34) == IIGS_STOP_STP);
	CHECK(cpu.a == 0xb94f && cpu.x == 0x12 && cpu.y == 0x34 && cpu.p == 0x31 &&
		cpu.e && cpu.s == 0x1ff && !cpu.pbr && !cpu.d && !cpu.dbr);
	CHECK(hardware.text && hardware.column80 && (memory.io_read(memory.context, 0xc01e) & 0x80) &&
		!hardware.page2);
	CHECK(!memcmp(memory.ram + 0x20, (uint8_t[]){0, 80, 0, 24}, 4));
	CHECK(memory.ram[0x400] == 0xc8 && memory.ram[0x10400] == 0xc9);
	wide_links();

	window(0, 80, 0, 24, 0, 0);
	wide_print(0xc1);
	wide_print(0xc2);
	CHECK(memory.ram[0x10400] == 0xc1 && memory.ram[0xe10400] == 0xc1 &&
		memory.ram[0x400] == 0xc2 && memory.ram[0xe00400] == 0xc2);
	memory.ram[0x24] = 79;
	wide_print(0xc3);
	CHECK(memory.ram[0x427] == 0xc3 && memory.ram[0xe00427] == 0xc3);
	position(0, 1);
	wide_print(0xc4);
	CHECK(memory.ram[0x10480] == 0xc4);

	window(3, 4, 0, 2, 3, 1);
	memory.ram[0x481] = 0xd1;
	memory.ram[0x10482] = 0xd2;
	memory.ram[0x482] = 0xd3;
	memory.ram[0x10481] = 0xd4;
	memory.ram[0x483] = 0xd5;
	wide_print(0xc5);
	position(0, 1);
	CHECK(memory.ram[0x401] == 0xd1 && memory.ram[0x10402] == 0xd2 &&
		memory.ram[0x402] == 0xd3 && memory.ram[0x10403] == 0xc5);
	CHECK(memory.ram[0x481] == 0xa0 && memory.ram[0x10482] == 0xa0 &&
		memory.ram[0x10481] == 0xd4 && memory.ram[0x483] == 0xd5);

	window(0, 80, 0, 24, 1, 0);
	waiting(0xc305, 0x72ae);
	CHECK(memory.ram[0x400] == 0x20);
	CHECK(!iigs_dispatch_resume_text(&dispatch, &cpu) && dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
	supply(0xc6, true);
	CHECK(cpu.a == 0x72c6 && cpu.x == 0x12 && cpu.y == 0x34 && cpu.p == 0x31 &&
		cpu.e && cpu.s == 0x1ff && memory.ram[0x400] == 0xc2 && !(hardware.key & 0x80));
}

static void wide_controls(void)
{
	/* Firmware Reference, Table 4-4, and IIgs TN 25 and 65. */
	window(0, 8, 0, 3, 2, 0);
	memory.ram[0x10401] = 0xd0;
	wide_print(0x86);
	waiting(0xc305, 0);
	CHECK(memory.ram[0x10401] == 0xd0);
	supply('v', true);
	wide_print(0x85);
	waiting(0xc305, 0);
	CHECK(memory.ram[0x10401] == 0x20);
	supply('v', true);
	CHECK(memory.ram[0x10401] == 0xd0);
	unsigned before = bells;
	wide_print(0x87);
	CHECK(bells == before + 1);
	wide_print(0x88);
	position(1, 0);
	wide_print(0x8a);
	position(1, 1);
	memory.ram[0x10480] = memory.ram[0x480] = memory.ram[0x10500] = 0xd1;
	wide_print(0x8b);
	CHECK(memory.ram[0x10480] == 0xd1 && memory.ram[0x480] == 0xa0 &&
		memory.ram[0x10500] == 0xa0);
	position(1, 1);
	wide_print(0x8c);
	position(0, 0);
	CHECK(memory.ram[0x10480] == 0xa0);
	wide_print(0xc1);
	wide_print(0x8d);
	position(0, 1);
	wide_print(0x8f);
	wide_print(0xc1);
	wide_print(0xe1);
	CHECK(memory.ram[0x10480] == 0x01 && memory.ram[0x480] == 0x61);
	wide_print(0x9b);
	wide_print(0xc1);
	CHECK(memory.ram[0x10481] == 0x41);
	wide_print(0x98);
	wide_print(0xc1);
	CHECK(memory.ram[0x481] == 0x01);
	wide_print(0x8e);
	wide_print(0xc1);
	CHECK(memory.ram[0x10482] == 0xc1);

	wide_print(0x91);
	CHECK(!hardware.column80 && memory.ram[0x21] == 40);
	wide_links();
	wide_print(0x92);
	CHECK(hardware.column80 && memory.ram[0x21] == 80);

	iigs_hardware_key(&hardware, 0x13);
	waiting(0xc307, 0x6a93);
	CHECK(!(hardware.key & 0x80) && !iigs_dispatch_resume_text(&dispatch, &cpu));
	supply(' ', true);
	CHECK(!(hardware.key & 0x80) && cpu.a == 0x6a93 && cpu.x == 0x12 && cpu.y == 0x34 && cpu.p == 0x31);
	iigs_hardware_key(&hardware, 0x13);
	waiting(0xfded, 0x8d);
	supply(0x83, true);
	CHECK(hardware.key == 0x83 && dispatch.guest_depth == 0);
	ok(0xc305, 0, 0, 0);
	CHECK(cpu.a == 0x83 && !(hardware.key & 0x80));

	window(1, 3, 0, 3, 2, 1);
	memory.ram[0x400] = 0xc1;
	memory.ram[0x480] = 0xc2;
	wide_print(0x96);
	CHECK(memory.ram[0x400] == 0xa0 && memory.ram[0x480] == 0xc1 && memory.ram[0x500] == 0xc2);
	position(2, 1);
	wide_print(0x97);
	CHECK(memory.ram[0x400] == 0xc1 && memory.ram[0x480] == 0xc2 && memory.ram[0x500] == 0xa0);
	position(2, 1);
	wide_print(0x99);
	position(0, 0);
	wide_print(0x9c);
	position(1, 0);
	memory.ram[0x10401] = memory.ram[0x401] = 0xc4;
	wide_print(0x9d);
	CHECK(memory.ram[0x400] == 0xc1 && memory.ram[0x10401] == 0xa0 && memory.ram[0x401] == 0xa0);
	wide_print(0x9a);
	CHECK(memory.ram[0x400] == 0xa0);
	memory.ram[0x24] = 2;
	wide_print(0x9c);
	position(0, 1);
	wide_print(0x9f);
	wide_print(0x9f);
	position(0, 0);

	wide_print(0x9e);
	wide_print(0xaa);
	waiting(0xc305, 0);
	CHECK(memory.ram[0x400] == 0x2a);
	supply('x', true);
	position(0, 0);
	wide_print(0xc5);
	position(1, 0);
	CHECK(memory.ram[0x400] == 0xc5);
	wide_print(0x9e);
	wide_print(0xff);
	waiting(0xc305, 0);
	CHECK(memory.ram[0x10401] == 0x20);
	supply('x', true);
	wide_print(0x95);
	CHECK(!hardware.column80 && !(memory.io_read(memory.context, 0xc01e) & 0x80) && memory.ram[0x21] == 40);
	legacy_links();
}

static void wide_escapes(void)
{
	/* Firmware Reference, Chapter 4, Table 4-1. */
	ok(0xc300, 0, 0, 0);
	static const struct {
		uint8_t code, column, row, arrow;
	} moves[] = {
		{'a', 3, 2, 0}, {'B', 1, 2, 0}, {'C', 2, 3, 0}, {'D', 2, 1, 0},
		{'I', 2, 1, 0x8b}, {'J', 1, 2, 0x88}, {'K', 3, 2, 0x95}, {'M', 2, 3, 0x8a},
	};
	for (unsigned i = 0; i < sizeof(moves) / sizeof(*moves); ++i) {
		for (unsigned arrow = 0; arrow <= (moves[i].arrow != 0); ++arrow) {
			window(0, 80, 0, 24, 2, 2);
			waiting(0xc305, 0);
			supply(0x9b, false);
			CHECK(memory.ram[0x10501] == 0x2b);
			supply(arrow ? moves[i].arrow : moves[i].code, false);
			position(moves[i].column, moves[i].row);
			if (moves[i].arrow) {
				supply(0x95, false);
				position((uint8_t)(moves[i].column + 1), moves[i].row);
			}
			supply('I', true);
			CHECK(cpu.a == 0xc9);
		}
	}

	window(0, 6, 0, 3, 2, 1);
	memory.ram[0x10480] = memory.ram[0x481] = memory.ram[0x10500] = 0xc1;
	waiting(0xc305, 0);
	supply(0x9b, false);
	supply('E', false);
	supply('z', true);
	CHECK(memory.ram[0x10480] == 0xc1 && memory.ram[0x481] == 0xa0 && memory.ram[0x10500] == 0xc1);
	waiting(0xc305, 0);
	supply(0x9b, false);
	supply('F', false);
	supply('z', true);
	CHECK(memory.ram[0x10480] == 0xc1 && memory.ram[0x10500] == 0xa0);
	waiting(0xc305, 0);
	supply(0x9b, false);
	supply('@', false);
	supply('z', true);
	position(0, 0);
	CHECK(memory.ram[0x10480] == 0xa0);

	waiting(0xc305, 0);
	supply(0x9b, false);
	supply('4', false);
	supply('z', true);
	CHECK(!hardware.column80 && memory.ram[0x21] == 40);
	wide_links();
	waiting(0xc305, 0);
	supply(0x9b, false);
	supply('8', false);
	supply('z', true);
	CHECK(hardware.column80 && memory.ram[0x21] == 80);
	wide_links();

	waiting(0xc305, 0);
	supply(0x9b, false);
	supply(0x84, false);
	supply('z', true);
	wide_print(0x8f);
	CHECK(memory.ram[0x32] == 0xff);
	wide_print(0x8a);
	position(0, 1);
	waiting(0xc305, 0);
	supply(0x9b, false);
	supply(0x85, false);
	supply('z', true);
	wide_print(0x8f);
	CHECK(memory.ram[0x32] == 0x3f);
	wide_print(0x8e);

	waiting(0xc305, 0);
	supply(0x9b, false);
	supply(0x91, false);
	supply('z', true);
	CHECK(!hardware.column80 && memory.ram[0x21] == 40);
	legacy_links();
	waiting(0xfd35, 0);
	supply(0x9b, false);
	supply('8', false);
	supply('z', true);
	CHECK(hardware.column80);
	wide_links();
}

static void wide_routing(void)
{
	/* Firmware Reference, pp. 70-75, 251-252 and 270. */
	window(0, 80, 0, 24, 0, 0);
	memory.ram[0x33] = 0xbe;
	waiting(0xfd6a, 0);
	supply(0x9e, false);
	supply('*', false);
	supply('a', false);
	supply(0x8d, true);
	CHECK(cpu.x == 1 && memory.ram[0x200] == 0xe1 && memory.ram[0x201] == 0x8d &&
		memory.ram[0x10400] == 0xbe && memory.ram[0x400] == 0xe1);

	/* The guest stores both links, then uses COUT and GETLN with the replacements. */
	window(0, 80, 0, 24, 3, 2);
	memory.ram[0x501] = 0xc3;
	const uint8_t hooks[] = {
		0xa9, 0x00, 0x85, 0x36, 0xa9, 0x09, 0x85, 0x37,
		0xa9, 0x08, 0x85, 0x38, 0xa9, 0x09, 0x85, 0x39,
		0xa9, 0xd8, 0x20, 0xed, 0xfd, 0x20, 0x6f, 0xfd, 0xdb,
	};
	const uint8_t put[] = {0x85, 0x7f, 0xe6, 0x7e, 0x60};
	const uint8_t get[] = {0x85, 0x7b, 0x84, 0x7c, 0xa6, 0x7d, 0xe6, 0x7d, 0xb5, 0x78, 0x60};
	memcpy(memory.ram + HOOK, put, sizeof(put));
	memcpy(memory.ram + HOOK + 8, get, sizeof(get));
	memory.ram[0x78] = 0xda;
	memory.ram[0x79] = 0x8d;
	memory.ram[0x7d] = memory.ram[0x7e] = 0;
	start(true, 0, 0, 0);
	CHECK(run(hooks, sizeof(hooks)) == IIGS_STOP_STP && cpu.x == 1 && dispatch.guest_depth == 0);
	CHECK(memory.ram[0x200] == 0xda && memory.ram[0x201] == 0x8d &&
		memory.ram[0x7d] == 2 && memory.ram[0x7e] == 3 && memory.ram[0x7f] == 0x8d);
	CHECK(memory.ram[0x7b] == 0xc3 && memory.ram[0x7c] == 1);
	wide_print(0x91);
	CHECK(iigs_read(memory.ram + 0x36, 2) == HOOK && iigs_read(memory.ram + 0x38, 2) == HOOK + 8);
	ok(0xfe89, 0, 0, 0);
	ok(0xfe93, 0, 0, 0);
	wide_links();
	CHECK(!hardware.column80);
	wide_print(0x92);
	key(0xfd0c, 0xc7, 0);
	key(0xfd10, 0xc8, 0);
	key(0xfd18, 0xc9, 0);
	key(0xfd35, 0xca, 0);

	const uint8_t bell_code[] = {0xe6, 0x7c, 0xa0, 0, 0x18, 0x6b};
	memcpy(memory.ram + HOOK + 16, bell_code, sizeof(bell_code));
	iigs_write(memory.ram + 0xe1006d, 3, HOOK + 16);
	memory.ram[0x7c] = 0;
	unsigned before = bells;
	wide_print(0x87);
	ok(0xff3a, 0, 0, 0);
	CHECK(memory.ram[0x7c] == 2 && bells == before);
	memory.ram[HOOK + 20] = 0x38;
	wide_print(0x87);
	CHECK(memory.ram[0x7c] == 3 && bells == before + 1);
	iigs_firmware_set_vector(&memory, IIGS_VECTOR_BELL, 0);
}

static void routing(void)
{
	/* A guest-written vector has an ordinary long or short guest return frame. */
	const uint8_t output_code[] = {0x85, 0x7f, 0x60};
	const uint8_t input_code[] = {0xa9, 0xda, 0x60};
	memcpy(memory.ram + HOOK, output_code, sizeof(output_code));
	memcpy(memory.ram + HOOK + 8, input_code, sizeof(input_code));
	iigs_write(memory.ram + FW_OUTPUT, 2, HOOK);
	iigs_write(memory.ram + FW_INPUT, 2, HOOK + 8);
	ok(0xfded, 0xd1, 6, 7);
	CHECK(memory.ram[0x7f] == 0xd1 && cpu.a == 0xd1 && cpu.x == 6 && cpu.y == 7);
	ok(0xfd0c, 0, 6, 7);
	CHECK(cpu.a == 0xda && cpu.x == 6);
	iigs_write(memory.ram + FW_OUTPUT, 2, 0xfdf0);
	iigs_write(memory.ram + FW_INPUT, 2, 0xfd1b);
	const uint8_t long_hook[] = {0xa9, 0x34, 0x12, 0x18, 0x6b};
	memcpy(memory.ram + HOOK + 16, long_hook, sizeof(long_hook));
	const uint8_t patch[] = {0x5c, 0x10, 0x09, 0};
	memcpy(memory.ram + 0xe10030, patch, sizeof(patch));
	const uint8_t jsl[] = {0x22, 0x30, 0, 0xe1, 0xdb};
	start(false, 0x10, 0, 0);
	CHECK(run(jsl, sizeof(jsl)) == IIGS_STOP_STP && cpu.a == 0x1234 && !(cpu.p & IIGS_P_C));
	iigs_firmware_set_vector(&memory, IIGS_VECTOR_BLANK, 0);
	start(false, 0x10, 0, 0);
	CHECK(run(jsl, sizeof(jsl)) == IIGS_STOP_STP && cpu.a == 0x10 && cpu.p & IIGS_P_C);

	const uint8_t vbl[] = {0xe6, 0x72, 0x18, 0x6b};
	memcpy(memory.ram + HOOK + 16, vbl, sizeof(vbl));
	memcpy(memory.ram + 0xe10030, patch, sizeof(patch));
	ok(0xf962, 0, 0, 0);
	memory.ram[0x0878] = 0x75;
	++ticks;
	start(false, 0x10, 0, 0);
	memory.ram[CODE] = 0xdb;
	CHECK(iigs_tools_poll(&dispatch, &cpu) && cpu.pc == HOOK + 16);
	CHECK(iigs_cpu_run(&cpu, 1000) == IIGS_STOP_STP && memory.ram[0x72] == 1 && cpu.a == 0x10);
	CHECK(memory.ram[0xe00878] == 0x75);
	ok(0xf962, 0, 0, 0);
	iigs_firmware_set_vector(&memory, IIGS_VECTOR_BLANK, 0);

	const uint8_t near_jump[] = {0xa9, 0x08, 0x48, 0xa9, 0x08, 0x48, 0x4c, 0x80, 0xfe, 0xdb};
	start(true, 0, 0, 0);
	CHECK(run(near_jump, sizeof(near_jump)) == IIGS_STOP_STP && cpu.s == 0x1ff && cpu.y == 0x3f);
	const uint8_t interrupt_return[] = {0xf4, 0x07, 0x08, 0xf4, 0x84, 0xfe, 0x08, 0x40, 0xdb};
	start(true, 0, 0, 0);
	CHECK(run(interrupt_return, sizeof(interrupt_return)) == IIGS_STOP_STP && cpu.s == 0x1ff && cpu.y == 0xff);
	const uint8_t long_jump[] = {0x4b, 0xf4, 0x07, 0x08, 0x5c, 0x30, 0, 0xe1, 0xdb};
	start(false, 0, 0, 0);
	CHECK(run(long_jump, sizeof(long_jump)) == IIGS_STOP_STP && cpu.s == 0x1ff && cpu.p & IIGS_P_C);
	const uint8_t failure[] = {0xf4, 0x34, 0x12, 0xf4, 0, 0, 0xf4, 0, 0, 0x38, 0x22, 0x1c, 0, 0xe1};
	start(false, 0, 0, 0);
	CHECK(run(failure, sizeof(failure)) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_SYSTEM_FAILURE &&
		dispatch.result.error == 0x1234 && !strcmp(dispatch.result.firmware, "SYSDMGRV"));
	const uint8_t id[] = {0x20, 0x1f, 0xfe, 0xdb};
	start(false, 0, 0, 0);
	CHECK(run(id, sizeof(id)) == IIGS_STOP_STP && cpu.a == 0x7f && !(cpu.p & IIGS_P_C));
	/* What is no entry, one that is not served, and one that ends the program */
	CHECK(call(0xf801, 0, 0, 0) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME &&
		dispatch.result.vector == 0xf801 && dispatch.result.caller == CODE && !dispatch.result.firmware);
	CHECK(call(0xf8d0, 0, 0, 0) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_MISSING &&
		!strcmp(dispatch.result.firmware, "INSTDSP"));
	CHECK(call(0xff65, 0, 0, 0) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_FIRMWARE &&
		!strcmp(dispatch.result.firmware, "MON"));
	CHECK(!iigs_dispatch_resume_text(&dispatch, &cpu));
	/* Appendix C, page 235: emulation mode, and a direct page and a data bank of 0 */
	start(false, 0, 0, 0);
	CHECK(run((const uint8_t[]){0x20, 0x84, 0xfe, 0xdb}, 4) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	start(true, 0, 0, 0);
	cpu.d = 0x100;
	CHECK(run((const uint8_t[]){0x20, 0x84, 0xfe, 0xdb}, 4) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
	start(true, 0, 0, 0);
	cpu.dbr = 1;
	CHECK(run((const uint8_t[]){0x20, 0x84, 0xfe, 0xdb}, 4) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_BAD_FRAME);
}

static void overlay(void)
{
	/* Firmware Reference, Appendix E, LCBANK2 and SHADOW. */
	const uint8_t code[] = {
		0xad, 0x83, 0xc0, 0xad, 0x83, 0xc0, 0xa9, 0xa9, 0x8d, 0xf0, 0xfd,
		0xa9, 0x42, 0x8d, 0xf1, 0xfd, 0xa9, 0x60, 0x8d, 0xf2, 0xfd, 0x20, 0xf0, 0xfd,
		0x85, 0x70, 0xad, 0x82, 0xc0, 0xdb,
	};
	start(true, 0, 0, 0);
	CHECK(run(code, sizeof(code)) == IIGS_STOP_STP && memory.ram[0x70] == 0x42);
	CHECK((memory.page[0xfd] & IIGS_PAGE_TRAP) != 0);
	const uint8_t shadow[] = {
		0xa9, 0x40, 0x8d, 0x35, 0xc0, 0xa9, 0x60, 0x8d, 0xf0, 0xfd, 0x20, 0xf0, 0xfd,
		0xdb,
	};
	start(true, 0, 0, 0);
	CHECK(run(shadow, sizeof(shadow)) == IIGS_STOP_STP && cpu.a == 0x60 && !(memory.page[0xfd] & IIGS_PAGE_TRAP));
	memory.io_write(memory.context, 0xe0c035, 0);
	CHECK((memory.page[0xfd] & IIGS_PAGE_TRAP) != 0);
}

static uint32_t random_value(uint32_t *state)
{
	*state ^= *state << 13;
	*state ^= *state >> 17;
	*state ^= *state << 5;
	return *state;
}

/* Every entry, with random registers and page zero. Nothing may be read or written outside of the machine. */
static void random_entries(void)
{
	uint32_t seed = 0xc07fb250u;
	for (unsigned round = 0; round < 3000; ++round) {
		uint8_t direct_page[256];
		for (unsigned i = 0; i < sizeof(direct_page); ++i)
			direct_page[i] = (uint8_t)random_value(&seed);
		const struct iigs_firmware_entry *entry;
		for (size_t i = 0; (entry = iigs_firmware_entry(i)); ++i) {
			uint32_t address = entry->address, first = random_value(&seed), second = random_value(&seed);
			bool rom = address < 0x10000, usable = second & 3;
			start(rom && usable, (uint16_t)first, (uint16_t)(first >> 16), (uint16_t)second);
			cpu.p = (uint8_t)(second >> 24);
			if (cpu.e) {
				cpu.p |= IIGS_P_M | IIGS_P_X;
				cpu.x &= 0xff;
				cpu.y &= 0xff;
			}
			if (!usable) {
				cpu.d = (uint16_t)(second >> 16);
				cpu.dbr = (uint8_t)first;
			}
			memcpy(memory.ram, direct_page, sizeof(direct_page));
			dispatch.guest_depth = 0;
			hardware.key = (uint8_t)(second >> 8);
			memory.io_write(memory.context, 0xe0c035, 0);
			memory.io_read(memory.context, 0xe0c082);
			const uint8_t code[] = {rom ? 0x20 : 0x22, (uint8_t)address, (uint8_t)(address >> 8), rom ? 0xdb : (uint8_t)(address >> 16), 0xdb};
			memcpy(memory.ram + CODE, code, sizeof(code));
			CHECK(iigs_cpu_run(&cpu, 12) <= IIGS_STOP_FAULT);
		}
	}
}

/* The 65C816 has these lengths with 8-bit registers: run each of its instructions that goes on to the next one. */
static void lengths(void)
{
	static const uint8_t others[] = {0x00, 0x02, 0x10, 0x20, 0x22, 0x30, 0x40, 0x4c, 0x50, 0x5c, 0x60, 0x6b, 0x6c, 0x70, 0x7c, 0x80, 0x82, 0x90,
		0xb0, 0xcb, 0xd0, 0xdb, 0xdc, 0xf0, 0xfc}; /* jumps, branches and waits */
	unsigned checked = 0;
	for (unsigned opcode = 0; opcode < 256; ++opcode) {
		if (memchr(others, (int)opcode, sizeof(others)))
			continue;
		ok(0xf890, (uint8_t)opcode, 0, 0);
		uint8_t length = memory.ram[0x2f];
		start(false, 0, 0, 0);
		cpu.p = IIGS_P_M | IIGS_P_X;
		cpu.s = 0x1000;
		cpu.d = 0x1100;
		memset(memory.ram + CODE, 0, 4);
		memory.ram[CODE] = (uint8_t)opcode;
		memory.ram[CODE + 1] = memory.ram[CODE + 2] = opcode == 0x44 || opcode == 0x54 ? 0 : 0x12;
		iigs_cpu_run(&cpu, 1);
		CHECK(cpu.pc == CODE + length + 1u);
		++checked;
	}
	CHECK(checked == 256 - sizeof(others));
	/* The others, from the data sheet */
	static const uint8_t short_ones[] = {0x40, 0x60, 0x6b, 0xcb, 0xdb}, long_ones[] = {0x20, 0x4c, 0x6c, 0x7c, 0x82, 0xdc, 0xfc};
	for (size_t i = 0; i < sizeof(others); ++i) {
		uint8_t length = others[i] == 0x22 || others[i] == 0x5c ? 3 : memchr(long_ones, others[i], sizeof(long_ones)) ? 2 :
			memchr(short_ones, others[i], sizeof(short_ones)) ? 0 : 1;
		ok(0xf890, others[i], 0, 0);
		/* The manual's routine works on bytes; an instruction of one byte has 0 there. */
		CHECK(memory.ram[0x2f] == length);
	}
}

/* Other things that happen while an entry waits for a key */
static void interrupted(void)
{
	/* A heartbeat task runs, and the line goes on. */
	const uint8_t task[] = {0, 0, 0, 0, 1, 0, 0x5a, 0xa5, 0xe6, 0x72, 0x6b}; /* link, count, signature; INC $72, RTL */
	const uint8_t set_heartbeat[] = {0xf4, 0, 0, 0xf4, 0, 9, 0xa2, 3, 0x12, 0x22, 0, 0, 0xe1, 0xf4, 2, 0, 0xa2, 3, 0x23, 0x22, 0, 0, 0xe1, 0xdb};
	memcpy(memory.ram + HOOK, task, sizeof(task));
	start(false, 0, 0, 0);
	cpu.d = 0;
	CHECK(run(set_heartbeat, sizeof(set_heartbeat)) == IIGS_STOP_STP && !(cpu.p & IIGS_P_C));
	memory.ram[0x72] = 0;
	window(0, 40, 0, 24, 0, 0);
	memory.ram[0x33] = 0xbe;
	waiting(0xfd6a, 0);
	supply(0xc1, false);
	++ticks;
	iigs_hardware_key(&hardware, 0xc2);
	CHECK(iigs_tools_poll(&dispatch, &cpu) && dispatch.guest_depth == 1);
	CHECK(iigs_cpu_run(&cpu, 1000) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
	CHECK(memory.ram[0x72] == 1 && !dispatch.guest_depth);
	supply(0x8d, true);
	CHECK(cpu.x == 2 && !memcmp(memory.ram + 0x200, (uint8_t[]){0xc1, 0xc2, 0x8d}, 3) && memory.ram[0x400] == 0xbe);
	const uint8_t clear_heartbeat[] = {0xa2, 3, 0x14, 0x22, 0, 0, 0xe1, 0xdb};
	start(false, 0, 0, 0);
	CHECK(run(clear_heartbeat, sizeof(clear_heartbeat)) == IIGS_STOP_STP);

	/* A program leaves GETLN from its own input routine 40 times and starts again: each new line is empty, and nothing piles up. */
	static const uint8_t leaves[] = {0xa9, 0x8d, 0xe6, 0x72, 0xa6, 0x72, 0xe0, 41, 0xf0, 7, 0x68, 0x68, 0x68, 0x68, 0x4c, 0, 8, 0x60};
	memcpy(memory.ram + HOOK, leaves, sizeof(leaves));
	iigs_write(memory.ram + FW_INPUT, 2, HOOK);
	memory.ram[0x72] = 0;
	window(0, 40, 0, 24, 0, 0);
	ok(0xfd6a, 0, 0, 0);
	CHECK(!cpu.x && memory.ram[0x200] == 0x8d && memory.ram[0x72] == 41 && !dispatch.guest_depth);
	iigs_write(memory.ram + FW_INPUT, 2, FW_KEY_IN);
}

/* Toolbox Reference 2, Text Tool Set: a BASIC or Pascal device in slot 3 is the screen and the keyboard. */
static void text_tools(void)
{
	static const uint8_t begin[] = {
		0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 3, 0, 0xa2, 0x0c, 0x10, 0x22, 0, 0, 0xe1, /* SetOutputDevice */
		0xf4, 1, 0, 0xa2, 0x0c, 0x15, 0x22, 0, 0, 0xe1,                         /* InitTextDev */
		0xf4, 0xc1, 0, 0xa2, 0x0c, 0x18, 0x22, 0, 0, 0xe1,                      /* WriteChar */
		0xf4, 0x8d, 0, 0xa2, 0x0c, 0x18, 0x22, 0, 0, 0xe1,
		0xf4, 0, 0, 0xf4, 1, 0, 0xa2, 0x0c, 0x22, 0x22, 0, 0, 0xe1, 0xfa, 0xdb, /* ReadChar with an echo */
	};
	uint8_t code[sizeof(begin)];
	memcpy(code, begin, sizeof(code));
	for (unsigned pascal = 0; pascal < 2; ++pascal) {
		code[1] = (uint8_t)pascal;
		memory.ram[0x24] = memory.ram[0x25] = 0;
		memory.ram[0x32] = 0xff;
		start(false, 0, 0, 0);
		CHECK(run(code, sizeof(code)) == IIGS_STOP_TRAP && dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT);
		/* The Pascal device only goes back to the first column, where the cursor then hides the letter. */
		CHECK((memory.ram[0x10400] == 0xc1) == !pascal);
		position(0, pascal ? 0 : 1);
		supply(0xe7, true);
		CHECK(cpu.x == 0xe7 && !dispatch.result.error && !cpu.e && cpu.s == 0x1ff);
		position(1, pascal ? 0 : 1);
	}
	/* The status call answers for the Pascal device; there is nothing in the other slots. */
	const uint8_t status[] = {0xf4, 1, 0, 0xf4, 0, 0, 0xa2, 0x0c, 0x17, 0x22, 0, 0, 0xe1, 0xdb};
	start(false, 0, 0, 0);
	CHECK(run(status, sizeof(status)) == IIGS_STOP_STP && !cpu.a);
	code[7] = 1;
	code[26] = 0xdb;
	start(false, 0, 0, 0);
	CHECK(run(code, 27) == IIGS_STOP_STP && cpu.a == 0x0c01 && cpu.p & IIGS_P_C);
}

/* FWEntry, and the vectors as SetVector and GetVector have them */
static void misc_tools(void)
{
	static const uint8_t fwentry[] = {
		0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0,
		0xf4, 0xab, 0x12, 0xf4, 0xcd, 0x34, 0xf4, 0xef, 0x56, 0xf4, 0x80, 0xfe, 0xa2, 3, 0x24, 0x22, 0, 0, 0xe1, 0xdb, /* SETINV */
	};
	start(false, 0, 0, 0);
	cpu.s = 0x1fff;
	cpu.d = 0x1100;
	CHECK(run(fwentry, sizeof(fwentry)) == IIGS_STOP_STP && !cpu.a && cpu.s == 0x1fff - 8 && cpu.d == 0x1100 && !cpu.e);
	/* Page 14-17: the status in a high byte, then A, X and Y */
	const uint8_t *result = memory.ram + 0x1ff8;
	CHECK(iigs_read(result, 2) == 0x3f && iigs_read(result + 2, 2) == 0xcd && iigs_read(result + 4, 2) == 0xab && !result[6]);
	CHECK((result[7] & 0x30) == 0x30 && memory.ram[0x32] == 0x3f);
	memory.ram[0x32] = 0xff;

	/* A program puts its own routine before the dispatcher and goes on to the old one, which GetVector has given it. */
	static const uint8_t set_vector[] = {
		0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 0, 0xa2, 3, 0x11, 0x22, 0, 0, 0xe1, /* GetVector */
		0x68, 0x85, 0x71, 0x68, 0x85, 0x73,
		0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 0, 9, 0xa2, 3, 0x10, 0x22, 0, 0, 0xe1, /* SetVector */
		0xf4, 0, 0, 0xa2, 3, 6, 0x22, 0, 0, 0xe1, 0x68, 0xdb,                /* MTStatus */
	};
	static const uint8_t before[] = {0xe6, 0x75, 0xdc, 0x71, 0}; /* INC $75, JML [$0071] */
	memcpy(memory.ram + HOOK, before, sizeof(before));
	memory.ram[0x75] = 0;
	start(false, 0, 0, 0);
	CHECK(run(set_vector, sizeof(set_vector)) == IIGS_STOP_STP && memory.ram[0x75] == 1 && cpu.s == 0x1ff);
	CHECK(memory.ram[0xe10000] == 0x5c && iigs_read(memory.ram + 0xe10001, 3) == HOOK);
	iigs_firmware_reset_vectors(&memory);
	CHECK(iigs_firmware_vector(&memory, 0xe10000) == iigs_read(memory.ram + 0x71, 3));
	/* GS/OS Reference, table 2-1: no operating system */
	CHECK(memory.ram[0xe100bc] == 0xff && !memory.ram[0xe100bd] && !memory.ram[0xe100be] && !memory.ram[0xe100bf]);
}

/* Each entry of the ROM that the tests before have not used is one that is not served. */
static void rest(void)
{
	const struct iigs_firmware_entry *entry;
	for (size_t i = 0; (entry = iigs_firmware_entry(i)); ++i) {
		const struct iigs_firmware_entry *next = iigs_firmware_entry(i + 1);
		CHECK(!next || next->address > entry->address);
		if (entry->address > UINT16_MAX || (covered[entry->address] && entry->address != 0xf8d0 && entry->address != 0xff65))
			continue;
		bool stopped = call((uint16_t)entry->address, 0, 0, 0) == IIGS_STOP_TRAP &&
			(dispatch.result.stop == IIGS_DISPATCH_MISSING || dispatch.result.stop == IIGS_DISPATCH_FIRMWARE);
		if (!stopped)
			fprintf(stderr, "no test for %04X %s\n", (unsigned)entry->address, entry->name);
		CHECK(stopped);
	}
}

int main(int argc, char **argv)
{
	CHECK(argc == 2 && iigs_memory_init(&memory));
	hardware.speaker = bell;
	iigs_hardware_install(&hardware, &memory, &cpu);
	start(true, 0, 0, 0);
	iigs_dispatch_install(&dispatch, &cpu);
	dispatch.mm = iigs_mm_create(&memory);
	dispatch.tools = iigs_tools_create((struct iigs_tools_host){.ticks = clock_ticks}, NULL);
	CHECK(dispatch.mm && dispatch.tools);
	if (!strcmp(argv[1], "random")) {
		random_entries();
	} else {
		CHECK(!strcmp(argv[1], "entries"));
		screen();
		output();
		graphics();
		utility();
		lengths();
		input();
		routing();
		overlay();
		interrupted();
		wide_screen();
		wide_controls();
		wide_escapes();
		wide_routing();
		text_tools();
		misc_tools();
		rest();
	}
	iigs_tools_destroy(dispatch.tools);
	iigs_mm_destroy(dispatch.mm);
	iigs_memory_free(&memory);
	return 0;
}
