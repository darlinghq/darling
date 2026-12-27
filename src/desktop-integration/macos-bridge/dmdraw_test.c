// SPDX-License-Identifier: GPL-3.0-only
// Host unit test for dmdraw.h: hand-computed pixels on tiny frames. Build: clang -fsanitize=address,undefined.
#include "dmdraw.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int fails;
#define WHITE 0xFFFFFFFFu

// art rows of '#' (any non-zero pixel) and '.' (zero) against a w x h frame
static void expect(const char *name, const dm_fb *f, const char *const *art) {
	for (uint32_t y = 0; y < f->h; y++)
		for (uint32_t x = 0; x < f->w; x++)
			if ((f->px[y * f->stride + x] != 0) != (art[y][x] == '#')) {
				printf("FAIL %s: pixel (%u,%u) is %08x, art says '%c'\n", name, x, y, f->px[y * f->stride + x], art[y][x]);
				fails++;
				return;
			}
}
// frame whose storage is exactly w*h pixels, so ASan sees any write outside
static dm_fb fresh(uint32_t w, uint32_t h) {
	dm_fb f = {calloc((size_t)w * h, 4), w, w, h};
	return f;
}

// "glyphs": print the font table as rows of '#' and '.', for check_g1.py to compare with its own table
static int dump_glyphs(void) {
	for (int g = 0; g < 39; g++) {
		for (int r = 0; r < 7; r++, putchar(r < 7 ? ' ' : '\n'))
			for (int c = 0; c < 5; c++) putchar((dm_glyphs[g][r] >> (4 - c)) & 1 ? '#' : '.');
	}
	return 0;
}

int main(int argc, char **argv) {
	if (argc > 1 && !strcmp(argv[1], "glyphs")) return dump_glyphs();
	alarm(10); /* a non-terminating primitive fails the test instead of hanging */
	dm_fb f = fresh(7, 7);
	dm_circle(&f, 3, 3, 2, WHITE);
	expect("circle r2", &f, (const char *const[]){".......", "..###..", ".#####.", ".#####.", ".#####.", "..###..", "......."});
	free(f.px);

	f = fresh(3, 3);
	dm_circle(&f, 1, 1, 1, WHITE);
	expect("circle r1", &f, (const char *const[]){".#.", "###", ".#."});
	free(f.px);

	f = fresh(7, 3);
	dm_line(&f, 0, 0, 6, 2, WHITE);
	expect("line shallow", &f, (const char *const[]){"##.....", "..###..", ".....##"});
	free(f.px);

	f = fresh(3, 7);
	dm_line(&f, 2, 6, 0, 0, WHITE); /* reversed and steep: the same pixels as 0,0 to 2,6 */
	expect("line steep", &f, (const char *const[]){"#..", "#..", ".#.", ".#.", ".#.", "..#", "..#"});
	free(f.px);

	f = fresh(5, 4);
	dm_outline(&f, 0, 0, 4, 3, WHITE);
	expect("outline", &f, (const char *const[]){"####.", "#..#.", "####.", "....."});
	free(f.px);

	f = fresh(2, 2); /* clipping: nothing may land outside the exact-size buffer */
	dm_rect(&f, -3, -3, 5, 5, WHITE);
	dm_rect(&f, 1, 1, 9, 9, WHITE);
	dm_line(&f, -9, -9, 9, 9, WHITE);
	dm_circle(&f, 0, 0, 5, WHITE);
	dm_text(&f, -4, -4, 3, "A", WHITE);
	expect("clip", &f, (const char *const[]){"##", "##"});
	free(f.px);

	f = fresh(1, 1); /* premultiplied source-over: 0x80804000 over 0xFF204060 */
	f.px[0] = 0xFF204060u;
	dm_put(&f, 0, 0, 0x80804000u);
	if (f.px[0] != 0xFF906030u) { printf("FAIL blend: %08x\n", f.px[0]); fails++; }
	f.px[0] = 0xFF00FE01u; /* 254*127 and 1*127 sit just either side of a rounding step: 126.5 up, 0.5 down */
	dm_put(&f, 0, 0, 0x80000000u);
	if (f.px[0] != 0xFF007F00u) { printf("FAIL rounding: %08x\n", f.px[0]); fails++; }
	f.px[0] = 0x11223344u;
	dm_put(&f, 0, 0, 0xFFABCDEFu); /* opaque replaces */
	if (f.px[0] != 0xFFABCDEFu) { printf("FAIL opaque: %08x\n", f.px[0]); fails++; }
	f.px[0] = 0xFFFFFFFFu;
	dm_put(&f, 0, 0, 0x80FFFFFFu); /* over-bright premultiplied input clamps at 255 */
	if (f.px[0] != 0xFFFFFFFFu) { printf("FAIL clamp: %08x\n", f.px[0]); fails++; }
	free(f.px);

	f = fresh(18, 7); /* scale 1: "1 D" with a blank cell between */
	dm_text(&f, 0, 0, 1, "1 D", WHITE);
	expect("text 1 D", &f, (const char *const[]){"..#.........####..", ".##.........#...#.", "..#.........#...#.", "..#.........#...#.",
		"..#.........#...#.", "..#.........#...#.", ".###........####.."});
	free(f.px);

	static const char *const one_d[] = {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."};
	f = fresh(10, 14); /* scale 2 doubles every pixel of the scale 1 glyph */
	dm_text(&f, 0, 0, 2, "1", WHITE);
	for (uint32_t y = 0; y < 14; y++)
		for (uint32_t x = 0; x < 10; x++)
			if ((f.px[y * 10 + x] != 0) != (one_d[y / 2][x / 2] == '#')) { printf("FAIL scale 2 at %u,%u\n", x, y); fails++; }
	free(f.px);

	f = fresh(5, 7); /* unsupported byte: solid block */
	dm_text(&f, 0, 0, 1, "~", WHITE);
	expect("unknown", &f, (const char *const[]){"#####", "#####", "#####", "#####", "#####", "#####", "#####"});
	free(f.px);

	/* blended once: on a zero frame a half-transparent shape keeps its source value; a second blend would change it */
	f = fresh(16, 16);
	dm_outline(&f, 1, 1, 6, 5, 0x80804000u);
	dm_circle(&f, 11, 8, 4, 0x80804000u);
	for (uint32_t i = 0; i < 256; i++)
		if (f.px[i] != 0 && f.px[i] != 0x80804000u) { printf("FAIL double blend at %u,%u: %08x\n", i % 16, i / 16, f.px[i]); fails++; break; }
	free(f.px);

	/* stride wider than the width: clear touches exactly w x h, put honours the stride, padding stays zero */
	f = (dm_fb){calloc(8 * 3, 4), 8, 5, 3};
	dm_clear(&f, 0xFF112233u);
	dm_put(&f, 4, 2, 0xFF445566u);
	for (uint32_t y = 0; y < 3; y++)
		for (uint32_t x = 0; x < 8; x++) {
			uint32_t want = x >= 5 ? 0 : (x == 4 && y == 2 ? 0xFF445566u : 0xFF112233u);
			if (f.px[y * 8 + x] != want) { printf("FAIL stride at %u,%u: %08x\n", x, y, f.px[y * 8 + x]); fails++; }
		}
	free(f.px);

	f = fresh(3, 3); /* r = 0 is the centre pixel, r < 0 nothing */
	dm_circle(&f, 1, 1, 0, WHITE);
	expect("circle r0", &f, (const char *const[]){"...", ".#.", "..."});
	free(f.px);
	f = fresh(3, 3);
	dm_circle(&f, 1, 1, -1, WHITE);
	expect("circle r-1", &f, (const char *const[]){"...", "...", "..."});
	free(f.px);

	f = fresh(2, 2); /* alpha 0 changes nothing; put outside the frame writes nothing */
	dm_clear(&f, 0xFF112233u);
	dm_put(&f, 0, 0, 0x00000000u);
	dm_put(&f, 2, 0, WHITE);
	dm_put(&f, 0, 2, WHITE);
	dm_put(&f, -1, 0, WHITE);
	dm_put(&f, 0, -1, WHITE);
	for (uint32_t i = 0; i < 4; i++)
		if (f.px[i] != 0xFF112233u) { printf("FAIL alpha 0 or clip at %u: %08x\n", i, f.px[i]); fails++; }
	free(f.px);

	f = fresh(4, 4); /* negative or zero sizes draw nothing; scale 0 and -1 draw nothing */
	dm_rect(&f, 1, 1, -3, 2, WHITE);
	dm_rect(&f, 1, 1, 2, -3, WHITE);
	dm_rect(&f, 1, 1, 0, 2, WHITE);
	dm_text(&f, 0, 0, 0, "A", WHITE);
	dm_text(&f, 0, 0, -1, "A", WHITE);
	expect("empty", &f, (const char *const[]){"....", "....", "....", "...."});
	free(f.px);

	f = fresh(5, 7); /* lowercase folds to uppercase, '.' is its own glyph */
	dm_text(&f, 0, 0, 1, "a", WHITE);
	expect("text a", &f, (const char *const[]){".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"});
	free(f.px);
	f = fresh(5, 7);
	dm_text(&f, 0, 0, 1, ".", WHITE);
	expect("text dot", &f, (const char *const[]){".....", ".....", ".....", ".....", ".....", ".##..", ".##.."});
	free(f.px);

	f = fresh(12, 7); /* text running past the right edge is clipped, a string starting far left shows its tail */
	dm_text(&f, 8, 0, 1, "AA", WHITE);
	expect("text edge", &f, (const char *const[]){".........###", "........#...", "........#...", "........####", "........#...", "........#...", "........#..."});
	free(f.px);
	f = fresh(5, 7);
	dm_text(&f, -6, 0, 1, "BA", WHITE);
	expect("text left", &f, (const char *const[]){".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"});
	free(f.px);

	/* hostile arguments: no UB under UBSan, no hang (the alarm), no write outside the exact-size frame */
	f = fresh(2, 2);
	dm_rect(&f, INT_MIN, INT_MIN, INT_MAX, INT_MAX, WHITE);
	dm_rect(&f, INT_MAX, INT_MAX, INT_MAX, INT_MAX, WHITE);
	for (int i = 0; i < 8; i++) dm_rect(&f, INT_MIN, 0, INT_MAX, 1, WHITE); /* a wide span left of the frame */
	dm_rect(&f, 2, 2, INT_MAX, INT_MAX, WHITE);
	dm_outline(&f, INT_MAX, INT_MIN, INT_MAX, INT_MAX, WHITE);
	dm_line(&f, INT_MIN, INT_MIN, INT_MAX, INT_MAX, WHITE);
	dm_line(&f, 0, 0, INT_MAX, 0, WHITE);
	dm_line(&f, 0, DM_LIMIT + 1, 1, 1, WHITE);
	dm_circle(&f, 0, 0, INT_MAX, WHITE);
	dm_circle(&f, INT_MAX, INT_MIN, 7, WHITE);
	dm_circle(&f, INT_MIN, INT_MAX, DM_LIMIT, WHITE);
	dm_text(&f, INT_MAX, INT_MIN, INT_MAX, "AB", WHITE);
	expect("hostile none", &f, (const char *const[]){"..", ".."});
	dm_rect(&f, INT_MIN, INT_MIN, INT_MAX, INT_MAX, WHITE); /* sums to -1: still nothing */
	dm_rect(&f, -5, -5, INT_MAX, INT_MAX, WHITE);
	dm_line(&f, 0, 0, DM_LIMIT, DM_LIMIT, WHITE);
	dm_circle(&f, 0, 0, DM_LIMIT, WHITE);
	expect("hostile fills", &f, (const char *const[]){"##", "##"});
	free(f.px);
	f = fresh(2, 2); /* a glyph pixel scaled by INT_MAX really covers the frame */
	dm_text(&f, INT_MIN, 0, INT_MAX, "AB", WHITE);
	expect("hostile text", &f, (const char *const[]){"##", "##"});
	free(f.px);

	puts(fails ? "dmdraw_test FAIL" : "dmdraw_test OK");
	return fails != 0;
}
