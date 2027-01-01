// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The registers as the processor sees them, and the memory that they switch
#include "iigs_hardware.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned failures;
#define CHECK(condition) do { \
	if (!(condition)) { \
		printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		++failures; \
	} \
} while (0)

#define CODE 0x020000u

static struct iigs_memory memory;
static struct iigs_cpu cpu;
static struct iigs_hardware hardware;
static unsigned wanted, clicked, unserved;
static uint32_t unserved_address;
static unsigned disk_told;
static uint32_t disk_address;

static void want_key(void *context)
{
	(void)context;
	++wanted;
}

static void speaker(void *context)
{
	(void)context;
	++clicked;
}

static void no_register(void *context, uint32_t address, bool write)
{
	(void)context;
	(void)write;
	++unserved;
	unserved_address = address;
}

static void no_disk(void *context, uint32_t address, bool write)
{
	(void)context;
	(void)write;
	++disk_told;
	disk_address = address;
}

/* Runs the bytes in native mode with 8-bit registers, to an STP */
static uint8_t run(const uint8_t *code, size_t size)
{
	memcpy(memory.ram + CODE, code, size);
	memory.ram[CODE + size] = 0xdb;
	cpu.pbr = CODE >> 16;
	cpu.pc = (uint16_t)CODE;
	cpu.e = false;
	cpu.s = 0x1fff;
	cpu.p = IIGS_P_M | IIGS_P_X | IIGS_P_I;
	cpu.fault_address = 0;                       /* the last STP */
	CHECK(iigs_cpu_run(&cpu, 1000) == IIGS_STOP_STP);
	return (uint8_t)cpu.a;
}

static uint8_t load(uint32_t address)
{
	return run((const uint8_t[]){0xaf, (uint8_t)address, (uint8_t)(address >> 8), (uint8_t)(address >> 16)}, 4);
}

static void store(uint32_t address, uint8_t value)
{
	run((const uint8_t[]){0xa9, value, 0x8f, (uint8_t)address, (uint8_t)(address >> 8), (uint8_t)(address >> 16)}, 6);
}

static void keyboard(void)
{
	wanted = 0;
	CHECK(!(load(0xe0c000) & 0x80) && wanted == 1);
	hardware.key_down = true;
	hardware.modifiers = IIGS_KEY_COMMAND | IIGS_KEY_SHIFT;
	iigs_hardware_key(&hardware, 'a');
	CHECK(load(0xe0c000) == ('a' | 0x80) && load(0x00c000) == ('a' | 0x80) && wanted == 1);
	CHECK(load(0xe1c025) == 0x81 && load(0xe0c061) == 0x80 && load(0xe0c062) == 0);
	CHECK(load(0xe0c010) == ('a' | 0x80));      /* a key is down; the strobe goes */
	CHECK(load(0xe0c000) == 'a');
	iigs_hardware_key(&hardware, 'b');
	store(0xe0c010, 0);
	CHECK(load(0xe0c000) == 'b');
	hardware.key_down = false;
	CHECK(load(0xe0c010) == 'b');
	hardware.modifiers = 0;
	hardware.button = true;
	CHECK(load(0xe0c061) == 0x80);
}

/* What a program does that counts how long the timer of a paddle runs: the microseconds from $C070 to the end of bit 7 */
static unsigned time_of(unsigned paddle)
{
	const uint8_t code[] = {
		0xc2, 0x10,                              /* REP #$10 */
		0xa2, 0x00, 0x00,                        /* LDX #0 */
		0xaf, 0x70, 0xc0, 0xe0,                  /* LDA $E0C070 */
		0xaf, (uint8_t)(0x64 + paddle), 0xc0, 0xe0,
		0x10, 0x06,                              /* BPL to the end */
		0xe8,                                    /* INX */
		0xe0, 0x00, 0x20,                        /* CPX #$2000 */
		0xd0, 0xf4,                              /* BNE to the read */
	};
	memcpy(memory.ram + CODE, code, sizeof(code));
	memory.ram[CODE + sizeof(code)] = 0xdb;
	cpu.pbr = CODE >> 16;
	cpu.pc = (uint16_t)CODE;
	cpu.e = false;
	cpu.p = IIGS_P_M | IIGS_P_X | IIGS_P_I;
	cpu.fault_address = 0;
	uint64_t before = cpu.cycles;
	CHECK(iigs_cpu_run(&cpu, 1000000) == IIGS_STOP_STP);
	return cpu.x == 0x2000 ? UINT32_MAX : (unsigned)((cpu.cycles - before) * 1000000 / iigs_hardware_speed(&hardware));
}

static bool about(unsigned time, unsigned wanted_time)
{
	return time >= wanted_time && time < wanted_time + 40;  /* the rest of the loop and the frame around it */
}

static void joystick(void)
{
	uint8_t speed = hardware.speed;
	hardware.modifiers = 0;
	hardware.button = false;
	/* A program that never asks for the paddles: the plain key is a key, and nothing else shows it. */
	hardware.key_down = true;
	iigs_hardware_key(&hardware, ' ');
	iigs_hardware_stick(&hardware, 1, -1, true);
	CHECK(load(0xe0c000) == (' ' | 0x80) && load(0xe0c025) == 0);
	for (unsigned number = 0x60; number < 0x66; ++number)
		CHECK(load(0xe0c000 | number) == 0);
	CHECK(load(0xe0c000) == (' ' | 0x80) && load(0xe0c010) == (' ' | 0x80) && load(0xe0c000) == ' ');
	for (unsigned fast = 0; fast < 2; ++fast) {
		hardware.speed = fast ? 0x80 : 0;
		iigs_hardware_stick(&hardware, 0, 0, false);
		CHECK(about(time_of(0), 128 * 11) && about(time_of(1), 128 * 11));
		CHECK(time_of(2) == UINT32_MAX && time_of(3) == UINT32_MAX);
		iigs_hardware_stick(&hardware, -1, 1, false);
		CHECK(about(time_of(0), 0) && about(time_of(1), 255 * 11));
		iigs_hardware_stick(&hardware, 1, -1, false);
		CHECK(about(time_of(0), 255 * 11) && about(time_of(1), 0));
		iigs_hardware_stick(&hardware, 1, 1, false);
		CHECK(about(time_of(0), 255 * 11) && about(time_of(1), 255 * 11));
	}
	/* At the fast speed an access to the paddles takes more than its own cycle, for the slow side of the machine. The registers are
	   read as the processor reads them, without the cycles of an instruction. */
	for (unsigned fast = 0; fast < 2; ++fast) {
		hardware.speed = fast ? 0x80 : 0;
		static const unsigned registers[] = {0x64, 0x67, 0x70};
		for (unsigned i = 0; i < 3; ++i) {
			uint64_t before = cpu.cycles;
			memory.io_read(memory.context, 0xe0c000 | registers[i]);
			CHECK(cpu.cycles == before + (fast ? 3 : 0));
		}
	}
	/* A loop that reads two paddles in turn, as programs have one, counts less than 256 to the end of the way. */
	hardware.speed = 0x80;
	iigs_hardware_stick(&hardware, 1, 1, false);
	memory.io_read(memory.context, 0xe0c070);
	unsigned turns = 0;
	while (turns < 1000 && memory.io_read(memory.context, 0xe0c064) & 0x80) {
		memory.io_read(memory.context, 0xe0c065);
		cpu.cycles += 25; /* the instructions of one turn, without the waits */
		++turns;
	}
	CHECK(turns > 200 && turns < 256);
	/* One access starts all timers, and a write does it as well. */
	cpu.cycles += IIGS_CYCLES_FAST;
	CHECK(load(0xe0c064) == 0 && load(0xe0c065) == 0);
	store(0x00c070, 0);
	CHECK(load(0x00c064) == 0x80 && load(0xe1c065) == 0x80);
	cpu.cycles += 256 * 11 * (IIGS_CYCLES_FAST / 100000) / 10;
	CHECK(load(0xe0c064) == 0 && load(0xe0c065) == 0);
	/* The buttons: Command and Option at any time, the plain key within a second of the last question for a paddle */
	iigs_hardware_stick(&hardware, 0, 0, true);
	CHECK(load(0xe0c061) == 0x80 && load(0xe0c062) == 0 && load(0xe0c063) == 0 && load(0xe0c025) == 0);
	cpu.cycles += IIGS_CYCLES_FAST;
	CHECK(load(0xe0c061) == 0);
	hardware.modifiers = IIGS_KEY_OPTION;
	CHECK(load(0xe0c061) == 0 && load(0xe0c062) == 0x80);
	hardware.modifiers = IIGS_KEY_COMMAND;
	CHECK(load(0xe0c061) == 0x80 && load(0xe0c062) == 0);
	hardware.modifiers = 0;
	load(0xe0c070);
	CHECK(load(0xe0c061) == 0x80);
	iigs_hardware_stick(&hardware, 0, 0, false);
	CHECK(load(0xe0c061) == 0);
	hardware.key_down = false;
	hardware.speed = speed;
}

static void shadow(void)
{
	store(0x012000, 0x11);
	CHECK(memory.ram[0x012000] == 0x11 && memory.ram[0xe12000] == 0);
	store(0x000400, 0x22);
	CHECK(memory.ram[0xe00400] == 0x22);
	store(0xe0c035, 0x36);                       /* the Super Hi-Res buffer is copied now */
	CHECK(load(0xe0c035) == 0x36);
	store(0x012000, 0x33);
	store(0x019fff, 0x44);
	store(0x01a000, 0x55);
	CHECK(memory.ram[0xe12000] == 0x33 && memory.ram[0xe19fff] == 0x44 && memory.ram[0xe1a000] == 0);
	store(0x002000, 0x66);
	CHECK(memory.ram[0xe02000] == 0);
	store(0xe0c035, 0x08);                       /* the old pages, without the Super Hi-Res buffer */
	store(0x002000, 0x77);
	store(0x014000, 0x88);
	store(0x016000, 0x99);
	CHECK(memory.ram[0xe02000] == 0x77 && memory.ram[0xe14000] == 0x88 && memory.ram[0xe16000] == 0);
	store(0xe0c035, 0x4f);                       /* bank 0 and 1 without registers */
	store(0x00c034, 0x12);
	CHECK(memory.ram[0x00c034] == 0x12 && load(0x00c034) == 0x12 && load(0xe0c034) == 0);
	store(0xe0c035, 0x1e);
}

static void video(void)
{
	bool blank = false, lines = false;
	unsigned last = 0x1000, seen = 0;
	store(0xe0c029, 0xc1);
	CHECK(iigs_hardware_super_hires(&hardware) && load(0xe1c029) == 0xc1);
	/* Two pictures of 1/60 s, looked at four times in a line */
	for (uint64_t start = cpu.cycles; cpu.cycles - start < 2 * IIGS_CYCLES_FAST / 60; cpu.cycles += 45) {
		bool outside = load(0xe0c019) & 0x80;
		uint64_t now = cpu.cycles;
		unsigned count = (unsigned)load(0xe0c02e) << 1;
		cpu.cycles = now;
		count |= load(0xe0c02f) >> 7;
		CHECK(count >= 0xfa && count <= 0x1ff);
		blank |= !outside;
		lines |= outside;
		if (count > 0x100 && count < 0x1bf)
			CHECK(outside);
		if (count > 0x1c1)
			CHECK(!outside);
		seen += count != last;
		last = count;
	}
	CHECK(blank && lines && seen > 500 && seen < 530);
	CHECK(iigs_hardware_speed(&hardware) == IIGS_CYCLES_FAST);
	store(0xe0c036, 0);
	CHECK(iigs_hardware_speed(&hardware) == IIGS_CYCLES_SLOW);
	store(0xe0c036, 0x80);
	load(0xe0c050);
	CHECK(load(0xe0c01a) == 0);
	store(0xe0c051, 0);
	CHECK(load(0xe0c01a) == 0x80);
	clicked = 0;
	load(0xe0c030);
	CHECK(clicked == 1);
}

static void mouse(void)
{
	CHECK(load(0xe0c027) == 0 && load(0xe0c024) == 0x80 && load(0xe0c027) == 0);
	/* X and then Y; what does not fit into seven bits comes with the next pair. */
	iigs_hardware_mouse(&hardware, 70, -5, false);
	CHECK(load(0xe0c027) == 0x80 && load(0x00c024) == (0x80 | 63));
	CHECK(load(0xe0c027) == 0x82 && load(0x00c024) == (0x80 | (-5 & 0x7f)));
	CHECK(load(0xe0c027) == 0x80 && load(0x00c024) == (0x80 | 7) && load(0x00c024) == 0x80 && load(0xe0c027) == 0);
	/* The button alone fills the register too, and nothing new does not. */
	iigs_hardware_mouse(&hardware, 0, 0, true);
	CHECK(load(0xe0c027) == 0x80 && load(0xe0c024) == 0x80 && load(0xe0c024) == 0 && load(0xe0c027) == 0);
	iigs_hardware_mouse(&hardware, 0, 0, true);
	CHECK(load(0xe0c027) == 0);
	for (unsigned i = 0; i < 100; ++i)
		iigs_hardware_mouse(&hardware, 32767, -32768, false);
	CHECK(hardware.mouse_x == 1024 && hardware.mouse_y == -1024);
	hardware.mouse_x = hardware.mouse_y = 0;
	hardware.mouse_full = false;
}

/* Hardware Reference, chapter 3: a program puts the auxiliary memory in the place of main memory, one use at a time. */
static void auxiliary(void)
{
	for (unsigned bank = 0; bank < 2; ++bank) {
		memory.ram[bank << 16 | 0x0080] = memory.ram[bank << 16 | 0x0400] = memory.ram[bank << 16 | 0x2000] = (uint8_t)(0x10 + bank);
		memory.ram[bank << 16 | 0xbfff] = memory.ram[bank << 16 | 0x1000] = (uint8_t)(0x10 + bank);
	}
	uint8_t state = load(0xe0c068);
	CHECK(state == 0x0c && load(0x001000) == 0x10);
	store(0xe0c003, 0);
	CHECK(load(0x001000) == 0x11 && load(0x00bfff) == 0x11 && load(0x000080) == 0x10 && load(0xe0c013) == 0x80 && load(0xe0c014) == 0);
	store(0x001000, 0x22);
	CHECK(memory.ram[0x1000] == 0x22 && load(0x001000) == 0x11);
	store(0xe0c002, 0);
	store(0xe0c005, 0);
	CHECK(load(0x001000) == 0x22 && load(0xe0c068) == (state | 0x10));
	/* What goes to bank $01 is copied to bank $E1 as if it had been written there. */
	store(0xe0c035, 0x00);
	store(0x002000, 0x33);
	CHECK(memory.ram[0x2000] == 0x10 && memory.ram[0x012000] == 0x33 && memory.ram[0xe12000] == 0x33);
	/* The stack is in page 1. */
	store(0xe0c068, (uint8_t)(state | 0xb0));
	CHECK(load(0xe0c016) == 0x80 && load(0x000080) == 0x11 && load(0x001000) == 0x11);
	run((const uint8_t[]){0xfb, 0x18, 0xfb, 0xe2, 0x30, 0xa2, 0xf0, 0x9a, 0xa9, 0x44, 0x48}, 11);
	CHECK(memory.ram[0x0100f0] == 0x44);
	store(0xe0c068, state);
	CHECK(load(0x000080) == 0x10 && !(memory.page[0x10] & IIGS_PAGE_IO));
	/* With 80STORE the second page is the auxiliary half of the first, whatever the other switches say. */
	store(0xe0c001, 0);
	load(0xe0c055);
	CHECK(load(0x000400) == 0x11 && load(0x002000) == 0x10);
	load(0xe0c057);
	CHECK(load(0x002000) == 0x33);
	load(0xe0c054);
	CHECK(load(0x000400) == 0x10);
	load(0xe0c056);
	store(0xe0c000, 0);
	store(0xe0c035, 0x1e);
}

static void scan_line(void)
{
	CHECK(load(0xe0c023) == 0);
	hardware.scan_enabled = hardware.scan_line = true;
	CHECK(load(0xe0c023) == 0xa2);
	store(0xe0c032, 0xbf);
	CHECK(load(0xe0c023) == 0xa2);
	store(0xe0c032, 0xdf);
	CHECK(load(0xe0c023) == 0x02);
	store(0xe0c023, 0);
	CHECK(!hardware.scan_enabled && load(0xe0c023) == 0);
	store(0xe0c023, 2);
	CHECK(hardware.scan_enabled && load(0xe0c023) == 2);
	store(0xe0c023, 0);
	hardware.scan_line = true;
	CHECK(load(0xe0c023) == 0x20);
	hardware.scan_line = false;
}

static void others(void)
{
	unserved = 0;
	CHECK(load(0xe0c0d8) == 0 && unserved == 1 && unserved_address == 0xe0c0d8);
	load(0xe0c0d8);
	CHECK(unserved == 1);
	store(0x00c046, 0);
	CHECK(unserved == 2 && unserved_address == 0x00c046);
}

/* Hardware Reference, chapter 7: tables 7-2 to 7-8. There is a drive and no disk in it. */
static void disk_port(void)
{
	enum { MILLISECOND = IIGS_CYCLES_FAST / 1000, SECOND = IIGS_CYCLES_FAST, NOT_YET = 0x80 };
	hardware.speed = 0x80;
	store(0xe0c031, 0xff);
	CHECK(load(0xe0c031) == 0xc0);
	store(0xe0c031, 0);

	/* The mode is written while the drive is off, and the status has it in its low bits. */
	load(0xe0c0e8);
	load(0xe0c0ed);
	store(0xe0c0ef, 0xef);
	CHECK(load(0xe0c0ee) == (0x80 | 0x0f));
	load(0xe0c0e9);
	CHECK(load(0xe0c0ee) == (0x80 | 0x20 | 0x0f));
	store(0xe0c0ef, 0);
	CHECK(load(0xe0c0ee) == (0x80 | 0x20 | 0x0f));
	/* Whoever writes waits for bit 7 of the handshake, and at the end for bit 6. */
	load(0xe0c0ef);
	CHECK((load(0xe0c0ec) & 0xc0) == 0xc0);

	/* Reading: bytes come at their rate, and no mark is among them. */
	load(0xe0c0ee);
	unsigned bytes = 0, kinds = 0;
	bool seen[256] = {false};
	uint64_t start = cpu.cycles;
	while (cpu.cycles - start < 100 * MILLISECOND) {
		cpu.cycles += 10;
		uint8_t byte = load(0xe0c0ec);
		if (!(byte & NOT_YET))
			continue;
		++bytes;
		CHECK(byte != 0xd5);
		kinds += !seen[byte];
		seen[byte] = true;
	}
	CHECK(bytes > 2600 && bytes <= 3125 && kinds > 100);
	CHECK(load(0xe0c0ed) == 0);

	/* A program that looks for a disk for some seconds and then rests, or asks for a key, is let alone. */
	load(0xe0c0ec);
	disk_told = 0;
	for (unsigned i = 0; i < 100 * 100; ++i) {
		cpu.cycles += SECOND / 100;
		if (i % 2500 == 2499)
			cpu.cycles += 2 * SECOND;
		load(0xe0c0ec);
	}
	CHECK(!disk_told);
	for (unsigned i = 0; i < 100 * 100; ++i) {
		cpu.cycles += SECOND / 100;
		if (i % 2500 == 2499)
			load(0xe0c000);
		load(0xe0c0ec);
	}
	CHECK(!disk_told);
	for (unsigned i = 0; i < 65 * 100; ++i) {
		cpu.cycles += SECOND / 100;
		/* Trying again with the drive off for a moment is no rest. */
		if (i % 300 == 0) {
			load(0xe0c0e8);
			load(0xe0c0e9);
		}
		load(0xe0c0ec);
	}
	CHECK(disk_told == 2 && disk_address == 0xe0c0ec);
	/* With the drive off nothing is looked for. */
	disk_told = 0;
	load(0xe0c0e8);
	for (unsigned i = 0; i < 65 * 100; ++i) {
		cpu.cycles += SECOND / 100;
		CHECK(load(0xe0c0ec) == 0);
	}
	CHECK(!disk_told);
}

/* Hardware Reference, chapter 3: figure 3-4 and table 3-1 */
static void language_card(void)
{
	enum { ROM = 0xff0000 };
	memory.ram[ROM | 0xd000] = 0x99;
	memory.ram[ROM | 0xf000] = 0x9a;
	CHECK(load(0x00d000) == 0x99 && load(0x01f000) == 0x9a && load(0xe0c012) == 0 && load(0xe0c011) == 0x80);
	/* The program can write to the memory while it reads the ROM. */
	store(0x00d000, 0x21);
	CHECK(memory.ram[0x00d000] == 0x21 && load(0x00d000) == 0x99);
	load(0xe0c08b);                              /* bank 1, for reading; the first read of two */
	store(0x00d000, 0x22);
	CHECK(memory.ram[0x00c000] == 0x22 && load(0x00d000) == 0x22 && load(0xe0c012) == 0x80 && load(0xe0c011) == 0);
	/* The ROM of the slots stays where it is. */
	memory.ram[ROM | 0xc305] = 0x9b;
	store(0x00c305, 0x22);
	CHECK(load(0x00c305) == 0x9b && load(0x01c305) == 0x9b);
	store(0x00f000, 0x23);
	load(0xe0c080);                              /* bank 2, protected */
	CHECK(load(0x00d000) == 0x21 && load(0x00f000) == 0x23 && load(0xe0c011) == 0x80);
	store(0x00d000, 0x24);
	CHECK(load(0x00d000) == 0x21);
	load(0xe0c083);
	store(0x00d000, 0x24);
	CHECK(load(0x00d000) == 0x21);
	const uint8_t twice[] = {0xaf, 0x83, 0xc0, 0xe0, 0xaf, 0x83, 0xc0, 0xe0};
	run(twice, sizeof(twice));
	store(0x00d000, 0x24);
	CHECK(load(0x00d000) == 0x24);
	/* Bank $01 has a card of its own, which the switch for the direct page brings into bank $00. */
	store(0x01e000, 0x25);
	CHECK(memory.ram[0x01e000] == 0x25 && load(0x00e000) == 0);
	uint8_t state = load(0xe0c068);
	CHECK(state == 0x04);
	store(0xe0c009, 0);
	CHECK(load(0x00e000) == 0x25);
	store(0xe0c068, (uint8_t)(state | 0x08));
	CHECK(load(0x00e000) == memory.ram[ROM | 0xe000] && load(0xe0c016) == 0 && load(0xe0c012) == 0);
	/* Without the registers the banks are memory in one piece. */
	store(0xe0c035, 0x5e);
	CHECK(load(0x00c000) == 0x22 && load(0x00d000) == 0x24);
	store(0xe0c035, 0x1e);
	CHECK(load(0x00d000) == 0x99);
}

int main(void)
{
	if (!iigs_memory_init(&memory))
		return 1;
	iigs_cpu_reset(&cpu, &memory);
	memory.page[0xff00] |= IIGS_PAGE_TRAP;        /* the pages of the ROM, as the firmware has them */
	hardware = (struct iigs_hardware){.want_key = want_key, .speaker = speaker, .unserved = no_register, .disk = no_disk};
	iigs_hardware_install(&hardware, &memory, &cpu);
	keyboard();
	joystick();
	shadow();
	video();
	mouse();
	auxiliary();
	scan_line();
	others();
	disk_port();
	language_card();
	iigs_memory_free(&memory);
	printf("%u failures\n", failures);
	return failures != 0;
}
