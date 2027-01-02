// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The guest's port records and the Darling worlds behind them (iigs_grafport.h).

#include "iigs_grafport.h"

#include <stdlib.h>
#include <string.h>

uint16_t iigs_bad_pointer(struct iigs_invocation *call)
{
	call->dispatch->result.stop = IIGS_DISPATCH_BAD_FRAME;
	return 0;
}

Rect iigs_unpack_rect(const uint8_t *bytes)
{
	return (Rect){(short)iigs_read(bytes, 2), (short)iigs_read(bytes + 2, 2),
		(short)iigs_read(bytes + 4, 2), (short)iigs_read(bytes + 6, 2)};
}

void iigs_pack_rect(uint8_t *bytes, const Rect *rect)
{
	iigs_write(bytes, 2, (uint16_t)rect->top);
	iigs_write(bytes + 2, 2, (uint16_t)rect->left);
	iigs_write(bytes + 4, 2, (uint16_t)rect->bottom);
	iigs_write(bytes + 6, 2, (uint16_t)rect->right);
}

bool iigs_get_rect(const struct iigs_memory *memory, uint32_t address, Rect *rect)
{
	uint8_t bytes[8];
	if (!iigs_guest_read(memory, address, bytes, sizeof(bytes)))
		return false;
	*rect = iigs_unpack_rect(bytes);
	return true;
}

bool iigs_put_rect(struct iigs_memory *memory, uint32_t address, const Rect *rect)
{
	uint8_t bytes[8];
	iigs_pack_rect(bytes, rect);
	return iigs_guest_write(memory, address, bytes, sizeof(bytes));
}

bool iigs_get_point(const struct iigs_memory *memory, uint32_t address, Point *point)
{
	uint8_t bytes[4];
	if (!iigs_guest_read(memory, address, bytes, sizeof(bytes)))
		return false;
	*point = (Point){(short)iigs_read(bytes, 2), (short)iigs_read(bytes + 2, 2)};
	return true;
}

bool iigs_put_point(struct iigs_memory *memory, uint32_t address, Point point)
{
	uint8_t bytes[4];
	iigs_write(bytes, 2, (uint16_t)point.v);
	iigs_write(bytes + 2, 2, (uint16_t)point.h);
	return iigs_guest_write(memory, address, bytes, sizeof(bytes));
}

void iigs_unpack_loc(const uint8_t *bytes, struct iigs_loc *loc)
{
	*loc = (struct iigs_loc){.scb = (uint16_t)iigs_read(bytes, 2), .image = iigs_read(bytes + 2, 4),
		.width = (uint16_t)iigs_read(bytes + 6, 2), .bounds = iigs_unpack_rect(bytes + 8)};
}

void iigs_pack_loc(uint8_t *bytes, const struct iigs_loc *loc)
{
	iigs_write(bytes, 2, loc->scb);
	iigs_write(bytes + 2, 4, loc->image);
	iigs_write(bytes + 6, 2, loc->width);
	iigs_pack_rect(bytes + 8, &loc->bounds);
}

#pragma mark Handles

/* A master pointer is the address of the block in its first four bytes (Toolbox Reference 1, Memory Manager). */
bool iigs_guest_block(struct iigs_qd *qd, uint32_t handle, uint32_t *address, uint32_t *size)
{
	struct iigs_mm_block block;
	if (!iigs_mm_info(qd->mm, handle, &block) || !block.address ||
		!iigs_guest_range(qd->memory, block.address, block.size, true))
		return false;
	*address = block.address;
	*size = block.size;
	return true;
}

uint16_t iigs_resize(struct iigs_qd *qd, uint32_t handle, uint32_t size)
{
	uint32_t arguments[5] = {size, handle}, result = 0;
	return iigs_mm_call(qd->mm, 0x19, 0, arguments, &result);
}

/* A region is its size, its bounding box and, unless it is a rectangle, the inversion points of each scan line
 * (Toolbox Reference 2, "Regions"). Darling's QuickDraw keeps the same words, in this processor's byte order,
 * which is the guest's.
 */
enum { REGION_HEADER = 10 };

/* A region ends each scan line, and itself, with the largest coordinate, which is $3FFF (Technical Note 34) and not the $7FFF of the
 * Macintosh.
 */
enum { END_OF_LINE = 0x3fff, HOST_END = 0x7fff };

bool iigs_get_region(struct iigs_qd *qd, uint32_t handle, RgnHandle region)
{
	uint32_t address, size;
	if (!iigs_guest_block(qd, handle, &address, &size) || size < REGION_HEADER)
		return false;
	const uint8_t *bytes = qd->memory->ram + address;
	uint32_t length = iigs_read(bytes, 2);
	Rect box = iigs_unpack_rect(bytes + 2);
	if (length > size || (length & 1))
		return false;
	if (length <= REGION_HEADER) {
		SetRectRgn(region, box.left, box.top, box.right, box.bottom);
		return true;
	}
	/* The scan lines go down and the points go right; Darling is not given data that does not. */
	uint32_t at = REGION_HEADER;
	int line = box.top - 1;
	bool ended = false;
	while (at + 2 <= length) {
		int value = (int16_t)iigs_read(bytes + at, 2);
		at += 2;
		if (value >= END_OF_LINE) {
			ended = true;
			break;
		}
		if (value <= line)
			return false;
		line = value;
		int point = -0x8000;
		unsigned points = 0;
		for (;;) {
			if (at + 2 > length)
				return false;
			value = (int16_t)iigs_read(bytes + at, 2);
			at += 2;
			if (value >= END_OF_LINE)
				break;
			if (value <= point)
				return false;
			point = value;
			++points;
		}
		if (points & 1)
			return false;
	}
	if (!ended)
		return false;
	Handle data = NewHandle((Size)length);
	if (!data)
		return false;
	/* Darling takes the region data of a program in the byte order of resources. */
	for (uint32_t i = 0; i < length; i += 2) {
		int value = (int16_t)iigs_read(bytes + i, 2);
		if (i >= REGION_HEADER && value >= END_OF_LINE)
			value = HOST_END;
		(*data)[i] = (char)(value >> 8);
		(*data)[i + 1] = (char)value;
	}
	CopyRgn((RgnHandle)data, region);
	DisposeRgn((RgnHandle)data);
	return true;
}

uint16_t iigs_put_region(struct iigs_qd *qd, uint32_t handle, RgnHandle region)
{
	uint32_t length = (uint16_t)(**region).rgnSize, address, size;
	uint16_t error = iigs_resize(qd, handle, length);
	if (error)
		return error;
	if (!iigs_guest_block(qd, handle, &address, &size))
		return IIGS_MM_HANDLE;
	uint8_t *bytes = qd->memory->ram + address;
	memcpy(bytes, *region, length);
	for (uint32_t i = REGION_HEADER; i + 2 <= length; i += 2)
		if (iigs_read(bytes + i, 2) == HOST_END)
			iigs_write(bytes + i, 2, END_OF_LINE);
	return 0;
}

uint16_t iigs_new_region(struct iigs_qd *qd, uint32_t *handle)
{
	uint16_t error = iigs_mm_allocate(qd->mm, REGION_HEADER, qd->owner, 0, 0, handle);
	if (error)
		return error;
	SetEmptyRgn(qd->scratch[0]);
	return iigs_put_region(qd, *handle, qd->scratch[0]);
}

#pragma mark Worlds

/* QuickDraw II combines the bits of the pixel values (Toolbox Reference 2, Table 16-9). Darling's QuickDraw combines the
 * inverted color components of a pixel pattern and the destination, bit by bit. With a color table in which each
 * component is the inverse of some bits of the pixel value the two are the same, for every mode. The color table of the
 * screen has no part in it: it is used when the picture is shown.
 */
static uint16_t spread(unsigned bits)
{
	return (uint16_t)~(bits * 0x5555u);
}

static CTabHandle bit_colors(unsigned bits)
{
	unsigned count = 1u << bits;
	CTabHandle table = (CTabHandle)NewHandleClear((Size)(8 + 8 * count));
	if (!table)
		return NULL;
	(**table).ctSeed = GetCTSeed();
	(**table).ctSize = (short)(count - 1);
	for (unsigned i = 0; i < count; ++i) {
		ColorSpec *color = &(**table).ctTable[i];
		color->value = (short)i;
		if (bits == 4)
			color->rgb = (RGBColor){spread(i >> 2), spread(i & 3), 0xffff};
		else
			color->rgb = (RGBColor){spread(i), spread(i), spread(i)};
	}
	return table;
}

static PixPatHandle new_pattern(struct iigs_qd *qd, unsigned bits)
{
	PixPatHandle pattern = NewPixPat();
	if (!pattern)
		return NULL;
	PixMapHandle map = (**pattern).patMap;
	(**pattern).patType = 1;
	(**map).pixelType = 0;
	(**map).cmpCount = 1;
	(**map).pixelSize = (**map).cmpSize = (short)bits;
	CTabHandle colors = qd->bit_colors[bits == 2];
	if (HandToHand((Handle *)&colors) != noErr) {
		DisposePixPat(pattern);
		return NULL;
	}
	if ((**map).pmTable)
		DisposeCTable((**map).pmTable);
	(**map).pmTable = colors;
	SetHandleSize((**pattern).patData, IIGS_PATTERN_BYTES);
	return pattern;
}

/* A pattern of 320 mode is 8 by 8 pixels of 4 bits. In 640 mode it is 8 by 8 pixels of 2 bits, or 16 by 8 when the port asks
 * for it (wide; Toolbox Reference 3, "New features of QuickDraw II").
 */
void iigs_set_pattern(PixPatHandle pattern, const uint8_t *bytes, unsigned bits, bool wide)
{
	unsigned pixels = wide && bits == 2 ? 16 : 8;
	PixMapHandle map = (**pattern).patMap;
	(**map).rowBytes = (short)(0x8000u | (pixels * bits / 8));
	SetRect(&(**map).bounds, 0, 0, (short)pixels, 8);
	memcpy(*(**pattern).patData, bytes, IIGS_PATTERN_BYTES);
	(**pattern).patXValid = -1;
}

static void drop_world(struct iigs_world *world)
{
	if (!world->world)
		return;
	DisposePixPat(world->pen);
	DisposePixPat(world->back);
	DisposePixPat(world->fill);
	DisposeGWorld(world->world);
	*world = (struct iigs_world){0};
}

void iigs_world_forget(struct iigs_qd *qd)
{
	for (unsigned i = 0; i < IIGS_WORLDS; ++i)
		drop_world(&qd->worlds[i]);
}

static bool same_loc(const struct iigs_loc *a, const struct iigs_loc *b)
{
	return !((a->scb ^ b->scb) & IIGS_SCB_640) && a->image == b->image && a->width == b->width &&
		EqualRect(&a->bounds, &b->bounds);
}

struct iigs_world *iigs_world_for(struct iigs_qd *qd, const struct iigs_loc *loc)
{
	struct iigs_world *slot = NULL;
	for (unsigned i = 0; i < IIGS_WORLDS; ++i) {
		struct iigs_world *world = &qd->worlds[i];
		if (world->world && same_loc(&world->loc, loc)) {
			world->used = ++qd->clock;
			return world;
		}
		if (world == qd->open_region || world == qd->open_polygon)
			continue;
		if (!slot || world->used < slot->used)
			slot = world;
	}
	if (!slot || !loc->width || loc->width > 0x3ffe || EmptyRect(&loc->bounds))
		return NULL;
	drop_world(slot);
	unsigned bits = loc->scb & IIGS_SCB_640 ? 2 : 4;
	Rect bounds = loc->bounds;
	/* The part of the image that the row width and the guest's memory have room for */
	int right = bounds.left + (int)(loc->width * 8u / bits);
	if (bounds.right > right)
		bounds.right = (short)right;
	unsigned rows = (unsigned)(bounds.bottom - bounds.top);
	unsigned fit = 0;
	while (fit < rows && iigs_guest_range(qd->memory, loc->image + fit * loc->width, loc->width, true))
		++fit;
	if (!fit)
		return NULL;
	bounds.bottom = (short)(bounds.top + (int)fit);
	GWorldPtr world;
	if (NewGWorldFromPtr(&world, bits, &bounds, qd->bit_colors[bits == 2], NULL, 0,
		(Ptr)(qd->memory->ram + loc->image), loc->width) != noErr)
		return NULL;
	*slot = (struct iigs_world){.loc = *loc, .world = world, .bits = bits, .rows = fit, .used = ++qd->clock,
		.pen = new_pattern(qd, bits), .back = new_pattern(qd, bits), .fill = new_pattern(qd, bits)};
	return slot;
}

#pragma mark Drawing

static bool shadowed(const struct iigs_memory *memory, uint32_t address, uint32_t size)
{
	if (memory->shadow_write)
		for (uint32_t page = address >> 8; size && page <= (address + size - 1) >> 8; ++page)
			if (memory->page[page] & IIGS_PAGE_SHADOW)
				return true;
	return false;
}

void iigs_keep_pixels(struct iigs_draw *draw, const Rect *limits)
{
	const struct iigs_loc *loc = &draw->world->loc;
	Rect image = {loc->bounds.top, loc->bounds.left, (short)(loc->bounds.top + (int)draw->world->rows), loc->bounds.right}, box;
	SetEmptyRgn(draw->qd->drawn);
	if (!SectRect(limits, &image, &box))
		return;
	draw->before_address = loc->image + (uint32_t)(box.top - image.top) * loc->width;
	draw->before_size = (uint32_t)(box.bottom - box.top) * loc->width;
	if (!draw->masked && !shadowed(draw->qd->memory, draw->before_address, draw->before_size))
		return;
	draw->before = malloc(draw->before_size);
	if (draw->before)
		memcpy(draw->before, draw->qd->memory->ram + draw->before_address, draw->before_size);
}

void iigs_shadow_pixels(struct iigs_draw *draw)
{
	struct iigs_memory *memory = draw->qd->memory;
	const struct iigs_loc *loc = &draw->world->loc;
	int per_byte = (int)(8 / draw->world->bits), first = loc->bounds.top + (int)((draw->before_address - loc->image) / loc->width);
	if (draw->before && shadowed(memory, draw->before_address, draw->before_size))
		for (uint32_t i = 0; i < draw->before_size; ++i) {
			uint32_t at = draw->before_address + i;
			if (!(memory->page[at >> 8] & IIGS_PAGE_SHADOW))
				continue;
			int y = first + (int)(i / loc->width), x = loc->bounds.left + (int)(i % loc->width) * per_byte;
			bool written = memory->ram[at] != draw->before[i];
			for (int p = 0; p < per_byte && !written; ++p)
				written = PtInRgn((Point){(short)y, (short)(x + p)}, draw->qd->drawn);
			if (written)
				memory->shadow_write(memory->context, at, memory->ram[at]);
		}
	free(draw->before);
	draw->before = NULL;
}

/* Drawing is limited to the image, the port rectangle, the clipping and the visible region (Toolbox Reference 2,
 * "Drawing to the screen and elsewhere"). Darling's world has the image as its limit.
 */
static void set_clip(struct iigs_qd *qd, const uint8_t *port)
{
	Rect rect = iigs_unpack_rect(port + PORT_RECT);
	RectRgn(qd->clip, &rect);
	static const unsigned fields[2] = {PORT_CLIP, PORT_VIS};
	for (unsigned i = 0; i < 2; ++i) {
		if (iigs_get_region(qd, iigs_read(port + fields[i], 4), qd->scratch[0]))
			SectRgn(qd->clip, qd->scratch[0], qd->clip);
		else
			SetEmptyRgn(qd->clip);
	}
	SetClip(qd->clip);
}

/* The pen draws only the pixels whose bit in the mask is on (Toolbox Reference 2, "How QuickDraw II draws"). The Macintosh
 * pen has no mask, so the others get back what they had.
 */
static void restore_masked(struct iigs_draw *draw)
{
	const struct iigs_loc *loc = &draw->world->loc;
	unsigned bits = draw->world->bits, per_byte = 8 / bits;
	const uint8_t *mask = draw->port + PORT_PEN_MASK;
	int first = loc->bounds.top + (int)((draw->before_address - loc->image) / loc->width);
	uint8_t *now = draw->qd->memory->ram + draw->before_address;
	for (uint32_t i = 0; i < draw->before_size; ++i) {
		if (now[i] == draw->before[i])
			continue;
		uint8_t row = mask[(unsigned)(first + (int)(i / loc->width)) & 7u];
		uint8_t keep = 0;
		for (unsigned p = 0; p < per_byte; ++p) {
			unsigned x = (unsigned)(loc->bounds.left + (int)(i % loc->width * per_byte + p));
			if (!(row & (0x80u >> (x & 7u))))
				keep |= (uint8_t)(((1u << bits) - 1) << (8 - bits * (p + 1)));
		}
		now[i] = (uint8_t)((now[i] & ~keep) | (draw->before[i] & keep));
	}
}

static void set_pen(struct iigs_world *world, const uint8_t *port)
{
	bool wide = (iigs_read(port + PORT_ARC_ROT, 2) & 0x8000u) != 0;
	iigs_set_pattern(world->pen, port + PORT_PEN_PATTERN, world->bits, wide);
	iigs_set_pattern(world->back, port + PORT_BACK_PATTERN, world->bits, wide);
	PenPixPat(world->pen);
	BackPixPat(world->back);
	PenSize((short)iigs_read(port + PORT_PEN_SIZE + 2, 2), (short)iigs_read(port + PORT_PEN_SIZE, 2));
	uint32_t mode = iigs_read(port + PORT_PEN_MODE, 2);
	PenMode((short)(patCopy + (mode & 3u) + (mode & 0x8000u ? 4 : 0)));
	/* Only when the program has moved it: MoveTo ends the outline that a region which is being defined collects. */
	Point pen, at = {(short)iigs_read(port + PORT_PEN, 2), (short)iigs_read(port + PORT_PEN + 2, 2)};
	GetPen(&pen);
	if (!EqualPt(pen, at))
		MoveTo(at.h, at.v);
	int visible = (int16_t)iigs_read(port + PORT_PEN_VISIBLE, 2);
	for (; world->visible > visible && world->visible > -0x100; --world->visible)
		HidePen();
	for (; world->visible < visible && world->visible < 0x100; ++world->visible)
		ShowPen();
}

bool iigs_draw_begin(struct iigs_qd *qd, struct iigs_draw *draw, uint16_t *error)
{
	*draw = (struct iigs_draw){.qd = qd};
	*error = 0;
	if (!qd->started) {
		*error = 0x0403;
		return false;
	}
	if (!iigs_guest_read(qd->memory, qd->port, draw->port, PORT_SIZE))
		return false;
	struct iigs_loc loc;
	iigs_unpack_loc(draw->port, &loc);
	/* A region or polygon that is being collected stays in the world where it was opened. */
	if (qd->open_region && qd->open_region_port == qd->port)
		draw->world = qd->open_region;
	else if (qd->open_polygon && qd->open_polygon_port == qd->port)
		draw->world = qd->open_polygon;
	else
		draw->world = iigs_world_for(qd, &loc);
	if (!draw->world)
		return false;
	GetGWorld(&draw->old_port, &draw->old_device);
	SetGWorld(draw->world->world, NULL);
	set_clip(qd, draw->port);
	set_pen(draw->world, draw->port);
	for (unsigned i = 0; i < IIGS_MASK_BYTES; ++i)
		draw->masked |= draw->port[PORT_PEN_MASK + i] != 0xff;
	Rect box = (**qd->clip).rgnBBox;
	iigs_keep_pixels(draw, &box);
	return true;
}

void iigs_draw_end(struct iigs_draw *draw)
{
	struct iigs_qd *qd = draw->qd;
	Point pen;
	GetPen(&pen);
	iigs_put_point(qd->memory, qd->port + PORT_PEN, pen);
	if (draw->before && draw->masked)
		restore_masked(draw);
	if (draw->world->visible < 0)
		SetEmptyRgn(qd->drawn);
	SectRgn(qd->drawn, qd->clip, qd->drawn);
	iigs_shadow_pixels(draw);
	SetGWorld(draw->old_port, draw->old_device);
}

void iigs_solid_pattern(uint8_t *bytes, uint16_t color, bool mode640)
{
	unsigned value = mode640 ? (color & 3u) * 0x55u : (color & 15u) * 0x11u;
	memset(bytes, (int)value, IIGS_PATTERN_BYTES);
}

void iigs_word_pattern(uint8_t *bytes, uint16_t color)
{
	for (unsigned i = 0; i < IIGS_PATTERN_BYTES; i += 2)
		iigs_write(bytes + i, 2, color);
}

void iigs_draw_word_pattern(struct iigs_draw *draw, uint16_t pattern)
{
	uint8_t bytes[IIGS_PATTERN_BYTES];
	iigs_word_pattern(bytes, pattern);
	iigs_set_pattern(draw->world->fill, bytes, draw->world->bits, false);
	PenPixPat(draw->world->fill);
	PenMode(patCopy);
}

void iigs_port_word(struct iigs_qd *qd, unsigned offset, uint16_t value)
{
	uint8_t bytes[2];
	iigs_write(bytes, 2, value);
	iigs_guest_write(qd->memory, qd->port + offset, bytes, 2);
}

#pragma mark Life

bool iigs_qd_create(struct iigs_qd *qd, struct iigs_memory *memory, struct iigs_mm *mm)
{
	*qd = (struct iigs_qd){.memory = memory, .mm = mm, .seed = 1, .resource_file = -1};
	qd->bit_colors[0] = bit_colors(4);
	qd->bit_colors[1] = bit_colors(2);
	qd->clip = NewRgn();
	qd->drawn = NewRgn();
	for (unsigned i = 0; i < 3; ++i)
		qd->scratch[i] = NewRgn();
	return qd->bit_colors[0] && qd->bit_colors[1] && qd->clip && qd->drawn && qd->scratch[2];
}

void iigs_qd_destroy(struct iigs_qd *qd)
{
	iigs_world_forget(qd);
	iigs_text_close(qd);
	DisposeRgn(qd->clip);
	DisposeRgn(qd->drawn);
	for (unsigned i = 0; i < 3; ++i)
		DisposeRgn(qd->scratch[i]);
	DisposeCTable(qd->bit_colors[0]);
	DisposeCTable(qd->bit_colors[1]);
	*qd = (struct iigs_qd){0};
}
