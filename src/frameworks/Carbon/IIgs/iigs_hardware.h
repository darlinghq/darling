// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The registers at $C0xx that programs for GS/OS use themselves, and the shadowing of the banks $00 and $01 into $E0 and $E1. Nothing
// here knows a window system: the embedder gives the keys and buttons and is told what it has to show.
#ifndef IIGS_HARDWARE_H
#define IIGS_HARDWARE_H

#include "iigs_doc.h"
#include "iigs_machine.h"

enum { IIGS_KEY_SHIFT = 0x01, IIGS_KEY_CONTROL = 0x02, IIGS_KEY_CAPS = 0x04, IIGS_KEY_REPEAT = 0x08, IIGS_KEY_PAD = 0x10,
	IIGS_KEY_OPTION = 0x40, IIGS_KEY_COMMAND = 0x80 }; /* the bits of $C025 */
enum { IIGS_PADDLE_STEP = 11 }; /* microseconds. GUESS: see iigs_hardware.c */
enum { IIGS_DISK_SECONDS = 30 }; /* GUESS: see iigs_hardware.c */
enum { IIGS_CYCLES_FAST = 2800000, IIGS_CYCLES_SLOW = 1024000 }; /* in a second */

struct iigs_hardware {
	struct iigs_memory *memory;
	const struct iigs_cpu *cpu;  /* whose cycles are the time of the video counters */
	void *context;
	/* The program looks for a key and has taken the last one: the embedder may call iigs_hardware_key now. */
	void (*want_key)(void *context);
	void (*speaker)(void *context);
	/* A register that nothing here answers, once for each. A read gives 0. */
	void (*unserved)(void *context, uint32_t address, bool write);
	/* The program looks for a disk in the drive and does nothing else: told each time that it has gone on for IIGS_DISK_SECONDS. The drive
	   is there and empty, so a program that only tries it goes on by itself. address is the register that it used last. */
	void (*disk)(void *context, uint32_t address, bool write);

	uint8_t key, modifiers;
	bool key_down, button;
	int mouse_x, mouse_y;        /* the way that the program has not read yet */
	bool mouse_full, mouse_second, mouse_button;
	/* The keys that stand for a joystick: -1, 0 or 1 across and down, and the key beside Command for its first button */
	int stick_x, stick_y;
	bool stick_button, paddles_used;
	uint64_t paddles_started;    /* the time of the last $C070, in cycles */
	/* A game controller of the host: the positions of the four paddles, 128 in the middle, and three buttons */
	struct iigs_pad {
		bool attached, second;   /* second: it has a second stick, on paddles 2 and 3, and the third button */
		uint8_t paddle[4], buttons;
	} pad;
	uint8_t new_video, shadow, speed, border, text_color, language, monochrome, dma_bank;
	bool text, mixed, page2, hires, column80, store80, alternate_charset;
	bool aux_read, aux_write, aux_zero; /* where bank $00 leads to */
	bool internal_rom, slot3_rom; /* instead of the ROM of a card, and that of a card in slot 3: only remembered */
	bool lc_ram, lc_bank2, lc_prewrite, lc_write; /* the language card */
	bool scan_enabled, scan_line, scan_served; /* interrupts of a line: on, one is waiting for its routine, and the routine runs */
	uint64_t scan_seen;                        /* the last line that the beam has come to, of all since the start */
	struct iigs_doc doc;
	/* The disk port: the drive is on, the switches Q6 and Q7, the registers at $C031 and of the mode, and the noise of the empty drive */
	bool drive, disk_q6, disk_q7;
	uint8_t disk_interface, disk_mode, disk_noise;
	uint64_t disk_byte, disk_first, disk_last; /* times in cycles: of the last byte, and since when and until when the program looks */
	bool reported[256];
};

/* Maps the registers and the shadowed pages. Call it before iigs_dispatch_install; the state is that after a start of the machine. */
void iigs_hardware_install(struct iigs_hardware *hardware, struct iigs_memory *memory, const struct iigs_cpu *cpu);
void iigs_hardware_key(struct iigs_hardware *hardware, uint8_t character);
/* The mouse has moved by so much, or its button is in another state than before. */
void iigs_hardware_mouse(struct iigs_hardware *hardware, int x, int y, bool down);
/* The joystick on paddles 0 and 1: left and up are negative. The button counts only while the program uses the paddles. */
void iigs_hardware_stick(struct iigs_hardware *hardware, int x, int y, bool button);
/* The controller has this state now; attached is false without one. The joystick that the keys stand for stays as it is. */
void iigs_hardware_pad(struct iigs_hardware *hardware, const struct iigs_pad *pad);
/* The state register at $C068. With the auxiliary memory in the place of main memory, bank $00 is not what native code finds in it. */
uint8_t iigs_hardware_state(const struct iigs_hardware *hardware);
void iigs_hardware_set_state(struct iigs_hardware *hardware, uint8_t state);
enum { IIGS_STATE_AUXILIARY = 0xb0 }; /* in the state register: reads, writes, or the direct page and the stack, in auxiliary memory */
/* See whether the beam has come to a line that asks for an interrupt (scan_line), and how many cycles it is from the next line. */
uint64_t iigs_hardware_scan(struct iigs_hardware *hardware);
uint32_t iigs_hardware_speed(const struct iigs_hardware *hardware);
static inline bool iigs_hardware_super_hires(const struct iigs_hardware *hardware)
{
	return hardware->new_video & 0x80;
}

#endif
