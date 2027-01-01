// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// List Manager ($1C), Toolbox Reference 1 chapter 11, Reference 3 chapters 28 and 35.
#include "iigs_lists.h"
#include "iigs_tools_internal.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum { LR_SIZE = 0x28, OLD_COUNT_MAX = 0x3fff, LR_COUNT = 8, LR_VIEW = 10, LR_TYPE = 12, LR_FIRST = 14, LR_CONTROL = 16,
	LR_DRAW = 20, LR_HEIGHT = 24, LR_STRIDE = 26, LR_MEMBERS = 28, LR_REFCON = 32, LR_BAR_COLOR = 36 };

struct members {
	struct iigs_list_binding binding;
	struct iigs_list_view view;
	uint32_t address, procedure;
	uint16_t type;
};

static uint16_t bind(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_list_binding *binding, unsigned kind,
	uint32_t reference)
{
	uint32_t handle = 0;
	if (kind == IIGS_BY_RESOURCE) {
		const struct iigs_tool_argument arguments[] = {{2, RESOURCE_LIST}, {4, reference}};
		uint16_t error = 0;
		if (!iigs_tool_run_filter(call, 0x0e1e, arguments, 2, 4, &handle, &error))
			return IIGS_MM_HANDLE;
		if (error)
			return error;
	} else if (kind == IIGS_BY_POINTER) {
		reference &= 0xffffff;
	}
	return iigs_list_bind(managers->mm, binding, kind, reference, handle) ? 0 : IIGS_MM_HANDLE;
}

static uint16_t span(struct iigs_managers *managers, struct members *members, unsigned count, unsigned stride, bool write)
{
	if (count > IIGS_LIST_MAX || stride < IIGS_LIST_MEMBER_MIN)
		return IIGS_MM_HANDLE;
	uint32_t bytes = count * stride;
	if (count && !iigs_list_bound(managers->memory, managers->mm, &members->binding, bytes, write, &members->address))
		return IIGS_MM_HANDLE;
	return iigs_list_span(&members->view, count ? managers->memory->ram + members->address : NULL, bytes, count, stride)
		? 0 : IIGS_MM_HANDLE;
}

static unsigned list_count(const uint8_t *record)
{
	return iigs_read(record + CTL_DATA + 2, 2);
}

static unsigned list_view(const uint8_t *record)
{
	return iigs_read(record + CTL_DATA, 2);
}

static unsigned list_first(const struct iigs_control *control, const uint8_t *record)
{
	/* Volume 3 reserves ctlValue. The original list record has its scroll value here. */
	return control->extended ? control->list->first : iigs_read(record + CTL_VALUE, 2);
}

static uint16_t load_members(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	struct members *members, bool write)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !control->list)
		return IIGS_MM_HANDLE;
	unsigned kind = iigs_control_more(control, record) & 3;
	uint32_t reference = iigs_read(record + LIST_REF, 4);
	if (kind == IIGS_BY_POINTER)
		reference &= 0xffffff;
	struct iigs_list_binding binding = control->list->members;
	if (binding.kind != kind || binding.reference != reference || (kind == IIGS_BY_RESOURCE && binding.handle)) {
		uint16_t error = bind(call, managers, &binding, kind, reference);
		if (error)
			return error;
		record = iigs_control_record(managers, control);
		if (!record || iigs_read(record + LIST_REF, 4) != reference || (iigs_control_more(control, record) & 3) != kind)
			return IIGS_MM_HANDLE;
		control->list->members = binding;
	}
	*members = (struct members){
		.binding = binding, .type = control->list->type, .procedure = iigs_read(record + LIST_DRAW, 4),
		.view = {.visible = list_view(record), .first = list_first(control, record), .single = (control->list->type & IIGS_LIST_SINGLE) != 0,
			.respect_inactive = (record[CTL_FLAG] & LIST_INACTIVE_FLAG) != 0},
	};
	uint16_t error = span(managers, members, list_count(record), iigs_read(record + LIST_STRIDE, 2), write);
	if (!error)
		iigs_list_set_first(&members->view, members->view.first);
	return error;
}

static bool current(struct iigs_managers *managers, const struct iigs_control *control, const struct members *members, bool write)
{
	unsigned bytes = members->view.count * members->view.stride;
	uint32_t address;
	if (control) {
		const uint8_t *record = iigs_control_record(managers, control);
		if (!record || list_count(record) != members->view.count || iigs_read(record + LIST_STRIDE, 2) != members->view.stride ||
			(iigs_control_more(control, record) & 3) != members->binding.kind ||
			(iigs_read(record + LIST_REF, 4) & (members->binding.kind == IIGS_BY_POINTER ? 0xffffffu : UINT32_MAX)) != members->binding.reference)
			return false;
	}
	return !bytes || (iigs_list_bound(managers->memory, managers->mm, &members->binding, bytes, write, &address) && address == members->address);
}

struct iigs_control *iigs_list_bar(struct iigs_managers *managers, const struct iigs_control *control)
{
	struct iigs_control *bar = control->list ? iigs_control_at(managers, control->list->bar) : NULL;
	return bar && bar->kind == IIGS_CONTROL_BAR && bar->list_owner == control->handle &&
		bar->generation == control->list->bar_generation ? bar : NULL;
}

static void scroll_to(struct iigs_managers *managers, struct iigs_control *control, unsigned first)
{
	uint8_t *record = iigs_control_record(managers, control);
	uint8_t *bar = iigs_control_record(managers, iigs_list_bar(managers, control));
	if (!record || !control->list)
		return;
	unsigned count = list_count(record), view = list_view(record);
	struct iigs_list_view bounds = {.count = count > IIGS_LIST_MAX ? IIGS_LIST_MAX : count, .visible = view};
	first = iigs_list_set_first(&bounds, first);
	control->list->first = (uint16_t)first;
	if (!control->extended)
		iigs_write(record + CTL_VALUE, 2, first);
	if (bar) {
		/* GUESS: park the thumb at the end if a program puts a partial last page at the top. */
		unsigned thumb = iigs_list_scroll(&bounds, (int)first);
		iigs_write(bar + CTL_VALUE, 2, thumb ? thumb - 1 : 0);
		iigs_write(bar + CTL_DATA, 2, view);
		iigs_write(bar + CTL_DATA + 2, 2, bounds.count);
		if (!view || bounds.count <= view || record[CTL_HILITE] == CTL_INACTIVE)
			bar[CTL_HILITE] = CTL_INACTIVE;
		else if (bar[CTL_HILITE] == CTL_INACTIVE)
			bar[CTL_HILITE] = 0;
		bar[CTL_FLAG] = (uint8_t)((bar[CTL_FLAG] & ~CTL_INVISIBLE) | (record[CTL_FLAG] & CTL_INVISIBLE));
	}
}

static short bar_width(const struct iigs_managers *managers)
{
	/* GUESS: use the same vertical scrollbar thickness as the other controls. */
	return managers->qd->master_scb & IIGS_SCB_640 ? 16 : 8;
}

static short coordinate(int value)
{
	return (short)(value < SHRT_MIN ? SHRT_MIN : value > SHRT_MAX ? SHRT_MAX : value);
}

static Rect bar_rect(const struct iigs_managers *managers, Rect rect)
{
	rect.left = coordinate((int)rect.right - 1);
	rect.right = coordinate((int)rect.left + bar_width(managers));
	return rect;
}

void iigs_list_resize(struct iigs_managers *managers, struct iigs_control *control)
{
	uint8_t *record = iigs_control_record(managers, control);
	if (!record || !control->list)
		return;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	unsigned height = iigs_read(record + LIST_HEIGHT, 2);
	if (!height)
		return;
	int inside = (int)rect.bottom - rect.top - 2;
	unsigned view = inside > 0 ? (unsigned)inside / height : 0;
	rect.bottom = coordinate((int)rect.top + (int)(view * height) + 2);
	iigs_pack_rect(record + CTL_RECT, &rect);
	iigs_write(record + CTL_DATA, 2, view);
	uint8_t *bar = iigs_control_record(managers, iigs_list_bar(managers, control));
	if (bar) {
		Rect adjusted = bar_rect(managers, rect);
		iigs_pack_rect(bar + CTL_RECT, &adjusted);
	}
	scroll_to(managers, control, list_first(control, record));
}

uint16_t iigs_list_template(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control_spec *spec,
	const uint8_t *bytes, uint32_t size, uint32_t *handle)
{
	unsigned length = iigs_list_template_size(bytes, size);
	if (!length)
		return IIGS_MM_HANDLE;
	struct iigs_list_spec list = {
		.count = (uint16_t)iigs_read(bytes + 0x1a, 2), .visible = (uint16_t)iigs_read(bytes + 0x1c, 2),
		.type = (uint16_t)iigs_read(bytes + 0x1e, 2), .first = (uint16_t)iigs_read(bytes + 0x20, 2),
		.draw = iigs_read(bytes + 0x22, 4), .height = (uint16_t)iigs_read(bytes + 0x26, 2),
		.stride = (uint16_t)iigs_read(bytes + 0x28, 2), .reference = iigs_read(bytes + 0x2a, 4),
	};
	spec->color = length == 0x32 ? iigs_read(bytes + 0x2e, 4) : 0;
	spec->list = &list;
	return iigs_control_new(call, managers, spec, handle);
}

uint16_t iigs_list_make(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	const struct iigs_list_spec *spec)
{
	struct members members = {0};
	uint8_t *record = iigs_control_record(managers, control);
	if (!record || spec->height < 10 || spec->stride < IIGS_LIST_MEMBER_MIN || spec->count > IIGS_LIST_MAX)
		return IIGS_MM_HANDLE;
	unsigned more = iigs_control_more(control, record);
	uint32_t color = iigs_read(record + CTL_COLOR, 4), address, size;
	uint16_t error;
	if (color && ((error = iigs_checked_reference(call, managers, more >> 2 & 3, RESOURCE_CTL_COLOR, color, &address, &size)) || size < 10))
		return error ? error : IIGS_MM_HANDLE;
	if (spec->bar_color && !iigs_guest_range(managers->memory, spec->bar_color, 16, false))
		return IIGS_MM_HANDLE;
	unsigned kind = more & 3;
	error = bind(call, managers, &members.binding, kind, spec->reference);
	if (error || (error = span(managers, &members, spec->count, spec->stride, false)))
		return error;
	record = iigs_control_record(managers, control);
	if (!record)
		return IIGS_MM_HANDLE;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	if (spec->type & IIGS_LIST_INSIDE)
		rect.right = coordinate((int)rect.right - bar_width(managers) + 1);
	int height = rect.bottom - rect.top;
	if (rect.right <= rect.left || height < 2)
		return 0x0411;
	/* GUESS: for inconsistent nonzero values, the explicit view count governs the bottom edge. */
	unsigned view = spec->visible ? spec->visible : (unsigned)(height - 2) / spec->height;
	if (SHRT_MAX - rect.top < 2 || view > (unsigned)(SHRT_MAX - rect.top - 2) / spec->height)
		return 0x0411;
	rect.bottom = (short)(rect.top + (int)(view * spec->height) + 2);
	control->list = calloc(1, sizeof(*control->list));
	if (!control->list)
		return IIGS_MM_MEMORY;
	control->list->type = spec->type & (IIGS_LIST_SINGLE | IIGS_LIST_C_STRING);
	control->list->members = members.binding;
	iigs_pack_rect(record + CTL_RECT, &rect);
	iigs_write(record + CTL_DATA, 2, view);
	iigs_write(record + CTL_DATA + 2, 2, spec->count);
	iigs_write(record + LIST_REF, 4, members.binding.reference);
	iigs_write(record + LIST_DRAW, 4, spec->draw);
	iigs_write(record + LIST_HEIGHT, 2, spec->height);
	iigs_write(record + LIST_STRIDE, 2, spec->stride);
	struct iigs_control_spec bar = {.window = control->window, .proc = 0x06000000, .rect = bar_rect(managers, rect),
		.color = spec->bar_color, .flag = (uint16_t)(record[CTL_FLAG] & CTL_INVISIBLE)};
	uint32_t handle;
	error = iigs_control_new(call, managers, &bar, &handle);
	struct iigs_control *child = iigs_control_at(managers, handle);
	record = iigs_control_record(managers, control);
	if (!error && (!child || !record))
		error = IIGS_MM_HANDLE;
	if (error)
		return error;
	child->list_owner = control->handle;
	control->list->bar = handle;
	control->list->bar_generation = child->generation;
	iigs_write(record + LIST_BAR, 4, handle);
	scroll_to(managers, control, spec->first);
	return 0;
}

static uint16_t bar_tone(unsigned value)
{
	return (uint16_t)((value & 15u) * 0x1111);
}

static void bar_arrow(struct iigs_draw *draw, Rect rect, unsigned color, bool down)
{
	if (EmptyRect(&rect))
		return;
	short center = (short)((rect.left + rect.right) / 2);
	int width = rect.right - rect.left, height = rect.bottom - rect.top;
	int radius = (width - 1) / 2;
	if (radius > (height - 1) / 2)
		radius = (height - 1) / 2;
	iigs_draw_word_pattern(draw, bar_tone(color));
	PenSize(1, 1);
	for (int line = 0; line < radius; ++line) {
		short y = (short)((rect.top + rect.bottom) / 2 + (down ? -line : line));
		MoveTo((short)(center - line), y);
		LineTo((short)(center + line), y);
	}
}

void iigs_list_draw_bar(struct iigs_managers *managers, const struct iigs_control *control)
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint8_t table[16];
	if (!record || !iigs_guest_read(managers->memory, iigs_read(record + CTL_COLOR, 4), table, sizeof(table)))
		return;
	/* Volume 1, figure 11-5: the interior and outline entries store colors in their high nibble. */
	uint16_t colors[8];
	for (unsigned i = 0; i < 8; ++i)
		colors[i] = (uint16_t)iigs_read(table + 2 * i, 2);
	Rect rect = iigs_unpack_rect(record + CTL_RECT), page = iigs_unpack_rect(record + CTL_PAGE),
		thumb = iigs_unpack_rect(record + CTL_THUMB);
	if (EmptyRect(&rect))
		return;
	unsigned hilite = record[CTL_HILITE];
	struct iigs_qd *qd = managers->qd;
	uint32_t port = qd->port;
	qd->port = control->window;
	struct iigs_draw draw;
	uint16_t error;
	if (iigs_draw_begin(qd, &draw, &error)) {
		iigs_keep_pixels(&draw, &rect);
		iigs_draw_word_pattern(&draw, bar_tone(colors[7] >> 4));
		PaintRect(&rect);
		if (hilite != CTL_INACTIVE) {
			Rect inside = rect;
			InsetRect(&inside, 1, 1);
			Rect up = inside, down = inside;
			up.bottom = page.top;
			down.top = page.bottom;
			/* The page region is defined by the Control Manager's two thumb extremes. */
			if (SectRect(&page, &inside, &page)) {
				uint16_t back = bar_tone(colors[6] >> 4), fore = bar_tone(colors[6]);
				iigs_draw_word_pattern(&draw, back);
				if (colors[6] & 0x100) {
					uint8_t pattern[IIGS_PATTERN_BYTES];
					for (unsigned i = 0; i < sizeof(pattern); i += 4) {
						iigs_write(pattern + i, 2, (back & 0xf0f0u) | (fore & 0x0f0fu));
						iigs_write(pattern + i + 2, 2, (fore & 0xf0f0u) | (back & 0x0f0fu));
					}
					iigs_set_pattern(draw.world->fill, pattern, draw.world->bits, false);
					PenPixPat(draw.world->fill);
				}
				PaintRect(&page);
			}
			iigs_draw_word_pattern(&draw, bar_tone(colors[3] >> 4));
			if (!EmptyRect(&up))
				PaintRect(&up);
			if (!EmptyRect(&down))
				PaintRect(&down);
			if (SectRect(&thumb, &inside, &thumb)) {
				iigs_draw_word_pattern(&draw, bar_tone(colors[4] >> 4));
				PaintRect(&thumb);
				iigs_draw_word_pattern(&draw, bar_tone(colors[0] >> 4));
				PenSize(1, 1);
				FrameRect(&thumb);
			}
			bar_arrow(&draw, up, hilite == PART_UP ? colors[2] >> 4 : colors[1], false);
			bar_arrow(&draw, down, hilite == PART_DOWN ? colors[2] >> 4 : colors[1], true);
		}
		iigs_draw_word_pattern(&draw, bar_tone(colors[0] >> 4));
		PenSize(1, 1);
		FrameRect(&rect);
		iigs_draw_end(&draw);
	}
	iigs_port_again(managers, port);
}

static uint16_t list_colors(struct iigs_invocation *call, struct iigs_managers *managers, const struct iigs_control *control, uint16_t colors[5])
{
	const uint8_t *record = iigs_control_record(managers, control);
	uint32_t address, size;
	if (!record)
		return IIGS_MM_HANDLE;
	uint32_t reference = iigs_read(record + CTL_COLOR, 4);
	if (!reference) {
		const uint16_t defaults[] = {0, 0, 0xffff, 0xffff, 0};
		memcpy(colors, defaults, sizeof(defaults));
		return 0;
	}
	uint16_t error = iigs_checked_reference(call, managers, iigs_control_more(control, record) >> 2 & 3, RESOURCE_CTL_COLOR,
		reference, &address, &size);
	if (error || size < 10)
		return error ? error : IIGS_MM_HANDLE;
	for (unsigned i = 0; i < 5; ++i)
		colors[i] = (uint16_t)iigs_read(managers->memory->ram + address + 2 * i, 2);
	return 0;
}

static uint16_t member_text(struct iigs_invocation *call, struct iigs_managers *managers, uint32_t reference, bool resource,
	bool c_string, uint8_t *bytes, unsigned *length)
{
	uint32_t address, size;
	*length = 0;
	if (!reference)
		return IIGS_MM_HANDLE;
	uint16_t error = iigs_checked_reference(call, managers, resource ? IIGS_BY_RESOURCE : IIGS_BY_POINTER, RESOURCE_PSTRING,
		reference, &address, &size);
	if (error)
		return error;
	const uint8_t *text = managers->memory->ram + address;
	if (resource || !c_string) {
		if (!size || text[0] >= size)
			return IIGS_MM_HANDLE;
		*length = text[0];
		memcpy(bytes, text + 1, *length);
	} else {
		/* Standard display uses a single line. Allow the full bank for sorting C strings. */
		const uint8_t *end = memchr(text, 0, size);
		if (!end)
			return IIGS_MM_HANDLE;
		*length = (unsigned)(end - text);
		memcpy(bytes, text, *length);
	}
	return 0;
}

static uint16_t paint_row(struct iigs_qd *qd, Rect rect, uint16_t back)
{
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return error;
	iigs_keep_pixels(&draw, &rect);
	iigs_draw_word_pattern(&draw, back);
	PaintRect(&rect);
	iigs_draw_end(&draw);
	return 0;
}

static uint16_t paint_frame(struct iigs_qd *qd, Rect rect, uint16_t color)
{
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return error;
	iigs_keep_pixels(&draw, &rect);
	iigs_draw_word_pattern(&draw, color);
	PenSize(1, 1);
	FrameRect(&rect);
	iigs_draw_end(&draw);
	return 0;
}

static uint16_t draw_label(struct iigs_qd *qd, const Rect *rect, uint8_t *text, unsigned length, bool dim)
{
	/* System 6.0.1, List Manager: compress to fit, then truncate on the right with an ellipsis. */
	unsigned count = length > 1024 ? 1024 : length;
	int limit = rect->right - rect->left;
	int16_t width;
	iigs_text_width(qd, text, count, &width);
	bool compressed = count != length || width < 0 || width > limit;
	uint8_t extra[4], minus_one[4] = {0, 0, 255, 255};
	uint32_t address = qd->port + PORT_CHAR_EXTRA;
	if (compressed && iigs_guest_read(qd->memory, address, extra, sizeof(extra)) &&
		iigs_guest_write(qd->memory, address, minus_one, sizeof(minus_one))) {
		iigs_text_width(qd, text, count, &width);
		if (count != length || width < 0 || width > limit) {
			static const uint8_t ellipsis = 0xc9;
			int16_t mark;
			iigs_text_width(qd, &ellipsis, 1, &mark);
			unsigned low = 0, high = count;
			while (low < high) {
				unsigned middle = low + (high - low + 1) / 2;
				iigs_text_width(qd, text, middle, &width);
				if (width >= 0 && width + mark <= limit)
					low = middle;
				else
					high = middle - 1;
			}
			text[low] = ellipsis;
			count = mark <= limit ? low + 1 : 0;
		}
		uint16_t error = iigs_text_draw_shaded(qd, text, count, rect, dim);
		iigs_guest_write(qd->memory, address, extra, sizeof(extra));
		return error;
	}
	return iigs_text_draw_shaded(qd, text, count, rect, dim);
}

static uint16_t paint_member(struct iigs_qd *qd, Rect rect, uint8_t flags, const uint16_t colors[5], uint8_t *text, unsigned length)
{
	bool dim = (flags & (IIGS_LIST_INACTIVE | IIGS_LIST_DISABLED)) != 0;
	bool selected = !dim && (flags & IIGS_LIST_SELECTED);
	uint16_t fore = colors[selected ? 2 : 1], back = colors[selected ? 4 : 3];
	uint16_t error = paint_row(qd, rect, back);
	if (error)
		return error;
	/* Volume 3 chapter 35: 640-mode text can use all 16 colors. Use the complete color word.
	 * GUESS: dim the glyphs with a checkerboard of the text and row colors.
	 */
	iigs_port_word(qd, PORT_FONT_FLAGS, 4);
	iigs_port_word(qd, PORT_TEXT_MODE, 4);
	iigs_port_word(qd, PORT_FORE, fore);
	iigs_port_word(qd, PORT_BACK, back);
	int16_t info[4] = {0};
	iigs_text_info(qd, info);
	/* GUESS: center the baseline in taller rows and use the same inset in both modes. */
	rect.left = coordinate((int)rect.left + 9);
	rect.right = coordinate((int)rect.right - 9);
	if (EmptyRect(&rect))
		return 0;
	iigs_port_word(qd, PORT_PEN + 2, (uint16_t)rect.left);
	iigs_port_word(qd, PORT_PEN, (uint16_t)coordinate((rect.top + rect.bottom + info[0] - info[1]) / 2));
	return draw_label(qd, &rect, text, length, dim);
}

static bool block_live(struct iigs_managers *managers, uint32_t handle, uint64_t generation, struct iigs_mm_block *block)
{
	return iigs_mm_info(managers->mm, handle, block) && block->generation == generation;
}

static void unlock(struct iigs_managers *managers, const struct iigs_list_binding *binding, bool locked_here)
{
	struct iigs_mm_block block;
	uint32_t answer;
	if (locked_here && block_live(managers, binding->handle, binding->generation, &block))
		iigs_mm_call(managers->mm, 0x22, 0, &binding->handle, &answer); /* HUnlock */
}

static uint16_t lock(struct iigs_managers *managers, const struct iigs_list_binding *binding, bool *locked_here)
{
	struct iigs_mm_block block;
	uint32_t answer;
	*locked_here = false;
	if (!binding->handle)
		return 0;
	if (!block_live(managers, binding->handle, binding->generation, &block))
		return IIGS_MM_HANDLE;
	if (block.attrs & IIGS_MM_LOCKED)
		return 0;
	uint16_t error = iigs_mm_call(managers->mm, 0x20, 0, &binding->handle, &answer); /* HLock */
	*locked_here = !error;
	return error;
}

static uint16_t draw_custom(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	const struct members *members, unsigned member, Rect rect, uint32_t scratch)
{
	uint8_t stack[12];
	bool locked_here;
	uint16_t error = lock(managers, &members->binding, &locked_here);
	if (error)
		return error;
	uint32_t port = managers->qd->port;
	iigs_write(stack, 4, control->handle);
	iigs_write(stack + 4, 4, members->address + (member - 1) * members->view.stride);
	iigs_write(stack + 8, 4, scratch);
	/* See Technical Note 74 for the RTL stack frame of the member drawer. */
	if (!iigs_put_rect(managers->memory, scratch, &rect) ||
		!iigs_guest_run_filter(call, members->procedure & 0xffffff, stack, sizeof(stack), NULL))
		error = IIGS_MM_HANDLE;
	iigs_port_again(managers, port);
	unlock(managers, &members->binding, locked_here);
	return error;
}

uint16_t iigs_list_draw(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, unsigned member,
	bool in_window)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !control->list || control->list->drawing || control->list->sorting)
		return IIGS_MM_HANDLE;
	if (!iigs_control_visible(record))
		return 0;
	struct iigs_window_place place;
	if (in_window && (!iigs_window_place(managers, control->window, &place) || !place.shown))
		return 0;
	control->list->drawing = true;
	uint32_t old_port = managers->qd->port;
	uint16_t colors[5], error = list_colors(call, managers, control, colors);
	struct members members;
	if (!error)
		error = load_members(call, managers, control, &members, false);
	iigs_port_again(managers, old_port);
	if (error) {
		control->list->drawing = false;
		return error;
	}
	record = iigs_control_record(managers, control);
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	unsigned height = iigs_read(record + LIST_HEIGHT, 2);
	if (!height || (member && member > members.view.count)) {
		control->list->drawing = false;
		return IIGS_MM_HANDLE;
	}
	struct iigs_look before;
	bool restore = in_window && iigs_look_plain(managers, control, &before);
	if (in_window)
		managers->qd->port = control->window;
	struct iigs_qd *qd = managers->qd;
	Rect clip = {0};
	if (!iigs_get_rect(managers->memory, qd->port + PORT_BOUNDS, &clip))
		error = 0x0411;
	uint32_t scratch = 0;
	struct iigs_mm_block scratch_block = {0}, block;
	uint8_t *text = NULL;
	if (!error && members.procedure) {
		error = iigs_mm_allocate(managers->mm, 8, qd->owner, IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, &scratch);
		if (!error && !iigs_mm_info(managers->mm, scratch, &scratch_block))
			error = IIGS_MM_HANDLE;
		if (!error)
			error = span(managers, &members, members.view.count, members.view.stride, false);
	} else if (!error && members.view.count) {
		text = malloc(0x10000);
		if (!text)
			error = IIGS_MM_MEMORY;
	}
	if (!error && !member) {
		scroll_to(managers, control, members.view.first);
		error = paint_frame(qd, rect, colors[0]);
	}
	int start = rect.top + 1, end = rect.bottom - 1;
	unsigned first_row = clip.top > start ? (unsigned)(clip.top - start) / height : 0;
	for (unsigned row = first_row; !error && row < members.view.visible && call->dispatch->result.stop == IIGS_DISPATCH_NONE; ++row) {
		int top = start + (int)(row * height);
		if (top >= end || top >= clip.bottom)
			break;
		unsigned item = iigs_list_row(&members.view, row);
		if (member && item != member)
			continue;
		Rect cell = {coordinate(top), coordinate(rect.left + 1), coordinate(top + (int)height), coordinate(rect.right - 1)};
		if (cell.bottom > end)
			cell.bottom = (short)end;
		if (!current(managers, control, &members, false)) {
			error = IIGS_MM_HANDLE;
			break;
		}
		uint8_t *entry = iigs_list_member(&members.view, item);
		if (!entry)
			error = paint_row(qd, cell, colors[3]);
		else if (members.procedure) {
			if (!block_live(managers, scratch, scratch_block.generation, &block) || block.size < 8)
				error = IIGS_MM_HANDLE;
			else
				error = draw_custom(call, managers, control, &members, item, cell, block.address);
		} else {
			uint8_t flags = entry[4];
			if (!members.view.respect_inactive)
				flags &= (uint8_t)~IIGS_LIST_INACTIVE;
			unsigned length;
			uint32_t port = qd->port;
			error = member_text(call, managers, iigs_read(entry, 4), members.binding.kind == IIGS_BY_RESOURCE,
				(members.type & IIGS_LIST_C_STRING) != 0, text, &length);
			iigs_port_again(managers, port);
			if (!error)
				error = current(managers, control, &members, false) ?
					paint_member(qd, cell, flags, colors, text, length) : IIGS_MM_HANDLE;
		}
	}
	free(text);
	if (scratch && block_live(managers, scratch, scratch_block.generation, &block))
		iigs_mm_dispose(managers->mm, scratch);
	if (in_window)
		iigs_port_again(managers, old_port);
	if (restore)
		iigs_look_again(managers, control->window, &before);
	control->list->drawing = false;
	struct iigs_control *bar = iigs_list_bar(managers, control);
	if (!error && !member && bar)
		iigs_control_draw(call, managers, bar, 0);
	return error;
}

struct sort_list {
	struct iigs_invocation *call;
	struct iigs_managers *managers;
	struct iigs_control *control;
	struct members *members;
	uint32_t compare;
	uint8_t *strings;
	uint16_t error;
};

static bool sort_current(void *context)
{
	struct sort_list *sort = context;
	if (!current(sort->managers, sort->control, sort->members, true))
		sort->error = IIGS_MM_HANDLE;
	return !sort->error;
}

static bool compare_guest(struct sort_list *sort, unsigned a, unsigned b, bool *carry)
{
	uint8_t stack[8];
	const struct members *members = sort->members;
	iigs_write(stack, 4, members->address + (a - 1) * members->view.stride);
	iigs_write(stack + 4, 4, members->address + (b - 1) * members->view.stride);
	if (!iigs_guest_run_carry(sort->call, sort->compare & 0xffffff, stack, sizeof(stack), carry)) {
		sort->error = IIGS_MM_HANDLE;
		return false;
	}
	return sort_current(sort);
}

static bool compare_members(void *context, unsigned a, unsigned b, int *order)
{
	struct sort_list *sort = context;
	const struct members *members = sort->members;
	if (sort->compare > 1) {
		bool ab, ba;
		if (!compare_guest(sort, a, b, &ab))
			return false;
		if (!ab) {
			*order = -1;
			return true;
		}
		/* The routine reports greater-or-equal in carry. Ask both ways to preserve equal items. */
		if (!compare_guest(sort, b, a, &ba))
			return false;
		*order = ba ? 0 : 1;
		return true;
	}
	uint32_t references[] = {iigs_read(iigs_list_member(&members->view, a), 4), iigs_read(iigs_list_member(&members->view, b), 4)};
	unsigned lengths[2];
	for (unsigned i = 0; i < 2; ++i) {
		sort->error = member_text(sort->call, sort->managers, references[i], members->binding.kind == IIGS_BY_RESOURCE,
			(members->type & IIGS_LIST_C_STRING) != 0, sort->strings + i * 0x10000, &lengths[i]);
		if (!sort_current(sort))
			return false;
	}
	unsigned common = lengths[0] < lengths[1] ? lengths[0] : lengths[1];
	const uint8_t *left = sort->strings, *right = sort->strings + 0x10000;
	/* Programmer's Reference for System 6.0.1, List Manager: comparison selector 1 uppercases ASCII letters. */
	if (sort->compare == 1) {
		for (unsigned i = 0; i < common; ++i) {
			unsigned l = left[i], r = right[i];
			l = l >= 'a' && l <= 'z' ? l - ('a' - 'A') : l;
			r = r >= 'a' && r <= 'z' ? r - ('a' - 'A') : r;
			if (l != r) {
				*order = l < r ? -1 : 1;
				return true;
			}
		}
		*order = 0;
	} else {
		*order = memcmp(left, right, common);
	}
	if (!*order)
		*order = (int)lengths[0] - (int)lengths[1];
	return true;
}

static uint16_t sort_members(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	struct members *members, uint32_t compare)
{
	if (members->view.count < 2)
		return 0;
	struct sort_list sort = {.call = call, .managers = managers, .control = control, .members = members, .compare = compare};
	if (compare <= 1) {
		sort.strings = malloc(2 * 0x10000);
		if (!sort.strings)
			return IIGS_MM_MEMORY;
	}
	bool locked_here;
	uint16_t error = lock(managers, &members->binding, &locked_here);
	if (!error && !iigs_list_sort(&members->view, compare_members, sort_current, &sort))
		error = sort.error ? sort.error : IIGS_MM_MEMORY;
	unlock(managers, &members->binding, locked_here);
	free(sort.strings);
	return error;
}

static unsigned member_number(const struct members *members, uint32_t pointer)
{
	if (!pointer)
		return 0;
	pointer &= 0xffffff;
	if (pointer < members->address || (pointer - members->address) % members->view.stride)
		return 0;
	unsigned member = (pointer - members->address) / members->view.stride + 1;
	return member <= members->view.count ? member : 0;
}

static struct iigs_list_spec legacy_spec(const uint8_t *record)
{
	return (struct iigs_list_spec){
		.count = (uint16_t)iigs_read(record + LR_COUNT, 2), .visible = (uint16_t)iigs_read(record + LR_VIEW, 2),
		.type = (uint16_t)iigs_read(record + LR_TYPE, 2), .first = (uint16_t)iigs_read(record + LR_FIRST, 2),
		.draw = iigs_read(record + LR_DRAW, 4), .height = (uint16_t)iigs_read(record + LR_HEIGHT, 2),
		.stride = (uint16_t)iigs_read(record + LR_STRIDE, 2), .reference = iigs_read(record + LR_MEMBERS, 4),
		.bar_color = iigs_read(record + LR_BAR_COLOR, 4)
	};
}

static uint16_t create_list(struct iigs_invocation *call, struct iigs_managers *managers)
{
	if (!managers->controls.started)
		return CTL_NOT_STARTED;
	uint8_t record[LR_SIZE];
	struct iigs_list_binding input;
	uint32_t address;
	if (!iigs_list_bind(managers->mm, &input, IIGS_BY_POINTER, call->arguments[1], 0) ||
		!iigs_list_bound(managers->memory, managers->mm, &input, sizeof(record), true, &address) ||
		!iigs_guest_read(managers->memory, address, record, sizeof(record)))
		return iigs_bad_pointer(call);
	struct iigs_list_spec list = legacy_spec(record);
	if (list.count > OLD_COUNT_MAX)
		return IIGS_MM_HANDLE;
	uint32_t proc, handle;
	uint16_t error = iigs_control_definition(call, &managers->lists.definition, &managers->lists.generation, &proc);
	if (error)
		return error;
	struct iigs_control_spec spec = {.window = call->arguments[0], .rect = iigs_unpack_rect(record), .proc = proc,
		.refcon = iigs_read(record + LR_REFCON, 4), .list = &list};
	error = iigs_control_new(call, managers, &spec, &handle);
	if (error || !handle)
		return error ? error : IIGS_MM_HANDLE;
	struct iigs_control *control = iigs_control_at(managers, handle);
	const uint8_t *created = iigs_control_record(managers, control);
	if (!created)
		return IIGS_MM_HANDLE;
	memcpy(record, created + CTL_RECT, 8);
	iigs_write(record + LR_VIEW, 2, list_view(created));
	iigs_write(record + LR_TYPE, 2, list.type & ~((unsigned)IIGS_LIST_INSIDE));
	iigs_write(record + LR_CONTROL, 4, handle);
	if (!iigs_list_bound(managers->memory, managers->mm, &input, sizeof(record), true, &address) ||
		!iigs_guest_write(managers->memory, address, record, sizeof(record))) {
		iigs_control_dispose(call, managers, control);
		return iigs_bad_pointer(call);
	}
	call->value = handle;
	return 0;
}

static uint16_t new_list(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control,
	const uint8_t *legacy)
{
	const uint8_t *record = iigs_control_record(managers, control);
	unsigned kind = iigs_control_more(control, record) & 3;
	const uint32_t *args = call->arguments;
	uint32_t reference = legacy ? iigs_read(legacy + LR_MEMBERS, 4) : args[2];
	unsigned desc = legacy ? IIGS_BY_POINTER : (uint16_t)args[3];
	unsigned count = legacy ? iigs_read(legacy + LR_COUNT, 2) : (uint16_t)args[4];
	unsigned first = legacy ? iigs_read(legacy + LR_FIRST, 2) : (uint16_t)args[1];
	uint32_t draw = legacy ? iigs_read(record + LIST_DRAW, 4) : args[0];
	unsigned stride = iigs_read(record + LIST_STRIDE, 2);
	uint32_t before = iigs_read(record + LIST_REF, 4);
	struct members members = {0};
	if (!legacy && ((reference == UINT32_MAX) != (desc == UINT16_MAX)))
		return IIGS_MM_HANDLE;
	if (desc == UINT16_MAX) {
		desc = kind;
		reference = before;
	}
	if ((!control->extended && desc != IIGS_BY_POINTER) || desc > IIGS_BY_RESOURCE)
		return IIGS_MM_HANDLE;
	if (!legacy && count == UINT16_MAX)
		count = list_count(record);
	if (!legacy && first == UINT16_MAX)
		first = list_first(control, record);
	if (legacy && count > OLD_COUNT_MAX)
		return IIGS_MM_HANDLE;
	bool unchanged = desc == kind && reference == before && control->list->members.reference == before &&
		control->list->members.kind == kind && kind != IIGS_BY_RESOURCE;
	uint16_t error = 0;
	if (unchanged)
		members.binding = control->list->members;
	else
		error = bind(call, managers, &members.binding, desc, reference);
	unsigned member = 0;
	if (!error)
		error = span(managers, &members, count, stride, legacy && args[0]);
	if (!error && legacy && args[0] && !(member = member_number(&members, args[0])))
		error = IIGS_MM_HANDLE;
	uint8_t *updated = iigs_control_record(managers, control);
	if (error || !updated)
		return error ? error : IIGS_MM_HANDLE;
	iigs_write(updated + LIST_REF, 4, members.binding.reference);
	iigs_write(updated + LIST_DRAW, 4, draw);
	iigs_write(updated + CTL_DATA + 2, 2, count);
	if (control->extended)
		iigs_write(updated + CTL_MORE, 2, (iigs_control_more(control, updated) & ~3u) | desc);
	control->list->members = members.binding;
	members.view.visible = list_view(updated);
	members.view.respect_inactive = (updated[CTL_FLAG] & LIST_INACTIVE_FLAG) != 0;
	iigs_list_set_first(&members.view, first);
	if (member && iigs_list_choose(&members.view, member, IIGS_LIST_REPLACE))
		iigs_list_reveal(&members.view, member);
	scroll_to(managers, control, members.view.first);
	return iigs_list_draw(call, managers, control, 0, false);
}

static uint16_t member_call(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_windows_enter(call);
	unsigned function = call->report->number >> 8;
	if (!managers->lists.started)
		return CTL_NOT_STARTED;
	if (function == 9)
		return create_list(call, managers);
	bool old = function <= 0x10;
	uint32_t last = call->arguments[call->report->call->parameter_count - 1];
	uint8_t legacy[LR_SIZE] = {0};
	if (old && !iigs_guest_read(managers->memory, last, legacy, sizeof(legacy)))
		return iigs_bad_pointer(call);
	struct iigs_control *control = iigs_control_at(managers, old ? iigs_read(legacy + LR_CONTROL, 4) : last);
	if (control && (control->kind != IIGS_CONTROL_LIST || !iigs_control_record(managers, control) || !control->list))
		return IIGS_MM_HANDLE;
	if (control && (control->list->drawing || control->list->sorting))
		return IIGS_MM_HANDLE;
	if (function == 0x10 || function == 0x16)
		return control ? new_list(call, managers, control, old ? legacy : NULL) : IIGS_MM_HANDLE;
	bool sort = function == 0x0a || function == 0x15;
	bool reset = function == 0x0f || function == 0x13;
	bool next = function == 0x0b || function == 0x12;
	bool select = function == 0x0d || function == 0x14;
	bool write = sort || reset || select;
	struct members members = {0};
	uint16_t error;
	if (control) {
		error = load_members(call, managers, control, &members, write);
	} else if (old && !iigs_read(legacy + LR_CONTROL, 4) && (sort || reset || next)) {
		struct iigs_list_spec spec = legacy_spec(legacy);
		if (spec.count > OLD_COUNT_MAX)
			return IIGS_MM_HANDLE;
		members.type = spec.type;
		error = bind(call, managers, &members.binding, IIGS_BY_POINTER, spec.reference);
		if (!error)
			error = span(managers, &members, spec.count, spec.stride, write);
	} else {
		return IIGS_MM_HANDLE;
	}
	if (error)
		return error;
	if (sort) {
		if (control)
			control->list->sorting = true;
		error = sort_members(call, managers, control, &members, call->arguments[0]);
		if (control)
			control->list->sorting = false;
		return error;
	}
	unsigned member = reset ? 0 : old ? member_number(&members, call->arguments[0]) : (uint16_t)call->arguments[0];
	if (!reset && call->arguments[0] && (!member || member > members.view.count))
		return IIGS_MM_HANDLE;
	if (reset || next) {
		member = reset ? iigs_list_reset(&members.view) : iigs_list_next(&members.view, member);
		call->value = old && member ? members.address + (member - 1) * members.view.stride : member;
		return 0;
	}
	if (select) {
		if (!member)
			return IIGS_MM_HANDLE;
		if (!iigs_list_choose(&members.view, member, IIGS_LIST_REPLACE))
			return 0; /* The inactive member cannot be selected. */
		iigs_list_set_first(&members.view, member);
		scroll_to(managers, control, members.view.first);
		member = 0;
	}
	return iigs_list_draw(call, managers, control, member, false);
}

bool iigs_list_hit(struct iigs_managers *managers, struct iigs_control *control, Point point)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record)
		return false;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	InsetRect(&rect, 1, 1);
	return PtInRect(point, &rect);
}

enum iigs_list_mode iigs_list_click_mode(const struct iigs_control *control, uint16_t modifiers)
{
	struct iigs_list_view view = {.single = (control->list->type & IIGS_LIST_SINGLE) != 0};
	return iigs_list_mode(&view, (modifiers & shiftKey) != 0, (modifiers & cmdKey) != 0);
}

bool iigs_list_click(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, Point where,
	enum iigs_list_mode mode, bool drag, unsigned *previous)
{
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !control->list || control->list->drawing || control->list->sorting)
		return false;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	InsetRect(&rect, 1, 1);
	unsigned height = iigs_read(record + LIST_HEIGHT, 2);
	if (!height || !list_view(record) || (!drag && !PtInRect(where, &rect)))
		return false;
	struct members members;
	if (load_members(call, managers, control, &members, true))
		return false;
	unsigned first = members.view.first, old = *previous;
	if (drag && where.v < rect.top) {
		iigs_list_set_first(&members.view, first > 1 ? first - 1 : 1);
		where.v = rect.top;
	} else if (drag && where.v >= rect.bottom) {
		if (iigs_list_scroll(&members.view, (int)first + 1) < first)
			iigs_list_set_first(&members.view, first);
		where.v = (short)(rect.bottom - 1);
	}
	unsigned member = iigs_list_row(&members.view, (unsigned)(where.v - rect.top) / height);
	bool selected = false;
	if (member && member != old) {
		if (drag && old && mode == IIGS_LIST_ADD) {
			unsigned first_crossed = old < member ? old + 1 : member, last_crossed = old < member ? member : old - 1;
			for (unsigned i = first_crossed; i <= last_crossed; ++i)
				selected |= iigs_list_choose(&members.view, i, mode);
		} else {
			selected = iigs_list_choose(&members.view, member, mode);
		}
	}
	if (selected)
		*previous = member;
	if (members.view.first != first)
		scroll_to(managers, control, members.view.first);
	if ((selected || members.view.first != first) && iigs_list_draw(call, managers, control, 0, true))
		return false;
	return true;
}

bool iigs_list_key(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control, const struct iigs_event *event)
{
	unsigned key = event->message & 0xff;
	if ((key != 0x08 && key != 0x0a && key != 0x0b && key != 0x15) || !control->list || control->list->drawing || control->list->sorting)
		return false;
	struct members members;
	if (load_members(call, managers, control, &members, true))
		return false;
	int direction = key == 8 || key == 11 ? -1 : 1;
	if (iigs_list_arrow(&members.view, direction, iigs_list_click_mode(control, event->modifiers))) {
		scroll_to(managers, control, members.view.first);
		return !iigs_list_draw(call, managers, control, 0, true);
	}
	return false;
}

bool iigs_list_bar_action(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *bar, uint16_t part, uint16_t value)
{
	struct iigs_control *control = iigs_control_at(managers, bar->list_owner);
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || control->kind != IIGS_CONTROL_LIST || iigs_list_bar(managers, control) != bar)
		return false;
	uint8_t *child = iigs_control_record(managers, bar);
	if (child && child[CTL_HILITE] != CTL_INACTIVE)
		child[CTL_HILITE] = (uint8_t)(bar->tracking ? part : 0);
	int first = (int)list_first(control, record), page = (int)list_view(record);
	switch (part) {
	case PART_UP: --first; break;
	case PART_DOWN: ++first; break;
	case PART_PAGE_UP: first -= page; break;
	case PART_PAGE_DOWN: first += page; break;
	case PART_THUMB: first = value + 1; break;
	default: return true;
	}
	struct iigs_list_view bounds = {.count = list_count(record), .visible = (unsigned)page};
	if (part == PART_UP || part == PART_PAGE_UP)
		iigs_list_set_first(&bounds, first > 0 ? (unsigned)first : 1);
	else
		iigs_list_scroll(&bounds, first);
	scroll_to(managers, control, bounds.first);
	return !iigs_list_draw(call, managers, control, 0, true);
}

uint32_t iigs_list_definition(struct iigs_managers *managers)
{
	struct iigs_mm_block block;
	return block_live(managers, managers->lists.definition, managers->lists.generation, &block) ? block.address : 0;
}

void iigs_lists_close(struct iigs_managers *managers)
{
	if (iigs_list_definition(managers))
		iigs_mm_dispose(managers->mm, managers->lists.definition);
	memset(&managers->lists, 0, sizeof(managers->lists));
}

static uint16_t list_life(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	switch (call->report->number >> 8) {
	case 2: managers->lists.started = true; break;
	case 3:
	case 5:
		iigs_lists_close(managers);
		for (struct iigs_control *control = managers->controls.list; control; control = control->next)
			if (!control->dead && control->kind == IIGS_CONTROL_LIST)
				iigs_control_dispose(call, managers, control);
		break;
	case 6: call->value = managers->lists.started ? 0xffff : 0; break;
	/* ListBootInit has no work: the manager starts with zeroed storage. */
	}
	return 0;
}

static uint16_t get_definition(struct iigs_invocation *call)
{
	struct iigs_managers *managers = iigs_managers_enter(call);
	uint32_t address;
	uint16_t error = iigs_control_definition(call, &managers->lists.definition, &managers->lists.generation, &address);
	call->value = address;
	return error;
}

static const iigs_handler calls[] = {
	[1] = list_life, [2] = list_life, [3] = list_life, [5] = list_life, [6] = list_life,
	[0x09] = member_call, [0x0a] = member_call, [0x0b] = member_call, [0x0c] = member_call, [0x0d] = member_call,
	[0x0e] = get_definition, [0x0f] = member_call, [0x10] = member_call, [0x11] = member_call, [0x12] = member_call,
	[0x13] = member_call, [0x14] = member_call, [0x15] = member_call, [0x16] = member_call,
};
const struct iigs_handler_table iigs_list_handlers = IIGS_HANDLER_TABLE(calls);
