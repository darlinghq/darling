// Copyright (C) 2026 Lubos Dolezel
//
// NewGWorldFromPtr with 1, 2, 4 and 8 bits per pixel: indices into a color table, a copy of the program's or the standard one of the depth,
// in the memory of the program. The fields of the pixel map are the ones of a world that NewGWorld makes with the depth. A program that
// wants pixels at an address of its own takes the format out of such a world and passes it here. k24RGBPixelFormat gives 32-bit pixels with
// three components, as the depth 24 of NewGWorld does. Black-box observation on macOS 10.14.4 (i386).
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d (depth %d): %s\n", __LINE__, g_depth, #cond); g_failures++; } } while (0)
static int g_depth;

int main(void)
{
	static const short depths[] = { 1, 2, 4, 8, 24, 32 };
	static const RGBColor red = { 0xFFFF, 0, 0 }, black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
	Rect bounds = { 0, 0, 10, 24 };
	static unsigned char memory[10 * 96 + 16];

	for (unsigned i = 0; i < sizeof depths / sizeof *depths; i++) {
		int depth = g_depth = depths[i];
		int rowBytes = depth <= 8 ? 24 * depth / 8 + 1 : 96; // an odd row is the program's choice too
		GWorldPtr made = NULL, world = NULL;

		CHECK(NewGWorld(&made, depth, &bounds, NULL, NULL, 0) == noErr);
		PixMapPtr want = *GetGWorldPixMap(made);
		memset(memory, 0xA5, sizeof memory);
		CHECK(NewGWorldFromPtr(&world, depth, &bounds, NULL, NULL, 0, (Ptr) memory, rowBytes) == noErr);
		if (!world)
			continue;
		PixMapHandle map = GetGWorldPixMap(world);
		CHECK((*map)->pixelType == want->pixelType && (*map)->pixelSize == want->pixelSize);
		CHECK((*map)->cmpCount == want->cmpCount && (*map)->cmpSize == want->cmpSize);
		CHECK((*map)->pixelFormat == want->pixelFormat);
		CHECK(GetPixBaseAddr(map) == (Ptr) memory && GetPixRowBytes(map) == rowBytes);
		CHECK(memory[0] == 0xA5 && memory[rowBytes * 10 - 1] == 0xA5); // nothing is cleared
		if (depth <= 8) {
			CHECK((*map)->pmTable && (*(*map)->pmTable)->ctSize == (1 << depth) - 1);
			CHECK((*map)->pmTable && memcmp((*(*map)->pmTable)->ctTable, (*want->pmTable)->ctTable, sizeof(ColorSpec) << depth) == 0);
		}

		// white is 0 and black is all ones in the standard tables; drawing stays in the memory of the rows
		if (depth <= 8) {
			CGrafPtr port;
			GDHandle device;
			Rect left = { 0, 0, 10, 8 };

			GetGWorld(&port, &device);
			SetGWorld(world, NULL);
			RGBBackColor(&white);
			EraseRect(&bounds);
			RGBForeColor(&black);
			PaintRect(&left);
			SetGWorld(port, device);
			CHECK(memory[0] == 0xFF && memory[depth - 1] == 0xFF && memory[depth] == 0);
			CHECK(memory[rowBytes * 9] == 0xFF && memory[rowBytes * 9 + depth] == 0);
			CHECK(memory[rowBytes * 10] == 0xA5);
		}
		DisposeGWorld(world);
		CHECK(depth > 8 || memory[0] == 0xFF); // the memory stays the program's
		DisposeGWorld(made);
	}

	// a table of the program's: copied, and drawing finds its colors
	g_depth = 8;
	CTabHandle table = GetCTable(8);
	(*table)->ctTable[77].rgb = red;
	for (int i = 0; i < 256; i++)
		if (i != 77 && (*table)->ctTable[i].rgb.red == 0xFFFF && (*table)->ctTable[i].rgb.green == 0 && (*table)->ctTable[i].rgb.blue == 0)
			(*table)->ctTable[i].rgb.red = 0x8000;
	(*table)->ctSeed = GetCTSeed();
	GWorldPtr world = NULL;
	CHECK(NewGWorldFromPtr(&world, 8, &bounds, table, NULL, 0, (Ptr) memory, 32) == noErr && world);
	if (world) {
		CGrafPtr port;
		GDHandle device;

		CHECK((*GetGWorldPixMap(world))->pmTable != table);
		DisposeCTable(table);
		GetGWorld(&port, &device);
		SetGWorld(world, NULL);
		RGBForeColor(&red);
		PaintRect(&bounds);
		SetGWorld(port, device);
		CHECK(memory[0] == 77);
		DisposeGWorld(world);
	}

	world = (GWorldPtr) 1;
	CHECK(NewGWorldFromPtr(&world, 15, &bounds, NULL, NULL, 0, (Ptr) memory, 96) == cDepthErr && world == NULL);
	CHECK(NewGWorldFromPtr(&world, 0, &bounds, NULL, NULL, 0, (Ptr) memory, 96) == cDepthErr && world == NULL);
	if (g_failures == 0)
		printf("PASS qd_gworld_from_ptr_indexed\n");
	return g_failures != 0;
}
