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

// OpenCPort while a graphics device other than the main screen is the current one: the new color port's pixel map is a copy of
// that device's, with the device's color table (Inside Macintosh: Imaging With QuickDraw, "InitCPort": a program that wants an
// offscreen port with a color table of its own makes a device, sets it current and then opens the port). The device here is that
// of an 8-bit offscreen world made with a color table of 8 entries; the port's pixels are then the world's, and a color of the
// table drawn into the port is stored as the entry's index. i386 only (OpenCPort is not in the 64-bit API).
//
//   guest-cc.sh -a i386 -o qd_cport_device qd_cport_device.c -framework ApplicationServices -framework CoreServices

#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures, checks;

static void expect(const char *what, int ok)
{
	checks++;
	if (!ok) {
		failures++;
		printf("FAIL: %s\n", what);
	}
}

int main(void)
{
	static const RGBColor colors[8] = {
		{ 0xFFFF, 0xFFFF, 0xFFFF }, { 0x0000, 0x0000, 0x0000 }, { 0xFFFF, 0x0000, 0x0000 }, { 0x0000, 0xFFFF, 0x0000 },
		{ 0x0000, 0x0000, 0xFFFF }, { 0xFFFF, 0xFFFF, 0x0000 }, { 0x0000, 0xFFFF, 0xFFFF }, { 0xFFFF, 0x0000, 0xFFFF },
	};
	CTabHandle table = (CTabHandle) NewHandleClear(sizeof(ColorTable) + 7 * sizeof(ColorSpec));
	Rect bounds = { 0, 0, 20, 30 };
	GWorldPtr world = NULL;
	GDHandle savedDevice;
	CGrafPtr savedPort;
	// the 108 bytes of a CGrafPort record (Imaging With QuickDraw, "CGrafPort"); the SDK has the port type opaque, so portPixMap, at
	// offset 2, is read from the bytes
	static unsigned char port[108] __attribute__((aligned(4)));

	if (!table) {
		printf("FAIL: no memory\n");
		return 1;
	}
	(*table)->ctSeed = GetCTSeed();
	(*table)->ctSize = 7;
	for (int i = 0; i < 8; i++) {
		(*table)->ctTable[i].value = (short) i;
		(*table)->ctTable[i].rgb = colors[i];
	}
	if (NewGWorld(&world, 8, &bounds, table, NULL, 0) != noErr || !world) {
		printf("FAIL: NewGWorld of 8 bits with a table of 8 entries\n");
		return 1;
	}
	GDHandle device = GetGWorldDevice(world);
	PixMapHandle worldMap = GetGWorldPixMap(world);
	expect("the world has a device of its own", device != NULL && device != GetMainDevice());
	LockPixels(worldMap);

	GetGWorld(&savedPort, &savedDevice);
	SetGDevice(device);
	memset(port, 0, sizeof port);
	OpenCPort((CGrafPtr) port);
	PixMapHandle pm;
	memcpy(&pm, port + 2, sizeof pm);
	expect("OpenCPort makes the port current", (void *) GetQDGlobalsThePort() == (void *) port);
	expect("the port's pixel map has the device's depth", pm && *pm && (*pm)->pixelSize == 8);
	expect("the port's pixel map is the device's pixels", pm && *pm && (*pm)->baseAddr == (*(*device)->gdPMap)->baseAddr);
	CTabHandle portTable = pm && *pm ? (*pm)->pmTable : NULL;
	expect("the port's color table has the device's 8 entries", portTable && *portTable && (*portTable)->ctSize == 7);
	if (portTable && *portTable && (*portTable)->ctSize == 7) {
		int same = 1;
		for (int i = 0; i < 8; i++)
			same &= (*portTable)->ctTable[i].rgb.red == colors[i].red && (*portTable)->ctTable[i].rgb.green == colors[i].green
				&& (*portTable)->ctTable[i].rgb.blue == colors[i].blue;
		expect("the port's color table has the device's colors", same);
	}

	// a color of the table is stored as its index
	Rect r = { 2, 3, 6, 9 };
	RGBForeColor(&colors[4]);
	PaintRect(&r);
	const unsigned char *pixels = (const unsigned char *) GetPixBaseAddr(worldMap);
	long rowBytes = GetPixRowBytes(worldMap);
	expect("blue drawn into the port is entry 4 of the device's table", pixels && pixels[3 * rowBytes + 4] == 4);
	RGBForeColor(&colors[6]);
	PaintRect(&r);
	expect("cyan drawn into the port is entry 6", pixels && pixels[3 * rowBytes + 4] == 6);

	CloseCPort((CGrafPtr) port);
	SetGWorld(savedPort, savedDevice);
	UnlockPixels(worldMap);
	DisposeGWorld(world);
	DisposeCTable(table);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
