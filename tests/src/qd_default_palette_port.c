// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Lubos Dolezel
//
// QuickDraw (32-bit only): a port without a palette of its own draws the entries of the application's default palette
// (Advanced Color Imaging, "Palette Manager", "Designating a Default Palette for Your Application"). The numbers are those of
// Mac OS X 10.14.4, for a window and for an offscreen world alike.
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdio.h>

static int failures;

static void check(int line, const char* what, const RGBColor* c, unsigned short r, unsigned short g, unsigned short b)
{
	if (c->red != r || c->green != g || c->blue != b) {
		printf("FAIL line %d: %s is (%04x %04x %04x), not (%04x %04x %04x)\n", line, what, c->red, c->green, c->blue, r, g, b);
		failures++;
	}
}

int main(void)
{
	setbuf(stdout, NULL);
	RGBColor colors[3] = { { 0xffff, 0xffff, 0xffff }, { 0, 0, 0 }, { 0x1111, 0x2222, 0x3333 } };
	PaletteHandle palette = NewPalette(3, NULL, pmTolerant, 0);
	for (int i = 0; palette != NULL && i < 3; i++)
		SetEntryColor(palette, i, &colors[i]);
	SetPalette((WindowRef) -1, palette, false);

	Rect r = { 0, 0, 16, 16 };
	GWorldPtr world = NULL;
	if (palette == NULL || NewGWorld(&world, 32, &r, NULL, NULL, 0) != noErr) {
		puts("FAIL: no palette or no world");
		return 1;
	}
	SetGWorld(world, NULL);

	RGBColor c = { 0, 0, 0 };
	PmForeColor(2);
	GetForeColor(&c);
	check(__LINE__, "the foreground", &c, 0x1111, 0x2222, 0x3333);
	PmBackColor(2);
	GetBackColor(&c);
	check(__LINE__, "the background", &c, 0x1111, 0x2222, 0x3333);
	long index = Entry2Index(2);
	if (index != 0x112233) {
		printf("FAIL: Entry2Index(2) is %lx, not 112233\n", index);
		failures++;
	}
	if (GetPalette((WindowRef) world) != NULL) {
		puts("FAIL: the port has a palette of its own");
		failures++;
	}
	printf(failures ? "FAILED %d checks\n" : "PASS qd_default_palette_port\n", failures);
	return failures != 0;
}
