// Copyright (C) 2026 Lubos Dolezel
//
// Color QuickDraw draws with the pixel values in a color port's fgColor and bkColor fields (offsets 80 and 84 of the CGrafPort
// record); a program that stores an index there draws with that index, also where another entry of the table has the same
// color. RGBForeColor and RGBBackColor set the fields anew.
// Contract: Inside Macintosh: Imaging With QuickDraw, "Color QuickDraw" (the CGrafPort record; RGBForeColor places the closest
// match in fgColor, and that is the color used).
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_port_pixel_value.c -framework Carbon
#include <Carbon/Carbon.h>
#include <stdio.h>

#ifdef __LP64__
int main(void) { printf("PASS qd_port_pixel_value (no 64-bit API)\n"); return 0; }
#else

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

static GWorldPtr world;

static int pixel(int x, int y)
{
	PixMapHandle pm = GetGWorldPixMap(world);
	return ((unsigned char *) GetPixBaseAddr(pm))[y * ((**pm).rowBytes & 0x3fff) + x];
}

static void set_field(int offset, long value)
{
	*(long *) ((char *) world + offset) = value;
}

static int any_pixel(int value)
{
	int x, y;

	for (y = 0; y < 64; y++)
		for (x = 0; x < 64; x++)
			if (pixel(x, y) == value)
				return 1;
	return 0;
}

int main(void)
{
	Rect all = { 0, 0, 64, 64 }, r = { 4, 4, 12, 12 };
	CTabHandle colors = GetCTable(8);
	const RGBColor red = { 0xffff, 0, 0 }, white = { 0xffff, 0xffff, 0xffff }, same = { 0x1234, 0x5678, 0x9abc };
	PolyHandle poly;
	int redIndex;

	setvbuf(stdout, NULL, _IONBF, 0);
	(**colors).ctTable[10].rgb = same;
	(**colors).ctTable[35].rgb = same;
	(**colors).ctSeed = GetCTSeed();
	if (NewGWorld(&world, 8, &all, colors, NULL, 0) != noErr || !LockPixels(GetGWorldPixMap(world))) {
		printf("FAIL qd_port_pixel_value: no world\n");
		return 1;
	}
	SetGWorld(world, NULL);
	EraseRect(&all);

	RGBForeColor(&red);
	PaintRect(&r);
	redIndex = pixel(5, 5);
	CHECK(redIndex != 0 && redIndex != 35);

	set_field(80, 35);
	PaintRect(&r);
	CHECK(pixel(5, 5) == 35);

	EraseRect(&all);
	poly = OpenPoly();
	MoveTo(20, 20);
	LineTo(40, 20);
	LineTo(40, 40);
	LineTo(20, 20);
	ClosePoly();
	PaintPoly(poly);
	CHECK(pixel(35, 25) == 35);
	KillPoly(poly);

	EraseRect(&all);
	MoveTo(2, 50);
	LineTo(30, 50);
	CHECK(pixel(10, 50) == 35);

	EraseRect(&all);
	TextSize(12);
	MoveTo(4, 30);
	DrawString("\pHH");
	CHECK(any_pixel(35));

	set_field(84, 100);
	EraseRect(&all);
	CHECK(pixel(2, 2) == 100);

	// the colors set anew
	RGBBackColor(&white);
	EraseRect(&all);
	CHECK(pixel(2, 2) == 0);
	RGBForeColor(&red);
	PaintRect(&r);
	CHECK(pixel(5, 5) == redIndex);

	SetGWorld(NULL, GetMainDevice());
	DisposeGWorld(world);
	DisposeCTable(colors);
	printf("%s qd_port_pixel_value\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
#endif
