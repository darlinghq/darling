// Copyright (C) 2026 Lubos Dolezel
//
// PlotCIcon leaves the addresses of the pixel map, the mask and the bitmap of a color icon record set (they are zero until then), so
// that a program can convert the mask to a region (BitMapToRegion on iconMask) after plotting the icon. The QUIRK comment in
// Icons.c names this test. Observed on macOS 10.14.4 (i386): vd-upstream/mac-probes/g8/cicn-plot.py. 32-bit (i386) program.
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

int main(void)
{
#ifdef __LP64__
	printf("SKIP icon_cicn_plot_baseaddr (32-bit only)\n");
	return 0;
#else
	GWorldPtr gw;
	Rect r = {0, 0, 8, 8};
	CIconHandle icon;
	CIconPtr ci;
	Handle pixels;
	RgnHandle rgn = NewRgn();

	CHECK(NewGWorld(&gw, 32, &r, NULL, NULL, 0) == noErr);
	LockPixels(GetGWorldPixMap(gw));
	SetGWorld(gw, NULL);

	// a color icon record of 8 by 8 pixels, 32 bits deep, with a mask of the left four columns; the three addresses are zero
	icon = (CIconHandle) NewHandleClear(82 + 8 + 8);
	pixels = NewHandleClear(8 * 8 * 4);
	CHECK(icon != NULL && pixels != NULL);
	ci = *icon;
	ci->iconPMap.rowBytes = (short) (0x8000 | 32);
	ci->iconPMap.bounds = r;
	ci->iconPMap.pixelSize = 32;
	ci->iconPMap.cmpCount = 3;
	ci->iconPMap.cmpSize = 8;
	ci->iconMask.rowBytes = 1;
	ci->iconMask.bounds = r;
	ci->iconBMap.rowBytes = 1;
	ci->iconBMap.bounds = r;
	ci->iconData = pixels;
	memset(ci->iconMaskData, 0xF0, 8);
	CHECK(ci->iconPMap.baseAddr == NULL && ci->iconMask.baseAddr == NULL && ci->iconBMap.baseAddr == NULL);

	PlotCIcon(&r, icon);
	ci = *icon;
	CHECK(ci->iconMask.baseAddr == (Ptr) ci->iconMaskData);
	CHECK(ci->iconPMap.baseAddr == *pixels);
	CHECK(ci->iconBMap.baseAddr != NULL);

	// the mask is usable as a bitmap now
	CHECK(BitMapToRegion(rgn, &ci->iconMask) == noErr);
	CHECK(!EmptyRgn(rgn));
	{
		Rect box;
		GetRegionBounds(rgn, &box);
		CHECK(box.left == 0 && box.right == 4 && box.top == 0 && box.bottom == 8);
	}

	DisposeHandle(pixels);
	DisposeHandle((Handle) icon);
	DisposeRgn(rgn);
	DisposeGWorld(gw);
	if (failures == 0)
		printf("PASS icon_cicn_plot_baseaddr\n");
	return failures != 0;
#endif
}
