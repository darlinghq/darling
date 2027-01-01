// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of QuickDraw II ($04), answered by Darling's QuickDraw (iigs_grafport.h). Each handler takes its parameters from
// the guest's stack, reads the records they point at and gives results back; numbers are those of Toolbox Reference 2,
// chapter 16. What a call has to do beyond the Macintosh's is in the comment at the handler.

#include "iigs_grafport.h"

#include <stdlib.h>
#include <string.h>

enum { ALREADY_STARTED = 0x0401, NOT_STARTED = 0x0403, SCREEN_RESERVED = 0x0410, NOT_EQUAL_CHUNKINESS = 0x0420,
	REGION_OPEN = 0x0430, REGION_NOT_OPEN = 0x0431, POLYGON_OPEN = 0x0440, POLYGON_NOT_OPEN = 0x0441, BAD_TABLE = 0x0450, BAD_COLOR = 0x0451, BAD_LINE = 0x0452 };

static struct iigs_qd *qd_of(const struct iigs_invocation *call)
{
	return call->context;
}

static unsigned function(const struct iigs_invocation *call)
{
	return call->report->number >> 8;
}

static int16_t word(const struct iigs_invocation *call, unsigned index)
{
	return (int16_t)call->arguments[index];
}

static uint16_t start_error(struct iigs_qd *qd, struct iigs_invocation *call, uint16_t error)
{
	/* A port that cannot be read stops the program; one without room for a picture draws nothing. */
	if (!error && !iigs_guest_range(qd->memory, qd->port, PORT_SIZE, true))
		return iigs_bad_pointer(call);
	return error;
}

#pragma mark The current port's fields

/* Fields that a pair of calls sets and returns */
static const struct field {
	uint8_t set, get, offset, size;
} fields[] = {
	{0x2e, 0x2f, PORT_PEN_MODE, 2}, {0x3e, 0x3f, PORT_PIC_SAVE, 4}, {0x40, 0x41, PORT_RGN_SAVE, 4},
	{0x42, 0x43, PORT_POLY_SAVE, 4}, {0x44, 0x45, PORT_PROCS, 4}, {0x46, 0x47, PORT_USER, 4},
	{0x48, 0x49, PORT_SYSTEM, 4}, {0x94, 0x95, PORT_FONT, 4}, {0x98, 0x99, PORT_FONT_FLAGS, 2},
	{0x9a, 0x9b, PORT_TEXT_FACE, 2}, {0x9c, 0x9d, PORT_TEXT_MODE, 2}, {0x9e, 0x9f, PORT_SPACE_EXTRA, 4},
	{0xa0, 0xa1, PORT_FORE, 2}, {0xa2, 0xa3, PORT_BACK, 2}, {0xb0, 0xb1, PORT_ARC_ROT, 2},
	{0xc6, 0xc7, PORT_CLIP, 4}, {0xc8, 0xc9, PORT_VIS, 4}, {0xd0, 0xd1, PORT_FONT_ID, 4},
	{0xd2, 0xd3, PORT_TEXT_SIZE, 2}, {0xd4, 0xd5, PORT_CHAR_EXTRA, 4},
};

static uint16_t port_field(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (!qd->started)
		return NOT_STARTED;
	for (size_t i = 0; i < sizeof(fields) / sizeof(*fields); ++i) {
		const struct field *field = &fields[i];
		uint8_t bytes[4];
		if (field->set == function(call)) {
			iigs_write(bytes, field->size, call->arguments[0]);
			if (!iigs_guest_write(qd->memory, qd->port + field->offset, bytes, field->size))
				return iigs_bad_pointer(call);
			return 0;
		}
		if (field->get == function(call)) {
			if (!iigs_guest_read(qd->memory, qd->port + field->offset, bytes, field->size))
				return iigs_bad_pointer(call);
			call->value = iigs_read(bytes, field->size);
			return 0;
		}
	}
	return 0;
}

/* Records that are copied between the port and the caller's memory */
static uint16_t port_copy(struct iigs_invocation *call)
{
	static const struct {
		uint8_t set, get, offset, size;
	} records[] = {
		{0x1d, 0x1e, PORT_SCB, 16}, {0x1f, 0x20, PORT_RECT, 8}, {0x30, 0x31, PORT_PEN_PATTERN, 32},
		{0x32, 0x33, PORT_PEN_MASK, 8}, {0x34, 0x35, PORT_BACK_PATTERN, 32}, {0, 0x29, PORT_PEN, 4},
		{0, 0x2d, PORT_PEN_SIZE, 4}, {0x2a, 0x2b, PORT_PEN, 50},
	};
	struct iigs_qd *qd = qd_of(call);
	if (!qd->started)
		return NOT_STARTED;
	for (size_t i = 0; i < sizeof(records) / sizeof(*records); ++i) {
		uint8_t bytes[64];
		uint32_t field = qd->port + records[i].offset;
		bool set = records[i].set == function(call);
		if (!set && records[i].get != function(call))
			continue;
		if (!iigs_guest_read(qd->memory, set ? call->arguments[0] : field, bytes, records[i].size) ||
			!iigs_guest_write(qd->memory, set ? field : call->arguments[0], bytes, records[i].size))
			return iigs_bad_pointer(call);
		return 0;
	}
	return 0;
}

static uint16_t port_put(struct iigs_invocation *call, unsigned offset, const void *bytes, uint32_t size)
{
	struct iigs_qd *qd = qd_of(call);
	if (!qd->started)
		return NOT_STARTED;
	if (!iigs_guest_write(qd->memory, qd->port + offset, bytes, size))
		return iigs_bad_pointer(call);
	return 0;
}

static uint32_t port_get(const struct iigs_qd *qd, unsigned offset, unsigned size)
{
	uint8_t bytes[4] = {0};
	iigs_guest_read(qd->memory, qd->port + offset, bytes, size);
	return iigs_read(bytes, size);
}

static uint16_t port_pen_size(struct iigs_invocation *call)
{
	uint8_t bytes[4];
	iigs_write(bytes, 2, call->arguments[1]);
	iigs_write(bytes + 2, 2, call->arguments[0]);
	return port_put(call, PORT_PEN_SIZE, bytes, 4);
}

static uint16_t port_pen_level(struct iigs_invocation *call)
{
	uint8_t bytes[2];
	iigs_write(bytes, 2, port_get(qd_of(call), PORT_PEN_VISIBLE, 2) + (function(call) == 0x28 ? 1u : 0xffffu));
	return port_put(call, PORT_PEN_VISIBLE, bytes, 2);
}

/* Black is pixel value 0 in both modes (Toolbox Reference 2, Table 16-8 and Table 16-7). */
static uint16_t pen_normal(struct iigs_invocation *call)
{
	uint8_t bytes[PORT_PEN_VISIBLE - PORT_PEN_SIZE] = {1, 0, 1, 0};
	memset(bytes + PORT_PEN_MASK - PORT_PEN_SIZE, 0xff, IIGS_MASK_BYTES);
	return port_put(call, PORT_PEN_SIZE, bytes, sizeof(bytes));
}

static uint16_t solid_pattern(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[IIGS_PATTERN_BYTES];
	if (!qd->started)
		return NOT_STARTED;
	iigs_solid_pattern(bytes, (uint16_t)call->arguments[0], (port_get(qd, PORT_SCB, 2) & IIGS_SCB_640) != 0);
	if (function(call) == 0x37)
		return port_put(call, PORT_PEN_PATTERN, bytes, sizeof(bytes));
	if (function(call) == 0x38)
		return port_put(call, PORT_BACK_PATTERN, bytes, sizeof(bytes));
	if (!iigs_guest_write(qd->memory, call->arguments[1], bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	return 0;
}

static uint16_t move_pen(struct iigs_invocation *call)
{
	Point pen = {word(call, 1), word(call, 0)};
	if (function(call) == 0x3b || function(call) == 0x3d) {
		uint32_t old = port_get(qd_of(call), PORT_PEN, 4);
		pen.v = (short)(pen.v + (short)old);
		pen.h = (short)(pen.h + (short)(old >> 16));
	}
	uint8_t bytes[4];
	iigs_write(bytes, 2, (uint16_t)pen.v);
	iigs_write(bytes + 2, 2, (uint16_t)pen.h);
	return port_put(call, PORT_PEN, bytes, 4);
}

#pragma mark Ports

static uint16_t fill_port(struct iigs_qd *qd, uint32_t address, uint32_t clip, uint32_t visible)
{
	bool mode640 = (qd->master_scb & IIGS_SCB_640) != 0;
	struct iigs_loc loc = {.scb = qd->master_scb & 0xff, .image = IIGS_SCREEN, .width = IIGS_SCREEN_ROW,
		.bounds = {0, 0, IIGS_SCREEN_ROWS, mode640 ? 640 : 320}};
	uint8_t port[PORT_SIZE] = {0};
	iigs_pack_loc(port, &loc);
	iigs_pack_rect(port + PORT_RECT, &loc.bounds);
	iigs_write(port + PORT_CLIP, 4, clip);
	iigs_write(port + PORT_VIS, 4, visible);
	/* GUESS: the background is white and the text black on white, which are the pixel values 15 and 0 or 3 and 0. The manual
	 * names only the pen (Table 16-8) and the regions (page 16-31) of a new port.
	 */
	memset(port + PORT_BACK_PATTERN, 0xff, IIGS_PATTERN_BYTES);
	port[PORT_PEN_SIZE] = port[PORT_PEN_SIZE + 2] = 1;
	memset(port + PORT_PEN_MASK, 0xff, IIGS_MASK_BYTES);
	iigs_write(port + PORT_FONT, 4, qd->system_font);
	iigs_write(port + PORT_BACK, 2, 0xffff);
	if (!iigs_guest_write(qd->memory, address, port, sizeof(port)))
		return IIGS_MM_ATTR;
	/* The clipping region is the whole plane as Technical Note 34 has it, the visible one the port rectangle. */
	SetRectRgn(qd->scratch[0], -0x3fff, -0x3fff, 0x3fff, 0x3fff);
	uint16_t error = iigs_put_region(qd, clip, qd->scratch[0]);
	if (!error) {
		RectRgn(qd->scratch[0], &loc.bounds);
		error = iigs_put_region(qd, visible, qd->scratch[0]);
	}
	return error;
}

uint16_t iigs_open_port(struct iigs_qd *qd, uint32_t address)
{
	uint32_t clip, visible;
	uint16_t error = iigs_new_region(qd, &clip);
	if (error)
		return error;
	error = iigs_new_region(qd, &visible);
	if (error) {
		iigs_mm_dispose(qd->mm, clip);
		return error;
	}
	return fill_port(qd, address, clip, visible);
}

static uint16_t open_port(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint32_t address = call->arguments[0];
	if (!qd->started)
		return NOT_STARTED;
	if (!iigs_guest_range(qd->memory, address, PORT_SIZE, true))
		return iigs_bad_pointer(call);
	uint16_t error;
	if (function(call) == 0x19) {
		uint8_t handles[8];
		iigs_guest_read(qd->memory, address + PORT_CLIP, handles, 8);
		error = fill_port(qd, address, iigs_read(handles, 4), iigs_read(handles + 4, 4));
	} else {
		error = iigs_open_port(qd, address);
	}
	if (!error)
		qd->port = address;
	return error;
}

static uint16_t close_port(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t handles[8];
	if (!iigs_guest_read(qd->memory, call->arguments[0] + PORT_CLIP, handles, 8))
		return iigs_bad_pointer(call);
	uint16_t first = iigs_mm_dispose(qd->mm, iigs_read(handles, 4));
	uint16_t second = iigs_mm_dispose(qd->mm, iigs_read(handles + 4, 4));
	return first ? first : second;
}

static uint16_t current_port(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (function(call) == 0x1c)
		call->value = qd->port;
	else
		qd->port = call->arguments[0];
	return 0;
}

/* SetOrigin moves the port, its image and the visible region, and leaves the clipping region and the pen. */
uint16_t iigs_set_origin(struct iigs_invocation *call, struct iigs_qd *qd, uint32_t address, short h, short v)
{
	uint8_t port[PORT_SIZE];
	if (!iigs_guest_read(qd->memory, address, port, sizeof(port)) || !iigs_guest_range(qd->memory, address, sizeof(port), true))
		return iigs_bad_pointer(call);
	Rect bounds = iigs_unpack_rect(port + PORT_BOUNDS), rect = iigs_unpack_rect(port + PORT_RECT);
	short dh = (short)(h - rect.left), dv = (short)(v - rect.top);
	OffsetRect(&bounds, dh, dv);
	OffsetRect(&rect, dh, dv);
	uint32_t visible = iigs_read(port + PORT_VIS, 4);
	if ((dh || dv) && iigs_get_region(qd, visible, qd->scratch[0])) {
		OffsetRgn(qd->scratch[0], dh, dv);
		uint16_t error = iigs_put_region(qd, visible, qd->scratch[0]);
		if (error)
			return error;
	}
	iigs_pack_rect(port + PORT_BOUNDS, &bounds);
	iigs_pack_rect(port + PORT_RECT, &rect);
	iigs_guest_write(qd->memory, address + PORT_BOUNDS, port + PORT_BOUNDS, 16);
	return 0;
}

static uint16_t port_geometry(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t port[PORT_SIZE];
	if (!qd->started)
		return NOT_STARTED;
	if (!iigs_guest_read(qd->memory, qd->port, port, sizeof(port)))
		return iigs_bad_pointer(call);
	Rect bounds = iigs_unpack_rect(port + PORT_BOUNDS), rect = iigs_unpack_rect(port + PORT_RECT);
	short h = word(call, 0), v = word(call, 1);
	if (function(call) == 0x21) {
		rect.right = (short)(rect.left + h);
		rect.bottom = (short)(rect.top + v);
		iigs_pack_rect(port + PORT_RECT, &rect);
		return port_put(call, PORT_RECT, port + PORT_RECT, 8);
	}
	if (function(call) == 0x22) {
		/* MovePortTo: the port rectangle goes to a place given from the top left of the image. The local coordinates stay
		 * the content's, so it is the boundary rectangle that moves (as on the Macintosh).
		 */
		short dh = (short)(rect.left - h - bounds.left), dv = (short)(rect.top - v - bounds.top);
		OffsetRect(&bounds, dh, dv);
		iigs_pack_rect(port + PORT_BOUNDS, &bounds);
		return port_put(call, PORT_BOUNDS, port + PORT_BOUNDS, 8);
	}
	return iigs_set_origin(call, qd, qd->port, h, v);
}

static uint16_t convert_point(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	Point point;
	if (!iigs_get_point(qd->memory, call->arguments[0], &point))
		return iigs_bad_pointer(call);
	short top = (short)port_get(qd, PORT_BOUNDS, 2), left = (short)port_get(qd, PORT_BOUNDS + 2, 2);
	if (function(call) == 0x84) {
		point.v = (short)(point.v - top);
		point.h = (short)(point.h - left);
	} else {
		point.v = (short)(point.v + top);
		point.h = (short)(point.h + left);
	}
	return iigs_put_point(qd->memory, call->arguments[0], point) ? 0 : iigs_bad_pointer(call);
}

static uint16_t port_region(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (!qd->started)
		return NOT_STARTED;
	unsigned number = function(call);
	uint32_t handle = port_get(qd, number == 0xb4 || number == 0xb5 ? PORT_VIS : PORT_CLIP, 4);
	if (number == 0x26) {
		Rect rect;
		if (!iigs_get_rect(qd->memory, call->arguments[0], &rect))
			return iigs_bad_pointer(call);
		RectRgn(qd->scratch[0], &rect);
		return iigs_put_region(qd, handle, qd->scratch[0]);
	}
	bool get = number == 0x25 || number == 0xb5;
	if (!iigs_get_region(qd, get ? handle : call->arguments[0], qd->scratch[0]))
		return IIGS_MM_HANDLE;
	return iigs_put_region(qd, get ? call->arguments[0] : handle, qd->scratch[0]);
}

#pragma mark Lines and shapes

static uint16_t line(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error)) {
		error = start_error(qd, call, error);
		return error || call->report->stop ? error : move_pen(call);
	}
	if (function(call) == 0x3c)
		LineTo(word(call, 0), word(call, 1));
	else
		Line(word(call, 0), word(call, 1));
	iigs_draw_end(&draw);
	return 0;
}

enum verb { FRAME, PAINT, ERASE, INVERT, FILL };

static bool fill_pattern(struct iigs_draw *draw, uint32_t address)
{
	uint8_t bytes[IIGS_PATTERN_BYTES];
	if (!iigs_guest_read(draw->qd->memory, address, bytes, sizeof(bytes)))
		return false;
	iigs_set_pattern(draw->world->fill, bytes, draw->world->bits,
		(iigs_read(draw->port + PORT_ARC_ROT, 2) & 0x8000u) != 0);
	return true;
}

/* Rectangles, round rectangles, ovals and arcs: five calls each, in the order of the verbs */
static uint16_t shape(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	unsigned number = function(call);
	enum verb verb = (enum verb)((number - 0x53) % 5);
	unsigned kind = (number - 0x53) / 5;
	Rect rect;
	if (!iigs_get_rect(qd->memory, call->arguments[0], &rect))
		return iigs_bad_pointer(call);
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	short a = word(call, 1), b = word(call, 2);
	bool good = verb != FILL || fill_pattern(&draw, call->arguments[kind < 2 ? 1 : 3]);
	PixPatHandle fill = draw.world->fill;
	if (good) {
		if (!kind && verb != FRAME)
			RectRgn(qd->drawn, &rect);
		switch (kind * 5 + verb) {
		case 0: FrameRect(&rect); break;
		case 1: PaintRect(&rect); break;
		case 2: EraseRect(&rect); break;
		case 3: InvertRect(&rect); break;
		case 4: FillCRect(&rect, fill); break;
		case 5: FrameOval(&rect); break;
		case 6: PaintOval(&rect); break;
		case 7: EraseOval(&rect); break;
		case 8: InvertOval(&rect); break;
		case 9: FillCOval(&rect, fill); break;
		case 10: FrameRoundRect(&rect, a, b); break;
		case 11: PaintRoundRect(&rect, a, b); break;
		case 12: EraseRoundRect(&rect, a, b); break;
		case 13: InvertRoundRect(&rect, a, b); break;
		case 14: FillCRoundRect(&rect, a, b, fill); break;
		case 15: FrameArc(&rect, a, b); break;
		case 16: PaintArc(&rect, a, b); break;
		case 17: EraseArc(&rect, a, b); break;
		case 18: InvertArc(&rect, a, b); break;
		default: FillCArc(&rect, a, b, fill); break;
		}
	}
	iigs_draw_end(&draw);
	return good ? 0 : iigs_bad_pointer(call);
}

uint16_t iigs_filled_frame(struct iigs_invocation *call, struct iigs_qd *qd)
{
	enum { PEN_BYTES = PORT_PEN_VISIBLE - PORT_PEN_SIZE };
	Rect rect;
	if (!iigs_get_rect(qd->memory, call->arguments[0], &rect) || !iigs_guest_range(qd->memory, qd->port, PORT_SIZE, true))
		return iigs_bad_pointer(call);
	bool mode640 = (port_get(qd, PORT_SCB, 2) & IIGS_SCB_640) != 0;
	uint8_t *pen = qd->memory->ram + qd->port + PORT_PEN_SIZE, before[PEN_BYTES];
	uint16_t error = 0;
	memcpy(before, pen, PEN_BYTES);
	memset(pen, 0, PEN_BYTES);
	memset(pen + PORT_PEN_MASK - PORT_PEN_SIZE, 0xff, IIGS_MASK_BYTES);
	pen[0] = 1;
	pen[2] = mode640 ? 2 : 1;
	for (unsigned frame = 0; !error && frame < 2; ++frame) {
		struct iigs_draw draw;
		/* All 16 bits of a color count (System 6.0.1 reference, "Clarifications of Previous QuickDraw II Auxiliary Documentation"). */
		iigs_word_pattern(pen + PORT_PEN_PATTERN - PORT_PEN_SIZE, (uint16_t)call->arguments[frame ? 1 : 2]);
		if (!iigs_draw_begin(qd, &draw, &error)) {
			error = start_error(qd, call, error);
			break;
		}
		if (frame) {
			FrameRect(&rect);
		} else {
			PaintRect(&rect);
			RectRgn(qd->drawn, &rect);
		}
		iigs_draw_end(&draw);
	}
	memcpy(pen, before, PEN_BYTES);
	return error;
}

static uint16_t draw_region(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	enum verb verb = (enum verb)(function(call) - 0x79);
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_get_region(qd, call->arguments[0], qd->scratch[1]))
		return IIGS_MM_HANDLE;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	bool good = true;
	if (verb != FRAME)
		CopyRgn(qd->scratch[1], qd->drawn);
	switch (verb) {
	case FRAME: FrameRgn(qd->scratch[1]); break;
	case PAINT: PaintRgn(qd->scratch[1]); break;
	case ERASE: EraseRgn(qd->scratch[1]); break;
	case INVERT: InvertRgn(qd->scratch[1]); break;
	default:
		good = fill_pattern(&draw, call->arguments[1]);
		if (good)
			FillCRgn(qd->scratch[1], draw.world->fill);
	}
	iigs_draw_end(&draw);
	return good ? 0 : iigs_bad_pointer(call);
}

#pragma mark Regions

static uint16_t region_life(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (function(call) == 0x67)
		return iigs_new_region(qd, &call->value);
	return iigs_mm_dispose(qd->mm, call->arguments[0]);
}

static uint16_t region_set(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	RgnHandle region = qd->scratch[0];
	uint32_t target = call->arguments[0];
	Rect rect;
	switch (function(call)) {
	case 0x69:
		if (!iigs_get_region(qd, call->arguments[0], region))
			return IIGS_MM_HANDLE;
		target = call->arguments[1];
		break;
	case 0x6a:
		SetEmptyRgn(region);
		break;
	case 0x6b:
		SetRectRgn(region, word(call, 1), word(call, 2), word(call, 3), word(call, 4));
		break;
	case 0x6c:
		if (!iigs_get_rect(qd->memory, call->arguments[1], &rect))
			return iigs_bad_pointer(call);
		RectRgn(region, &rect);
		break;
	default:
		if (!iigs_get_region(qd, target, region))
			return IIGS_MM_HANDLE;
		if (function(call) == 0x6f)
			OffsetRgn(region, word(call, 1), word(call, 2));
		else
			InsetRgn(region, word(call, 1), word(call, 2));
	}
	return iigs_put_region(qd, target, region);
}

static uint16_t region_combine(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	RgnHandle a = qd->scratch[0], b = qd->scratch[1], result = qd->scratch[2];
	if (!iigs_get_region(qd, call->arguments[0], a) || !iigs_get_region(qd, call->arguments[1], b))
		return IIGS_MM_HANDLE;
	switch (function(call)) {
	case 0x71: SectRgn(a, b, result); break;
	case 0x72: UnionRgn(a, b, result); break;
	case 0x73: DiffRgn(a, b, result); break;
	case 0x74: XorRgn(a, b, result); break;
	default:
		call->value = EqualRgn(a, b);
		return 0;
	}
	return iigs_put_region(qd, call->arguments[2], result);
}

static uint16_t region_test(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	unsigned number = function(call);
	RgnHandle region = qd->scratch[0];
	if (!iigs_get_region(qd, call->arguments[number == 0x78 ? 0 : 1], region))
		return IIGS_MM_HANDLE;
	Point point;
	Rect rect;
	if (number == 0x78)
		call->value = EmptyRgn(region);
	else if (number == 0x75 && iigs_get_point(qd->memory, call->arguments[0], &point))
		call->value = PtInRgn(point, region);
	else if (number == 0x76 && iigs_get_rect(qd->memory, call->arguments[0], &rect))
		call->value = RectInRgn(&rect, region);
	else
		return iigs_bad_pointer(call);
	return 0;
}

/* The pen is hidden while a region or polygon is collected, and the port says so in rgnSave or polySave. Darling collects in
 * the world of the port.
 */
static uint16_t open_region(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_draw draw;
	uint16_t error;
	if (qd->open_region)
		return REGION_OPEN;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	uint32_t mark;
	error = iigs_new_region(qd, &mark);
	if (!error) {
		OpenRgn();
		--draw.world->visible;
		qd->open_region = draw.world;
		qd->open_region_port = qd->port;
	}
	iigs_draw_end(&draw);
	if (error)
		return error;
	uint8_t bytes[4];
	iigs_write(bytes, 4, mark);
	port_put(call, PORT_RGN_SAVE, bytes, 4);
	iigs_write(bytes, 2, port_get(qd, PORT_PEN_VISIBLE, 2) + 0xffffu);
	return port_put(call, PORT_PEN_VISIBLE, bytes, 2);
}

static uint16_t close_region(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_draw draw;
	uint16_t error;
	if (!qd->open_region || qd->open_region_port != qd->port)
		return REGION_NOT_OPEN;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	CloseRgn(qd->scratch[0]);
	++draw.world->visible;
	qd->open_region = NULL;
	iigs_draw_end(&draw);
	iigs_mm_dispose(qd->mm, port_get(qd, PORT_RGN_SAVE, 4));
	uint8_t bytes[4] = {0};
	port_put(call, PORT_RGN_SAVE, bytes, 4);
	iigs_write(bytes, 2, port_get(qd, PORT_PEN_VISIBLE, 2) + 1u);
	port_put(call, PORT_PEN_VISIBLE, bytes, 2);
	return iigs_put_region(qd, call->arguments[0], qd->scratch[0]);
}

#pragma mark Polygons

/* GUESS: a polygon is laid out as on the Macintosh: its size, its bounding box and its points. The manual describes only the
 * calls (Toolbox Reference 2, "Polygons").
 */
static bool get_polygon(struct iigs_qd *qd, uint32_t handle, PolyHandle *polygon)
{
	uint32_t address, size;
	if (!iigs_guest_block(qd, handle, &address, &size) || size < 10)
		return false;
	uint32_t length = iigs_read(qd->memory->ram + address, 2);
	if (length < 10 || length > size || (length & 3) != 2)
		return false;
	Handle copy = NewHandle((Size)length);
	if (!copy)
		return false;
	memcpy(*copy, qd->memory->ram + address, length);
	*polygon = (PolyHandle)copy;
	return true;
}

static uint16_t put_polygon(struct iigs_qd *qd, uint32_t handle, PolyHandle polygon)
{
	uint32_t length = (uint16_t)(**polygon).polySize, address, size;
	uint16_t error = iigs_resize(qd, handle, length);
	if (error)
		return error;
	if (!iigs_guest_block(qd, handle, &address, &size))
		return IIGS_MM_HANDLE;
	iigs_guest_write(qd->memory, address, *polygon, length);
	return 0;
}

static uint16_t open_polygon(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_draw draw;
	uint16_t error;
	if (qd->open_polygon)
		return POLYGON_OPEN;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	error = iigs_mm_allocate(qd->mm, 10, qd->owner, 0, 0, &qd->polygon_handle);
	if (!error) {
		qd->polygon = OpenPoly();
		--draw.world->visible;
		qd->open_polygon = draw.world;
		qd->open_polygon_port = qd->port;
	}
	iigs_draw_end(&draw);
	if (error)
		return error;
	call->value = qd->polygon_handle;
	uint8_t bytes[4];
	iigs_write(bytes, 4, qd->polygon_handle);
	port_put(call, PORT_POLY_SAVE, bytes, 4);
	iigs_write(bytes, 2, port_get(qd, PORT_PEN_VISIBLE, 2) + 0xffffu);
	return port_put(call, PORT_PEN_VISIBLE, bytes, 2);
}

static uint16_t close_polygon(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_draw draw;
	uint16_t error;
	if (!qd->open_polygon || qd->open_polygon_port != qd->port)
		return POLYGON_NOT_OPEN;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	ClosePoly();
	++draw.world->visible;
	qd->open_polygon = NULL;
	iigs_draw_end(&draw);
	error = put_polygon(qd, qd->polygon_handle, qd->polygon);
	KillPoly(qd->polygon);
	qd->polygon = NULL;
	uint8_t bytes[4] = {0};
	port_put(call, PORT_POLY_SAVE, bytes, 4);
	iigs_write(bytes, 2, port_get(qd, PORT_PEN_VISIBLE, 2) + 1u);
	port_put(call, PORT_PEN_VISIBLE, bytes, 2);
	return error;
}

static uint16_t move_polygon(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	PolyHandle polygon;
	Rect from, to;
	bool map = function(call) == 0xc5;
	if (map && (!iigs_get_rect(qd->memory, call->arguments[1], &from) || !iigs_get_rect(qd->memory, call->arguments[2], &to)))
		return iigs_bad_pointer(call);
	if (!get_polygon(qd, call->arguments[0], &polygon))
		return IIGS_MM_HANDLE;
	if (map)
		MapPoly(polygon, &from, &to);
	else
		OffsetPoly(polygon, word(call, 1), word(call, 2));
	uint16_t error = put_polygon(qd, call->arguments[0], polygon);
	KillPoly(polygon);
	return error;
}

static uint16_t kill_polygon(struct iigs_invocation *call)
{
	return iigs_mm_dispose(qd_of(call)->mm, call->arguments[0]);
}

static uint16_t draw_polygon(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	enum verb verb = (enum verb)(function(call) - 0xbc);
	PolyHandle polygon;
	struct iigs_draw draw;
	uint16_t error;
	if (!get_polygon(qd, call->arguments[0], &polygon))
		return IIGS_MM_HANDLE;
	if (!iigs_draw_begin(qd, &draw, &error)) {
		KillPoly(polygon);
		return start_error(qd, call, error);
	}
	bool good = true;
	switch (verb) {
	case FRAME: FramePoly(polygon); break;
	case PAINT: PaintPoly(polygon); break;
	case ERASE: ErasePoly(polygon); break;
	case INVERT: InvertPoly(polygon); break;
	default:
		good = fill_pattern(&draw, call->arguments[1]);
		if (good)
			FillCPoly(polygon, draw.world->fill);
	}
	iigs_draw_end(&draw);
	KillPoly(polygon);
	return good ? 0 : iigs_bad_pointer(call);
}

#pragma mark Rectangles and points

static uint16_t rectangle(struct iigs_invocation *call)
{
	struct iigs_memory *memory = call->memory;
	const uint32_t *arguments = call->arguments;
	Rect a, b, result;
	Point p, q;
	switch (function(call)) {
	case 0x4a:
		SetRect(&a, word(call, 1), word(call, 2), word(call, 3), word(call, 4));
		return iigs_put_rect(memory, arguments[0], &a) ? 0 : iigs_bad_pointer(call);
	case 0x4b:
	case 0x4c:
		if (!iigs_get_rect(memory, arguments[0], &a))
			break;
		if (function(call) == 0x4b)
			OffsetRect(&a, word(call, 1), word(call, 2));
		else
			InsetRect(&a, word(call, 1), word(call, 2));
		return iigs_put_rect(memory, arguments[0], &a) ? 0 : iigs_bad_pointer(call);
	case 0x4d:
	case 0x4e:
		if (!iigs_get_rect(memory, arguments[0], &a) || !iigs_get_rect(memory, arguments[1], &b))
			break;
		if (function(call) == 0x4d)
			call->value = SectRect(&a, &b, &result);
		else
			UnionRect(&a, &b, &result);
		return iigs_put_rect(memory, arguments[2], &result) ? 0 : iigs_bad_pointer(call);
	case 0x4f:
		if (!iigs_get_point(memory, arguments[0], &p) || !iigs_get_rect(memory, arguments[1], &a))
			break;
		call->value = PtInRect(p, &a);
		return 0;
	case 0x50:
		if (!iigs_get_point(memory, arguments[0], &p) || !iigs_get_point(memory, arguments[1], &q))
			break;
		Pt2Rect(p, q, &a);
		return iigs_put_rect(memory, arguments[2], &a) ? 0 : iigs_bad_pointer(call);
	case 0x51:
		if (!iigs_get_rect(memory, arguments[0], &a) || !iigs_get_rect(memory, arguments[1], &b))
			break;
		call->value = EqualRect(&a, &b);
		return 0;
	default:
		if (!iigs_get_rect(memory, arguments[0], &a))
			break;
		call->value = !EmptyRect(&a);
		return 0;
	}
	return iigs_bad_pointer(call);
}

static uint16_t point(struct iigs_invocation *call)
{
	struct iigs_memory *memory = call->memory;
	Point a, b;
	if (function(call) == 0x82) {
		a = (Point){word(call, 2), word(call, 1)};
		return iigs_put_point(memory, call->arguments[0], a) ? 0 : iigs_bad_pointer(call);
	}
	if (!iigs_get_point(memory, call->arguments[0], &a) || !iigs_get_point(memory, call->arguments[1], &b))
		return iigs_bad_pointer(call);
	if (function(call) == 0x83) {
		call->value = EqualPt(a, b);
		return 0;
	}
	if (function(call) == 0x80)
		AddPt(a, &b);
	else
		SubPt(a, &b);
	return iigs_put_point(memory, call->arguments[1], b) ? 0 : iigs_bad_pointer(call);
}

/* From one rectangle to another: ScalePt, MapPt, MapRect and MapRgn */
static uint16_t map(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	struct iigs_memory *memory = call->memory;
	Rect from, to, rect;
	Point at;
	bool good = false;
	if (!iigs_get_rect(memory, call->arguments[1], &from) || !iigs_get_rect(memory, call->arguments[2], &to))
		return iigs_bad_pointer(call);
	switch (function(call)) {
	case 0x89:
	case 0x8a:
		good = iigs_get_point(memory, call->arguments[0], &at);
		if (good) {
			if (function(call) == 0x89)
				ScalePt(&at, &from, &to);
			else
				MapPt(&at, &from, &to);
			good = iigs_put_point(memory, call->arguments[0], at);
		}
		break;
	case 0x8b:
		good = iigs_get_rect(memory, call->arguments[0], &rect);
		if (good) {
			MapRect(&rect, &from, &to);
			good = iigs_put_rect(memory, call->arguments[0], &rect);
		}
		break;
	default:
		if (!iigs_get_region(qd, call->arguments[0], qd->scratch[0]))
			return IIGS_MM_HANDLE;
		MapRgn(qd->scratch[0], &from, &to);
		return iigs_put_region(qd, call->arguments[0], qd->scratch[0]);
	}
	return good ? 0 : iigs_bad_pointer(call);
}

/* GUESS: the generator is the Macintosh's. The manual says only that a 32-bit seed gives a 16-bit number. */
static uint16_t random_number(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (function(call) == 0x87) {
		qd->seed = call->arguments[0];
		return 0;
	}
	long old = GetQDGlobalsRandomSeed();
	SetQDGlobalsRandomSeed((long)qd->seed);
	call->value = (uint16_t)Random();
	qd->seed = (uint32_t)GetQDGlobalsRandomSeed();
	SetQDGlobalsRandomSeed(old);
	return 0;
}

#pragma mark The screen

/* Table 16-4, and for 640 mode Table 16-7 (Toolbox Reference 3, "Error corrections", says which of the two in volume 2 is right;
 * Technical Note 63 has the same)
 */
const uint16_t iigs_standard_colors[2][16] = {
	{0x000, 0x777, 0x841, 0x72c, 0x00f, 0x080, 0xf70, 0xd00, 0xfa9, 0xff0, 0x0e0, 0x4df, 0xdaf, 0x78f, 0xccc, 0xfff},
	{0x000, 0xf00, 0x0f0, 0xfff, 0x000, 0x00f, 0xff0, 0xfff, 0x000, 0xf00, 0x0f0, 0xfff, 0x000, 0x00f, 0xff0, 0xfff},
};

static uint16_t color_table(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[32];
	if (function(call) == 0x0d) {
		for (unsigned i = 0; i < 16; ++i)
			iigs_write(bytes + 2 * i, 2, iigs_standard_colors[(qd->master_scb & IIGS_SCB_640) != 0][i]);
		return iigs_guest_write(qd->memory, call->arguments[0], bytes, 32) ? 0 : iigs_bad_pointer(call);
	}
	if (call->arguments[0] > 15)
		return BAD_TABLE;
	uint32_t table = IIGS_PALETTES + 32 * call->arguments[0];
	bool set = function(call) == 0x0e;
	if (!iigs_guest_read(qd->memory, set ? call->arguments[1] : table, bytes, 32) ||
		!iigs_guest_write(qd->memory, set ? table : call->arguments[1], bytes, 32))
		return iigs_bad_pointer(call);
	return 0;
}

static uint16_t color_entry(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[2];
	if (call->arguments[0] > 15)
		return BAD_TABLE;
	if (call->arguments[1] > 15)
		return BAD_COLOR;
	uint32_t entry = IIGS_PALETTES + 32 * call->arguments[0] + 2 * call->arguments[1];
	if (function(call) == 0x11) {
		iigs_guest_read(qd->memory, entry, bytes, 2);
		call->value = iigs_read(bytes, 2);
	} else {
		iigs_write(bytes, 2, call->arguments[2]);
		iigs_guest_write(qd->memory, entry, bytes, 2);
	}
	return 0;
}

static uint16_t line_control(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[IIGS_SCREEN_ROWS];
	switch (function(call)) {
	case 0x0c:
		/* GUESS: 320 mode, color table 0, no interrupt and no fill. The manual names the call's result only. */
		call->value = 0;
		break;
	case 0x12:
	case 0x13:
		if (call->arguments[0] >= IIGS_SCREEN_ROWS)
			return BAD_LINE;
		if (function(call) == 0x13) {
			iigs_guest_read(qd->memory, IIGS_SCBS + call->arguments[0], bytes, 1);
			call->value = bytes[0];
		} else {
			bytes[0] = (uint8_t)call->arguments[1];
			iigs_guest_write(qd->memory, IIGS_SCBS + call->arguments[0], bytes, 1);
		}
		break;
	case 0x14:
		memset(bytes, (int)(call->arguments[0] & 0xff), sizeof(bytes));
		iigs_guest_write(qd->memory, IIGS_SCBS, bytes, sizeof(bytes));
		break;
	case 0x16:
		qd->master_scb = (uint16_t)call->arguments[0];
		break;
	default:
		call->value = qd->master_scb;
	}
	return 0;
}

static void clear_screen(struct iigs_qd *qd, uint16_t color)
{
	uint8_t row[IIGS_SCREEN_ROW];
	for (unsigned i = 0; i < sizeof(row); i += 2)
		iigs_write(row + i, 2, color);
	for (unsigned y = 0; y < IIGS_SCREEN_ROWS; ++y)
		iigs_guest_write(qd->memory, IIGS_SCREEN + y * IIGS_SCREEN_ROW, row, sizeof(row));
}

/* GrafOn and GrafOff (Toolbox Reference 2, chapter 16) move the switch of the Super Hi-Res display, which a program may use without
 * QDStartUp: bit 7 of the New-Video register, with bit 6 for the picture in one piece of memory (Hardware Reference).
 */
static void show_screen(struct iigs_qd *qd, bool on)
{
	struct iigs_memory *memory = qd->memory;
	const uint32_t NEW_VIDEO = 0xe0c029;
	qd->shown = on;
	if (!memory->io_read || !memory->io_write)
		return;
	uint8_t value = memory->io_read(memory->context, NEW_VIDEO);
	memory->io_write(memory->context, NEW_VIDEO, on ? value | 0xc0 : value & ~0x80);
}

static uint16_t screen(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (function(call) == 0x15)
		clear_screen(qd, (uint16_t)call->arguments[0]);
	else
		show_screen(qd, function(call) == 0x0a);
	return 0;
}

#pragma mark Life

/* Darling's text needs no buffer. The sizes are kept for SaveBufDims (Toolbox Reference 2, "Fonts and text in QuickDraw II"): the width of
 * the widest image in bytes, and the height, the words of a row and the forced extent of the buffer.
 */
static void set_buffer(struct iigs_qd *qd, uint16_t width, uint16_t height, uint16_t extent, bool forced)
{
	/* GUESS: the words are those of the image in 640 mode and one extent; the manual does not say how the call works them out. */
	width = width ? width : IIGS_SCREEN_ROW;
	uint32_t pixels = width * 4u + extent;
	const uint16_t dims[4] = {width, height, (uint16_t)((pixels + 15) / 16), forced ? extent : 0};
	memcpy(qd->buffer_dims, dims, sizeof(dims));
}

/* What QDStartUp has allocated. The program can have disposed of it with all other blocks of its user ID. */
static void release(struct iigs_qd *qd)
{
	struct iigs_mm_block block;
	uint8_t handles[8];
	if (iigs_mm_info(qd->mm, qd->port_block, &block) && block.address == qd->standard_port &&
		iigs_guest_read(qd->memory, qd->standard_port + PORT_CLIP, handles, 8)) {
		iigs_mm_dispose(qd->mm, iigs_read(handles, 4));
		iigs_mm_dispose(qd->mm, iigs_read(handles + 4, 4));
		iigs_mm_dispose(qd->mm, qd->port_block);
	}
	if (iigs_mm_info(qd->mm, qd->screen_block, &block) && block.address == IIGS_SCREEN)
		iigs_mm_dispose(qd->mm, qd->screen_block);
	iigs_system_font_dispose(qd);
	qd->port_block = qd->screen_block = qd->system_font = 0;
}

static uint16_t start_up(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	const uint16_t fixed = IIGS_MM_LOCKED | IIGS_MM_FIXED;
	const uint8_t none[PORT_SIZE] = {0};
	uint8_t scbs[IIGS_SCREEN_ROWS], colors[32];
	uint32_t size;
	if (qd->started)
		return ALREADY_STARTED;
	qd->master_scb = (uint16_t)call->arguments[1];
	qd->owner = (uint16_t)call->arguments[3];
	uint16_t error = iigs_mm_allocate(qd->mm, PORT_SIZE, qd->owner, fixed, 0, &qd->port_block);
	if (error)
		return error;
	iigs_guest_block(qd, qd->port_block, &qd->standard_port, &size);
	iigs_guest_write(qd->memory, qd->standard_port, none, sizeof(none));
	/* The screen is a block of its own, and the start fails when something else has it. */
	if (iigs_mm_allocate(qd->mm, IIGS_SCREEN_BLOCK, qd->owner, fixed | IIGS_MM_ADDRESS, IIGS_SCREEN, &qd->screen_block)) {
		release(qd);
		return SCREEN_RESERVED;
	}
	error = iigs_system_font(qd, &qd->rom_font);
	qd->system_font = qd->rom_font;
	if (!error)
		error = iigs_open_port(qd, qd->standard_port);
	if (error) {
		release(qd);
		return error;
	}
	/* The sizes that QDStartUp gives SetBufDims: twice the height and the fbrExtent of the system font, which has it in its header */
	uint32_t font;
	if (iigs_guest_block(qd, qd->rom_font, &font, &size))
		set_buffer(qd, (uint16_t)call->arguments[2], 2 * IIGS_SYSTEM_SIZE, (uint16_t)(2 * iigs_read(qd->memory->ram + font + 10, 2)), false);
	const uint16_t *standard = iigs_standard_colors[(qd->master_scb & IIGS_SCB_640) != 0];
	memset(scbs, qd->master_scb & 0xff, sizeof(scbs));
	iigs_guest_write(qd->memory, IIGS_SCBS, scbs, sizeof(scbs));
	for (unsigned i = 0; i < 16; ++i)
		iigs_write(colors + 2 * i, 2, standard[i]);
	for (unsigned i = 0; i < 16; ++i)
		iigs_guest_write(qd->memory, IIGS_PALETTES + 32 * i, colors, sizeof(colors));
	clear_screen(qd, 0);
	if (qd->screen_mode)
		qd->screen_mode(qd->screen_context, (qd->master_scb & IIGS_SCB_640) != 0);
	qd->port = qd->standard_port;
	qd->started = qd->shown = true;
	qd->cursor_level = 0;
	return 0;
}

static uint16_t shut_down(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (!qd->started)
		return NOT_STARTED;
	if (qd->open_polygon) {
		KillPoly(qd->polygon);
		qd->polygon = NULL;
	}
	qd->open_region = qd->open_polygon = NULL;
	iigs_world_forget(qd);
	release(qd);
	qd->started = false;
	/* System 6.0.1 Reference, "Clarifications of Previous QuickDraw II Documentation": bit 8 leaves the screen on. */
	if (qd->master_scb & 0x100)
		qd->shown = true;
	else
		show_screen(qd, false);
	return 0;
}

/* QDBootInit and QDReset are for the system. */
static uint16_t nothing(struct iigs_invocation *call)
{
	(void)call;
	return 0;
}

static uint16_t status(struct iigs_invocation *call)
{
	call->value = qd_of(call)->started;
	return 0;
}

#pragma mark Pixels

/* The modes of a transfer work on the bits of the pixels (Toolbox Reference 2, "Pen modes"), not on their colors as CopyBits does for
 * maps of colors. Bit 0 is the highest of the first byte.
 */
static void merge(const uint8_t *from, int from_bit, uint8_t *to, int to_bit, int count, uint16_t mode)
{
	for (; count > 0; count -= 2, from_bit += 2, to_bit += 2) {
		unsigned shift = 6u - (unsigned)(to_bit & 7), in = from[from_bit >> 3] >> (6 - (from_bit & 7)) & 3u, mask = 3u << shift;
		uint8_t *out = &to[to_bit >> 3];
		in = (mode & 0x8000u ? ~in & 3u : in) << shift;
		switch (mode & 3u) {
		case 0: *out = (uint8_t)((*out & ~mask) | in); break;
		case 1: *out |= (uint8_t)in; break;
		case 2: *out ^= (uint8_t)in; break;
		default: *out &= (uint8_t)~in; break;
		}
	}
}

static void copy_pixels(struct iigs_qd *qd, struct iigs_world *source, struct iigs_world *target,
	const Rect *from, const Rect *to, uint16_t mode, RgnHandle clip)
{
	if (!(mode & 0x8003u)) {
		CopyBits((const BitMap *)*GetPortPixMap(source->world), (const BitMap *)*GetPortPixMap(target->world),
			from, to, srcCopy, clip);
		return;
	}
	unsigned bits = target->bits;
	const struct iigs_loc *in = &source->loc, *out = &target->loc;
	uint8_t *ram = qd->memory->ram;
	Rect clip_box = (**clip).rgnBBox;
	SectRect(&clip_box, to, &clip_box);
	for (int y = clip_box.top; y < clip_box.bottom; ++y) {
		/* The region is cut into its spans, each of which is a rectangle of whole pixels. */
		int x = clip_box.left;
		while (x < clip_box.right) {
			while (x < clip_box.right && !PtInRgn((Point){(short)y, (short)x}, clip))
				++x;
			int start = x;
			while (x < clip_box.right && PtInRgn((Point){(short)y, (short)x}, clip))
				++x;
			if (start == x)
				break;
			int sy = y - to->top + from->top - in->bounds.top, sx = start - to->left + from->left - in->bounds.left;
			int dy = y - out->bounds.top, dx = start - out->bounds.left, n = x - start;
			merge(ram + in->image + sy * in->width, sx * (int)bits, ram + out->image + dy * out->width, dx * (int)bits,
				n * (int)bits, mode);
		}
	}
}

/* Copies between images of the two modes are refused. The source is cut to its own image. */
static uint16_t transfer(struct iigs_qd *qd, const struct iigs_loc *source, struct iigs_world *target, Rect from,
	Point at, uint16_t mode, RgnHandle clip)
{
	if ((source->scb ^ target->loc.scb) & IIGS_SCB_640)
		return NOT_EQUAL_CHUNKINESS;
	struct iigs_world *in = iigs_world_for(qd, source);
	if (!in)
		return 0;
	Rect image = in->loc.bounds;
	image.bottom = (short)(image.top + (int)in->rows);
	int width = (int)(in->loc.width * 8u / in->bits);
	if (image.right > image.left + width)
		image.right = (short)(image.left + width);
	Rect cut;
	if (!SectRect(&from, &image, &cut))
		return 0;
	Rect to;
	SetRect(&to, (short)(at.h + cut.left - from.left), (short)(at.v + cut.top - from.top),
		(short)(at.h + cut.right - from.left), (short)(at.v + cut.bottom - from.top));
	copy_pixels(qd, in, target, &cut, &to, mode, clip);
	RectRgn(qd->drawn, &to);
	SectRgn(qd->drawn, clip, qd->drawn);
	return 0;
}

uint16_t iigs_pixels_to_port(struct iigs_invocation *call, struct iigs_qd *qd, const struct iigs_loc *source, const Rect *from, Point at,
	uint16_t mode, uint32_t mask)
{
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	Rect image = draw.world->loc.bounds;
	image.bottom = (short)(image.top + (int)draw.world->rows);
	RectRgn(qd->scratch[0], &image);
	SectRgn(qd->clip, qd->scratch[0], qd->scratch[0]);
	if (mask && !iigs_get_region(qd, mask, qd->scratch[1])) {
		iigs_draw_end(&draw);
		return IIGS_MM_HANDLE;
	}
	if (mask)
		SectRgn(qd->scratch[0], qd->scratch[1], qd->scratch[0]);
	/* GUESS: the pen mask does not count. The manual names only the visible and the clipping region for the call. */
	draw.masked = false;
	if ((int16_t)port_get(qd, PORT_PEN_VISIBLE, 2) >= 0)
		error = transfer(qd, source, draw.world, *from, at, mode, qd->scratch[0]);
	iigs_draw_end(&draw);
	return error;
}

static uint16_t pixels_to_port(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[16];
	Rect from;
	struct iigs_loc source;
	if (!iigs_guest_read(qd->memory, call->arguments[0], bytes, sizeof(bytes)) ||
		!iigs_get_rect(qd->memory, call->arguments[1], &from))
		return iigs_bad_pointer(call);
	iigs_unpack_loc(bytes, &source);
	return iigs_pixels_to_port(call, qd, &source, &from, (Point){word(call, 3), word(call, 2)}, (uint16_t)call->arguments[4], 0);
}

uint16_t iigs_pixels_to_image(struct iigs_qd *qd, const struct iigs_loc *source, const struct iigs_loc *target, const Rect *from, Point at,
	uint16_t mode, uint32_t mask)
{
	/* Look the source up first: the look-up of the target must not push it out of the cache. */
	iigs_world_for(qd, source);
	struct iigs_world *world = iigs_world_for(qd, target);
	if (!world)
		return 0;
	Rect image = target->bounds;
	image.bottom = (short)(image.top + (int)world->rows);
	RectRgn(qd->scratch[0], &image);
	/* GUESS: no handle means no clipping. */
	if (mask) {
		if (!iigs_get_region(qd, mask, qd->scratch[1]))
			return IIGS_MM_HANDLE;
		SectRgn(qd->scratch[0], qd->scratch[1], qd->scratch[0]);
	}
	CGrafPtr port;
	GDHandle device;
	GetGWorld(&port, &device);
	SetGWorld(world->world, NULL);
	RectRgn(qd->scratch[1], &image);
	SetClip(qd->scratch[1]);
	struct iigs_draw draw = {.qd = qd, .world = world};
	iigs_keep_pixels(&draw, &image);
	uint16_t error = transfer(qd, source, world, *from, at, mode, qd->scratch[0]);
	SetGWorld(port, device);
	iigs_shadow_pixels(&draw);
	return error;
}

static uint16_t paint_pixels(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t block[22], bytes[16];
	struct iigs_loc source, target;
	Rect from;
	Point at;
	if (!iigs_guest_read(qd->memory, call->arguments[0], block, sizeof(block)) ||
		!iigs_guest_read(qd->memory, iigs_read(block, 4), bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_unpack_loc(bytes, &source);
	if (!iigs_guest_read(qd->memory, iigs_read(block + 4, 4), bytes, sizeof(bytes)) ||
		!iigs_get_rect(qd->memory, iigs_read(block + 8, 4), &from) ||
		!iigs_get_point(qd->memory, iigs_read(block + 12, 4), &at))
		return iigs_bad_pointer(call);
	iigs_unpack_loc(bytes, &target);
	return iigs_pixels_to_image(qd, &source, &target, &from, at, (uint16_t)iigs_read(block + 16, 2), iigs_read(block + 18, 4));
}

/* ScrollRect fills what is uncovered with the background pattern and gives it back as a region. */
static uint16_t scroll(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	Rect rect;
	if (!iigs_get_rect(qd->memory, call->arguments[0], &rect))
		return iigs_bad_pointer(call);
	struct iigs_draw draw;
	uint16_t error;
	if (!iigs_draw_begin(qd, &draw, &error))
		return start_error(qd, call, error);
	ScrollRect(&rect, word(call, 1), word(call, 2), qd->scratch[1]);
	RectRgn(qd->drawn, &rect);
	iigs_draw_end(&draw);
	return call->arguments[3] ? iigs_put_region(qd, call->arguments[3], qd->scratch[1]) : 0;
}

/* The coordinates are those of the port: "global" in the text of the call has the same meaning as in MoveTo and LineTo, which
 * Toolbox Reference 3 corrects. GUESS for this call.
 */
static uint16_t get_pixel(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	uint8_t bytes[16];
	struct iigs_loc loc;
	if (!qd->started)
		return NOT_STARTED;
	if (!iigs_guest_read(qd->memory, qd->port, bytes, sizeof(bytes)))
		return iigs_bad_pointer(call);
	iigs_unpack_loc(bytes, &loc);
	int x = word(call, 0) - loc.bounds.left, y = word(call, 1) - loc.bounds.top;
	unsigned bits = loc.scb & IIGS_SCB_640 ? 2 : 4;
	if (x < 0 || y < 0 || x >= (int)(loc.width * 8u / bits))
		return 0;
	uint32_t address = loc.image + (uint32_t)y * loc.width + (uint32_t)x * bits / 8;
	if (iigs_guest_read(qd->memory, address, bytes, 1))
		call->value = (bytes[0] >> (8 - bits - ((unsigned)x * bits & 7u))) & ((1u << bits) - 1);
	return 0;
}

#pragma mark Text

/* The bytes that a text call names: a character, a Pascal string, a C string or a text with a length */
static bool text_of(struct iigs_invocation *call, unsigned kind, const uint8_t **text, uint32_t *length, uint8_t *one)
{
	struct iigs_memory *memory = call->memory;
	uint32_t address = call->arguments[0];
	if (kind == 0) {
		*one = (uint8_t)address;
		*text = one;
		*length = 1;
		return true;
	}
	if (kind == 3)
		*length = call->arguments[1];
	else if (!iigs_guest_range(memory, address, 1, false))
		return false;
	if (kind == 1) {
		*length = memory->ram[address];
		++address;
	} else if (kind == 2) {
		uint32_t end = address;
		while (iigs_guest_range(memory, end, 1, false) && memory->ram[end] && end - address < 0xffff)
			++end;
		*length = end - address;
	}
	if (!iigs_guest_range(memory, address, *length, false))
		return false;
	*text = memory->ram + address;
	return true;
}

static uint16_t text_call(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	unsigned number = function(call) - 0xa4;
	const uint8_t *text;
	uint32_t length;
	uint8_t one;
	if (!qd->started)
		return NOT_STARTED;
	if (!text_of(call, number & 3, &text, &length, &one) || !iigs_guest_range(qd->memory, qd->port, PORT_SIZE, true))
		return iigs_bad_pointer(call);
	if (number < 4)
		return iigs_text_draw(qd, text, length);
	if (number < 8) {
		int16_t width = 0;
		uint16_t error = iigs_text_width(qd, text, length, &width);
		call->value = (uint16_t)width;
		return error;
	}
	Rect bounds;
	uint16_t error = iigs_text_bounds(qd, text, length, &bounds);
	if (!error && !iigs_put_rect(qd->memory, call->arguments[(number & 3) == 3 ? 2 : 1], &bounds))
		return iigs_bad_pointer(call);
	return error;
}

static uint16_t font_info(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	int16_t info[4];
	uint8_t bytes[8];
	if (!qd->started)
		return NOT_STARTED;
	uint16_t error = iigs_text_info(qd, info);
	if (error)
		return error;
	for (unsigned i = 0; i < 4; ++i)
		iigs_write(bytes + 2 * i, 2, (uint16_t)info[i]);
	return iigs_guest_write(qd->memory, call->arguments[0], bytes, 8) ? 0 : iigs_bad_pointer(call);
}

static uint16_t system_font(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	if (function(call) == 0xb2)
		qd->system_font = call->arguments[0];
	else
		call->value = qd->system_font;
	return 0;
}

static uint16_t buffer_dims(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	const uint32_t *arguments = call->arguments;
	uint8_t bytes[8];
	switch (function(call)) {
	case 0xcb: case 0xcc:
		set_buffer(qd, (uint16_t)arguments[0], (uint16_t)arguments[1], (uint16_t)arguments[2], function(call) == 0xcc);
		return 0;
	case 0xcd:
		for (unsigned i = 0; i < 4; ++i)
			iigs_write(bytes + 2 * i, 2, qd->buffer_dims[i]);
		return iigs_guest_write(qd->memory, arguments[0], bytes, 8) ? 0 : iigs_bad_pointer(call);
	case 0xce:
		if (!iigs_guest_read(qd->memory, arguments[0], bytes, 8))
			return iigs_bad_pointer(call);
		for (unsigned i = 0; i < 4; ++i)
			qd->buffer_dims[i] = (uint16_t)iigs_read(bytes + 2 * i, 2);
		return 0;
	default:
		/* InflateTextBuffer: every font fits. */
		return 0;
	}
}

#pragma mark The cursor

/* The cursor is not drawn into the guest's screen: whoever shows the screen puts it on top. */
static uint16_t cursor(struct iigs_invocation *call)
{
	struct iigs_qd *qd = qd_of(call);
	switch (function(call)) {
	case 0x8e: {
		uint8_t size[4];
		if (!iigs_guest_read(qd->memory, call->arguments[0], size, 4))
			return iigs_bad_pointer(call);
		uint32_t bytes = iigs_read(size, 2) * iigs_read(size + 2, 2) * 4 + 8;
		if (!iigs_guest_range(qd->memory, call->arguments[0], bytes, false))
			return iigs_bad_pointer(call);
		qd->cursor = call->arguments[0];
		break;
	}
	case 0x8f:
		call->value = qd->cursor;
		break;
	case 0x90:
		--qd->cursor_level;
		break;
	case 0x91:
		if (qd->cursor_level < 0)
			++qd->cursor_level;
		break;
	case 0x92:
		/* Whoever follows the mouse clears this when it moves. */
		qd->cursor_obscured = true;
		break;
	default:
		qd->cursor = 0;
		qd->cursor_obscured = false;
		qd->cursor_level = 0;
	}
	return 0;
}

static const iigs_handler handlers[] = {
	[0x01] = nothing, [0x02] = start_up, [0x03] = shut_down, [0x05] = nothing, [0x06] = status, [0x0a] = screen, [0x0b] = screen, [0x0c] = line_control,
	[0x0d] = color_table, [0x0e] = color_table, [0x0f] = color_table, [0x10] = color_entry, [0x11] = color_entry, [0x12] = line_control,
	[0x13] = line_control, [0x14] = line_control, [0x15] = screen, [0x16] = line_control, [0x17] = line_control, [0x18] = open_port,
	[0x19] = open_port, [0x1a] = close_port, [0x1b] = current_port, [0x1c] = current_port, [0x1d] = port_copy, [0x1e] = port_copy,
	[0x1f] = port_copy, [0x20] = port_copy, [0x21] = port_geometry, [0x22] = port_geometry, [0x23] = port_geometry, [0x24] = port_region,
	[0x25] = port_region, [0x26] = port_region, [0x27] = port_pen_level, [0x28] = port_pen_level, [0x29] = port_copy, [0x2a] = port_copy,
	[0x2b] = port_copy, [0x2c] = port_pen_size, [0x2d] = port_copy, [0x2e] = port_field, [0x2f] = port_field, [0x30] = port_copy,
	[0x31] = port_copy, [0x32] = port_copy, [0x33] = port_copy, [0x34] = port_copy, [0x35] = port_copy, [0x36] = pen_normal,
	[0x37] = solid_pattern, [0x38] = solid_pattern, [0x39] = solid_pattern, [0x3a] = move_pen, [0x3b] = move_pen, [0x3c] = line,
	[0x3d] = line, [0x3e] = port_field, [0x3f] = port_field, [0x40] = port_field, [0x41] = port_field, [0x42] = port_field,
	[0x43] = port_field, [0x44] = port_field, [0x45] = port_field, [0x46] = port_field, [0x47] = port_field, [0x48] = port_field,
	[0x49] = port_field, [0x4a] = rectangle, [0x4b] = rectangle, [0x4c] = rectangle, [0x4d] = rectangle, [0x4e] = rectangle,
	[0x4f] = rectangle, [0x50] = rectangle, [0x51] = rectangle, [0x52] = rectangle, [0x53] = shape, [0x54] = shape, [0x55] = shape,
	[0x56] = shape, [0x57] = shape, [0x58] = shape, [0x59] = shape, [0x5a] = shape, [0x5b] = shape, [0x5c] = shape, [0x5d] = shape,
	[0x5e] = shape, [0x5f] = shape, [0x60] = shape, [0x61] = shape, [0x62] = shape, [0x63] = shape, [0x64] = shape, [0x65] = shape,
	[0x66] = shape, [0x67] = region_life, [0x68] = region_life, [0x69] = region_set, [0x6a] = region_set, [0x6b] = region_set,
	[0x6c] = region_set, [0x6d] = open_region, [0x6e] = close_region, [0x6f] = region_set, [0x70] = region_set, [0x71] = region_combine,
	[0x72] = region_combine, [0x73] = region_combine, [0x74] = region_combine, [0x75] = region_test, [0x76] = region_test,
	[0x77] = region_combine, [0x78] = region_test, [0x79] = draw_region, [0x7a] = draw_region, [0x7b] = draw_region,
	[0x7c] = draw_region, [0x7d] = draw_region, [0x7e] = scroll, [0x7f] = paint_pixels, [0x80] = point, [0x81] = point, [0x82] = point,
	[0x83] = point, [0x84] = convert_point, [0x85] = convert_point, [0x86] = random_number, [0x87] = random_number, [0x88] = get_pixel,
	[0x89] = map, [0x8a] = map, [0x8b] = map, [0x8c] = map, [0x8e] = cursor, [0x8f] = cursor, [0x90] = cursor, [0x91] = cursor,
	[0x92] = cursor, [0x94] = port_field, [0x95] = port_field, [0x96] = font_info, [0x98] = port_field, [0x99] = port_field, [0x9a] = port_field,
	[0x9b] = port_field, [0x9c] = port_field, [0x9d] = port_field, [0x9e] = port_field, [0x9f] = port_field, [0xa0] = port_field,
	[0xa1] = port_field, [0xa2] = port_field, [0xa3] = port_field, [0xa4] = text_call, [0xa5] = text_call, [0xa6] = text_call,
	[0xa7] = text_call, [0xa8] = text_call, [0xa9] = text_call, [0xaa] = text_call, [0xab] = text_call, [0xac] = text_call,
	[0xad] = text_call, [0xae] = text_call, [0xaf] = text_call, [0xb0] = port_field, [0xb1] = port_field, [0xb2] = system_font,
	[0xb3] = system_font, [0xb4] = port_region,
	[0xb5] = port_region, [0xbc] = draw_polygon, [0xbd] = draw_polygon, [0xbe] = draw_polygon, [0xbf] = draw_polygon,
	[0xc0] = draw_polygon, [0xc1] = open_polygon, [0xc2] = close_polygon, [0xc3] = kill_polygon, [0xc4] = move_polygon,
	[0xc5] = move_polygon, [0xc6] = port_field, [0xc7] = port_field, [0xc8] = port_field, [0xc9] = port_field, [0xca] = cursor,
	[0xcb] = buffer_dims, [0xcc] = buffer_dims, [0xcd] = buffer_dims, [0xce] = buffer_dims, [0xd7] = buffer_dims,
	[0xd0] = port_field, [0xd1] = port_field, [0xd2] = port_field, [0xd3] = port_field, [0xd4] = port_field, [0xd5] = port_field,
	[0xd6] = pixels_to_port,
};

static const struct iigs_handler_table table = IIGS_HANDLER_TABLE(handlers);

bool iigs_qd_register(struct iigs_qd *qd, struct iigs_dispatch *dispatch)
{
	/* The version of System 6.0.1 (its reference, "New Features of QuickDraw II") */
	return iigs_dispatch_register(dispatch, 0x04, (struct iigs_toolset){.version = 0x0308, .handlers = &table, .context = qd});
}
