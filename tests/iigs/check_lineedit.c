// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// LineEdit against a line of text that is edited as a plain array, and its drawing against the text calls of QuickDraw II
#include "classic_desk.h"

#define TEXT (DATA + 0x300)
#define EVENT (DATA + 0x40)

struct model {
	uint8_t text[300];
	int length, from, to, most;
};

static int limit(int value, int low, int high)
{
	return value < low ? low : value > high ? high : value;
}

static void put_in(struct model *model, const uint8_t *with, int length)
{
	uint8_t next[600];
	int room = model->most - (model->length - (model->to - model->from));
	length = limit(length, 0, room < 0 ? 0 : room);
	memcpy(next, model->text, (size_t)model->from);
	memcpy(next + model->from, with, (size_t)length);
	memcpy(next + model->from + length, model->text + model->to, (size_t)(model->length - model->to));
	model->length += length - (model->to - model->from);
	memcpy(model->text, next, (size_t)model->length);
	model->from = model->to = model->from + length;
}

static bool same(uint32_t line, const struct model *model)
{
	uint32_t record = get_long(line), text = get_long(get_long(record));
	return get_word(record + 4) == model->length && TOOL(0x2314, line) == (uint32_t)model->length && TOOL(0x2214, line) == get_long(record) &&
		get_word(record + 0x20) == model->from && get_word(record + 0x22) == model->to &&
		!memcmp(m.memory->ram + text, model->text, (size_t)model->length);
}

static unsigned seed = 5;

static int random_below(int count)
{
	seed = seed * 1103515245u + 12345u;
	return (int)(seed >> 16) % count;
}

static bool word_part(uint8_t character)
{
	return character > ' ';
}

/* By the table of keys: one step, one word, or the end */
static int step(const struct model *model, int place, int direction, unsigned modifiers)
{
	if (modifiers & 0x100)
		return direction > 0 ? model->length : 0;
	if (!(modifiers & 0x800))
		return limit(place + direction, 0, model->length);
	for (int i = place + direction; i > 0 && i < model->length; i += direction)
		if (word_part(model->text[i]) && !word_part(model->text[i - 1]))
			return i;
	return direction > 0 ? model->length : 0;
}

static void editing(uint32_t line, int most)
{
	struct model model = {.most = most}, scrap = {.length = 0};
	for (unsigned round = 0; round < 400; ++round) {
		int action = random_below(12);
		uint8_t some[40];
		int length = random_below(20);
		for (int i = 0; i < length; ++i)
			some[i] = (uint8_t)(random_below(4) ? 'a' + random_below(26) : ' ');
		iigs_guest_write(m.memory, TEXT, some, sizeof(some));
		switch (action) {
		case 0:
			TOOL(0x0b14, TEXT, (uint32_t)length, line);
			model.from = 0;
			model.to = model.length;
			put_in(&model, some, length);
			break;
		case 1:
		case 2: {
			int from = random_below(model.length + 1), to = from + random_below(model.length + 6 - from);
			TOOL(0x0e14, (uint32_t)from, (uint32_t)to, line);
			model.from = from;
			model.to = limit(to, 0, model.length);
			break;
		}
		case 3:
		case 4: {
			uint8_t character = (uint8_t)('A' + random_below(26));
			TOOL(0x1114, character, 0, line);
			put_in(&model, &character, 1);
			break;
		}
		case 5: {
			/* delete, control-F, control-X, control-Y */
			static const uint8_t keys[] = {0x7f, 6, 0x18, 0x19};
			int which = random_below(4);
			TOOL(0x1114, keys[which], which ? 0x1000 : 0, line);
			if (model.from == model.to) {
				if (which == 0)
					model.from = limit(model.from - 1, 0, 300);
				else if (which == 1)
					model.to = limit(model.to + 1, 0, model.length);
				else
					model.to = model.length;
				if (which == 2)
					model.from = 0;
			}
			put_in(&model, NULL, 0);
			break;
		}
		case 6: {
			static const unsigned modifiers[] = {0, 0x100, 0x800, 0x200, 0x300, 0xa00};
			unsigned pressed = modifiers[random_below(6)];
			int direction = random_below(2) ? 1 : -1;
			bool range = model.from != model.to;
			TOOL(0x1114, direction > 0 ? 21 : 8, pressed, line);
			int end = direction > 0 ? model.to : model.from;
			int place = range && !pressed ? end : step(&model, end, direction, pressed);
			if (!(pressed & 0x200))
				model.from = model.to = place;
			else if (direction > 0)
				model.to = place;
			else
				model.from = place;
			break;
		}
		case 7:
		case 8:
			TOOL(action == 7 ? 0x1214 : 0x1314, line);
			scrap.length = model.to - model.from;
			memcpy(scrap.text, model.text + model.from, (size_t)scrap.length);
			if (action == 7)
				put_in(&model, NULL, 0);
			CHECK(TOOL(0x1c14) == (uint32_t)scrap.length && !memcmp(m.memory->ram + get_long(TOOL(0x1b14)), scrap.text, (size_t)scrap.length));
			break;
		case 9:
			TOOL(0x1414, line);
			put_in(&model, scrap.text, scrap.length);
			break;
		case 10:
			TOOL(0x1514, line);
			put_in(&model, NULL, 0);
			break;
		case 11: {
			int width = model.to - model.from;
			TOOL(0x1614, TEXT, (uint32_t)length, line);
			model.to = model.from;
			put_in(&model, some, length);
			model.to = model.from + width;
			break;
		}
		}
		CHECK(!tool_error);
		CHECK(same(line, &model));
	}
}

static uint32_t line_in(int top, int left, int bottom, int right, unsigned most)
{
	WORDS(DATA, top, left, bottom, right);
	WORDS(DATA + 8, top - 1, left - 1, bottom + 1, right + 1);
	return TOOL(0x0914, DATA, DATA + 8, most);
}

/* The pixels of a rectangle of the screen */
static void take(uint8_t *pixels, int top, int left, int bottom, int right)
{
	for (int y = top; y < bottom; ++y)
		for (int x = left; x < right; ++x)
			*pixels++ = (uint8_t)pixel_of(x, y);
}

static void drawing(uint32_t window)
{
	static const char sample[] = "Some words";
	static uint8_t want[40 * 300], have[40 * 300];
	int width = 200, height = 20;
	TOOL(0x1b04, window);
	int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS);
	iigs_guest_write(m.memory, TEXT, sample, 10);
	int16_t info[4];
	iigs_text_info(&qd, info);
	int lines = info[0] + info[1];
	for (int just = -1; just <= 1; ++just) {
		uint32_t line = line_in(30, 10, 46, 10 + width - 20, 60), record = get_long(line);
		CHECK(get_long(record + 0x18) == window);
		TOOL(0x0b14, TEXT, 10, line);
		TOOL(0x2114, (uint16_t)just, line);
		int text = (int)TOOL(0xab04, TEXT, 10), slack = width - 20 - text;
		int left = 10 + (just < 0 ? slack : just ? slack / 2 : 0);
		TOOL(0x5504, rectangle_at(28, 5, 28 + height, 5 + width));
		TOOL(0x3a04, (uint32_t)left, (uint32_t)(30 + get_word(record + 0x1e)));
		TOOL(0xa704, TEXT, 10);
		take(want, y + 28, x + 5, y + 28 + height, x + 5 + width);
		TOOL(0x5504, rectangle_at(28, 5, 28 + height, 5 + width));
		TOOL(0x1714, line);
		take(have, y + 28, x + 5, y + 28 + height, x + 5 + width);
		unsigned wrong = 0;
		for (int i = 0; i < width * height; ++i)
			wrong += want[i] != have[i];
		CHECK(!wrong);
		/* The selection is inverted over the height of the line, and only while the record is active. */
		if (just == 0) {
			TOOL(0x0e14, 0, 4, line);
			take(have, y + 28, x + 5, y + 28 + height, x + 5 + width);
			CHECK(!memcmp(want, have, (size_t)(width * height)));
			TOOL(0x0f14, line);
			take(have, y + 28, x + 5, y + 28 + height, x + 5 + width);
			int some = (int)TOOL(0xab04, TEXT, 4);
			unsigned mask = desk_width == 640 ? 3 : 15;
			wrong = 0;
			for (int v = 3; v < 2 + lines - 1; ++v)
				for (int h = 6; h < 5 + some - 1; ++h)
					wrong += have[v * width + h] != (want[v * width + h] ^ mask);
			for (int v = 0; v < height; ++v)
				for (int h = 5 + some + 1; h < width; ++h)
					wrong += have[v * width + h] != want[v * width + h];
			CHECK(!wrong);
			TOOL(0x1014, line);
			take(have, y + 28, x + 5, y + 28 + height, x + 5 + width);
			CHECK(!memcmp(want, have, (size_t)(width * height)));
		}
		TOOL(0x0a14, line);
		CHECK(TOOL(0x2314, line) == 0);
	}
	/* A line is drawn with the font of its port: here one of the program's own, the system font with its images inverted. */
	enum { OWN = 0x030000 };
	uint32_t address, size, system = TOOL(0x9504);
	CHECK(iigs_guest_block(&qd, system, &address, &size));
	uint8_t pointer[4];
	iigs_write(pointer, 4, OWN);
	iigs_guest_write(m.memory, OWN, m.memory->ram + address, size);
	iigs_guest_write(m.memory, OWN - 4, pointer, 4);
	uint32_t font = OWN + 2u * (uint16_t)get_word(OWN), images = font + 26;
	uint32_t length = 2u * (uint16_t)get_word(font + 24) * (uint32_t)(get_word(font + 18) + get_word(font + 20));
	for (uint32_t i = 0; i < length; ++i)
		m.memory->ram[images + i] ^= 0xff;
	TOOL(0x9404, OWN - 4);
	uint32_t line = line_in(30, 10, 46, 10 + width - 20, 60), record = get_long(line);
	TOOL(0x0b14, TEXT, 10, line);
	TOOL(0x5504, rectangle_at(28, 5, 28 + height, 5 + width));
	TOOL(0x3a04, 10, (uint32_t)(30 + get_word(record + 0x1e)));
	TOOL(0xa704, TEXT, 10);
	take(want, y + 28, x + 5, y + 28 + height, x + 5 + width);
	TOOL(0x5504, rectangle_at(28, 5, 28 + height, 5 + width));
	TOOL(0x1714, line);
	take(have, y + 28, x + 5, y + 28 + height, x + 5 + width);
	CHECK(!memcmp(want, have, (size_t)(width * height)));
	TOOL(0x0a14, line);
	TOOL(0x9404, system);
}

static int ink_rows(int x, int y, int width, int height, int *left, int *right)
{
	unsigned white = desk_width == 640 ? 3 : 15;
	int bottom = 0;
	*left = width;
	*right = 0;
	for (int v = 0; v < height; ++v)
		for (int h = 0; h < width; ++h)
			if (pixel_of(x + h, y + v) != white) {
				bottom = v + 1;
				*left = h < *left ? h : *left;
				*right = h + 1 > *right ? h + 1 : *right;
			}
	return bottom;
}

static void boxes(uint32_t window)
{
	int x = -get_word(window + PORT_BOUNDS + 2), y = -get_word(window + PORT_BOUNDS), left, right;
	TOOL(0x1b04, window);
	int16_t info[4];
	iigs_text_info(&qd, info);
	int height = info[0] + info[1] + info[3];
	static const char text[] = "One two three four five six\rseven";
	uint32_t length = sizeof(text) - 1;
	iigs_guest_write(m.memory, TEXT, text, length);
	/* What was there is erased, a return begins a line, and nothing wraps. */
	TOOL(0x5404, rectangle_at(5, 5, 5 + 4 * height, 95));
	TOOL(0x1814, TEXT, length, rectangle_at(5, 5, 5 + 4 * height, 95), 0);
	int bottom = ink_rows(x + 5, y + 5, 90, 4 * height, &left, &right);
	CHECK(bottom > height && bottom <= 2 * height && left < 4 && right > 85);
	CHECK(pixel_of(x + 96, y + 6) == (desk_width == 640 ? 3 : 15));
	/* With wrap it takes more lines, and each keeps inside. */
	TOOL(0x2014, TEXT, length, rectangle_at(5, 5, 5 + 4 * height, 95), 0);
	bottom = ink_rows(x + 5, y + 5, 90, 4 * height, &left, &right);
	CHECK(bottom > 2 * height && right <= 90);
	/* right and filled lines reach the edge */
	TOOL(0x2014, TEXT, length, rectangle_at(5, 5, 5 + 4 * height, 95), 0xffff);
	ink_rows(x + 5, y + 5, 90, height, &left, &right);
	CHECK(right >= 88);
	TOOL(0x2014, TEXT, length, rectangle_at(5, 5, 5 + 4 * height, 95), 2);
	ink_rows(x + 5, y + 5, 90, height, &left, &right);
	CHECK(right >= 88 && left < 4);
	/* embedded changes: a color, and a margin; the port is as before */
	static const uint8_t changes[] = {1, 'C', 5, 0, 1, 'L', 20, 0, 'M', 1, 'S', 1, 0, 'M', 1, 'Q'};
	iigs_guest_write(m.memory, TEXT, changes, sizeof(changes));
	uint8_t before[PORT_SIZE], after[PORT_SIZE];
	iigs_guest_read(m.memory, window, before, sizeof(before));
	TOOL(0x2014, TEXT, sizeof(changes), rectangle_at(5, 5, 5 + 4 * height, 95), 0);
	iigs_guest_read(m.memory, window, after, sizeof(after));
	CHECK(!memcmp(before, after, sizeof(before)));
	ink_rows(x + 5, y + 5, 90, height, &left, &right);
	CHECK(left >= 20 && left < 24);
	bool colored = false, other = false;
	for (int v = 0; v < height; ++v)
		for (int h = left; h < right; ++h) {
			unsigned pixel = pixel_of(x + 5 + h, y + 5 + v);
			colored = colored || pixel == (desk_width == 640 ? 1 : 5);
			other = other || (pixel != (desk_width == 640 ? 1 : 5) && pixel != (desk_width == 640 ? 3 : 15));
		}
	CHECK(colored && !other);
	/* no room, no text, and text that is not there */
	TOOL(0x2014, TEXT, 5, rectangle_at(5, 5, 5 + height, 6), 1);
	CHECK(!tool_error);
	TOOL(0x2014, TEXT, 0, rectangle_at(5, 5, 5 + height, 50), 1);
	CHECK(!ink_rows(x + 5, y + 5, 45, height, &left, &right));
}

/* A click as TaskMaster hands it on; the button is up, so that it ends where it began, or at release when that is in the queue. */
static void click(uint32_t line, int x, int y, uint32_t when, unsigned modifiers, int release)
{
	TOOL(0x1506, 0xffff, 0);
	if (release) {
		CHECK(!TOOL(0x1406, 2, 0));
		managers.events.queue[0].where = (Point){(short)y, (short)release};
	}
	WORDS(EVENT, 1, 0, 0, when & 0xffff, when >> 16, y, x, modifiers);
	TOOL(0x0d14, EVENT, line);
}

static bool selected(uint32_t line, int from, int to)
{
	uint32_t record = get_long(line);
	return !tool_error && get_word(record + 0x20) == from && get_word(record + 0x22) == to;
}

static void clicks(uint32_t window)
{
	static const char sample[] = "One two  three";
	int x = 10 - get_word(window + PORT_BOUNDS + 2), y = 35 - get_word(window + PORT_BOUNDS);
	uint32_t line = line_in(30, 10, 46, 200, 60);
	iigs_guest_write(m.memory, TEXT, sample, 14);
	TOOL(0x0b14, TEXT, 14, line);
	int two = x + (int)TOOL(0xab04, TEXT, 5), three = x + (int)TOOL(0xab04, TEXT, 11);
	click(line, two + 1, y, 1000, 0, 0);
	CHECK(selected(line, 5, 5));
	click(line, two + 1, y, 1005, 0, 0);
	CHECK(selected(line, 4, 9));
	click(line, two + 1, y, 1010, 0, 0);
	CHECK(selected(line, 0, 14));
	/* another place, or much later: a first click again */
	click(line, three + 1, y, 1015, 0, 0);
	CHECK(selected(line, 11, 11));
	click(line, three + 1, y, 9000, 0, 0);
	CHECK(selected(line, 11, 11));
	/* with Shift, then dragging: by characters, and by words after a double click */
	click(line, two + 1, y, 20000, 0x200, 0);
	CHECK(selected(line, 5, 11));
	click(line, two + 1, y, 30000, 0, three + 1);
	CHECK(selected(line, 5, 11) && !TOOL(0x0b06, 4, EVENT));
	click(line, two + 1, y, 40000, 0, 0);
	click(line, two + 1, y, 40005, 0, three + 1);
	CHECK(selected(line, 4, 14));
	/* outside the view rectangle */
	click(line, two + 1, y + 40, 50000, 0, 0);
	CHECK(selected(line, 4, 14));
	TOOL(0x0a14, line);
	TOOL(0x9404, system);
}

/* A password field gives nothing to the scrap and does not show where its words end. */
static void secrets(uint32_t window)
{
	int x = 10 - get_word(window + PORT_BOUNDS + 2), y = 35 - get_word(window + PORT_BOUNDS);
	uint32_t open = line_in(50, 10, 66, 200, 60), secret = line_in(30, 10, 46, 200, 0x8000 | 60);
	iigs_guest_write(m.memory, TEXT, "One two", 7);
	TOOL(0x0b14, TEXT, 7, open);
	TOOL(0x0b14, TEXT, 7, secret);
	TOOL(0x0e14, 0, 3, open);
	CHECK(!TOOL(0x1314, open) && TOOL(0x1c14) == 3);
	TOOL(0x0e14, 0, 7, secret);
	CHECK(!TOOL(0x1314, secret) && !tool_error && TOOL(0x1c14) == 3);
	CHECK(!TOOL(0x1214, secret) && !tool_error && TOOL(0x1c14) == 3 && TOOL(0x2314, secret) == 7 && selected(secret, 0, 7));
	TOOL(0x0e14, 7, 7, secret);
	TOOL(0x1114, 8, 0x800, secret);
	CHECK(selected(secret, 0, 0));
	TOOL(0x1114, 21, 0x800, secret);
	CHECK(selected(secret, 7, 7));
	click(secret, x + 2, y, 70000, 0, 0);
	click(secret, x + 2, y, 70005, 0, 0);
	CHECK(selected(secret, 0, 7));
	/* The scrap can be put into it. */
	TOOL(0x1414, secret);
	CHECK(TOOL(0x2314, secret) == 3 && !memcmp(m.memory->ram + get_long(get_long(get_long(secret))), "One", 3));
	TOOL(0x0a14, open);
	TOOL(0x0a14, secret);
}

static void classify(void)
{
	static const struct {
		unsigned what;
		uint8_t key;
		uint32_t bits;
	} keys[] = {{3, '7', 0x4801}, {5, 'b', 0x3801}, {3, 'F', 0x3801}, {3, 'z', 0x1801},
		{3, ' ', 0x801}, {3, 8, 0x8001}, {3, 21, 0x8001}, {3, 0x7f, 0x8001}, {3, 6, 0x8001}, {3, 0x18, 0x8001}, {3, 0x19, 0x8001}, {3, 13, 1},
		{4, 'b', 0}, {1, 0, 0}};
	for (unsigned i = 0; i < sizeof(keys) / sizeof(*keys); ++i) {
		WORDS(EVENT, keys[i].what, keys[i].key, 0, 0, 0, 0, 0, 0);
		CHECK(TOOL(0x2514, EVENT) == keys[i].bits && !tool_error);
	}
}

/* What the embedded change of the font needs, and lines that are hard to break */
static void more_boxes(uint32_t window)
{
	int x = 5 - get_word(window + PORT_BOUNDS + 2), y = 5 - get_word(window + PORT_BOUNDS), left, right, wide, high;
	int16_t info[4];
	iigs_text_info(&qd, info);
	int height = info[0] + info[1] + info[3];
	/* a word that is longer than the box is split; the spaces where a line ends are not on the next one */
	iigs_guest_write(m.memory, TEXT, "MMMMMMMMMMMM", 12);
	TOOL(0x2014, TEXT, 12, rectangle_at(5, 5, 5 + 6 * height, 45), 0);
	CHECK(ink_rows(x, y, 40, 6 * height, &left, &right) > 2 * height && left < 4 && right <= 40);
	TOOL(0x2014, TEXT, 12, rectangle_at(5, 5, 5 + 6 * height, 6), 0);
	CHECK(!tool_error);
	iigs_guest_write(m.memory, TEXT, "MMM   MMM", 9);
	TOOL(0x2014, TEXT, 9, rectangle_at(5, 5, 5 + 6 * height, 45), 0);
	CHECK(ink_rows(x, y + height, 40, height, &left, &right) && left < 4);
	/* a larger font makes the line higher, and the port has its own again */
	static const uint8_t change[] = {1, 'F', 0xfe, 0xff, 0, 16, 'M'};
	uint8_t before[PORT_SIZE], after[PORT_SIZE];
	iigs_guest_write(m.memory, TEXT, change, sizeof(change));
	TOOL(0x5504, rectangle_at(0, 0, 100, 100));
	TOOL(0x2014, TEXT, sizeof(change), rectangle_at(5, 5, 5 + 6 * height, 95), 0);
	high = ink_rows(x, y, 90, 6 * height, &left, &wide);
	TOOL(0x021b, m.id, 0x1400);
	CHECK(!tool_error);
	iigs_guest_read(m.memory, window, before, sizeof(before));
	TOOL(0x2014, TEXT, sizeof(change), rectangle_at(5, 5, 5 + 6 * height, 95), 0);
	iigs_guest_read(m.memory, window, after, sizeof(after));
	CHECK(!tool_error && !memcmp(before, after, sizeof(before)));
	CHECK(ink_rows(x, y, 90, 6 * height, &left, &right) >= high && right >= wide);
	TOOL(0x031b);
}

int main(int count, char **names)
{
	open_desk(count > 1 && atoi(names[1]) == 640);
	check_rows(0x14, 34);
	WORDS(DATA, 0, 0, 0, 0);
	CHECK(TOOL(0x0914, DATA, DATA, 10) == 0 && tool_error == 0x1403);
	TOOL(0x0514);
	CHECK(!tool_error && TOOL(0x0414) == 0x0302 && TOOL(0x0614) == 0);
	TOOL(0x0314);
	CHECK(tool_error == 0x1403);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x0214, m.id, 0x1300);
	CHECK(!tool_error && TOOL(0x0614) == 0xffff);
	TOOL(0x0214, m.id, 0x1300);
	CHECK(tool_error == 0x1401);
	TOOL(0x0514);
	CHECK(tool_error == 0x1402);
	memset(m.memory->ram + DATA + 0x100, 0, 78);
	WORDS(DATA + 0x100, 78, 0x80a0);
	WORDS(DATA + 0x100 + 62, 50, 20, 180, 280, -1, -1);
	uint32_t window = TOOL(0x090e, DATA + 0x100);
	CHECK(window);
	TOOL(0x1b04, window);
	uint32_t line = line_in(10, 10, 26, 200, 30);
	editing(line, 30);
	/* a password field: the text is the program's, the screen has the other character */
	uint32_t secret = line_in(60, 10, 76, 200, 0x8000 | 12);
	iigs_guest_write(m.memory, TEXT, "word", 4);
	TOOL(0x0b14, TEXT, 4, secret);
	TOOL(0x1114, 'x', 0, secret);
	CHECK(!memcmp(m.memory->ram + get_long(get_long(get_long(secret))), "wordx", 5));
	TOOL(0x1114, 0x7f, 0, secret);
	TOOL(0x0e14, 1, 3, secret);
	TOOL(0x1114, 'y', 0, secret);
	CHECK(!memcmp(m.memory->ram + get_long(get_long(get_long(secret))), "wyd", 3) && TOOL(0x2314, secret) == 3);
	drawing(window);
	boxes(window);
	more_boxes(window);
	clicks(window);
	secrets(window);
	classify();
	/* the desk scrap */
	iigs_guest_write(m.memory, TEXT, "over", 4);
	TOOL(0x0b14, TEXT, 4, line);
	TOOL(0x0e14, 0, 4, line);
	TOOL(0x1314, line);
	TOOL(0x1a14);
	TOOL(0x1d14, 0);
	CHECK(TOOL(0x1c14) == 0);
	TOOL(0x1914);
	CHECK(!tool_error && TOOL(0x1c14) == 4 && !memcmp(m.memory->ram + get_long(TOOL(0x1b14)), "over", 4));
	TOOL(0x1d14, 1000);
	CHECK(TOOL(0x1c14) == 256);
	/* handles that are none */
	TOOL(0x1114, 'x', 0, 0x4242);
	TOOL(0x0a14, 0x4242);
	CHECK(TOOL(0x2314, 0x4242) == 0 && !tool_error);
	TOOL(0x0314);
	CHECK(!managers.lines.list && !tool_error);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
