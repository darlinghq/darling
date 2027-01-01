// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The picture of the Super Hi-Res screen, made from its bytes, the control byte of each line and the color tables (Hardware
// Reference, "Super Hi-Res Graphics Display"). A line is shown twice, and a pixel of 320 mode is twice as wide as one of 640 mode.

#include "iigs_grafport.h"

static uint32_t rgb(uint32_t color)
{
	return ((color >> 8 & 15u) * 0x11u) << 16 | ((color >> 4 & 15u) * 0x11u) << 8 | (color & 15u) * 0x11u | 0xff000000u;
}

/* A byte of the row is 4 columns of the 640 */
static void line_columns(const uint8_t *controls, const uint8_t *row, unsigned y, uint32_t *out)
{
	/* The pixels of a byte in 640 mode take their colors from these parts of the table. */
	static const uint8_t part[4] = {8, 12, 0, 4};
	uint8_t control = controls[y];
	const uint8_t *table = controls + (IIGS_PALETTES - IIGS_SCBS) + (control & 15u) * 32;
	uint32_t colors[16], last;
	for (unsigned i = 0; i < 16; ++i)
		colors[i] = rgb(iigs_read(table + i * 2, 2));
	last = colors[0];
	for (unsigned x = 0; x < IIGS_SCREEN_ROW; ++x, out += 4) {
		if (control & IIGS_SCB_640) {
			for (unsigned i = 0; i < 4; ++i)
				out[i] = colors[part[i] + (row[x] >> (6 - 2 * i) & 3u)];
			continue;
		}
		for (unsigned i = 0; i < 2; ++i) {
			unsigned value = row[x] >> (4 - 4 * i) & 15u;
			/* In fill mode pixel value 0 repeats the color to its left. */
			if (value || !(control & 0x20u))
				last = colors[value];
			out[2 * i] = out[2 * i + 1] = last;
		}
	}
}

void iigs_screen_line(const uint8_t *controls, const uint8_t *row, unsigned y, uint32_t *pixels, size_t count)
{
	uint32_t columns[4 * IIGS_SCREEN_ROW];
	size_t each = count / (4 * IIGS_SCREEN_ROW);
	line_columns(controls, row, y, columns);
	for (size_t x = 0; x < count; ++x)
		pixels[x] = each && x / each < 4 * IIGS_SCREEN_ROW ? columns[x / each] : 0xff000000u;
}

void iigs_screen_picture(const struct iigs_memory *memory, uint32_t *pixels, size_t row_pixels)
{
	for (unsigned y = 0; y < IIGS_SCREEN_ROWS; ++y)
		for (unsigned i = 0; i < 2; ++i)
			iigs_screen_line(memory->ram + IIGS_SCBS, memory->ram + IIGS_SCREEN + y * IIGS_SCREEN_ROW, y,
				pixels + (2 * y + i) * row_pixels, 4 * IIGS_SCREEN_ROW);
}
