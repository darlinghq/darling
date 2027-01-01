// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw II Auxiliary (Toolbox Reference 2, chapter 17, and 3, chapter 44): pixels in another size, icons and framed rectangles
#include "iigs_managers.h"

#include <string.h>

enum { COLOR_ICON = 0x8000, ICON_HEAD = 8 };

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

/* Pixels in a block of guest memory for the time of a call */
static uint16_t new_image(struct iigs_managers *managers, const Rect *bounds, uint16_t scb, struct iigs_loc *loc, uint32_t *handle)
{
	unsigned pixels = scb & IIGS_SCB_640 ? 4 : 2, width = (unsigned)(bounds->right - bounds->left);
	uint32_t size;
	*loc = (struct iigs_loc){.scb = scb, .width = (uint16_t)(((width + pixels - 1) / pixels + 7) & ~7u), .bounds = *bounds};
	uint16_t error = iigs_mm_allocate(managers->mm, (uint32_t)loc->width * (uint32_t)(bounds->bottom - bounds->top), managers->qd->owner,
		IIGS_MM_FIXED | IIGS_MM_LOCKED, 0, handle);
	if (!error)
		iigs_guest_block(managers->qd, *handle, &loc->image, &size);
	return error;
}

static unsigned get_pixel(const uint8_t *row, uint32_t x, unsigned bits)
{
	unsigned per_byte = 8 / bits;
	return row[x / per_byte] >> (8 - bits - x % per_byte * bits) & ((1u << bits) - 1);
}

static void set_pixel(uint8_t *row, uint32_t x, unsigned bits, unsigned value)
{
	unsigned per_byte = 8 / bits, shift = 8 - bits - x % per_byte * bits, mask = (1u << bits) - 1;
	row[x / per_byte] = (uint8_t)((row[x / per_byte] & ~(mask << shift)) | (value & mask) << shift);
}

/* The part of the source in the size of the other rectangle: the pixels are repeated or left out. GUESS: the manual does not say how. */
static uint16_t stretch(struct iigs_managers *managers, const struct iigs_loc *source, const Rect *from, const Rect *to, struct iigs_loc *loc,
	uint32_t *handle)
{
	int width = to->right - to->left, height = to->bottom - to->top, columns = from->right - from->left, rows = from->bottom - from->top;
	unsigned bits = source->scb & IIGS_SCB_640 ? 2 : 4;
	Rect bounds = {0, 0, (short)height, (short)width};
	if (width > INT16_MAX || height > INT16_MAX)
		return IIGS_MM_MEMORY;
	uint16_t error = new_image(managers, &bounds, source->scb, loc, handle);
	if (error)
		return error;
	uint8_t *ram = managers->memory->ram;
	for (int y = 0; y < height; ++y) {
		int line = from->top - source->bounds.top + y * rows / height;
		uint32_t row = source->image + (uint32_t)line * source->width, out = loc->image + (uint32_t)y * loc->width;
		memset(ram + out, 0, loc->width);
		if (line < 0 || from->top + y * rows / height >= source->bounds.bottom ||
			!iigs_guest_range(managers->memory, row, source->width, false))
			continue;
		for (int x = 0; x < width; ++x) {
			int column = from->left - source->bounds.left + x * columns / width;
			if (column >= 0 && (uint32_t)column < source->width * 8u / bits)
				set_pixel(ram + out, (uint32_t)x, bits, get_pixel(ram + row, (uint32_t)column, bits));
		}
	}
	return 0;
}

static uint16_t copy_pixels(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	struct iigs_qd *qd = managers->qd;
	uint8_t bytes[2][16], port[16];
	struct iigs_loc source, target, scaled;
	Rect from, to;
	uint32_t handle = 0;
	if (!qd->started)
		return 0x0403;  /* QuickDraw II is not started */
	if (!iigs_guest_read(qd->memory, call->arguments[0], bytes[0], 16) || !iigs_guest_read(qd->memory, call->arguments[1], bytes[1], 16) ||
		!iigs_get_rect(qd->memory, call->arguments[2], &from) || !iigs_get_rect(qd->memory, call->arguments[3], &to))
		return iigs_bad_pointer(call);
	iigs_unpack_loc(bytes[0], &source);
	iigs_unpack_loc(bytes[1], &target);
	if (EmptyRect(&from) || EmptyRect(&to))
		return 0;
	if (from.right - from.left != to.right - to.left || from.bottom - from.top != to.bottom - to.top) {
		uint16_t error = stretch(managers, &source, &from, &to, &scaled, &handle);
		if (error)
			return error;
		source = scaled;
		from = scaled.bounds;
	}
	Point at = {to.top, to.left};
	uint16_t mode = (uint16_t)call->arguments[4], error;
	uint32_t mask = call->arguments[5];
	bool here = iigs_guest_read(qd->memory, qd->port + PORT_SCB, port, 16) && !memcmp(port, bytes[1], 16);
	error = here ? iigs_pixels_to_port(call, qd, &source, &from, at, mode, mask) :
		iigs_pixels_to_image(qd, &source, &target, &from, at, mode, mask);
	if (handle)
		iigs_mm_dispose(managers->mm, handle);
	return error;
}

/* The icon record: type, size, height and width, the image and the mask, both of four bits per pixel */
static uint16_t draw_icon(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	struct iigs_qd *qd = managers->qd;
	uint32_t icon = call->arguments[0];
	unsigned mode = call->arguments[1], y, x;
	uint8_t head[ICON_HEAD], scb[2];
	if (!iigs_guest_read(qd->memory, icon, head, sizeof(head)) || !iigs_guest_read(qd->memory, qd->port + PORT_SCB, scb, 2))
		return iigs_bad_pointer(call);
	uint32_t size = iigs_read(head + 2, 2), rows = iigs_read(head + 4, 2), columns = iigs_read(head + 6, 2);
	uint32_t width = columns ? 1 + (columns - 1) / 2 : 0;
	if (!rows || !width || rows > 400 || columns > 1280)
		return 0;
	if (!iigs_guest_range(qd->memory, icon + ICON_HEAD, 2 * size, false) || width * rows > size)
		return iigs_bad_pointer(call);
	/* GUESS: in 640 mode a pixel of the icon is the two pixels of the screen that its four bits fill. */
	bool wide = scb[0] & IIGS_SCB_640, black_white = !(iigs_read(head, 2) & COLOR_ICON);
	Rect bounds = {0, 0, (short)rows, (short)(columns * (wide ? 2 : 1))};
	struct iigs_loc image, mask;
	uint32_t handles[2] = {0, 0};
	uint16_t error = new_image(managers, &bounds, iigs_read(scb, 2) & 0xff, &image, &handles[0]);
	if (!error)
		error = new_image(managers, &bounds, iigs_read(scb, 2) & 0xff, &mask, &handles[1]);
	uint8_t *ram = qd->memory->ram;
	const uint8_t *from = ram + icon + ICON_HEAD;
	unsigned fore = mode >> 8 & 15, back = mode >> 12 & 15;
	for (y = 0; !error && y < rows; ++y) {
		uint8_t *line = ram + image.image + y * image.width, *cut = ram + mask.image + y * mask.width;
		memset(line, 0, image.width);
		memset(cut, 0, mask.width);
		for (x = 0; x < columns; ++x) {
			unsigned pixel = get_pixel(from + y * width, x, 4), through = get_pixel(from + size + y * width, x, 4);
			unsigned gray = (x + y) & 1 ? 15 : 0;
			/* The order of the tests is the manual's. */
			if (mode & 2)
				pixel = gray;
			if (mode & 4)
				pixel &= gray;
			if (mode & 1)
				pixel = black_white ? ~pixel & 15 : pixel ? 0 : 15;
			/* The manual's volumes 2 and 3 disagree which of the two colors is for black; this is volume 2. */
			if (black_white && mode >> 8)
				pixel = (pixel & back) | (~pixel & fore & 15);
			set_pixel(line, x, 4, pixel & through);
			set_pixel(cut, x, 4, through);
		}
	}
	Point at = {(short)call->arguments[3], (short)call->arguments[2]};
	if (!error)
		error = iigs_pixels_to_port(call, qd, &mask, &bounds, at, 3 /* modeBIC */, 0);
	if (!error && !call->report->stop)
		error = iigs_pixels_to_port(call, qd, &image, &bounds, at, 1 /* modeOR */, 0);
	for (unsigned i = 0; i < 2; ++i)
		if (handles[i])
			iigs_mm_dispose(managers->mm, handles[i]);
	return error;
}

static uint16_t auxiliary(struct iigs_invocation *call)
{
	struct iigs_managers *managers = call->context;
	switch (function(call)) {
	case 0x02: managers->auxiliary = true; return 0;
	case 0x03: managers->auxiliary = false; return 0;
	case 0x06: call->value = managers->auxiliary ? 0xffff : 0; return 0;
	default:
		if (managers->auxiliary)
			SetThemeCursor(kThemeWatchCursor);
		managers->qd->cursor = 0;
		managers->qd->cursor_level = 0;
		return 0;
	}
}

/* QDAuxBootInit and QDAuxReset */
static uint16_t nothing(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t special_rect(struct iigs_invocation *call)
{
	return iigs_filled_frame(call, ((struct iigs_managers *)call->context)->qd);
}

static const iigs_handler handlers[] = {
	[0x01] = nothing, [0x02] = auxiliary, [0x03] = auxiliary, [0x05] = nothing, [0x06] = auxiliary, [0x09] = copy_pixels,
	[0x0a] = auxiliary, [0x0b] = draw_icon, [0x0c] = special_rect,
};
const struct iigs_handler_table iigs_auxiliary_handlers = IIGS_HANDLER_TABLE(handlers);
