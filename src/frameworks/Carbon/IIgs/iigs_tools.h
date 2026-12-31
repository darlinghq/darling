// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The state of the Tool Locator and of the Miscellaneous Tool Set, and what they need from the program that runs the machine
#ifndef IIGS_TOOLS_H
#define IIGS_TOOLS_H

#include "iigs_dispatch.h"

struct iigs_clock_time {
	uint16_t year;
	uint8_t month, day, hour, minute, second, weekday; /* from 1, but the hour, minute and second from 0; Sunday is 1 */
};

struct iigs_mount_prompt {
	bool text;                /* on the text screen, which has no place for it */
	int16_t x, y;
	uint8_t strings[4][256];  /* Pascal strings: two lines, then the names of the two buttons */
};

/* What the Text Tool Set can ask of a device. The order is that of the entry points of a driver in memory. */
enum iigs_text_action { IIGS_TEXT_INIT, IIGS_TEXT_READ, IIGS_TEXT_WRITE, IIGS_TEXT_STATUS, IIGS_TEXT_CONTROL };
#define IIGS_TEXT_WAIT 0xffffu /* no error of the Text Tool Set: there is nothing to read yet */

/* What the machine is part of. Each function may be NULL. */
struct iigs_tools_host {
	void *context;
	/* A program has asked for a tool set that is not there. */
	void (*missing_toolset)(void *context, uint16_t number);
	/* Ask the user for a volume; 1 for the first button, 2 for the second */
	uint16_t (*mount_volume)(void *context, const struct iigs_mount_prompt *prompt);
	bool (*read_time)(void *context, struct iigs_clock_time *time);
	bool (*write_time)(void *context, const struct iigs_clock_time *time);
	uint64_t (*ticks)(void *context); /* the vertical blanks since any moment; the number never gets smaller */
	void (*beep)(void *context);
	/* The place of the mouse and its button; false when there is no mouse */
	bool (*mouse)(void *context, uint16_t *x, uint16_t *y, bool *down);
	/* Remember how the display is set and show the text screen, or go back to what a token stands for. */
	bool (*text_state)(void *context, bool restore, uint32_t *token);
	/* Text input and output. stream is 0 for input, 1 for output and 2 for error output; pascal is the kind of the driver, and byte the
	 * character or the control or status code. Returns an error of the Text Tool Set, 0, or IIGS_TEXT_WAIT.
	 */
	uint16_t (*text_device)(void *context, unsigned stream, bool pascal, uint32_t slot, enum iigs_text_action action, uint8_t *byte);
	/* The four last bytes of the battery RAM for its other bytes; without it they stay as they are */
	void (*battery_checksum)(void *context, const uint8_t bytes[252], uint8_t checksum[4]);
};

/* battery is an image of the 256 bytes of battery RAM, or NULL. The state belongs in the dispatcher's tools. */
struct iigs_tools *iigs_tools_create(struct iigs_tools_host host, const uint8_t *battery);
void iigs_tools_destroy(struct iigs_tools *tools);
void iigs_tools_save_battery(const struct iigs_tools *tools, uint8_t battery[256]);

/* Count the vertical blanks that have passed, one for each call, and enter the task that is due, if any. Call it between two runs of the
 * processor. On false the processor cannot go on; the dispatcher's result says why.
 */
bool iigs_tools_poll(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu);

#endif
