// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Text of QuickDraw II against a slow reference that reads the font in the guest's memory, the Font Manager, and QuickDraw II Auxiliary
#include "iigs_managers.h"
#include "iigs_os.h"
#include "quickdraw_image.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define STATIC_FONT 0x030000u
#define NAME (DATA + 0x600)

static struct iigs_managers managers;

/* The font of the port, read from guest memory */
struct letter {
	int left, wide, advance, column;
	bool missing;
};
static uint32_t font, strike;
static int ascent, descent, row_words, kern;

static int guest_word(uint32_t address)
{
	return (uint16_t)get_word(address);
}

static struct letter letter_of(uint8_t character)
{
	int first = guest_word(font + 2), last = guest_word(font + 4), index = character - first;
	uint32_t places = strike + (uint32_t)(row_words * 2 * (ascent + descent)), widths = font + 16 + (uint32_t)guest_word(font + 16) * 2;
	if (index < 0 || character > last || guest_word(widths + 2 * (uint32_t)index) == 0xffff)
		index = last - first + 1;
	int entry = guest_word(widths + 2 * (uint32_t)index);
	struct letter letter = {.column = guest_word(places + 2 * (uint32_t)index), .missing = entry == 0xffff};
	letter.wide = guest_word(places + 2 * (uint32_t)index + 2) - letter.column;
	letter.advance = letter.missing ? 0 : entry & 0xff;
	letter.left = kern + (letter.missing ? 0 : entry >> 8);
	return letter;
}

static void text(void)
{
	uint32_t address, size;
	TOOL(0x3604);
	limited = false;
	memset(mask, 0xff, 8);
	uint32_t own = TOOL(0x9504);
	CHECK(iigs_guest_block(&qd, own, &address, &size));
	if (is640) {
		/* The same font in the program itself, with a pointer of the program in place of a handle */
		uint8_t pointer[4];
		iigs_write(pointer, 4, STATIC_FONT);
		iigs_guest_write(m.memory, STATIC_FONT, m.memory->ram + address, size);
		iigs_guest_write(m.memory, STATIC_FONT - 4, pointer, 4);
		TOOL(0x9404, STATIC_FONT - 4);
		address = STATIC_FONT;
	}
	font = address + (uint32_t)guest_word(address) * 2;
	ascent = guest_word(font + 18);
	descent = guest_word(font + 20);
	row_words = guest_word(font + 24);
	kern = get_word(font + 8);
	strike = font + 26;
	for (unsigned round = 0; round < 160; ++round) {
		static const unsigned text_modes[16] = {0, 1, 2, 3, 0x8000, 0x8001, 0x8002, 0x8003, 4, 5, 6, 7, 0x8004, 0x8005, 0x8006, 0x8007};
		unsigned mode = text_modes[round % 16], flags = any(2) ? any(8) : 0, fore = any(65536), back = any(65536);
		static const char *const samples[] = {"Text, jg", " a b  c ", "0123 (4)", "", "\x01\xff\x80z", "WWWW"};
		const char *sample = samples[any(6)];
		size_t length = strlen(sample);
		int64_t extra = any(3) ? 0 : (int)any(0x30000) - 0x8000, space = any(3) ? 0 : (int)any(0x50000);
		int pen_h = origin_h - 6 + (int)any(30), pen_v = origin_v + (int)any(ROWS + 8);
		fresh_image();
		random_clip();
		TOOL(0x9c04, mode);
		TOOL(0x9804, flags);
		TOOL(0xa004, fore);
		TOOL(0xa204, back);
		TOOL(0xd404, (uint32_t)extra);
		TOOL(0x9e04, (uint32_t)space);
		TOOL(0x3a04, (uint32_t)pen_h, (uint32_t)pen_v);

		int64_t advance = 0;
		int from = 0, to = 0;
		static uint8_t ink[64][512];
		memset(ink, 0, sizeof(ink));
		for (size_t i = 0; i < length; ++i) {
			struct letter letter = letter_of((uint8_t)sample[i]);
			int origin = (int)((advance + 0x8000) >> 16);
			for (int y = 0; y < ascent + descent; ++y)
				for (int x = 0; x < letter.wide; ++x) {
					int at = letter.column + x;
					if (m.memory->ram[strike + (uint32_t)(y * row_words * 2 + at / 8)] >> (7 - at % 8) & 1)
						ink[y][128 + origin + letter.left + x] = 1;
				}
			if (letter.wide) {
				from = origin + letter.left < from ? origin + letter.left : from;
				to = origin + letter.left + letter.wide > to ? origin + letter.left + letter.wide : to;
			}
			int moves = letter.advance;
			if (moves && (flags & 1))
				moves = guest_word(font + 6);
			else if (moves && (flags & 2))
				moves = letter_of('0').advance;
			advance += (int64_t)moves * 65536 + (moves ? extra : 0) + (sample[i] == ' ' ? space : 0);
		}
		int moved = (int)((advance + 0x8000) >> 16);
		to = moved > to ? moved : to;
		iigs_guest_write(m.memory, DATA + 0x10, sample, (uint32_t)length);
		CHECK((int16_t)TOOL(0xab04, DATA + 0x10, (uint32_t)length) == moved);
		TOOL(0xaf04, DATA + 0x10, (uint32_t)length, TARGET);
		CHECK(get_word(TARGET) == pen_v - ascent && get_word(TARGET + 2) == pen_h + from && get_word(TARGET + 4) == pen_v + descent &&
			get_word(TARGET + 6) == pen_h + to);
		TOOL(0xa704, DATA + 0x10, (uint32_t)length);
		for (int y = 0; y < ascent + descent; ++y)
			for (int x = from; x < to; ++x) {
				int h = pen_h + x, v = pen_v - ascent + y;
				bool on = ink[y][128 + x];
				if (mode & 4 ? on == ((mode & 0x8000) != 0) : false)
					continue;
				if (!allowed(h, v))
					continue;
				unsigned color = mode & 4 || on ? fore : back, value = color & ((1u << bits) - 1);
				if (flags & 4) {
					unsigned in_word = (unsigned)(h - origin_h) * bits % 16;
					value = ((color & 0xff) << 8 | color >> 8) >> (16 - bits - in_word) & ((1u << bits) - 1);
				}
				uint8_t *at = &want.value[v - origin_v][h - origin_h];
				*at = (uint8_t)combine(mode & 4 ? mode & 3 : mode & 0x8003, value, *at);
			}
		same_image("DrawText", (int)(mode | flags << 8));
		TOOL(0x2904, TARGET);
		CHECK(get_word(TARGET) == pen_v && get_word(TARGET + 2) == pen_h + moved);
	}
	/* The four ways to name a text measure the same. */
	TOOL(0xd404, 0);
	TOOL(0x9e04, 0);
	TOOL(0x9804, 0);
	iigs_guest_write(m.memory, DATA + 0x10, "\x04jump", 6);
	uint32_t wide_text = TOOL(0xab04, DATA + 0x11, 4);
	CHECK(TOOL(0xa904, DATA + 0x10) == wide_text && TOOL(0xaa04, DATA + 0x11) == wide_text);
	CHECK(TOOL(0xa804, 'j') + TOOL(0xa804, 'u') + TOOL(0xa804, 'm') + TOOL(0xa804, 'p') == wide_text);
	TOOL(0x9604, TARGET);
	CHECK(get_word(TARGET) == ascent && get_word(TARGET + 2) == descent);
	TOOL(0x9404, own);
}

/* A rectangle that stays while others are made */

/* The styles change the image and leave the port's font alone. */
static void styles(void)
{
	uint32_t plain = 0;
	limited = false;
	TOOL(0x2604, rectangle_at(origin_v, origin_h, origin_v + ROWS, origin_h + width));
	TOOL(0x9c04, 0);
	TOOL(0xa004, 0xffff);
	TOOL(0xa204, 0);
	iigs_guest_write(m.memory, NAME, "\x04Hill", 5);
	for (unsigned face = 0; face < 32; face = face ? face * 2 : 1) {
		uint32_t ink = 0;
		memset(m.memory->ram + IMAGE, 0, ROWS * ROW_BYTES);
		TOOL(0x9a04, face);
		TOOL(0x3a04, (uint32_t)(origin_h + 6), (uint32_t)(origin_v + 20));
		TOOL(0xa504, NAME);
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				ink += pixel(IMAGE, x, y) != 0;
		CHECK(ink > 0);
		plain = face ? plain : ink;
		if (face == 1)
			CHECK(ink > plain);
		/* A font whose descent is less than 2 is not underlined (Toolbox Reference 1, SetMItemStyle). */
		if (face)
			CHECK(!memcmp(m.memory->ram + IMAGE, m.memory->ram + SOURCE, ROWS * ROW_BYTES) == (face == 4));
		else
			memcpy(m.memory->ram + SOURCE, m.memory->ram + IMAGE, ROWS * ROW_BYTES);
	}
	TOOL(0x9a04, 0);
}

/* The system font is about as wide as Apple's, so that texts fill the room that programs leave for them. The widths of Apple's are those of
 * the ink of words in a picture of an Apple IIgs screen in 640 mode, and the font is the same in 320 mode.
 */
static void widths(void)
{
	static const struct { const char *word; int wide; } words[] = {{"\x0b" "Experienced", 83}, {"\x0a" "Player Two", 74}, {"\x0c" "Player Three", 88},
		{"\x08" "Beginner", 59}, {"\x07" "Veteran", 53}, {"\x0a" "Restart...", 65}, {"\x13" "Production Costs...", 133}, {"\x04" "File", 27},
		{"\x04" "Edit", 27}};
	for (unsigned i = 0; i < sizeof(words) / sizeof(*words); ++i) {
		iigs_guest_write(m.memory, NAME, words[i].word, (uint32_t)strlen(words[i].word));
		const int width = (int)TOOL(0xa904, NAME);
		if (width < words[i].wide * 85 / 100 || width > words[i].wide * 105 / 100)
			fprintf(stderr, "%s is %d pixels wide\n", words[i].word + 1, width);
		CHECK(width >= words[i].wide * 85 / 100 && width <= words[i].wide * 105 / 100);
	}
}

/* A text that begins or ends at a line or at another text does not touch it, except for the sign that makes a line itself. */
static void margins(void)
{
	for (int character = 0x21; character < 0x7f; ++character) {
		const struct letter letter = letter_of((uint8_t)character);
		const int end = letter.left + letter.wide;
		if (character == '_')
			CHECK(letter.left == 0 && end == letter.advance);
		else
			CHECK(letter.left >= 1 && end <= letter.advance);
	}
}

/* Every character of ASCII has an image of its own in the system font. */
static void characters(void)
{
	static uint8_t images[0x7f - 0x21][ROWS * ROW_BYTES];
	TOOL(0x2604, rectangle_at(origin_v, origin_h, origin_v + ROWS, origin_h + width));
	for (uint32_t character = 0x20, last = 0; character < 0x7f; ++character) {
		memset(m.memory->ram + IMAGE, 0, ROWS * ROW_BYTES);
		TOOL(0x3a04, (uint32_t)(origin_h + 6), (uint32_t)(origin_v + 20));
		TOOL(0xa404, character);
		if (character == 0x20)
			continue;
		memcpy(images[last], m.memory->ram + IMAGE, sizeof(images[0]));
		bool empty = true;
		for (unsigned i = 0; empty && i < sizeof(images[0]); ++i)
			empty = !images[last][i];
		CHECK(!empty);
		for (uint32_t i = 0; i < last; ++i)
			CHECK(memcmp(images[i], images[last], sizeof(images[0])));
		++last;
	}
}

static void buffers(void)
{
	uint8_t first[8], second[8];
	TOOL(0xcd04, DATA);
	CHECK(get_word(DATA) == 160 && get_word(DATA + 2) == 16 && get_word(DATA + 6) == 0);
	iigs_guest_read(m.memory, DATA, first, 8);
	TOOL(0xcc04, 320, 40, 50);
	TOOL(0xcd04, DATA + 8);
	CHECK(get_word(DATA + 8) == 320 && get_word(DATA + 10) == 40 && get_word(DATA + 14) == 50);
	TOOL(0xd704, 400, 60);
	CHECK(tool_error == 0);
	TOOL(0xce04, DATA);
	TOOL(0xcd04, DATA + 16);
	iigs_guest_read(m.memory, DATA + 16, second, 8);
	CHECK(!memcmp(first, second, 8));
}

/* What FindFontStats and InstallWithStats write */
static uint32_t record_id(void)
{
	return iigs_read(m.memory->ram + TARGET, 4);
}

static unsigned record_stats(void)
{
	return (unsigned)guest_word(TARGET + 4);
}

static uint32_t port_font(void)
{
	return iigs_read(m.memory->ram + port + PORT_FONT, 4);
}

static void fonts(void)
{
	enum { SYSTEM = 0x0800fffe, GENEVA_12 = 0x0c000003, COURIER_10 = 0x0a000016, OWN = 0x5000 };
	uint32_t rom = TOOL(0xb304), address, size;
	open_port(false, 0, 0);
	CHECK(rom && port_font() == rom && TOOL(0x061b) == 0);
	TOOL(0x091b, 0);
	CHECK(tool_error == 0x1b03);
	TOOL(0x051b);
	CHECK(tool_error == 0);
	TOOL(0x021b, m.id, 0x1000);
	CHECK(tool_error == 0 && TOOL(0x061b) != 0 && TOOL(0x041b) == 0x0302 && TOOL(0x191b) == SYSTEM && TOOL(0x1a1b) == SYSTEM);
	TOOL(0x021b, m.id, 0x1000);
	CHECK(tool_error == 0x1b01);
	TOOL(0x051b);
	CHECK(tool_error == 0x1b02);

	/* families: each is found by its position, its number and its name */
	unsigned count = TOOL(0x091b, 0);
	CHECK(count > 10);
	for (unsigned i = 1; i <= count; ++i) {
		uint32_t family = TOOL(0x0a1b, 0, i, NAME);
		CHECK(family != 0xffff && m.memory->ram[NAME] > 0 && TOOL(0x0c1b, NAME) == family);
		CHECK(TOOL(0x0b1b, family, NAME + 32) == 0 && !memcmp(m.memory->ram + NAME, m.memory->ram + NAME + 32, m.memory->ram[NAME] + 1u));
	}
	CHECK(TOOL(0x0a1b, 0, count + 1, NAME) == 0xffff);
	iigs_guest_write(m.memory, NAME, "\x06Geneva\x04Mine", 12);
	CHECK(TOOL(0x0c1b, NAME) == 3 && TOOL(0x0c1b, NAME + 7) == 0xffff && TOOL(0x0b1b, OWN, NAME + 32) == 0x8000);

	/* a font of Darling's becomes one of the guest's, once */
	TOOL(0x1c1b, GENEVA_12, 0, TARGET);
	uint32_t geneva = port_font();
	CHECK(tool_error == 0 && record_id() == GENEVA_12 && record_stats() == 1 && geneva != rom && TOOL(0x1a1b) == GENEVA_12);
	CHECK(iigs_guest_block(&qd, geneva, &address, &size) && guest_word(address + 2) == 3 && guest_word(address + 6) == 12);
	CHECK(TOOL(0x9b04) == 0 && TOOL(0xd304) == 12);
	TOOL(0x9604, TARGET);
	CHECK(get_word(TARGET) == guest_word(address + 12 + 18) && get_word(TARGET) > 7);
	/* spaces, with a line below them */
	iigs_guest_write(m.memory, NAME, "\x04    ", 5);
	TOOL(0x9c04, 0);
	TOOL(0xa004, 0xffff);
	TOOL(0xa204, 0);
	for (unsigned face = 0; face < 8; face += 4) {
		unsigned ink = 0;
		memset(m.memory->ram + IMAGE, 0, ROWS * ROW_BYTES);
		TOOL(0x9a04, face);
		TOOL(0x3a04, 6, 20);
		TOOL(0xa504, NAME);
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				ink += pixel(IMAGE, x, y) != 0;
		CHECK(face ? ink && pixel(IMAGE, 8, 21) : !ink);
	}
	TOOL(0x9a04, 0);
	TOOL(0x0e1b, SYSTEM, 0);
	CHECK(port_font() == rom);
	TOOL(0x0e1b, GENEVA_12, 0);
	CHECK(port_font() == geneva);
	/* the style is asked for and the plain font is the nearest */
	TOOL(0x1c1b, GENEVA_12 | 0x10000, 0, TARGET);
	CHECK(record_id() == GENEVA_12 && TOOL(0x1a1b) == (GENEVA_12 | 0x10000) && TOOL(0x9b04) == 1);

	/* only what is in memory, and everything */
	CHECK(TOOL(0x101b, 0xffff, 0x1d) == 2 && TOOL(0x101b, 0xffff, 0x1c) > 20);
	TOOL(0x111b, 0xffff, 0x1d, 2, TARGET);
	CHECK(record_id() == GENEVA_12 && record_stats() == 1);
	TOOL(0x111b, 0xffff, 0x1d, 3, TARGET);
	CHECK(tool_error == 0 && record_id() == 0 && record_stats() == 0x8000);
	TOOL(0x111b, COURIER_10, 0, 1, TARGET);
	CHECK(record_id() == COURIER_10 && record_stats() == 0);
	TOOL(0x0f1b, COURIER_10, 0x10);
	CHECK(tool_error == 0x1b06);
	TOOL(0x121b, COURIER_10, 0, 1, TARGET);
	CHECK(record_id() == COURIER_10 && record_stats() == 1 && TOOL(0x1a1b) == COURIER_10);
	TOOL(0x0f1b, COURIER_10, 0x10);
	TOOL(0x111b, COURIER_10, 1, 1, TARGET);
	CHECK(tool_error == 0 && record_stats() == 0x11);
	static const struct { uint32_t id; uint16_t error; } bad[] = {{SYSTEM, 0x1b07}, {0x0c00ffff, 0x1b08}, {0x00000003, 0x1b09},
		{0x0c000000 | OWN, 0x1b05}};
	for (unsigned i = 0; i < 4; ++i) {
		TOOL(0x0f1b, bad[i].id, 0x10);
		CHECK(tool_error == bad[i].error);
	}

	/* a family and two fonts of the program: the size asked for, else twice it, half of it, the next larger one */
	TOOL(0x0d1b, OWN, NAME + 7);
	CHECK(tool_error == 0 && TOOL(0x0c1b, NAME + 7) == OWN && TOOL(0x0b1b, OWN, 0) == 0x24);
	CHECK(TOOL(0x091b, 0x20) == count && TOOL(0x091b, 0) == count + 1);
	uint32_t handles[2];
	CHECK(iigs_guest_block(&qd, geneva, &address, &size));
	for (unsigned i = 0; i < 2; ++i) {
		uint32_t copy, room;
		uint8_t own_size[2];
		CHECK(iigs_mm_allocate(m.mm, size, m.id, 0, 0, &handles[i]) == 0 && iigs_guest_block(&qd, handles[i], &copy, &room));
		memcpy(m.memory->ram + copy, m.memory->ram + address, size);
		iigs_write(own_size, 2, OWN);
		iigs_guest_write(m.memory, copy + 2, own_size, 2);
		iigs_write(own_size, 2, i ? 20 : 12);
		iigs_guest_write(m.memory, copy + 6, own_size, 2);
		TOOL(0x141b, handles[i], 0);
		CHECK(tool_error == 0 && port_font() == handles[i] && TOOL(0x1a1b) == ((i ? 20u : 12u) << 24 | OWN));
	}
	static const struct { unsigned asked, given; } sizes[] = {{12, 0}, {20, 1}, {10, 1}, {24, 0}, {6, 0}, {14, 1}, {40, 1}, {9, 0}};
	for (unsigned i = 0; i < 8; ++i) {
		TOOL(0x0e1b, sizes[i].asked << 24 | OWN, 0);
		CHECK(tool_error == 0 && port_font() == handles[sizes[i].given]);
	}
	/* no such family */
	TOOL(0x0e1b, 0x0c000000 | (OWN + 1), 0);
	CHECK(tool_error == 0 && port_font() == rom);

	/* another system font; the port keeps its own */
	TOOL(0x181b, GENEVA_12);
	CHECK(tool_error == 0 && TOOL(0x191b) == GENEVA_12 && TOOL(0xb304) == geneva && port_font() == rom);
	TOOL(0x181b, 0x0c000000 | (OWN + 1));
	CHECK(tool_error == 0x1b05 && TOOL(0x191b) == GENEVA_12);
	TOOL(0x131b);
	CHECK(port_font() == geneva);
	close_port();
	TOOL(0x031b);
	CHECK(tool_error == 0 && TOOL(0xb304) == rom && TOOL(0x061b) == 0);
	TOOL(0x031b);
	CHECK(tool_error == 0x1b03);
}

/* A font file: the name of the family, then size bytes of a font whose header gets the family and the point size */
static void font_file(int folder, const char *name, const char *family_name, unsigned family, unsigned points, uint8_t *font, size_t size)
{
	int fd = openat(folder, name, O_WRONLY | O_CREAT | O_EXCL, 0600);
	uint8_t length = (uint8_t)strlen(family_name);
	iigs_write(font + 2, 2, family);
	iigs_write(font + 4, 2, 0);
	iigs_write(font + 6, 2, points);
	CHECK(fd >= 0 && write(fd, &length, 1) == 1 && write(fd, family_name, length) == length && write(fd, font, size) == (ssize_t)size);
	close(fd);
}

static void font_files(void)
{
	static const char *const names[] = {"Filed.12,C80000", "FILED.20,C80000", "Geneva.14,c80000", "Short,C80000", "Offset,C80000", "Empty,C80000",
		"Aux,C80001", "Text,040000"};
	enum { FILED = 0x4100, GENEVA_14 = 0x0e000003, GENEVA_12 = 0x0c000003 };
	char root[] = "/tmp/iigs-fonts-XXXXXX";
	uint32_t address, size, count;
	CHECK(mkdtemp(root));
	int volume = open(root, O_RDONLY | O_DIRECTORY);
	CHECK(volume >= 0 && !mkdirat(volume, "System", 0700) && !mkdirat(volume, "System/Fonts", 0700));
	int folder = openat(volume, "System/Fonts", O_RDONLY | O_DIRECTORY);
	CHECK(folder >= 0 && (dispatch.os = iigs_os_create()) && !iigs_os_register_volume(dispatch.os, "Start", root, false) &&
		!iigs_os_set_program(dispatch.os, ":Start:Test"));
	open_port(false, 0, 0);
	/* The folder has nothing yet. */
	TOOL(0x021b, m.id, 0x1000);
	CHECK(tool_error == 0);
	count = TOOL(0x091b, 0);
	TOOL(0x0e1b, GENEVA_12, 0);
	CHECK(iigs_guest_block(&qd, port_font(), &address, &size));
	uint8_t *font = malloc(size), *wrong = malloc(size);
	CHECK(font && wrong);
	memcpy(font, m.memory->ram + address, size);
	TOOL(0x031b);

	font_file(folder, names[0], "Filed", FILED, 12, font, size);
	font_file(folder, names[1], "Filed", FILED, 20, font, size);
	font_file(folder, names[2], "Geneva", 3, 14, font, size);
	font_file(folder, names[3], "Short", 0x4101, 12, font, size - 1);
	memcpy(wrong, font, size);
	iigs_write(wrong, 2, 0xffff);
	font_file(folder, names[4], "Offset", 0x4102, 12, wrong, size);
	font_file(folder, names[5], "", 0x4103, 12, font, size);
	font_file(folder, names[6], "Aux", 0x4104, 12, font, size);
	font_file(folder, names[7], "Text", 0x4105, 12, font, size);
	TOOL(0x021b, 0, 0x1000);
	CHECK(tool_error == 0x0207 && TOOL(0x061b) == 0);
	TOOL(0x021b, m.id, 0x1000);
	CHECK(tool_error == 0 && TOOL(0x091b, 0) == count + 1 && TOOL(0x091b, 0x20) == count + 1);
	iigs_guest_write(m.memory, NAME, "\x05" "Filed", 6);
	CHECK(TOOL(0x0c1b, NAME) == FILED && TOOL(0x0b1b, FILED, 0) == 0);
	for (unsigned family = 0x4101; family < 0x4106; ++family)
		CHECK(TOOL(0x0b1b, family, 0) == 0x8000);

	/* It is in memory when it is needed, and not before. */
	TOOL(0x111b, 12u << 24 | FILED, 0, 1, TARGET);
	CHECK(record_id() == (12u << 24 | FILED) && record_stats() == 0 && TOOL(0x101b, FILED, 0x18) == 2 && TOOL(0x101b, FILED, 0x19) == 0);
	TOOL(0x0f1b, 12u << 24 | FILED, 0x10);
	CHECK(tool_error == 0x1b06);
	TOOL(0x1c1b, 12u << 24 | FILED, 0, TARGET);
	CHECK(tool_error == 0 && record_stats() == 1 && iigs_guest_block(&qd, port_font(), &address, &count) && count == size);
	iigs_write(font + 2, 2, FILED);
	iigs_write(font + 6, 2, 12);
	CHECK(!memcmp(m.memory->ram + address, font, size) && TOOL(0x101b, FILED, 0x19) == 1);
	TOOL(0x1c1b, 10u << 24 | FILED, 0, TARGET);
	CHECK(record_id() == (20u << 24 | FILED));
	/* The file's font counts before Darling's of the same size, and Darling has the others. */
	TOOL(0x1c1b, GENEVA_14, 0, TARGET);
	CHECK(iigs_guest_block(&qd, port_font(), &address, &count) && count == size && record_id() == GENEVA_14);
	TOOL(0x1c1b, 0x12000003, 0, TARGET);
	CHECK(record_id() == 0x12000003 && iigs_guest_block(&qd, port_font(), &address, &count) && count != size);
	/* A file that has gone */
	TOOL(0x031b);
	TOOL(0x021b, m.id, 0x1000);
	CHECK(tool_error == 0 && !unlinkat(folder, names[0], 0));
	uint32_t before = port_font();
	TOOL(0x0e1b, 12u << 24 | FILED, 0);
	CHECK(tool_error == 0x46 && port_font() == before);
	TOOL(0x031b);
	CHECK(tool_error == 0);
	close_port();
	for (unsigned i = 1; i < sizeof(names) / sizeof(*names); ++i)
		CHECK(!unlinkat(folder, names[i], 0));
	CHECK(!unlinkat(volume, "System/Fonts", AT_REMOVEDIR) && !unlinkat(volume, "System", AT_REMOVEDIR) && !rmdir(root));
	close(folder);
	close(volume);
	iigs_os_destroy(dispatch.os);
	dispatch.os = NULL;
	free(font);
	free(wrong);
}

/* CopyPixels in the same size, twice and half of it, with and without clipping */
static void copied_pixels(void)
{
	static struct image source;
	for (unsigned round = 0; round < 90; ++round) {
		int scale = (int)(round % 3), wide = 2 * (1 + (int)any(12)), high = 2 * (1 + (int)any(8));
		int left = (int)any(20), top = (int)any(10), to_left = (int)any(30) - 4, to_top = (int)any(20) - 4;
		int to_wide = scale == 1 ? 2 * wide : scale == 2 ? wide / 2 : wide, to_high = scale == 1 ? 2 * high : scale == 2 ? high / 2 : high;
		unsigned mode = modes[any(8)];
		bool other = any(2);
		fresh_image();
		random_image(SOURCE);
		read_image(SOURCE, &source);
		random_clip();
		set_loc(LOC, SOURCE, 0, 0);
		/* The other image is the port's with another corner, so it is not the port's record. */
		set_loc(LOC + 16, IMAGE, origin_v + other, origin_h);
		if (other)
			limited = false;
		WORDS(DATA + 8, top, left, top + high, left + wide);
		WORDS(DATA + 16, origin_v + to_top + other, origin_h + to_left, origin_v + to_top + to_high + other, origin_h + to_left + to_wide);
		TOOL(0x0912, LOC, LOC + 16, DATA + 8, DATA + 16, mode, 0);
		CHECK(tool_error == 0);
		for (int y = 0; y < to_high; ++y)
			for (int x = 0; x < to_wide; ++x) {
				int h = origin_h + to_left + x, v = origin_v + to_top + y;
				if (!allowed(h, v))
					continue;
				uint8_t *at = &want.value[v - origin_v][h - origin_h];
				*at = (uint8_t)combine(mode, source.value[top + y * high / to_high][left + x * wide / to_wide], *at);
			}
		same_image("CopyPixels", scale);
	}
}

static void icons(void)
{
	enum { HIGH = 9, ACROSS = 13, ROW = 7, SIZE = HIGH * ROW };
	for (unsigned round = 0; round < 64; ++round) {
		uint8_t record[8 + 2 * SIZE];
		bool color = any(2);
		unsigned mode = (round & 7) | (any(2) ? any(256) << 8 : 0);
		int left = origin_h + (int)any(30) - 5, top = origin_v + (int)any(30) - 4;
		const uint16_t head[4] = {color ? 0x8000 : 0, SIZE, HIGH, ACROSS};
		for (unsigned i = 0; i < 4; ++i)
			iigs_write(record + 2 * i, 2, head[i]);
		for (unsigned i = 0; i < 2 * SIZE; ++i)
			record[8 + i] = (uint8_t)any(256);
		iigs_guest_write(m.memory, DATA + 0x500, record, sizeof(record));
		fresh_image();
		random_clip();
		TOOL(0x0b12, DATA + 0x500, mode, (uint32_t)left, (uint32_t)top);
		CHECK(tool_error == 0);
		for (int y = 0; y < HIGH; ++y)
			for (int x = 0; x < ACROSS; ++x) {
				unsigned shift = x & 1 ? 0 : 4, value = record[8 + y * ROW + x / 2] >> shift & 15;
				unsigned through = record[8 + SIZE + y * ROW + x / 2] >> shift & 15, gray = (x + y) & 1 ? 15 : 0;
				value = mode & 2 ? gray : value;
				value = mode & 4 ? value & gray : value;
				if (mode & 1)
					value = !color ? value ^ 15 : value ? 0 : 15;
				if (!color && mode >> 8)
					value = (value & mode >> 12) | ((value ^ 15) & (mode >> 8 & 15));
				/* four bits of the screen: one pixel or two */
				for (unsigned part = 0; part < 4 / bits; ++part) {
					int h = left + x * (int)(4 / bits) + (int)part;
					unsigned down = 4 - bits - part * bits, most = (1u << bits) - 1, cut = through >> down & most;
					if (!allowed(h, top + y))
						continue;
					uint8_t *at = &want.value[top + y - origin_v][h - origin_h];
					*at = (uint8_t)((*at & ~cut) | (value >> down & cut));
				}
			}
		same_image("DrawIcon", (int)mode);
	}
}

/* SpecialRect: all 16 bits of both colors count, on the words of the image. */
static void framed_rectangles(void)
{
	for (unsigned round = 0; round < 40; ++round) {
		int top = origin_v + (int)any(20), left = origin_h + (int)any(20), bottom = top + 3 + (int)any(12), right = left + 6 + (int)any(20);
		unsigned colors[2] = {any(65536), any(65536)}, across = is640 ? 2 : 1;
		uint8_t patterns[2][32];
		for (unsigned i = 0; i < 64; i += 2)
			iigs_write(patterns[i / 32] + i % 32, 2, colors[i / 32]);
		memset(mask, 0xff, sizeof(mask));
		fresh_image();
		random_clip();
		box(top, left, bottom, right, 0, patterns[0]);
		box(top + 1, left + (int)across, bottom - 1, right - (int)across, 0, patterns[1]);
		TOOL(0x0c12, rectangle_at(top, left, bottom, right), colors[0], colors[1]);
		CHECK(tool_error == 0);
		same_image("SpecialRect", (int)round);
	}
}

int main(void)
{
	start_machine();
	CHECK(iigs_qd_create(&qd, m.memory, m.mm) && iigs_qd_register(&qd, &dispatch));
	iigs_managers_create(&managers, &qd);
	CHECK(!iigs_managers_register(&managers, &dispatch)); /* The Event Manager needs the tools. */
	CHECK(dispatch.tools = iigs_tools_create((struct iigs_tools_host){0}, NULL));
	CHECK(iigs_managers_register(&managers, &dispatch));
	check_rows(0x12, 10);
	check_rows(0x1b, 25);
	TOOL(0xa404, 'A');
	CHECK(tool_error == 0x0403);
	TOOL(0x0204, 0x1000, 0, 0, m.id);
	CHECK(tool_error == 0);
	TOOL(0x0212);
	CHECK(tool_error == 0 && TOOL(0x0612) != 0 && TOOL(0x0412) == 0x0303);
	buffers();
	static const struct { bool mode640; int top, left; } places[] = {{false, 0, 0}, {true, 0, 0}, {false, -7, 13}, {true, 100, -21}};
	for (unsigned i = 0; i < 4; ++i) {
		limited = false;
		open_port(places[i].mode640, places[i].top, places[i].left);
		text();
		styles();
		characters();
		widths();
		margins();
		copied_pixels();
		icons();
		framed_rectangles();
		close_port();
	}
	fonts();
	font_files();
	TOOL(0x0312);
	CHECK(TOOL(0x0612) == 0);
	TOOL(0x0304);
	CHECK(tool_error == 0);
	iigs_managers_destroy(&managers);
	iigs_qd_destroy(&qd);
	iigs_tools_destroy(dispatch.tools);
	destroy(&m);
	return 0;
}
