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

// QuickDraw cursors: SetCursor, GetCursor and ObscureCursor. The pixels of a cursor are drawn by the window system, which a test
// cannot see, so this checks the return values and arguments; the resource lookup is checked with an ID that has none.

#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int failures = 0;

static void expect(const char* what, int ok)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	ObscureCursor(); // available in 32 and 64-bit code
	ObscureCursor();
#ifndef __LP64__
	Cursor cursor;
	for (int i = 0; i < 16; i++) {
		cursor.data[i] = (short) (i % 2 ? 0x5555 : 0xAAAA);
		cursor.mask[i] = (short) 0xFFFF;
	}
	cursor.hotSpot.h = 3;
	cursor.hotSpot.v = 4;
	SetCursor(&cursor);
	// The same cursor again, the same record with other pixels in it, and the first pixels once more: each takes effect without
	// an error (the last cursor made is kept and used again while the record says the same)
	SetCursor(&cursor);
	expect("the same cursor again", QDError() == noErr);
	cursor.data[0] = (short) ~cursor.data[0];
	SetCursor(&cursor);
	cursor.hotSpot.h = 5;
	SetCursor(&cursor);
	cursor.data[0] = (short) ~cursor.data[0];
	SetCursor(&cursor);
	expect("changed pixels and hot spot", QDError() == noErr);
	InitCursor();
	SetCursor(&cursor);
	expect("GetCursor of a cursor that has no resource", GetCursor(31000) == NULL);
	expect("the struct Cursor is 68 bytes", sizeof(Cursor) == 68);
#endif
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
}
