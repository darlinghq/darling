// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The firmware's routines for the text screen and the low-resolution screen (IIGS Firmware Reference, chapter 4 and appendix C)

#include "iigs_firmware.h"

enum { ROWS = 24, NARROW = 40, WIDE = 80, PAGE_1 = 0x400, PAGE_2 = 0x800, PAGES_END = 0xc00, BLANK = 0xa0 };

/* The text window and the cursor in it, with numbers that are outside of the screen put right */
struct window {
	unsigned left, width, top, bottom, column, row;
	bool wide;
};

/* The start of a line in its page (Hardware Reference, chapter 4) */
static unsigned line_offset(unsigned row)
{
	return (row & 7) << 7 | (row >> 3) * NARROW;
}

static unsigned text_page(struct iigs_cpu *cpu)
{
	/* With 80STORE on, page 2 is the auxiliary half of page 1. */
	return iigs_firmware_switch(cpu, 0xc01c) & 0x80 && !(iigs_firmware_switch(cpu, 0xc018) & 0x80) ? PAGE_2 : PAGE_1;
}

static struct window window(struct iigs_cpu *cpu)
{
	bool wide = iigs_firmware_switch(cpu, 0xc01f) & 0x80;
	unsigned columns = wide ? WIDE : NARROW;
	struct window w = {
		.left = iigs_firmware_get(cpu, FW_WINDOW_LEFT), .width = iigs_firmware_get(cpu, FW_WINDOW_WIDTH),
		.top = iigs_firmware_get(cpu, FW_WINDOW_TOP), .bottom = iigs_firmware_get(cpu, FW_WINDOW_BOTTOM),
		.column = iigs_firmware_get(cpu, FW_COLUMN), .row = iigs_firmware_get(cpu, FW_ROW), .wide = wide,
	};
	if (w.left >= columns)
		w.left = 0;
	if (!w.width || w.width > columns - w.left)
		w.width = columns - w.left;
	if (w.top >= ROWS)
		w.top = 0;
	if (w.bottom <= w.top || w.bottom > ROWS)
		w.bottom = ROWS;
	if (w.column >= w.width)
		w.column = w.width - 1;
	if (w.row < w.top || w.row >= w.bottom)
		w.row = w.top;
	return w;
}

static uint32_t cell(unsigned page, const struct window *w, unsigned row, unsigned column)
{
	unsigned line = page + line_offset(row);
	column += w->left;
	/* Of 80 columns, the even ones are in the auxiliary memory. */
	return w->wide ? (column & 1 ? 0u : 0x10000u) | (line + column / 2) : line + column;
}

uint32_t iigs_firmware_row_cell(struct iigs_cpu *cpu)
{
	struct window w = window(cpu);
	return cell(text_page(cpu), &w, w.row, w.column);
}

uint32_t iigs_firmware_cell(struct iigs_cpu *cpu)
{
	struct window w = window(cpu);
	uint32_t address = cell(text_page(cpu), &w, w.row, w.column);
	/* A program may have moved the base address. */
	unsigned base = iigs_firmware_word(cpu, FW_BASE), offset = w.wide ? (w.column + (w.left & 1)) / 2 : w.column;
	if (base >= PAGE_1 && base + offset < PAGES_END)
		address = (address & 0x10000) | (base + offset);
	return address;
}

static uint8_t set_base(struct iigs_cpu *cpu, unsigned row)
{
	struct window w = window(cpu);
	uint16_t base = (uint16_t)cell(text_page(cpu), &w, row % ROWS, 0);
	iigs_firmware_put_word(cpu, FW_BASE, base);
	return (uint8_t)base;
}

static void move_cursor(struct iigs_cpu *cpu, unsigned column, unsigned row)
{
	iigs_firmware_put(cpu, FW_COLUMN, (uint8_t)column);
	iigs_firmware_put(cpu, FW_ROW, (uint8_t)row);
	set_base(cpu, row);
}

static void clear(struct iigs_cpu *cpu, const struct window *w, unsigned row, unsigned from)
{
	unsigned page = text_page(cpu);
	for (unsigned column = from; column < w->width; ++column)
		iigs_firmware_put(cpu, cell(page, w, row, column), BLANK);
}

void iigs_firmware_clear_line(struct iigs_cpu *cpu)
{
	struct window w = window(cpu);
	clear(cpu, &w, w.row, w.column);
}

static void clear_down(struct iigs_cpu *cpu, const struct window *w)
{
	clear(cpu, w, w->row, w->column);
	for (unsigned row = w->row + 1; row < w->bottom; ++row)
		clear(cpu, w, row, 0);
}

static void home(struct iigs_cpu *cpu, struct window w)
{
	w.column = 0;
	w.row = w.top;
	move_cursor(cpu, 0, w.top);
	clear_down(cpu, &w);
}

static void scroll(struct iigs_cpu *cpu, const struct window *w, bool down)
{
	unsigned page = text_page(cpu);
	for (unsigned i = 1; i < w->bottom - w->top; ++i) {
		unsigned to = down ? w->bottom - i : w->top + i - 1, from = down ? to - 1 : to + 1;
		for (unsigned column = 0; column < w->width; ++column)
			iigs_firmware_put(cpu, cell(page, w, to, column), iigs_firmware_get(cpu, cell(page, w, from, column)));
	}
	clear(cpu, w, down ? w->top : w->bottom - 1, 0);
}

static void line_feed(struct iigs_cpu *cpu, const struct window *w, unsigned column)
{
	bool last = w->row + 1 == w->bottom;
	if (last)
		scroll(cpu, w, false);
	move_cursor(cpu, column, w->row + !last);
}

static void advance(struct iigs_cpu *cpu, const struct window *w)
{
	if (w->column + 1 < w->width)
		iigs_firmware_put(cpu, FW_COLUMN, (uint8_t)(w->column + 1));
	else
		line_feed(cpu, w, 0);
}

static void up(struct iigs_cpu *cpu, const struct window *w, unsigned column)
{
	move_cursor(cpu, column, w->row > w->top ? w->row - 1 : w->top);
}

static void backspace(struct iigs_cpu *cpu, const struct window *w)
{
	if (w->column)
		iigs_firmware_put(cpu, FW_COLUMN, (uint8_t)(w->column - 1));
	else
		up(cpu, w, w->width - 1);
}

static void set_window(struct iigs_cpu *cpu, bool all, unsigned top)
{
	if (all) {
		iigs_firmware_put(cpu, FW_WINDOW_LEFT, 0);
		iigs_firmware_put(cpu, FW_WINDOW_TOP, (uint8_t)top);
	}
	iigs_firmware_put(cpu, FW_WINDOW_WIDTH, iigs_firmware_switch(cpu, 0xc01f) & 0x80 ? WIDE : NARROW);
	iigs_firmware_put(cpu, FW_WINDOW_BOTTOM, ROWS);
}

/* "Restores normal window size" (table 4-1). GUESS: Control-Q and Control-R do so too. */
static void set_columns(struct iigs_cpu *cpu, bool wide)
{
	iigs_firmware_set_switch(cpu, wide ? 0xc00d : 0xc00c);
	set_window(cpu, true, 0);
	struct window w = window(cpu);
	move_cursor(cpu, w.column, w.row);
}

void iigs_firmware_video_mode(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, bool enhanced, bool wide)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	if (enhanced != state->enhanced) {
		/* GUESS: the 80-column firmware uses the alternate characters, which have the inverse small letters and MouseText, and puts the
		 * others back when it is turned off; a new start has the usual cursor and obeys control characters. */
		if (enhanced)
			state->alternate_characters = iigs_firmware_switch(cpu, 0xc01e) & 0x80;
		iigs_firmware_set_switch(cpu, enhanced || state->alternate_characters ? 0xc00f : 0xc00e);
		state->controls_off = state->cursor_off = state->own_cursor = state->mouse_text = false;
	}
	state->enhanced = enhanced;
	state->cursor_follows = false;
	state->escape = 0;
	set_columns(cpu, wide);
	iigs_firmware_put_word(cpu, FW_INPUT, enhanced ? FW_BASIC_IN : FW_KEY_IN);
	iigs_firmware_put_word(cpu, FW_OUTPUT, enhanced ? FW_BASIC_OUT : FW_CHARACTER_OUT);
}

/* The code of an inverse character. Without MouseText the capitals are those from $00 on (Hardware Reference, table 4-5). */
uint8_t iigs_firmware_inverse(const struct iigs_dispatch *dispatch, uint8_t character)
{
	character &= 0x7f;
	return character >= 0x40 && character < 0x60 && !dispatch->firmware.mouse_text ? character & 0x3f : character;
}

/* The character after Control-^ becomes the cursor; Delete brings the usual one back. */
static bool take_cursor(struct iigs_firmware_state *state, uint8_t character)
{
	if (!state->cursor_follows)
		return false;
	state->cursor_follows = false;
	state->own_cursor = (character & 0x7f) != 0x7f;
	state->cursor = character;
	return true;
}

/* C3COUT1 (table 4-4) */
static enum iigs_firmware_done basic_out(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t character, bool resumed)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	struct window w = window(cpu);
	uint8_t code = character & 0x7f;
	if (take_cursor(state, character))
		return FW_DONE;
	if (code >= 0x20) {
		/* Of the mask in INVFLG only the high bit counts here (chapter 4, page 78). */
		bool normal = iigs_firmware_get(cpu, FW_INVERSE) & 0x80;
		iigs_firmware_put(cpu, cell(text_page(cpu), &w, w.row, w.column), normal ? code | 0x80 : iigs_firmware_inverse(dispatch, code));
		advance(cpu, &w);
		return FW_DONE;
	}
	bool stop = code == 0x13 && !state->controls_off;
	/* GUESS: Control-S of the user stops the output at the end of a line, as in VIDWAIT. */
	if (code == 0x0d || stop) {
		if (stop && !resumed && iigs_firmware_switch(cpu, 0xc000) == 0x93)
			iigs_firmware_set_switch(cpu, 0xc010);
		enum iigs_firmware_done done = iigs_firmware_pause(cpu, resumed, stop);
		if (done != FW_DONE)
			return done;
	}
	switch (code) {
	case 0x07: return iigs_firmware_bell(dispatch, cpu, false);
	case 0x08:
		/* GUESS: at the first place of the window there is nothing to go back to. */
		if (w.column || w.row > w.top)
			backspace(cpu, &w);
		return FW_DONE;
	case 0x0a: line_feed(cpu, &w, w.column); return FW_DONE;
	case 0x0d: line_feed(cpu, &w, 0); return FW_DONE;
	}
	if (state->controls_off)
		return FW_DONE;
	switch (code) {
	/* The table has these two the wrong way round (Technical Note 25). */
	case 0x05: state->cursor_off = false; break;
	case 0x06: state->cursor_off = true; break;
	case 0x0b: clear_down(cpu, &w); break;
	case 0x0c: home(cpu, w); break; /* GUESS: what a form feed does */
	case 0x0e: iigs_firmware_put(cpu, FW_INVERSE, 0xff); break;
	case 0x0f: iigs_firmware_put(cpu, FW_INVERSE, 0x3f); break;
	case 0x11: case 0x12: set_columns(cpu, code == 0x12); break;
	case 0x15: iigs_firmware_video_mode(dispatch, cpu, false, false); break;
	case 0x16: case 0x17: scroll(cpu, &w, code == 0x16); break;
	case 0x18: state->mouse_text = false; break;
	case 0x19: move_cursor(cpu, 0, w.top); break;
	case 0x1a: clear(cpu, &w, w.row, 0); break;
	case 0x1b: state->mouse_text = true; break;
	case 0x1c: advance(cpu, &w); break;
	case 0x1d: clear(cpu, &w, w.row, w.column); break;
	case 0x1e: state->cursor_follows = true; break;
	case 0x1f: up(cpu, &w, w.column); break;
	}
	return FW_DONE;
}

/* COUT1 (table 4-3), but for the bell. The arrow to the right is in appendix C only. */
void iigs_firmware_character(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint8_t character, bool mask)
{
	struct iigs_firmware_state *state = &dispatch->firmware;
	struct window w = window(cpu);
	uint8_t code = character & 0x7f;
	if (take_cursor(state, character))
		return;
	if (code >= 0x20) {
		if (mask)
			character &= iigs_firmware_get(cpu, FW_INVERSE);
		iigs_firmware_put(cpu, iigs_firmware_cell(cpu), character);
		advance(cpu, &w);
		return;
	}
	switch (code) {
	case 0x08: backspace(cpu, &w); return;
	case 0x0a: line_feed(cpu, &w, w.column); return;
	case 0x0d: line_feed(cpu, &w, 0); return;
	}
	if (state->controls_off)
		return;
	if (code == 0x1e)
		state->cursor_follows = true;
	else if (code == 0x15)
		advance(cpu, &w);
}

enum iigs_firmware_done iigs_firmware_screen(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	struct window w = window(cpu);
	uint8_t a = (uint8_t)cpu->a;
	switch (address) {
	case FW_VIDEO_START:
		/* GUESS: it shows text page 1 with 80 columns, keeps what is there, and changes no register. */
		iigs_firmware_switch(cpu, 0xc051);
		iigs_firmware_switch(cpu, 0xc054);
		iigs_firmware_video_mode(dispatch, cpu, true, true);
		break;
	case FW_BASIC_OUT:
		return basic_out(dispatch, cpu, a, resumed);
	case 0xfb2f: case 0xfb39: case 0xfb40:
		if (address == 0xfb40) {
			iigs_firmware_switch(cpu, 0xc050);
			iigs_firmware_switch(cpu, 0xc053);
			iigs_firmware_switch(cpu, 0xc056);
			iigs_firmware_graphics(dispatch, cpu, 0xf836, false);
		} else {
			iigs_firmware_switch(cpu, 0xc051);
			if (address == 0xfb2f)
				iigs_firmware_switch(cpu, 0xc054);
		}
		set_window(cpu, true, address == 0xfb40 ? 20 : 0);
		iigs_firmware_a(cpu, set_base(cpu, iigs_firmware_get(cpu, FW_ROW)));
		break;
	case 0xfb4b: case 0xfb51:
		set_window(cpu, address == 0xfb4b, a);
		iigs_firmware_a(cpu, set_base(cpu, iigs_firmware_get(cpu, FW_ROW)));
		break;
	case 0xfb5b:
		iigs_firmware_put(cpu, FW_ROW, a);
		iigs_firmware_a(cpu, set_base(cpu, a));
		break;
	case 0xfb60: {
		static const char name[] = "Apple IIGS";
		home(cpu, w);
		move_cursor(cpu, 0, 0); /* GUESS: the manual gives only the line. */
		for (size_t i = 0; name[i]; ++i)
			iigs_firmware_character(dispatch, cpu, (uint8_t)name[i] | 0x80, false);
		break;
	}
	case 0xfbc1: {
		unsigned base = PAGE_1 + line_offset(a % ROWS); /* of 40 columns, whatever the window is */
		iigs_firmware_put_word(cpu, FW_BASE, (uint16_t)base);
		iigs_firmware_a(cpu, (uint8_t)base);
		break;
	}
	case 0xfbf0:
		iigs_firmware_put(cpu, iigs_firmware_cell(cpu), a);
		advance(cpu, &w);
		break;
	case 0xfbf4: advance(cpu, &w); break;
	case 0xfbfd: case FW_CHARACTER_OUT: case 0xfdf6:
		if (a == 0x87 && !dispatch->firmware.cursor_follows)
			return iigs_firmware_bell(dispatch, cpu, false);
		iigs_firmware_character(dispatch, cpu, a, address == FW_CHARACTER_OUT);
		break;
	case 0xfc10: backspace(cpu, &w); break;
	case 0xfc1a: up(cpu, &w, w.column); break;
	case 0xfc22: iigs_firmware_a(cpu, set_base(cpu, iigs_firmware_get(cpu, FW_ROW))); break;
	case 0xfc24: iigs_firmware_a(cpu, set_base(cpu, a)); break;
	case 0xfc42: clear_down(cpu, &w); break;
	case 0xfc58: home(cpu, w); break;
	case 0xfc62: line_feed(cpu, &w, 0); break;
	case 0xfc66: line_feed(cpu, &w, w.column); break;
	case 0xfc70: scroll(cpu, &w, false); break;
	case 0xfc9c: clear(cpu, &w, w.row, w.column); break;
	case 0xfc9e: clear(cpu, &w, w.row, cpu->y & 0xffu); break;
	case 0xfe80: case 0xfe84:
		cpu->y = address == 0xfe80 ? 0x3f : 0xff;
		iigs_firmware_put(cpu, FW_INVERSE, (uint8_t)cpu->y);
		break;
	default:
		return FW_FAILED;
	}
	return FW_DONE;
}

/* The base address of a row of blocks, of which there are two in each line of the text page. It also goes to GBASL and GBASH. */
static unsigned graphics_base(struct iigs_cpu *cpu, unsigned row)
{
	unsigned base = PAGE_1 + line_offset(row / 2);
	iigs_firmware_put_word(cpu, FW_GRAPHICS_BASE, (uint16_t)base);
	return base;
}

static void plot(struct iigs_cpu *cpu, unsigned base, unsigned column, uint8_t mask)
{
	unsigned address = base + column;
	if (base < PAGE_1 || address >= PAGE_2)
		return;
	uint8_t color = iigs_firmware_get(cpu, FW_COLOR), old = iigs_firmware_get(cpu, address);
	iigs_firmware_put(cpu, address, (uint8_t)((old & ~mask) | (color & mask)));
}

enum iigs_firmware_done iigs_firmware_graphics(struct iigs_dispatch *dispatch, struct iigs_cpu *cpu, uint16_t address, bool resumed)
{
	unsigned row = cpu->a & 0xff, column = cpu->y & 0xff, end_row = row, end_column = column;
	uint8_t color = (uint8_t)row;
	(void)dispatch, (void)resumed;
	switch (address) {
	case 0xf85f:
		color = (uint8_t)(iigs_firmware_get(cpu, FW_COLOR) + 3);
		/* fall through */
	case 0xf864:
		color = (uint8_t)((color & 15) * 0x11);
		iigs_firmware_put(cpu, FW_COLOR, color);
		iigs_firmware_a(cpu, color);
		return FW_DONE;
	case 0xf832: case 0xf836:
		for (unsigned line = 0; line < (address == 0xf832 ? ROWS : 20u); ++line) {
			for (unsigned x = 0; x < NARROW; ++x)
				iigs_firmware_put(cpu, PAGE_1 + line_offset(line) + x, 0);
		}
		return FW_DONE;
	case 0xf80e:
		if (column < NARROW)
			plot(cpu, iigs_firmware_word(cpu, FW_GRAPHICS_BASE), column, iigs_firmware_get(cpu, FW_MASK));
		return FW_DONE;
	case 0xf847:
		iigs_firmware_a(cpu, (uint8_t)graphics_base(cpu, row % (2 * ROWS)));
		return FW_DONE;
	case 0xf819: end_column = iigs_firmware_get(cpu, FW_LINE_END); break;
	case 0xf828: end_row = iigs_firmware_get(cpu, FW_COLUMN_END); break;
	}
	/* PLOT, HLINE, VLINE and SCRN; what is outside of the screen is left out. */
	if (column >= NARROW)
		return FW_DONE;
	for (; row <= end_row && row < 2 * ROWS; ++row) {
		unsigned base = graphics_base(cpu, row);
		uint8_t mask = row & 1 ? 0xf0 : 0x0f;
		iigs_firmware_put(cpu, FW_MASK, mask);
		if (address == 0xf871) {
			uint8_t both = iigs_firmware_get(cpu, base + column);
			iigs_firmware_a(cpu, row & 1 ? both >> 4 : both & 15);
			break;
		}
		for (unsigned x = column; x <= end_column && x < NARROW; ++x)
			plot(cpu, base, x, mask);
	}
	return FW_DONE;
}
