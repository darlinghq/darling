// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// A small image that the tests of QuickDraw II draw into, and the same image worked out pixel by pixel from the manual's description. The
// operations are on pixel values, so there are no colors.
#ifndef IIGS_QUICKDRAW_IMAGE_H
#define IIGS_QUICKDRAW_IMAGE_H

#include "iigs_grafport.h"
#include "tool_call.h"


#define ROWS 40
#define ROW_BYTES 32
#define IMAGE 0x024000u
#define GUARD 64u            /* bytes on both sides that no call may touch */
#define PATTERN (DATA + 0x100)
#define TARGET (DATA + 0x200)
#define LOC (DATA + 0x300)
#define SOURCE 0x026000u
#define WIDE 0x3fff          /* the largest coordinate */

static struct iigs_qd qd;
static bool is640;
static unsigned bits;
static int width;               /* in pixels */
static int origin_v, origin_h;  /* the local coordinates of the first pixel */

struct image {
	uint8_t value[ROWS][ROW_BYTES * 4];
};
static struct image want;

static inline unsigned pixel(uint32_t image, int x, int y)
{
	unsigned at = (unsigned)x * bits;
	return m.memory->ram[image + (unsigned)y * ROW_BYTES + at / 8] >> (8 - bits - at % 8) & ((1u << bits) - 1);
}

static inline void read_image(uint32_t address, struct image *image)
{
	for (int y = 0; y < ROWS; ++y)
		for (int x = 0; x < width; ++x)
			image->value[y][x] = (uint8_t)pixel(address, x, y);
}

static uint32_t random_state = 1;
static inline unsigned any(unsigned limit)
{
	random_state = random_state * 1103515245u + 12345u;
	return (random_state >> 16) % limit;
}

static inline void random_image(uint32_t address)
{
	for (unsigned i = 0; i < ROWS * ROW_BYTES; ++i)
		m.memory->ram[address + i] = (uint8_t)any(256);
}

static inline void fresh_image(void)
{
	memset(m.memory->ram + IMAGE - GUARD, 0xa5, ROWS * ROW_BYTES + 2 * GUARD);
	random_image(IMAGE);
	read_image(IMAGE, &want);
}

static inline void same_image(const char *what, int detail)
{
	unsigned wrong = 0;
	int first_x = 0, first_y = 0;
	for (int y = 0; y < ROWS; ++y)
		for (int x = 0; x < width; ++x)
			if (pixel(IMAGE, x, y) != want.value[y][x] && !wrong++) {
				first_x = x;
				first_y = y;
			}
	for (unsigned i = 0; i < GUARD; ++i)
		if (m.memory->ram[IMAGE - 1 - i] != 0xa5 || m.memory->ram[IMAGE + ROWS * ROW_BYTES + i] != 0xa5)
			wrong += 1000000;
	if (wrong) {
		fprintf(stderr, "%s (%d), %s mode: %u pixels wrong, the first at %d,%d: %u, expected %u\n", what, detail, is640 ? "640" : "320",
			wrong, first_x, first_y, pixel(IMAGE, first_x, first_y), want.value[first_y][first_x]);
		exit(1);
	}
}

/* A port on the small image; its clipping and visible regions are the ones the calls make. */
static uint32_t port, clip, visible;

static inline void set_loc(uint32_t address, uint32_t image, int top, int left)
{
	WORDS(address, is640 ? 0x80 : 0, (int)(image & 0xffff), (int)(image >> 16), ROW_BYTES, top, left, top + ROWS, left + width);
}

static inline void open_port(bool mode640, int top, int left)
{
	is640 = mode640;
	bits = is640 ? 2 : 4;
	width = ROW_BYTES * 8 / (int)bits;
	origin_v = top;
	origin_h = left;
	port = DATA + 0x400;
	TOOL(0x1804, port);
	CHECK(tool_error == 0 && TOOL(0x1c04) == port);
	set_loc(LOC, IMAGE, top, left);
	TOOL(0x1d04, LOC);
	TOOL(0x1f04, rectangle_at(top, left, top + ROWS, left + width));
	clip = TOOL(0xc704);
	visible = TOOL(0xc904);
	TOOL(0x6b04, visible, (uint32_t)left, (uint32_t)top, (uint32_t)(left + width), (uint32_t)(top + ROWS));
	CHECK(clip && visible && clip != visible);
}

static inline void close_port(void)
{
	TOOL(0x1a04, port);
	CHECK(tool_error == 0);
}

/* The operation of Table 16-9 on one pixel value, bit by bit */
static inline unsigned combine(unsigned mode, unsigned source, unsigned old)
{
	unsigned result = 0;
	for (unsigned bit = 0; bit < bits; ++bit) {
		bool s = (source >> bit & 1) != ((mode & 0x8000) != 0), d = old >> bit & 1, r;
		switch (mode & 3) {
		case 0: r = s; break;
		case 1: r = s || d; break;
		case 2: r = s != d; break;
		default: r = d && !s;
		}
		result |= (unsigned)r << bit;
	}
	return result;
}

static uint8_t pattern[32], mask[8];
static bool limited;       /* the limits of the regions below hold */
static Rect clip_rect;

static inline bool allowed(int h, int v)
{
	return h >= origin_h && h < origin_h + width && v >= origin_v && v < origin_v + ROWS &&
		(!limited || (h >= clip_rect.left && h < clip_rect.right && v >= clip_rect.top && v < clip_rect.bottom));
}

static inline unsigned pattern_value(const uint8_t *bytes, int h, int v)
{
	unsigned x = (unsigned)h & 7, y = (unsigned)v & 7, at = x * bits;
	return bytes[y * bits + at / 8] >> (8 - bits - at % 8) & ((1u << bits) - 1);
}

static inline void plot(int h, int v, unsigned mode, const uint8_t *with)
{
	if (!allowed(h, v) || !(mask[v & 7] >> (7 - (h & 7)) & 1))
		return;
	uint8_t *at = &want.value[v - origin_v][h - origin_h];
	*at = (uint8_t)combine(mode, pattern_value(with, h, v), *at);
}

static inline void box(int top, int left, int bottom, int right, unsigned mode, const uint8_t *with)
{
	for (int v = top; v < bottom; ++v)
		for (int h = left; h < right; ++h)
			plot(h, v, mode, with);
}

static const unsigned modes[8] = {0, 1, 2, 3, 0x8000, 0x8001, 0x8002, 0x8003};

static inline void random_pen(void)
{
	for (unsigned i = 0; i < 32; ++i)
		pattern[i] = (uint8_t)any(256);
	bool masked = any(2);
	for (unsigned i = 0; i < 8; ++i)
		mask[i] = masked ? (uint8_t)any(256) : 0xff;
	iigs_guest_write(m.memory, PATTERN, pattern, 32);
	iigs_guest_write(m.memory, PATTERN + 32, mask, 8);
	TOOL(0x3004, PATTERN);
	TOOL(0x3204, PATTERN + 32);
}

static inline void random_clip(void)
{
	limited = any(2);
	if (limited) {
		SetRect(&clip_rect, (short)(origin_h + (int)any(20)), (short)(origin_v + (int)any(15)),
			(short)(origin_h + 25 + (int)any(60)), (short)(origin_v + 20 + (int)any(25)));
		TOOL(0x2604, rectangle_at(clip_rect.top, clip_rect.left, clip_rect.bottom, clip_rect.right));
	} else {
		TOOL(0x6b04, clip, (uint32_t)-WIDE, (uint32_t)-WIDE, WIDE, WIDE);
	}
}

#endif
