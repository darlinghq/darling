// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The text screen as a picture. Nothing here needs a window system.
#ifndef IIGS_TEXT_SCREEN_H
#define IIGS_TEXT_SCREEN_H

#include "iigs_hardware.h"

enum { IIGS_TEXT_ROWS = 24, IIGS_TEXT_BYTES = 0x400 };

/* All that the picture depends on; two that are the same byte by byte look the same. */
struct iigs_text_screen {
	uint8_t cells[2][IIGS_TEXT_BYTES]; /* the page in the main bank and in the other one */
	uint8_t colors, border;
	bool wide, alternate, flash;
};

/* Whether the text screen is what the video hardware shows */
bool iigs_text_shown(const struct iigs_hardware *hardware);
/* Blanks on both pages of both banks, as a program finds the screen when it starts */
void iigs_text_clear(struct iigs_memory *memory);
/* flash: which of the two states the flashing letters are in */
void iigs_text_read(struct iigs_text_screen *screen, const struct iigs_hardware *hardware, bool flash);
/* Line y of 200, in count pixels: 320, or a multiple of 640 */
void iigs_text_line(const struct iigs_text_screen *screen, unsigned y, uint32_t *pixels, size_t count);

#endif
