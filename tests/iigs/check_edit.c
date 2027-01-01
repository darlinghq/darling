// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "classic_desk.h"

enum { PARAM = DATA + 0x100, TEXT = DATA + 0x200, RESULT = DATA + 0x400, EVENT = DATA + 0x500 };


static void template_at(bool control)
{
	uint8_t bytes[0x56] = {0};
	iigs_write(bytes, 2, 23);
	iigs_write(bytes + 2, 4, 17);
	iigs_pack_rect(bytes + 6, &(Rect){10, 10, 100, 140});
	iigs_write(bytes + 0x0e, 4, 0x85000000);
	iigs_write(bytes + 0x14, 2, control ? 0x7c00 : 0x7400);
	iigs_write(bytes + 0x1a, 4, control ? 0x41800000 : 0xc0800000);
	memset(bytes + 0x1e, 0xff, 8);
	iigs_write(bytes + 0x26, 4, control ? UINT32_MAX : 0);
	iigs_write(bytes + 0x36, 2, 5);
	iigs_write(bytes + 0x38, 4, TEXT);
	iigs_write(bytes + 0x3c, 4, 7);
	iigs_write(bytes + 0x40, 4, control ? 0 : 64);
	CHECK(iigs_guest_write(m.memory, PARAM, bytes, sizeof(bytes)));
	CHECK(iigs_guest_write(m.memory, TEXT, "one\rtwo", 7));
}

static void offsets(uint32_t edit)
{
	for (uint32_t i = 0; i <= 7; ++i) {
		TOOL(0x2022, i, RESULT, RESULT + 4, edit);
		CHECK(!tool_error);
		CHECK(TOOL(0x2122, get_long(RESULT), get_long(RESULT + 4), edit) == i && !tool_error);
	}
}

static void record_test(void)
{
	template_at(false);
	uint32_t edit = TOOL(0x0922, PARAM);
	CHECK(edit && !tool_error);
	uint32_t record = get_long(edit);
	CHECK(get_long(record + 0x2c) == 7 && !(m.memory->ram[record + 0x10] & 64));
	offsets(edit);
	TOOL(0x0d22, RESULT, 2, edit);
	CHECK(!tool_error && get_long(RESULT) == 7 && get_long(RESULT + 4) == 2);
	TOOL(0x1d22, 4, 7, edit);
	CHECK(!tool_error);
	CHECK(TOOL(0x0c22, 0x20, RESULT, 4, 0, 0, edit) == 7 && !tool_error);
	CHECK(!memcmp(m.memory->ram + RESULT, "\3two", 4));
	TOOL(0x1722, edit);
	CHECK(!tool_error && TOOL(0x0f16, 0) == 3 && TOOL(0x0f16, 0x64) > 0);
	TOOL(0x1922, edit);
	CHECK(!tool_error && get_long(record + 0x2c) == 4);
	TOOL(0x1822, edit);
	CHECK(!tool_error && get_long(record + 0x2c) == 7);
	TOOL(0x0c22, 5, RESULT, 6, 0, 0, edit);
	CHECK(tool_error == 0x2208 && TOOL(0x2722, 0xffff, edit) == 0x2208);
	CHECK(TOOL(0x2722, 0, edit) == 0);
	TOOL(0x0a22, edit);
	CHECK(!tool_error);
	TOOL(0x1222, edit);
	CHECK(tool_error == 0x2203);
}

static void definition_test(uint32_t control)
{
	uint32_t procedure = TOOL(0x2222);
	CHECK(procedure && !tool_error);
	/* Push the CDEF result space, record-size message, parameter and handle, then call its entry point. */
	const uint8_t code[] = {
		0xf4, 0, 0, 0xf4, 0, 0, 0xf4, 12, 0, 0xf4, 0, 0, 0xf4, 0, 0,
		0xf4, (uint8_t)(control >> 16), (uint8_t)(control >> 24), 0xf4, (uint8_t)control, (uint8_t)(control >> 8),
		0x22, (uint8_t)procedure, (uint8_t)(procedure >> 8), (uint8_t)(procedure >> 16), 0xdb
	};
	CHECK(iigs_guest_write(m.memory, CODE, code, sizeof(code)));
	struct iigs_cpu cpu = {.memory = m.memory, .s = STACK, .pc = (uint16_t)CODE, .pbr = CODE >> 16, .dbr = CODE >> 16};
	iigs_dispatch_install(&dispatch, &cpu);
	CHECK(iigs_cpu_run(&cpu, 1000000) == IIGS_STOP_STP && cpu.s == STACK - 4);
	CHECK(get_long(cpu.s + 1u) >= 0x106);
}

/* The pixels of the screen where the control's scroll bar is: the bounds of the control end at 140 of a window whose content begins
   20 pixels from the left and 50 lines down, and the size box is below the bar. */
static void bar_pixels(uint8_t *pixels)
{
	const int per_byte = desk_width == 640 ? 4 : 2, left = (20 + 140 - 16) / per_byte, bytes = 16 / per_byte;
	for (int y = 50 + 10; y < 50 + 100 - 16; ++y, pixels += bytes)
		memcpy(pixels, m.memory->ram + IIGS_SCREEN + y * 160 + left, (size_t)bytes);
}

/* What TextEdit shows of its scroll bar after it has painted the text is what the Control Manager shows. */
static void bar_test(uint32_t window, uint32_t control)
{
	enum { LONG = 2000, PIXELS = (100 - 16 - 10) * 8 };
	uint32_t text = TOOL(0x0902, LONG, m.id, 0, 0);
	CHECK(text && !tool_error);
	uint32_t at = get_long(text) & 0xffffff;
	for (unsigned i = 0; i < LONG; ++i)
		m.memory->ram[at + i] = i % 10 == 9 ? '\r' : 'a';
	TOOL(0x0b22, 5, at, LONG, 0, 0, control);
	CHECK(!tool_error);
	TOOL(0x1010, window);
	TOOL(0x1d22, LONG / 2, LONG / 2, control);
	CHECK(!tool_error);
	RunCurrentEventLoop(0.1); /* the screen as it is now is what the host last saw */
	TOOL(0x1222, control);
	CHECK(!tool_error);
	uint8_t after_edit[PIXELS] = {0}, after_control[PIXELS] = {0};
	bar_pixels(after_edit);
	TOOL(0x2510, get_long(get_long(control) + 0x92));
	bar_pixels(after_control);
	CHECK(!memcmp(after_edit, after_control, sizeof(after_edit)));
	TOOL(0x1002, text);
}

static void control_test(uint32_t window)
{
	template_at(true);
	uint32_t control = TOOL(0x3110, window, 0, PARAM);
	CHECK(control && !tool_error);
	uint32_t record = get_long(control);
	CHECK(get_long(record + 0x14) == 0x85000000);
	definition_test(control);
	CHECK(get_long(record + 0x92) && get_long(record + 0x92) != UINT32_MAX && get_long(record + 0xae));
	TOOL(0x0f22, control);
	CHECK(!tool_error && (get_word(record + 0x3c) & 0x8000));
	TOOL(0x1d22, 7, 7, 0);
	CHECK(!tool_error);
	uint8_t event[IIGS_EVENT_SIZE];
	iigs_event_pack(event, &(struct iigs_event){.what = keyDown, .message = '!'});
	CHECK(iigs_guest_write(m.memory, EVENT, event, sizeof(event)));
	TOOL(0x1422, EVENT, 0);
	CHECK(!tool_error && (m.memory->ram[record + 0x10] & 64));
	CHECK(TOOL(0x0c22, 5, RESULT, 8, 0, 0, control) == 8 && !tool_error);
	CHECK(!memcmp(m.memory->ram + RESULT, "one\rtwo!", 8));

	/* The handle form consumes the same template, even if a later call moves its block. */
	uint32_t template = TOOL(0x0902, 0x56, m.id, 0, 0);
	CHECK(template && !tool_error && iigs_guest_write(m.memory, get_long(template), m.memory->ram + PARAM, 0x56));
	uint32_t second = TOOL(0x3110, window, 1, template);
	CHECK(second && second != control && !tool_error);
	TOOL(0x0a22, second);
	CHECK(!tool_error);
	TOOL(0x1002, template);
	CHECK(!tool_error);

	bar_test(window, control);

	/* The guest can shrink or dispose the record handle between calls. */
	TOOL(0x1902, 26, control);
	CHECK(!tool_error);
	TOOL(0x1222, control);
	CHECK(tool_error == 0x2203);
}

int main(int argc, char **argv)
{
	open_desk(argc > 1 && atoi(argv[1]) == 640);
	TOOL(0x0222, m.id, 0x1600);
	CHECK(tool_error == 0x220d);
	TOOL(0x0206, 0x1100, 0, 0, (uint32_t)desk_width, 0, 200, m.id);
	TOOL(0x020e, m.id);
	TOOL(0x0210, m.id, 0x1200);
	TOOL(0x0216);
	TOOL(0x021b, m.id, 0x1400);
	CHECK(!tool_error);
	TOOL(0x0222, m.id, 0x1600);
	CHECK(!tool_error && TOOL(0x0622) == 0xffff);
	memset(m.memory->ram + DATA, 0, 78);
	WORDS(DATA, 78, 0x80a0);
	WORDS(DATA + 62, 50, 20, 180, 280, -1, -1);
	uint32_t window = TOOL(0x090e, DATA);
	CHECK(window && !tool_error);
	TOOL(0x1b04, window);
	record_test();
	control_test(window);
	TOOL(0x0322);
	CHECK(!tool_error);
	TOOL(0x031b);
	TOOL(0x0316);
	TOOL(0x0310);
	TOOL(0x030e);
	TOOL(0x0306);
	close_desk();
	return 0;
}
