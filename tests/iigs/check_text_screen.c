// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The picture of the text screen for the modes, colors and letters that Hardware Reference, "Text Modes", describes.
#include "iigs_text_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		exit(1); \
	} \
} while (0)

enum { WHITE = 0xffffffff, BLACK = 0xff000000, BLUE = 0xff000099 };

static struct iigs_memory memory;
static struct iigs_hardware hardware;
static struct iigs_cpu cpu;

/* How many dots of the cell at a row and column have a color */
static unsigned dots(unsigned row, unsigned column, uint32_t color, bool flash)
{
	struct iigs_text_screen screen;
	uint32_t pixels[640];
	unsigned count = 0, width = hardware.column80 ? 7 : 14;
	iigs_text_read(&screen, &hardware, flash);
	for (unsigned line = 0; line < 8; ++line) {
		iigs_text_line(&screen, 4 + 8 * row + line, pixels, 640);
		for (unsigned x = 0; x < width; ++x)
			count += pixels[40 + column * width + x] == color;
	}
	return count;
}

static unsigned letter(uint8_t byte, bool flash)
{
	memory.ram[0xe00400] = byte;
	return dots(0, 0, WHITE, flash);
}

int main(void)
{
	struct iigs_text_screen screen, other;
	uint32_t pixels[1280], half[320];
	CHECK(iigs_memory_init(&memory));
	iigs_hardware_install(&hardware, &memory, &cpu);
	CHECK(iigs_text_shown(&hardware));
	iigs_text_clear(&memory);
	for (unsigned row = 0; row < 24; ++row)
		CHECK(!dots(row, 0, WHITE, false) && !dots(row, 39, WHITE, false));
	/* The bytes between the rows belong to the slots and stay. */
	CHECK(!memory.ram[0xe00478] && memory.ram[0xe00477] == 0xa0 && memory.ram[0x477] == 0xa0);

	/* Normal, inverse and flashing letters */
	unsigned normal = letter(0xc1, false), all = 2 * 7 * 8;
	CHECK(normal && letter(0xc1, true) == normal);
	CHECK(letter(0x01, false) == all - normal && letter(0x01, true) == all - normal);
	CHECK(letter(0x41, false) == all - normal && letter(0x41, true) == normal);
	CHECK(letter(0x81, false) == normal);
	unsigned small = letter(0xe1, false), sign = letter(0xb1, false);
	CHECK(small && small != normal);
	CHECK(letter(0x71, false) == all - sign && letter(0x31, false) == all - sign);
	hardware.alternate_charset = true;
	CHECK(letter(0x61, false) == all - small && letter(0x61, true) == all - small);
	CHECK(!letter(0x41, false));
	hardware.alternate_charset = false;

	/* Only flashing letters make two pictures. */
	letter(0xc1, false);
	iigs_text_read(&screen, &hardware, false);
	iigs_text_read(&other, &hardware, true);
	CHECK(!memcmp(&screen, &other, sizeof(screen)));
	letter(0x41, false);
	iigs_text_read(&other, &hardware, true);
	CHECK(memcmp(&screen, &other, sizeof(screen)));

	/* Row 9 is the second one of the second group. */
	memory.ram[0xe00400 + 0x80 + 0x28 + 3] = 0xc1;
	CHECK(dots(9, 3, WHITE, false) == normal);

	/* 80 columns: the even ones are in the other bank. */
	memory.ram[0xe00400] = 0xa0;
	hardware.column80 = true;
	memory.ram[0xe10400] = 0xc1;
	CHECK(dots(0, 0, WHITE, false) == normal / 2 && !dots(0, 1, WHITE, false));
	hardware.column80 = false;

	/* The second page, which 80-column memory switching turns off */
	memory.ram[0xe00800] = 0xc1;
	hardware.page2 = true;
	CHECK(dots(0, 0, WHITE, false) == normal);
	hardware.store80 = true;
	CHECK(!dots(0, 0, WHITE, false));
	hardware.page2 = hardware.store80 = false;

	/* Letters, background and border have colors of their own. */
	letter(0xc1, false);
	hardware.text_color = 0xf2;
	hardware.border = 0x32;
	CHECK(dots(0, 0, WHITE, false) == normal && dots(0, 0, BLUE, false) == all - normal);
	iigs_text_read(&screen, &hardware, false);
	iigs_text_line(&screen, 0, pixels, 640);
	CHECK(pixels[0] == BLUE && pixels[639] == BLUE);
	hardware.border = 0;
	iigs_text_read(&screen, &hardware, false);
	iigs_text_line(&screen, 4, pixels, 640);
	CHECK(pixels[39] == BLACK && pixels[40] == BLUE && pixels[599] == BLUE && pixels[600] == BLACK);

	/* A smaller or larger picture shows the same. */
	iigs_text_line(&screen, 5, pixels, 1280);
	iigs_text_line(&screen, 5, half, 320);
	for (unsigned x = 0; x < 320; ++x)
		CHECK(half[x] == pixels[4 * x] && pixels[4 * x] == pixels[4 * x + 3]);
	iigs_text_line(&screen, 4000, pixels, 640);
	CHECK(pixels[320] == BLACK);
	hardware.new_video |= 0x80;
	CHECK(!iigs_text_shown(&hardware));
	iigs_memory_free(&memory);
	puts("textscreen: ok");
	return 0;
}
