// Copyright (C) 2026 Lubos Dolezel
//
// PtToAngle gives the angle from the vertical line that rises from the centre of a rectangle to the line from the centre
// to a point: degrees from 0 to 359, clockwise from 12 o'clock (90 at 3 o'clock, 180 at 6, 270 at 9), measured in the
// proportions of the rectangle, so a point on the upper-right corner is 45 degrees and one on the lower-right corner 135
// even when the rectangle is not square. Reference: QuickDraw Reference, PtToAngle. 32-bit only (i386, ppc).
//   guest-cc.sh -a i386 -t 10.9 -o t qd_pt_to_angle.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__

static int failures = 0;

static void expect(const Rect* r, short h, short v, short want)
{
	short angle = -1;
	Point pt;
	SetPt(&pt, h, v);
	PtToAngle(r, pt, &angle);
	if (angle != want) {
		printf("FAIL: rect (%d,%d,%d,%d) point (%d,%d): %d, expected %d\n", r->top, r->left, r->bottom, r->right, h, v, angle, want);
		failures++;
	}
}

int main(void)
{
	Rect square, wide;
	SetRect(&square, 0, 0, 100, 100);
	SetRect(&wide, 0, 0, 200, 100);

	// the compass points of a square
	expect(&square, 50, 0, 0);
	expect(&square, 100, 50, 90);
	expect(&square, 50, 100, 180);
	expect(&square, 0, 50, 270);
	// the corners are 45, 135, 225 and 315 degrees whatever the proportions
	expect(&square, 100, 0, 45);
	expect(&square, 100, 100, 135);
	expect(&square, 0, 100, 225);
	expect(&square, 0, 0, 315);
	expect(&wide, 200, 0, 45);
	expect(&wide, 200, 100, 135);
	expect(&wide, 0, 100, 225);
	expect(&wide, 0, 0, 315);
	// a point beyond the edge keeps the direction
	expect(&wide, 400, 50, 90);
	expect(&wide, 100, -100, 0);

	printf(failures == 0 ? "PASS\n" : "FAIL\n");
	return failures != 0;
}

#else
int main(void) { printf("PASS\n"); return 0; }
#endif
