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

// The Toolbox's own drawing leaves the current port and device as it found them, also when the port is an offscreen world
// and the device is the screen's (a program that called SetPort after SetGDevice). Here through the classic screen's text
// measuring, which the Menu Manager uses (HIToolbox, ClassicText.c; i386 only).

#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdio.h>

int main(void)
{
#ifdef __LP64__
	printf("SKIP\n");
	return 0;
#else
	bool (*width_of)(CFStringRef, UInt8, CGFloat*) = (bool (*)(CFStringRef, UInt8, CGFloat*)) dlsym(RTLD_DEFAULT, "_HIClassicTextWidth");
	GWorldPtr world = NULL;
	Rect bounds = {0, 0, 50, 50};
	GDHandle main_device = GetMainDevice(), device = NULL;
	CGrafPtr port = NULL;
	CGFloat width = 0;

	if (!width_of || NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr) {
		printf("FAIL: no _HIClassicTextWidth or no world\n");
		return 1;
	}
	SetGDevice(main_device);
	SetPort((GrafPtr) world);
	if (!width_of(CFSTR("File"), normal, &width) || width <= 0) {
		printf("FAIL: the text is not measured\n");
		return 1;
	}
	GetGWorld(&port, &device);
	if (port != world || device != main_device) {
		printf("FAIL: the Toolbox's drawing left port %p device %p, not %p and %p\n", port, device, world, main_device);
		return 1;
	}
	DisposeGWorld(world);
	printf("PASS\n");
	return 0;
#endif
}
