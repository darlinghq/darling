// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// TextEdit ($22), Toolbox Reference 3, chapter 49. The record is a guest handle; layout and edit history live with its native text.
#include "iigs_edit.h"
#include "iigs_controls.h"
#include "iigs_edit_data.h"
#include "iigs_tools_internal.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum {
	TE_PORT = 4, TE_BOUNDS = 8, TE_FLAG = 0x10, TE_ERROR = 0x12, TE_PROC = 0x14, TE_FILTER = 0x1c, TE_REFCON = 0x20,
	TE_COLOR = 0x24, TE_FLAGS = 0x28, TE_LENGTH = 0x2c, TE_ID = 0x38, TE_MORE = 0x3c, TE_VIEW = 0x40, TE_HEIGHT = 0x48,
	TE_LINE_AT_END = 0x6c, TE_FIRST = 0x6e, TE_LAST = 0x72, TE_ACTIVE = 0x76, TE_STATE = 0x78, TE_CARET = 0x7a,
	TE_HAS_STYLE = 0x7e, TE_STYLE = 0x80, TE_TOP_OFFSET = 0x8c, TE_TOP_Y = 0x90, TE_BAR = 0x92, TE_SCROLL = 0x96,
	TE_SCROLL_MAX = 0x9a, TE_STEP = 0x9e, TE_MAX = 0xb2, TE_MODE = 0xbe, TE_WORD_BREAK = 0xc0, TE_WORD_WRAP = 0xc4,
	TE_KEY_FILTER = 0xc8, TE_FILTER_RECT = 0xcc, TE_KEY = 0xd8, TE_MOUSE_TIME = 0xf6, TE_MOUSE_KIND = 0xfa, TE_LAST_CLICK = 0xfc,
	TE_ANCHOR = 0x102
};
enum {
	NOT_CONTROL = 0x80000000u, SINGLE_STYLE = 0x20000000, NO_WRAP = 0x10000000, NO_SCROLL = 0x08000000,
	READ_ONLY = 0x04000000, SMART = 0x02000000, TAB_SWITCH = 0x01000000, DRAW_BOUNDS = 0x00800000, GROW_RULER = 0x00200000,
	NO_SELECTION = 0x00100000, INACTIVE_SELECTION = 0x00080000, DIRTY = 0x40
};
/* GUESS: use the opcode table in the keystroke filter section (49-20). The KeyRecord table (49-54) conflicts with it. */
enum { KEY_NORMAL, KEY_IGNORE = 2, KEY_REPLACE = 4, KEY_MOVE = 6, KEY_EXTEND = 8, KEY_CUT = 10, KEY_COPY = 12,
	KEY_PASTE = 14, KEY_CLEAR = 16 };
enum { SCRAP_STYLE = 0x64, SCRAP_MISSING = 0x1610, RESOURCE_MISSING = 0x1e06 };

struct font_metrics {
	uint32_t font;
	uint16_t widths[256], ascent, descent;
	bool valid;
};

struct iigs_edit {
	struct iigs_edit *next;
	struct iigs_managers *managers;
	struct iigs_invocation *layout_call;
	uint32_t wrap_proc;
	struct iigs_edit_text text;
	uint32_t handle, port;
	uint64_t generation;
	struct font_metrics fonts[8];
	Rect indent;
	int64_t scroll;
	uint32_t click_tick, caret_tick, click_offset;
	unsigned clicks;
	uint16_t content, outline;
	bool active, caret, busy, control, disposed, auto_bar;
};

static const uint16_t text_types[] = {0x8006, 0x801d, 0x8005, 0x8023, 0x800b, 0x8016};

static bool owned(struct iigs_edit *edit, struct iigs_mm_block *block)
{
	return iigs_mm_info(edit->managers->mm, edit->handle, block) && block->generation == edit->generation;
}

static uint8_t *record_of(struct iigs_edit *edit)
{
	struct iigs_mm_block block;
	if (edit->disposed || !owned(edit, &block) || block.size < IIGS_EDIT_RECORD_SIZE || !block.address ||
		!iigs_guest_range(edit->managers->memory, block.address, IIGS_EDIT_RECORD_SIZE, true))
		return NULL;
	return edit->managers->memory->ram + block.address;
}

static struct iigs_edit *find_edit(struct iigs_managers *managers, uint32_t handle)
{
	for (struct iigs_edit *edit = managers->edits.list; edit; edit = edit->next)
		if (edit->handle == handle && record_of(edit))
			return edit;
	return NULL;
}

bool iigs_edit_record_live(struct iigs_managers *managers, uint32_t handle)
{
	return find_edit(managers, handle) != NULL;
}

static void remove_edit(struct iigs_edit **link)
{
	struct iigs_edit *edit = *link;
	struct iigs_mm_block block;
	*link = edit->next;
	if (edit->managers->edits.active == edit)
		edit->managers->edits.active = NULL;
	if (owned(edit, &block))
		iigs_mm_dispose(edit->managers->mm, edit->handle);
	iigs_edit_text_destroy(&edit->text);
	free(edit);
}

void iigs_edit_dispose(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_edit **link = &managers->edits.list;
	while (*link) {
		if ((*link)->handle == handle) {
			if ((*link)->busy)
				(*link)->disposed = true;
			else
				remove_edit(link);
			return;
		}
		link = &(*link)->next;
	}
}

static void sweep_edits(struct iigs_managers *managers, bool all)
{
	struct iigs_edit **link = &managers->edits.list;
	while (*link) {
		struct iigs_edit *edit = *link;
		struct iigs_mm_block block;
		if (edit->busy) {
			edit->disposed |= all;
			link = &edit->next;
		} else if (!all && owned(edit, &block)) {
			link = &edit->next;
		} else if (!edit->control || !iigs_control_remove_edit(managers, edit->handle)) {
			remove_edit(link);
		}
	}
}

void iigs_edits_close(struct iigs_managers *managers)
{
	/* A guest routine may close its window. The outer edit still holds its record. */
	sweep_edits(managers, true);
	struct iigs_mm_block block;
	if (iigs_mm_info(managers->mm, managers->edits.definition, &block) && block.generation == managers->edits.definition_generation)
		iigs_mm_dispose(managers->mm, managers->edits.definition);
	managers->edits.definition = 0;
	managers->edits.started = false;
}

static short short_position(int64_t value)
{
	return value < SHRT_MIN ? SHRT_MIN : value > SHRT_MAX ? SHRT_MAX : (short)value;
}

static uint32_t long_position(int64_t value)
{
	int32_t clamped = value < INT32_MIN ? INT32_MIN : value > INT32_MAX ? INT32_MAX : (int32_t)value;
	return (uint32_t)clamped;
}

static unsigned port_save(struct iigs_edit *edit, uint32_t port, uint8_t bytes[PORT_SIZE])
{
	if (!port || !iigs_guest_range(edit->managers->memory, port, PORT_SIZE, true) ||
		!iigs_guest_read(edit->managers->memory, port, bytes, PORT_SIZE))
		return 0;
	edit->managers->qd->port = port;
	return 1;
}

static void port_restore(struct iigs_edit *edit, uint32_t port, const uint8_t bytes[PORT_SIZE])
{
	struct iigs_qd *qd = edit->managers->qd;
	iigs_guest_write(edit->managers->memory, qd->port + PORT_FONT, bytes + PORT_FONT, PORT_PIC_SAVE - PORT_FONT);
	iigs_guest_write(edit->managers->memory, qd->port + PORT_PEN, bytes + PORT_PEN, 4);
	qd->port = port;
}

static struct font_metrics *font_metrics(struct iigs_edit *edit, uint32_t font)
{
	struct font_metrics *metrics = &edit->fonts[(font ^ font >> 8 ^ font >> 16 ^ font >> 24) & 7];
	if (metrics->valid && metrics->font == font)
		return metrics;
	metrics->valid = true;
	metrics->font = font;
	struct iigs_qd *qd = edit->managers->qd;
	uint32_t old_port = qd->port;
	uint8_t bytes[PORT_SIZE];
	bool measured = false;
	if (port_save(edit, edit->port, bytes)) {
		if (iigs_font_install(edit->managers, font))
			iigs_font_install(edit->managers, edit->managers->fonts.system);
		measured = iigs_text_metrics(qd, metrics->widths, &metrics->ascent, &metrics->descent);
		port_restore(edit, old_port, bytes);
	}
	if (!measured) {
		/* GUESS: use an eight-pixel cell if the port has no measurable font. */
		for (unsigned i = 0; i < 256; ++i)
			metrics->widths[i] = 8;
		metrics->ascent = 7;
		metrics->descent = 2;
	}
	return metrics;
}

static uint16_t width_of(void *context, uint32_t font, uint8_t byte)
{
	return font_metrics(context, font)->widths[byte];
}

static void height_of(void *context, uint32_t font, uint16_t *ascent, uint16_t *descent)
{
	struct font_metrics *metrics = font_metrics(context, font);
	*ascent = metrics->ascent;
	*descent = metrics->descent;
}

static uint16_t run_tool(struct iigs_invocation *call, uint16_t number, const struct iigs_tool_argument *arguments, unsigned count,
	unsigned size, uint32_t *value)
{
	uint16_t error;
	return iigs_tool_run_filter(call, number, arguments, count, size, value, &error) ? error : EDIT_PARAMETER;
}

static uint16_t input(struct iigs_invocation *call, struct iigs_managers *managers, unsigned how, uint16_t type, uint32_t ref,
	struct iigs_edit_span *span)
{
	if (how > IIGS_BY_RESOURCE)
		return EDIT_DESCRIPTOR;
	if (how == IIGS_BY_RESOURCE) {
		const struct iigs_tool_argument args[] = {{2, type}, {4, ref}};
		uint16_t error = run_tool(call, 0x0e1e, args, 2, 4, &ref); /* LoadResource */
		if (error)
			return error;
	}
	return iigs_edit_guest_span(managers->memory, managers->mm, ref, how != IIGS_BY_POINTER, span);
}

static uint16_t output_handle(struct iigs_managers *managers, uint32_t handle, const uint8_t *bytes, uint32_t size)
{
	struct iigs_mm_block block;
	if (!iigs_mm_info(managers->mm, handle, &block))
		return EDIT_HANDLE;
	uint16_t error = iigs_resize(managers->qd, handle, size);
	if (error || !size)
		return error;
	if (!iigs_mm_info(managers->mm, handle, &block) || block.size < size ||
		!iigs_guest_write(managers->memory, block.address, bytes, size))
		return EDIT_HANDLE;
	return 0;
}

static uint16_t output(struct iigs_invocation *call, struct iigs_managers *managers, unsigned how, uint16_t type, uint32_t ref,
	uint32_t room, const uint8_t *bytes, uint32_t size)
{
	uint32_t handle = 0, ignored;
	if (how == IIGS_BY_POINTER) {
		if (size > room)
			return EDIT_OVERFLOW;
		return !size || (ref && iigs_guest_write(managers->memory, ref, bytes, size)) ? 0 : EDIT_PARAMETER;
	}
	if (how == IIGS_BY_HANDLE)
		return output_handle(managers, ref, bytes, size);
	if (how > 3)
		return EDIT_DESCRIPTOR;
	if (how == 3 && (!ref || !iigs_guest_range(managers->memory, ref, 4, true)))
		return EDIT_PARAMETER;
	if (how == IIGS_BY_RESOURCE) {
		const struct iigs_tool_argument args[] = {{2, type}, {4, ref}};
		uint16_t error = run_tool(call, 0x0e1e, args, 2, 4, &handle); /* LoadResource */
		if (!error) {
			const struct iigs_tool_argument mark[] = {{2, 0xffff}, {2, type}, {4, ref}};
			error = run_tool(call, 0x101e, mark, 3, 0, &ignored); /* MarkResourceChange checks writability. */
			return error ? error : output_handle(managers, handle, bytes, size);
		}
		if (error != RESOURCE_MISSING)
			return error;
	}
	uint16_t error = iigs_mm_allocate(managers->mm, size, managers->edits.owner, 0, 0, &handle);
	if (error)
		return error;
	struct iigs_mm_block block;
	iigs_mm_info(managers->mm, handle, &block);
	if (size && !iigs_guest_write(managers->memory, block.address, bytes, size))
		error = EDIT_PARAMETER;
	if (!error && how == 3) {
		uint8_t result[4];
		iigs_write(result, 4, handle);
		if (!iigs_guest_write(managers->memory, ref, result, sizeof(result)))
			error = EDIT_PARAMETER;
	}
	if (!error && how == IIGS_BY_RESOURCE) {
		const struct iigs_tool_argument args[] = {{4, handle}, {2, 0}, {2, type}, {4, ref}};
		error = run_tool(call, 0x0c1e, args, 4, 0, &ignored); /* AddResource takes ownership. */
	}
	struct iigs_mm_block current;
	if (error && iigs_mm_info(managers->mm, handle, &current) && current.generation == block.generation)
		iigs_mm_dispose(managers->mm, handle);
	return error;
}

static uint16_t read_text(struct iigs_invocation *call, struct iigs_managers *managers, const uint32_t a[5],
	uint8_t **bytes, uint32_t *length)
{
	unsigned format = a[0] & 7, how = a[0] >> 3;
	*bytes = NULL;
	*length = 0;
	if (format >= sizeof(text_types) / sizeof(*text_types) || how > IIGS_BY_RESOURCE)
		return EDIT_DESCRIPTOR;
	if (!a[1])
		return a[2] ? EDIT_PARAMETER : 0;
	struct iigs_edit_span span, text;
	uint16_t error;
	if (how == IIGS_BY_POINTER && a[2]) {
		if (!iigs_guest_range(managers->memory, a[1], a[2], false))
			return EDIT_PARAMETER;
		span = (struct iigs_edit_span){managers->memory->ram + a[1], a[2]};
	} else if (how == IIGS_BY_POINTER && format == EDIT_BLOCK) {
		return 0;
	} else if ((error = input(call, managers, how, text_types[format], a[1], &span))) {
		return error;
	}
	if ((error = iigs_edit_decode_text(span, format, &text)))
		return error;
	if (text.size > IIGS_EDIT_MAX)
		return EDIT_OVERFLOW;
	if (text.size && !(*bytes = malloc(text.size)))
		return IIGS_MM_MEMORY;
	if (text.size)
		memcpy(*bytes, text.bytes, text.size);
	*length = text.size;
	return 0;
}

static uint32_t view_height(Rect view)
{
	return view.bottom > view.top ? (uint32_t)(view.bottom - view.top) : 0;
}

static int64_t total_height(const struct iigs_edit_text *text)
{
	if (!text->line_count)
		return 0;
	const struct iigs_edit_line *last = &text->lines[text->line_count - 1];
	return last->top + last->height;
}

static int64_t max_scroll(struct iigs_edit *edit, Rect view)
{
	int64_t last = total_height(&edit->text) - view_height(view);
	return last > 0 ? last : 0;
}

static void set_scroll(struct iigs_edit *edit, Rect view, int64_t value)
{
	int64_t max = max_scroll(edit, view);
	edit->scroll = value < 0 ? 0 : value > max ? max : value;
}

static void sync_bar(struct iigs_edit *edit, uint8_t *record, Rect view, uint32_t step)
{
	struct iigs_control *bar = iigs_control_at(edit->managers, iigs_read(record + TE_BAR, 4));
	uint8_t *part = iigs_control_record(edit->managers, bar);
	if (!part || bar->kind != IIGS_CONTROL_BAR || bar->edit_owner != edit->handle)
		return;
	uint32_t page = (view_height(view) + step - 1) / step;
	uint32_t max = iigs_read(record + TE_SCROLL_MAX, 4);
	/* Chapter 49: the scrollbar value is a word even though the edit record's position is a long. */
	if (max > 0x7fffu)
		max = 0x7fffu;
	if (page > 0xffffu - max)
		page = 0xffffu - max;
	uint32_t value = iigs_read(record + TE_SCROLL, 4);
	iigs_write(part + CTL_DATA, 2, page);
	iigs_write(part + CTL_DATA + 2, 2, max + page);
	iigs_write(part + CTL_VALUE, 2, value < max ? value : max);
}

static bool sync_record(struct iigs_edit *edit, uint8_t *record)
{
	struct iigs_edit_text *text = &edit->text;
	if (!iigs_edit_layout(text) || !(record = record_of(edit)))
		return false;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	set_scroll(edit, view, edit->scroll);
	uint32_t first = iigs_edit_first(text), last = iigs_edit_last(text);
	uint32_t step = iigs_read(record + TE_STEP, 2);
	if (!step)
		step = 9;
	const struct iigs_edit_line *top = &text->lines[iigs_edit_line_y(text, edit->scroll)];
	iigs_write(record + TE_LENGTH, 4, text->length);
	iigs_write(record + TE_HEIGHT, 4, long_position(total_height(text)));
	iigs_write(record + TE_LINE_AT_END, 2, text->length && iigs_edit_cell_at(text, text->length - 1).byte == 13 ? 0xffff : 0);
	iigs_write(record + TE_FIRST, 4, first);
	iigs_write(record + TE_LAST, 4, last);
	iigs_write(record + TE_ANCHOR, 4, text->selection.anchor);
	iigs_write(record + TE_ACTIVE, 2, edit->active ? 0 : 0xffff);
	iigs_write(record + TE_STATE, 2, (edit->active && (first != last || edit->caret)) ? 0xffff : 0);
	iigs_write(record + TE_HAS_STYLE, 2, text->selection.has_typing ? 0xffff : 0);
	iigs_edit_encode_style(record + TE_STYLE, iigs_edit_typing_style(text));
	iigs_write(record + TE_TOP_OFFSET, 4, top->start);
	iigs_write(record + TE_TOP_Y, 2, (uint16_t)short_position(top->top - edit->scroll));
	iigs_write(record + TE_SCROLL, 4, long_position(edit->scroll / step));
	iigs_write(record + TE_SCROLL_MAX, 4, long_position((max_scroll(edit, view) + step - 1) / step));
	sync_bar(edit, record, view, step);
	return true;
}

static void view_of(struct iigs_edit *edit, uint8_t *record, Rect bounds)
{
	Rect view = {
		short_position(bounds.top + edit->indent.top), short_position(bounds.left + edit->indent.left),
		short_position(bounds.bottom - edit->indent.bottom), short_position(bounds.right - edit->indent.right)
	};
	if (edit->auto_bar)
		view.right = short_position(view.right - 16);
	iigs_pack_rect(record + TE_VIEW, &view);
}

static uint16_t parse_box(uint8_t *bytes, uint32_t *length, struct iigs_edit_style **styles, struct iigs_edit_style style,
	struct iigs_edit_ruler *ruler)
{
	/* Toolbox Reference 1, chapter 10, LETextBox2: control sequences are removed from the stored text. */
	struct iigs_edit_style *out = *length ? malloc(*length * sizeof(*out)) : NULL;
	if (*length && !out)
		return IIGS_MM_MEMORY;
	uint32_t written = 0;
	for (uint32_t i = 0; i < *length;) {
		if (bytes[i] != 1) {
			out[written] = style;
			bytes[written++] = bytes[i++];
			continue;
		}
		if (*length - i < 4)
			goto invalid;
		uint32_t value = iigs_read(bytes + i + 2, 2), size = 4;
		switch (bytes[i + 1]) {
		case 'S': style.font = (style.font & ~0xff0000u) | (value & 0xff) << 16; break;
		case 'F':
			if (*length - i < 6)
				goto invalid;
			style.font = iigs_read(bytes + i + 2, 4);
			size = 6;
			break;
		case 'C': style.fore = (uint16_t)value; break;
		case 'B': style.back = (uint16_t)value; break;
		case 'J':
			if ((int16_t)value < -1 || (int16_t)value > 2)
				goto invalid;
			ruler->just = (int16_t)value;
			break;
		case 'L': ruler->left = ruler->indent = (int16_t)value; break;
		case 'M': ruler->right = (int16_t)value; break;
		case 'X': ruler->leading = (int16_t)value; break;
		default: goto invalid;
		}
		i += size;
	}
	free(*styles);
	*styles = out;
	*length = written;
	return 0;
invalid:
	free(out);
	return EDIT_TEXTBOX;
}

static uint16_t replace_text(struct iigs_invocation *call, struct iigs_edit *edit, const uint32_t a[5], unsigned operation)
{
	uint8_t *bytes;
	uint32_t length;
	struct iigs_managers *managers = edit->managers;
	struct iigs_edit_text *text = &edit->text;
	uint8_t *record = record_of(edit);
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	uint32_t from = operation == 0x0b ? 0 : iigs_edit_first(text);
	uint32_t to = operation == 0x0b ? text->length : operation == 0x1a ? from : iigs_edit_last(text);
	struct iigs_edit_style initial = operation == 0x0b ? iigs_edit_cell_at(text, 0).style : iigs_edit_typing_style(text);
	struct iigs_edit_style *styles = NULL;
	struct iigs_edit_ruler ruler = text->ruler;
	ruler.tabs = NULL;
	ruler.tab_count = 0;
	uint16_t error = read_text(call, managers, a, &bytes, &length);
	bool new_ruler = false;
	if (!error && a[4]) {
		struct iigs_edit_span data;
		error = input(call, managers, a[3], EDIT_STYLE_RESOURCE, a[4], &data);
		if (!error) {
			new_ruler = data.size >= 6 && iigs_read(data.bytes + 2, 4) != 0;
			error = iigs_edit_decode_format(data, length, &ruler, &styles, &initial);
		}
	}
	if (!error && (a[0] & 7) == EDIT_TEXT_BOX) {
		error = parse_box(bytes, &length, &styles, initial, &ruler);
		new_ruler = true;
	}
	if (!error && !(record = record_of(edit)))
		error = EDIT_HANDLE;
	uint32_t remaining = text->length - (to - from);
	/* GUESS: reject an edit exceeding maxChars as a whole with teBufferOverflow. */
	if (!error && length && (remaining > text->limit || length > text->limit - remaining))
		error = EDIT_OVERFLOW;
	if (!error) {
		struct iigs_edit_selection before = text->selection;
		if (flags & SINGLE_STYLE) {
			if (text->length && operation != 0x0b)
				initial = iigs_edit_cell_at(text, 0).style;
			else if (styles && length)
				initial = styles[0];
			free(styles);
			styles = NULL;
		}
		if (!iigs_edit_replace(text, from, to, bytes, styles, length, initial))
			error = IIGS_MM_MEMORY;
		else {
			if (new_ruler && operation == 0x0b)
				iigs_edit_adopt_ruler(text, &ruler, length || from != to);
			/* GUESS: a new document starts at offset zero, while insert keeps the previously selected characters. */
			if (operation == 0x0b) {
				text->initial = initial;
				iigs_edit_select(text, 0, 0);
				edit->scroll = 0;
			} else if (operation == 0x1a) {
				iigs_edit_select(text, before.anchor + length, before.caret + length);
			}
			if (length || from != to || new_ruler)
				record[TE_FLAG] |= DIRTY;
		}
	}
	free(ruler.tabs);
	free(styles);
	free(bytes);
	return error;
}

uint16_t iigs_edit_new(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t port, uint32_t address, uint32_t size,
	uint32_t *handle)
{
	*handle = 0;
	if (!managers->edits.started)
		return EDIT_STOPPED;
	sweep_edits(managers, false);
	uint8_t parameters[EDIT_PARAM_SIZE];
	uint32_t count = size < sizeof(parameters) ? size : (uint32_t)sizeof(parameters);
	while (count && !iigs_guest_range(managers->memory, address, count, false))
		--count;
	if (!address || count < 2)
		return EDIT_PARAMETER;
	uint16_t error = iigs_edit_param((struct iigs_edit_span){managers->memory->ram + address, count}, parameters);
	if (error)
		return error;
	uint8_t port_bytes[PORT_SIZE];
	if (!port || !iigs_guest_read(managers->memory, port, port_bytes, sizeof(port_bytes)))
		return EDIT_PARAMETER;
	uint32_t flags = iigs_read(parameters + 0x1a, 4), more = iigs_read(parameters + 0x14, 2);
	uint32_t color = iigs_read(parameters + 0x4c, 4);
	uint16_t content = 0xffff, outline = 0;
	if (color) {
		struct iigs_edit_span colors;
		error = input(call, managers, more >> 2 & 3, 0x800d, color, &colors);
		if (error || colors.size < 0x1a)
			return error ? error : EDIT_PARAMETER;
		content = (uint16_t)iigs_read(colors.bytes, 2);
		outline = (uint16_t)iigs_read(colors.bytes + 2, 2);
	}
	struct iigs_edit *edit = calloc(1, sizeof(*edit));
	if (!edit)
		return IIGS_MM_MEMORY;
	edit->managers = managers;
	edit->port = port;
	edit->content = content;
	edit->outline = outline;
	edit->control = !(flags & NOT_CONTROL);
	edit->auto_bar = iigs_read(parameters + 0x26, 4) == UINT32_MAX;
	edit->indent = iigs_unpack_rect(parameters + 0x1e);
	bool wide = (iigs_read(port_bytes + PORT_SCB, 2) & IIGS_SCB_640) != 0;
	if (edit->indent.top == -1)
		edit->indent.top = 2;
	if (edit->indent.left == -1)
		edit->indent.left = wide ? 6 : 4;
	if (edit->indent.bottom == -1)
		edit->indent.bottom = 2;
	if (edit->indent.right == -1)
		edit->indent.right = wide ? 4 : 2;
	Rect bounds = iigs_unpack_rect(parameters + 6);
	if (!bounds.bottom && !bounds.right) {
		Rect port_rect = iigs_unpack_rect(port_bytes + PORT_RECT);
		bounds.bottom = port_rect.bottom;
		bounds.right = port_rect.right;
	}
	if (!edit->control && edit->auto_bar) {
		free(edit);
		return EDIT_PARAMETER;
	}
	if (bounds.bottom <= bounds.top || bounds.right <= bounds.left) {
		free(edit);
		return EDIT_PARAMETER;
	}
	/* GUESS: default text uses the system font, black on the record's content color, with four-character tabs. */
	struct iigs_edit_style style = {.font = managers->fonts.system, .fore = 0, .back = content};
	iigs_edit_text_init(&edit->text, style, (struct iigs_edit_metrics){width_of, height_of, edit});
	uint32_t limit = iigs_read(parameters + 0x40, 4);
	if (limit && limit < IIGS_EDIT_MAX)
		edit->text.limit = limit;
	error = iigs_mm_allocate(managers->mm, IIGS_EDIT_RECORD_SIZE, managers->edits.owner, 0, 0, &edit->handle);
	if (error) {
		free(edit);
		return error;
	}
	struct iigs_mm_block block;
	iigs_mm_info(managers->mm, edit->handle, &block);
	edit->generation = block.generation;
	for (const struct iigs_edit *old = managers->edits.list; old; old = old->next) {
		if (old->handle == edit->handle) {
			iigs_mm_dispose(managers->mm, edit->handle);
			free(edit);
			return EDIT_HANDLE;
		}
	}
	edit->next = managers->edits.list;
	managers->edits.list = edit;
	uint8_t *record = record_of(edit);
	if (!record) {
		iigs_edit_dispose(managers, edit->handle);
		return EDIT_HANDLE;
	}
	memset(record, 0, IIGS_EDIT_RECORD_SIZE);
	iigs_write(record + TE_PORT, 4, port);
	iigs_pack_rect(record + TE_BOUNDS, &bounds);
	record[TE_FLAG] = parameters[0x12];
	iigs_write(record + TE_PROC, 4, 0x85000000);
	iigs_write(record + TE_FILTER, 4, iigs_read(parameters + 0x52, 4));
	iigs_write(record + TE_REFCON, 4, iigs_read(parameters + 0x16, 4));
	iigs_write(record + TE_COLOR, 4, color);
	iigs_write(record + TE_FLAGS, 4, flags);
	iigs_write(record + TE_ID, 4, iigs_read(parameters + 2, 4));
	iigs_write(record + TE_MORE, 2, flags & NO_SELECTION ? more & ~0x6003u : more & ~3u);
	iigs_write(record + TE_BAR, 4, iigs_read(parameters + 0x26, 4));
	uint32_t step = iigs_read(parameters + 0x2a, 2);
	iigs_write(record + TE_STEP, 2, step ? step : 9);
	iigs_write(record + TE_MAX, 4, limit);
	iigs_write(record + TE_MODE, 2, iigs_read(parameters + 0x50, 2));
	iigs_write(record + TE_CARET, 4, GetCaretTime());
	view_of(edit, record, bounds);
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	if (view.bottom <= view.top || view.right <= view.left) {
		iigs_edit_dispose(managers, edit->handle);
		return EDIT_PARAMETER;
	}
	edit->text.wrap = !(flags & NO_WRAP);
	edit->text.ruler.right = short_position(view.right - view.left);
	edit->text.ruler.tab_type = 1;
	edit->text.ruler.interval = (uint16_t)(4 * width_of(edit, style.font, ' '));
	uint32_t args[] = {iigs_read(parameters + 0x36, 2), iigs_read(parameters + 0x38, 4), iigs_read(parameters + 0x3c, 4),
		more & 3, iigs_read(parameters + 0x32, 4)};
	edit->busy = true;
	if (args[1] || args[4])
		error = replace_text(call, edit, args, 0x0b);
	edit->busy = false;
	record = record_of(edit);
	if (!error && !record)
		error = EDIT_HANDLE;
	if (!error && !sync_record(edit, record))
		error = IIGS_MM_MEMORY;
	if (error) {
		iigs_edit_dispose(managers, edit->handle);
		return error;
	}
	iigs_edit_forget_undo(&edit->text);
	record[TE_FLAG] &= (uint8_t)~DIRTY; /* Technical Note 92: creation leaves the dirty flag clear. */
	*handle = edit->handle;
	return 0;
}

/* Chapter 49 callbacks take a stacked handle and a word and leave an optional word above the arguments. */
static bool guest_filter(struct iigs_invocation *call, struct iigs_edit *edit, uint32_t procedure, uint16_t parameter,
	uint16_t *result, bool use_port)
{
	uint8_t stack[8] = {0};
	uint32_t old_port = edit->managers->qd->port;
	iigs_write(stack, 2, parameter);
	iigs_write(stack + 2, 4, edit->handle);
	if (use_port)
		edit->managers->qd->port = edit->port;
	bool returned = iigs_guest_run_filter(call, procedure, stack, result ? 8 : 6, result);
	iigs_port_again(edit->managers, old_port);
	return returned && record_of(edit);
}

/* Toolbox Reference 3, chapter 49: a word wrap hook can keep a word on the current line. */
static bool wrap_hook(void *context, uint8_t byte, bool *wrap)
{
	struct iigs_edit *edit = context;
	uint16_t result;
	if (!guest_filter(edit->layout_call, edit, edit->wrap_proc, byte, &result, false))
		return false;
	*wrap = result != 0;
	return true;
}

static uint16_t prepare_layout(struct iigs_invocation *call, struct iigs_edit *edit)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	uint32_t proc = iigs_read(record + TE_WORD_WRAP, 4);
	if (proc != edit->wrap_proc) {
		edit->text.line_count = 0;
		edit->text.layout_valid = false;
		edit->wrap_proc = proc;
	}
	edit->layout_call = call;
	edit->text.wrap_hook = proc ? wrap_hook : NULL;
	return 0;
}

static bool filter_rect(struct iigs_invocation *call, struct iigs_edit *edit, Rect rect, uint16_t message, uint16_t *said)
{
	uint8_t *record = record_of(edit);
	*said = 0;
	if (!record)
		return false;
	uint32_t proc = iigs_read(record + TE_FILTER, 4);
	if (!proc)
		return true;
	iigs_pack_rect(record + TE_FILTER_RECT, &rect);
	return guest_filter(call, edit, proc, message, said, message < 3);
}

static uint16_t paint_rect(struct iigs_qd *qd, const Rect *rect, uint16_t color, bool frame, bool invert)
{
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return error;
	uint8_t pattern[IIGS_PATTERN_BYTES];
	iigs_word_pattern(pattern, color);
	iigs_set_pattern(draw.world->fill, pattern, draw.world->bits, false);
	iigs_keep_pixels(&draw, rect);
	PenPixPat(draw.world->fill);
	PenMode(patCopy);
	if (invert)
		InvertRect(rect);
	else if (frame) {
		PenSize(2, 1);
		FrameRect(rect);
	} else
		PaintRect(rect);
	iigs_draw_end(&draw);
	return 0;
}

static void put_port_word(struct iigs_edit *edit, unsigned offset, uint16_t word)
{
	uint8_t bytes[2];
	iigs_write(bytes, 2, word);
	iigs_guest_write(edit->managers->memory, edit->managers->qd->port + offset, bytes, 2);
}

static uint16_t paint_line(struct iigs_edit *edit, const struct iigs_edit_line *line, Rect view, int64_t y, uint16_t mode)
{
	struct iigs_edit_text *text = &edit->text;
	struct iigs_qd *qd = edit->managers->qd;
	int64_t x = view.left + line->x, natural = line->natural_x;
	uint32_t spaces = 0, loaded = 0;
	bool have_font = false;
	for (uint32_t at = line->start; at < line->end && x < (int) view.right + 256;) {
		struct iigs_edit_cell cell = iigs_edit_cell_at(text, at);
		struct iigs_edit_style style = cell.style;
		int64_t start = x;
		uint8_t bytes[256];
		uint32_t count = 0;
		bool spaced = cell.byte == 9 || (line->extra && cell.byte == ' ');
		do {
			int64_t advance = iigs_edit_advance(text, at, natural);
			natural += advance;
			x += advance;
			if (line->extra && cell.byte == ' ') {
				x += (int64_t)line->extra * (spaces + 1) / line->spaces - (int64_t)line->extra * spaces / line->spaces;
				++spaces;
			}
			bytes[count++] = cell.byte;
			cell = iigs_edit_cell_at(text, ++at);
		} while (!spaced && at < line->end && count < sizeof(bytes) && cell.byte != 9 && !(line->extra && cell.byte == ' ') &&
			iigs_edit_style_equal(cell.style, style));
		if (x <= view.left || start < SHRT_MIN || start >= view.right)
			continue;
		if (spaced) {
			Rect box = {short_position(y), short_position(start), short_position(y + line->height), short_position(x)};
			if (SectRect(&box, &view, &box) && !(mode & 4)) {
				uint16_t error = paint_rect(qd, &box, style.back, false, false);
				if (error)
					return error;
			}
			continue;
		}
		if (!have_font || loaded != style.font) {
			uint16_t error = iigs_font_install(edit->managers, style.font);
			if (error)
				error = iigs_font_install(edit->managers, edit->managers->fonts.system);
			if (error)
				return error;
			have_font = true;
			loaded = style.font;
		}
		put_port_word(edit, PORT_FONT_FLAGS, 4);
		put_port_word(edit, PORT_CHAR_EXTRA, 0);
		put_port_word(edit, PORT_CHAR_EXTRA + 2, 0);
		put_port_word(edit, PORT_SPACE_EXTRA, 0);
		put_port_word(edit, PORT_SPACE_EXTRA + 2, 0);
		put_port_word(edit, PORT_TEXT_MODE, mode);
		put_port_word(edit, PORT_FORE, style.fore);
		put_port_word(edit, PORT_BACK, style.back);
		iigs_put_point(edit->managers->memory, qd->port + PORT_PEN,
			(Point){short_position(y + line->ascent), short_position(start)});
		uint16_t error = iigs_text_draw_clipped(qd, bytes, count, &view);
		if (error)
			return error;
	}
	return 0;
}

static uint16_t selection_line(struct iigs_edit *edit, const struct iigs_edit_line *line, Rect view, int64_t y, bool inactive)
{
	uint32_t first = iigs_edit_first(&edit->text), last = iigs_edit_last(&edit->text);
	if (last <= line->start || first >= line->next)
		return 0;
	int64_t a = line->x, b = view.right - view.left, unused;
	if (first > line->start)
		iigs_edit_offset_point(&edit->text, first, &a, &unused);
	if (last <= line->end && (last < line->end || iigs_edit_line_at(&edit->text, last) ==
		(uint32_t)(line - edit->text.lines)))
		iigs_edit_offset_point(&edit->text, last, &b, &unused);
	Rect box = {short_position(y), short_position(view.left + a), short_position(y + line->height), short_position(view.left + b)};
	if (!SectRect(&box, &view, &box))
		return 0;
	return paint_rect(edit->managers->qd, &box, edit->outline, inactive, !inactive);
}

static uint16_t draw_edit(struct iigs_invocation *call, struct iigs_edit *edit)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	if (!sync_record(edit, record))
		return IIGS_MM_MEMORY;
	record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	if (record[TE_FLAG] & CTL_INVISIBLE)
		return 0;
	Rect view = iigs_unpack_rect(record + TE_VIEW), bounds = iigs_unpack_rect(record + TE_BOUNDS);
	uint16_t said;
	if (!filter_rect(call, edit, bounds, 1, &said))
		return EDIT_HANDLE;
	record = record_of(edit);
	uint8_t saved[PORT_SIZE];
	struct iigs_qd *qd = edit->managers->qd;
	uint32_t old_port = qd->port;
	if (!port_save(edit, edit->port, saved))
		return EDIT_PARAMETER;
	uint16_t error = said ? 0 : paint_rect(qd, &bounds, edit->content, false, false);
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	uint16_t mode = (uint16_t)iigs_read(record + TE_MODE, 2);
	if (!error && flags & DRAW_BOUNDS)
		error = paint_rect(qd, &bounds, edit->outline, true, false);
	struct iigs_edit_text *text = &edit->text;
	for (uint32_t i = iigs_edit_line_y(text, edit->scroll); !error && i < text->line_count; ++i) {
		const struct iigs_edit_line *line = &text->lines[i];
		int64_t y = view.top + line->top - edit->scroll;
		if (y >= view.bottom)
			break;
		error = paint_line(edit, line, view, y, mode);
		if (!error && !(flags & NO_SELECTION) && (edit->active || flags & INACTIVE_SELECTION))
			error = selection_line(edit, line, view, y, !edit->active);
	}
	if (!error && edit->active && edit->caret && !(flags & NO_SELECTION) && iigs_edit_first(text) == iigs_edit_last(text)) {
		uint32_t at = iigs_edit_first(text);
		int64_t x, y;
		iigs_edit_offset_point(text, at, &x, &y);
		x += view.left;
		y += view.top - edit->scroll;
		const struct iigs_edit_line *line = &text->lines[iigs_edit_line_at(text, at)];
		Rect box = {short_position(y), short_position(x), short_position(y + line->height), short_position(x + 1)};
		if (SectRect(&box, &view, &box))
			error = paint_rect(qd, &box, edit->outline, false, true);
	}
	port_restore(edit, old_port, saved);
	if (!error && !filter_rect(call, edit, bounds, 3, &said))
		error = EDIT_HANDLE;
	if (!error && (record = record_of(edit))) {
		struct iigs_control *bar = edit->auto_bar ? iigs_control_at(edit->managers, iigs_read(record + TE_BAR, 4)) : NULL;
		struct iigs_control *grow = iigs_control_at(edit->managers, iigs_read(record + 0xae, 4));
		if (bar && bar->kind == IIGS_CONTROL_BAR && bar->edit_owner == edit->handle && !bar->tracking)
			iigs_control_draw(call, edit->managers, bar, 0);
		if (grow && grow->kind == IIGS_CONTROL_GROW && grow->edit_owner == edit->handle)
			iigs_control_draw(call, edit->managers, grow, 0);
	}
	return error;
}

static uint16_t get_text(struct iigs_invocation *call, struct iigs_edit *edit)
{
	struct iigs_edit_text *text = &edit->text;
	const uint32_t *a = call->arguments;
	unsigned format = a[0] & 7, how = a[0] >> 3 & 3;
	bool selection = (a[0] & 0x20) != 0; /* Technical Note 92 */
	call->value = text->length;
	if (a[0] & ~0x3fu || format >= sizeof(text_types) / sizeof(*text_types) || (selection && format == EDIT_TEXT_BOX))
		return EDIT_DESCRIPTOR;
	uint8_t *bytes = NULL;
	uint32_t size;
	uint32_t from = selection ? iigs_edit_first(text) : 0, to = selection ? iigs_edit_last(text) : text->length;
	uint16_t error;
	if (format == EDIT_TEXT_BOX) {
		/* Toolbox Reference 1, chapter 10: a word length precedes character and format codes. */
		uint32_t max = 32767, at = 2;
		bytes = malloc(max + 2);
		if (!bytes)
			return IIGS_MM_MEMORY;
		static const uint8_t codes[] = {'J', 'L', 'M', 'X'};
		const int16_t values[] = {text->ruler.just, text->ruler.left, text->ruler.right, text->ruler.leading};
		for (unsigned i = 0; i < sizeof(codes); ++i) {
			bytes[at] = 1;
			bytes[at + 1] = codes[i];
			iigs_write(bytes + at + 2, 2, (uint16_t)values[i]);
			at += 4;
		}
		struct iigs_edit_style previous = {0};
		for (uint32_t i = from; i < to; ++i) {
			struct iigs_edit_cell cell = iigs_edit_cell_at(text, i);
			bool new_style = i == from || !iigs_edit_style_equal(cell.style, previous);
			if (cell.byte == 1 || at + 1 + (new_style ? 14 : 0) > max + 2) {
				free(bytes);
				return EDIT_OVERFLOW;
			}
			if (new_style) {
				bytes[at] = bytes[at + 6] = bytes[at + 10] = 1;
				bytes[at + 1] = 'F';
				iigs_write(bytes + at + 2, 4, cell.style.font);
				bytes[at + 7] = 'C';
				iigs_write(bytes + at + 8, 2, cell.style.fore);
				bytes[at + 11] = 'B';
				iigs_write(bytes + at + 12, 2, cell.style.back);
				at += 14;
				previous = cell.style;
			}
			bytes[at++] = cell.byte;
		}
		iigs_write(bytes, 2, at - 2);
		size = at;
		error = 0;
	} else {
		error = iigs_edit_encode_text(text, from, to, format, &bytes, &size);
	}
	if (!error)
		error = output(call, edit->managers, how, text_types[format], a[1], a[2], bytes, size);
	free(bytes);
	if (!error && a[4]) {
		uint32_t unique;
		bytes = NULL;
		if (!record_of(edit))
			return EDIT_HANDLE;
		error = iigs_edit_encode_format(text, 0, text->length, &bytes, &size, &unique);
		if (!error)
			error = output(call, edit->managers, a[3], EDIT_STYLE_RESOURCE, a[4], UINT32_MAX, bytes, size);
		free(bytes);
	}
	return error;
}

static uint16_t ruler_call(struct iigs_invocation *call, struct iigs_edit *edit, bool write)
{
	unsigned how = call->arguments[0];
	uint32_t ref = call->arguments[1];
	struct iigs_edit_text *text = &edit->text;
	if (write) {
		struct iigs_edit_span data;
		struct iigs_edit_ruler ruler = {0};
		uint32_t used;
		uint16_t error = input(call, edit->managers, how, EDIT_RULER_RESOURCE, ref, &data);
		if (!error)
			error = iigs_edit_decode_ruler(data, &ruler, &used);
		uint8_t *record = record_of(edit);
		if (!error && !record)
			error = EDIT_HANDLE;
		if (!error) {
			iigs_edit_adopt_ruler(text, &ruler, false);
			record[TE_FLAG] |= DIRTY;
			error = draw_edit(call, edit);
		}
		free(ruler.tabs);
		return error;
	}
	uint32_t size = iigs_edit_ruler_size(&text->ruler);
	uint8_t *bytes = malloc(size);
	if (!bytes)
		return IIGS_MM_MEMORY;
	iigs_edit_encode_ruler(bytes, &text->ruler);
	uint16_t error = output(call, edit->managers, how, EDIT_RULER_RESOURCE, ref, UINT32_MAX, bytes, size);
	free(bytes);
	return error;
}

static uint16_t write_long(struct iigs_edit *edit, uint32_t address, uint32_t value)
{
	uint8_t bytes[4];
	iigs_write(bytes, 4, value);
	return address && iigs_guest_write(edit->managers->memory, address, bytes, 4) ? 0 : EDIT_PARAMETER;
}

static uint16_t get_info(struct iigs_invocation *call, struct iigs_edit *edit)
{
	unsigned count = call->arguments[1];
	if (count < 1 || count > 6)
		return EDIT_COUNT;
	struct iigs_edit_text *text = &edit->text;
	uint8_t bytes[24];
	iigs_write(bytes, 4, text->length);
	iigs_write(bytes + 4, 4, text->line_count);
	if (count > 2) {
		uint8_t *encoded = NULL;
		uint32_t size, unique;
		uint16_t error = iigs_edit_encode_format(text, 0, text->length, &encoded, &size, &unique);
		free(encoded);
		if (error)
			return error;
		iigs_write(bytes + 8, 4, size);
		iigs_write(bytes + 12, 4, IIGS_EDIT_RECORD_SIZE + size + text->length);
		iigs_write(bytes + 16, 4, unique);
		iigs_write(bytes + 20, 4, 1);
	}
	return call->arguments[0] && iigs_guest_write(edit->managers->memory, call->arguments[0], bytes, count * 4) ? 0 : EDIT_PARAMETER;
}

static uint16_t get_selection_style(struct iigs_invocation *call, struct iigs_edit *edit)
{
	struct iigs_edit_text *text = &edit->text;
	uint32_t first = iigs_edit_first(text), last = iigs_edit_last(text), count = 0;
	struct iigs_edit_style common = iigs_edit_typing_style(text);
	uint16_t flags = 63;
	uint8_t *encoded = NULL;
	uint32_t size, unique;
	if (first != last) {
		uint16_t error = iigs_edit_encode_format(text, first, last, &encoded, &size, &unique);
		if (error)
			return error;
		count = unique;
		uint32_t start = 10 + iigs_read(encoded + 2, 4);
		common = iigs_edit_decode_style(encoded + start);
		for (uint32_t i = 1; i < count; ++i) {
			struct iigs_edit_style style = iigs_edit_decode_style(encoded + start + i * EDIT_STYLE_SIZE);
			uint32_t font_diff = common.font ^ style.font;
			flags &= (uint16_t)~((font_diff & 0xffff ? 32u : 0u) | (font_diff & 0xff000000 ? 16u : 0u) |
				(common.fore != style.fore ? 8u : 0u) | (common.back != style.back ? 4u : 0u) |
				(common.data != style.data ? 2u : 0u) | (font_diff & 0xff0000 ? 1u : 0u));
		}
		memmove(encoded + 2, encoded + start, count * EDIT_STYLE_SIZE);
	}
	uint8_t one[2 + EDIT_STYLE_SIZE];
	if (!encoded) {
		count = 1;
		iigs_edit_encode_style(one + 2, common);
	}
	uint8_t *list = encoded ? encoded : one;
	iigs_write(list, 2, count);
	uint16_t error = count > 65535 ? EDIT_OVERFLOW : 0;
	if (!error && call->arguments[1])
		error = output_handle(edit->managers, call->arguments[1], list, 2 + count * EDIT_STYLE_SIZE);
	if (!error && call->arguments[0]) {
		uint8_t bytes[EDIT_STYLE_SIZE];
		iigs_edit_encode_style(bytes, common);
		if (!iigs_guest_write(edit->managers->memory, call->arguments[0], bytes, sizeof(bytes)))
			error = EDIT_PARAMETER;
	}
	call->value = flags;
	free(encoded);
	return error;
}

static void show_caret(struct iigs_edit *edit, uint8_t *record)
{
	edit->caret = true;
	edit->caret_tick = TickCount();
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	if (flags & NO_SCROLL || !iigs_edit_layout(&edit->text) || !(record = record_of(edit)))
		return;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	const struct iigs_edit_line *line = &edit->text.lines[iigs_edit_line_at(&edit->text, edit->text.selection.caret)];
	if (line->top < edit->scroll)
		set_scroll(edit, view, line->top);
	else if (line->top + line->height > edit->scroll + view_height(view))
		set_scroll(edit, view, line->top + line->height - view_height(view));
}

static uint16_t put_scrap(struct iigs_invocation *call, struct iigs_edit *edit, uint16_t type, const uint8_t *bytes, uint32_t size)
{
	struct iigs_managers *managers = edit->managers;
	uint32_t handle, ignored;
	uint16_t error = iigs_mm_allocate(managers->mm, size, managers->edits.owner, IIGS_MM_LOCKED, 0, &handle);
	if (error)
		return error;
	struct iigs_mm_block block;
	iigs_mm_info(managers->mm, handle, &block);
	if (!iigs_guest_write(managers->memory, block.address, bytes, size))
		error = EDIT_PARAMETER;
	else {
		const struct iigs_tool_argument args[] = {{4, size}, {2, type}, {4, block.address}};
		error = run_tool(call, 0x0c16, args, 3, 0, &ignored); /* PutScrap */
	}
	struct iigs_mm_block current;
	if (iigs_mm_info(managers->mm, handle, &current) && current.generation == block.generation)
		iigs_mm_dispose(managers->mm, handle);
	return error;
}

static uint16_t copy_selection(struct iigs_invocation *call, struct iigs_edit *edit)
{
	struct iigs_edit_text *text = &edit->text;
	uint32_t from = iigs_edit_first(text), to = iigs_edit_last(text);
	if (from == to)
		return 0;
	uint8_t *bytes = NULL, *styles = NULL;
	uint32_t size, style_size, unique, ignored;
	uint16_t error = iigs_edit_encode_text(text, from, to, EDIT_BLOCK, &bytes, &size);
	if (!error)
		error = iigs_edit_encode_format(text, from, to, &styles, &style_size, &unique);
	if (!error)
		error = run_tool(call, 0x0b16, NULL, 0, 0, &ignored); /* ZeroScrap */
	if (!error)
		error = put_scrap(call, edit, 0, bytes, size);
	if (!error)
		error = put_scrap(call, edit, SCRAP_STYLE, styles, style_size); /* Technical Note 99 */
	free(bytes);
	free(styles);
	return error;
}

static uint16_t scrap_data(struct iigs_invocation *call, struct iigs_edit *edit, uint16_t type, struct iigs_edit_span *data)
{
	const struct iigs_tool_argument args[] = {{2, type}};
	uint32_t handle;
	uint16_t error = run_tool(call, 0x0e16, args, 1, 4, &handle); /* GetScrapHandle */
	return error ? error : iigs_edit_guest_span(edit->managers->memory, edit->managers->mm, handle, true, data);
}

static uint16_t paste(struct iigs_invocation *call, struct iigs_edit *edit, uint32_t flags)
{
	struct iigs_edit_span span;
	uint16_t error = scrap_data(call, edit, 0, &span);
	if (error == SCRAP_MISSING)
		return 0;
	if (error || !span.size)
		return error;
	if (span.size > IIGS_EDIT_MAX)
		return EDIT_OVERFLOW;
	struct iigs_edit_text *text = &edit->text;
	uint32_t from = iigs_edit_first(text), to = iigs_edit_last(text), length = span.size;
	bool space = (flags & SMART) && from && iigs_edit_cell_at(text, from - 1).byte > ' ' && span.bytes[0] > ' ';
	uint8_t *bytes = malloc(length + space);
	if (!bytes)
		return IIGS_MM_MEMORY;
	if (space)
		bytes[0] = ' ';
	memcpy(bytes + space, span.bytes, length);
	struct iigs_edit_ruler ruler = {0};
	struct iigs_edit_style current = iigs_edit_typing_style(text), *styles = NULL;
	if (!(flags & SINGLE_STYLE)) {
		error = scrap_data(call, edit, SCRAP_STYLE, &span);
		if (!error) {
			error = iigs_edit_decode_format(span, length, &ruler, &styles, &current);
			if (error == EDIT_PARAMETER)
				error = 0; /* A clipboard producer can supply text without a usable style scrap. */
		} else if (error == SCRAP_MISSING)
			error = 0;
	}
	if (!error && space && styles) {
		struct iigs_edit_style *with_space = realloc(styles, (length + 1) * sizeof(*styles));
		if (!with_space)
			error = IIGS_MM_MEMORY;
		else {
			styles = with_space;
			memmove(styles + 1, styles, length * sizeof(*styles));
			styles[0] = iigs_edit_typing_style(text);
		}
	}
	uint8_t *record = record_of(edit);
	if (!error && !record)
		error = EDIT_HANDLE;
	uint32_t remaining = text->length - (to - from);
	if (!error && (remaining > text->limit || length + space > text->limit - remaining))
		error = EDIT_OVERFLOW;
	if (!error && !iigs_edit_replace(text, from, to, bytes, styles, length + space, current))
		error = IIGS_MM_MEMORY;
	if (!error)
		record[TE_FLAG] |= DIRTY;
	free(ruler.tabs);
	free(styles);
	free(bytes);
	return error;
}

static uint16_t edit_action(struct iigs_invocation *call, struct iigs_edit *edit, enum iigs_line_action action)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	struct iigs_edit_text *text = &edit->text;
	uint32_t from = iigs_edit_first(text), to = iigs_edit_last(text);
	uint16_t error = 0;
	if (action == IIGS_LINE_COPY)
		return copy_selection(call, edit);
	if (flags & (READ_ONLY | NO_SELECTION))
		return 0;
	if (action == IIGS_LINE_CUT && (error = copy_selection(call, edit)))
		return error;
	if (action == IIGS_LINE_PASTE)
		error = paste(call, edit, flags);
	else if (from != to) {
		if (action == IIGS_LINE_CUT && flags & SMART) {
			uint32_t before = from;
			while (from && iigs_edit_cell_at(text, from - 1).byte == ' ')
				--from;
			if (from == before)
				while (to < text->length && iigs_edit_cell_at(text, to).byte == ' ')
					++to;
		}
		record = record_of(edit);
		if (!record)
			error = EDIT_HANDLE;
		else if (!iigs_edit_replace(text, from, to, NULL, NULL, 0, iigs_edit_typing_style(text)))
			error = IIGS_MM_MEMORY;
		else
			record[TE_FLAG] |= DIRTY;
	}
	if (!error && (record = record_of(edit))) {
		show_caret(edit, record);
		error = draw_edit(call, edit);
	}
	return error;
}

static uint16_t key_edit(struct iigs_invocation *call, struct iigs_edit *edit, const struct iigs_event *event)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	struct iigs_edit_text *text = &edit->text;
	uint8_t key = (uint8_t)event->message;
	uint16_t mods = event->modifiers, op = KEY_NORMAL;
	uint32_t flags = iigs_read(record + TE_FLAGS, 4), offset = 0;
	uint32_t proc = iigs_read(record + TE_KEY_FILTER, 4);
	bool read_only = (flags & (READ_ONLY | NO_SELECTION)) != 0;
	bool changed = false;
	if (proc) {
		uint32_t scratch;
		struct iigs_mm_block block;
		uint16_t error = iigs_mm_allocate(edit->managers->mm, 1, edit->managers->edits.owner, 0, 0, &scratch);
		if (error)
			return error;
		iigs_mm_info(edit->managers->mm, scratch, &block);
		record = record_of(edit);
		if (!record || !iigs_guest_write(edit->managers->memory, block.address, &key, 1)) {
			iigs_mm_dispose(edit->managers->mm, scratch);
			return EDIT_HANDLE;
		}
		iigs_write(record + TE_KEY, 2, key);
		iigs_write(record + TE_KEY + 2, 2, mods);
		iigs_write(record + TE_KEY + 4, 4, scratch);
		iigs_write(record + TE_KEY + 8, 4, 0);
		iigs_write(record + TE_KEY + 12, 2, 0);
		if (!guest_filter(call, edit, proc, 1, NULL, false) || !(record = record_of(edit)))
			error = EDIT_HANDLE;
		if (!error) {
			mods = (uint16_t)iigs_read(record + TE_KEY + 2, 2);
			offset = iigs_read(record + TE_KEY + 8, 4);
			op = (uint16_t)iigs_read(record + TE_KEY + 12, 2);
			if (op == KEY_NORMAL || (op == KEY_REPLACE && !read_only)) {
				struct iigs_edit_span data;
				error = iigs_edit_guest_span(edit->managers->memory, edit->managers->mm, iigs_read(record + TE_KEY + 4, 4), true, &data);
				if (!error && op == KEY_NORMAL) {
					if (!data.size)
						error = EDIT_PARAMETER;
					else
						key = data.bytes[0];
				} else if (!error) {
					uint32_t from = iigs_edit_first(text), to = iigs_edit_last(text), remaining = text->length - (to - from);
					if (data.size && (remaining > text->limit || data.size > text->limit - remaining))
						error = EDIT_OVERFLOW;
					else if (!iigs_edit_replace(text, from, to, data.bytes, NULL, data.size, iigs_edit_typing_style(text)))
						error = IIGS_MM_MEMORY;
					else
						changed = data.size || from != to;
				}
			}
			iigs_write(record + TE_KEY + 4, 4, 0);
		}
		struct iigs_mm_block current;
		if (iigs_mm_info(edit->managers->mm, scratch, &current) && current.generation == block.generation)
			iigs_mm_dispose(edit->managers->mm, scratch);
		if (error)
			return error;
	}
	switch (op) {
	case KEY_NORMAL: {
		Rect view = iigs_unpack_rect(record + TE_VIEW);
		enum iigs_edit_key_result result = iigs_edit_key(text, key, mods, edit->scroll, view_height(view), read_only);
		switch (result) {
		case IIGS_EDIT_CUT: return edit_action(call, edit, IIGS_LINE_CUT);
		case IIGS_EDIT_COPY: return edit_action(call, edit, IIGS_LINE_COPY);
		case IIGS_EDIT_PASTE: return edit_action(call, edit, IIGS_LINE_PASTE);
		case IIGS_EDIT_FULL: return EDIT_OVERFLOW;
		case IIGS_EDIT_NOMEM: return IIGS_MM_MEMORY;
		case IIGS_EDIT_IGNORED: return 0;
		default: changed = result == IIGS_EDIT_CHANGED; break;
		}
		break;
	}
	case KEY_IGNORE: return 0;
	case KEY_REPLACE: break;
	case KEY_MOVE: case KEY_EXTEND:
		iigs_edit_select(text, op == KEY_EXTEND ? text->selection.anchor : offset, offset);
		break;
	case KEY_CUT: return edit_action(call, edit, IIGS_LINE_CUT);
	case KEY_COPY: return edit_action(call, edit, IIGS_LINE_COPY);
	case KEY_PASTE: return edit_action(call, edit, IIGS_LINE_PASTE);
	case KEY_CLEAR: return edit_action(call, edit, IIGS_LINE_DELETE);
	default: return EDIT_PARAMETER;
	}
	record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	if (changed)
		record[TE_FLAG] |= DIRTY;
	show_caret(edit, record);
	return draw_edit(call, edit);
}

static void finish_edit(struct iigs_edit *edit, uint16_t error);

static uint16_t activate(struct iigs_invocation *call, struct iigs_edit *edit, bool active)
{
	struct iigs_managers *managers = edit->managers;
	if (active && managers->edits.active && managers->edits.active != edit) {
		struct iigs_edit *before = managers->edits.active;
		before->active = false;
		if (!before->busy && record_of(before)) {
			before->busy = true;
			uint16_t error = draw_edit(call, before);
			finish_edit(before, error);
			if (error)
				return error;
		}
	}
	edit->active = active;
	edit->caret = active;
	edit->caret_tick = TickCount();
	if (active)
		managers->edits.active = edit;
	else if (managers->edits.active == edit)
		managers->edits.active = NULL;
	return draw_edit(call, edit);
}

static Point local_click(struct iigs_edit *edit, Point where)
{
	struct iigs_window_place place;
	if (iigs_window_place(edit->managers, edit->port, &place)) {
		where.h = short_position(where.h + place.local.h);
		where.v = short_position(where.v + place.local.v);
	} else {
		Rect port;
		if (iigs_get_rect(edit->managers->memory, edit->port + PORT_BOUNDS, &port)) {
			where.h = short_position(where.h + port.left);
			where.v = short_position(where.v + port.top);
		}
	}
	return where;
}

static uint32_t click_offset(struct iigs_edit *edit, Rect view, Point local)
{
	return iigs_edit_point_offset(&edit->text, local.h - view.left, local.v - view.top + edit->scroll);
}

static bool click_range(struct iigs_invocation *call, struct iigs_edit *edit, uint32_t at, uint32_t *from, uint32_t *to)
{
	struct iigs_edit_text *text = &edit->text;
	if (edit->clicks == 3) {
		const struct iigs_edit_line *line = &text->lines[iigs_edit_line_at(text, at)];
		*from = line->start;
		*to = line->next;
	} else if (edit->clicks == 2) {
		uint8_t *record = record_of(edit);
		if (!record)
			return false;
		uint32_t proc = iigs_read(record + TE_WORD_BREAK, 4);
		if (!proc) {
			iigs_edit_word(text, at, from, to);
		} else {
			uint16_t stop;
			*from = *to = at;
			for (uint32_t i = at; i && at - i < IIGS_EDIT_MAX; --i) {
				if (!guest_filter(call, edit, proc, iigs_edit_cell_at(text, i - 1).byte, &stop, false))
					return false;
				if (stop)
					break;
				*from = i - 1;
			}
			for (uint32_t i = at; i < text->length; ++i) {
				if (!guest_filter(call, edit, proc, iigs_edit_cell_at(text, i).byte, &stop, false))
					return false;
				if (stop)
					break;
				*to = i + 1;
			}
		}
	} else
		*from = *to = at;
	return true;
}

static uint16_t click_edit(struct iigs_invocation *call, struct iigs_edit *edit, const struct iigs_event *event)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	if (flags & NO_SELECTION)
		return 0;
	/* Technical Note 92: a click can activate a previously inactive control. */
	if (edit->control && !(iigs_read(record + TE_MORE, 2) & CTL_IS_TARGET) &&
		!iigs_control_make_target(call, edit->managers, edit->port, edit->handle))
		return EDIT_HANDLE;
	uint16_t error = edit->active ? 0 : activate(call, edit, true);
	record = record_of(edit);
	if (error || !record)
		return error ? error : EDIT_HANDLE;
	if (!sync_record(edit, record))
		return IIGS_MM_MEMORY;
	record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	struct iigs_edit_text *text = &edit->text;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	Point local = local_click(edit, event->where);
	uint32_t offset = click_offset(edit, view, local);
	/* GUESS: a multiclick must land on the same insertion point and cycles after three clicks. */
	if (edit->clicks < 3 && edit->clicks && event->when - edit->click_tick <= GetDblTime() && offset == edit->click_offset)
		++edit->clicks;
	else
		edit->clicks = 1;
	edit->click_tick = event->when;
	edit->click_offset = offset;
	iigs_write(record + TE_MOUSE_TIME, 4, event->when);
	iigs_write(record + TE_MOUSE_KIND, 2, edit->clicks - 1);
	iigs_write(record + TE_LAST_CLICK, 4, offset);
	uint32_t first, last;
	if (!click_range(call, edit, offset, &first, &last))
		return EDIT_HANDLE;
	if (event->modifiers & IIGS_EDIT_SHIFT) {
		uint32_t anchor = text->selection.anchor;
		iigs_edit_select(text, anchor, offset < anchor ? first : last);
		first = last = anchor;
	} else {
		iigs_edit_select(text, first, last);
	}
	edit->caret = true;
	edit->caret_tick = TickCount();
	error = draw_edit(call, edit);

	/* The guest cannot run a tracking loop indefinitely if the release is lost. */
	Point where = event->where;
	for (unsigned ticks = 0; !error && ticks < 3600; ++ticks) {
		bool over = iigs_event_click_over(edit->managers, &where);
		if (!over) {
			uint16_t h, v;
			bool down;
			iigs_event_mouse(edit->managers, &h, &v, &down);
			where = (Point){(short)v, (short)h};
			over = !down;
		}
		Point next = local_click(edit, where);
		int64_t old_scroll = edit->scroll;
		if (!(flags & NO_SCROLL)) {
			if (next.v < view.top)
				set_scroll(edit, view, edit->scroll + next.v - view.top);
			else if (next.v >= view.bottom)
				set_scroll(edit, view, edit->scroll + next.v - view.bottom + 1);
		}
		if (next.h != local.h || next.v != local.v || old_scroll != edit->scroll) {
			uint32_t at = click_offset(edit, view, next), a, b;
			if (!click_range(call, edit, at, &a, &b))
				return EDIT_HANDLE;
			iigs_edit_select(text, a < first ? last : first, a < first ? a : b);
			error = draw_edit(call, edit);
			local = next;
		}
		if (over)
			break;
		Delay(1, NULL);
	}
	return error;
}

static uint16_t scroll_edit(struct iigs_invocation *call, struct iigs_edit *edit, uint8_t *record)
{
	const uint32_t *a = call->arguments;
	struct iigs_edit_text *text = &edit->text;
	unsigned mode = a[0];
	if (mode > 5 || (mode >= 4 && a[2]))
		return EDIT_DESCRIPTOR;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	int64_t y;
	if (mode < 4) {
		uint32_t amount = (int32_t)a[1] < 0 ? 0 : a[1];
		uint32_t line = mode < 2 ? iigs_edit_line_at(text, amount) : amount;
		if (line >= text->line_count)
			line = text->line_count - 1;
		y = text->lines[line].top;
		if (mode & 1)
			y += ((int64_t)text->lines[line].height - view_height(view)) / 2;
	} else {
		uint32_t step = iigs_read(record + TE_STEP, 2);
		int64_t unit = step ? step : 9;
		y = (int32_t)a[1];
		if (mode == 5)
			y += edit->scroll / unit;
		y *= unit;
	}
	set_scroll(edit, view, y);
	return draw_edit(call, edit);
}

static uint16_t paint_text(struct iigs_invocation *call, struct iigs_edit *edit, const uint8_t *record)
{
	const uint32_t *a = call->arguments;
	struct iigs_edit_text *text = &edit->text;
	Rect rect;
	if (a[3] & ~0x4000u)
		return EDIT_FLAGS;
	if (a[1] > text->line_count)
		return EDIT_LINE;
	if (!a[2] || !iigs_get_rect(edit->managers->memory, a[2], &rect))
		return EDIT_PARAMETER;
	uint8_t bytes[PORT_SIZE];
	uint32_t old_port = edit->managers->qd->port;
	bool draw = !(a[3] & 0x4000);
	if (draw && !port_save(edit, a[0], bytes))
		return EDIT_PARAMETER;
	uint32_t line = a[1];
	int64_t y = rect.top;
	uint16_t error = 0, mode = (uint16_t)iigs_read(record + TE_MODE, 2);
	for (; line < text->line_count && y + text->lines[line].height <= rect.bottom && !error; ++line) {
		if (draw)
			error = paint_line(edit, &text->lines[line], rect, y, mode);
		y += text->lines[line].height;
	}
	if (draw)
		port_restore(edit, old_port, bytes);
	call->value = line == text->line_count ? UINT32_MAX : line;
	return error;
}

bool iigs_edit_tab_switch(struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	uint8_t *record = edit ? record_of(edit) : NULL;
	return record && (iigs_read(record + TE_FLAGS, 4) & TAB_SWITCH);
}

static void finish_edit(struct iigs_edit *edit, uint16_t error)
{
	edit->busy = false;
	edit->text.wrap_hook = NULL;
	edit->layout_call = NULL;
	if (edit->disposed) {
		struct iigs_edit **link = &edit->managers->edits.list;
		while (*link && *link != edit)
			link = &(*link)->next;
		if (*link)
			remove_edit(link);
		return;
	}
	uint8_t *record = record_of(edit);
	if (record && error)
		iigs_write(record + TE_ERROR, 2, error);
}

static uint16_t do_action(struct iigs_invocation *call, struct iigs_edit *edit, enum iigs_line_action action, const struct iigs_event *event)
{
	uint8_t *record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	switch (action) {
	case IIGS_LINE_ACTIVATE: return activate(call, edit, true);
	case IIGS_LINE_DEACTIVATE: return activate(call, edit, false);
	case IIGS_LINE_KEY: return key_edit(call, edit, event);
	case IIGS_LINE_CLICK: return click_edit(call, edit, event);
	case IIGS_LINE_IDLE: {
		uint32_t now = TickCount(), interval = iigs_read(record + TE_CARET, 4);
		if (!edit->active || iigs_edit_first(&edit->text) != iigs_edit_last(&edit->text) || now - edit->caret_tick < interval)
			return 0;
		edit->caret = !edit->caret;
		edit->caret_tick = now;
		return draw_edit(call, edit);
	}
	case IIGS_LINE_UPDATE: return draw_edit(call, edit);
	case IIGS_LINE_SELECT_ALL:
		if (!(iigs_read(record + TE_FLAGS, 4) & NO_SELECTION))
			iigs_edit_select(&edit->text, 0, edit->text.length);
		return draw_edit(call, edit);
	default: return edit_action(call, edit, action);
	}
}

uint16_t iigs_edit_control_do(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, enum iigs_line_action action,
	const struct iigs_event *event)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	if (!edit || edit->busy)
		return EDIT_HANDLE;
	edit->busy = true;
	uint16_t error = prepare_layout(call, edit);
	if (!error)
		error = do_action(call, edit, action, event);
	finish_edit(edit, error);
	return error;
}

uint16_t iigs_edit_control_undo(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	uint8_t *record = edit ? record_of(edit) : NULL;
	if (!record || edit->busy)
		return EDIT_HANDLE;
	if (iigs_read(record + TE_FLAGS, 4) & READ_ONLY || !edit->text.undo.valid)
		return 0;
	if (!iigs_edit_undo(&edit->text))
		return IIGS_MM_MEMORY;
	record[TE_FLAG] |= DIRTY;
	return iigs_edit_control_do(call, managers, handle, IIGS_LINE_UPDATE, NULL);
}

bool iigs_edit_control_bounds(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, const Rect *bounds)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	uint8_t *record = edit ? record_of(edit) : NULL;
	if (!record || edit->busy)
		return false;
	Rect old_view = iigs_unpack_rect(record + TE_VIEW);
	iigs_pack_rect(record + TE_BOUNDS, bounds);
	view_of(edit, record, *bounds);
	struct iigs_control *bar = edit->auto_bar ? iigs_control_at(managers, iigs_read(record + TE_BAR, 4)) : NULL;
	struct iigs_control *grow = iigs_control_at(managers, iigs_read(record + 0xae, 4));
	uint8_t *child = iigs_control_record(managers, bar);
	if (child && bar->kind == IIGS_CONTROL_BAR && bar->edit_owner == handle) {
		Rect rect = *bounds;
		rect.left = short_position(rect.right - 16);
		if (grow)
			rect.bottom = short_position(rect.bottom - 16);
		iigs_pack_rect(child + CTL_RECT, &rect);
	}
	child = iigs_control_record(managers, grow);
	if (child && grow->kind == IIGS_CONTROL_GROW && grow->edit_owner == handle) {
		Rect rect = {short_position(bounds->bottom - 16), short_position(bounds->right - 16), bounds->bottom, bounds->right};
		iigs_pack_rect(child + CTL_RECT, &rect);
	}
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	int change = (view.right - view.left) - (old_view.right - old_view.left);
	if (change && (iigs_read(record + TE_FLAGS, 4) & GROW_RULER)) {
		edit->text.ruler.right = short_position(edit->text.ruler.right + change);
		edit->text.line_count = 0;
		edit->text.layout_valid = false;
	}
	return iigs_edit_control_do(call, managers, handle, IIGS_LINE_UPDATE, NULL) == 0;
}

static uint16_t record_call(struct iigs_invocation *call, struct iigs_edit *edit, uint8_t *record, unsigned function)
{
	struct iigs_edit_text *text = &edit->text;
	struct iigs_managers *managers = edit->managers;
	const uint32_t *a = call->arguments;
	uint32_t flags = iigs_read(record + TE_FLAGS, 4);
	if (text->wrap == ((flags & NO_WRAP) != 0)) {
		text->wrap = !text->wrap;
		text->line_count = 0;
		text->layout_valid = false;
	}
	uint32_t max = iigs_read(record + TE_MAX, 4);
	text->limit = max && max < IIGS_EDIT_MAX ? max : IIGS_EDIT_MAX;
	if (!sync_record(edit, record))
		return IIGS_MM_MEMORY;
	record = record_of(edit);
	if (!record)
		return EDIT_HANDLE;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	switch (function) {
	case 0x0b: case 0x1a: case 0x1b: {
		uint16_t error = replace_text(call, edit, a, function);
		record = record_of(edit);
		if (error || !record)
			return error ? error : EDIT_HANDLE;
		if (function == 0x0b && edit->control) {
			Rect bounds = iigs_unpack_rect(record + TE_BOUNDS);
			iigs_window_invalid(managers, edit->port, &bounds);
			return sync_record(edit, record) ? 0 : IIGS_MM_MEMORY;
		}
		show_caret(edit, record);
		return draw_edit(call, edit);
	}
	case 0x0c: return get_text(call, edit);
	case 0x0d: return get_info(call, edit);
	case 0x0e: return do_action(call, edit, IIGS_LINE_IDLE, NULL);
	case 0x0f:
		if (edit->control) {
			if (flags & NO_SELECTION)
				return 0;
			if (!iigs_control_make_target(call, managers, edit->port, edit->handle))
				return EDIT_HANDLE;
		}
		return do_action(call, edit, IIGS_LINE_ACTIVATE, NULL);
	case 0x10:
		if (edit->control && iigs_read(record + TE_MORE, 2) & CTL_IS_TARGET &&
			!iigs_control_make_target(call, managers, edit->port, 0))
			return EDIT_HANDLE;
		return do_action(call, edit, IIGS_LINE_DEACTIVATE, NULL);
	case 0x11: case 0x14: {
		uint8_t bytes[IIGS_EVENT_SIZE];
		struct iigs_event event;
		if (!a[0] || !iigs_guest_read(managers->memory, a[0], bytes, sizeof(bytes)))
			return EDIT_PARAMETER;
		iigs_event_unpack(bytes, &event);
		return do_action(call, edit, function == 0x11 ? IIGS_LINE_CLICK : IIGS_LINE_KEY, &event);
	}
	case 0x12: return draw_edit(call, edit);
	case 0x13: return paint_text(call, edit, record);
	case 0x16: return edit_action(call, edit, IIGS_LINE_CUT);
	case 0x17: return edit_action(call, edit, IIGS_LINE_COPY);
	case 0x18: return edit_action(call, edit, IIGS_LINE_PASTE);
	case 0x19: return edit_action(call, edit, IIGS_LINE_DELETE);
	case 0x1c: {
		if (!a[0] || !a[1] || !iigs_guest_range(managers->memory, a[0], 4, true) ||
			!iigs_guest_range(managers->memory, a[1], 4, true))
			return EDIT_PARAMETER;
		write_long(edit, a[0], iigs_edit_first(text));
		return write_long(edit, a[1], iigs_edit_last(text));
	}
	case 0x1d:
		if (a[0] > a[1])
			return EDIT_PARAMETER;
		if (!(flags & NO_SELECTION))
			iigs_edit_select(text, a[0], a[1]);
		show_caret(edit, record);
		return draw_edit(call, edit);
	case 0x1e: return get_selection_style(call, edit);
	case 0x1f: {
		uint8_t bytes[EDIT_STYLE_SIZE];
		if (a[0] & ~127u || (a[0] & 3) == 3)
			return EDIT_FLAGS;
		if (!a[1] || !iigs_guest_read(managers->memory, a[1], bytes, sizeof(bytes)))
			return EDIT_PARAMETER;
		if (!iigs_edit_change_style(text, (uint16_t)a[0], iigs_edit_decode_style(bytes), flags & SINGLE_STYLE))
			return IIGS_MM_MEMORY;
		if (a[0])
			record[TE_FLAG] |= DIRTY;
		return draw_edit(call, edit);
	}
	case 0x20: {
		int64_t x, y;
		if (!a[1] || !a[2] || !iigs_guest_range(managers->memory, a[1], 4, true) ||
			!iigs_guest_range(managers->memory, a[2], 4, true))
			return EDIT_PARAMETER;
		uint32_t at = a[0] > text->length && text->length ? text->length - 1 : a[0];
		iigs_edit_offset_point(text, at, &x, &y);
		write_long(edit, a[1], long_position(view.top + y - edit->scroll));
		return write_long(edit, a[2], long_position(view.left + x));
	}
	case 0x21: {
		int64_t x = (int64_t)(int32_t)a[1] - view.left, y = (int64_t)(int32_t)a[0] - view.top + edit->scroll;
		if (!text->length || y < 0)
			return 0;
		const struct iigs_edit_line *line = &text->lines[iigs_edit_line_y(text, y)];
		/* Chapter 49 specifies a character offset when the point lies outside the text. */
		if (y >= total_height(text))
			call->value = text->length - 1;
		else if (x > line->x + line->width && line->end > line->start)
			call->value = line->next > line->end ? line->end : line->end - 1;
		else
			call->value = iigs_edit_point_offset(text, x, y);
		return 0;
	}
	case 0x23: return ruler_call(call, edit, false);
	case 0x24: return ruler_call(call, edit, true);
	case 0x25: return scroll_edit(call, edit, record);
	case 0x27:
		if (a[0] && a[0] != 0xffff)
			return EDIT_FLAGS;
		call->value = iigs_read(record + TE_ERROR, 2);
		if (a[0] == 0xffff)
			iigs_write(record + TE_ERROR, 2, 0);
		return 0;
	case 0x28: return iigs_edit_compact(text) ? 0 : IIGS_MM_MEMORY;
	default: return EDIT_PARAMETER;
	}
}

static uint16_t life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	switch (call->report->number >> 8) {
	case 1: return 0; /* The embedder creates the empty manager before Tool Locator can call this. */
	case 2:
		if (managers->edits.started)
			return EDIT_ALREADY;
		if (!managers->fonts.started)
			return EDIT_NEEDS_TOOLS;
		if (!call->arguments[0])
			return IIGS_MM_ID;
		if (!iigs_guest_range(managers->memory, call->arguments[1], 256, true))
			return EDIT_PARAMETER;
		managers->edits.owner = (uint16_t)call->arguments[0];
		managers->edits.started = true;
		return 0;
	case 3:
		if (!managers->edits.started)
			return EDIT_STOPPED;
		/* fall through */
	case 5:
		for (struct iigs_edit *edit = managers->edits.list; edit; edit = edit->next)
			if (edit->busy)
				return EDIT_PARAMETER;
		iigs_edits_close(managers);
		return 0;
	default:
		call->value = managers->edits.started ? 0xffff : 0;
		return 0;
	}
}

static uint16_t edit_handler(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	unsigned function = call->report->number >> 8;
	if (!managers->edits.started)
		return EDIT_STOPPED;
	if (function == 9) {
		uint32_t address = call->arguments[0];
		if (!address || address >= IIGS_RAM_SIZE)
			return EDIT_PARAMETER;
		uint8_t header[0x1e];
		if (!iigs_guest_read(managers->memory, address, header, sizeof(header)))
			return EDIT_PARAMETER;
		if (!(iigs_read(header + 0x1a, 4) & NOT_CONTROL))
			return iigs_controls_new(call, managers, managers->qd->port, 0, address, &call->value);
		return iigs_edit_new(call, managers, managers->qd->port, address,
			IIGS_RAM_SIZE - address, &call->value);
	}
	uint32_t handle = call->arguments[call->report->call->parameter_count - 1];
	struct iigs_edit *edit;
	if (handle)
		edit = find_edit(managers, handle);
	else if (function == 0x0a || function == 0x28)
		return EDIT_HANDLE;
	else {
		edit = managers->edits.active;
		if (!edit || !edit->control || !record_of(edit))
			return 0;
	}
	if (!edit || edit->busy)
		return EDIT_HANDLE;
	if (function == 0x0a) {
		struct iigs_control *control = edit->control ? iigs_control_at(managers, handle) : NULL;
		if (control)
			iigs_control_dispose(call, managers, control);
		else
			iigs_edit_dispose(managers, handle);
		return 0;
	}
	edit->busy = true;
	uint16_t error = prepare_layout(call, edit);
	if (!error)
		error = record_call(call, edit, record_of(edit), function);
	finish_edit(edit, error);
	return error;
}

/* Toolbox Reference 3, chapters 28 and 49: adapt the CDEF stack to CallCtlDefProc's Pascal order. */
static uint16_t get_definition(struct iigs_invocation *call)
{
	static const uint8_t routine[] = {
		0xf4, 0, 0, 0xf4, 0, 0,                  /* PEA twice: result space */
		0xa3, 10, 0x48, 0xa3, 10, 0x48,        /* Handle, high word then low */
		0xa3, 20, 0x48,                        /* Message */
		0xa3, 20, 0x48, 0xa3, 20, 0x48,        /* Parameter, high word then low */
		0xa2, 0x10, 0x2c, 0x22, 0, 0, 0xe1,    /* LDX #$2C10; JSL $E10000 */
		0x68, 0x83, 16, 0x68, 0x83, 16,        /* Place the result in the caller's space */
		0xa3, 2, 0x83, 12, 0xa3, 1, 0x83, 11,  /* Move the return address up past the arguments */
		0x3b, 0x18, 0x69, 10, 0, 0x1b, 0x6b   /* TSC; CLC; ADC #10; TCS; RTL */
	};
	struct iigs_managers *managers = call->context;
	struct iigs_mm_block block;
	uint32_t handle = managers->edits.definition;
	if (!iigs_mm_info(managers->mm, handle, &block) || block.generation != managers->edits.definition_generation ||
		block.size < sizeof(routine)) {
		struct iigs_tools *tools = call->dispatch->tools;
		if (iigs_mm_info(managers->mm, handle, &block) && block.generation == managers->edits.definition_generation)
			iigs_mm_dispose(managers->mm, handle);
		managers->edits.definition = 0;
		if (!iigs_tools_own_id(tools, managers->mm))
			return IIGS_MM_MEMORY;
		uint16_t error = iigs_mm_allocate(managers->mm, sizeof(routine), tools->owner,
			IIGS_MM_FIXED | IIGS_MM_LOCKED | IIGS_MM_NO_CROSS | IIGS_MM_NO_SPECIAL, 0, &handle);
		if (error)
			return error;
		iigs_mm_info(managers->mm, handle, &block);
		managers->edits.definition = handle;
		managers->edits.definition_generation = block.generation;
	}
	if (!iigs_guest_write(managers->memory, block.address, routine, sizeof(routine)))
		return IIGS_MM_HANDLE;
	call->value = block.address;
	return 0;
}

static const iigs_handler calls[] = {
	[1] = life, [2] = life, [3] = life, [5] = life, [6] = life,
	[0x09] = edit_handler, [0x0a] = edit_handler, [0x0b] = edit_handler, [0x0c] = edit_handler, [0x0d] = edit_handler,
	[0x0e] = edit_handler, [0x0f] = edit_handler, [0x10] = edit_handler, [0x11] = edit_handler, [0x12] = edit_handler,
	[0x13] = edit_handler, [0x14] = edit_handler, [0x16] = edit_handler, [0x17] = edit_handler, [0x18] = edit_handler,
	[0x19] = edit_handler, [0x1a] = edit_handler, [0x1b] = edit_handler, [0x1c] = edit_handler, [0x1d] = edit_handler,
	[0x1e] = edit_handler, [0x1f] = edit_handler, [0x20] = edit_handler, [0x21] = edit_handler,
	[0x22] = get_definition, [0x23] = edit_handler, [0x24] = edit_handler, [0x25] = edit_handler, [0x27] = edit_handler, [0x28] = edit_handler,
};
const struct iigs_handler_table iigs_edit_handlers = IIGS_HANDLER_TABLE(calls);

void iigs_edit_set_parts(struct iigs_managers *managers, uint32_t handle, uint32_t bar, uint32_t grow)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	uint8_t *record = edit ? record_of(edit) : NULL;
	if (record) {
		iigs_write(record + TE_BAR, 4, bar);
		iigs_write(record + 0xae, 4, grow);
		sync_record(edit, record);
	}
}

bool iigs_edit_bar_action(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t handle, uint16_t part, uint16_t value)
{
	struct iigs_edit *edit = find_edit(managers, handle);
	uint8_t *record = edit ? record_of(edit) : NULL;
	if (!record || edit->busy)
		return false;
	if (iigs_read(record + TE_FLAGS, 4) & NO_SCROLL)
		return true;
	Rect view = iigs_unpack_rect(record + TE_VIEW);
	int64_t step = iigs_read(record + TE_STEP, 2), y = edit->scroll;
	if (part == PART_UP || part == PART_DOWN)
		y += part == PART_UP ? -step : step;
	else if (part == PART_PAGE_UP || part == PART_PAGE_DOWN)
		y += part == PART_PAGE_UP ? -(int64_t)view_height(view) : view_height(view);
	else if (part == PART_THUMB)
		y = (int64_t)value * step;
	edit->busy = true;
	uint16_t error = prepare_layout(call, edit);
	if (!error && !iigs_edit_layout(&edit->text))
		error = IIGS_MM_MEMORY;
	if (!error) {
		set_scroll(edit, view, y);
		error = draw_edit(call, edit);
	}
	finish_edit(edit, error);
	return !error;
}
