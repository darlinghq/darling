// SPDX-License-Identifier: GPL-3.0-only
// Host unit test for dmdraw.h: hand-computed pixels on tiny frames. Build: clang -fsanitize=address,undefined.
#include "dmdraw.h"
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

int main(void) {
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
	expect("clip", &f, (const char *const[]){"##", "##"});
	free(f.px);

	f = fresh(1, 1); /* premultiplied source-over: 0x80804000 over 0xFF204060 */
	f.px[0] = 0xFF204060u;
	dm_put(&f, 0, 0, 0x80804000u);
	if (f.px[0] != 0xFF906030u) { printf("FAIL blend: %08x\n", f.px[0]); fails++; }
	f.px[0] = 0x11223344u;
	dm_put(&f, 0, 0, 0xFFABCDEFu); /* opaque replaces */
	if (f.px[0] != 0xFFABCDEFu) { printf("FAIL opaque: %08x\n", f.px[0]); fails++; }
	f.px[0] = 0xFFFFFFFFu;
	dm_put(&f, 0, 0, 0x80FFFFFFu); /* over-bright premultiplied input clamps at 255 */
	if (f.px[0] != 0xFFFFFFFFu) { printf("FAIL clamp: %08x\n", f.px[0]); fails++; }
	free(f.px);

	/* blended once: on a zero frame a half-transparent shape keeps its source value; a second blend would change it */
	f = fresh(16, 16);
	dm_outline(&f, 1, 1, 6, 5, 0x80804000u);
	dm_circle(&f, 11, 8, 4, 0x80804000u);
	for (uint32_t i = 0; i < 256; i++)
		if (f.px[i] != 0 && f.px[i] != 0x80804000u) { printf("FAIL double blend at %u,%u: %08x\n", i % 16, i / 16, f.px[i]); fails++; break; }
	free(f.px);

	puts(fails ? "dmdraw_test FAIL" : "dmdraw_test OK");
	return fails != 0;
}
