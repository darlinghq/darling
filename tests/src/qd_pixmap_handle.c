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

// A pixel map made by the program whose baseAddr holds a handle (32-bit only). QUIRK test: bit 1 of pmVersion says so;
// GetPixBaseAddr gives the address in the handle, and LockPixels of version 2 locks the handle, stores the address and
// makes the version 1. Observed black-box on Mac OS X 10.14.4 (i386).

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

#ifndef __LP64__

static int failures = 0;

static void expect(const char* what, int version, int ok)
{
	if (!ok) {
		printf("FAIL: version %d: %s\n", version, what);
		failures++;
	}
}

int main(void)
{
	for (int version = 0; version <= 10; version++) {
		Handle data = NewHandleClear(0x400);
		PixMapHandle pm = (PixMapHandle) NewHandleClear(sizeof(PixMap));
		const int isHandle = (version & 2) != 0;
		const Ptr want = isHandle ? *data : (Ptr) data;

		(**pm).baseAddr = (Ptr) data;
		(**pm).rowBytes = (short) 0x8040;
		SetRect(&(**pm).bounds, 0, 0, 16, 16);
		(**pm).pmVersion = version;
		(**pm).pixelType = 16;
		(**pm).pixelSize = 32;
		(**pm).cmpCount = 3;
		(**pm).cmpSize = 8;
		(**pm).pixelFormat = 32;

		expect("the address before locking", version, GetPixBaseAddr(pm) == want);
		expect("LockPixels", version, LockPixels(pm));
		expect("the address when locked", version, GetPixBaseAddr(pm) == want);
		expect("the field after locking", version, (**pm).baseAddr == (version == 2 ? want : (Ptr) data));
		expect("the version after locking", version, (**pm).pmVersion == (version == 2 ? 1 : version));
		expect("the handle's lock", version, ((HGetState(data) & 0x80) != 0) == (version == 2));
		UnlockPixels(pm);
		HUnlock(data);
		DisposeHandle(data);
		DisposeHandle((Handle) pm);
	}
	printf("%s\n", failures ? "FAILED" : "PASS");
	return failures != 0;
}

#else

int main(void)
{
	printf("PASS: no QuickDraw pixel maps of this kind in a 64-bit process\n");
	return 0;
}

#endif
