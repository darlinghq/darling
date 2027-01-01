// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#ifndef IIGS_EDIT_TEXT_H
#define IIGS_EDIT_TEXT_H

#include <stdbool.h>
#include <stdint.h>

enum { IIGS_EDIT_MAX = 0xffffff };
enum { IIGS_EDIT_SHIFT = 0x0200, IIGS_EDIT_COMMAND = 0x0100, IIGS_EDIT_OPTION = 0x0800, IIGS_EDIT_KEYPAD = 0x2000 };
enum iigs_edit_key_result { IIGS_EDIT_IGNORED, IIGS_EDIT_MOVED, IIGS_EDIT_CHANGED, IIGS_EDIT_CUT,
	IIGS_EDIT_COPY, IIGS_EDIT_PASTE, IIGS_EDIT_FULL, IIGS_EDIT_NOMEM };

struct iigs_edit_style {
	uint32_t font;
	uint16_t fore, back;
	uint32_t data;
};

struct iigs_edit_ruler {
	int16_t left, indent, right, just, leading;
	uint16_t flags, tab_type, interval;
	uint32_t data, tab_count;
	uint16_t *tabs;
};

struct iigs_edit_cell {
	struct iigs_edit_style style;
	uint8_t byte;
};

struct iigs_edit_line {
	uint32_t start, end, next, scanned;
	int64_t top, x, width;
	uint16_t ascent, descent;
	uint32_t height, spaces, extra;
	int64_t natural_x;
};

struct iigs_edit_metrics {
	uint16_t (*width)(void *, uint32_t font, uint8_t);
	void (*height)(void *, uint32_t font, uint16_t *ascent, uint16_t *descent);
	void *context;
};

struct iigs_edit_selection {
	uint32_t anchor, caret;
	struct iigs_edit_style typing;
	bool has_typing;
};

struct iigs_edit_undo {
	struct iigs_edit_selection selection;
	struct iigs_edit_style initial;
	struct iigs_edit_cell *cells;
	struct iigs_edit_ruler ruler;
	uint32_t from, removed, added;
	bool valid, has_ruler, wrap;
};

struct iigs_edit_text {
	struct iigs_edit_cell *cells;
	uint32_t capacity, length, gap, limit;
	struct iigs_edit_selection selection;
	struct iigs_edit_style initial;
	struct iigs_edit_undo undo;
	struct iigs_edit_ruler ruler;
	struct iigs_edit_metrics metrics;
	bool (*wrap_hook)(void *, uint8_t, bool *wrap);
	struct iigs_edit_line *lines;
	uint32_t line_count, line_capacity;
	bool layout_valid, wrap;
	int64_t key_column;
};

void iigs_edit_text_init(struct iigs_edit_text *, struct iigs_edit_style, struct iigs_edit_metrics);
void iigs_edit_text_destroy(struct iigs_edit_text *);
bool iigs_edit_style_equal(struct iigs_edit_style, struct iigs_edit_style);
struct iigs_edit_cell iigs_edit_cell_at(const struct iigs_edit_text *, uint32_t);
struct iigs_edit_style iigs_edit_typing_style(const struct iigs_edit_text *);
void iigs_edit_select(struct iigs_edit_text *, uint32_t anchor, uint32_t caret);
uint32_t iigs_edit_first(const struct iigs_edit_text *);
uint32_t iigs_edit_last(const struct iigs_edit_text *);
bool iigs_edit_replace(struct iigs_edit_text *, uint32_t from, uint32_t to,
	const uint8_t *, const struct iigs_edit_style *, uint32_t length, struct iigs_edit_style);
bool iigs_edit_change_style(struct iigs_edit_text *, uint16_t flags, struct iigs_edit_style, bool single);
bool iigs_edit_undo(struct iigs_edit_text *);
void iigs_edit_forget_undo(struct iigs_edit_text *);
void iigs_edit_adopt_ruler(struct iigs_edit_text *, struct iigs_edit_ruler *, bool combine);
bool iigs_edit_compact(struct iigs_edit_text *);
bool iigs_edit_ruler_set(struct iigs_edit_text *, const struct iigs_edit_ruler *, bool wrap);
bool iigs_edit_layout(struct iigs_edit_text *);
uint32_t iigs_edit_line_at(const struct iigs_edit_text *, uint32_t offset);
uint32_t iigs_edit_line_y(const struct iigs_edit_text *, int64_t y);
int64_t iigs_edit_advance(const struct iigs_edit_text *, uint32_t offset, int64_t natural_x);
void iigs_edit_offset_point(const struct iigs_edit_text *, uint32_t offset, int64_t *x, int64_t *y);
uint32_t iigs_edit_point_offset(const struct iigs_edit_text *, int64_t x, int64_t y);
void iigs_edit_word(const struct iigs_edit_text *, uint32_t position, uint32_t *from, uint32_t *to);
enum iigs_edit_key_result iigs_edit_key(struct iigs_edit_text *, uint8_t key, uint16_t modifiers, int64_t top, uint32_t height,
	bool read_only);
#endif
