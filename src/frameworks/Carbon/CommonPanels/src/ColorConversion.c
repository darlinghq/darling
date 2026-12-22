/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// The color model conversions of the Color Picker Manager: HSV2RGB, RGB2HSV, HSL2RGB, RGB2HSL, CMY2RGB, RGB2CMY and the
// Fixed to SmallFract ones. All components are 16 bit (SmallFract). The types are declared here with the layout of RGBColor,
// HSVColor, HSLColor and CMYColor of the public headers, so that this file needs no other header.

typedef unsigned short UInt16;

typedef struct { UInt16 red, green, blue; } ConvRGBColor;
typedef struct { UInt16 hue, saturation, value; } ConvHSVColor;
typedef struct { UInt16 hue, saturation, lightness; } ConvHSLColor;
typedef struct { UInt16 cyan, magenta, yellow; } ConvCMYColor;
typedef int ConvFixed; // 16.16

// A SmallFract is the fraction part of a Fixed (0 to 65535 of 65536): a value outside of 0 ... 1 is limited to it
// (Inside Macintosh: Advanced Color Imaging, "Color Picker Manager").
UInt16 Fix2SmallFract(ConvFixed f)
{
	return (UInt16) (f < 0 ? 0 : (f > 0xFFFF ? 0xFFFF : f));
}

ConvFixed SmallFract2Fix(UInt16 s)
{
	return (ConvFixed) s;
}

// Each of cyan, magenta and yellow is the complement of red, green and blue.
void CMY2RGB(const ConvCMYColor *cColor, ConvRGBColor *rColor)
{
	if (!cColor || !rColor)
		return;
	rColor->red = (UInt16) (0xFFFF - cColor->cyan);
	rColor->green = (UInt16) (0xFFFF - cColor->magenta);
	rColor->blue = (UInt16) (0xFFFF - cColor->yellow);
}

void RGB2CMY(const ConvRGBColor *rColor, ConvCMYColor *cColor)
{
	if (!cColor || !rColor)
		return;
	cColor->cyan = (UInt16) (0xFFFF - rColor->red);
	cColor->magenta = (UInt16) (0xFFFF - rColor->green);
	cColor->yellow = (UInt16) (0xFFFF - rColor->blue);
}

static UInt16 toComponent(double v)
{
	return (UInt16) (v < 0 ? 0 : (v > 1 ? 65535 : v * 65535 + 0.5));
}

static void maxMin(const ConvRGBColor *rgb, unsigned *mx, unsigned *mn)
{
	unsigned r = rgb->red, g = rgb->green, b = rgb->blue;

	*mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
	*mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
}

// The hue in sixths, from 0 up to but not including 6
static double hueSixths(const ConvRGBColor *rgb, unsigned mx, unsigned mn)
{
	double d = mx - mn, r = rgb->red, g = rgb->green, b = rgb->blue, h;

	if (d == 0)
		return 0;
	if (mx == rgb->red) h = (g - b) / d;
	else if (mx == rgb->green) h = 2 + (b - r) / d;
	else h = 4 + (r - g) / d;
	return h < 0 ? h + 6 : h;
}

// The red, green and blue (0...1) of a color with the chroma c and the hue h in sixths, before the lightness is added
static void sectorColor(double h, double c, double *r, double *g, double *b)
{
	int i = (int) h;
	double f = h - i, x = c * ((i % 2) ? 1 - f : f);

	switch (i % 6)
	{
		case 0: *r = c; *g = x; *b = 0; break;
		case 1: *r = x; *g = c; *b = 0; break;
		case 2: *r = 0; *g = c; *b = x; break;
		case 3: *r = 0; *g = x; *b = c; break;
		case 4: *r = x; *g = 0; *b = c; break;
		default: *r = c; *g = 0; *b = x; break;
	}
}

// The hue goes from 0 to 65535 around the circle (in 65536 steps).
void HSV2RGB(const ConvHSVColor *hColor, ConvRGBColor *rColor)
{
	if (!hColor || !rColor)
		return;

	double v = hColor->value / 65535.0, s = hColor->saturation / 65535.0, r, g, b;

	sectorColor(hColor->hue / 65536.0 * 6.0, v * s, &r, &g, &b);
	double m = v - v * s;
	rColor->red = toComponent(r + m);
	rColor->green = toComponent(g + m);
	rColor->blue = toComponent(b + m);
}

void RGB2HSV(const ConvRGBColor *rColor, ConvHSVColor *hColor)
{
	if (!hColor || !rColor)
		return;

	unsigned mx, mn;

	maxMin(rColor, &mx, &mn);
	hColor->hue = (UInt16) (hueSixths(rColor, mx, mn) / 6.0 * 65536.0 + 0.5);
	hColor->saturation = (UInt16) (mx > 0 ? (double) (mx - mn) / mx * 65535 + 0.5 : 0);
	hColor->value = (UInt16) mx;
}

// HSL: the lightness is the mean of the largest and the smallest component (rounded down), the saturation is relative to
// what that lightness allows, and the hue is in the same scale as that of HSV; the conversion to HSL scales the hue by 65535
// where the conversion from it scales by 65536.
// The Color Picker Manager of the original is a fixed point implementation, so a result can differ from it in its last
// digits: pure red is hue 0, saturation 65535, lightness 32767 and goes back to 65535, 0, 0, while 50000, 20000, 10000 is
// 2730, 43691, 30000 there and 2730, 43690, 30000 here.
// Evidence: Color Picker Manager reference; black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
// Test: tests/src/carbon_random_hsl_encoding.c
void RGB2HSL(const ConvRGBColor *rColor, ConvHSLColor *hColor)
{
	if (!hColor || !rColor)
		return;

	unsigned mx, mn;

	maxMin(rColor, &mx, &mn);

	unsigned d = mx - mn, sum = mx + mn;
	double s = 0;

	if (d > 0)
		s = sum <= 65535 ? (double) d / sum : (double) d / (131070 - sum);
	hColor->hue = (UInt16) (hueSixths(rColor, mx, mn) / 6.0 * 65535.0);
	hColor->saturation = (UInt16) (s * 65535.0 + 0.5);
	hColor->lightness = (UInt16) (sum / 2);
}

void HSL2RGB(const ConvHSLColor *hColor, ConvRGBColor *rColor)
{
	if (!hColor || !rColor)
		return;

	double l = hColor->lightness / 65535.0, s = hColor->saturation / 65535.0, r, g, b;
	double c = (1 - (2 * l - 1 < 0 ? 1 - 2 * l : 2 * l - 1)) * s;
	double m = l - c / 2;

	sectorColor(hColor->hue / 65536.0 * 6.0, c, &r, &g, &b);
	rColor->red = toComponent(r + m);
	rColor->green = toComponent(g + m);
	rColor->blue = toComponent(b + m);
}
