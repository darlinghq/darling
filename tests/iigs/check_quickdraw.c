// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The calls of QuickDraw II against a slow reference: every test draws through the tool dispatcher into a small image and works
// out the same image pixel by pixel from the manual's description. The operations are on pixel values, so the reference has no colors.
#include "iigs_grafport.h"
#include "tool_call.h"

#include <math.h>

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

static unsigned pixel(uint32_t image, int x, int y)
{
	unsigned at = (unsigned)x * bits;
	return m.memory->ram[image + (unsigned)y * ROW_BYTES + at / 8] >> (8 - bits - at % 8) & ((1u << bits) - 1);
}

static void read_image(uint32_t address, struct image *image)
{
	for (int y = 0; y < ROWS; ++y)
		for (int x = 0; x < width; ++x)
			image->value[y][x] = (uint8_t)pixel(address, x, y);
}

static uint32_t random_state = 1;
static unsigned any(unsigned limit)
{
	random_state = random_state * 1103515245u + 12345u;
	return (random_state >> 16) % limit;
}

static void random_image(uint32_t address)
{
	for (unsigned i = 0; i < ROWS * ROW_BYTES; ++i)
		m.memory->ram[address + i] = (uint8_t)any(256);
}

static void fresh_image(void)
{
	memset(m.memory->ram + IMAGE - GUARD, 0xa5, ROWS * ROW_BYTES + 2 * GUARD);
	random_image(IMAGE);
	read_image(IMAGE, &want);
}

static void same_image(const char *what, int detail)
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

static void set_loc(uint32_t address, uint32_t image, int top, int left)
{
	WORDS(address, is640 ? 0x80 : 0, (int)(image & 0xffff), (int)(image >> 16), ROW_BYTES, top, left, top + ROWS, left + width);
}

static void open_port(bool mode640, int top, int left)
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

static void close_port(void)
{
	TOOL(0x1a04, port);
	CHECK(tool_error == 0);
}

/* The operation of Table 16-9 on one pixel value, bit by bit */
static unsigned combine(unsigned mode, unsigned source, unsigned old)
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

static bool allowed(int h, int v)
{
	return h >= origin_h && h < origin_h + width && v >= origin_v && v < origin_v + ROWS &&
		(!limited || (h >= clip_rect.left && h < clip_rect.right && v >= clip_rect.top && v < clip_rect.bottom));
}

static unsigned pattern_value(const uint8_t *bytes, int h, int v)
{
	unsigned x = (unsigned)h & 7, y = (unsigned)v & 7, at = x * bits;
	return bytes[y * bits + at / 8] >> (8 - bits - at % 8) & ((1u << bits) - 1);
}

static void plot(int h, int v, unsigned mode, const uint8_t *with)
{
	if (!allowed(h, v) || !(mask[v & 7] >> (7 - (h & 7)) & 1))
		return;
	uint8_t *at = &want.value[v - origin_v][h - origin_h];
	*at = (uint8_t)combine(mode, pattern_value(with, h, v), *at);
}

static void box(int top, int left, int bottom, int right, unsigned mode, const uint8_t *with)
{
	for (int v = top; v < bottom; ++v)
		for (int h = left; h < right; ++h)
			plot(h, v, mode, with);
}

static const unsigned modes[8] = {0, 1, 2, 3, 0x8000, 0x8001, 0x8002, 0x8003};

static void random_pen(void)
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

static void random_clip(void)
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

static void rectangles(void)
{
	uint8_t back[32];
	for (unsigned round = 0; round < 300; ++round) {
		unsigned mode = modes[round % 8];
		int top = origin_v - 5 + (int)any(30), left = origin_h - 5 + (int)any(50);
		int bottom = top + (int)any(20), right = left + (int)any(40);
		int pen_h = 1 + (int)any(4), pen_v = 1 + (int)any(4);
		fresh_image();
		random_pen();
		random_clip();
		TOOL(0x2e04, mode);
		TOOL(0x2c04, (uint32_t)pen_h, (uint32_t)pen_v);
		TOOL(0x5404, rectangle_at(top, left, bottom, right));
		box(top, left, bottom, right, mode, pattern);
		same_image("PaintRect", (int)mode);
		TOOL(0x5304, rectangle_at(top, left, bottom, right));
		for (int v = top; v < bottom; ++v)
			for (int h = left; h < right; ++h)
				if (v < top + pen_v || v >= bottom - pen_v || h < left + pen_h || h >= right - pen_h)
					plot(h, v, mode, pattern);
		same_image("FrameRect", (int)mode);
		TOOL(0x5604, rectangle_at(top, left, bottom, right));
		static const uint8_t ones[32] = {
			255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
			255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
		};
		box(top, left, bottom, right, 2, ones);
		same_image("InvertRect", 0);
		for (unsigned i = 0; i < 32; ++i)
			back[i] = (uint8_t)any(256);
		iigs_guest_write(m.memory, PATTERN + 64, back, 32);
		TOOL(0x3404, PATTERN + 64);
		TOOL(0x5504, rectangle_at(top, left, bottom, right));
		box(top, left, bottom, right, 0, back);
		same_image("EraseRect", 0);
		for (unsigned i = 0; i < 32; ++i)
			back[i] ^= 0x5a;
		iigs_guest_write(m.memory, PATTERN + 96, back, 32);
		TOOL(0x5704, rectangle_at(top, left, bottom, right), PATTERN + 96);
		box(top, left, bottom, right, 0, back);
		same_image("FillRect", 0);
	}
	/* The hidden pen draws nothing. */
	fresh_image();
	TOOL(0x2704);
	TOOL(0x5404, rectangle_at(origin_v, origin_h, origin_v + 10, origin_h + 10));
	TOOL(0x2804);
	same_image("PaintRect with the pen hidden", 0);
	TOOL(0x2c04, 0, 5);
	TOOL(0x5304, rectangle_at(origin_v, origin_h, origin_v + 10, origin_h + 10));
	same_image("FrameRect with an empty pen", 0);
	TOOL(0x3604);
}

/* Straight lines, whose pixels the manual fixes; a slanted line is only held to its ends and to going one step at a time. */
static void lines(void)
{
	for (unsigned round = 0; round < 200; ++round) {
		unsigned mode = modes[round % 8];
		int h = origin_h + (int)any(40), v = origin_v + (int)any(30), length = (int)any(30) - 15;
		int pen_h = 1 + (int)any(3), pen_v = 1 + (int)any(3);
		bool down = any(2);
		fresh_image();
		random_pen();
		random_clip();
		TOOL(0x2e04, mode);
		TOOL(0x2c04, (uint32_t)pen_h, (uint32_t)pen_v);
		TOOL(0x3a04, (uint32_t)h, (uint32_t)v);
		int to_h = down ? h : h + length, to_v = down ? v + length : v;
		if (any(2))
			TOOL(0x3c04, (uint32_t)to_h, (uint32_t)to_v);
		else
			TOOL(0x3d04, (uint32_t)(to_h - h), (uint32_t)(to_v - v));
		box(v < to_v ? v : to_v, h < to_h ? h : to_h, (v > to_v ? v : to_v) + pen_v, (h > to_h ? h : to_h) + pen_h, mode, pattern);
		same_image("straight line", (int)mode);
		TOOL(0x2904, TARGET);
		CHECK(get_word(TARGET) == to_v && get_word(TARGET + 2) == to_h);
	}
	TOOL(0x3604);
	TOOL(0x6b04, clip, (uint32_t)-WIDE, (uint32_t)-WIDE, WIDE, WIDE);
	limited = false;
	for (unsigned round = 0; round < 60; ++round) {
		int h = (int)any(60), v = (int)any(ROWS), to_h = (int)any(60), to_v = (int)any(ROWS);
		memset(m.memory->ram + IMAGE, 0xff, ROWS * ROW_BYTES);
		TOOL(0x3a04, (uint32_t)(origin_h + h), (uint32_t)(origin_v + v));
		TOOL(0x3c04, (uint32_t)(origin_h + to_h), (uint32_t)(origin_v + to_v));
		int count = 0, dh = abs(to_h - h), dv = abs(to_v - v);
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				if (!pixel(IMAGE, x, y)) {
					++count;
					/* never more than one pixel from the ideal line */
					int off = (x - h) * (to_v - v) - (y - v) * (to_h - h);
					CHECK(abs(off) <= (dh > dv ? dh : dv));
				}
		CHECK(count >= (dh > dv ? dh : dv) + 1);
		CHECK(!pixel(IMAGE, h, v) && !pixel(IMAGE, to_h, to_v));
	}
}

/* Regions as maps of -SPAN to SPAN in both directions, compared with the region data in guest memory */
#define SPAN 64
struct area {
	uint8_t in[2 * SPAN][2 * SPAN];
};

static bool inside(const struct area *area, int h, int v)
{
	return h >= -SPAN && h < SPAN && v >= -SPAN && v < SPAN && area->in[v + SPAN][h + SPAN];
}

/* Reads the lines of a region: a coordinate at which the inside begins or ends, line by line (Toolbox Reference 2, "Regions") */
static bool read_area(uint32_t handle, struct area *area, Rect *bounds)
{
	uint32_t address, size;
	memset(area, 0, sizeof(*area));
	if (!iigs_guest_block(&qd, handle, &address, &size) || size < 10)
		return false;
	int length = (uint16_t)get_word(address);
	*bounds = (Rect){(short)get_word(address + 2), (short)get_word(address + 4), (short)get_word(address + 6), (short)get_word(address + 8)};
	if (length == 10) {
		for (int v = bounds->top; v < bounds->bottom; ++v)
			for (int h = bounds->left; h < bounds->right; ++h)
				area->in[v + SPAN][h + SPAN] = 1;
		return true;
	}
	uint8_t row[2 * SPAN] = {0};
	uint32_t at = address + 10, end = address + (uint32_t)length;
	int next = get_word(at);
	at += 2;
	for (int v = -SPAN; v < SPAN; ++v) {
		while (next == v) {
			for (int h; at < end && (h = get_word(at)) != 0x3fff; at += 2)
				for (int x = h; x < SPAN; ++x)
					row[x + SPAN] ^= 1;
			at += 2;
			next = at < end ? get_word(at) : 0x3fff;
			at += 2;
		}
		memcpy(area->in[v + SPAN], row, sizeof(row));
	}
	return next == 0x3fff && at == end;
}

static void check_region(uint32_t handle, const struct area *area, const char *what)
{
	struct area got;
	Rect bounds, wanted = {SPAN, SPAN, -SPAN, -SPAN};
	bool good = read_area(handle, &got, &bounds) && !memcmp(&got, area, sizeof(got));
	for (int v = -SPAN; v < SPAN; ++v)
		for (int h = -SPAN; h < SPAN; ++h)
			if (inside(area, h, v)) {
				wanted.top = (short)(v < wanted.top ? v : wanted.top);
				wanted.bottom = (short)(v >= wanted.bottom ? v + 1 : wanted.bottom);
				wanted.left = (short)(h < wanted.left ? h : wanted.left);
				wanted.right = (short)(h >= wanted.right ? h + 1 : wanted.right);
			}
	/* Where an empty region is, the manual does not say. */
	if (wanted.top == SPAN && EmptyRect(&bounds))
		wanted = bounds;
	if (!good || memcmp(&bounds, &wanted, sizeof(bounds))) {
		fprintf(stderr, "%s: the region in memory is wrong (%d; bounds %d,%d,%d,%d)\n", what, good, bounds.top, bounds.left, bounds.bottom,
			bounds.right);
		exit(1);
	}
}

static void random_area(uint32_t handle, struct area *area)
{
	uint32_t other = TOOL(0x6704);
	memset(area, 0, sizeof(*area));
	TOOL(0x6a04, handle);
	for (unsigned i = any(4); i; --i) {
		int top = (int)any(40) - 20, left = (int)any(60) - 30, bottom = top + 1 + (int)any(25), right = left + 1 + (int)any(30);
		TOOL(0x6b04, other, (uint32_t)left, (uint32_t)top, (uint32_t)right, (uint32_t)bottom);
		TOOL(0x7404, handle, other, handle);
		for (int v = top; v < bottom; ++v)
			for (int h = left; h < right; ++h)
				area->in[v + SPAN][h + SPAN] ^= 1;
	}
	TOOL(0x6804, other);
}

static void regions(void)
{
	static struct area a, b, want_area;
	uint32_t one = TOOL(0x6704), two = TOOL(0x6704), result = TOOL(0x6704);
	CHECK(one && two && result && TOOL(0x7804, one));
	for (unsigned round = 0; round < 80; ++round) {
		random_area(one, &a);
		random_area(two, &b);
		check_region(one, &a, "XorRgn");
		for (unsigned op = 0; op < 4; ++op) {
			for (int v = 0; v < 2 * SPAN; ++v)
				for (int h = 0; h < 2 * SPAN; ++h) {
					uint8_t x = a.in[v][h], y = b.in[v][h];
					want_area.in[v][h] = op == 0 ? x & y : op == 1 ? x | y : op == 2 ? x & !y : x ^ y;
				}
			TOOL((uint16_t)(0x7104 + op * 0x100), one, two, result);
			CHECK(tool_error == 0);
			check_region(result, &want_area, "SectRgn, UnionRgn, DiffRgn, XorRgn");
		}
		TOOL(0x6904, one, result);
		CHECK(TOOL(0x7704, one, result) != 0);
		CHECK((TOOL(0x7704, one, two) != 0) == !memcmp(&a, &b, sizeof(a)));
		for (unsigned i = 0; i < 20; ++i) {
			int h = (int)any(70) - 35, v = (int)any(60) - 30;
			WORDS(DATA, v, h);
			CHECK((TOOL(0x7504, DATA, one) != 0) == inside(&a, h, v));
			bool touches = false;
			int bottom = v + 1 + (int)any(5), right = h + 1 + (int)any(5);
			for (int y = v; y < bottom; ++y)
				for (int x = h; x < right; ++x)
					touches |= inside(&a, x, y);
			CHECK((TOOL(0x7604, rectangle_at(v, h, bottom, right), one) != 0) == touches);
		}
		int dh = (int)any(9) - 4, dv = (int)any(9) - 4;
		TOOL(0x6f04, result, (uint32_t)dh, (uint32_t)dv);
		for (int v = -SPAN; v < SPAN; ++v)
			for (int h = -SPAN; h < SPAN; ++h)
				want_area.in[v + SPAN][h + SPAN] = inside(&a, h - dh, v - dv);
		check_region(result, &want_area, "OffsetRgn");

		/* The five verbs, with the region moved over the image */
		unsigned mode = modes[round % 8];
		TOOL(0x6904, one, result);
		TOOL(0x6f04, result, (uint32_t)(origin_h + 25), (uint32_t)(origin_v + 15));
		fresh_image();
		random_pen();
		random_clip();
		TOOL(0x2e04, mode);
		TOOL(0x7a04, result);
		int top = origin_v + 15, left = origin_h + 25;
		for (int v = -SPAN; v < SPAN; ++v)
			for (int h = -SPAN; h < SPAN; ++h)
				if (inside(&a, h, v))
					plot(h + left, v + top, mode, pattern);
		same_image("PaintRgn", (int)mode);
		int pen_h = 1 + (int)any(3), pen_v = 1 + (int)any(3);
		TOOL(0x2c04, (uint32_t)pen_h, (uint32_t)pen_v);
		TOOL(0x7904, result);
		for (int v = -SPAN; v < SPAN; ++v)
			for (int h = -SPAN; h < SPAN; ++h) {
				bool edge = false;
				for (int y = -pen_v; y <= pen_v && !edge; ++y)
					for (int x = -pen_h; x <= pen_h && !edge; ++x)
						edge = !inside(&a, h + x, v + y);
				if (inside(&a, h, v) && edge)
					plot(h + left, v + top, mode, pattern);
			}
		same_image("FrameRgn", (int)mode);
	}
	TOOL(0x6804, one);
	TOOL(0x6804, two);
	TOOL(0x6804, result);
	CHECK(tool_error == 0);
	TOOL(0x3604);
}

/* Ovals: the manual gives no rule for the pixels of the edge, so that only the ones more than a pixel from it are fixed. The set of pixels
 * taken from a copy, and the modes, the other verbs and the frame are held to it.
 */
static void ovals(void)
{
	static uint8_t set[ROWS][ROW_BYTES * 4];
	for (unsigned round = 0; round < 120; ++round) {
		unsigned mode = modes[round % 8];
		int top = origin_v + (int)any(15), left = origin_h + (int)any(20), height = 1 + (int)any(24), across = 1 + (int)any(40);
		uint32_t rect = rectangle_at(top, left, top + height, left + across);
		limited = false;
		TOOL(0x6b04, clip, (uint32_t)-WIDE, (uint32_t)-WIDE, WIDE, WIDE);
		TOOL(0x3604);
		memset(m.memory->ram + IMAGE, 0xff, ROWS * ROW_BYTES);
		TOOL(0x5904, rect);
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x) {
				set[y][x] = !pixel(IMAGE, x, y);
				double dx = x + origin_h + 0.5 - left - across / 2.0, dy = y + origin_v + 0.5 - top - height / 2.0;
				double a = across / 2.0, b = height / 2.0;
				bool well_in = a > 1 && b > 1 && dx * dx / ((a - 1) * (a - 1)) + dy * dy / ((b - 1) * (b - 1)) < 1;
				bool well_out = dx * dx / ((a + 1) * (a + 1)) + dy * dy / ((b + 1) * (b + 1)) > 1;
				CHECK(!(well_in && !set[y][x]) && !(well_out && set[y][x]));
			}
		fresh_image();
		random_pen();
		random_clip();
		TOOL(0x2e04, mode);
		TOOL(0x5904, rectangle_at(top, left, top + height, left + across));
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				if (set[y][x])
					plot(x + origin_h, y + origin_v, mode, pattern);
		same_image("PaintOval", (int)mode);
		TOOL(0x5b04, rectangle_at(top, left, top + height, left + across));
		TOOL(0x5b04, rectangle_at(top, left, top + height, left + across));
		same_image("InvertOval twice", 0);
	}
	TOOL(0x3604);
}

/* Pixel maps to the port and between images, with the clipping */
static void pixels(void)
{
	static struct image source;
	for (unsigned round = 0; round < 200; ++round) {
		unsigned mode = modes[round % 8];
		fresh_image();
		random_image(SOURCE);
		read_image(SOURCE, &source);
		set_loc(LOC, SOURCE, 3, -4);
		int top = (int)any(ROWS), left = (int)any((unsigned)width), bottom = top + (int)any(30), right = left + (int)any(50);
		int to_h = origin_h - 5 + (int)any(50), to_v = origin_v - 5 + (int)any(35);
		random_pen();
		memset(mask, 0xff, 8);
		random_clip();
		uint32_t rect = rectangle_at(top + 3, left - 4, bottom + 3, right - 4);
		TOOL(0xd604, LOC, rect, (uint32_t)to_h, (uint32_t)to_v, mode);
		CHECK(tool_error == 0);
		for (int v = top; v < bottom && v < ROWS; ++v)
			for (int h = left; h < right && h < width; ++h) {
				int at_h = to_h + h - left, at_v = to_v + v - top;
				if (allowed(at_h, at_v)) {
					uint8_t *at = &want.value[at_v - origin_v][at_h - origin_h];
					*at = (uint8_t)combine(mode, source.value[v][h], *at);
				}
			}
		same_image("PPToPort", (int)mode);

		/* The same with PaintPixels, whose clipping is a region of the caller */
		random_image(IMAGE);
		read_image(IMAGE, &want);
		set_loc(LOC + 16, IMAGE, origin_v, origin_h);
		rectangle_at(top + 3, left - 4, bottom + 3, right - 4);
		WORDS(DATA + 8, to_v, to_h);
		uint32_t region = TOOL(0x6704);
		TOOL(0x6b04, region, (uint32_t)(origin_h + 4), (uint32_t)(origin_v + 2), (uint32_t)(origin_h + 60), (uint32_t)(origin_v + 33));
		uint8_t block[22];
		iigs_write(block, 4, LOC);
		iigs_write(block + 4, 4, LOC + 16);
		iigs_write(block + 8, 4, DATA);
		iigs_write(block + 12, 4, DATA + 8);
		iigs_write(block + 16, 2, mode);
		iigs_write(block + 18, 4, region);
		iigs_guest_write(m.memory, DATA + 16, block, sizeof(block));
		TOOL(0x7f04, DATA + 16);
		CHECK(tool_error == 0);
		for (int v = top; v < bottom && v < ROWS; ++v)
			for (int h = left; h < right && h < width; ++h) {
				int x = to_h + h - left - origin_h, y = to_v + v - top - origin_v;
				if (x >= 4 && x < 60 && y >= 2 && y < 33 && x < width)
					want.value[y][x] = (uint8_t)combine(mode, source.value[v][h], want.value[y][x]);
			}
		same_image("PaintPixels", (int)mode);
		TOOL(0x6804, region);
		int h = (int)any((unsigned)width), v = (int)any(ROWS);
		CHECK(TOOL(0x8804, (uint32_t)(origin_h + h), (uint32_t)(origin_v + v)) == pixel(IMAGE, h, v));
	}
	WORDS(LOC, is640 ? 0 : 0x80);
	TOOL(0xd604, LOC, rectangle_at(0, 0, 5, 5), 0, 0, 0);
	CHECK(tool_error == 0x0420);
	TOOL(0x3604);
}

static void scrolling(void)
{
	uint8_t back[32];
	uint32_t update = TOOL(0x6704);
	memset(mask, 0xff, 8);
	for (unsigned round = 0; round < 100; ++round) {
		static struct image old;
		static struct area uncovered;
		fresh_image();
		old = want;
		random_clip();
		for (unsigned i = 0; i < 32; ++i)
			back[i] = (uint8_t)any(256);
		iigs_guest_write(m.memory, PATTERN + 64, back, 32);
		TOOL(0x3404, PATTERN + 64);
		int top = origin_v + (int)any(20), left = origin_h + (int)any(30), bottom = top + 1 + (int)any(25), right = left + 1 + (int)any(40);
		int dh = (int)any(21) - 10, dv = (int)any(21) - 10;
		TOOL(0x7e04, rectangle_at(top, left, bottom, right), (uint32_t)dh, (uint32_t)dv, any(4) ? update : 0);
		CHECK(tool_error == 0);
		memset(&uncovered, 0, sizeof(uncovered));
#define MOVES(h, v) ((v) >= top && (v) < bottom && (h) >= left && (h) < right && allowed(h, v))
		for (int v = origin_v; v < origin_v + ROWS; ++v)
			for (int h = origin_h; h < origin_h + width; ++h)
				if (MOVES(h, v)) {
					uint8_t *at = &want.value[v - origin_v][h - origin_h];
					if (MOVES(h - dh, v - dv))
						*at = old.value[v - dv - origin_v][h - dh - origin_h];
					else
						*at = (uint8_t)pattern_value(back, h, v);
				}
		same_image("ScrollRect", dh * 100 + dv);
	}
	TOOL(0x6804, update);
}

/* A rectangle that stays while others are made */
static uint32_t kept_rectangle(int top, int left, int bottom, int right)
{
	WORDS(DATA + 0x340, top, left, bottom, right);
	return DATA + 0x340;
}

/* The pixels that a call paints with a normal pen and without limits */
static uint8_t shape_set[ROWS][ROW_BYTES * 4];
static void capture(void)
{
	for (int y = 0; y < ROWS; ++y)
		for (int x = 0; x < width; ++x)
			shape_set[y][x] = !pixel(IMAGE, x, y);
}

static void blank(void)
{
	limited = false;
	TOOL(0x6b04, clip, (uint32_t)-WIDE, (uint32_t)-WIDE, WIDE, WIDE);
	TOOL(0x3604);
	memset(m.memory->ram + IMAGE, 0xff, ROWS * ROW_BYTES);
}

static void random_setting(unsigned mode)
{
	fresh_image();
	random_pen();
	random_clip();
	TOOL(0x2e04, mode);
}

static void plot_set(unsigned mode, const uint8_t *with)
{
	for (int y = 0; y < ROWS; ++y)
		for (int x = 0; x < width; ++x)
			if (shape_set[y][x])
				plot(x + origin_h, y + origin_v, mode, with);
}

static const uint8_t all_ones[32] = {
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
};

/* Paint, erase, invert and fill the captured shape: four calls from a number on, with the shape's own parameters. */
static void four_verbs(const char *what, unsigned paint, unsigned mode, const uint32_t *shape, unsigned count)
{
	uint32_t arguments[5] = {0};
	uint8_t other[32];
	memcpy(arguments, shape, count * 4);
	random_setting(mode);
	call_tool((uint16_t)(paint << 8 | 4), arguments);
	plot_set(mode, pattern);
	same_image(what, (int)mode);
	for (unsigned i = 0; i < 32; ++i)
		other[i] = (uint8_t)any(256);
	iigs_guest_write(m.memory, PATTERN + 64, other, 32);
	TOOL(0x3404, PATTERN + 64);
	call_tool((uint16_t)((paint + 1) << 8 | 4), arguments);
	plot_set(0, other);
	same_image(what, 100);
	call_tool((uint16_t)((paint + 2) << 8 | 4), arguments);
	plot_set(2, all_ones);
	same_image(what, 101);
	for (unsigned i = 0; i < 32; ++i)
		other[i] ^= 0x35;
	iigs_guest_write(m.memory, PATTERN + 96, other, 32);
	arguments[count] = PATTERN + 96;
	call_tool((uint16_t)((paint + 3) << 8 | 4), arguments);
	plot_set(0, other);
	same_image(what, 102);
	TOOL(0x3604);
}

/* The corners are quarters of an oval; near its edge a pixel may be in or out. */
static void round_rectangles(void)
{
	for (unsigned round = 0; round < 60; ++round) {
		int top = origin_v + (int)any(10), left = origin_h + (int)any(15), height = 4 + (int)any(26), across = 4 + (int)any(45);
		int oval_h = (int)any((unsigned)across) + 1, oval_v = (int)any((unsigned)height) + 1;
		const uint32_t shape[] = {kept_rectangle(top, left, top + height, left + across), (uint32_t)oval_h, (uint32_t)oval_v};
		blank();
		TOOL(0x5e04, shape[0], shape[1], shape[2]);
		capture();
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x) {
				double a = oval_h / 2.0, b = oval_v / 2.0;
				double h = x + origin_h + 0.5 - left, v = y + origin_v + 0.5 - top;
				bool inside = h > 0 && v > 0 && h < across && v < height;
				double dx = h < a ? a - h : h > across - a ? h - (across - a) : 0, dy = v < b ? b - v : v > height - b ? v - (height - b) : 0;
				bool corner = dx > 0 && dy > 0;
				if (!inside || !corner)
					CHECK(shape_set[y][x] == inside);
				else if (a > 1 && b > 1 && dx * dx / ((a - 1) * (a - 1)) + dy * dy / ((b - 1) * (b - 1)) < 1)
					CHECK(shape_set[y][x]);
				else if (dx * dx / ((a + 1) * (a + 1)) + dy * dy / ((b + 1) * (b + 1)) > 1)
					CHECK(!shape_set[y][x]);
			}
		four_verbs("round rectangle", 0x5e, modes[round % 8], shape, 3);
		/* The frame is the shape without the one that the pen's size leaves inside. */
		blank();
		TOOL(0x5d04, shape[0], shape[1], shape[2]);
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				CHECK(pixel(IMAGE, x, y) || shape_set[y][x]);
		/* It begins with the first pixels of the shape: an oval as high as the rectangle need not reach the rectangle's side. */
		int x = 0, y = 0, middle_h = left - origin_h + across / 2, middle_v = top - origin_v + height / 2;
		while (x < width - 1 && !shape_set[middle_v][x])
			++x;
		while (y < ROWS - 1 && !shape_set[y][middle_h])
			++y;
		CHECK(x - (left - origin_h) <= 1 && y - (top - origin_v) <= 1 && !pixel(IMAGE, x, middle_v) && !pixel(IMAGE, middle_h, y));
	}
}

/* 0 is up and the angles go clockwise, in degrees of a circle that is stretched to the rectangle. */
static void arcs(void)
{
	static uint8_t oval[ROWS][ROW_BYTES * 4];
	for (unsigned round = 0; round < 80; ++round) {
		int top = origin_v + (int)any(8), left = origin_h + (int)any(15), height = 12 + (int)any(18), across = 12 + (int)any(36);
		int start = (int)any(720) - 360, sweep = (int)any(720) - 360;
		const uint32_t shape[] = {kept_rectangle(top, left, top + height, left + across), (uint32_t)start, (uint32_t)sweep};
		blank();
		TOOL(0x5904, shape[0]);
		capture();
		memcpy(oval, shape_set, sizeof(oval));
		blank();
		TOOL(0x6304, shape[0], shape[1], shape[2]);
		capture();
		double a = across / 2.0, b = height / 2.0;
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x) {
				double dx = (x + origin_h + 0.5 - left - a) / a, dy = (y + origin_v + 0.5 - top - b) / b;
				double from = sweep < 0 ? start + sweep : start, angle = atan2(dx, -dy) * 180 / M_PI, size = sweep < 0 ? -sweep : sweep;
				double turn = fmod(angle - from + 1440, 360), radius = sqrt(dx * dx + dy * dy);
				/* how many degrees two pixels are here */
				double near = radius > 0 ? 2 / (radius * (a < b ? a : b)) * 180 / M_PI : 360;
				bool edge = turn < near || turn > 360 - near || fabs(turn - size) < near;
				CHECK(!shape_set[y][x] || oval[y][x]);
				if (!edge && oval[y][x])
					CHECK(shape_set[y][x] == (turn < size));
			}
		four_verbs("arc", 0x63, modes[round % 8], shape, 3);
	}
}

static bool inside_polygon(const double (*points)[2], unsigned count, double h, double v, double *nearest)
{
	bool in = false;
	*nearest = 1e9;
	for (unsigned i = 0; i < count; ++i) {
		const double *p = points[i], *q = points[(i + 1) % count];
		double lh = q[0] - p[0], lv = q[1] - p[1], length = lh * lh + lv * lv;
		double t = length > 0 ? ((h - p[0]) * lh + (v - p[1]) * lv) / length : 0;
		t = t < 0 ? 0 : t > 1 ? 1 : t;
		double distance = hypot(h - p[0] - t * lh, v - p[1] - t * lv);
		*nearest = distance < *nearest ? distance : *nearest;
		if ((p[1] > v) != (q[1] > v) && h < p[0] + (v - p[1]) * lh / lv)
			in = !in;
	}
	return in;
}

static void polygons(void)
{
	for (unsigned round = 0; round < 80; ++round) {
		unsigned count = 3 + any(4);
		double points[6][2];
		int box_of[4] = {32000, 32000, -32000, -32000};
		blank();
		uint32_t polygon = TOOL(0xc104);
		CHECK(!tool_error && polygon && TOOL(0x4304) == polygon);
		CHECK((TOOL(0xc104), tool_error) == 0x0440);
		for (unsigned i = 0; i < count; ++i) {
			int h = origin_h + 2 + (int)any(50), v = origin_v + 2 + (int)any(34);
			points[i][0] = h;
			points[i][1] = v;
			TOOL(i ? 0x3c04 : 0x3a04, (uint32_t)h, (uint32_t)v);
			box_of[0] = v < box_of[0] ? v : box_of[0];
			box_of[1] = h < box_of[1] ? h : box_of[1];
			box_of[2] = v > box_of[2] ? v : box_of[2];
			box_of[3] = h > box_of[3] ? h : box_of[3];
		}
		TOOL(0xc204);
		CHECK(!tool_error && TOOL(0x4304) == 0);
		CHECK((TOOL(0xc204), tool_error) == 0x0441);
		capture();
		unsigned drawn = 0;
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x)
				drawn += shape_set[y][x];
		CHECK(!drawn);
		uint32_t data = iigs_read(m.memory->ram + polygon, 4);
		for (unsigned i = 0; i < 4; ++i)
			CHECK(get_word(data + 2 + 2 * i) == box_of[i]);

		/* GUESS: the frame is the lines that were drawn, as on the Mac; the line that closes the shape is only for the other calls. */
		static uint8_t lines_set[ROWS][ROW_BYTES * 4];
		uint32_t pen_h = 1 + any(3), pen_v = 1 + any(3);
		blank();
		TOOL(0x2c04, pen_h, pen_v);
		for (unsigned i = 0; i < count; ++i)
			TOOL(i ? 0x3c04 : 0x3a04, (uint32_t)(int)points[i][0], (uint32_t)(int)points[i][1]);
		capture();
		memcpy(lines_set, shape_set, sizeof(lines_set));
		blank();
		TOOL(0x2c04, pen_h, pen_v);
		TOOL(0xbc04, polygon);
		capture();
		CHECK(!memcmp(lines_set, shape_set, sizeof(lines_set)));

		blank();
		TOOL(0xbd04, polygon);
		capture();
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x) {
				double distance;
				bool in = inside_polygon((const double (*)[2])points, count, x + origin_h + 0.5, y + origin_v + 0.5, &distance);
				CHECK(distance < 1.5 || shape_set[y][x] == in);
			}
		four_verbs("polygon", 0xbd, modes[round % 8], &polygon, 1);

		/* moved and stretched to twice its size */
		TOOL(0xc404, polygon, 5, (uint32_t)-3);
		data = iigs_read(m.memory->ram + polygon, 4);
		CHECK(get_word(data) && get_word(data + 2) == box_of[0] - 3 && get_word(data + 8) == box_of[3] + 5);
		WORDS(DATA, 0, 0, 10, 10, 100, 200, 120, 220);
		TOOL(0xc504, polygon, DATA, DATA + 8);
		data = iigs_read(m.memory->ram + polygon, 4);
		CHECK(get_word(data + 2) == 100 + 2 * (box_of[0] - 3) && get_word(data + 8) == 200 + 2 * (box_of[3] + 5));
		TOOL(0xc304, polygon);
		CHECK(!tool_error);
	}
	CHECK((TOOL(0xbd04, 0x00123456), tool_error) == 0x0206);
}

/* A region collected from a frame and an oval has the pixels that are in one of the two only. */
static void collected_regions(void)
{
	for (unsigned round = 0; round < 40; ++round) {
		int top = origin_v + (int)any(20), left = origin_h + (int)any(20), bottom = top + 2 + (int)any(18), right = left + 2 + (int)any(30);
		int oval_top = origin_v + (int)any(10), oval_left = origin_h + (int)any(20);
		blank();
		TOOL(0x5904, rectangle_at(oval_top, oval_left, oval_top + 25, oval_left + 35));
		capture();
		blank();
		uint32_t region = TOOL(0x6704), other = TOOL(0x6704), result = TOOL(0x6704);
		CHECK((TOOL(0x6e04, region), tool_error) == 0x0431);
		TOOL(0x6d04);
		CHECK(!tool_error && TOOL(0x4104) != 0);
		CHECK((TOOL(0x6d04), tool_error) == 0x0430);
		TOOL(0x5304, rectangle_at(top, left, bottom, right));
		TOOL(0x5804, rectangle_at(oval_top, oval_left, oval_top + 25, oval_left + 35));
		TOOL(0x6e04, region);
		CHECK(!tool_error && TOOL(0x4104) == 0);
		TOOL(0x6c04, other, rectangle_at(origin_v + 5, origin_h + 5, origin_v + 25, origin_h + 40));
		static uint8_t collected[ROWS][ROW_BYTES * 4];
		for (int y = 0; y < ROWS; ++y)
			for (int x = 0; x < width; ++x) {
				bool in = y + origin_v >= top && y + origin_v < bottom && x + origin_h >= left && x + origin_h < right;
				collected[y][x] = in != shape_set[y][x];
				CHECK(pixel(IMAGE, x, y));
			}
		memcpy(shape_set, collected, sizeof(shape_set));
		four_verbs("region", 0x7a, modes[round % 8], &region, 1);
		for (unsigned operation = 0; operation < 2; ++operation) {
			TOOL(operation ? 0x7304 : 0x7204, region, other, result);
			for (int y = 0; y < ROWS; y += 1 + (int)any(3))
				for (int x = 0; x < width; x += 1 + (int)any(5)) {
					bool a = collected[y][x], b = y >= 5 && y < 25 && x >= 5 && x < 40;
					WORDS(DATA, y + origin_v, x + origin_h);
					CHECK(!TOOL(0x7504, DATA, result) == !(operation ? a && !b : a || b));
				}
		}
		TOOL(0x7004, other, 3, 2);
		WORDS(DATA, origin_v + 7, origin_h + 8, origin_v + 23, origin_h + 37);
		TOOL(0x6c04, result, DATA);
		CHECK(TOOL(0x7704, other, result));
		/* the pen is there again */
		blank();
		TOOL(0x5304, rectangle_at(top, left, bottom, right));
		CHECK(!pixel(IMAGE, left - origin_h, top - origin_v) || top - origin_v >= ROWS);
		TOOL(0x6804, region);
		TOOL(0x6804, other);
		TOOL(0x6804, result);
	}
}

static bool words_are(uint32_t address, const int *values, unsigned count)
{
	bool good = true;
	for (unsigned i = 0; i < count; ++i)
		good = good && get_word(address + 2 * i) == values[i];
	return good;
}
#define ARE(address, ...) words_are(address, (const int[]){__VA_ARGS__}, sizeof((const int[]){__VA_ARGS__}) / sizeof(int))

/* The image is in memory that is copied to the other bank. The program drew something else there, which stays but for the bytes that a
 * call writes: those of the rectangle, also with the value they had, and elsewhere those that it changes.
 */
static uint8_t copy[ROWS * ROW_BYTES];

static void copy_write(void *context, uint32_t address, uint8_t value)
{
	(void)context;
	if (address >= IMAGE && address < IMAGE + sizeof(copy))
		copy[address - IMAGE] = value;
}

static void other_bank(void)
{
	enum { TOP = 6, LEFT = 9, BOTTOM = 17, RIGHT = 38 };
	enum call { PAINT, OVAL, HIDDEN, REGION, FROM_IMAGE, BETWEEN_IMAGES, CALLS };
	uint32_t region = TOOL(0x6704), corner_h = (uint32_t)(origin_h + LEFT), corner_v = (uint32_t)(origin_v + TOP);
	TOOL(0x6b04, region, corner_h, corner_v, (uint32_t)(origin_h + RIGHT), (uint32_t)(origin_v + BOTTOM));
	blank(); /* the clipping is still that of the last check */
	TOOL(0x3704, 5);
	random_image(SOURCE);
	m.memory->shadow_write = copy_write;
	for (uint32_t at = IMAGE; at < IMAGE + sizeof(copy); at += 256)
		m.memory->page[at >> 8] |= IIGS_PAGE_SHADOW;
	for (unsigned round = 0; round < 4 * CALLS; ++round) {
		static uint8_t image[sizeof(copy)], was[sizeof(copy)];
		enum call call = (enum call)(round / 4);
		fresh_image();
		/* The second time the call writes what is there. */
		for (unsigned time = 0; time < 2; ++time) {
			bool all = call == PAINT || call >= REGION;
			Rect box = {TOP, LEFT, BOTTOM, RIGHT};
			for (unsigned i = 0; i < sizeof(copy); ++i)
				was[i] = copy[i] = (uint8_t)any(256);
			memcpy(image, m.memory->ram + IMAGE, sizeof(image));
			uint32_t rect = kept_rectangle(origin_v + TOP, origin_h + LEFT, origin_v + BOTTOM, origin_h + RIGHT);
			switch (call) {
			case PAINT: TOOL(0x5404, rect); break;
			case OVAL: TOOL(0x5904, rect); break;
			case HIDDEN:
				TOOL(0x2704);
				TOOL(0x5404, rect);
				TOOL(0x2804);
				break;
			case REGION: TOOL(0x7a04, region); break;
			default:
				set_loc(LOC, SOURCE, origin_v, origin_h);
				set_loc(LOC + 16, IMAGE, origin_v, origin_h);
				if (call == FROM_IMAGE) {
					TOOL(0xd604, LOC, rect, corner_h, corner_v, 0);
					break;
				}
				WORDS(DATA + 8, (int)corner_v, (int)corner_h);
				uint8_t block[22] = {0};
				iigs_write(block, 4, LOC);
				iigs_write(block + 4, 4, LOC + 16);
				iigs_write(block + 8, 4, rect);
				iigs_write(block + 12, 4, DATA + 8);
				iigs_guest_write(m.memory, DATA + 16, block, sizeof(block));
				TOOL(0x7f04, DATA + 16);
			}
			unsigned wrong = 0, copied = 0;
			for (int y = 0; y < ROWS; ++y)
				for (int i = 0; i < ROW_BYTES; ++i) {
					unsigned at = (unsigned)(y * ROW_BYTES + i);
					int first = i * width / ROW_BYTES, end = (i + 1) * width / ROW_BYTES;
					uint8_t now = m.memory->ram[IMAGE + at];
					bool written = now != image[at] || (all && y >= box.top && y < box.bottom && end > box.left && first < box.right);
					copied += written;
					wrong += copy[at] != (written ? now : was[at]);
				}
			CHECK(tool_error == 0 && !wrong);
			CHECK(call == HIDDEN || (time && !all) ? !copied : copied > 0);
		}
	}
	for (uint32_t at = IMAGE; at < IMAGE + sizeof(copy); at += 256)
		m.memory->page[at >> 8] &= (uint8_t)~IIGS_PAGE_SHADOW;
	m.memory->shadow_write = NULL;
	TOOL(0x6804, region);
}

/* The arithmetic on points and rectangles, which need no port */
static void geometry(void)
{
	const uint32_t p = DATA, q = DATA + 8, r = DATA + 16;
	TOOL(0x4a04, p, 1, 2, 30, 40);
	CHECK(ARE(p, 2, 1, 40, 30));
	TOOL(0x4b04, p, (uint32_t)-3, 5);
	CHECK(ARE(p, 7, -2, 45, 27));
	TOOL(0x4c04, p, 2, 1);
	CHECK(ARE(p, 8, 0, 44, 25));
	TOOL(0x4c04, p, 100, 0);
	/* No attention is paid to a rectangle that turns inside out, as on the Mac. */
	CHECK(ARE(p, 8, 100, 44, -75));
	for (unsigned i = 0; i < 400; ++i) {
		int a[4], b[4];
		for (unsigned k = 0; k < 4; ++k) {
			a[k] = (int)any(40) - 20 + (k > 1 ? 15 : 0);
			b[k] = (int)any(40) - 20 + (k > 1 ? 15 : 0);
		}
		put_words(p, a, 4);
		put_words(q, b, 4);
		bool empty_a = a[2] <= a[0] || a[3] <= a[1], empty_b = b[2] <= b[0] || b[3] <= b[1];
		CHECK(!TOOL(0x5204, p) == empty_a);
		int cut[4] = {a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1], a[2] < b[2] ? a[2] : b[2], a[3] < b[3] ? a[3] : b[3]};
		bool some = !empty_a && !empty_b && cut[0] < cut[2] && cut[1] < cut[3];
		CHECK(!TOOL(0x4d04, p, q, r) == !some);
		CHECK(some ? words_are(r, cut, 4) : ARE(r, 0, 0, 0, 0));
		if (!empty_a && !empty_b) {
			int sum[4] = {a[0] < b[0] ? a[0] : b[0], a[1] < b[1] ? a[1] : b[1], a[2] > b[2] ? a[2] : b[2], a[3] > b[3] ? a[3] : b[3]};
			TOOL(0x4e04, p, q, r);
			CHECK(words_are(r, sum, 4));
		}
		bool in = b[0] >= a[0] && b[0] < a[2] && b[1] >= a[1] && b[1] < a[3];
		CHECK(!TOOL(0x4f04, q, p) == !in);
		TOOL(0x5004, p, q, r);
		CHECK(ARE(r, a[0] < b[0] ? a[0] : b[0], a[1] < b[1] ? a[1] : b[1], a[0] > b[0] ? a[0] : b[0], a[1] > b[1] ? a[1] : b[1]));
		CHECK(TOOL(0x5104, p, p) && !TOOL(0x5104, p, q) == !(a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3]));
		CHECK(!TOOL(0x8304, p, q) == !(a[0] == b[0] && a[1] == b[1]));
		TOOL(0x8004, p, q);
		CHECK(ARE(q, a[0] + b[0], a[1] + b[1]));
		TOOL(0x8104, p, q);
		CHECK(ARE(q, b[0], b[1]));
	}
	TOOL(0x8204, p, 7, (uint32_t)-9);
	CHECK(ARE(p, -9, 7));
	/* 10 by 20 to 30 by 10: three times as high, half as wide */
	WORDS(q, 0, 0, 10, 20, 100, 50, 130, 60);
	WORDS(p, 5, 10);
	TOOL(0x8a04, p, q, q + 8);
	CHECK(ARE(p, 115, 55));
	WORDS(p, 2, 4, 8, 16);
	TOOL(0x8b04, p, q, q + 8);
	CHECK(ARE(p, 106, 52, 124, 58));
	WORDS(p, 2, 4);
	TOOL(0x8904, p, q, q + 8);
	CHECK(ARE(p, 6, 2));
	uint32_t region = TOOL(0x6704);
	TOOL(0x6b04, region, 4, 2, 16, 8);
	TOOL(0x8c04, region, q, q + 8);
	uint32_t data = iigs_read(m.memory->ram + region, 4);
	CHECK(ARE(data, 10, 106, 52, 124, 58));
	TOOL(0x6804, region);
	/* the same numbers from the same seed */
	TOOL(0x8704, 12345);
	uint32_t first = TOOL(0x8604), second = TOOL(0x8604);
	TOOL(0x8704, 12345);
	CHECK(first != second && TOOL(0x8604) == first && TOOL(0x8604) == second);
}

/* Control bytes, color tables and the picture memory */
static void screen_records(void)
{
	const uint8_t *ram = m.memory->ram;
	CHECK(TOOL(0x0404) == 0x0308);
	TOOL(0x1204, 199, 0x85);
	CHECK(!tool_error && ram[0xe19dc7] == 0x85 && TOOL(0x1304, 199) == 0x85);
	CHECK((TOOL(0x1204, 200, 1), tool_error) == 0x0452 && (TOOL(0x1304, 200), tool_error) == 0x0452 && ram[0xe19dc8] != 1);
	TOOL(0x1404, 0x03);
	CHECK(ram[0xe19d00] == 3 && ram[0xe19dc7] == 3);
	uint32_t master = TOOL(0x1704);
	TOOL(0x1604, 0x80);
	CHECK(TOOL(0x1704) == 0x80);
	TOOL(0x0d04, DATA);
	CHECK(get_word(DATA + 2) == 0xf00 && get_word(DATA + 30) == 0xfff);
	TOOL(0x1604, master & ~0x80u);
	TOOL(0x0d04, DATA);
	CHECK(get_word(DATA + 2) == 0x777 && get_word(DATA + 14) == 0xd00);
	TOOL(0x1604, master);
	TOOL(0x0e04, 15, DATA);
	CHECK(!tool_error && !memcmp(ram + 0xe19fe0, ram + DATA, 32));
	TOOL(0x1004, 15, 15, 0x123);
	CHECK(TOOL(0x1104, 15, 15) == 0x123 && ram[0xe19ffe] == 0x23 && ram[0xe19fff] == 1);
	TOOL(0x0f04, 15, DATA + 64);
	CHECK(get_word(DATA + 64 + 30) == 0x123 && get_word(DATA + 66) == 0x777);
	CHECK((TOOL(0x0e04, 16, DATA), tool_error) == 0x0450 && (TOOL(0x0f04, 16, DATA), tool_error) == 0x0450);
	CHECK((TOOL(0x1004, 16, 0, 0), tool_error) == 0x0450 && (TOOL(0x1004, 0, 16, 0), tool_error) == 0x0451);
	CHECK((TOOL(0x1104, 0, 16), tool_error) == 0x0451);
	m.memory->ram[0xe11fff] = m.memory->ram[0xe19d00] = 0x77;
	TOOL(0x1504, 0x1234);
	CHECK(ram[0xe12000] == 0x34 && ram[0xe12001] == 0x12 && ram[0xe19cff] == 0x12 && ram[0xe11fff] == 0x77 && ram[0xe19d00] == 0x77);
}

/* What a program puts into its port comes back, and is where it looks for it in the record. */
static void port_records(void)
{
	static const struct { uint16_t set, get; uint8_t offset, size; } pairs[] = {
		{0x2e04, 0x2f04, 0x48, 2}, {0x4604, 0x4704, 0xa2, 4}, {0x4804, 0x4904, 0, 4}, {0x9c04, 0x9d04, 0, 2}, {0xa004, 0xa104, 0x8c, 2},
		{0xa204, 0xa304, 0, 2}, {0xb004, 0xb104, 0xa0, 2}, {0x9e04, 0x9f04, 0, 4}, {0xd404, 0xd504, 0, 4}, {0x9804, 0x9904, 0, 2},
		{0x9a04, 0x9b04, 0, 2}, {0xd204, 0xd304, 0, 2}, {0xd004, 0xd104, 0, 4}, {0x3e04, 0x3f04, 0, 4}, {0x4404, 0x4504, 0, 4},
	};
	open_port(false, 0, 0);
	for (unsigned i = 0; i < sizeof(pairs) / sizeof(*pairs); ++i) {
		uint32_t old = TOOL(pairs[i].get), value = pairs[i].size == 2 ? 0x8765 : 0x87654321;
		TOOL(pairs[i].set, value);
		CHECK(TOOL(pairs[i].get) == value);
		if (pairs[i].offset)
			CHECK(iigs_read(m.memory->ram + port + pairs[i].offset, pairs[i].size) == value);
		TOOL(pairs[i].set, old);
	}
	WORDS(DATA, 0x8000, 0x1234, 0x0002, 40, 10, 20, 30, 40);
	TOOL(0x1d04, DATA);
	TOOL(0x1e04, DATA + 32);
	CHECK(!memcmp(m.memory->ram + DATA, m.memory->ram + DATA + 32, 16) && !memcmp(m.memory->ram + DATA, m.memory->ram + port, 16));
	WORDS(DATA, 0, 0x4000, 0x0002, ROW_BYTES, 10, 20, 50, 84);
	TOOL(0x1d04, DATA);
	TOOL(0x1f04, rectangle_at(12, 25, 40, 70));
	TOOL(0x2104, 30, 20);
	TOOL(0x2004, DATA + 32);
	CHECK(ARE(DATA + 32, 12, 25, 32, 55));
	WORDS(DATA, 11, 22);
	TOOL(0x8504, DATA);
	CHECK(ARE(DATA, 21, 42));
	TOOL(0x8404, DATA);
	CHECK(ARE(DATA, 11, 22));
	/* The port's corner gets the coordinates, the image goes along, the clipping region stays. */
	TOOL(0x6b04, visible, 25, 12, 55, 32);
	TOOL(0x6b04, clip, 1, 2, 3, 4);
	TOOL(0x2304, 0, 0);
	TOOL(0x2004, DATA);
	TOOL(0x1e04, DATA + 16);
	CHECK(ARE(DATA, 0, 0, 20, 30) && ARE(DATA + 24, -2, -5, 38, 59));
	CHECK(ARE(iigs_read(m.memory->ram + visible, 4), 10, 0, 0, 20, 30) && ARE(iigs_read(m.memory->ram + clip, 4), 10, 2, 1, 4, 3));
	uint32_t region = TOOL(0x6704);
	TOOL(0x2504, region);
	CHECK(TOOL(0x7704, region, clip) && region != clip);
	TOOL(0x6b04, region, 5, 6, 7, 8);
	TOOL(0x2404, region);
	TOOL(0xb404, region);
	CHECK(TOOL(0x7704, region, clip) && TOOL(0x7704, region, visible) && TOOL(0xc704) == clip);
	TOOL(0x6804, region);
	/* the pen as one record */
	TOOL(0x3a04, 5, 6);
	TOOL(0x3b04, 10, (uint32_t)-1);
	TOOL(0x2c04, 3, 4);
	TOOL(0x2b04, DATA);
	CHECK(ARE(DATA, 5, 15, 4, 3));
	TOOL(0x3604);
	TOOL(0x3a04, 0, 0);
	TOOL(0x2a04, DATA);
	TOOL(0x2d04, DATA + 64);
	TOOL(0x2904, DATA + 72);
	CHECK(ARE(DATA + 64, 4, 3) && ARE(DATA + 72, 5, 15));
	TOOL(0x3704, 9);
	TOOL(0x3104, DATA);
	bool nines = true;
	for (unsigned i = 0; i < 32; ++i)
		nines = nines && m.memory->ram[DATA + i] == 0x99;
	CHECK(nines);
	TOOL(0x3804, 6);
	TOOL(0x3504, DATA);
	CHECK(m.memory->ram[DATA + 31] == 0x66);
	TOOL(0x3904, 3, DATA);
	CHECK(m.memory->ram[DATA] == 0x33);
	WORDS(PATTERN, 0x1122, 0x3344, 0x5566, 0x7788);
	TOOL(0x3204, PATTERN);
	TOOL(0x3304, DATA);
	CHECK(!memcmp(m.memory->ram + PATTERN, m.memory->ram + DATA, 8));
	/* a port that is there already is made anew with its two regions */
	TOOL(0x1904, port);
	CHECK(!tool_error && TOOL(0xc704) == clip && TOOL(0xc904) == visible && ARE(iigs_read(m.memory->ram + visible, 4), 10, 0, 0, 200, 320));

	/* the cursor: a record of height, width in words, image, mask and hot spot */
	WORDS(DATA, 2, 2);
	TOOL(0x8e04, DATA);
	CHECK(!tool_error && TOOL(0x8f04) == DATA && qd.cursor_level == 0);
	TOOL(0x9004);
	TOOL(0x9004);
	TOOL(0x9104);
	CHECK(qd.cursor_level == -1);
	TOOL(0x9104);
	TOOL(0x9104);
	CHECK(qd.cursor_level == 0);
	TOOL(0x9204);
	CHECK(qd.cursor_obscured);
	TOOL(0xca04);
	CHECK(TOOL(0x8f04) != DATA && !qd.cursor_obscured);
	close_port();
}

static uint32_t free_memory(void)
{
	return summary(&m, 0x1b);
}

/* A start that fails and a shutdown leave nothing behind. */
static void starting(void)
{
	uint32_t before = free_memory(), screen, handle;
	for (unsigned mode640 = 0; mode640 < 2; ++mode640) {
		TOOL(0x0204, 0x1000, mode640 ? 0x80 : 0, 0, m.id);
		CHECK(!tool_error && TOOL(0x0604) && qd.shown && TOOL(0x1c04) == qd.standard_port);
		uint32_t clipping = TOOL(0xc704);
		CHECK(ARE(iigs_read(m.memory->ram + clipping, 4), 10, -WIDE, -WIDE, WIDE, WIDE));
		CHECK(ARE(qd.standard_port + 8, 0, 0, 200, mode640 ? 640 : 320));
		CHECK(m.memory->ram[IIGS_SCBS] == (mode640 ? 0x80 : 0) && get_word(IIGS_PALETTES + 2) == (mode640 ? 0xf00 : 0x777));
		TOOL(0x0304);
		CHECK(!tool_error && !TOOL(0x0604) && !qd.shown && free_memory() == before);
	}
	/* The screen stays on when bit 8 asks for it. */
	TOOL(0x0204, 0x1000, 0x100, 0, m.id);
	TOOL(0x0304);
	CHECK(!tool_error && qd.shown && free_memory() == before);
	CHECK(iigs_mm_allocate(m.mm, 0x100, m.id, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS, IIGS_SCREEN + 0x1000, &screen) == 0);
	before = free_memory();
	TOOL(0x0204, 0x1000, 0, 0, m.id);
	CHECK(tool_error == 0x0410 && !TOOL(0x0604) && free_memory() == before);
	iigs_mm_dispose(m.mm, screen);
	/* The program has disposed of everything that is its own. */
	TOOL(0x0204, 0x1000, 0, 0, m.id);
	CHECK(!tool_error);
	CHECK(call(&m, 0x11, m.id, 0, 0, 0, 0, &handle) == 0);
	CHECK(iigs_mm_allocate(m.mm, 0x3000, m.id, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS, 0x1000, &handle) == 0);
	CHECK(iigs_mm_allocate(m.mm, 0x20000, m.id, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS, CODE, &handle) == 0);
	TOOL(0x0304);
	CHECK(!tool_error && !TOOL(0x0604));
}

/* The color of a dot of the 640 by 200 screen, after the manual's figures 16-20 to 16-23 */
static uint32_t dot(int x, int y)
{
	const uint8_t *ram = m.memory->ram, *row = ram + IIGS_SCREEN + (unsigned)y * 160u;
	unsigned control = ram[IIGS_SCBS + (unsigned)y], entry;
	if (control & 0x80) {
		static const unsigned minipalette[4] = {2, 3, 0, 1};
		entry = minipalette[x % 4] * 4 + (row[x / 4] >> (6 - x % 4 * 2) & 3);
	} else {
		int at = x / 2;
		while ((entry = at % 2 ? row[at / 2] & 15u : row[at / 2] >> 4) == 0 && (control & 0x20) && at > 0)
			--at;
	}
	unsigned color = get_word(IIGS_PALETTES + (control & 15) * 32 + entry * 2);
	return 0xff000000u | (color >> 8 & 15) * 0x110000u | (color >> 4 & 15) * 0x1100u | (color & 15) * 0x11u;
}

static void screen_pictures(void)
{
	static uint32_t picture[400][700];
	static uint32_t line[1920];
	for (unsigned i = 0; i < IIGS_SCREEN_BYTES; ++i) /* many zeros, for the fill mode */
		m.memory->ram[IIGS_SCREEN + i] = (uint8_t)(any(256) & (any(2) ? 0xff : any(2) ? 0x0f : 0));
	for (unsigned i = 0; i < 200; ++i)
		m.memory->ram[IIGS_SCBS + i] = (uint8_t)any(256);
	for (unsigned i = 0; i < 512; ++i)
		m.memory->ram[IIGS_PALETTES + i] = (uint8_t)any(256);
	memset(picture, 0x5a, sizeof(picture));
	iigs_screen_picture(m.memory, picture[0], 700);
	for (int y = 0; y < 400; ++y)
		for (int x = 0; x < 700; ++x)
			CHECK(picture[y][x] == (x < 640 ? dot(x, y / 2) : 0x5a5a5a5au));
	for (int y = 0; y < 200; ++y)
		for (size_t times = 1; times <= 3; ++times) {
			iigs_screen_line(m.memory->ram + IIGS_SCBS, m.memory->ram + IIGS_SCREEN + (unsigned)y * 160u, (unsigned)y, line, 640 * times);
			for (size_t x = 0; x < 640 * times; ++x)
				CHECK(line[x] == dot((int)(x / times), y));
		}
}

int main(void)
{
	start_machine();
	CHECK(iigs_qd_create(&qd, m.memory, m.mm) && iigs_qd_register(&qd, &dispatch));
	check_rows(4, 182);
	TOOL(0x5404, rectangle_at(0, 0, 10, 10));
	CHECK(tool_error == 0x0403);
	TOOL(0x0204, 0x1000, 0, 0, m.id);
	CHECK(tool_error == 0);
	TOOL(0x0204, 0x1000, 0, 0, m.id);
	CHECK(tool_error == 0x0401);
	static const struct { bool mode640; int top, left; } places[] = {{false, 0, 0}, {true, 0, 0}, {false, -7, 13}, {true, 100, -21}};
	for (unsigned i = 0; i < 4; ++i) {
		limited = false;
		open_port(places[i].mode640, places[i].top, places[i].left);
		rectangles();
		lines();
		regions();
		ovals();
		round_rectangles();
		arcs();
		polygons();
		collected_regions();
		pixels();
		scrolling();
		other_bank();
		close_port();
	}
	geometry();
	screen_records();
	port_records();
	TOOL(0x0304);
	CHECK(tool_error == 0 && TOOL(0x0604) == 0);
	starting();
	screen_pictures();
	iigs_qd_destroy(&qd);
	destroy(&m);
	return 0;
}
