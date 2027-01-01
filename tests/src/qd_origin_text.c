/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// Text drawn in a port whose origin was moved with SetOrigin lands at the port's local coordinates. i386 only.
// Mac OS X 10.14.4 (i386) puts the ink of this string at x 31..110, y 40..50.

#include <Carbon/Carbon.h>
#include <stdio.h>

#ifndef __LP64__

int main(void)
{
	Rect bounds = { 0, 0, 100, 140 };
	GWorldPtr world = NULL;
	if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
		return 1;
	PixMapHandle pix = GetGWorldPixMap(world);
	LockPixels(pix);
	SetGWorld(world, NULL);
	SetOrigin(10, 10);

	Rect all = { 10, 10, 110, 150 };
	EraseRect(&all);
	MoveTo(30, 50);
	DrawString("\pMMMM");

	int top = 9999, left = 9999, bottom = -1, right = -1;
	for (int y = 0; y < 100; y++)
	{
		const UInt8 *row = (const UInt8 *) GetPixBaseAddr(pix) + (long) y * GetPixRowBytes(pix);
		for (int x = 0; x < 140; x++)
		{
			if (row[4 * x + 1] > 0x80)
				continue;
			if (x + 10 < left)
				left = x + 10;
			if (x + 11 > right)
				right = x + 11;
			if (y + 10 < top)
				top = y + 10;
			if (y + 11 > bottom)
				bottom = y + 11;
		}
	}
	UnlockPixels(pix);
	DisposeGWorld(world);
	if (left < 30 || left > 33 || bottom < 49 || bottom > 53 || top < 36 || right <= left)
	{
		printf("FAIL: ink at x %d..%d, y %d..%d\n", left, right, top, bottom);
		return 1;
	}
	printf("PASS qd_origin_text\n");
	return 0;
}

#else

int main(void)
{
	printf("PASS qd_origin_text\n");
	return 0;
}

#endif
