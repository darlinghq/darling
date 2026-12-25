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

// Appearance drawing into offscreen worlds of indexed depths: at 8 bits QDBeginCGContext gives a context and the DrawTheme calls draw
// into the world's pixels; at 1, 2 and 4 bits there is none and the calls return paramErr, drawing nothing (observed on
// Mac OS X 10.14.4 i386). i386 only.

#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char* what, int depth, int ok)
{
	if (!ok) {
		printf("FAIL: %d bits: %s\n", depth, what);
		failures++;
	}
}

#ifndef __LP64__
// The pixels of the world that are not white
static int painted(GWorldPtr world)
{
	CGrafPtr saved;
	GDHandle device;
	int count = 0;

	GetGWorld(&saved, &device);
	SetGWorld(world, NULL);
	for (int y = 0; y < 100; y++)
		for (int x = 0; x < 200; x++) {
			RGBColor c;

			GetCPixel((short) x, (short) y, &c);
			if (c.red < 0xF000 || c.green < 0xF000 || c.blue < 0xF000)
				count++;
		}
	SetGWorld(saved, device);
	return count;
}

static void testDepth(int depth)
{
	Rect all = { 0, 0, 100, 200 }, r = { 30, 40, 50, 140 };
	GWorldPtr world = NULL;
	CGContextRef context = NULL;

	expect("NewGWorld", depth, NewGWorld(&world, (short) depth, &all, NULL, NULL, 0) == noErr);
	if (!world)
		return;
	LockPixels(GetGWorldPixMap(world));
	SetGWorld(world, NULL);
	EraseRect(&all);

	OSStatus status = QDBeginCGContext(world, &context);
	OSStatus expected = depth == 8 ? noErr : paramErr;

	expect("QDBeginCGContext", depth, status == expected);
	if (status == noErr)
		QDEndCGContext(world, &context);

	ThemeButtonDrawInfo info = { kThemeStateActive, kThemeButtonOff, kThemeAdornmentNone };

	status = DrawThemeButton(&r, kThemePushButton, &info, NULL, NULL, NULL, 0);
	expect("DrawThemeButton", depth, status == expected);
	expect("what DrawThemeButton painted", depth, (painted(world) > 0) == (depth == 8));
	EraseRect(&all);
	status = DrawThemeWindowHeader(&r, kThemeStateActive);
	expect("DrawThemeWindowHeader", depth, status == expected);
	expect("what DrawThemeWindowHeader painted", depth, (painted(world) > 0) == (depth == 8));

	SetGWorld(NULL, GetMainDevice());
	DisposeGWorld(world);
}
#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (QuickDraw ports are 32-bit only)\n");
	return 0;
#else
	static const int depths[] = { 1, 2, 4, 8 };

	for (size_t i = 0; i < sizeof(depths) / sizeof(depths[0]); i++)
		testDepth(depths[i]);
	printf("%s\n", failures ? "FAIL: qd_cgcontext_offscreen_indexed" : "PASS: qd_cgcontext_offscreen_indexed");
	return failures != 0;
#endif
}
