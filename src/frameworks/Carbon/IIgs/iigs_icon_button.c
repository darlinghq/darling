// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Icon buttons, Toolbox Reference 3 chapter 28 and appendix E.
#include "iigs_lists.h"

#include <limits.h>
#include <string.h>

uint16_t iigs_icon_template(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control_spec *spec,
	const uint8_t *bytes, uint32_t size, uint32_t *handle)
{
	unsigned length = iigs_icon_template_size(bytes, size);
	if (!length)
		return IIGS_MM_HANDLE;
	spec->icon = iigs_read(bytes + 0x1a, 4);
	if (length >= 0x22)
		spec->title = iigs_read(bytes + 0x1e, 4);
	if (length >= 0x26)
		spec->color = iigs_read(bytes + 0x22, 4);
	if (length >= 0x28)
		spec->icon_mode = (uint16_t)iigs_read(bytes + 0x26, 2);
	if (length == 0x2e)
		memcpy(spec->keys, bytes + 0x28, sizeof(spec->keys));
	uint32_t address, available;
	unsigned width, height;
	uint16_t error = iigs_checked_reference(call, managers, spec->more >> 4 & 3, RESOURCE_ICON, spec->icon, &address, &available);
	if (error || (error = iigs_icon_size(managers->memory, address, available, &width, &height)))
		return error;
	if (spec->title) {
		error = iigs_checked_reference(call, managers, spec->more & 3, RESOURCE_PSTRING, spec->title, &address, &available);
		if (error || !available || managers->memory->ram[address] >= available)
			return error ? error : IIGS_MM_HANDLE;
	}
	if (spec->color) {
		error = iigs_checked_reference(call, managers, spec->more >> 2 & 3, RESOURCE_CTL_COLOR, spec->color, &address, &available);
		if (error || available < 10)
			return error ? error : IIGS_MM_HANDLE;
	}
	return iigs_control_new(call, managers, spec, handle);
}

static uint16_t solid(unsigned color)
{
	return (uint16_t)((color & 15) * 0x1111);
}

static short coord(int value)
{
	return (short)(value < SHRT_MIN ? SHRT_MIN : value > SHRT_MAX ? SHRT_MAX : value);
}

static bool draw_button(struct iigs_qd *qd, Rect rect, unsigned flags, uint16_t outline, uint16_t fill)
{
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return false;
	iigs_keep_pixels(&draw, &rect);
	unsigned type = flags & 3;
	/* GUESS: the amount of the inset and corner radius are unstated. Scale the radius for 640-mode pixels. */
	short across = draw.world->bits == 2 ? 2 : 1;
	short corner = (short)(8 * across);
	Rect inner = rect;
	InsetRect(&inner, across, 1);
	if ((flags & 4) || type >= 2) {
		iigs_draw_word_pattern(&draw, fill);
		PaintRect(&rect);
	}
	if (!(flags & 4) && !EmptyRect(&inner)) {
		iigs_draw_word_pattern(&draw, outline);
		PenSize(across, 1);
		if (type == 3) {
			Rect shadow = inner;
			OffsetRect(&shadow, across, 1);
			PaintRect(&shadow);
		}
		iigs_draw_word_pattern(&draw, fill);
		if (type < 2)
			PaintRoundRect(&inner, corner, 8);
		else
			PaintRect(&inner);
		iigs_draw_word_pattern(&draw, outline);
		if (type < 2) {
			if (type == 1)
				PenSize((short)(2 * across), 2);
			FrameRoundRect(&inner, corner, 8);
		} else {
			FrameRect(&inner);
		}
	}
	iigs_draw_end(&draw);
	return true;
}

bool iigs_icon_draw(struct iigs_invocation *call, struct iigs_managers *managers, struct iigs_control *control)
{
	struct iigs_window_place place;
	const uint8_t *record = iigs_control_record(managers, control);
	if (!record || !iigs_window_place(managers, control->window, &place) || !place.shown)
		return true;
	uint8_t title[256] = {0};
	uint16_t colors[5] = {0, 0x00f0, 0, 0x00f0, 0x000f};
	unsigned more = iigs_control_more(control, record);
	uint32_t ref = iigs_read(record + CTL_DATA, 4), color = iigs_read(record + CTL_COLOR, 4);
	uint32_t address, size;
	if (ref) {
		if (iigs_checked_reference(call, managers, more & 3, RESOURCE_PSTRING, ref, &address, &size) ||
			!size || managers->memory->ram[address] >= size)
			return false;
		memcpy(title, managers->memory->ram + address, 1u + managers->memory->ram[address]);
	}
	if (color) {
		if (iigs_checked_reference(call, managers, more >> 2 & 3, RESOURCE_CTL_COLOR, color, &address, &size) || size < 10)
			return false;
		for (unsigned i = 0; i < 5; ++i)
			colors[i] = (uint16_t)iigs_read(managers->memory->ram + address + 2 * i, 2);
	}
	record = iigs_control_record(managers, control);
	if (!record)
		return false;
	ref = iigs_read(record + ICON_REF, 4);
	if (iigs_checked_reference(call, managers, iigs_control_more(control, record) >> 4 & 3, RESOURCE_ICON, ref, &address, &size))
		return false;
	record = iigs_control_record(managers, control);
	unsigned width, height;
	if (!record || iigs_icon_size(managers->memory, address, size, &width, &height))
		return false;
	struct iigs_look before;
	if (!iigs_look_plain(managers, control, &before))
		return false;
	Rect rect = iigs_unpack_rect(record + CTL_RECT);
	uint16_t flags = record[CTL_FLAG], hilite = record[CTL_HILITE], mode = (uint16_t)iigs_read(record + ICON_MODE, 2);
	bool disabled = hilite == CTL_INACTIVE, pressed = hilite && !disabled;
	uint16_t fore = solid(colors[pressed ? 4 : 3]), back = solid(colors[pressed ? 2 : 1] >> 4);
	uint32_t port = managers->qd->port;
	struct iigs_qd *qd = managers->qd;
	qd->port = control->window;
	bool ok = draw_button(qd, rect, flags, solid(colors[0] >> 4), back);
	if (ok) {
		int16_t info[4] = {0}, text_width = 0;
		uint8_t scb[2];
		unsigned scale = iigs_guest_read(managers->memory, qd->port + PORT_SCB, scb, 2) && (scb[0] & IIGS_SCB_640) ? 2 : 1;
		if (title[0]) {
			iigs_text_info(qd, info);
			iigs_text_width(qd, title + 1, title[0], &text_width);
		}
		/* GUESS: lay the title below the icon and center the pair as a group. */
		int total = (int)height + (title[0] ? info[0] + info[1] + 1 : 0);
		Point at = {coord((rect.top + rect.bottom - total) / 2), coord((rect.left + rect.right - (int)(width * scale)) / 2)};
		/* GUESS: add the offline transform while disabled, and invert the configured appearance while pressed. */
		if (disabled)
			mode |= 4;
		else if (pressed)
			mode ^= 1;
		const struct iigs_tool_argument arguments[] = {{4, address}, {2, mode}, {2, (uint16_t)at.h}, {2, (uint16_t)at.v}};
		uint32_t result;
		uint16_t error = 0;
		ok = iigs_tool_run_filter(call, 0x0b12, arguments, 4, 0, &result, &error) && !error;
		if (ok && title[0] && iigs_control_record(managers, control)) {
			qd->port = control->window;
			iigs_port_word(qd, PORT_FONT_FLAGS, 4);
			iigs_port_word(qd, PORT_TEXT_MODE, 4);
			iigs_port_word(qd, PORT_FORE, fore);
			iigs_port_word(qd, PORT_BACK, back);
			iigs_port_word(qd, PORT_PEN, (uint16_t)coord(at.v + (int)height + 1 + info[0]));
			iigs_port_word(qd, PORT_PEN + 2, (uint16_t)coord((rect.left + rect.right - text_width) / 2));
			ok = !iigs_text_draw_shaded(qd, title + 1, title[0], &rect, disabled);
		}
	}
	iigs_port_again(managers, port);
	iigs_look_again(managers, control->window, &before);
	return ok;
}
