// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_text_screen.h"

#include "iigs_text_font.h"

#include <string.h>

enum { TOP = 4, LETTER_LINES = 8, LETTER = 7, ACROSS = 640, LEFT = 40 };

bool iigs_text_shown(const struct iigs_hardware *hardware)
{
	return hardware->text && !iigs_hardware_super_hires(hardware);
}

/* The control codes, letters and signs of a byte (Hardware Reference, table 4-10) */
static uint8_t letter(uint8_t byte, bool alternate, bool *inverse, bool *flashes)
{
	*inverse = byte < 0x80;
	*flashes = !alternate && byte >= 0x40 && byte < 0x80;
	if (byte >= 0x80)
		return byte >= 0xa0 ? byte & 0x7f : (byte & 0x1f) | 0x40;
	if (byte < 0x20)
		return byte | 0x40;
	if (byte < 0x40)
		return byte;
	if (!alternate)
		return byte < 0x60 ? byte : byte & 0x3f;
	/* The pictures of MouseText are not in the font: a blank stands for them. */
	if (byte < 0x60) {
		*inverse = false;
		return ' ';
	}
	return byte;
}

void iigs_text_clear(struct iigs_memory *memory)
{
	static const uint32_t banks[] = {0, 0x10000, 0xe00000, 0xe10000};
	for (unsigned i = 0; i < 4; ++i)
		for (unsigned group = 0; group < 0x800; group += 0x80)
			memset(memory->ram + banks[i] + 0x400 + group, 0xa0, 3 * 40);
}

void iigs_text_read(struct iigs_text_screen *screen, const struct iigs_hardware *hardware, bool flash)
{
	bool second = hardware->page2 && !hardware->store80, flashes = false;
	uint32_t page = second ? 0x800 : 0x400;
	memset(screen, 0, sizeof(*screen));
	screen->wide = hardware->column80;
	screen->alternate = hardware->alternate_charset;
	screen->colors = hardware->text_color;
	screen->border = hardware->border & 15;
	for (unsigned row = 0; row < IIGS_TEXT_ROWS; ++row) {
		/* Hardware Reference, "Text Modes": three rows of 40 share 128 bytes. The eight bytes after them are not shown, and programs
		   keep numbers there. */
		unsigned at = (row & 7) * 0x80 + (row >> 3) * 0x28;
		for (unsigned bank = 0; bank <= (screen->wide ? 1u : 0u); ++bank)
			memcpy(screen->cells[bank] + at, hardware->memory->ram + (0xe00000u | bank << 16) + page + at, 40);
	}
	for (unsigned i = 0; !screen->alternate && i < IIGS_TEXT_BYTES && !flashes; ++i)
		flashes = (screen->cells[0][i] & 0xc0) == 0x40 || (screen->cells[1][i] & 0xc0) == 0x40;
	screen->flash = flash && flashes;
}

/* IIgs Technical Note 63, table 1 */
static uint32_t color(unsigned number)
{
	static const uint16_t colors[16] = {0x000, 0xd03, 0x009, 0xd2d, 0x072, 0x555, 0x22f, 0x6af,
		0x850, 0xf60, 0xaaa, 0xf98, 0x1d0, 0xff0, 0x4f9, 0xfff};
	uint32_t value = colors[number & 15];
	return 0xff000000u | (value >> 8) * 0x110000u | (value >> 4 & 15) * 0x1100u | (value & 15) * 0x11u;
}

void iigs_text_line(const struct iigs_text_screen *screen, unsigned y, uint32_t *pixels, size_t count)
{
	uint8_t dots[ACROSS] = {0}; /* 0 the border, 1 the background, 2 a letter */
	if (y >= TOP && y < TOP + IIGS_TEXT_ROWS * LETTER_LINES) {
		unsigned row = (y - TOP) / LETTER_LINES, line = (y - TOP) % LETTER_LINES, columns = screen->wide ? 80 : 40;
		unsigned at = (row & 7) * 0x80 + (row >> 3) * 0x28, dot = screen->wide ? 1 : 2;
		for (unsigned column = 0; column < columns; ++column) {
			/* In 80 columns the even ones are in the auxiliary bank. */
			uint8_t byte = screen->wide ? screen->cells[~column & 1][at + column / 2] : screen->cells[0][at + column];
			bool inverse, flashes;
			unsigned sign = letter(byte, screen->alternate, &inverse, &flashes);
			unsigned bits = sign >= 32 && sign < 127 ? (unsigned)iigs_text_font[sign - 32][line] << 1 : 0;
			if (flashes)
				inverse = !screen->flash;
			if (inverse)
				bits ^= (1u << LETTER) - 1;
			for (unsigned x = 0; x < LETTER * dot; ++x)
				dots[LEFT + column * LETTER * dot + x] = (uint8_t)(1 + (bits >> x / dot & 1));
		}
	}
	const uint32_t shown[3] = {color(screen->border), color(screen->colors), color(screen->colors >> 4)};
	for (size_t x = 0; x < count; ++x) {
		if (count < ACROSS) {
			/* Two dots share a pixel. */
			uint8_t one = 2 * x < ACROSS ? dots[2 * x] : 0, two = 2 * x + 1 < ACROSS ? dots[2 * x + 1] : 0;
			pixels[x] = shown[one > two ? one : two];
		} else {
			size_t dot = x / (count / ACROSS);
			pixels[x] = shown[dot < ACROSS ? dots[dot] : 0];
		}
	}
}
