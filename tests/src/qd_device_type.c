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

// The gdType of graphics devices: 0 indexed (clutType), 1 fixed colors, 2 direct (directType). A 32-bit direct screen and
// the devices of 16 and 32 bit worlds are directType. On Mac OS X 10.14.4 (i386) the main device reports 2 while the
// display is awake (-1 while it sleeps; not reproduced) and the devices of worlds 2 for 16, 32 and the default depth. i386 only.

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
#ifdef __LP64__
	printf("PASS (QuickDraw devices are 32-bit only)\n");
	return 0;
#else
	enum { directType = 2 };
	GDHandle main = GetMainDevice();
	expect("the main device exists", main != NULL);
	if (!main)
		return 1;
	expect("main device: gdType is directType", (*main)->gdType == directType);
	expect("main device: its pixel map is direct 32 bit", (*(*main)->gdPMap)->pixelSize == 32 && (*(*main)->gdPMap)->pixelType == 16);
	int screens = 0;
	for (GDHandle gd = GetDeviceList(); gd; gd = GetNextDevice(gd)) {
		screens++;
		expect("every screen device is directType", (*gd)->gdType == directType);
	}
	expect("the device list has the main device", screens >= 1);
	expect("the current device is the main device and directType", GetGDevice() == main && (*GetGDevice())->gdType == directType);
	short depths[] = {0, 16, 32};
	for (int i = 0; i < 3; i++) {
		Rect bounds = {0, 0, 10, 10};
		GWorldPtr world = NULL;
		char what[64];
		snprintf(what, sizeof(what), "NewGWorld depth %d", depths[i]);
		expect(what, NewGWorld(&world, depths[i], &bounds, NULL, NULL, 0) == noErr && world);
		if (!world)
			continue;
		GDHandle gd = GetGWorldDevice(world);
		snprintf(what, sizeof(what), "the device of a depth %d world is directType", depths[i]);
		expect(what, gd && (*gd)->gdType == directType);
		DisposeGWorld(world);
	}
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
