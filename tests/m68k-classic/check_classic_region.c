/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The decoder of classic QuickDraw region data (QDClassicRegion.h): the rectangle form of Inside Macintosh vol. I, the
   scan-line form (an octagon written by hand), and refusals of data that is truncated or does not close. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "QDClassicRegion.h"

static int checks, failures;
#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

static const uint8_t octagon[] = {
	0x00, 0x34,  0x00, 0x0a, 0x00, 0x0a, 0x00, 0x1e, 0x00, 0x1e,        /* size 52, bounds 10,10 - 30,30 */
	0x00, 0x0a,  0x00, 0x0e, 0x00, 0x16, 0x7f, 0xff,                    /* v 10: opens 14..22 */
	0x00, 0x0c,  0x00, 0x0c, 0x00, 0x0e, 0x00, 0x16, 0x00, 0x18, 0x7f, 0xff,   /* v 12: 12..24 */
	0x00, 0x1c,  0x00, 0x0c, 0x00, 0x0e, 0x00, 0x16, 0x00, 0x18, 0x7f, 0xff,   /* v 28: back to 14..22 */
	0x00, 0x1e,  0x00, 0x0e, 0x00, 0x16, 0x7f, 0xff,                    /* v 30: closes */
	0x7f, 0xff
};

int main(void)
{
	struct QDClassicRect *r = NULL;
	int32_t n = -1;
	/* the rectangle form: rgnSize 10 and the bounds */
	static const uint8_t rect[] = { 0x00, 0x0a, 0x00, 0x05, 0x00, 0x06, 0x00, 0x0f, 0x00, 0x10 };
	CHECK("rect form decodes", QDClassicRegionDecode(rect, sizeof rect, &r, &n) == 0);
	CHECK("one rectangle", n == 1 && r && r[0].top == 5 && r[0].left == 6 && r[0].bottom == 15 && r[0].right == 16);
	free(r);
	/* an empty rectangle is an empty region */
	static const uint8_t empty[] = { 0, 10, 0, 0, 0, 0, 0, 0, 0, 0 };
	CHECK("empty rect decodes", QDClassicRegionDecode(empty, sizeof empty, &r, &n) == 0 && n == 0 && r == NULL);
	/* negative coordinates are signed 16-bit values */
	static const uint8_t neg[] = { 0x00, 0x0a, 0xff, 0xf6, 0xff, 0xf6, 0x00, 0x0a, 0x00, 0x0a };
	CHECK("signed", QDClassicRegionDecode(neg, sizeof neg, &r, &n) == 0 && n == 1 && r[0].top == -10 && r[0].left == -10);
	free(r);

	/* the scan lines: three bands */
	CHECK("octagon decodes", QDClassicRegionDecode(octagon, sizeof octagon, &r, &n) == 0);
	CHECK("three bands of one span", n == 3);
	if (n == 3) {
		CHECK("band 1", r[0].top == 10 && r[0].bottom == 12 && r[0].left == 14 && r[0].right == 22);
		CHECK("band 2", r[1].top == 12 && r[1].bottom == 28 && r[1].left == 12 && r[1].right == 24);
		CHECK("band 3", r[2].top == 28 && r[2].bottom == 30 && r[2].left == 14 && r[2].right == 22);
	}
	free(r);

	/* two spans in one band: the toggles of a second pair do not disturb the first */
	static const uint8_t two[] = { 0x00, 0x24, 0, 0, 0, 0, 0, 20, 0, 20,
		0x00, 0x00, 0x00, 0x02, 0x00, 0x04, 0x00, 0x08, 0x00, 0x0a, 0x7f, 0xff,
		0x00, 0x05, 0x00, 0x02, 0x00, 0x04, 0x00, 0x08, 0x00, 0x0a, 0x7f, 0xff,
		0x7f, 0xff };
	CHECK("two spans decode", QDClassicRegionDecode(two, sizeof two, &r, &n) == 0 && n == 2);
	if (n == 2)
		CHECK("two spans in the band", r[0].left == 2 && r[0].right == 4 && r[1].left == 8 && r[1].right == 10 && r[0].bottom == 5);
	free(r);

	/* refusals */
	CHECK("too short", QDClassicRegionDecode(rect, 9, &r, &n) != 0 && r == NULL);
	CHECK("truncated", QDClassicRegionDecode(octagon, sizeof octagon - 4, &r, &n) != 0 && r == NULL);
	{
		uint8_t bad[sizeof octagon];
		memcpy(bad, octagon, sizeof bad);
		bad[18] = 0x00;
		bad[19] = 0x05;   /* the second line's vertical coordinate: above the first */
		CHECK("lines that go up", QDClassicRegionDecode(bad, sizeof bad, &r, &n) != 0 && r == NULL);
	}
	{
		/* spans that never close */
		static const uint8_t open[] = { 0x00, 0x14, 0, 0, 0, 0, 0, 9, 0, 9, 0x00, 0x00, 0x00, 0x02, 0x7f, 0xff, 0x7f, 0xff };
		CHECK("a span left open", QDClassicRegionDecode(open, sizeof open, &r, &n) != 0 && r == NULL);
	}

	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
