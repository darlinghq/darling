// Copyright (C) 2026 Lubos Dolezel
//
// The hilite transfer mode with the pen (Imaging With QuickDraw, "Highlighting"): PaintRect in pen mode hilite turns the pixels of
// the background color into the port's highlight color and the pixels of the highlight color into the background color, and
// leaves the others alone. Black-box observation on macOS 10.14.4 i386 gives the same pixels.
//
// Build for i386 and run with `darling shell`.
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw is 32-bit only)\n");
	return 0;
}
#else

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static UInt32 pixelAt(GWorldPtr world, int x, int y)
{
	PixMapHandle pm = GetGWorldPixMap(world);
	Ptr base = GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm);

	const UInt8* px = (const UInt8*) (base + y * rowBytes + x * 4);

	// a 32-bit pixel is alpha, red, green and blue, in that order of bytes
	return ((UInt32) px[1] << 16) | ((UInt32) px[2] << 8) | px[3];
}

int main(void)
{
	Rect bounds = { 0, 0, 8, 8 }, left = { 0, 0, 8, 4 }, all = { 0, 0, 8, 8 };
	RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF }, black = { 0, 0, 0 }, red = { 0xFFFF, 0, 0 };
	RGBColor highlight = { 0x0000, 0x8080, 0xFFFF };
	GWorldPtr world = NULL;
	CGrafPtr savedPort;
	GDHandle savedDevice;

	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	if (!world)
		return 1;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(world, NULL);
	LockPixels(GetGWorldPixMap(world));
	HiliteColor(&highlight);

	// white everywhere, a black pixel and a red one in the left half
	RGBForeColor(&black);
	RGBBackColor(&white);
	EraseRect(&all);
	SetCPixel(1, 1, &black);
	SetCPixel(2, 2, &red);

	PenMode(hilite);
	PaintRect(&left);
	CHECK(pixelAt(world, 0, 0) == 0x000080FF);   // the background color became the highlight color
	CHECK(pixelAt(world, 1, 1) == 0x00000000);   // the others stay
	CHECK(pixelAt(world, 2, 2) == 0x00FF0000);
	CHECK(pixelAt(world, 6, 6) == 0x00FFFFFF);   // outside the rectangle

	// again: the highlight color becomes the background color
	PaintRect(&left);
	CHECK(pixelAt(world, 0, 0) == 0x00FFFFFF);
	CHECK(pixelAt(world, 1, 1) == 0x00000000);
	CHECK(pixelAt(world, 2, 2) == 0x00FF0000);
	PenNormal();

	UnlockPixels(GetGWorldPixMap(world));
	SetGWorld(savedPort, savedDevice);
	DisposeGWorld(world);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
