// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Dialog Manager: items, texts, alerts and the loop of a modal dialog, with posted keys and clicks and with routines of the program
#include "classic_desk.h"

#define RECTS (DATA + 0x20)
#define EVENT (DATA + 0x40)
#define OUT (DATA + 0x80)
#define BLOCK (DATA + 0x200)
#define TITLES (DATA + 0x800)
#define TEMPLATES (DATA + 0xc00)
#define LIST (DATA + 0x1200)
#define FILTER (DATA + 0x1300)
#define USER (DATA + 0x1380)
#define SCROLL (DATA + 0x1400)
#define SOUND (DATA + 0x1480)
#define LOG (DATA + 0x1500)
#define PROCEDURE (DATA + 0x1600)
#define ADDRESS(at) (at) & 0xff, (at) >> 8 & 0xff, (at) >> 16

static uint32_t title_at(unsigned slot, const char *text)
{
	const uint32_t address = TITLES + 0x40 * slot;
	m.memory->ram[address] = (uint8_t)strlen(text);
	memcpy(m.memory->ram + address + 1, text, strlen(text));
	return address;
}

static uint32_t template_at(unsigned slot, unsigned id, Rect rect, unsigned type, uint32_t description, unsigned value, unsigned flag)
{
	uint8_t *bytes = m.memory->ram + TEMPLATES + 0x20 * slot;
	iigs_write(bytes, 2, id);
	iigs_pack_rect(bytes + 2, &rect);
	iigs_write(bytes + 0x0a, 2, type);
	iigs_write(bytes + 0x0c, 4, description);
	iigs_write(bytes + 0x10, 2, value);
	iigs_write(bytes + 0x12, 2, flag);
	iigs_write(bytes + 0x14, 4, 0);
	return TEMPLATES + 0x20 * slot;
}

static void routines(void)
{
	/* The filter says item 7 for the key f, and lets the rest pass. */
	static const uint8_t filter[] = {0x3b, 0x5b, 0xa7, 8, 0xc9, 3, 0, 0xd0, 25, 0xa0, 2, 0, 0xb7, 8, 0x29, 0xff, 0, 0xc9, 'f', 0, 0xd0, 12,
		0xa9, 7, 0, 0x87, 4, 0xa9, 1, 0, 0x85, 16, 0x80, 5, 0xa9, 0, 0, 0x85, 16, 0xa5, 2, 0x85, 14, 0xa5, 1, 0x85, 13, 0x3b, 0x18, 0x69, 12, 0,
		0x1b, 0x6b};
	/* The item's routine adds its number to a sum, and the dialog is left at LOG + 2. */
	static const uint8_t user[] = {0x3b, 0x5b, 0xa5, 4, 0x18, 0x6f, ADDRESS(LOG), 0x8f, ADDRESS(LOG), 0xa5, 6, 0x8f, ADDRESS(LOG + 2),
		0xa5, 2, 0x85, 8, 0xa5, 1, 0x85, 7, 0x3b, 0x18, 0x69, 6, 0, 0x1b, 0x6b};
	/* The scroll bar's routine answers with ten times the command, and adds 1 to the word at LOG + 8. */
	static const uint8_t scroll[] = {0x3b, 0x5b, 0xaf, ADDRESS(LOG + 8), 0x1a, 0x8f, ADDRESS(LOG + 8), 0xa5, 10, 0x0a, 0x85, 12, 0x0a, 0x0a,
		0x18, 0x65, 12, 0x85, 12, 0xa5, 2, 0x85, 10, 0xa5, 1, 0x85, 9, 0x3b, 0x18, 0x69, 8, 0, 0x1b, 0x6b};
	/* The sound's routine keeps the last number, and one more for each call. */
	static const uint8_t sound[] = {0x3b, 0x5b, 0xa5, 4, 0x8f, ADDRESS(LOG + 4), 0xaf, ADDRESS(LOG + 6), 0x1a, 0x8f, ADDRESS(LOG + 6),
		0xa5, 2, 0x85, 4, 0xa5, 1, 0x85, 3, 0x3b, 0x1a, 0x1a, 0x1b, 0x6b};
	/* A definition procedure that answers 0 to everything */
	static const uint8_t procedure[] = {0xa9, 0, 0, 0x83, 14, 0x83, 16, 0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11, 0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x6b};
	memcpy(m.memory->ram + FILTER, filter, sizeof(filter));
	memcpy(m.memory->ram + USER, user, sizeof(user));
	memcpy(m.memory->ram + SCROLL, scroll, sizeof(scroll));
	memcpy(m.memory->ram + SOUND, sound, sizeof(sound));
	memcpy(m.memory->ram + PROCEDURE, procedure, sizeof(procedure));
}

static bool text_is(uint32_t dialog, unsigned id, const char *text)
{
	TOOL(0x1f15, dialog, id, OUT);
	const uint8_t *have = m.memory->ram + OUT;
	const bool good = !tool_error && *have == strlen(text) && !memcmp(have + 1, text, *have);
	if (!good)
		fprintf(stderr, "text %u: \"%.*s\", not \"%s\"\n", id, *have, have + 1, text);
	return good;
}

/* The modifiers of a posted key are in its high word. */
static void key(uint8_t character, unsigned modifiers)
{
	TOOL(0x1406, 3, (uint32_t)modifiers << 16 | character);
	CHECK(!tool_error);
}

/* The button goes down and up in the coordinates of a dialog. */
static void click(uint32_t dialog, int x, int y)
{
	const Point where = {.v = (short)(y - get_word(dialog + PORT_BOUNDS)), .h = (short)(x - get_word(dialog + PORT_BOUNDS + 2))};
	TOOL(0x1506, 0xffff, 0);
	CHECK(!TOOL(0x1406, 1, 0) && !TOOL(0x1406, 2, 0));
	managers.events.queue[0].where = managers.events.queue[1].where = where;
}

static bool ink(uint32_t window, Rect rect)
{
	const unsigned white = desk_width == 640 ? 3 : 15;
	const int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS);
	for (int v = rect.top; v < rect.bottom; ++v)
		for (int h = rect.left; h < rect.right; ++h)
			if (pixel_of(x + h, y + v) != white)
				return true;
	return false;
}

static void put_list(uint32_t address, const uint32_t *items, unsigned count)
{
	for (unsigned i = 0; i < count; ++i)
		put(address + 4 * i, 4, items[i]);
	put(address + 4 * count, 4, 0);
}

static uint32_t build(void)
{
	WORDS(LIST, 40, 20, 180, 290, 1, 0x77, 0);
	const uint32_t items[] = {
		template_at(0, 1, (Rect){110, 170, 124, 240}, 10, title_at(0, "OK"), 0, 0),
		template_at(1, 2, (Rect){110, 80, 124, 150}, 10, title_at(1, "Cancel"), 0, 0),
		template_at(2, 3, (Rect){5, 60, 32, 260}, 0x800f, title_at(2, "Save ^0?\rand ^1"), 0x55, 0),
		template_at(3, 4, (Rect){40, 60, 53, 200}, 17, title_at(3, "Untitled"), 15, 0),
		template_at(4, 5, (Rect){60, 60, 73, 200}, 0x8011, 0, 5, 0),
		template_at(5, 6, (Rect){80, 60, 92, 160}, 11, title_at(4, "Check"), 1, 0),
		template_at(6, 7, (Rect){80, 170, 92, 200}, 20, USER, 0x66, 0),
		template_at(7, 8, (Rect){5, 262, 100, 270}, 13, SCROLL, 0, 3)};
	put_list(LIST + 14, items, 8);
	const uint32_t dialog = TOOL(0x3215, LIST);
	CHECK(dialog && !tool_error && TOOL(0x290e, dialog) == 0x77);
	return dialog;
}

static void items(uint32_t dialog)
{
	const uint8_t *ram = m.memory->ram;
	unsigned id = TOOL(0x2a15, dialog);
	for (unsigned i = 1; i <= 8; ++i) {
		CHECK(id == i);
		id = TOOL(0x2b15, dialog, id);
	}
	CHECK(id == 0);
	/* The type only changes between enabled and disabled. */
	CHECK(TOOL(0x2615, dialog, 3) == 0x800f && TOOL(0x2615, dialog, 4) == 17);
	TOOL(0x3915, dialog, 4);
	CHECK(TOOL(0x2615, dialog, 4) == 0x8011);
	TOOL(0x3a15, dialog, 4);
	CHECK(TOOL(0x2615, dialog, 4) == 17);
	TOOL(0x2715, 0x800b, dialog, 4);
	CHECK(TOOL(0x2615, dialog, 4) == 0x8011);
	TOOL(0x2715, 11, dialog, 4);
	CHECK(TOOL(0x2615, dialog, 4) == 17);
	static const uint16_t finders[] = {0x0e15, 0x1e15, 0x2215, 0x2315, 0x2615, 0x2e15, 0x3915, 0x3a15};
	for (unsigned i = 0; i < sizeof(finders) / sizeof(*finders); ++i)
		CHECK(TOOL(finders[i], dialog, 99) == 0 && tool_error == 0x150c);
	TOOL(0x2115, dialog, 99, 0, 0);
	CHECK(!tool_error && TOOL(0x2b15, dialog, 99) == 0 && !tool_error);
	/* values: that of a control, and the program's word */
	CHECK(TOOL(0x2e15, dialog, 6) == 1 && TOOL(0x2e15, dialog, 3) == 0x55 && TOOL(0x2e15, dialog, 7) == 0x66);
	const uint32_t check = TOOL(0x1e15, dialog, 6);
	CHECK(check && TOOL(0x1a10, check) == 1);
	TOOL(0x2f15, 0, dialog, 6);
	CHECK(TOOL(0x1a10, check) == 0 && TOOL(0x2e15, dialog, 6) == 0);
	/* The routine gave a view of 10, a size of 20 and a value of 30, for which the size grows. */
	const uint32_t bar = TOOL(0x1e15, dialog, 8);
	CHECK(TOOL(0x1c10, bar) == (10u << 16 | 40) && TOOL(0x2e15, dialog, 8) == 30);
	/* texts */
	CHECK(text_is(dialog, 3, "Save ^0?\rand ^1") && text_is(dialog, 4, "Untitled") && text_is(dialog, 5, ""));
	TOOL(0x1f15, dialog, 1, OUT);
	CHECK(tool_error == 0x150a);
	TOOL(0x2015, dialog, 1, OUT);
	CHECK(tool_error == 0x150a);
	TOOL(0x2015, dialog, 5, title_at(6, "much too long"));
	CHECK(text_is(dialog, 5, "much "));
	TOOL(0x2015, dialog, 3, title_at(7, "Other ^2"));
	CHECK(text_is(dialog, 3, "Other ^2"));
	/* places */
	TOOL(0x2815, dialog, 4, OUT);
	CHECK(get_word(OUT) == 40 && get_word(OUT + 2) == 60 && get_word(OUT + 4) == 53 && get_word(OUT + 6) == 200);
	const int x = -get_word(dialog + PORT_BOUNDS + 2), y = -get_word(dialog + PORT_BOUNDS);
	CHECK(x == 20 && y == 40 && TOOL(0x2415, dialog, (uint32_t)(x + 100) << 16 | (uint32_t)(y + 115)) == 2);
	CHECK(TOOL(0x2415, dialog, (uint32_t)(x + 70) << 16 | (uint32_t)(y + 45)) == 4);
	CHECK(TOOL(0x2415, dialog, (uint32_t)(x + 5) << 16 | (uint32_t)(y + 135)) == 0 && TOOL(0x2415, dialog, 5) == 0);
	WORDS(RECTS, 42, 64, 55, 190);
	TOOL(0x2915, dialog, 4, RECTS);
	const uint32_t line = get_long(get_long(TOOL(0x1e15, dialog, 4)) + 0x1c);
	/* LineEdit has what is inside the frame, and the text is halfway between its lines. */
	CHECK(get_word(get_long(line) + 8) == 44 && get_word(get_long(line) + 0x16) == 190 - 3 * desk_width / 320);
	WORDS(RECTS, 40, 60, 53, 200);
	TOOL(0x2915, dialog, 4, RECTS);
	/* the default button */
	CHECK(TOOL(0x3715, dialog) == 1);
	TOOL(0x3815, 2, dialog);
	CHECK(TOOL(0x3715, dialog) == 2 && (ram[get_long(TOOL(0x1e15, dialog, 2)) + 0x10] & 3) == 1 && !(ram[get_long(TOOL(0x1e15, dialog, 1)) + 0x10] & 3));
	TOOL(0x3815, 99, dialog);
	CHECK(TOOL(0x3715, dialog) == 0);
	TOOL(0x3815, 1, dialog);
	/* a new item */
	WORDS(RECTS, 95, 60, 0, 0);
	TOOL(0x0d15, dialog, 20, RECTS, 12, title_at(8, "Radio"), 1, 0, 0);
	CHECK(!tool_error && TOOL(0x2b15, dialog, 8) == 20 && TOOL(0x2e15, dialog, 20) == 1);
	TOOL(0x2815, dialog, 20, OUT);
	CHECK(get_word(OUT + 4) > 95 && get_word(OUT + 6) > 70);
	TOOL(0x0e15, dialog, 20);
	CHECK(!tool_error && TOOL(0x2b15, dialog, 8) == 0 && !ink(dialog, (Rect){95, 60, 107, 160}));
	/* no such types, icons and pictures among them, no dialog, and no ID */
	static const uint16_t none[] = {0, 9, 18, 19, 23};
	for (unsigned i = 0; i < sizeof(none) / sizeof(*none); ++i) {
		TOOL(0x0d15, dialog, 21, RECTS, none[i], 0, 0, 0, 0);
		CHECK(tool_error == 0x150a);
	}
	TOOL(0x0d15, dialog + 2, 21, RECTS, 12, 0, 0, 0, 0);
	CHECK(tool_error == 0x150b);
	TOOL(0x0d15, dialog, 0, RECTS, 12, 0, 0, 0, 0);
	CHECK(tool_error == 0x150b);
	/* the program's controls */
	put(BLOCK, 4, PROCEDURE);
	put(BLOCK + 4, 4, 0x123456);
	WORDS(BLOCK + 8, 0x77, 0x55);
	WORDS(RECTS, 95, 60, 107, 160);
	TOOL(0x0d15, dialog, 21, RECTS, 21, BLOCK, 3, 0, 0);
	CHECK(!tool_error);
	uint32_t record = get_long(TOOL(0x1e15, dialog, 21));
	CHECK((get_long(record + 0x14) & 0xffffff) == PROCEDURE && get_long(record + 0x1c) == 0x123456 && get_word(record + 0x12) == 3);
	TOOL(0x0d15, dialog, 22, RECTS, 14, PROCEDURE, 4, 0, 0);
	record = get_long(TOOL(0x1e15, dialog, 22));
	CHECK((get_long(record + 0x14) & 0xffffff) == PROCEDURE && TOOL(0x2e15, dialog, 22) == 4);
	TOOL(0x0e15, dialog, 21);
	TOOL(0x0e15, dialog, 22);
}

/* The frame of a line of text is on the edge of its rectangle, with vertical lines of 2 pixels in 640 mode, and the text is whole inside. */
static void frames_of_lines(uint32_t dialog)
{
	const short across = (short)(desk_width / 320), x = (short)-get_word(dialog + PORT_BOUNDS + 2), y = (short)-get_word(dialog + PORT_BOUNDS);
	CHECK(ink(dialog, (Rect){40, 190, 41, 191}) && ink(dialog, (Rect){52, 190, 53, 191}) && !ink(dialog, (Rect){41, 180, 52, 190}) &&
		!ink(dialog, (Rect){37, 60, 40, 200}) && !ink(dialog, (Rect){53, 60, 56, 200}));
	CHECK(ink(dialog, (Rect){45, 60, 46, 61}) && ink(dialog, (Rect){45, (short)(59 + across), 46, (short)(60 + across)}) &&
		!ink(dialog, (Rect){45, (short)(60 + across), 46, (short)(60 + 3 * across)}));
	Rect text = {(short)(y + 41), (short)(x + 60 + 3 * across), (short)(y + 52), (short)(x + 190)};
	text = ink_bounds(text);
	CHECK(text.top == y + 42 && text.bottom == y + 50 && text.left == x + 60 + 3 * across);
}

static void drawing(uint32_t dialog)
{
	WORDS(LOG, 0, 0, 0, 0);
	TOOL(0x1b15, title_at(9, "that"), title_at(10, "this"), title_at(11, "the third"), 0);
	title_at(11, "XXXXXXXXX");
	TOOL(0x1615, dialog);
	CHECK(get_word(LOG) == 7 && get_word(LOG + 2) == (int16_t)dialog);
	CHECK(ink(dialog, (Rect){5, 60, 17, 200}) && ink(dialog, (Rect){110, 170, 124, 240}));
	TOOL(0x1b04, dialog);
	CHECK(iigs_guest_write(m.memory, OUT, "Other the third", 15));
	const int width = (int)TOOL(0xab04, OUT, 15);
	CHECK(ink(dialog, (Rect){5, (short)(60 + width - 5), 17, (short)(60 + width)}) && !ink(dialog, (Rect){5, (short)(60 + width), 17, 255}));
	/* The outline of the default button lies outside of it, and goes when another is the default. */
	const Rect left = {113, desk_width == 640 ? 166 : 168, 120, desk_width == 640 ? 168 : 169};
	CHECK(ink(dialog, left) && !ink(dialog, (Rect){113, 77, 120, 79}));
	TOOL(0x3815, 2, dialog);
	CHECK(!ink(dialog, left) && ink(dialog, (Rect){113, desk_width == 640 ? 76 : 78, 120, desk_width == 640 ? 78 : 79}));
	TOOL(0x3815, 1, dialog);
	CHECK(ink(dialog, left) && !ink(dialog, (Rect){113, 70, 120, 79}));
	frames_of_lines(dialog);
	TOOL(0x2215, dialog, 3);
	CHECK(!ink(dialog, (Rect){5, 60, 32, 200}));
	TOOL(0x2315, dialog, 3);
	CHECK(ink(dialog, (Rect){5, 60, 32, 200}));
	TOOL(0x2215, dialog, 1);
	CHECK(!ink(dialog, (Rect){105, 160, 129, 250}));
	TOOL(0x2315, dialog, 1);
	CHECK(ink(dialog, (Rect){110, 170, 124, 240}) && ink(dialog, left));
	/* A long text has its length as its value, and only the second kind wraps. */
	CHECK(iigs_guest_write(m.memory, BLOCK, "one two three ^1 and more", 25));
	WORDS(RECTS, 95, 5, 139, 60);
	TOOL(0x0d15, dialog, 30, RECTS, 22, BLOCK, 25, 0, 0);
	CHECK(!tool_error);
	TOOL(0x2f15, 25, dialog, 30);
	CHECK(ink(dialog, (Rect){106, 5, 120, 60}) && TOOL(0x2e15, dialog, 30) == 25);
	TOOL(0x2f15, 3, dialog, 30);
	CHECK(ink(dialog, (Rect){95, 5, 106, 60}) && !ink(dialog, (Rect){107, 5, 120, 60}));
	TOOL(0x0e15, dialog, 30);
	TOOL(0x0d15, dialog, 30, RECTS, 16, BLOCK, 25, 0, 0);
	TOOL(0x2f15, 25, dialog, 30);
	CHECK(ink(dialog, (Rect){95, 5, 106, 60}) && !ink(dialog, (Rect){107, 5, 120, 60}) && !ink(dialog, (Rect){95, 60, 106, 70}));
	TOOL(0x0e15, dialog, 30);
	CHECK(!ink(dialog, (Rect){95, 5, 139, 60}));
	/* UpdateDialog draws in the region only. */
	TOOL(0x1b04, dialog);
	WORDS(RECTS, 0, 0, 140, 260);
	TOOL(0x5504, RECTS);
	CHECK(!ink(dialog, (Rect){0, 0, 140, 260}));
	const uint32_t region = TOOL(0x6704);
	WORDS(RECTS, 100, 100, 130, 200);
	TOOL(0x6c04, region, RECTS);
	TOOL(0x2515, dialog, region);
	CHECK(ink(dialog, (Rect){110, 170, 124, 200}));
	CHECK(!ink(dialog, (Rect){110, 200, 124, 250}));
	CHECK(!ink(dialog, (Rect){0, 0, 99, 260}));
	TOOL(0x6804, region);
	TOOL(0x1615, dialog);
}

static void keys(uint32_t dialog)
{
	/* The first line has its text selected: a key replaces it. */
	key('a', 0);
	CHECK(TOOL(0x0f15, 0) == 4 && text_is(dialog, 4, "a"));
	key('b', 0);
	CHECK(TOOL(0x2c15, 0) == (11u << 16 | 4) && text_is(dialog, 4, "ab"));
	/* The next line is disabled, so that nothing is said about its keys; Return presses the default button. */
	key('\t', 0);
	key('c', 0);
	key('\r', 0);
	CHECK(TOOL(0x2c15, 0) == (2u << 16 | 1) && text_is(dialog, 5, "c") && !m.memory->ram[get_long(TOOL(0x1e15, dialog, 1)) + 0x11]);
	/* cut and paste */
	TOOL(0x2115, dialog, 4, 0, 1);
	key('x', 0x100);
	CHECK(TOOL(0x0f15, 0) == 4 && text_is(dialog, 4, "b"));
	key('v', 0x100);
	CHECK(TOOL(0x0f15, 0) == 4 && text_is(dialog, 4, "ab"));
	TOOL(0x2115, dialog, 4, 1, 32767);
	TOOL(0x1315, dialog);
	TOOL(0x1515, dialog);
	CHECK(text_is(dialog, 4, "a"));
	TOOL(0x1415, dialog);
	TOOL(0x1415, dialog);
	CHECK(text_is(dialog, 4, "abb"));
	TOOL(0x2115, dialog, 4, 0, 2);
	TOOL(0x1215, dialog);
	CHECK(text_is(dialog, 4, "b"));
	/* A hidden line gets no keys, and a Tab goes past it. */
	TOOL(0x2215, dialog, 4);
	key('q', 0);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1 && text_is(dialog, 4, "b"));
	TOOL(0x2315, dialog, 4);
	TOOL(0x2215, dialog, 5);
	key('\t', 0);
	CHECK(TOOL(0x0f15, 0) == 4);
	key('q', 0);
	CHECK(TOOL(0x0f15, 0) == 4 && text_is(dialog, 4, "q"));
	TOOL(0x2315, dialog, 5);
	/* A filter: its own item, and Return only with the standard one after it */
	key('f', 0);
	CHECK(TOOL(0x0f15, FILTER) == 7);
	key('\r', 0);
	key('f', 0);
	CHECK(TOOL(0x0f15, FILTER | 0x80000000) == 1);
	CHECK(TOOL(0x0f15, FILTER | 0x80000000) == 7);
	/* Without the standard filter Return is a key of the line, which has no use for it. */
	key('\r', 0);
	CHECK(TOOL(0x0f15, FILTER) == 4 && text_is(dialog, 4, "q"));
	/* DefaultFilter for an event of the program's */
	memset(m.memory->ram + EVENT, 0, 16);
	WORDS(EVENT, 3, '\r');
	CHECK(TOOL(0x3615, dialog, EVENT, OUT) == 0xffff && get_word(OUT) == 1);
	WORDS(EVENT, 3, 'z');
	CHECK(TOOL(0x3615, dialog, EVENT, OUT) == 0);
	/* Return does not press a button that is inactive. */
	const uint32_t button = TOOL(0x1e15, dialog, 1);
	TOOL(0x1110, 255, button);
	WORDS(EVENT, 3, '\r');
	CHECK(TOOL(0x3615, dialog, EVENT, OUT) == 0);
	TOOL(0x1110, 0, button);
}

static void clicks(uint32_t dialog)
{
	click(dialog, 100, 117);
	CHECK(TOOL(0x2c15, 0) == (2u << 16 | 2));
	click(dialog, 65, 86);
	CHECK(TOOL(0x2c15, 0) == (3u << 16 | 6) && TOOL(0x2e15, dialog, 6) == 0);
	click(dialog, 180, 86);
	CHECK(TOOL(0x2c15, 0) == (12u << 16 | 7));
	/* A click in a line makes it the one that is typed in. */
	click(dialog, 100, 66);
	key('z', 0);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1);
	TOOL(0x1f15, dialog, 5, OUT);
	CHECK(memchr(m.memory->ram + OUT + 1, 'z', m.memory->ram[OUT]) != NULL);
	click(dialog, 100, 46);
	CHECK(TOOL(0x2c15, 0) == (11u << 16 | 4));
	/* Nothing is said of a text that is disabled or of a place without items, and there is one sound for a click outside. */
	TOOL(0x0915, SOUND);
	WORDS(LOG, 0, 0, 0, 0, 0);
	click(dialog, 65, 10);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1 && get_word(LOG + 6) == 0);
	click(dialog, 5, 5);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1 && get_word(LOG + 6) == 0);
	click(dialog, -15, 5);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1 && get_word(LOG + 6) == 1 && get_word(LOG + 4) == 1);
	TOOL(0x0915, 0);
	/* the scroll bar's arrow: the routine gets command 5 and says 50 */
	click(dialog, 266, 97);
	CHECK(TOOL(0x2c15, 0) == (6u << 16 | 8) && TOOL(0x2e15, dialog, 8) == 50 && get_word(LOG + 8) == 1);
	TOOL(0x3915, dialog, 8);
	click(dialog, 266, 8);
	key('\r', 0);
	CHECK(TOOL(0x0f15, 0) == 1 && TOOL(0x2e15, dialog, 8) == 40 && get_word(LOG + 8) == 2);
	/* Of two items at a place the first one is clicked. */
	WORDS(RECTS, 80, 150, 92, 200);
	TOOL(0x0d15, dialog, 40, RECTS, 20, 0, 0, 0, 0);
	click(dialog, 180, 86);
	CHECK(TOOL(0x0f15, 0) == 7);
	click(dialog, 165, 86);
	CHECK(TOOL(0x0f15, 0) == 40);
	TOOL(0x0e15, dialog, 40);
	/* without the line that gets the keys, another one gets them */
	WORDS(RECTS, 95, 60, 107, 160);
	TOOL(0x0d15, dialog, 41, RECTS, 17, 0, 10, 0, 0);
	TOOL(0x2115, dialog, 41, 0, 0);
	TOOL(0x0e15, dialog, 41);
	key('w', 0);
	CHECK(TOOL(0x0f15, 0) == 4 && text_is(dialog, 4, "w"));
}

static void modeless(void)
{
	WORDS(RECTS, 60, 40, 120, 200);
	const uint32_t dialog = TOOL(0x0b15, RECTS, title_at(0, "Find"), 0xffffffff, 0xc0a0, 5, 0);
	CHECK(dialog && !tool_error);
	CHECK(TOOL(0x0f15, 0) == 0 && tool_error == 0x150d && TOOL(0x2c15, 0) == 0 && tool_error == 0x150d);
	WORDS(RECTS, 10, 10, 23, 100);
	TOOL(0x0d15, dialog, 9, RECTS, 17, 0, 10, 0, 0);
	memset(m.memory->ram + EVENT, 0, 16);
	WORDS(EVENT, 3, 'q');
	CHECK(TOOL(0x1015, EVENT) == 0xffff && TOOL(0x1115, EVENT, OUT, OUT + 4) == 0xffff && get_long(OUT) == dialog && get_word(OUT + 4) == 9);
	CHECK(text_is(dialog, 9, "q"));
	WORDS(EVENT, 3, 'q', 0, 0, 0, 0, 0, 0x100);
	CHECK(TOOL(0x1015, EVENT) == 0xffff && TOOL(0x1115, EVENT, OUT, OUT + 4) == 0);
	/* a click outside of it */
	WORDS(EVENT, 1, 0, 0, 0, 0, 190, 5, 0);
	CHECK(TOOL(0x1015, EVENT) == 0);
	WORDS(EVENT, 6, (int)(dialog & 0xffff), (int)(dialog >> 16));
	CHECK(TOOL(0x1015, EVENT) == 0xffff && TOOL(0x1115, EVENT, OUT, OUT + 4) == 0 && ink(dialog, (Rect){7, 7, 26, 103}));
	WORDS(EVENT, 6, 0x4242, 0);
	CHECK(TOOL(0x1015, EVENT) == 0);
	/* A dialog that is closed as a window is no dialog any more. */
	TOOL(0x0b0e, dialog);
	CHECK(TOOL(0x2a15, dialog) == 0 && !managers.dialogs.list && !managers.controls.list);
}

static void alerts(void)
{
	const uint32_t items[] = {template_at(0, 1, (Rect){60, 100, 74, 170}, 10, title_at(0, "OK"), 0, 0),
		template_at(1, 2, (Rect){60, 10, 74, 80}, 10, title_at(1, "Cancel"), 0, 0)};
	WORDS(LIST, 60, 40, 150, 240, 0x123);
	memcpy(m.memory->ram + LIST + 10, (uint8_t[]){0x01, 0x80, 0xc2, 0x83}, 4);
	put_list(LIST + 14, items, 2);
	WORDS(LOG, 0, 0, 0, 0);
	TOOL(0x0915, SOUND);
	CHECK(TOOL(0x3415) == 0);
	CHECK(TOOL(0x1715, LIST, 0) == 0xffff && TOOL(0x3415) == 0 && get_word(LOG + 4) == 1);
	key('\r', 0);
	CHECK(TOOL(0x1715, LIST, 0) == 1 && TOOL(0x3415) == 1 && get_word(LOG + 4) == 0);
	key('\r', 0);
	CHECK(TOOL(0x1a15, LIST, 0) == 2 && TOOL(0x3415) == 2 && get_word(LOG + 4) == 2);
	key('\r', 0);
	CHECK(TOOL(0x1815, LIST, 0) == 1 && TOOL(0x3415) == 3);
	key('\r', 0);
	CHECK(TOOL(0x1915, LIST, 0) == 1 && TOOL(0x3415) == 3 && get_word(LOG + 4) == 3 && get_word(LOG + 6) == 5);
	/* another alert begins at its first stage, and so does the same one after ResetAlertStage */
	WORDS(LIST + 8, 0x124);
	CHECK(TOOL(0x1715, LIST, 0) == 0xffff && TOOL(0x3415) == 0);
	TOOL(0x3515);
	CHECK(TOOL(0x1715, LIST, 0) == 0xffff && TOOL(0x3415) == 0);
	/* without a routine, Darling's beep */
	TOOL(0x0915, 0);
	key('\r', 0);
	CHECK(TOOL(0x1a15, LIST, 0) == 1 && !managers.dialogs.list && !managers.windows.list);
	/* An item that cannot be made is left out, and nothing waits for an alert without items. */
	memset(m.memory->ram + LIST + 10, 0x80, 4);
	template_at(1, 2, (Rect){60, 10, 74, 80}, 18, 0, 0, 0);
	key('\r', 0);
	CHECK(TOOL(0x1715, LIST, 0) == 1 && !tool_error);
	template_at(0, 1, (Rect){60, 10, 74, 80}, 19, 0, 0, 0);
	TOOL(0x1506, 0xffff, 0);
	CHECK(TOOL(0x1715, LIST, 0) == 0 && !managers.windows.list);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x15, 52);
	CHECK(TOOL(0x0615) == 0 && TOOL(0x0415) == 0x0303);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x0210, m.id, 0x1200);
	TOOL(0x0214, m.id, 0x1300);
	TOOL(0x0215, m.id);
	CHECK(!tool_error && TOOL(0x0615) == 0xffff);
	CHECK(TOOL(0x0f15, 0) == 0 && tool_error == 0x150d);
	routines();
	uint32_t dialog = build();
	items(dialog);
	drawing(dialog);
	keys(dialog);
	clicks(dialog);
	TOOL(0x0c15, dialog);
	CHECK(!tool_error && !managers.dialogs.list && !managers.windows.list);
	/* The next call that could close a window frees what is left of this one. */
	TOOL(0x0b0e, 0);
	CHECK(!managers.controls.list && !managers.lines.list && !managers.closed_windows);
	modeless();
	alerts();
	/* DialogShutDown takes the dialogs along. */
	CHECK(build());
	TOOL(0x0315);
	CHECK(TOOL(0x0615) == 0 && !managers.windows.list && !managers.controls.list);
	TOOL(0x0314);
	TOOL(0x0310);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
