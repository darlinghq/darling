// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The entry points of the firmware (IIGS Firmware Reference, chapter 4 and appendices C and D): the Monitor's routines for the text
// screen, the keyboard and the low-resolution screen, and the vectors in bank $E1. There is no ROM. The pages where it would be trap, and
// native code does what the manual says of the entry; an address that is no documented entry stops the program.
#ifndef IIGS_FIRMWARE_H
#define IIGS_FIRMWARE_H

#include "iigs_tools_internal.h"

/* GUESS: where a routine that was entered as by JSR returns to. The address is ours, between the vectors of the processor in the last
 * page of bank $00; the manuals name none for this. */
#define IIGS_FIRMWARE_RETURN 0x00fff0u

/* Bytes in page zero (Firmware Reference, chapter 4 and appendix C) */
enum {
	FW_WINDOW_LEFT = 0x20, FW_WINDOW_WIDTH, FW_WINDOW_TOP, FW_WINDOW_BOTTOM, FW_COLUMN, FW_ROW, FW_GRAPHICS_BASE,
	FW_BASE = 0x28, FW_LINE_END = 0x2c, FW_COLUMN_END, FW_MASK, FW_LENGTH, FW_COLOR, FW_MONITOR_MODE, FW_INVERSE, FW_PROMPT,
	FW_OUTPUT = 0x36, FW_INPUT = 0x38, FW_PROGRAM = 0x3a, FW_A1 = 0x3c, FW_A2 = 0x3e, FW_A4 = 0x42, FW_REGISTERS = 0x45, FW_RANDOM = 0x4e,
};
enum { FW_LINE_BUFFER = 0x200 };

/* GUESS: chapters 5 and 10 give a slot's entries for BASIC as $Cn00, $Cn05 and $Cn07, of slots 1, 2 and 4. The names BASICIN and BASICOUT
 * of chapter 4 are taken to be the same two in slot 3, which has the 80-column firmware. */
enum { FW_VIDEO_START = 0xc300, FW_BASIC_IN = 0xc305, FW_BASIC_OUT = 0xc307, FW_CHARACTER_OUT = 0xfdf0, FW_KEY_IN = 0xfd1b };

enum iigs_firmware_done {
	FW_DONE,      /* go back to the caller */
	FW_SUSPENDED, /* a routine of the guest runs first */
	FW_WAIT,      /* for a key; the entry is then used again, with resumed set */
	FW_FAILED,    /* the entry cannot do what its registers and memory ask for */
	FW_MISSING,   /* the entry is not served */
	FW_GONE,      /* the program gives the machine back: to the Monitor, to BASIC, or for a restart */
};
typedef enum iigs_firmware_done iigs_firmware_handler(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed);
iigs_firmware_handler iigs_firmware_screen, iigs_firmware_graphics, iigs_firmware_input;

struct iigs_firmware_entry {
	uint32_t address;
	const char *name;
	iigs_firmware_handler *handler;
};
/* Every entry in turn, or NULL past the last one. They are in the order of their addresses. */
const struct iigs_firmware_entry *iigs_firmware_entry(size_t index);

/* Make the pages of the ROM trap, and fill in the vectors in bank $E1 and what the firmware keeps in page zero, unless that is done. */
void iigs_firmware_install(struct iigs_dispatch *dispatch, struct iigs_memory *memory);
/* The vectors as after a start of the machine */
void iigs_firmware_reset_vectors(struct iigs_memory *memory);
/* The processor is at an address that belongs to the firmware: do what the entry does. */
bool iigs_firmware_owns(uint32_t address);
bool iigs_firmware_trap(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu);

/* A vector in bank $E1 is a JML that a program may change. iigs_firmware_vector gives the address in it. iigs_firmware_patched tells
 * whether that is a routine of the program. The usual address of a vector is in a page of ours, where a program that has replaced the
 * vector can still jump to; iigs_firmware_saved is the vector which such an address stands for, or the address itself. */
uint32_t iigs_firmware_vector(const struct iigs_memory *memory, uint32_t vector);
void iigs_firmware_set_vector(struct iigs_memory *memory, uint32_t vector, uint32_t target); /* target 0: the usual address */
bool iigs_firmware_patched(const struct iigs_memory *memory, uint32_t vector, uint32_t *target);
uint32_t iigs_firmware_saved(uint32_t address);
#define IIGS_VECTOR_SCAN 0xe10028u
#define IIGS_VECTOR_BLANK 0xe10030u
#define IIGS_VECTOR_BELL 0xe1006cu

/* Memory as the processor sees it, with registers and shadowing. A place that is not there reads as 0. */
uint8_t iigs_firmware_get(struct iigs_cpu *cpu, uint32_t address);
void iigs_firmware_put(struct iigs_cpu *cpu, uint32_t address, uint8_t value);
uint16_t iigs_firmware_word(struct iigs_cpu *cpu, uint16_t address);
void iigs_firmware_put_word(struct iigs_cpu *cpu, uint16_t address, uint16_t value);
/* A register in $C0xx, or 0 when the machine has no registers */
uint8_t iigs_firmware_switch(struct iigs_cpu *cpu, uint16_t address);
void iigs_firmware_set_switch(struct iigs_cpu *cpu, uint16_t address);
void iigs_firmware_a(struct iigs_cpu *cpu, uint8_t value); /* the low byte only */

/* Go on in a routine in bank $00 that returns with RTS, with a in the accumulator. */
bool iigs_firmware_call(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t target, uint8_t a, iigs_handler resume, uint32_t token);
/* What a handler has come to: leave the entry, or let the dispatcher stop. */
bool iigs_firmware_finish(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, enum iigs_firmware_done done);
/* Print a character through the output link. False if that is a routine which has to be called. */
bool iigs_firmware_print(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t character);
/* The user's sound, or the routine that the program has for it. y: leave 0 in Y, as the entries BELL1 to BELL2 do */
enum iigs_firmware_done iigs_firmware_bell(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool y);
/* INCBUSYFLG (more) and DECBUSYFLG, of the Scheduler */
enum iigs_firmware_done iigs_scheduler_flag(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool more);
/* Wait for a key if wanted, or if the user has typed Control-S. */
enum iigs_firmware_done iigs_firmware_pause(struct iigs_cpu *cpu, bool resumed, bool wanted);
bool iigs_firmware_key(struct iigs_cpu *cpu, uint8_t *key);

/* The place of the cursor in the text page: by the base address in page zero, as the Monitor's routines have it, and by the row */
uint32_t iigs_firmware_cell(struct iigs_cpu *cpu);
uint32_t iigs_firmware_row_cell(struct iigs_cpu *cpu);
void iigs_firmware_character(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t character, bool mask);
void iigs_firmware_clear_line(struct iigs_cpu *cpu);
void iigs_firmware_video_mode(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool enhanced, bool wide);
uint8_t iigs_firmware_inverse(const struct iigs_dispatch *dispatch, uint8_t character);

#endif
