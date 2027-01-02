// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// AlertWindow, ErrorWindow and CompileText of the Window Manager, with posted keys and clicks. What is on the screen while an alert waits
// is looked at in a copy, which the sound routine of the Dialog Manager makes when a click is outside of the alert.
#include "classic_desk.h"

#define SOURCE (DATA + 0x100)
#define ARRAY (DATA + 0x800)
#define STRINGS (DATA + 0x900)
#define SOUND (DATA + 0x1400)
#define PICTURE (DATA + 0x1500)
#define COPY 0x030000u /* of the screen */

static const Rect custom = {40, 60, 140, 260};
static int across; /* pixels of a mode for one of 320 mode */

static unsigned copied(int x, int y)
{
	const unsigned bits = across == 2 ? 2 : 4, per = 8 / bits;
	const uint8_t byte = m.memory->ram[COPY + (unsigned)y * IIGS_SCREEN_ROW + (unsigned)x / per];
	return byte >> (8 - bits - bits * ((unsigned)x % per)) & ((1u << bits) - 1);
}

/* Whether the copy has anything but white in a part of an alert at a place */
static bool ink(const Rect *alert, int left, int top, int right, int bottom)
{
	const unsigned white = across == 2 ? 3 : 15;
	for (int y = alert->top + top; y < alert->top + bottom; ++y)
		for (int x = alert->left + left; x < alert->left + right; ++x)
			if (copied(x, y) != white)
				return true;
	return false;
}

static void key(uint8_t character)
{
	TOOL(0x1406, 3, character);
	CHECK(!tool_error);
}

static void click(int x, int y)
{
	const Point where = {.v = (short)y, .h = (short)x};
	const uint32_t count = managers.events.count;
	CHECK(!TOOL(0x1406, 1, 0) && !TOOL(0x1406, 2, 0));
	managers.events.queue[count].where = managers.events.queue[count + 1].where = where;
}

/* The next alert gets a copy made, before what follows in the queue. */
static void look(void)
{
	memset(m.memory->ram + COPY, 0, IIGS_SCREEN_BYTES);
	TOOL(0x1506, 0xffff, 0);
	click(2, 190);
}

static uint32_t string_at(unsigned slot, const char *text, bool counted)
{
	const uint32_t address = STRINGS + 0x100 * slot;
	const size_t length = strlen(text);
	if (counted)
		m.memory->ram[address] = (uint8_t)length;
	memcpy(m.memory->ram + address + counted, text, length + !counted);
	put(ARRAY + 4 * slot, 4, address);
	return address;
}

static uint32_t source(const char *text)
{
	strcpy((char *)m.memory->ram + SOURCE, text);
	return SOURCE;
}

/* A string that begins with the custom rectangle */
static uint32_t placed(const Rect *rect, const char *text)
{
	m.memory->ram[SOURCE] = '0';
	iigs_pack_rect(m.memory->ram + SOURCE + 1, rect);
	strcpy((char *)m.memory->ram + SOURCE + 9, text);
	return SOURCE;
}

static bool compiled(unsigned type, const char *text, const char *wanted)
{
	uint32_t address, size;
	const uint32_t handle = TOOL(0x600e, type, ARRAY, source(text), (uint32_t)strlen(text));
	CHECK(!tool_error && iigs_guest_block(&qd, handle, &address, &size));
	const bool good = size == strlen(wanted) && !memcmp(m.memory->ram + address, wanted, size);
	if (!good)
		fprintf(stderr, "\"%.*s\", not \"%s\"\n", (int)size, (const char *)m.memory->ram + address, wanted);
	CHECK(!iigs_mm_dispose(m.mm, handle));
	return good;
}

static void texts(void)
{
	char many[601];
	string_at(0, "zero", false);
	string_at(1, "", false);
	string_at(9, "nine", false);
	CHECK(compiled(0, "#0,#1,#2,#3,#4,#5,#6", "OK,Cancel,Yes,No,Try again,Quit,Continue"));
	CHECK(compiled(0, "*0-*1-*9", "zero--nine"));
	CHECK(compiled(0, "**0##0*a#7*", "*0#0*a#7*"));
	CHECK(compiled(0, "^/", "^/"));
	string_at(0, "counted", true);
	CHECK(compiled(1, "<*0>", "<counted>"));
	/* more than 64 KB */
	char longest[256];
	memset(longest, 'x', 255);
	longest[255] = 0;
	string_at(0, longest, true);
	for (unsigned i = 0; i < 600; i += 2)
		memcpy(many + i, "*0", 3);
	CHECK(TOOL(0x600e, 1, ARRAY, source(many), 600) == 0 && tool_error == 0x0e04);
	many[512] = 0;
	uint32_t handle = TOOL(0x600e, 1, ARRAY, source(many), 512), address, size;
	CHECK(!tool_error && iigs_guest_block(&qd, handle, &address, &size) && size == 256 * 255);
	CHECK(!iigs_mm_dispose(m.mm, handle));
}

static void alerts(void)
{
	/* One button in the middle: 7 pixels from the bottom, 13 high */
	const int middle = (custom.left + custom.right) / 2, button = custom.bottom - 13;
	look();
	click(middle, button);
	CHECK(TOOL(0x590e, 0, 0, placed(&custom, "0/Message/Button")) == 0 && !tool_error && !managers.windows.list && !managers.dialogs.list);
	CHECK(ink(&custom, 6 * across, 6, 60 * across, 24));          /* the message begins at the left */
	CHECK(ink(&custom, 90, 80, 110, 93) && !ink(&custom, 4, 76, 50, 94));
	CHECK(!ink(&custom, 4, 40, 190, 70));
	/* No caret: Return is nothing, and the click after it counts. */
	TOOL(0x1506, 0xffff, 0);
	key('\r');
	click(middle, button);
	CHECK(TOOL(0x590e, 0, 0, placed(&custom, "0/Message/A")) == 0);

	/* Three buttons of one width with equal distances; the caret marks the second. */
	look();
	key('\r');
	CHECK(TOOL(0x590e, 0, 0, placed(&custom, "0/Which one?/#1/^B/C")) == 1);
	for (int i = 0; i < 3; ++i) {
		TOOL(0x1506, 0xffff, 0);
		click(custom.left + (2 * i + 1) * 200 / 6, button);
		CHECK(TOOL(0x590e, 0, 0, placed(&custom, "0/Which one?/#1/^B/C")) == (uint32_t)i);
	}
	/* A fourth title is no button, and its caret marks none. */
	TOOL(0x1506, 0xffff, 0);
	key('\r');
	click(custom.left + 500 / 3, button);
	CHECK(TOOL(0x590e, 0, 0, placed(&custom, "0/Which one?/A/B/C/^D/E")) == 2);

	/* Another separator; substitution comes before the separators are looked for, and a caret alone goes out of the message. */
	string_at(0, "A|^B", false);
	look();
	key('\r');
	CHECK(TOOL(0x590e, 0, ARRAY, placed(&custom, "0|a/b ^c|*0")) == 1);

	/* the icons of an alert */
	for (char icon = '0'; icon <= '4'; ++icon) {
		char text[] = "0//^#0";
		text[0] = icon;
		if (icon == '1')
			continue;
		look();
		key('\r');
		CHECK(TOOL(0x590e, 0, 0, placed(&custom, text)) == 0);
		CHECK(ink(&custom, 8 * across, 8, 40 * across, 40) == (icon != '0'));
		CHECK(!ink(&custom, 42 * across, 4, 90 * across, 70));
	}
	/* an icon of the program, 4 bytes wide and 10 lines high; the message begins after it */
	memset(m.memory->ram + PICTURE, 0x55, 40);
	placed(&custom, "1");
	put(SOURCE + 10, 4, PICTURE);
	WORDS(SOURCE + 14, 4, 10);
	strcpy((char *)m.memory->ram + SOURCE + 18, "/M/^#0");
	look();
	key('\r');
	CHECK(TOOL(0x590e, 0, 0, SOURCE) == 0 && !tool_error);
	const unsigned value = across == 2 ? 1 : 5;
	const int width = across == 2 ? 16 : 8, left = custom.left + 8 * across, top = custom.top + 8;
	CHECK(copied(left, top) == value && copied(left + width - 1, top + 9) == value && copied(left + width, top) != value);
	CHECK(copied(left, top + 10) != value && ink(&custom, 16 * across + width, 6, 30 * across + width, 24));

	/* The sizes of table 52-1, by a handle and with Pascal strings */
	static const int sizes[9][2] = {{152, 200}, {176, 228}, {252, 300}, {252, 352}, {252, 400}, {300, 452}, {300, 500}, {300, 552}, {300, 600}};
	uint32_t handle, address, size;
	CHECK(!iigs_mm_allocate(m.mm, 64, m.id, 0, 0, &handle) && iigs_guest_block(&qd, handle, &address, &size));
	string_at(0, "string", true);
	for (unsigned i = 0; i < 9; ++i) {
		strcpy((char *)m.memory->ram + address, "10/A *0/^#0");
		m.memory->ram[address] = (uint8_t)('1' + i);
		look();
		key('\r');
		CHECK(TOOL(0x590e, 3, ARRAY, handle) == 0 && !tool_error);
		const int half = sizes[i][across - 1] / 2, line = 100;
		const Rect whole = {(short)line, (short)(160 * across - half), (short)(line + 1), (short)(160 * across + half)};
		CHECK(!ink(&whole, 0, 0, 4, 1) && ink(&whole, whole.left < 12 ? -whole.left : -12, 0, 0, 1));
	}
	CHECK(!iigs_mm_dispose(m.mm, handle));

	/* No title, no string, and a reference that is none: nothing to wait for */
	TOOL(0x1506, 0xffff, 0);
	CHECK(TOOL(0x590e, 0, 0, source("20/Message")) == 0 && !tool_error);
	CHECK(TOOL(0x590e, 0, 0, source("")) == 0 && !tool_error);
	CHECK(TOOL(0x590e, 2, 0, 1234) == 0 && !tool_error);
	CHECK(!managers.windows.list);
}

static void errors(void)
{
	const uint32_t reason = string_at(0, "a reason", false);
	TOOL(0x1506, 0xffff, 0);
	for (unsigned number = 0; number < 0xa0; ++number) {
		key('\r');
		CHECK(TOOL(0x620e, 0, reason, number) == 0 && !tool_error && !managers.windows.list && !managers.dialogs.list);
	}
}

int main(int count, char **names)
{
	/* PHB, LDX #$2000, LDY #0, LDA #31999, MVN $E1,$03, PLB; the parameter goes: LDA 2,S, STA 4,S, SEP #$20, LDA 1,S, STA 3,S, REP #$20,
	 * PLA, RTL */
	static const uint8_t sound[] = {0x8b, 0xa2, 0x00, 0x20, 0xa0, 0, 0, 0xa9, 0xff, 0x7c, 0x54, COPY >> 16, 0xe1, 0xab, 0xa3, 2, 0x83, 4,
		0xe2, 0x20, 0xa3, 1, 0x83, 3, 0xc2, 0x20, 0x68, 0x6b};
	open_desk(count > 1 && atoi(names[1]) == 640);
	across = desk_width / 320;
	memcpy(m.memory->ram + SOUND, sound, sizeof(sound));
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x0210, m.id, 0x1200);
	TOOL(0x0214, m.id, 0x1300);
	TOOL(0x0215, m.id);
	TOOL(0x0915, SOUND);
	CHECK(!tool_error);
	texts();
	alerts();
	errors();
	TOOL(0x0315);
	TOOL(0x0314);
	TOOL(0x0310);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
