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

// HasDepth, SetDepth and PixMap32Bit. i386 only. Observed black-box on Mac OS X 10.14.4 (i386, one 32 bit screen): the
// screen has the depth 32 and HasDepth knows no other; SetDepth leaves the screen alone; the devices of offscreen
// worlds are not screens.

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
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
	GDHandle main = GetMainDevice();
	static const short depths[] = {0, 1, 2, 4, 8, 16, 24, 32, 64};
	for (unsigned i = 0; i < sizeof depths / sizeof depths[0]; i++) {
		short want = depths[i] == 32 ? 32 : 0;
		expect("HasDepth of the screen knows its own depth only", HasDepth(main, depths[i], 0, 0) == want);
		expect("HasDepth with the color request", HasDepth(main, depths[i], 1, 1) == want);
		expect("HasDepth with the gray request (the flags are not looked at)", HasDepth(main, depths[i], 1, 0) == want);
	}
	expect("HasDepth without a device", HasDepth(NULL, 32, 0, 0) == 0);

	expect("SetDepth to the depth of the screen", SetDepth(main, 32, 0, 0) == noErr);
	expect("quirk_set_depth_on_a_screen_succeeds_and_changes_nothing", SetDepth(main, 7, 0, 0) == noErr);
	expect("the screen is as it was", (*(*main)->gdPMap)->pixelSize == 32 && HasDepth(main, 32, 0, 0) == 32);

	Rect bounds = {0, 0, 16, 16};
	GWorldPtr w32 = NULL, w16 = NULL;
	NewGWorld(&w32, 32, &bounds, NULL, NULL, 0);
	NewGWorld(&w16, 16, &bounds, NULL, NULL, 0);
	GDHandle d32 = GetGWorldDevice(w32), d16 = GetGWorldDevice(w16);
	expect("HasDepth of the device of a world is 0, also for its own depth", HasDepth(d32, 32, 0, 0) == 0 && HasDepth(d16, 16, 0, 0) == 0 && HasDepth(d32, 16, 0, 0) == 0);
	expect("SetDepth of the device of a world is kDMNotFoundErr", SetDepth(d32, 32, 0, 0) == kDMNotFoundErr && SetDepth(d16, 8, 0, 0) == kDMNotFoundErr);
	expect("and leaves the world as it was", (*(*d32)->gdPMap)->pixelSize == 32 && (*(*d16)->gdPMap)->pixelSize == 16);
	expect("SetDepth without a device", SetDepth(NULL, 32, 0, 0) == kDMNotFoundErr);

	// PixMap32Bit
	expect("the pixel map of the screen needs 32 bit addressing", PixMap32Bit((*main)->gdPMap));
	expect("the pixel maps of graphics worlds do not", !PixMap32Bit(GetGWorldPixMap(w32)) && !PixMap32Bit(GetGWorldPixMap(w16)));
	expect("no pixel map", !PixMap32Bit(NULL));
	PixMapHandle pm = NewPixMap();
	static const long addresses[] = {0, 0x100000, 0x1000000, 0x2000000, 0x7F000000, (long) 0x80000000, (long) 0xF0000000};
	for (int v = 0; v < 4; v++) {
		static const short versions[] = {0, 1, 2, 4};
		for (unsigned a = 0; a < sizeof addresses / sizeof addresses[0]; a++) {
			(*pm)->pmVersion = versions[v];
			(*pm)->baseAddr = (Ptr) addresses[a];
			// version 4 always needs 32 bit addressing; quirk_screen_pixel_map_is_32_bit: version 0 does when it has no base address
			int want = versions[v] == 4 || (versions[v] == 0 && addresses[a] == 0);
			if ((PixMap32Bit(pm) != 0) != want) {
				printf("FAIL: PixMap32Bit with version %d and base address 0x%lx\n", versions[v], addresses[a]);
				failures++;
			}
		}
	}
	(*pm)->pmVersion = 0;
	(*pm)->baseAddr = NULL;
	for (int rb = 0; rb < 0x4001; rb += 0x4000) {
		(*pm)->rowBytes = (short) rb;
		expect("the row bytes do not matter", PixMap32Bit(pm));
	}
	(*pm)->rowBytes = (short) 0x8000;
	expect("also with the pixel map flag", PixMap32Bit(pm));
	DisposePixMap(pm);

	DisposeGWorld(w32);
	DisposeGWorld(w16);
	if (failures == 0)
		printf("PASS\n");
	return failures ? 1 : 0;
#endif
}
