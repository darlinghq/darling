// SPDX-License-Identifier: GPL-3.0-only
// dmdraw: freestanding integer 2D drawing into a BGRA8 premultiplied buffer (no libc, no float, no antialiasing).
// Pixels are 0xAARRGGBB values, colours already premultiplied. Outside the frame is clipped, huge sizes are clamped;
// lines with an endpoint beyond +-2^20 and circles with r beyond 2^20 draw nothing. No UB, bounded time for any input.
#ifndef DMDRAW_H
#define DMDRAW_H
#include <stdint.h>

typedef struct { uint32_t *px; uint32_t stride, w, h; } dm_fb; /* stride in pixels */

#define DM_LIMIT (1 << 20)

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
static inline uint32_t dm_px_le(uint32_t v) { return __builtin_bswap32(v); }
#else
static inline uint32_t dm_px_le(uint32_t v) { return v; }
#endif

// Volatile 4-byte pixel writes on x86 prevent clang -O2/-O3 from merging stores into unaligned >=8-byte stores (FEX SIGBUS on MAP_SHARED).
static inline void dm_wr32(uint32_t *p, uint32_t v) {
#if defined(__x86_64__) || defined(__i386__)
	*(volatile uint32_t *)p = dm_px_le(v);
#else
	*p = dm_px_le(v);
#endif
}

// Premultiplied source-over, each channel: min(255, s + (d * (255 - sa) + 127) / 255).
static inline void dm_put(dm_fb *f, int32_t x, int32_t y, uint32_t s) {
	if ((uint32_t)x >= f->w || (uint32_t)y >= f->h) return;
	uint32_t *p = &f->px[(uint32_t)y * f->stride + (uint32_t)x];
	uint32_t inv = 255u - (s >> 24), d = dm_px_le(*p), out = 0;
	if (inv == 0) { dm_wr32(p, s); return; }
	for (int sh = 0; sh < 32; sh += 8) {
		uint32_t c = ((s >> sh) & 255u) + (((d >> sh) & 255u) * inv + 127u) / 255u;
		out |= (c > 255u ? 255u : c) << sh;
	}
	dm_wr32(p, out);
}

static inline void dm_clear(dm_fb *f, uint32_t argb) {
	for (uint32_t y = 0; y < f->h; y++)
		for (uint32_t x = 0; x < f->w; x++) dm_wr32(&f->px[y * f->stride + x], argb);
}

// Wide-integer rectangle: the box is clamped to the frame before any loop, so nothing can overflow or run long.
static inline void dm_rect64(dm_fb *f, int64_t x, int64_t y, int64_t w, int64_t h, uint32_t argb) {
	int64_t x1 = x + w, y1 = y + h;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x1 > (int64_t)f->w) x1 = f->w;
	if (y1 > (int64_t)f->h) y1 = f->h;
	for (int64_t j = y; j < y1; j++)
		for (int64_t i = x; i < x1; i++) dm_put(f, (int32_t)i, (int32_t)j, argb);
}

static inline void dm_rect(dm_fb *f, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) {
	dm_rect64(f, x, y, w, h, argb);
}

// One-pixel border of the w x h rectangle at x,y; each pixel is blended once.
static inline void dm_outline(dm_fb *f, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) {
	if (w <= 0 || h <= 0) return;
	dm_rect64(f, x, y, w, 1, argb);
	if (h > 1) dm_rect64(f, x, (int64_t)y + h - 1, w, 1, argb);
	if (h > 2) {
		dm_rect64(f, x, (int64_t)y + 1, 1, h - 2, argb);
		if (w > 1) dm_rect64(f, (int64_t)x + w - 1, (int64_t)y + 1, 1, h - 2, argb);
	}
}

// Bresenham, all octants, both end points drawn.
static inline void dm_line(dm_fb *f, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t argb) {
	if (x0 < -DM_LIMIT || x0 > DM_LIMIT || x1 < -DM_LIMIT || x1 > DM_LIMIT) return;
	if (y0 < -DM_LIMIT || y0 > DM_LIMIT || y1 < -DM_LIMIT || y1 > DM_LIMIT) return;
	int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
	int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
	int32_t err = dx + dy;
	for (;;) {
		dm_put(f, x0, y0, argb);
		if (x0 == x1 && y0 == y1) return;
		int32_t e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

static inline void dm_span(dm_fb *f, int64_t x, int64_t y, int64_t hw, uint32_t argb) {
	dm_rect64(f, x - hw, y, 2 * hw + 1, 1, argb);
}

// Filled circle by the midpoint algorithm; every pixel is blended once.
static inline void dm_circle(dm_fb *f, int32_t cx32, int32_t cy32, int32_t r, uint32_t argb) {
	if (r < 0 || r > DM_LIMIT) return;
	int64_t cx = cx32, cy = cy32;
	int32_t x = r, y = 0, e = 1 - r;
	while (y <= x) {
		dm_span(f, cx, cy + y, x, argb);
		if (y) dm_span(f, cx, cy - y, x, argb);
		y++;
		if (e < 0) {
			e += 2 * y + 1;
		} else {
			if (x > y - 1) {
				dm_span(f, cx, cy + x, y - 1, argb);
				dm_span(f, cx, cy - x, y - 1, argb);
			}
			x--;
			e += 2 * (y - x + 1);
		}
	}
}

// 5x7 glyphs for 0-9, A-Z (a-z draw as A-Z), '.', '-', ':'; one row per byte, bit 4 is the leftmost column.
static const uint8_t dm_glyphs[39][7] = {
	{0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}, /* 0 */
	{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}, /* 1 */
	{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}, /* 2 */
	{0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110}, /* 3 */
	{0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}, /* 4 */
	{0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110}, /* 5 */
	{0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}, /* 6 */
	{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}, /* 7 */
	{0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}, /* 8 */
	{0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100}, /* 9 */
	{0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}, /* A */
	{0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}, /* B */
	{0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110}, /* C */
	{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}, /* D */
	{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}, /* E */
	{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}, /* F */
	{0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01111}, /* G */
	{0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}, /* H */
	{0b01110, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}, /* I */
	{0b00111, 0b00010, 0b00010, 0b00010, 0b00010, 0b10010, 0b01100}, /* J */
	{0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}, /* K */
	{0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}, /* L */
	{0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}, /* M */
	{0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}, /* N */
	{0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}, /* O */
	{0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}, /* P */
	{0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}, /* Q */
	{0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}, /* R */
	{0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}, /* S */
	{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}, /* T */
	{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}, /* U */
	{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}, /* V */
	{0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001}, /* W */
	{0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}, /* X */
	{0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}, /* Y */
	{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}, /* Z */
	{0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b01100, 0b01100}, /* . */
	{0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000}, /* - */
	{0b00000, 0b01100, 0b01100, 0b00000, 0b01100, 0b01100, 0b00000}, /* : */
};

// Text at x,y: each cell is 5x7 font pixels, advance 6 font pixels, every font pixel a scale x scale block.
// A space leaves the cell empty; any other unsupported byte draws a solid 5x7 block. scale <= 0 draws nothing.
static inline void dm_text(dm_fb *f, int32_t x32, int32_t y, int32_t scale, const char *s, uint32_t argb) {
	int64_t x = x32, sc = scale;
	if (scale <= 0) return;
	for (int32_t i = 0; s[i] && x < (int64_t)f->w; i++, x += 6 * sc) {
		uint32_t c = (uint8_t)s[i];
		int32_t g = -2;
		if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
		if (c == ' ') continue;
		if (c >= '0' && c <= '9') g = (int32_t)(c - '0');
		else if (c >= 'A' && c <= 'Z') g = (int32_t)(c - 'A') + 10;
		else if (c == '.') g = 36;
		else if (c == '-') g = 37;
		else if (c == ':') g = 38;
		for (int32_t row = 0; row < 7; row++)
			for (int32_t col = 0; col < 5; col++)
				if (g < 0 || (dm_glyphs[g][row] >> (4 - col)) & 1)
					dm_rect64(f, x + col * sc, (int64_t)y + row * sc, sc, sc, argb);
	}
}
#endif
