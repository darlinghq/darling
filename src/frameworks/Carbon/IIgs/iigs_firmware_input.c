// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The firmware's routines that read the keyboard (IIGS Firmware Reference, chapter 4 and appendix C)

#include "iigs_firmware.h"

enum { AGAIN = FW_GONE + 1 }; /* the key is used up and the entry wants another */

static bool is_line(uint16_t address)
{
	return address >= 0xfd67 && address <= 0xfd6f;
}

bool iigs_firmware_key(struct iigs_cpu *cpu, uint8_t *key)
{
	*key = iigs_firmware_switch(cpu, 0xc000);
	if (!(*key & 0x80))
		return false;
	iigs_firmware_set_switch(cpu, 0xc010);
	return true;
}

static bool cursor_at(const struct iigs_firmware_state *state, struct iigs_cpu *cpu, uint32_t cell)
{
	return state->cursor_shown && state->cursor_cell == cell && iigs_firmware_get(cpu, cell) == state->shown_cursor;
}

static void hide_cursor(struct iigs_firmware_state *state, struct iigs_cpu *cpu)
{
	/* The program's own input routine can have removed it (Technical Note 65). */
	if (cursor_at(state, cpu, state->cursor_cell))
		iigs_firmware_put(cpu, state->cursor_cell, state->under_cursor);
	state->cursor_shown = false;
}

static void show_cursor(struct iigs_firmware_state *state, struct iigs_cpu *cpu, uint32_t cell, uint8_t cursor)
{
	if (!cursor_at(state, cpu, cell)) {
		hide_cursor(state, cpu);
		state->under_cursor = iigs_firmware_get(cpu, cell);
	}
	state->cursor_shown = true;
	state->cursor_cell = cell;
	state->shown_cursor = cursor;
	iigs_firmware_put(cpu, cell, cursor);
}

/* Table 4-1. False if the key is no part of an escape code: it then is the program's.
 * GUESS: at the edges of the window the cursor moves as with the Monitor's routines for each direction.
 */
static bool escape(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t key)
{
	enum { NONE, FIRST, MOVING }; /* after Escape, and after one of the moves that stay in the mode, which only the arrow keys do then */
	enum { RIGHT = 0xfbf4, LEFT = 0xfc10, DOWN = 0xfc66, UP = 0xfc1a };
	struct iigs_firmware_state *state = &dispatch->firmware;
	uint16_t move = 0;
	uint8_t mode = state->escape;
	key &= 0x7f;
	state->escape = key == 0x1b ? FIRST : NONE;
	if (key == 0x1b)
		return true;
	if (mode == NONE)
		return false;
	switch (key) {
	case 0x08: move = LEFT; break;
	case 0x0a: move = DOWN; break;
	case 0x0b: move = UP; break;
	case 0x15: move = RIGHT; break;
	}
	if (!move && mode == MOVING)
		return false;
	if (key >= 'a' && key <= 'z')
		key = (uint8_t)(key - 'a' + 'A');
	switch (key) {
	case 'I': move = UP; break;
	case 'J': move = LEFT; break;
	case 'K': move = RIGHT; break;
	case 'M': move = DOWN; break;
	}
	if (move) {
		state->escape = MOVING;
		iigs_firmware_screen(dispatch, cpu, move, false);
		return true;
	}
	switch (key) {
	case 'A': iigs_firmware_screen(dispatch, cpu, RIGHT, false); break;
	case 'B': iigs_firmware_screen(dispatch, cpu, LEFT, false); break;
	case 'C': iigs_firmware_screen(dispatch, cpu, DOWN, false); break;
	case 'D': iigs_firmware_screen(dispatch, cpu, UP, false); break;
	case '@': iigs_firmware_screen(dispatch, cpu, 0xfc58, false); break;
	case 'E': iigs_firmware_clear_line(cpu); break;
	case 'F': iigs_firmware_screen(dispatch, cpu, 0xfc42, false); break;
	case '4':
		if (state->enhanced)
			iigs_firmware_video_mode(dispatch, cpu, true, false);
		break;
	case '8': iigs_firmware_video_mode(dispatch, cpu, true, true); break;
	case 0x04: state->controls_off = true; break;
	case 0x05: state->controls_off = false; break;
	case 0x11:
		if (state->enhanced)
			iigs_firmware_video_mode(dispatch, cpu, false, false);
		break;
	default: return false;
	}
	return true;
}

static uint32_t cursor_cell(const struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	return dispatch->firmware.enhanced ? iigs_firmware_row_cell(cpu) : iigs_firmware_cell(cpu);
}

/* BASICIN: an inverse blank as the cursor, or an inverse plus sign after Escape */
static enum iigs_firmware_done basic_in(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	uint8_t key;
	do {
		if (!state->cursor_off)
			show_cursor(state, cpu, iigs_firmware_row_cell(cpu),
				iigs_firmware_inverse(dispatch, state->escape ? '+' : state->own_cursor ? state->cursor : ' '));
		if (!iigs_firmware_key(cpu, &key))
			return FW_WAIT;
		hide_cursor(state, cpu);
	} while (escape(dispatch, cpu, key));
	iigs_firmware_a(cpu, key);
	return FW_DONE;
}

static void echo(struct iigs_firmware_state *state, uint8_t character)
{
	state->line.echo[state->line.echo_count++] = character;
}

/* A key of the line that GETLN reads. Nothing is waiting in echo, which has room for all that one key prints. */
static void edit_line(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t key)
{
	enum { CURSOR = 0x9e, RETYPE = 0x95, RETURN = 0x8d, BACKSPACE = 0x88, DELETE = 0xff, CANCEL = 0x98, BELL = 0x87, BACKSLASH = 0xdc };
	enum { LONGEST = 255, BELLS_AFTER = 248 };
	struct iigs_firmware_state *state = &dispatch->firmware;
	unsigned count = state->line.count;
	/* Technical Note 65: a new cursor can be typed. Neither of the two characters is a part of the line. */
	if (state->line.cursor_follows || (key == CURSOR && !state->controls_off)) {
		state->line.cursor_follows = !state->line.cursor_follows;
		echo(state, key);
		return;
	}
	if (key == RETURN) {
		iigs_firmware_put(cpu, FW_LINE_BUFFER + count, key);
		state->line.finished = true;
		iigs_firmware_clear_line(cpu);
		echo(state, key);
		return;
	}
	if (count >= BELLS_AFTER)
		echo(state, BELL);
	bool back = key == BACKSPACE || key == DELETE;
	if (back && count) {
		--state->line.count;
		echo(state, BACKSPACE);
	} else if (back || key == CANCEL || count == LONGEST) {
		if (!back)
			echo(state, BACKSLASH);
		echo(state, RETURN);
		echo(state, iigs_firmware_get(cpu, FW_PROMPT));
		state->line.count = 0;
	} else {
		if (key == RETYPE) /* the character under the cursor, as if it had been typed */
			key = iigs_firmware_get(cpu, cursor_cell(dispatch, cpu)) | 0x80;
		iigs_firmware_put(cpu, FW_LINE_BUFFER + count, key);
		++state->line.count;
		echo(state, key);
	}
}

/* A key for the entry. BASICIN has looked for escape codes already. */
static int take_key(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, uint8_t key, bool escapes)
{
	if (escapes && (is_line(address) || address == 0xfd35) && escape(dispatch, cpu, key))
		return AGAIN;
	if (is_line(address)) {
		edit_line(dispatch, cpu, key);
		return AGAIN;
	}
	iigs_firmware_a(cpu, key);
	return FW_DONE;
}

static uint16_t echoed(struct iigs_invocation *call);
static uint16_t key_read(struct iigs_invocation *call);

/* A key from the input link, which is KEYIN here or a routine to call */
static int read_key(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	uint16_t link = address == FW_KEY_IN ? FW_KEY_IN : iigs_firmware_word(cpu, FW_INPUT);
	bool ours = cpu->memory->page[link >> 8] & IIGS_PAGE_TRAP;
	uint32_t cell = cursor_cell(dispatch, cpu);
	uint8_t under = iigs_firmware_get(cpu, cell), key;
	if (link != FW_KEY_IN || !ours) {
		bool enhanced = link == FW_BASIC_IN && ours;
		if (!iigs_firmware_call(dispatch, cpu, link, under, key_read, enhanced))
			return FW_FAILED;
		if (address != 0xfd10 && address != 0xfd18 && !enhanced) {
			/* Technical Note 65: the routine can put the character in A back at (BASL),Y. */
			unsigned offset = cell - iigs_firmware_word(cpu, FW_BASE);
			if (offset < 80)
				cpu->y = (uint16_t)offset;
			if (!state->enhanced || !state->cursor_off)
				show_cursor(state, cpu, cell, (under & 0x3f) | 0x40);
		}
		return FW_SUSPENDED;
	}
	/* RDKEY has the flashing character as its cursor, the others have the checkerboard of KEYIN. A caller of KEYIN itself may have a
	 * cursor of its own on the screen, and gives the character that belongs there in A. */
	bool given = address == FW_KEY_IN && !cursor_at(state, cpu, cell);
	show_cursor(state, cpu, cell, address == 0xfd0c ? (under & 0x3f) | 0x40 : state->escape ? '+' | 0x80 :
		state->own_cursor ? state->cursor : 0x7f);
	if (given)
		state->under_cursor = (uint8_t)cpu->a;
	iigs_firmware_put_word(cpu, FW_RANDOM, (uint16_t)(iigs_firmware_word(cpu, FW_RANDOM) + 1));
	if (!iigs_firmware_key(cpu, &key))
		return FW_WAIT;
	hide_cursor(state, cpu);
	return take_key(dispatch, cpu, address, key, true);
}

static enum iigs_firmware_done read(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	int done;
	do {
		/* First what GETLN has to print. */
		while (is_line(address) && state->line.echo_next < state->line.echo_count) {
			uint8_t character = state->line.echo[state->line.echo_next++];
			if (!iigs_firmware_print(dispatch, cpu, character))
				return iigs_firmware_call(dispatch, cpu, iigs_firmware_word(cpu, FW_OUTPUT), character, echoed, 0) ? FW_SUSPENDED : FW_FAILED;
		}
		if (is_line(address)) {
			state->line.echo_next = state->line.echo_count = 0;
			if (state->line.finished) {
				cpu->x = (uint16_t)state->line.count;
				return FW_DONE;
			}
		}
		done = read_key(dispatch, cpu, address);
	} while (done == AGAIN);
	return (enum iigs_firmware_done)done;
}

static uint16_t echoed(struct iigs_invocation *call)
{
	iigs_firmware_finish(call->dispatch, call->cpu, read(call->dispatch, call->cpu, call->cpu->pc));
	return 0;
}

static uint16_t key_read(struct iigs_invocation *call)
{
	struct iigs_cpu *cpu = call->cpu;
	hide_cursor(&call->dispatch->firmware, cpu);
	int done = take_key(call->dispatch, cpu, cpu->pc, (uint8_t)call->returned->registers.a, !call->returned->token);
	iigs_firmware_finish(call->dispatch, cpu, done == AGAIN ? read(call->dispatch, cpu, cpu->pc) : (enum iigs_firmware_done)done);
	return 0;
}

enum iigs_firmware_done iigs_firmware_input(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	if (address == FW_BASIC_IN)
		return basic_in(dispatch, cpu);
	if (!resumed && is_line(address)) {
		state->line = (struct iigs_firmware_line){0};
		if (address == 0xfd67)
			echo(state, 0x8d);
		if (address != 0xfd6f)
			echo(state, address == 0xfd6c ? (uint8_t)cpu->a : iigs_firmware_get(cpu, FW_PROMPT));
	}
	return read(dispatch, cpu, address);
}
