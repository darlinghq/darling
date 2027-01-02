// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Lubos Dolezel
//
// QuickDraw (32-bit only): an offscreen world made at depth 0 has its port rectangle and pixel map at (0, 0), whatever the top
// left corner of the rectangle given; at a given depth, and after UpdateGWorld, the rectangle is kept. The numbers are those of
// Mac OS X 10.14.4 (test_quirk_depth_zero_origin).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures;

static void check(int line, GWorldPtr world, short top, short left, short bottom, short right)
{
	Rect port, map;
	GetPortBounds(world, &port);
	GetPixBounds(GetGWorldPixMap(world), &map);
	const Rect* both[] = { &port, &map };
	for (int i = 0; i < 2; i++)
		if (both[i]->top != top || both[i]->left != left || both[i]->bottom != bottom || both[i]->right != right) {
			printf("FAIL line %d: the %s is (%d, %d, %d, %d), not (%d, %d, %d, %d)\n", line, i ? "pixel map" : "port rectangle",
				both[i]->top, both[i]->left, both[i]->bottom, both[i]->right, top, left, bottom, right);
			failures++;
		}
}

int main(void)
{
	setbuf(stdout, NULL);
	static const short depths[] = { 0, 8, 32 };
	for (int i = 0; i < 3; i++) {
		Rect r = { 48, 3, 463, 568 }, other = { 100, 40, 300, 340 };
		GWorldPtr world = NULL;
		if (NewGWorld(&world, depths[i], &r, NULL, NULL, 0) != noErr) {
			printf("FAIL: NewGWorld at depth %d\n", depths[i]);
			return 1;
		}
		if (depths[i] == 0)
			check(__LINE__, world, 0, 0, 415, 565);
		else
			check(__LINE__, world, 48, 3, 463, 568);
		UpdateGWorld(&world, depths[i], &other, NULL, NULL, 0);
		check(__LINE__, world, 100, 40, 300, 340);
		DisposeGWorld(world);
	}
	printf(failures ? "FAILED %d checks\n" : "PASS qd_gworld_depth_zero_origin\n", failures);
	return failures != 0;
}
