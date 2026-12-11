// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw's Random and its seed, the Color Picker Manager's RGB2HSL and HSL2RGB, and GetApplicationTextEncoding. The expected
// values are what Mac OS X 10.14.4 (i386) gives for the same calls (marked "observed").
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int near(int a, int b, int tolerance) { return abs(a - b) <= tolerance; }

int main(void)
{
	// The encoding of the system script, MacRoman here (observed)
	CHECK(GetApplicationTextEncoding() == kTextEncodingMacRoman);

	// The seed of a new program is 1; the sequence is seed * 16807 modulo 2^31 - 1, the result its low 16 bits (observed)
	CHECK(GetQDGlobalsRandomSeed() == 1);
	CHECK(Random() == 16807);
	CHECK(GetQDGlobalsRandomSeed() == 16807);
	CHECK(Random() == 15089);
	CHECK(GetQDGlobalsRandomSeed() == 282475249);
	CHECK(Random() == -21287);
	SetQDGlobalsRandomSeed(1);
	CHECK(Random() == 16807 && Random() == 15089 && Random() == -21287 && Random() == 3114 && Random() == -18558 && Random() == -9528);

	// A seed is taken as an unsigned number (observed)
	SetQDGlobalsRandomSeed(-5);
	CHECK(Random() == 15114);
	CHECK(GetQDGlobalsRandomSeed() == 2147433226L);
	SetQDGlobalsRandomSeed(12345);
	CHECK(Random() == -4561 && Random() == 22016 && Random() == 20672 && Random() == -21640);

	// 0 and 2^31 - 1 stay put and give 0; a result of -32768 is given as 0 (observed)
	SetQDGlobalsRandomSeed(0);
	CHECK(Random() == 0 && GetQDGlobalsRandomSeed() == 0);
	SetQDGlobalsRandomSeed(2147483647L);
	CHECK(Random() == 0 && GetQDGlobalsRandomSeed() == 0);
	SetQDGlobalsRandomSeed(32768);
	CHECK(Random() == 0 && GetQDGlobalsRandomSeed() == 550731776L);
	SetQDGlobalsRandomSeed(2147483646L);
	CHECK(Random() == -16808 && GetQDGlobalsRandomSeed() == 2147466840L);

	// RGB to HSL: exact for the colors that do not depend on the rounding of the original (observed)
	HSLColor h;
	RGBColor c = { 0, 0, 0 };
	RGB2HSL(&c, &h); CHECK(h.hue == 0 && h.saturation == 0 && h.lightness == 0);
	c = (RGBColor) { 65535, 65535, 65535 };
	RGB2HSL(&c, &h); CHECK(h.hue == 0 && h.saturation == 0 && h.lightness == 65535);
	c = (RGBColor) { 32768, 32768, 32768 };
	RGB2HSL(&c, &h); CHECK(h.hue == 0 && h.saturation == 0 && h.lightness == 32768);
	c = (RGBColor) { 65535, 0, 0 };
	RGB2HSL(&c, &h); CHECK(h.hue == 0 && h.saturation == 65535 && h.lightness == 32767);
	c = (RGBColor) { 0, 65535, 0 };
	RGB2HSL(&c, &h); CHECK(h.hue == 21845 && h.saturation == 65535 && h.lightness == 32767);
	c = (RGBColor) { 0, 0, 65535 };
	RGB2HSL(&c, &h); CHECK(h.hue == 43690 && h.saturation == 65535 && h.lightness == 32767);
	c = (RGBColor) { 65535, 65535, 0 };
	RGB2HSL(&c, &h); CHECK(h.hue == 10922 && h.saturation == 65535 && h.lightness == 32767);

	// Other colors agree with the original within the rounding of its fixed point arithmetic (observed: 2730, 43691, 30000
	// and 43505, 63387, 30500)
	c = (RGBColor) { 50000, 20000, 10000 };
	RGB2HSL(&c, &h); CHECK(near(h.hue, 2730, 2) && near(h.saturation, 43691, 2) && h.lightness == 30000);
	c = (RGBColor) { 1000, 2000, 60000 };
	RGB2HSL(&c, &h); CHECK(near(h.hue, 43505, 2) && near(h.saturation, 63387, 2) && h.lightness == 30500);

	// HSL to RGB
	h = (HSLColor) { 0, 65535, 32768 };
	HSL2RGB(&h, &c); CHECK(near(c.red, 65535, 2) && near(c.green, 0, 2) && near(c.blue, 0, 2)); // observed: 65535, 0, 0
	h = (HSLColor) { 65535, 0, 65535 };
	HSL2RGB(&h, &c); CHECK(c.red == 65535 && c.green == 65535 && c.blue == 65535);
	h = (HSLColor) { 21845, 65535, 32768 };
	HSL2RGB(&h, &c); CHECK(near(c.red, 4, 3) && near(c.green, 65535, 2) && near(c.blue, 0, 2)); // observed: 4, 65535, 0
	h = (HSLColor) { 43690, 32768, 16384 };
	HSL2RGB(&h, &c); CHECK(near(c.red, 8192, 2) && near(c.green, 8193, 2) && near(c.blue, 24576, 2));
	h = (HSLColor) { 10000, 40000, 50000 };
	HSL2RGB(&h, &c); CHECK(near(c.red, 59482, 3) && near(c.green, 57880, 3) && near(c.blue, 40518, 3));

	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
