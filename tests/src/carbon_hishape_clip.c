/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "carbon_hiview_check.h"

int main(void)
{
	Rect box = { 0, 0, 32, 32 }, expected = { 2, 3, 10, 12 }, actual;
	GWorldPtr world = NULL;
	CHECK(NewGWorld(&world, 32, &box, NULL, NULL, 0) == noErr);
	CGRect clip = CGRectMake(3, 2, 9, 8);
	HIShapeRef shape = HIShapeCreateWithRect(&clip);
	CHECK(shape && HIShapeSetQDClip(shape, world) == noErr);
	RgnHandle region = NewRgn();
	CHECK(region);
	GetPortClipRegion(world, region);
	GetRegionBounds(region, &actual);
	CHECK(EqualRect(&expected, &actual));
	DisposeRgn(region);
	CFRelease(shape);
	DisposeGWorld(world);
	return 0;
}
