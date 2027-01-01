// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
#include "iigs_edit_text.h"

#include <stdlib.h>
#include <string.h>

enum { FONT_FAMILY = 0xffff, FONT_ATTRIBUTES = 0xff0000, FONT_SIZE = 0xff000000u };

void iigs_edit_text_init(struct iigs_edit_text *text, struct iigs_edit_style style, struct iigs_edit_metrics metrics)
{
	*text = (struct iigs_edit_text){.limit = IIGS_EDIT_MAX, .initial = style, .metrics = metrics, .wrap = true, .key_column = -1};
}

void iigs_edit_text_destroy(struct iigs_edit_text *text)
{
	free(text->cells);
	iigs_edit_forget_undo(text);
	free(text->ruler.tabs);
	free(text->lines);
}

bool iigs_edit_style_equal(struct iigs_edit_style a, struct iigs_edit_style b)
{
	return a.font == b.font && a.fore == b.fore && a.back == b.back && a.data == b.data;
}

static struct iigs_edit_cell *cell_at(const struct iigs_edit_text *text, uint32_t offset)
{
	return text->cells + offset + (offset < text->gap ? 0 : text->capacity - text->length);
}

struct iigs_edit_cell iigs_edit_cell_at(const struct iigs_edit_text *text, uint32_t offset)
{
	return offset < text->length ? *cell_at(text, offset) : (struct iigs_edit_cell){.style = text->initial};
}

static uint32_t lesser(uint32_t a, uint32_t b)
{
	return a < b ? a : b;
}

uint32_t iigs_edit_first(const struct iigs_edit_text *text)
{
	return lesser(text->selection.anchor, text->selection.caret);
}

uint32_t iigs_edit_last(const struct iigs_edit_text *text)
{
	return text->selection.anchor > text->selection.caret ? text->selection.anchor : text->selection.caret;
}

struct iigs_edit_style iigs_edit_typing_style(const struct iigs_edit_text *text)
{
	uint32_t first = iigs_edit_first(text);
	if (text->selection.has_typing)
		return text->selection.typing;
	return iigs_edit_cell_at(text, first && first == iigs_edit_last(text) ? first - 1 : first).style;
}

void iigs_edit_select(struct iigs_edit_text *text, uint32_t anchor, uint32_t caret)
{
	text->selection = (struct iigs_edit_selection){.anchor = lesser(anchor, text->length), .caret = lesser(caret, text->length)};
	text->key_column = -1;
}

static void move_gap(struct iigs_edit_text *text, uint32_t to)
{
	uint32_t gap_size = text->capacity - text->length;
	if (to < text->gap)
		memmove(text->cells + to + gap_size, text->cells + to, (text->gap - to) * sizeof(*text->cells));
	if (to > text->gap)
		memmove(text->cells + text->gap, text->cells + text->gap + gap_size, (to - text->gap) * sizeof(*text->cells));
	text->gap = to;
}

static bool reserve_cells(struct iigs_edit_text *text, uint32_t size)
{
	if (size <= text->capacity)
		return true;
	uint32_t capacity = text->capacity + text->capacity / 2 + 32;
	if (capacity < size)
		capacity = size;
	capacity = lesser(capacity, IIGS_EDIT_MAX);
	struct iigs_edit_cell *cells = realloc(text->cells, capacity * sizeof(*cells));
	if (!cells)
		return false;
	memmove(cells + text->gap + (capacity - text->length), cells + text->gap + (text->capacity - text->length),
		(text->length - text->gap) * sizeof(*cells));
	text->cells = cells;
	text->capacity = capacity;
	return true;
}

/* Keep lines whose break, including any lookahead into the next line, precedes the edit. */
static void invalidate(struct iigs_edit_text *text, uint32_t offset)
{
	uint32_t first = 0, last = text->line_count;
	while (first < last) {
		uint32_t middle = first + (last - first) / 2;
		if (text->lines[middle].scanned < offset)
			first = middle + 1;
		else
			last = middle;
	}
	text->line_count = first;
	text->layout_valid = false;
}

static bool remember(struct iigs_edit_text *text, uint32_t from, uint32_t removed, uint32_t added)
{
	struct iigs_edit_cell *cells = NULL;
	if (removed) {
		cells = malloc(removed * sizeof(*cells));
		if (!cells)
			return false;
		for (uint32_t i = 0; i < removed; ++i)
			cells[i] = *cell_at(text, from + i);
	}
	iigs_edit_forget_undo(text);
	text->undo = (struct iigs_edit_undo){
		.selection = text->selection, .initial = text->initial, .cells = cells, .from = from,
		.removed = removed, .added = added, .valid = true,
	};
	return true;
}

bool iigs_edit_replace(struct iigs_edit_text *text, uint32_t from, uint32_t to, const uint8_t *bytes,
	const struct iigs_edit_style *styles, uint32_t length, struct iigs_edit_style style)
{
	if (from > to || to > text->length || (length && !bytes))
		return false;
	uint32_t left = text->length - (to - from);
	if ((length && (left > text->limit || length > text->limit - left)) || length > IIGS_EDIT_MAX - left)
		return false;
	if (from == to && !length)
		return true;
	if (!reserve_cells(text, left + length) || !remember(text, from, to - from, length))
		return false;
	invalidate(text, from);
	move_gap(text, from);
	for (uint32_t i = 0; i < length; ++i)
		text->cells[from + i] = (struct iigs_edit_cell){styles ? styles[i] : style, bytes[i]};
	text->length = left + length;
	text->gap = from + length;
	iigs_edit_select(text, text->gap, text->gap);
	return true;
}

static struct iigs_edit_style apply_style(struct iigs_edit_style old, struct iigs_edit_style style, uint16_t flags, bool remove)
{
	uint32_t mask = (flags & 64 ? FONT_FAMILY : 0u) | (flags & 32 ? FONT_SIZE : 0u) | (flags & 2 ? FONT_ATTRIBUTES : 0u);
	old.font = (old.font & ~mask) | (style.font & mask);
	if (flags & 1)
		old.font = remove ? old.font & ~(style.font & FONT_ATTRIBUTES) : old.font | (style.font & FONT_ATTRIBUTES);
	if (flags & 16)
		old.fore = style.fore;
	if (flags & 8)
		old.back = style.back;
	if (flags & 4)
		old.data = style.data;
	return old;
}

/* Toolbox Reference 3, chapter 49: applying a style at a caret sets the style of the next insertion. */
bool iigs_edit_change_style(struct iigs_edit_text *text, uint16_t flags, struct iigs_edit_style style, bool single)
{
	uint32_t first = single ? 0 : iigs_edit_first(text), last = single ? text->length : iigs_edit_last(text);
	if (flags & ~127 || (flags & 3) == 3)
		return false;
	if (!flags)
		return true;
	if (!remember(text, first, last - first, last - first))
		return false;
	uint32_t attributes = style.font & FONT_ATTRIBUTES;
	bool remove = (flags & 1) != 0;
	if (first == last) {
		struct iigs_edit_style typing = iigs_edit_typing_style(text);
		text->selection.typing = apply_style(typing, style, flags, remove && (typing.font & attributes) == attributes);
		text->selection.has_typing = true;
		return true;
	}
	for (uint32_t i = first; remove && i < last; ++i)
		remove = (cell_at(text, i)->style.font & attributes) == attributes;
	invalidate(text, first);
	for (uint32_t i = first; i < last; ++i) {
		struct iigs_edit_cell *cell = cell_at(text, i);
		cell->style = apply_style(cell->style, style, flags, remove);
	}
	return true;
}

void iigs_edit_forget_undo(struct iigs_edit_text *text)
{
	free(text->undo.cells);
	if (text->undo.has_ruler)
		free(text->undo.ruler.tabs);
	text->undo = (struct iigs_edit_undo){0};
}

void iigs_edit_adopt_ruler(struct iigs_edit_text *text, struct iigs_edit_ruler *ruler, bool combine)
{
	if (!combine || !text->undo.valid)
		remember(text, 0, 0, 0);
	if (text->undo.has_ruler)
		free(text->ruler.tabs);
	else {
		text->undo.ruler = text->ruler;
		text->undo.wrap = text->wrap;
		text->undo.has_ruler = true;
	}
	text->ruler = *ruler;
	ruler->tabs = NULL;
	text->line_count = 0;
	text->layout_valid = false;
}

bool iigs_edit_undo(struct iigs_edit_text *text)
{
	struct iigs_edit_undo undo = text->undo;
	if (!undo.valid)
		return false;
	uint32_t length = text->length - undo.added + undo.removed;
	if (!reserve_cells(text, length))
		return false;
	invalidate(text, undo.from);
	move_gap(text, undo.from);
	if (undo.removed)
		memcpy(text->cells + undo.from, undo.cells, undo.removed * sizeof(*undo.cells));
	text->gap = undo.from + undo.removed;
	text->length = length;
	text->selection = undo.selection;
	text->initial = undo.initial;
	text->key_column = -1;
	if (undo.has_ruler) {
		free(text->ruler.tabs);
		text->ruler = undo.ruler;
		text->wrap = undo.wrap;
		text->line_count = 0;
		text->layout_valid = false;
	}
	free(undo.cells);
	text->undo = (struct iigs_edit_undo){0};
	return true;
}

bool iigs_edit_compact(struct iigs_edit_text *text)
{
	move_gap(text, text->length);
	if (!text->length) {
		free(text->cells);
		text->cells = NULL;
	} else if (text->capacity != text->length) {
		struct iigs_edit_cell *cells = realloc(text->cells, text->length * sizeof(*cells));
		if (!cells)
			return false;
		text->cells = cells;
	}
	text->capacity = text->length;
	if (!text->line_count) {
		free(text->lines);
		text->lines = NULL;
	} else if (text->line_capacity != text->line_count) {
		struct iigs_edit_line *lines = realloc(text->lines, text->line_count * sizeof(*lines));
		if (!lines)
			return false;
		text->lines = lines;
	}
	text->line_capacity = text->line_count;
	return true;
}

bool iigs_edit_ruler_set(struct iigs_edit_text *text, const struct iigs_edit_ruler *ruler, bool wrap)
{
	if (ruler->just < -1 || ruler->just > 2 || ruler->tab_type > 2 || ruler->flags ||
		(ruler->tab_type == 1 && !ruler->interval) || ruler->tab_count > 65534 ||
		(ruler->tab_count && (ruler->tab_type != 2 || !ruler->tabs)))
		return false;
	uint16_t *tabs = NULL;
	if (ruler->tab_count) {
		for (uint32_t i = 0; i < ruler->tab_count; ++i)
			if (!ruler->tabs[i] || (i && ruler->tabs[i] <= ruler->tabs[i - 1]))
				return false;
		tabs = malloc(ruler->tab_count * sizeof(*tabs));
		if (!tabs)
			return false;
		memcpy(tabs, ruler->tabs, ruler->tab_count * sizeof(*tabs));
	}
	struct iigs_edit_ruler copy = *ruler;
	free(text->ruler.tabs);
	text->ruler = copy;
	text->ruler.tabs = tabs;
	text->wrap = wrap;
	text->line_count = 0;
	text->layout_valid = false;
	return true;
}

static uint16_t width(const struct iigs_edit_text *text, struct iigs_edit_cell cell)
{
	uint16_t pixels = text->metrics.width ? text->metrics.width(text->metrics.context, cell.style.font, cell.byte) : 1;
	/* GUESS: zero-width glyphs get one pixel so their insertion points remain distinct. */
	return pixels ? pixels : 1;
}

/* Toolbox Reference 3, chapter 49: tab stops are measured from the view's left edge. */
int64_t iigs_edit_advance(const struct iigs_edit_text *text, uint32_t offset, int64_t x)
{
	struct iigs_edit_cell cell = iigs_edit_cell_at(text, offset);
	if (cell.byte == 9) {
		if (text->ruler.tab_type == 1) {
			int64_t interval = text->ruler.interval;
			return interval - (x % interval + interval) % interval;
		}
		if (text->ruler.tab_type == 2) {
			uint32_t first = 0, last = text->ruler.tab_count;
			while (first < last) {
				uint32_t middle = first + (last - first) / 2;
				if (text->ruler.tabs[middle] <= x)
					first = middle + 1;
				else
					last = middle;
			}
			if (first < text->ruler.tab_count)
				return text->ruler.tabs[first] - x;
		}
		/* GUESS: without a later tab stop, a tab occupies a space. */
		cell.byte = ' ';
	}
	return width(text, cell);
}

static void metrics(const struct iigs_edit_text *text, struct iigs_edit_line *line, uint32_t font)
{
	uint16_t ascent = 1, descent = 0;
	if (text->metrics.height)
		text->metrics.height(text->metrics.context, font, &ascent, &descent);
	if (ascent > line->ascent)
		line->ascent = ascent;
	if (descent > line->descent)
		line->descent = descent;
}

static bool make_line(const struct iigs_edit_text *text, uint32_t start, int64_t top, struct iigs_edit_line *result)
{
	bool paragraph = !start || iigs_edit_cell_at(text, start - 1).byte == 13;
	int64_t left = paragraph ? text->ruler.indent : text->ruler.left, x = left;
	struct iigs_edit_line line = {.start = start, .top = top, .natural_x = left, .x = left};
	struct iigs_edit_line after_space = {0};
	int64_t space_x = left;
	uint32_t at = start;
	for (; at < text->length; ++at) {
		struct iigs_edit_cell cell = iigs_edit_cell_at(text, at);
		if (cell.byte == 13)
			break;
		int64_t next = x + iigs_edit_advance(text, at, x);
		/* GUESS: wrap after fitting whitespace, or at a character boundary in an overlong word. */
		bool wraps = text->wrap && at > start && next > text->ruler.right;
		if (wraps && text->wrap_hook && !text->wrap_hook(text->metrics.context, cell.byte, &wraps))
			return false;
		if (wraps) {
			if (after_space.end > start) {
				after_space.scanned = at;
				line = after_space;
				at = line.end;
				x = space_x;
			}
			break;
		}
		x = next;
		metrics(text, &line, cell.style.font);
		if (cell.byte == ' ' || cell.byte == 9) {
			line.spaces += cell.byte == ' ';
			after_space = line;
			after_space.end = at + 1;
			space_x = x;
		}
	}
	bool hard = at < text->length && iigs_edit_cell_at(text, at).byte == 13;
	if (line.scanned < at)
		line.scanned = at;
	line.end = at;
	line.next = at + hard;
	if (hard || at == start)
		metrics(text, &line, iigs_edit_cell_at(text, at ? (hard ? at : at - 1) : 0).style.font);
	int height = line.ascent + line.descent + text->ruler.leading;
	line.height = height > 0 ? (uint32_t)height : 1;
	line.width = x - left;
	int64_t slack = text->ruler.right - x;
	if (text->ruler.just == -1)
		line.x += slack;
	if (text->ruler.just == 1)
		line.x += slack / 2;
	if (text->ruler.just == 2 && !hard && at < text->length && line.spaces && slack > 0) {
		line.extra = (uint32_t)slack;
		line.width += slack;
	}
	*result = line;
	return true;
}

bool iigs_edit_layout(struct iigs_edit_text *text)
{
	if (text->layout_valid)
		return true;
	uint32_t start = 0;
	int64_t top = 0;
	if (text->line_count) {
		const struct iigs_edit_line *last = &text->lines[text->line_count - 1];
		start = last->next;
		top = last->top + last->height;
	}
	for (uint32_t count = text->line_count; count <= text->length; ++count) {
		if (count == text->line_capacity) {
			uint32_t capacity = lesser(IIGS_EDIT_MAX + 1u, count + count / 2 + 32);
			struct iigs_edit_line *lines = realloc(text->lines, capacity * sizeof(*lines));
			if (!lines)
				return false;
			text->lines = lines;
			text->line_capacity = capacity;
		}
		struct iigs_edit_line line;
		if (!make_line(text, start, top, &line))
			return false;
		if (count && line.scanned < text->lines[count - 1].scanned)
			line.scanned = text->lines[count - 1].scanned;
		text->lines[text->line_count++] = line;
		if (line.end == text->length) {
			text->layout_valid = true;
			return true;
		}
		start = line.next;
		top += line.height;
	}
	return false;
}

uint32_t iigs_edit_line_at(const struct iigs_edit_text *text, uint32_t offset)
{
	uint32_t first = 0, last = text->line_count;
	while (first + 1 < last) {
		uint32_t middle = first + (last - first) / 2;
		if (text->lines[middle].start <= offset)
			first = middle;
		else
			last = middle;
	}
	return first;
}

uint32_t iigs_edit_line_y(const struct iigs_edit_text *text, int64_t y)
{
	uint32_t first = 0, last = text->line_count;
	while (first + 1 < last) {
		uint32_t middle = first + (last - first) / 2;
		if (text->lines[middle].top <= y)
			first = middle;
		else
			last = middle;
	}
	return first;
}

static int64_t space_extra(const struct iigs_edit_line *line, uint32_t spaces)
{
	return line->spaces ? (int64_t)line->extra * spaces / line->spaces : 0;
}

void iigs_edit_offset_point(const struct iigs_edit_text *text, uint32_t offset, int64_t *x, int64_t *y)
{
	const struct iigs_edit_line *line = &text->lines[iigs_edit_line_at(text, offset)];
	int64_t natural = line->natural_x;
	uint32_t spaces = 0;
	for (uint32_t i = line->start; i < offset && i < line->end; ++i) {
		natural += iigs_edit_advance(text, i, natural);
		spaces += iigs_edit_cell_at(text, i).byte == ' ';
	}
	*x = line->x + natural - line->natural_x + space_extra(line, spaces);
	*y = line->top;
}

uint32_t iigs_edit_point_offset(const struct iigs_edit_text *text, int64_t x, int64_t y)
{
	const struct iigs_edit_line *line = &text->lines[iigs_edit_line_y(text, y)];
	int64_t natural = line->natural_x, current = line->x;
	uint32_t spaces = 0;
	for (uint32_t i = line->start; i < line->end; ++i) {
		natural += iigs_edit_advance(text, i, natural);
		spaces += iigs_edit_cell_at(text, i).byte == ' ';
		int64_t next = line->x + natural - line->natural_x + space_extra(line, spaces);
		if (x < current + (next - current + 1) / 2)
			return i;
		current = next;
	}
	return line->end;
}

static unsigned word_kind(uint8_t byte)
{
	/* GUESS: treat high-bit text as letters and group whitespace separately from punctuation. */
	if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte >= 0x80)
		return 1;
	if (byte == ' ' || byte == 9)
		return 2;
	return byte == 13 ? 3 : 0;
}

void iigs_edit_word(const struct iigs_edit_text *text, uint32_t position, uint32_t *from, uint32_t *to)
{
	*from = *to = lesser(position, text->length);
	if (*to == text->length)
		return;
	unsigned kind = word_kind(cell_at(text, *to)->byte);
	++*to;
	if (kind == 3)
		return;
	while (*from && word_kind(cell_at(text, *from - 1)->byte) == kind)
		--*from;
	while (*to < text->length && word_kind(cell_at(text, *to)->byte) == kind)
		++*to;
}

static uint32_t word_move(const struct iigs_edit_text *text, uint32_t at, bool backward)
{
	uint32_t from, to;
	if (backward) {
		while (at && word_kind(cell_at(text, at - 1)->byte) == 2)
			--at;
		if (!at)
			return 0;
		--at;
	}
	iigs_edit_word(text, at, &from, &to);
	return backward ? from : to;
}

static enum iigs_edit_key_result move_key(struct iigs_edit_text *text, uint8_t key, uint16_t mods, int64_t top, uint32_t height)
{
	bool extend = (mods & IIGS_EDIT_SHIFT) != 0, option = (mods & IIGS_EDIT_OPTION) != 0, command = (mods & IIGS_EDIT_COMMAND) != 0;
	bool back = key == 8 || key == 11, vertical = key == 10 || key == 11;
	uint32_t at = text->selection.caret;
	int64_t column = -1;
	if (!iigs_edit_layout(text))
		return IIGS_EDIT_NOMEM;
	uint32_t line = iigs_edit_line_at(text, at);
	if (!extend && iigs_edit_first(text) != iigs_edit_last(text) && !option && !command && !vertical)
		at = back ? iigs_edit_first(text) : iigs_edit_last(text);
	else if (!vertical) {
		if (option)
			at = back ? text->lines[line ? line - 1 : 0].start : text->lines[line].end;
		else if (command)
			at = word_move(text, at, back);
		else
			at = back ? (at ? at - 1 : 0) : lesser(at + 1, text->length);
	} else if (option) {
		at = back ? 0 : text->length;
	} else if (command && back) {
		at = text->lines[iigs_edit_line_y(text, top)].start;
	} else {
		int64_t y;
		iigs_edit_offset_point(text, at, &column, &y);
		if (text->key_column != -1)
			column = text->key_column;
		if (command)
			line = iigs_edit_line_y(text, top + (height ? height - 1 : 0));
		else if (back) {
			if (line)
				--line;
			else
				column = text->lines[0].x;
		} else if (line + 1 < text->line_count)
			++line;
		else
			column = text->lines[line].x + text->lines[line].width;
		at = iigs_edit_point_offset(text, column, text->lines[line].top);
	}
	iigs_edit_select(text, extend ? text->selection.anchor : at, at);
	text->key_column = column;
	return IIGS_EDIT_MOVED;
}

/* Toolbox Reference 3, chapter 49: the cursor keys and their control-character aliases share codes. */
enum iigs_edit_key_result iigs_edit_key(struct iigs_edit_text *text, uint8_t key, uint16_t modifiers, int64_t top, uint32_t height,
	bool read_only)
{
	uint32_t from = iigs_edit_first(text), to = iigs_edit_last(text), count = 0;
	switch (key) {
	case 8: case 10: case 11: case 21:
		return move_key(text, key, modifiers, top, height);
	case 3: return IIGS_EDIT_COPY;
	case 22: return read_only ? IIGS_EDIT_IGNORED : IIGS_EDIT_PASTE;
	case 24:
		if (!(modifiers & IIGS_EDIT_KEYPAD))
			return read_only ? IIGS_EDIT_IGNORED : IIGS_EDIT_CUT;
		break;
	case 4: case 127:
		if (from == to && from)
			--from;
		break;
	case 6:
		if (from == to && to < text->length)
			++to;
		break;
	case 25:
		if (!iigs_edit_layout(text))
			return IIGS_EDIT_NOMEM;
		to = text->lines[iigs_edit_line_at(text, from)].end;
		break;
	default:
		if ((key < 32 && key != 9 && key != 13) || (modifiers & IIGS_EDIT_COMMAND))
			return IIGS_EDIT_IGNORED;
		count = 1;
		break;
	}
	if (read_only || (!count && from == to))
		return IIGS_EDIT_IGNORED;
	if (count && text->length - (to - from) >= text->limit)
		return IIGS_EDIT_FULL;
	return iigs_edit_replace(text, from, to, &key, NULL, count, iigs_edit_typing_style(text)) ? IIGS_EDIT_CHANGED : IIGS_EDIT_NOMEM;
}
