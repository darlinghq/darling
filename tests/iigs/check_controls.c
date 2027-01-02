// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Control Manager: records, values, places and messages against plain variables, and what is drawn against the rectangles
#include "classic_desk.h"

#define RECTS (DATA + 0x20)
#define TITLES (DATA + 0x800)
#define TEMPLATES (DATA + 0xa00)
#define EVENT (DATA + 0x1200)
#define PROCEDURE (DATA + 0x1300)
#define LOG (DATA + 0x1400)
#define ACTION (DATA + 0x1380)

static uint32_t title_at(unsigned slot, const char *text)
{
	uint32_t address = TITLES + 0x40 * slot;
	m.memory->ram[address] = (uint8_t)strlen(text);
	memcpy(m.memory->ram + address + 1, text, strlen(text));
	return address;
}

static uint32_t window;

static uint32_t control(int top, int left, int bottom, int right, uint32_t title, unsigned flag, unsigned value, unsigned view, unsigned data,
	uint32_t proc)
{
	WORDS(RECTS, top, left, bottom, right);
	return TOOL(0x0910, window, RECTS, title, flag, value, view, data, proc, 0x12345678, 0);
}

static Rect rect_of(uint32_t handle)
{
	return iigs_unpack_rect(m.memory->ram + get_long(handle) + 8);
}

/* A definition procedure that writes its message and parameter down and answers with a value, and to testCtl with another */
static void definition_with(uint16_t answer, uint16_t part)
{
	const uint8_t code[] = {0xaf, LOG & 0xff, LOG >> 8 & 0xff, LOG >> 16, 0xaa, 0x18, 0x69, 8, 0, 0x8f, LOG & 0xff, LOG >> 8 & 0xff, LOG >> 16,
		0xa3, 12, 0x9f, (LOG + 2) & 0xff, LOG >> 8 & 0xff, LOG >> 16, 0xa3, 8, 0x9f, (LOG + 4) & 0xff, LOG >> 8 & 0xff, LOG >> 16,
		0xa3, 10, 0x9f, (LOG + 6) & 0xff, LOG >> 8 & 0xff, LOG >> 16,
		0xa3, 12, 0xc9, 2, 0, 0xd0, 5, 0xa9, (uint8_t)part, (uint8_t)(part >> 8), 0x80, 3, 0xa9, (uint8_t)answer, (uint8_t)(answer >> 8), 0x83, 14,
		0xa9, 0, 0, 0x83, 16, 0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11, 0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x6b};
	memcpy(m.memory->ram + PROCEDURE, code, sizeof(code));
	WORDS(LOG, 0);
}

static void definition(uint16_t answer)
{
	definition_with(answer, answer);
}

static bool logged(unsigned index, unsigned message, uint32_t param)
{
	uint32_t entry = LOG + 2 + 8 * index;
	bool good = (unsigned)get_word(LOG) >= 8 * (index + 1) && (unsigned)get_word(entry) == message && get_long(entry + 2) == param;
	if (!good)
		fprintf(stderr, "%d calls, entry %u: message %d with %#x\n", get_word(LOG) / 8, index, get_word(entry), (unsigned)get_long(entry + 2));
	return good;
}

static unsigned seed = 9;

static int random_below(int count)
{
	seed = seed * 1103515245u + 12345u;
	return (int)(seed >> 16) % count;
}

static bool blank(Rect rect)
{
	unsigned white = desk_width == 640 ? 3 : 15;
	int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS);
	for (int v = rect.top; v < rect.bottom; ++v)
		for (int h = rect.left; h < rect.right; ++h)
			if (pixel_of(x + h, y + v) != white)
				return false;
	return true;
}

/* Titles are written with the system font of the IIGS: 7 lines above the base line and 1 below, so that a button of 10 lines, as a
   program lays it out, shows all of its title. */
static void system_font(void)
{
	unsigned white = desk_width == 640 ? 3 : 15;
	int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS);
	uint32_t radio = control(60, 150, 70, 260, title_at(0, "Xp"), 9, 0, 0, 0, 0x04000000);
	CHECK(radio);
	TOOL(0x1010, window);
	int first = -1, last = -1;
	for (int v = 58; v < 73; ++v)
		for (int h = 150 + 12 * desk_width / 320; h < 260; ++h)
			if (pixel_of(x + h, y + v) != white) {
				first = first < 0 ? v : first;
				last = v;
			}
	CHECK(last - first + 1 == 8);
	TOOL(0x0a10, radio);
}

/* The ink in a rectangle of the window */
static Rect bounds_of(short top, short left, short bottom, short right)
{
	const short x = (short)-get_word(window + PORT_BOUNDS + 2), y = (short)-get_word(window + PORT_BOUNDS);
	Rect rect = {(short)(y + top), (short)(x + left), (short)(y + bottom), (short)(x + right)};
	rect = ink_bounds(rect);
	OffsetRect(&rect, (short)-x, (short)-y);
	return rect;
}

static bool is_rect(Rect rect, int top, int left, int bottom, int right)
{
	const bool good = rect.top == top && rect.left == left && rect.bottom == bottom && rect.right == right;
	if (!good)
		fprintf(stderr, "ink in %d %d %d %d, not in %d %d %d %d\n", rect.top, rect.left, rect.bottom, rect.right, top, left, bottom, right);
	return good;
}

/* The pixels of 640 mode are half as wide as those of 320 mode, so a circle, a square and an arrow have twice as many of them across. The
 * titles are whole and inside of the controls.
 */
static void shapes(void)
{
	const short across = (short)(desk_width / 320);
	const uint32_t radio = control(10, 10, 20, 150, title_at(0, "Hg"), 1, 0, 0, 0, 0x04000000),
		check = control(25, 10, 35, 150, title_at(1, "Hg"), 0, 0, 0, 0, 0x02000000),
		button = control(40, 10, 53, 150, title_at(2, "Hg"), 0, 0, 0, 0, 0);
	TOOL(0x1010, window);
	for (short top = 10; top <= 25; top += 15) {
		/* 9 lines high, and the title 12 lines' width from the left: 7 lines above the base line and 1 below. Its ink begins
		 * 1 pixel later, so that it does not touch the mark. */
		CHECK(is_rect(bounds_of(top, 10, (short)(top + 10), (short)(10 + 11 * across)), top, 10, top + 9, 10 + 9 * across));
		const Rect title = bounds_of(top, (short)(10 + 11 * across), (short)(top + 10), 150);
		CHECK(title.top == top + 1 && title.bottom == top + 9 && title.left == 11 + 12 * across);
	}
	/* the corners: open in a circle, closed in a square, and 2 pixels of a vertical line where they are half as wide */
	CHECK(blank((Rect){10, 10, 11, (short)(10 + 2 * across)}) && !blank((Rect){25, 10, 26, 11}));
	CHECK(!blank((Rect){29, (short)(9 + across), 30, (short)(10 + across)}) && blank((Rect){29, (short)(10 + across), 30, (short)(10 + 8 * across)}));
	/* A radio button and a check box that are on */
	TOOL(0x1910, 1, radio);
	TOOL(0x1910, 1, check);
	const Rect dot = bounds_of(12, (short)(10 + 2 * across), 17, (short)(10 + 7 * across));
	CHECK(is_rect(dot, 12, 10 + 2 * across, 17, 10 + 7 * across) && !blank((Rect){29, (short)(10 + 4 * across), 30, (short)(10 + 5 * across)}));
	/* a button of 13 lines: 3 lines of its corners are rounded, and the title is in the middle */
	CHECK(is_rect(bounds_of(38, 0, 56, 160), 40, 10, 53, 150));
	CHECK(blank((Rect){40, 10, 41, (short)(10 + 2 * across)}) && !blank((Rect){43, 10, 44, 11}));
	const Rect title = bounds_of(41, (short)(10 + 4 * across), 52, (short)(150 - 4 * across));
	CHECK(title.top == 42 && title.bottom == 50 && abs(title.left - 10 - (150 - title.right)) <= 3);
	TOOL(0x0a10, radio);
	TOOL(0x0a10, check);
	/* A title is whole though the rectangle has only room for a part of it, and goes with the control. */
	const uint32_t narrow = control(60, 10, 70, (short)(10 + 20 * across), title_at(3, "Historical"), 0, 0, 0, 0, 0x04000000);
	const int end = 10 + 12 * across + iigs_system_width(m.memory->ram + title_at(3, "Historical"));
	TOOL(0x1010, window);
	const Rect whole = bounds_of(60, 0, 70, 200);
	CHECK(whole.right > end - 4 && whole.right <= end);
	TOOL(0x0e10, narrow);
	CHECK(blank((Rect){60, 0, 70, 200}));
	TOOL(0x0a10, narrow);
	TOOL(0x0a10, button);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

/* The bold outline of a default button: a line of 1 pixel after a gap of 1, each twice as many across in 640 mode */
static void default_outline(void)
{
	const short across = (short)(desk_width / 320);
	const uint32_t button = control(40, 20, 53, 150, title_at(2, "OK"), 1, 0, 0, 0, 0);
	TOOL(0x1010, window);
	CHECK(is_rect(bounds_of(30, 0, 63, 170), 38, 20 - 2 * across, 55, 150 + 2 * across));
	CHECK(blank((Rect){39, 60, 40, 100}) && blank((Rect){44, (short)(20 - across), 49, 20}));
	TOOL(0x0a10, button);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

/* A scroll bar: the boxes of its arrows are square on the screen, and the thumb is as long a part of the track as the view is of all there
 * is (Toolbox Reference 1, page 4-6)
 */
static void bars(void)
{
	const short across = (short)(desk_width / 320);
	const uint32_t flat = control(10, 10, 23, 250, 0, 0x1c, 0, 50, 100, 0x06000000),
		upright = control(30, 10, 130, (short)(10 + 13 * across), 0, 3, 0, 10, 1000, 0x06000000);
	TOOL(0x1010, window);
	const int box = 13 * across, track = 240 - 2 * (box - across);
	Rect thumb = iigs_unpack_rect(m.memory->ram + get_long(flat) + 0x28), page = iigs_unpack_rect(m.memory->ram + get_long(flat) + 0x30);
	CHECK(is_rect(page, 10, 10 + box - across, 23, 250 - box + across));
	CHECK(thumb.left == page.left && abs(thumb.right - thumb.left - track / 2) <= 1);
	/* the arrows, whole between the lines of their boxes */
	Rect arrow = bounds_of(11, (short)(10 + across), 22, (short)(10 + box - across));
	CHECK(arrow.top >= 11 && arrow.bottom <= 22 && arrow.right - arrow.left == 10 * across);
	TOOL(0x1910, 50, flat);
	thumb = iigs_unpack_rect(m.memory->ram + get_long(flat) + 0x28);
	CHECK(thumb.right == page.right);
	/* not too short to be taken */
	thumb = iigs_unpack_rect(m.memory->ram + get_long(upright) + 0x28);
	page = iigs_unpack_rect(m.memory->ram + get_long(upright) + 0x30);
	CHECK(page.top == 30 + 12 && page.bottom == 130 - 12 && thumb.bottom - thumb.top == 7);
	TOOL(0x0a10, flat);
	TOOL(0x0a10, upright);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

/* The first of the window's record, and each handle after it */
static bool list_is(const uint32_t *handles, unsigned count)
{
	uint32_t next = get_long(window - 4 + 0xca);
	for (unsigned i = 0; i < count; ++i) {
		if (next != handles[i] || get_long(get_long(next) + 4) != window)
			return false;
		next = get_long(get_long(next));
	}
	return !next;
}

static void records(void)
{
	uint32_t title = title_at(0, "Press"), button = control(10, 10, 24, 90, title, 1, 0, 0, 0, 0), record = get_long(button);
	CHECK(button && !tool_error && !iigs_read(m.memory->ram + record + 0x11, 1) && m.memory->ram[record + 0x10] == 1);
	CHECK(TOOL(0x0d10, button) == title && TOOL(0x2310, button) == 0x12345678 && TOOL(0x2110, button) == 0 && TOOL(0x1a10, button) == 0);
	CHECK(blank((Rect){5, 5, 30, 95}));
	TOOL(0x2510, button);
	CHECK(!blank((Rect){10, 10, 24, 90}) && blank((Rect){0, 0, 6, 110}) && blank((Rect){28, 0, 34, 110}) &&
		blank((Rect){5, desk_width == 640 ? 98 : 94, 30, 110}) && !blank((Rect){8, 40, 9, 41}) && blank((Rect){7, 40, 8, 41}) && blank((Rect){9, 40, 10, 41}) && !blank((Rect){15, 91, 16, 94}));
	TOOL(0x2210, 0x55, button);
	TOOL(0x2010, 0x66, button);
	CHECK(TOOL(0x2310, button) == 0x55 && TOOL(0x2110, button) == 0x66);
	uint32_t check = control(30, 10, 42, 90, title_at(1, "Check"), 0x80, 1, 0, 0, 0x02000000);
	uint32_t none = control(50, 10, 0, 0, title_at(2, "A size of its own"), 0, 0, 0, 0, 0x02000000);
	Rect rect = rect_of(none);
	CHECK(rect.top == 50 && rect.left == 10 && rect.right > 80 && rect.bottom > 58 && rect.bottom < 72);
	uint32_t wide = control(80, 10, 0, 0, title_at(3, "OK"), 0, 0, 0, 0, 0);
	CHECK(rect_of(wide).right > 25 && rect_of(wide).right < rect.right && rect_of(wide).bottom > 88);
	CHECK(list_is((uint32_t[]){wide, none, check, button}, 4));
	/* invisible until it is shown */
	TOOL(0x1010, window);
	CHECK(blank((Rect){30, 10, 42, 90}) && !blank(rect));
	TOOL(0x0f10, check);
	CHECK(!blank((Rect){30, 10, 42, 90}) && !(m.memory->ram[get_long(check) + 0x10] & 0x80));
	TOOL(0x0e10, check);
	CHECK(blank((Rect){30, 10, 42, 90}) && m.memory->ram[get_long(check) + 0x10] & 0x80);
	TOOL(0x0f10, check);
	/* The place under the check box, which was hidden, has to be drawn again; EraseControl asks for nothing. */
	CHECK(TOOL(0x0a06, 0x40, EVENT) && get_word(EVENT) == 6);
	TOOL(0x1e0e, window);
	TOOL(0x1f0e, window);
	TOOL(0x2410, check);
	CHECK(blank((Rect){30, 10, 42, 90}));
	CHECK(!TOOL(0x0a06, 0x40, EVENT));
	TOOL(0x0f10, check);
	TOOL(0x1610, 110, 33, check);
	rect = rect_of(check);
	CHECK(rect.left == 110 && rect.top == 33 && rect.right == 190 && rect.bottom == 45 && blank((Rect){30, 10, 42, 90}) && !blank(rect));
	TOOL(0x0a10, none);
	CHECK(!tool_error && list_is((uint32_t[]){wide, check, button}, 3));
	/* what is no control changes nothing */
	TOOL(0x0a10, none);
	TOOL(0x1910, 5, 0x4242);
	CHECK(!tool_error && TOOL(0x1a10, 0x4242) == 0);
	TOOL(0x0b10, window);
	CHECK(list_is(NULL, 0));
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

static void values(void)
{
	uint32_t radios[6], bars[2];
	unsigned on[6] = {1, 0, 0, 0, 1, 0};
	for (unsigned i = 0; i < 6; ++i)
		radios[i] = control(5 + 14 * (int)i, 5, 17 + 14 * (int)i, 95, title_at(i, "Radio"), 1 + i / 3, on[i], 0, 0, 0x04000000);
	bars[0] = control(5, 120, 115, 136, 0, 3, 40, 10, 100, 0x06000000);
	bars[1] = control(125, 5, 141, 200, 0, 0x1c, 0, 50, 50, 0x06000000);
	int value[2] = {40, 0}, view[2] = {10, 50}, all[2] = {100, 50};
	TOOL(0x1010, window);
	for (unsigned round = 0; round < 60; ++round) {
		unsigned which = (unsigned)random_below(6), bar = (unsigned)random_below(2);
		unsigned now = (unsigned)random_below(4) != 0;
		TOOL(0x1910, now, radios[which]);
		for (unsigned i = which / 3 * 3; now && i < which / 3 * 3 + 3; ++i)
			on[i] = 0;
		on[which] = now;
		for (unsigned i = 0; i < 6; ++i)
			CHECK(TOOL(0x1a10, radios[i]) == on[i]);
		if (random_below(2)) {
			/* A value that is too high makes the range longer. */
			value[bar] = random_below(200);
			TOOL(0x1910, (uint32_t)value[bar], bars[bar]);
			if (value[bar] && value[bar] + view[bar] > all[bar])
				all[bar] = value[bar] + view[bar];
		} else {
			int next[2] = {random_below(3) ? random_below(200) : -1, random_below(3) ? random_below(100) : -1};
			TOOL(0x1b10, (uint16_t)next[0], (uint16_t)next[1], bars[bar]);
			all[bar] = next[0] < 0 ? all[bar] : next[0];
			view[bar] = next[1] < 0 ? view[bar] : next[1];
		}
		int most = all[bar] > view[bar] ? all[bar] - view[bar] : 0;
		value[bar] = value[bar] > most ? most : value[bar];
		uint32_t record = get_long(bars[bar]);
		CHECK((int)TOOL(0x1a10, bars[bar]) == value[bar] && get_word(record + 0x1c) == view[bar] && get_word(record + 0x1e) == all[bar]);
		CHECK(TOOL(0x1c10, bars[bar]) == ((uint32_t)view[bar] << 16 | (uint32_t)all[bar]));
		Rect thumb = iigs_unpack_rect(m.memory->ram + record + 0x28), page = iigs_unpack_rect(m.memory->ram + record + 0x30), rect = rect_of(bars[bar]);
		if (most) {
			/* in the page region, and as far along it as the value is */
			int low = bar ? thumb.left - page.left : thumb.top - page.top, high = bar ? page.right - thumb.right : page.bottom - thumb.bottom;
			Rect both;
			UnionRect(&page, &rect, &both);
			CHECK(EqualRect(&both, &rect) && low >= 0 && high >= 0 && !EmptyRect(&thumb));
			int free_room = low + high, want = free_room * value[bar] / most;
			CHECK(low >= want - 3 && low <= want + 3);
		}
	}
	for (unsigned i = 0; i < 6; ++i)
		CHECK(!blank(rect_of(radios[i])));
	/* the places of parts */
	TOOL(0x1b10, 100, 10, bars[0]);
	TOOL(0x1910, 45, bars[0]);
	int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS);
	Rect thumb = iigs_unpack_rect(m.memory->ram + get_long(bars[0]) + 0x28);
	CHECK(TOOL(0x1410, 128, (uint32_t)(thumb.top + thumb.bottom) / 2, bars[0]) == 0x81);
	CHECK(TOOL(0x1410, 128, (uint32_t)thumb.top - 3, bars[0]) == 7 && TOOL(0x1410, 128, (uint32_t)thumb.bottom + 3, bars[0]) == 8);
	CHECK(TOOL(0x1310, EVENT, (uint32_t)(x + 128), (uint32_t)(y + thumb.bottom + 3), window) == 8 && get_long(EVENT) == bars[0]);
	CHECK(TOOL(0x1310, EVENT, (uint32_t)(x + 20), (uint32_t)(y + 10), window) == 4 && get_long(EVENT) == radios[0]);
	CHECK(TOOL(0x1310, EVENT, (uint32_t)(x + 98), (uint32_t)(y + 10), window) == 0);
	TOOL(0x1110, 255, radios[0]);
	CHECK(TOOL(0x1310, EVENT, (uint32_t)(x + 20), (uint32_t)(y + 10), window) == 0 && m.memory->ram[get_long(radios[0]) + 0x11] == 255);
	TOOL(0x1110, 0, radios[0]);
	TOOL(0x0e10, radios[0]);
	CHECK(TOOL(0x1310, EVENT, (uint32_t)(x + 20), (uint32_t)(y + 10), window) == 0);
	TOOL(0x0b10, window);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

static void custom(void)
{
	definition(0);
	uint32_t handle = control(20, 20, 60, 60, 0x77, 0, 5, 3, 4, PROCEDURE);
	/* It says how large its record is before there is one. */
	CHECK(handle && logged(0, 12, 0) && logged(1, 3, 0x00040003) && get_word(LOG) == 16);
	definition(0x20);
	TOOL(0x1010, window);
	CHECK(logged(0, 0, 0));
	TOOL(0x1910, 9, handle);
	CHECK(logged(1, 9, 0x00050009) && TOOL(0x1a10, handle) == 9);
	CHECK(TOOL(0x1410, 25, 30, handle) == 0x20 && logged(2, 2, 25 << 16 | 30));
	TOOL(0x1b10, 7, 6, handle);
	CHECK(logged(3, 10, 0x00070006));
	TOOL(0x1610, 30, 25, handle);
	CHECK(logged(4, 11, 10 << 16 | 5) && logged(5, 0, 0));
	CHECK(TOOL(0x2c10, handle, 77, 0xabcdef) == 0x20 && logged(6, 77, 0xabcdef));
	/* an answer that is not 0 keeps the control */
	TOOL(0x0a10, handle);
	CHECK(logged(7, 4, 0) && list_is((uint32_t[]){handle}, 1));
	definition(0);
	TOOL(0x0a10, handle);
	CHECK(logged(0, 4, 0) && list_is(NULL, 0));
}

static uint32_t template_at(unsigned slot, unsigned count, uint32_t id, Rect rect, uint32_t proc, unsigned flag, unsigned more)
{
	uint32_t address = TEMPLATES + 0x40 * slot;
	uint8_t *bytes = m.memory->ram + address;
	memset(bytes, 0, 0x40);
	iigs_write(bytes, 2, count);
	iigs_write(bytes + 2, 4, id);
	iigs_pack_rect(bytes + 6, &rect);
	iigs_write(bytes + 0x0e, 4, proc);
	iigs_write(bytes + 0x12, 2, flag);
	iigs_write(bytes + 0x14, 2, more);
	iigs_write(bytes + 0x16, 4, 0x1000 + id);
	return address;
}

static void key_event(uint8_t key, unsigned modifiers)
{
	memset(m.memory->ram + EVENT, 0, 0x30);
	WORDS(EVENT, 3, key);
	WORDS(EVENT + 14, (int)modifiers);
}

static void extended(void)
{
	uint8_t *ram = m.memory->ram;
	CHECK(TOOL(0x3010, window, 1) == 0 && tool_error == 0x1004);
	uint32_t plain = control(100, 200, 112, 240, title_at(0, "Old"), 0, 0, 0, 0, 0);
	CHECK(TOOL(0x3010, window, 1) == 0 && tool_error == 0x1005);
	TOOL(0x2a10, plain);
	CHECK(tool_error == 0x1007);
	TOOL(0x2610);
	CHECK(tool_error == 0x1005);
	uint32_t list[7] = {
		template_at(0, 9, 11, (Rect){5, 5, 19, 85}, 0x80000000, 0, 0x3000), template_at(1, 8, 12, (Rect){25, 5, 37, 95}, 0x82000000, 0, 0x3000),
		template_at(2, 8, 13, (Rect){45, 5, 60, 150}, 0x83000000, 0, 0x7000), template_at(3, 8, 14, (Rect){65, 5, 80, 150}, 0x83000000, 0, 0x7000),
		template_at(4, 9, 15, (Rect){85, 5, 110, 150}, 0x81000000, 2, 0x1000), template_at(5, 9, 16, (Rect){5, 160, 80, 176}, 0x86000000, 3, 0x1000), 0};
	iigs_write(ram + list[0] + 0x1a, 4, title_at(1, "Go"));
	memcpy(ram + list[0] + 0x22, (uint8_t[]){'G', 'g', 0, 1, 0, 1}, 6);
	iigs_write(ram + list[1] + 0x1a, 4, title_at(2, "Flag"));
	iigs_write(ram + list[1] + 0x1e, 2, 1);
	iigs_write(ram + list[2] + 0x1a, 2, 20);
	iigs_write(ram + list[2] + 0x1c, 4, title_at(3, "first"));
	iigs_write(ram + list[3] + 0x1a, 2, 5);
	iigs_write(ram + list[3] + 0x1c, 4, title_at(4, "too long"));
	iigs_write(ram + list[4] + 0x1a, 4, title_at(5, "*0 or #1") + 1);
	iigs_write(ram + list[4] + 0x1e, 2, 8);
	memcpy(ram + list[5] + 0x1a, (uint8_t[]){100, 0, 20, 0, 30, 0}, 6);
	for (unsigned i = 0; i < 7; ++i)
		iigs_write(ram + EVENT + 4 * i, 4, list[i]);
	CHECK(!TOOL(0x3110, window, 3, EVENT) && !tool_error);
	uint32_t handles[6];
	for (unsigned i = 0; i < 6; ++i) {
		handles[i] = TOOL(0x3010, window, 11 + i);
		CHECK(handles[i] && !tool_error && TOOL(0x2a10, handles[i]) == 11 + i && TOOL(0x2310, handles[i]) == 0x1000 + 11 + i);
	}
	CHECK(TOOL(0x3010, window, 99) == 0 && tool_error == 0x1009);
	CHECK(TOOL(0x3d10, window, 12) == 1 && TOOL(0x3d10, window, 16) == 30);
	TOOL(0x3c10, 0, window, 12);
	CHECK(TOOL(0x3d10, window, 12) == 0);
	TOOL(0x3f10, 255, window, 12);
	CHECK(ram[get_long(handles[1]) + 0x11] == 255);
	TOOL(0x3f10, 0, window, 12);
	/* text with a string of the program's and a standard one */
	iigs_write(ram + EVENT, 4, title_at(6, "This"));
	TOOL(0x3410, EVENT);
	memmove(ram + title_at(6, "This"), "This", 5);
	CHECK(TOOL(0x3510) == EVENT);
	TOOL(0x1010, window);
	for (unsigned i = 0; i < 6; ++i)
		CHECK(!blank(rect_of(handles[i])));
	iigs_guest_write(m.memory, TITLES, "This or Cancel", 14);
	int width = (int)TOOL(0xab04, TITLES, 14);
	CHECK(!blank((Rect){85, (short)(5 + width - 8), 100, (short)(5 + width)}) && blank((Rect){85, (short)(5 + width), 110, 158}));
	/* targets and keys */
	uint32_t first = get_long(get_long(handles[2]) + 0x1c), second = get_long(get_long(handles[3]) + 0x1c);
	CHECK(TOOL(0x2314, first) == 5 && TOOL(0x2314, second) == 5 && !memcmp(ram + get_long(TOOL(0x2214, second)), "too l", 5));
	TOOL(0x2610);
	CHECK(tool_error == 0x1006);
	TOOL(0x2810, handles[0]);
	CHECK(tool_error == 0x1008);
	TOOL(0x2810, handles[2]);
	CHECK(!tool_error && TOOL(0x2610) == handles[2] && (TOOL(0x2e10, handles[2]) & 0xffff) == 0xf000);
	key_event('x', 0);
	CHECK(TOOL(0x2910, 0, window, EVENT) == 0xffff && get_long(EVENT + 0x1e) == handles[2] && TOOL(0x2314, first) == 6);
	key_event('\t', 0);
	CHECK(TOOL(0x2910, 1, 0, EVENT) == 0xffff && TOOL(0x2610) == handles[3] && !(TOOL(0x2e10, handles[2]) & 0x8000));
	key_event('y', 0);
	/* Tab has selected the whole text. */
	CHECK(TOOL(0x2910, 1, 0, EVENT) == 0xffff && TOOL(0x2314, second) == 1);
	CHECK(TOOL(0x2710) == handles[2]);
	key_event('g', 0x100);
	CHECK(TOOL(0x2910, 0, window, EVENT) == 0xffff && get_long(EVENT + 0x1e) == handles[0]);
	CHECK(TOOL(0x2910, 1, window, EVENT) == 0);
	key_event('\r', 0);
	CHECK(TOOL(0x2910, 0, window, EVENT) == 0);
	/* one alone, by a pointer; and nothing for a form that is none */
	uint32_t box = TOOL(0x3110, window, 0, template_at(6, 7, 20, (Rect){120, 5, 130, 20}, 0x8d000000, 0, 0x1000));
	CHECK(!tool_error && box && box == TOOL(0x3010, window, 20));
	CHECK(TOOL(0x3110, window, 10, TEMPLATES) == 0);
}

/* What TaskMaster does with the controls of the front window, by the bits of volume 3 */
static void tasks(void)
{
	uint8_t *ram = m.memory->ram;
	uint32_t line = TOOL(0x3010, window, 13), check = TOOL(0x3010, window, 12), handle = get_long(get_long(line) + 0x1c);
	TOOL(0x2810, line);
	TOOL(0x0e14, 200, 200, handle);
	uint32_t length = (uint32_t)TOOL(0x2314, handle);
	while (TOOL(0x0a06, 0xffff, EVENT))
		;
	memset(ram + EVENT, 0, 0x30);
	iigs_write(ram + EVENT + 0x14, 4, 0x20000);
	TOOL(0x1406, 3, 'k');
	CHECK(TOOL(0x1d0e, 0xffff, EVENT) == 0x21 && get_long(EVENT + 0x10) == window && get_long(EVENT + 0x1e) == line && get_long(EVENT + 0x26) == 13);
	CHECK(TOOL(0x2314, handle) == length + 1);
	/* the key of the check box, once its record has one */
	memcpy(ram + get_long(check) + 0x28, (uint8_t[]){'m', 'M', 0, 1, 0, 1}, 6);
	int value = (int)TOOL(0x1a10, check);
	TOOL(0x1406, 3, 'm' | 0x1000000);
	CHECK(TOOL(0x1d0e, 0xffff, EVENT) == 0x21 && get_long(EVENT + 0x1e) == check && (int)TOOL(0x1a10, check) == !value);
	CHECK(get_long(EVENT + 0x22) == 0xffffffff);
	/* a key that nothing takes, and one without the bit */
	TOOL(0x1406, 3, '\r');
	CHECK(TOOL(0x1d0e, 0xffff, EVENT) == 3);
	iigs_write(ram + EVENT + 0x14, 4, 0);
	TOOL(0x1406, 3, 'k');
	CHECK(TOOL(0x1d0e, 0xffff, EVENT) == 3 && TOOL(0x2314, handle) == length + 1);
	/* idle events, and a bit that is not documented */
	iigs_write(ram + EVENT + 0x14, 4, 0x100000);
	CHECK(TOOL(0x1d0e, 0, EVENT) == 0 && get_long(EVENT + 0x1e) == line);
	iigs_write(ram + EVENT + 0x14, 4, 0x200000);
	CHECK(TOOL(0x1d0e, 0, EVENT) == 0 && tool_error == 0x0e03);
}

/* A routine that counts and writes down the part that it gets */
static void action_routine(void)
{
	static const uint8_t code[] = {0xaf, LOG & 0xff, LOG >> 8 & 0xff, LOG >> 16, 0x1a, 0x8f, LOG & 0xff, LOG >> 8 & 0xff, LOG >> 16,
		0xa3, 8, 0x8f, (LOG + 2) & 0xff, LOG >> 8 & 0xff, LOG >> 16, 0xa3, 2, 0x83, 8, 0xa3, 1, 0x83, 7, 0x3b, 0x18, 0x69, 6, 0, 0x1b, 0x6b};
	memcpy(m.memory->ram + ACTION, code, sizeof(code));
	WORDS(LOG, 0, 0);
}

/* The button goes up here; the click itself is given to the call. */
static void release_at(int x, int y)
{
	TOOL(0x1506, 0xffff, 0);
	CHECK(!TOOL(0x1406, 2, 0));
	managers.events.queue[0].where = (Point){(short)(y - get_word(window + PORT_BOUNDS)), (short)(x - get_word(window + PORT_BOUNDS + 2))};
}

static uint32_t track(uint32_t handle, int x, int y, int up_x, int up_y, uint32_t action)
{
	release_at(up_x, up_y);
	return TOOL(0x1510, (uint32_t)(x - get_word(window + PORT_BOUNDS + 2)), (uint32_t)(y - get_word(window + PORT_BOUNDS)), action, handle);
}

/* A press of the button as TaskMaster gets it from an accessory, which has the event already */
static uint32_t press(int x, int y, int up_x, int up_y, uint32_t mask)
{
	release_at(up_x, up_y);
	memset(m.memory->ram + EVENT, 0, 0x30);
	WORDS(EVENT, 1, 0, 0, 0, 0, y - get_word(window + PORT_BOUNDS), x - get_word(window + PORT_BOUNDS + 2), 0);
	put(EVENT + 0x14, 4, mask);
	return TOOL(0x5f0e, 0xffff, EVENT);
}

static void clicks(void)
{
	uint8_t *ram = m.memory->ram;
	uint32_t button = control(10, 10, 24, 90, title_at(0, "Press"), 0, 0, 0, 0, 0);
	uint32_t check = control(30, 10, 42, 90, title_at(1, "Check"), 0, 0, 0, 0, 0x02000000);
	uint32_t bar = control(5, 120, 115, 136, 0, 3, 40, 10, 100, 0x06000000);
	TOOL(0x1010, window);
	action_routine();
	CHECK(track(button, 20, 15, 30, 16, ACTION) == 2 && get_word(LOG) == 1 && get_word(LOG + 2) == 2 && !ram[get_long(button) + 0x11]);
	CHECK(track(button, 20, 15, 30, 50, 0) == 0 && track(button, 20, 50, 20, 15, 0) == 0 && !ram[get_long(button) + 0x11]);
	/* -1 stands for the action of the record */
	CHECK(track(button, 20, 15, 30, 16, 0xffffffff) == 2 && get_word(LOG) == 1);
	TOOL(0x2010, ACTION, button);
	CHECK(track(button, 20, 15, 30, 16, 0xffffffff) == 2 && get_word(LOG) == 2);
	Rect thumb = iigs_unpack_rect(ram + get_long(bar) + 0x28);
	CHECK(track(bar, 128, 10, 128, 10, ACTION) == 5 && get_word(LOG) == 3 && get_word(LOG + 2) == 5);
	CHECK(track(bar, 128, thumb.bottom + 4, 128, 90, ACTION) == 8 && get_word(LOG) == 4 && get_word(LOG + 2) == 8);
	CHECK(track(bar, 128, thumb.top + 3, 128, thumb.top + 3, ACTION) == 0x81 && get_word(LOG) == 4 && TOOL(0x1a10, bar) == 40);
	/* TaskMaster finds the control, and sets a check box */
	TOOL(0x110e, window);
	CHECK(press(20, 35, 21, 36, 0x10004) == 0x21 && get_long(EVENT + 0x1e) == check && get_long(EVENT + 0x22) == 0x30003);
	CHECK(TOOL(0x1a10, check) == 1 && get_long(EVENT + 0x10) == window);
	CHECK(press(20, 35, 21, 70, 0x10004) == 0 && get_word(EVENT + 0x10) == 0x21 && get_long(EVENT + 0x22) == 3 && TOOL(0x1a10, check) == 1);
	CHECK(press(20, 70, 20, 70, 0x10004) == 0x13 && !get_long(EVENT + 0x1e));
	CHECK(press(20, 35, 21, 36, 4) == 0x13 && TOOL(0x1a10, check) == 1);
	/* DragControl keeps to its limits, and a release outside the slop rectangle changes nothing. */
	uint32_t limits = DATA + 0x60;
	WORDS(limits, 0, 0, 60, 100);
	WORDS(limits + 8, 0, 0, 120, 110);
	release_at(40, 100);
	TOOL(0x1710, 20, 35, limits, limits + 8, 2, check);
	CHECK(rect_of(check).left == 10 && rect_of(check).top == 54);
	release_at(40, 130);
	TOOL(0x1710, 20, 60, limits, limits + 8, 0, check);
	CHECK(rect_of(check).left == 10 && rect_of(check).top == 54);
	/* DragRect with its options: the axis, how far instead of where, a grid of 4, and only the corner */
	WORDS(RECTS, 10, 10, 30, 50);
	release_at(45, 40);
	CHECK(TOOL(0x1d10, 0, 0, 20, 20, RECTS, limits, limits + 8, 0) == (25u << 16 | 20));
	release_at(45, 40);
	CHECK(TOOL(0x1d10, 0, 0, 20, 20, RECTS, limits, limits + 8, 0x401) == 24u << 16);
	WORDS(limits, -5, -6, 7, 8);
	release_at(45, 40);
	CHECK(TOOL(0x530e, 0, 0, 20, 20, RECTS, limits, limits + 8, 0x10) == (8u << 16 | 7));
	release_at(45, 40);
	CHECK(TOOL(0x1d10, 0, 0, 20, 20, RECTS, limits, limits + 8, 0x34) == (8u << 16 | 7));
	Rect left = iigs_unpack_rect(ram + RECTS);
	CHECK(left.top == 10 && left.left == 10 && left.bottom == 37 && left.right == 58);
	TOOL(0x0b10, window);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
	/* An indicator of a definition procedure: dragCtl, calcCRect, thumbCtl, and posCtl with what the outline moved by */
	definition(0);
	uint32_t slider = control(10, 10, 80, 30, 0, 0, 0, 10, 100, PROCEDURE), address, size;
	TOOL(0x0a10, slider);
	/* A record that is as large as a scroll bar's */
	definition(0x38);
	slider = control(10, 10, 80, 30, 0, 0, 0, 10, 100, PROCEDURE);
	CHECK(iigs_guest_block(&qd, slider, &address, &size) && size == 0x38);
	uint32_t record = get_long(slider);
	WORDS(record + 0x1c, 10, 100);
	WORDS(record + 0x28, 10, 10, 20, 30, 10, 10, 80, 30);
	/* The procedure says that it has dragged. */
	definition(0x81);
	CHECK(track(slider, 15, 15, 15, 40, 0) == 0x81 && logged(0, 2, 15 << 16 | 15) && logged(1, 7, 0x81) && get_word(LOG) == 16);
	/* It does nothing itself: the thumb goes 25 of the 60 pixels that it can go, and the value 37 of 90. */
	definition_with(0, 0x81);
	CHECK(track(slider, 15, 15, 15, 40, 0) == 0x81 && logged(1, 7, 0x81) && logged(2, 1, managers.windows.room | 0x80000000u) &&
		logged(3, 6, managers.windows.room + 8) && logged(4, 5, 25) && logged(5, 9, 37) && get_word(LOG) == 48 && TOOL(0x1a10, slider) == 37);
	/* released too far away */
	CHECK(track(slider, 15, 15, 60, 40, 0) == 0 && TOOL(0x1a10, slider) == 37);
	definition(0);
	TOOL(0x0b10, window);
	TOOL(0x5504, rectangle_at(0, 0, 150, 280));
}

/* A definition procedure that closes the window when it is tested or disposed of: nothing of the control is touched after that. */
static void closing(void)
{
	static const uint8_t code[] = {0xf4, 0, 0, 0xf4, 0, 0, 0xa2, 0x0e, 0x0b, 0x22, 0, 0, 0xe1, /* CloseWindow; its parameter is put in below */
		0xa9, 0, 0, 0x83, 14, 0x83, 16, 0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11, 0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x6b};
	for (unsigned round = 0; round < 2; ++round) {
		uint32_t keep = window;
		memset(m.memory->ram + DATA + 0x100, 0, 78);
		WORDS(DATA + 0x100, 78, 0x80a0);
		WORDS(DATA + 0x100 + 62, 60, 40, 160, 200, -1, -1);
		window = TOOL(0x090e, DATA + 0x100);
		definition(0x28);
		uint32_t handle = control(10, 10, 60, 60, 0, 0, 0, 0, 0, PROCEDURE);
		CHECK(window && handle);
		memcpy(m.memory->ram + PROCEDURE, code, sizeof(code));
		put(PROCEDURE + 1, 2, window >> 16);
		put(PROCEDURE + 4, 2, window & 0xffff);
		if (round) {
			TOOL(0x0b0e, window);
		} else {
			CHECK(track(handle, 20, 20, 20, 20, 0) == 0);
		}
		CHECK(!tool_error && !TOOL(0x2c0e, window) && !TOOL(0x1a10, handle));
		window = keep;
		TOOL(0x1b04, window);
	}
	CHECK(!TOOL(0x330e, window) && TOOL(0x150e) == window);
	/* The next call that could close a window frees what is left of them. */
	TOOL(0x0b0e, 0);
	CHECK(!managers.controls.list && !managers.closed_windows);
}

/* A window from a template, with its controls and a title of its own */
static void window2(void)
{
	uint8_t *ram = m.memory->ram;
	uint32_t keep = window, list = DATA + 0x100;
	memset(ram + list, 0, 80);
	WORDS(list, 80, 0x80a0);
	put(list + 4, 4, title_at(0, " One "));
	WORDS(list + 62, 60, 40, 160, 200, -1, -1);
	put(list + 74, 4, EVENT);
	put(list + 78, 2, 3);
	put(EVENT, 4, template_at(0, 7, 5, (Rect){5, 5, 19, 85}, 0x80000000, 0, 0x1000));
	put(TEMPLATES + 0x1a, 4, title_at(1, "In it"));
	put(EVENT + 4, 4, 0);
	window = TOOL(0x610e, 0, 0x55, 0, 0, 0, list, 0x800e);
	CHECK(window && !tool_error && TOOL(0x290e, window) == 0x55);
	uint32_t title = TOOL(0x0e0e, window), text = get_long(title & 0x7fffffff);
	CHECK(title >> 31 && !memcmp(ram + text, "\5 One ", 6));
	uint32_t button = TOOL(0x3010, window, 5);
	CHECK(button && TOOL(0x330e, window) == button && list_is(&button, 1));
	TOOL(0x0b0e, window);
	/* the title of the call, and none at all */
	put(list + 74, 4, 0);
	window = TOOL(0x610e, title_at(2, "Two"), 0, 0, 0, 0, list, 0x800e);
	CHECK(window && ram[get_long(TOOL(0x0e0e, window) & 0x7fffffff) + 2] == 'w' && !TOOL(0x330e, window));
	TOOL(0x0b0e, window);
	put(list + 4, 4, 0);
	window = TOOL(0x610e, 0, 0, 0, 0, 0, list, 0x800e);
	CHECK(window && !(TOOL(0x2c0e, window) & 0x8000));
	TOOL(0x0b0e, window);
	/* A title by a pointer into bank 0, where a bank has the I/O space further up */
	const uint8_t page = m.memory->page[0xc0];
	m.memory->page[0xc0] |= IIGS_PAGE_IO;
	CHECK(iigs_guest_write(m.memory, 0x008000, "\4 Low", 5));
	window = TOOL(0x610e, 0x008000, 0, 0, 0, 0, list, 0x800e);
	CHECK(window && !tool_error && ram[get_long(TOOL(0x0e0e, window) & 0x7fffffff) + 2] == 'L');
	TOOL(0x0b0e, window);
	m.memory->page[0xc0] = page;
	put(list, 2, 78);
	CHECK(!TOOL(0x610e, 0, 0, 0, 0, 0, list, 0x800e) && tool_error == 0x0e01);
	window = keep;
	TOOL(0x1b04, window);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x10, 54);
	CHECK(TOOL(0x0610) == 0 && TOOL(0x0410) == 0x0302);
	TOOL(0x0210, m.id, 0x1200);
	CHECK(tool_error == 0x1001);
	TOOL(0x1d10, 0, 0, 0, 0, RECTS, RECTS, RECTS, 0);
	CHECK(tool_error == 0x1001);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	CHECK(TOOL(0x0910, 0, RECTS, 0, 0, 0, 0, 0, 0, 0, 0) == 0 && tool_error == 0x1002);
	TOOL(0x0210, m.id, 0x1200);
	TOOL(0x0214, m.id, 0x1300);
	CHECK(!tool_error && TOOL(0x0610) == 0xffff && TOOL(0x1f10) == 0x1200 && TOOL(0x1e10) == (desk_width == 640 ? 0x180010u : 0x100010u));
	TOOL(0x2610);
	CHECK(tool_error == 0x100c);
	memset(m.memory->ram + DATA + 0x100, 0, 78);
	WORDS(DATA + 0x100, 78, 0x80a0);
	WORDS(DATA + 0x100 + 62, 35, 20, 190, 300, -1, -1);
	window = TOOL(0x090e, DATA + 0x100);
	CHECK(window);
	TOOL(0x1b04, window);
	CHECK(control(0, 0, 10, 10, 0, 0, 0, 0, 0, 0) != 0);
	uint32_t keep = window;
	window = 0x4242;
	CHECK(control(0, 0, 10, 10, 0, 0, 0, 0, 0, 0) == 0);
	window = keep;
	TOOL(0x0b10, window);
	records();
	values();
	system_font();
	shapes();
	default_outline();
	bars();
	custom();
	clicks();
	closing();
	window2();
	extended();
	tasks();
	/* A window takes its controls and their lines along. */
	TOOL(0x0b0e, window);
	CHECK(!managers.controls.list && !managers.lines.list);
	TOOL(0x0310);
	CHECK(TOOL(0x0610) == 0);
	TOOL(0x0314);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
