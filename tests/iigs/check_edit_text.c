// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_edit_data.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "%d: %s\n", __LINE__, #condition); exit(1); } } while (0)

static uint32_t seed = 0x18471ea7;

static uint32_t random_value(uint32_t limit)
{
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;
	return seed % limit;
}

static uint16_t width(void *ignored, uint32_t font, uint8_t byte)
{
	(void)ignored;
	return (uint16_t)(byte == ' ' ? 1 : 2 + (font >> 24 & 3));
}

static void height(void *ignored, uint32_t font, uint16_t *ascent, uint16_t *descent)
{
	(void)ignored;
	*ascent = (uint16_t)(4 + (font >> 24 & 3));
	*descent = 2;
}

static struct iigs_edit_style base = {.font = 0x0800fffe, .fore = 0xffff};

static void init(struct iigs_edit_text *text, struct iigs_edit_ruler ruler, bool wrap)
{
	iigs_edit_text_init(text, base, (struct iigs_edit_metrics){width, height, NULL});
	CHECK(iigs_edit_ruler_set(text, &ruler, wrap));
}

static void put(struct iigs_edit_text *text, const char *bytes)
{
	CHECK(iigs_edit_replace(text, 0, text->length, (const uint8_t *)bytes, NULL, (uint32_t)strlen(bytes), base));
}

static bool no_break(void *ignored, uint8_t byte, bool *wrap)
{
	(void)ignored;
	(void)byte;
	*wrap = false;
	return true;
}

static void ruler_cases(void)
{
	struct iigs_edit_text text;
	uint16_t tabs[] = {7, 17, 26};
	struct iigs_edit_ruler ruler = {.left = 1, .indent = 3, .right = 17, .tab_type = 2, .tab_count = 3, .tabs = tabs};
	init(&text, ruler, false);
	put(&text, "a\tb\rxy\r");
	CHECK(iigs_edit_layout(&text));
	CHECK(text.line_count == 3 && text.lines[0].x == 3 && text.lines[1].x == 3 && text.lines[2].start == 7);
	int64_t x, y;
	iigs_edit_offset_point(&text, 2, &x, &y);
	CHECK(x == 7 && y == 0);
	ruler.tab_type = 1;
	ruler.interval = 6;
	ruler.tab_count = 0;
	CHECK(iigs_edit_ruler_set(&text, &ruler, true));
	CHECK(iigs_edit_layout(&text));
	iigs_edit_offset_point(&text, 2, &x, &y);
	CHECK(x == 6);
	ruler.tab_type = 0;
	ruler.just = -1;
	ruler.leading = -2;
	CHECK(iigs_edit_ruler_set(&text, &ruler, true));
	CHECK(iigs_edit_layout(&text));
	CHECK(text.lines[0].x == 12 && text.lines[1].top == 4);
	ruler.just = 1;
	CHECK(iigs_edit_ruler_set(&text, &ruler, true));
	CHECK(iigs_edit_layout(&text) && text.lines[0].x == 7);
	ruler.just = 2;
	ruler.right = 13;
	put(&text, "aa bb cc");
	CHECK(iigs_edit_ruler_set(&text, &ruler, true));
	CHECK(iigs_edit_layout(&text) && text.line_count == 2 && text.lines[0].width == 10);
	CHECK(text.lines[1].start == 6 && text.lines[1].x == 1);
	for (uint32_t i = 0; i <= text.length; ++i) {
		iigs_edit_offset_point(&text, i, &x, &y);
		CHECK(iigs_edit_point_offset(&text, x, y) == i);
	}
	text.wrap_hook = no_break;
	CHECK(iigs_edit_ruler_set(&text, &ruler, true));
	CHECK(iigs_edit_layout(&text) && text.line_count == 1);
	iigs_edit_text_destroy(&text);
}

static void styles_and_undo(void)
{
	struct iigs_edit_text text;
	init(&text, (struct iigs_edit_ruler){.right = 80}, true);
	put(&text, "abc");
	iigs_edit_select(&text, 1, 3);
	struct iigs_edit_style style = {.font = 0x0b070015, .fore = 0x5555, .back = 0xaaaa, .data = 12};
	CHECK(iigs_edit_change_style(&text, 126, style, false));
	CHECK(iigs_edit_style_equal(iigs_edit_cell_at(&text, 1).style, style));
	CHECK(iigs_edit_layout(&text) && text.lines[0].ascent == 7);
	CHECK(iigs_edit_change_style(&text, 1, style, false));
	CHECK(iigs_edit_cell_at(&text, 2).style.font == 0x0b000015);
	CHECK(iigs_edit_undo(&text) && iigs_edit_style_equal(iigs_edit_cell_at(&text, 2).style, style));
	CHECK(!iigs_edit_change_style(&text, 3, style, false));
	CHECK(iigs_edit_key(&text, 127, 0, 0, 12, false) == IIGS_EDIT_CHANGED && text.length == 1);
	CHECK(iigs_edit_undo(&text) && text.length == 3 && iigs_edit_last(&text) == 3);
	CHECK(iigs_edit_key(&text, 'Z', 0, 0, 12, false) == IIGS_EDIT_CHANGED && text.length == 2);
	CHECK(iigs_edit_undo(&text) && iigs_edit_cell_at(&text, 2).byte == 'c');
	iigs_edit_select(&text, 1, 1);
	CHECK(iigs_edit_change_style(&text, 16, style, false));
	CHECK(iigs_edit_typing_style(&text).fore == style.fore);
	CHECK(iigs_edit_undo(&text) && iigs_edit_typing_style(&text).fore == base.fore);
	CHECK(iigs_edit_change_style(&text, 16, style, true));
	CHECK(iigs_edit_cell_at(&text, 0).style.fore == style.fore && iigs_edit_cell_at(&text, 2).style.fore == style.fore);

	uint8_t *bytes;
	uint32_t size, unique;
	CHECK(!iigs_edit_encode_format(&text, 0, text.length, &bytes, &size, &unique) && unique == 2);
	struct iigs_edit_style *decoded = NULL, initial = base;
	struct iigs_edit_ruler ruler = {0};
	CHECK(!iigs_edit_decode_format((struct iigs_edit_span){bytes, size}, text.length, &ruler, &decoded, &initial));
	for (uint32_t i = 0; i < text.length; ++i)
		CHECK(iigs_edit_style_equal(iigs_edit_cell_at(&text, i).style, decoded[i]));
	free(decoded);
	free(ruler.tabs);
	free(bytes);
	struct iigs_edit_ruler replacement = {.right = 10, .just = -1};
	iigs_edit_adopt_ruler(&text, &replacement, false);
	CHECK(text.ruler.right == 10 && text.ruler.just == -1);
	CHECK(iigs_edit_undo(&text) && text.ruler.right == 80 && text.ruler.just == 0);
	CHECK(iigs_edit_compact(&text) && text.length == text.capacity);
	iigs_edit_text_destroy(&text);
}

static void keys(void)
{
	struct iigs_edit_text text;
	init(&text, (struct iigs_edit_ruler){.right = 80}, true);
	static const struct {
		uint8_t key;
		uint16_t mods;
		uint32_t anchor, caret;
	} moves[] = {
		{8, 0, 6, 6}, {21, 0, 8, 8}, {8, IIGS_EDIT_SHIFT, 7, 6}, {21, IIGS_EDIT_SHIFT, 7, 8},
		{8, IIGS_EDIT_COMMAND, 4, 4}, {21, IIGS_EDIT_COMMAND, 9, 9},
		{8, IIGS_EDIT_OPTION, 0, 0}, {21, IIGS_EDIT_OPTION, 9, 9},
		{11, 0, 3, 3}, {10, 0, 13, 13}, {11, IIGS_EDIT_COMMAND, 0, 0}, {10, IIGS_EDIT_COMMAND, 13, 13},
		{11, IIGS_EDIT_OPTION, 0, 0}, {10, IIGS_EDIT_OPTION, 13, 13},
		{10, IIGS_EDIT_OPTION | IIGS_EDIT_SHIFT, 7, 13}, {11, IIGS_EDIT_COMMAND | IIGS_EDIT_SHIFT, 7, 0}
	};
	put(&text, "one\rtwowo\rabc");
	for (unsigned i = 0; i < sizeof(moves) / sizeof(*moves); ++i) {
		iigs_edit_select(&text, 7, 7);
		CHECK(iigs_edit_key(&text, moves[i].key, moves[i].mods, 0, 18, false) == IIGS_EDIT_MOVED);
		CHECK(text.selection.anchor == moves[i].anchor && text.selection.caret == moves[i].caret);
	}
	CHECK(iigs_edit_key(&text, 3, 0, 0, 18, true) == IIGS_EDIT_COPY);
	CHECK(iigs_edit_key(&text, 22, 0, 0, 18, false) == IIGS_EDIT_PASTE);
	CHECK(iigs_edit_key(&text, 24, 0, 0, 18, false) == IIGS_EDIT_CUT);
	CHECK(iigs_edit_key(&text, 24, IIGS_EDIT_KEYPAD, 0, 18, false) == IIGS_EDIT_CHANGED);
	CHECK(iigs_edit_undo(&text));
	iigs_edit_select(&text, 5, 5);
	CHECK(iigs_edit_key(&text, 4, 0, 0, 18, false) == IIGS_EDIT_CHANGED && iigs_edit_cell_at(&text, 4).byte == 'w');
	CHECK(iigs_edit_undo(&text));
	CHECK(iigs_edit_key(&text, 6, 0, 0, 18, false) == IIGS_EDIT_CHANGED && iigs_edit_cell_at(&text, 5).byte == 'o');
	CHECK(iigs_edit_undo(&text));
	CHECK(iigs_edit_key(&text, 25, 0, 0, 18, false) == IIGS_EDIT_CHANGED && iigs_edit_cell_at(&text, 5).byte == 13);
	CHECK(iigs_edit_undo(&text));
	text.limit = text.length;
	CHECK(iigs_edit_key(&text, 'a', 0, 0, 18, false) == IIGS_EDIT_FULL);
	CHECK(iigs_edit_key(&text, 'a', 0, 0, 18, true) == IIGS_EDIT_IGNORED);
	iigs_edit_text_destroy(&text);
}

/* Start from the array at each step, using the fixed ruler and font metrics of this test. */
static void check_model_lines(const struct iigs_edit_text *text, const struct iigs_edit_cell *plain, uint32_t length)
{
	uint32_t start = 0, lines = 0;
	do {
		CHECK(lines < text->line_count && text->lines[lines].start == start);
		++lines;
		uint32_t at = start, space = start;
		unsigned x = !start || plain[start - 1].byte == 13 ? 3 : 1;
		while (at < length && plain[at].byte != 13) {
			uint8_t byte = plain[at].byte;
			unsigned advance = byte == 9 ? 8 - x % 8 : byte == ' ' ? 1 : 2;
			x += advance;
			if (x > 25 && at != start) {
				if (space != start)
					at = space;
				break;
			}
			++at;
			if (byte == ' ' || byte == 9)
				space = at;
		}
		if (at == length)
			break;
		start = at + (plain[at].byte == 13);
	} while (lines <= length);
	CHECK(lines == text->line_count);
}

static void model(void)
{
	struct iigs_edit_text text;
	struct iigs_edit_cell plain[160];
	uint32_t length = 0;
	struct iigs_edit_ruler ruler = {.indent = 3, .left = 1, .right = 25, .tab_type = 1, .interval = 8};
	init(&text, ruler, true);
	for (unsigned step = 0; step < 200000; ++step) {
		uint32_t from = random_value(length + 1), to = from + random_value(length + 1 - from);
		struct iigs_edit_style style = {.font = 0x0800fffe | (random_value(8) << 16), .fore = (uint16_t)random_value(65536)};
		switch (random_value(5)) {
		case 0:
			iigs_edit_select(&text, to, from);
			CHECK(iigs_edit_first(&text) == from && iigs_edit_last(&text) == to);
			break;
		case 1:
			iigs_edit_select(&text, from, to);
			CHECK(iigs_edit_change_style(&text, 16, style, false));
			for (uint32_t i = from; i < to; ++i)
				plain[i].style.fore = style.fore;
			break;
		default: {
			static const uint8_t alphabet[] = "abcdef   \r\t";
			uint8_t bytes[10];
			uint32_t count = random_value(11);
			if (length + count - (to - from) > 160)
				count = 0;
			for (uint32_t i = 0; i < count; ++i)
				bytes[i] = alphabet[random_value(sizeof(alphabet) - 1)];
			CHECK(iigs_edit_replace(&text, from, to, bytes, NULL, count, style));
			memmove(plain + from + count, plain + to, (length - to) * sizeof(*plain));
			for (uint32_t i = 0; i < count; ++i)
				plain[from + i] = (struct iigs_edit_cell){style, bytes[i]};
			length += count - (to - from);
			break;
		}
		}
		CHECK(text.length == length);
		for (uint32_t i = 0; i < length; ++i) {
			struct iigs_edit_cell cell = iigs_edit_cell_at(&text, i);
			CHECK(cell.byte == plain[i].byte && iigs_edit_style_equal(cell.style, plain[i].style));
		}
		CHECK(iigs_edit_layout(&text));
		check_model_lines(&text, plain, length);
	}
	iigs_edit_text_destroy(&text);
}

static void wire_formats(void)
{
	struct iigs_edit_text text;
	init(&text, (struct iigs_edit_ruler){.right = 17, .tab_type = 1, .interval = 8}, true);
	put(&text, "alphabet");
	const unsigned formats[] = {EDIT_PASCAL, EDIT_C_STRING, EDIT_INPUT_STRING, EDIT_OUTPUT_STRING, EDIT_BLOCK};
	for (unsigned i = 0; i < sizeof(formats) / sizeof(*formats); ++i) {
		uint8_t *bytes;
		uint32_t size;
		struct iigs_edit_span decoded;
		CHECK(!iigs_edit_encode_text(&text, 0, text.length, formats[i], &bytes, &size));
		CHECK(!iigs_edit_decode_text((struct iigs_edit_span){bytes, size}, formats[i], &decoded));
		CHECK(decoded.size == 8 && !memcmp(decoded.bytes, "alphabet", 8));
		if (formats[i] != EDIT_BLOCK)
			CHECK(iigs_edit_decode_text((struct iigs_edit_span){bytes, size - 1}, formats[i], &decoded) == EDIT_PARAMETER);
		free(bytes);
	}
	uint8_t bytes[24];
	iigs_edit_encode_ruler(bytes, &text.ruler);
	struct iigs_edit_ruler ruler;
	uint32_t used = 0;
	CHECK(iigs_edit_decode_ruler((struct iigs_edit_span){bytes, 20}, &ruler, &used) == EDIT_PARAMETER);
	CHECK(!iigs_edit_decode_ruler((struct iigs_edit_span){bytes, sizeof(bytes)}, &ruler, &used) && used == 24);
	bytes[18] = 0;
	CHECK(iigs_edit_decode_ruler((struct iigs_edit_span){bytes, sizeof(bytes)}, &ruler, &used) == EDIT_PARAMETER);
	iigs_edit_text_destroy(&text);
}

static void fuzz(void)
{
	struct iigs_memory *mem = malloc(sizeof(*mem));
	CHECK(mem && iigs_memory_init(mem));
	struct iigs_mm *mm = iigs_mm_create(mem);
	CHECK(mm);
	uint16_t owner = 0;
	CHECK(!iigs_id_new(mm, 0x1200, &owner));
	for (unsigned i = 0; i < 25000; ++i) {
		uint32_t size = random_value(128), handle;
		CHECK(!iigs_mm_allocate(mm, size, owner, 0, 0, &handle));
		struct iigs_edit_span span;
		CHECK(!iigs_edit_guest_span(mem, mm, handle, true, &span) && span.size == size);
		uint8_t bytes[128], parameter[EDIT_PARAM_SIZE];
		for (uint32_t j = 0; j < size; ++j)
			bytes[j] = (uint8_t)random_value(256);
		iigs_write(bytes, 2, random_value(25));
		if (size)
			CHECK(iigs_guest_write(mem, (uint32_t)(span.bytes - mem->ram), bytes, size));
		uint16_t error = iigs_edit_param(span, parameter);
		CHECK(!error || error == EDIT_PARAMETER || error == EDIT_COUNT || error == EDIT_FLAGS || error == EDIT_DESCRIPTOR);
		struct iigs_edit_span text;
		error = iigs_edit_decode_text(span, random_value(8), &text);
		CHECK(!error || error == EDIT_PARAMETER || error == EDIT_DESCRIPTOR);
		struct iigs_edit_ruler ruler = {0};
		uint32_t used;
		if (size >= 18) {
			iigs_write(bytes + 6, 2, random_value(4));
			iigs_write(bytes + 10, 2, 0);
			iigs_write(bytes + 16, 2, random_value(4));
		}
		error = iigs_edit_decode_ruler((struct iigs_edit_span){bytes, size}, &ruler, &used);
		CHECK(!error || error == EDIT_PARAMETER || error == IIGS_MM_MEMORY);
		free(ruler.tabs);
		ruler = (struct iigs_edit_ruler){0};
		struct iigs_edit_style *styles, initial = base;
		iigs_write(bytes, 2, 0);
		iigs_write(bytes + 2, 4, random_value(40));
		error = iigs_edit_decode_format((struct iigs_edit_span){bytes, size}, random_value(60), &ruler, &styles, &initial);
		CHECK(!error || error == EDIT_PARAMETER || error == IIGS_MM_MEMORY);
		free(ruler.tabs);
		free(styles);
		struct iigs_mm_block old, fresh;
		CHECK(iigs_mm_info(mm, handle, &old));
		if (size) {
			uint32_t result, args[] = {size / 2, handle};
			CHECK(!iigs_mm_call(mm, 0x19, 0, args, &result));
			CHECK(!iigs_edit_guest_span(mem, mm, handle, true, &span) && span.size == size / 2);
			CHECK(iigs_mm_info(mm, handle, &fresh) && fresh.generation == old.generation);
		}
		CHECK(!iigs_mm_dispose(mm, handle));
		CHECK(iigs_edit_guest_span(mem, mm, handle, true, &span) == EDIT_HANDLE);
		uint32_t reused;
		CHECK(!iigs_mm_allocate(mm, 2, owner, 0, 0, &reused) && reused == handle);
		CHECK(iigs_mm_info(mm, reused, &fresh) && fresh.generation != old.generation);
		CHECK(!iigs_mm_dispose(mm, reused));
		CHECK(iigs_edit_guest_span(mem, mm, UINT32_MAX - random_value(256), false, &span) == EDIT_PARAMETER);
	}
	iigs_mm_destroy(mm);
	iigs_memory_free(mem);
	free(mem);
}

int main(int argc, char **argv)
{
	CHECK(argc == 2);
	if (!strcmp(argv[1], "model"))
		model();
	else if (!strcmp(argv[1], "fuzz"))
		fuzz();
	else {
		CHECK(!strcmp(argv[1], "contract"));
		ruler_cases();
		styles_and_undo();
		keys();
		wire_formats();
	}
	return 0;
}
