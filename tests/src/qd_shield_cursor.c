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

// ShieldCursor: the cursor is hidden while it is in the rectangle, the call is a level of cursor hiding that ShowCursor
// balances, and a cursor that is not in the rectangle stays visible. i386 only. The rectangle may be global, or local to a
// port with the upper left corner of the port's boundary rectangle as the offset. Needs a window system that moves the pointer
// (CGWarpMouseCursorPosition); without one the test prints SKIP. From the QuickDraw Reference (ShieldCursor, "balanced by
// a call to ShowCursor"); the cursor's visibility cannot be observed on the Mac without a window, so there is no black-box
// value for it.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <unistd.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

#ifndef __LP64__

static int pointerIsAt(CGFloat x, CGFloat y)
{
	for (int i = 0; i < 40; i++) {
		CGEventRef e = CGEventCreate(NULL);
		CGPoint where = e ? CGEventGetLocation(e) : CGPointZero;
		if (e)
			CFRelease(e);
		if (e && where.x == x && where.y == y)
			return 1;
		usleep(50000);
		CGWarpMouseCursorPosition(CGPointMake(x, y));
	}
	return 0;
}

// Whether this window system keeps a pointer that HideCursor hides, so that its visibility can be seen
static int canSeeHiding(void)
{
	HideCursor();
	int hidden = !CGCursorIsVisible();
	ShowCursor();
	return hidden;
}

static void testShield(int pointerPlaced)
{
	Rect around = {140, 190, 160, 210}, far = {500, 500, 520, 520};
	Point global = {0, 0};
	expect("the cursor starts visible", CGCursorIsVisible());

	// The levels are undone in the order they were made. A ShieldCursor that the cursor is not in (it only has the cursor go
	// away when the mouse moves, as ObscureCursor does, which this test does not look at) is a level that hides nothing by
	// itself, so a HideCursor under it is still in force after the ShowCursor that undoes the ShieldCursor.
	HideCursor();
	ShieldCursor(&far, global);
	ShowCursor();
	expect("ShowCursor undoes the ShieldCursor that left the cursor visible first", !CGCursorIsVisible());
	ShowCursor();
	HideCursor();
	HideCursor();
	ShieldCursor(&far, global);
	ShowCursor();
	expect("a ShieldCursor over two HideCursor", !CGCursorIsVisible());
	ShowCursor();
	expect("one HideCursor is left", !CGCursorIsVisible());
	ShowCursor();
	ShieldCursor(NULL, global);
	ShowCursor(); // the extra ShowCursor is harmless, as it is without ShieldCursor
	if (!pointerPlaced)
		return; // a headless compositor has no pointer to put in a rectangle

	ShieldCursor(&around, global);
	expect("a rectangle around the cursor hides it", !CGCursorIsVisible());
	ShowCursor();
	expect("ShowCursor balances the call", CGCursorIsVisible());

	ShieldCursor(&around, global);
	ShieldCursor(&around, global);
	ShowCursor();
	expect("two calls need two ShowCursor", !CGCursorIsVisible());
	ShowCursor();
	expect("the second one shows it", CGCursorIsVisible());

	// a rectangle in the coordinates of a port whose boundary rectangle starts at (-200, -150): the rectangle moves by -offset
	Rect local = {-10, -10, 10, 10};
	Point offset = {-150, -200};
	ShieldCursor(&local, offset);
	expect("a local rectangle with the offset of its port", !CGCursorIsVisible());
	ShowCursor();
	ShieldCursor(&around, global);
	HideCursor();
	ShowCursor();
	expect("ShowCursor undoes the HideCursor that came after the ShieldCursor, which still hides", !CGCursorIsVisible());
	ShowCursor();
	expect("and then the ShieldCursor", CGCursorIsVisible());

	ShieldCursor(&around, global);
	InitCursor();
	expect("InitCursor takes the levels of ShieldCursor away", CGCursorIsVisible());
}

#endif

int main(void)
{
#ifdef __LP64__
	printf("PASS (ShieldCursor is 32-bit only)\n");
	return 0;
#else
	CGWarpMouseCursorPosition(CGPointMake(200, 150));
	int placed = pointerIsAt(200, 150);
	if (!canSeeHiding()) {
		printf("SKIP (the window system has no pointer to hide)\n");
		return 0;
	}
	testShield(placed);
	if (failures == 0)
		printf(placed ? "PASS\n" : "PASS (the pointer cannot be placed: only the cases that do not need it)\n");
	return failures ? 1 : 0;
#endif
}
